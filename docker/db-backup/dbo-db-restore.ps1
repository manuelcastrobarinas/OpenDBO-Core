<#
.SYNOPSIS
  Restaura una copia hecha con dbo-db-backup.ps1. Por defecto la ensaya en un MariaDB de usar y tirar.

.DESCRIPTION
  -Mode Test (por defecto): ensayo. Arranca un contenedor MariaDB temporal, sin red y sin puertos,
  carga en el la copia completa, cuenta tablas y filas, mide el tiempo y lo borra. No toca la base
  de datos viva ni los servidores. Es la prueba de que la copia se puede restaurar.

  -Mode Apply: restauracion real sobre el contenedor "db". Borra y vuelve a crear dbo_acc, dbo_char
  y dbo_log con el contenido de la copia. Solo sigue si:
    - no hay ningun otro contenedor del mismo proyecto compose en marcha (master, query, char, auth,
      chat, game-ch*): hay que detenerlos antes, a mano;
    - se pasa -ConfirmRestore RESTAURAR.
  Antes de cargar hace una copia de seguridad del estado actual (se puede omitir con -SkipSafetyBackup).

  La clave de root no sale de los contenedores y no se imprime. El contenedor de ensayo usa una clave
  aleatoria propia.

.PARAMETER File
  Archivo dbo-AAAAMMDD-HHMMSS.sql.gz. Si existe el .sha256 de al lado, se comprueba antes de empezar.

.PARAMETER Mode
  Test (ensayo, por defecto) o Apply (restauracion real).

.PARAMETER Container
  Contenedor de MariaDB vivo (solo Apply). Vacio = el del servicio "db" de compose.

.PARAMETER Image
  Imagen para el ensayo. Vacio = la misma del contenedor "db" si esta en marcha; si no, mariadb:10.11.

.PARAMETER ConfirmRestore
  Tiene que valer RESTAURAR para -Mode Apply.

.PARAMETER SkipSafetyBackup
  No hacer la copia previa en -Mode Apply.

.EXAMPLE
  Ensayo (no toca nada vivo):
  powershell -ExecutionPolicy Bypass -File docker\db-backup\dbo-db-restore.ps1 -File C:\Users\yo\dbo-backups\dbo-20261230-050000.sql.gz

.EXAMPLE
  Restauracion real, con los servidores ya detenidos:
  powershell -ExecutionPolicy Bypass -File docker\db-backup\dbo-db-restore.ps1 -File <copia> -Mode Apply -ConfirmRestore RESTAURAR

.NOTES
  Orden de una restauracion real:
    1. Detener los servidores, dejando la base de datos: docker compose -f docker\compose.yaml stop game-ch0 game-ch1 game-ch9 chat auth char query master
    2. Este script con -Mode Apply -ConfirmRestore RESTAURAR.
    3. Si las cuentas de aplicacion no existen (volumen nuevo): docker compose -f docker\compose.yaml exec db bash /docker-entrypoint-initdb.d/20-dbo-users.sh
    4. Arrancar los servidores: docker compose -f docker\compose.yaml up -d
  Codigos de salida: 0 correcto; 1 error.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$File,
    [ValidateSet('Test', 'Apply')][string]$Mode = 'Test',
    [string]$Container = '',
    [string]$Image = '',
    [string]$ConfirmRestore = '',
    [switch]$SkipSafetyBackup
)

Set-StrictMode -Version 2
$ErrorActionPreference = 'Stop'

function Fail([string]$msg) {
    Write-Host "ERROR: $msg"
    exit 1
}

function Find-DbContainers {
    $found = @(docker ps --filter 'label=com.docker.compose.service=db' --format '{{.Names}}')
    if ($LASTEXITCODE -ne 0) { Fail 'docker no responde (Docker Desktop esta apagado?). Este script no lo arranca.' }
    return @($found | Where-Object { $_ -and $_.Trim() -ne '' })
}

if (-not (Test-Path -LiteralPath $File)) { Fail "no existe $File" }
$File = (Resolve-Path -LiteralPath $File).Path
$shaFile = "$File.sha256"
if (Test-Path -LiteralPath $shaFile) {
    $want = ((Get-Content -LiteralPath $shaFile -TotalCount 1) -split '\s+')[0].ToLower()
    $have = (Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash.ToLower()
    if ($want -ne $have) { Fail 'el SHA-256 del archivo no coincide con su .sha256: la copia esta danada o no es la original.' }
    Write-Host 'SHA-256 comprobado.'
}
else {
    Write-Host 'AVISO: no hay .sha256 junto al archivo; no se puede comprobar su integridad.'
}

# Guion que corre dentro del contenedor que recibe la copia.
$bash = @'
set -euo pipefail
in="$1"
export MYSQL_PWD="${MARIADB_ROOT_PASSWORD:-${MYSQL_ROOT_PASSWORD:-}}"
client="$(command -v mariadb || command -v mysql)"
gzip -t "$in"
creates="$(gunzip -c "$in" | grep -c '^CREATE TABLE' || true)"
dbs="$(gunzip -c "$in" | sed -n 's/^CREATE DATABASE .*`\([^`]*\)`.*/\1/p' | sort -u | tr '\n' ' ')"
[ -n "$dbs" ] || { echo "la copia no contiene CREATE DATABASE" >&2; exit 3; }
t0="$(date +%s)"
gunzip -c "$in" | "$client" --protocol=socket -uroot
t1="$(date +%s)"
list=""
for d in $dbs; do list="$list'$d',"; done
list="${list%,}"
tables="$("$client" --protocol=socket -uroot -N -B -e "SELECT COUNT(*) FROM information_schema.tables WHERE table_schema IN ($list) AND table_type='BASE TABLE'")"
for d in $dbs; do
  n="$("$client" --protocol=socket -uroot -N -B -e "SELECT COUNT(*) FROM information_schema.tables WHERE table_schema='$d' AND table_type='BASE TABLE'")"
  rows=0
  for t in $("$client" --protocol=socket -uroot -N -B -e "SELECT table_name FROM information_schema.tables WHERE table_schema='$d' AND table_type='BASE TABLE'"); do
    c="$("$client" --protocol=socket -uroot -N -B -e "SELECT COUNT(*) FROM \`$d\`.\`$t\`")"
    rows=$((rows + c))
  done
  echo "DBO_RESTORE_DB $d tables=$n rows=$rows"
done
echo "DBO_RESTORE_OK in_dump=$creates restored=$tables seconds=$((t1 - t0))"
[ "$creates" = "$tables" ] || { echo "el numero de tablas restauradas no coincide con el de la copia" >&2; exit 4; }
'@

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$tmpScript = Join-Path $env:TEMP "dbo-restore-$stamp.sh"
[IO.File]::WriteAllText($tmpScript, $bash.Replace("`r`n", "`n"), (New-Object Text.UTF8Encoding($false)))

function Invoke-Load([string]$target) {
    docker cp $tmpScript "${target}:/tmp/dbo-restore.sh" | Out-Null
    if ($LASTEXITCODE -ne 0) { Fail "no se pudo copiar el guion al contenedor $target." }
    docker cp $File "${target}:/tmp/dbo-restore.sql.gz" | Out-Null
    if ($LASTEXITCODE -ne 0) { Fail "no se pudo copiar la copia al contenedor $target." }
    $out = @(docker exec $target bash /tmp/dbo-restore.sh /tmp/dbo-restore.sql.gz)
    $rc = $LASTEXITCODE
    docker exec $target rm -f /tmp/dbo-restore.sql.gz /tmp/dbo-restore.sh | Out-Null
    foreach ($line in $out) { if ($line -like 'DBO_RESTORE_*') { Write-Host "  $line" } }
    if ($rc -ne 0) { Fail "la carga fallo en $target (codigo $rc; ver el mensaje de mariadb arriba)." }
}

try {
    if ($Mode -eq 'Test') {
        if ($Image -eq '') {
            $live = Find-DbContainers
            if ($live.Count -ge 1) { $Image = (docker inspect -f '{{.Config.Image}}' $live[0]) }
            if ($Image -eq '' -or $Image -eq $null) { $Image = 'mariadb:10.11' }
        }
        $name = "dbo-restore-test-$stamp"
        $pw = [guid]::NewGuid().ToString('N') + [guid]::NewGuid().ToString('N')
        Write-Host "Ensayo en un contenedor temporal ($Image, sin red): $name"
        docker run -d --rm --name $name --network none -e "MARIADB_ROOT_PASSWORD=$pw" $Image | Out-Null
        if ($LASTEXITCODE -ne 0) { Fail 'no se pudo arrancar el contenedor de ensayo.' }
        try {
            $ready = $false
            for ($i = 1; $i -le 60; $i++) {
                Start-Sleep -Seconds 2
                docker exec $name healthcheck.sh --connect --innodb_initialized | Out-Null
                if ($LASTEXITCODE -eq 0) { $ready = $true; break }
                if ($i % 10 -eq 0) { Write-Host "  esperando a MariaDB ($($i * 2) s)..." }
            }
            if (-not $ready) { Fail 'el MariaDB de ensayo no estuvo listo en 120 s.' }
            Invoke-Load $name
            Write-Host 'Ensayo correcto: la copia se restaura entera. La base de datos viva no se ha tocado.'
        }
        finally {
            docker rm -f -v $name | Out-Null
        }
    }
    else {
        if ($ConfirmRestore -cne 'RESTAURAR') { Fail 'falta -ConfirmRestore RESTAURAR. Esta operacion borra y recrea las tres bases.' }
        $db = $Container
        if ($db -eq '') {
            $live = Find-DbContainers
            if ($live.Count -eq 0) { Fail 'no hay ningun contenedor del servicio "db" en marcha. Este script no lo arranca.' }
            if ($live.Count -gt 1) { Fail ('hay varios contenedores "db": ' + ($live -join ', ') + '. Indica uno con -Container.') }
            $db = $live[0]
        }
        $project = (docker inspect -f '{{ index .Config.Labels "com.docker.compose.project" }}' $db)
        if ($project -and $project -ne '<no value>') {
            $others = @(docker ps --filter "label=com.docker.compose.project=$project" --format '{{.Names}}' | Where-Object { $_ -and $_ -ne $db })
            if ($others.Count -gt 0) {
                Fail ('hay servidores en marcha que usan la base de datos: ' + ($others -join ', ') + '. Detenlos antes de restaurar.')
            }
        }
        else {
            Write-Host 'AVISO: el contenedor no pertenece a un proyecto compose; no se puede comprobar que los servidores esten detenidos.'
        }
        if (-not $SkipSafetyBackup) {
            Write-Host 'Copia de seguridad previa del estado actual...'
            & (Join-Path $PSScriptRoot 'dbo-db-backup.ps1') -Container $db
            if ($LASTEXITCODE -ne 0) { Fail 'la copia previa fallo; no se restaura.' }
        }
        Write-Host "Restaurando $File en $db..."
        Invoke-Load $db
        Write-Host 'Restauracion terminada. Arranca los servidores cuando quieras.'
    }
}
finally {
    Remove-Item -LiteralPath $tmpScript -Force -ErrorAction SilentlyContinue
}

exit 0
