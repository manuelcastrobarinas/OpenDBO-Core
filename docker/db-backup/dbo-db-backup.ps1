<#
.SYNOPSIS
  Copia de seguridad de las bases de OpenDBO (dbo_acc, dbo_char, dbo_log) del contenedor MariaDB.

.DESCRIPTION
  Hace un volcado logico con mariadb-dump --single-transaction dentro del contenedor "db" del compose
  (una sola instantanea para las tres bases, sin bloquear a los servidores), lo comprime, lo comprueba
  (gzip -t), lo saca al equipo con docker cp y guarda su SHA-256. Rota las copias antiguas.

  No arranca ni detiene nada: el contenedor de la base de datos tiene que estar ya en marcha.
  La clave de root no sale del contenedor: el volcado usa la variable MARIADB_ROOT_PASSWORD que el
  contenedor ya tiene. Este script no la lee, no la escribe y no la imprime.

  El archivo contiene DROP DATABASE / CREATE DATABASE de las tres bases (--add-drop-database): al
  restaurarlo deja las bases exactamente como estaban. Ver dbo-db-restore.ps1.

  Las cuentas de aplicacion (<DBO_DB_USER>_acc, _char, _log) no van en el volcado; se recrean con
  docker/mysql/initdb/20-dbo-users.sh.

.PARAMETER Container
  Nombre del contenedor de MariaDB. Vacio = se busca el del servicio "db" de compose. Si hay mas de
  uno hay que indicarlo.

.PARAMETER Destination
  Carpeta del equipo donde se guardan las copias. Por defecto %USERPROFILE%\dbo-backups.
  No usar una carpeta dentro del repositorio.

.PARAMETER CopyTo
  Segunda carpeta (otro disco, unidad de red) a la que se copia el archivo. Opcional.
  Las copias incluyen los hash de las claves de las cuentas: decidir con cuidado a donde van.

.PARAMETER Keep
  Numero de copias que se conservan en cada carpeta. Por defecto 14.

.PARAMETER MinFreeGB
  Espacio libre minimo en la unidad de destino para empezar. Por defecto 2.

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File docker\db-backup\dbo-db-backup.ps1

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File docker\db-backup\dbo-db-backup.ps1 -CopyTo E:\dbo-backups -Keep 30

.NOTES
  Tarea programada diaria (ejemplo, a las 05:00):
    schtasks /Create /TN "OpenDBO backup" /SC DAILY /ST 05:00 /TR "powershell -NoProfile -ExecutionPolicy Bypass -File C:\ruta\OpenDBO-Core\docker\db-backup\dbo-db-backup.ps1"
  Codigos de salida: 0 correcto; 1 error (el mensaje dice cual).
#>
[CmdletBinding()]
param(
    [string]$Container = '',
    [string]$Destination = (Join-Path $env:USERPROFILE 'dbo-backups'),
    [string]$CopyTo = '',
    [int]$Keep = 14,
    [int]$MinFreeGB = 2
)

Set-StrictMode -Version 2
$ErrorActionPreference = 'Stop'

function Fail([string]$msg) {
    Write-Host "ERROR: $msg"
    exit 1
}

function Find-DbContainer([string]$name) {
    if ($name -ne '') { return $name }
    $found = @(docker ps --filter 'label=com.docker.compose.service=db' --format '{{.Names}}')
    if ($LASTEXITCODE -ne 0) { Fail 'docker no responde (Docker Desktop esta apagado?). Este script no lo arranca.' }
    $found = @($found | Where-Object { $_ -and $_.Trim() -ne '' })
    if ($found.Count -eq 0) { Fail 'no hay ningun contenedor del servicio "db" en marcha. Este script no lo arranca.' }
    if ($found.Count -gt 1) { Fail ('hay varios contenedores "db": ' + ($found -join ', ') + '. Indica uno con -Container.') }
    return $found[0]
}

function Remove-OldBackups([string]$dir, [int]$keep) {
    $files = @(Get-ChildItem -Path $dir -Filter 'dbo-*.sql.gz' -File | Sort-Object Name -Descending)
    if ($files.Count -le $keep) { return 0 }
    $old = $files[$keep..($files.Count - 1)]
    foreach ($f in $old) {
        Remove-Item -LiteralPath $f.FullName -Force
        $sha = $f.FullName + '.sha256'
        if (Test-Path -LiteralPath $sha) { Remove-Item -LiteralPath $sha -Force }
    }
    return $old.Count
}

if ($Keep -lt 1) { Fail '-Keep tiene que ser 1 o mas.' }

$db = Find-DbContainer $Container

New-Item -ItemType Directory -Force -Path $Destination | Out-Null
$Destination = (Resolve-Path -LiteralPath $Destination).Path
$drive = (Get-Item -LiteralPath $Destination).PSDrive
if ($drive -and $drive.Free -ne $null) {
    $freeGB = [math]::Round($drive.Free / 1GB, 1)
    if ($freeGB -lt $MinFreeGB) { Fail "solo quedan $freeGB GB libres en $($drive.Name): (minimo $MinFreeGB). No se hace la copia." }
}

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$name = "dbo-$stamp.sql.gz"
$inContainer = "/tmp/$name"
$hostFile = Join-Path $Destination $name

# Guion que corre dentro del contenedor. Sin comillas dobles de PowerShell: se copia como archivo.
$bash = @'
set -euo pipefail
out="$1"
export MYSQL_PWD="${MARIADB_ROOT_PASSWORD:-${MYSQL_ROOT_PASSWORD:-}}"
dump="$(command -v mariadb-dump || command -v mysqldump)"
client="$(command -v mariadb || command -v mysql)"
acc="${DBO_DB_ACC:-dbo_acc}"; char="${DBO_DB_CHAR:-dbo_char}"; log="${DBO_DB_LOG:-dbo_log}"
where="table_schema IN ('$acc','$char','$log') AND table_type='BASE TABLE'"
tables="$("$client" --protocol=socket -uroot -N -B -e "SELECT COUNT(*) FROM information_schema.tables WHERE $where")"
noninno="$("$client" --protocol=socket -uroot -N -B -e "SELECT COUNT(*) FROM information_schema.tables WHERE $where AND engine<>'InnoDB'")"
trap 'rm -f "$out"' ERR
"$dump" --protocol=socket -uroot --single-transaction --quick --routines --triggers --events --hex-blob \
  --add-drop-database --databases "$acc" "$char" "$log" | gzip -c > "$out"
gzip -t "$out"
creates="$(gunzip -c "$out" | grep -c '^CREATE TABLE' || true)"
echo "DBO_BACKUP_OK tables=$tables in_dump=$creates non_innodb=$noninno bytes=$(stat -c %s "$out")"
'@

$tmpScript = Join-Path $env:TEMP "dbo-backup-$stamp.sh"
[IO.File]::WriteAllText($tmpScript, $bash.Replace("`r`n", "`n"), (New-Object Text.UTF8Encoding($false)))

$started = Get-Date
try {
    docker cp $tmpScript "${db}:/tmp/dbo-backup.sh" | Out-Null
    if ($LASTEXITCODE -ne 0) { Fail "no se pudo copiar el guion al contenedor $db." }

    $out = @(docker exec $db bash /tmp/dbo-backup.sh $inContainer)
    if ($LASTEXITCODE -ne 0) { Fail 'el volcado fallo dentro del contenedor (ver el mensaje de mariadb-dump arriba).' }
    $ok = @($out | Where-Object { $_ -like 'DBO_BACKUP_OK*' })
    if ($ok.Count -ne 1) { Fail 'el volcado no confirmo que termino bien.' }

    docker cp "${db}:$inContainer" $hostFile | Out-Null
    if ($LASTEXITCODE -ne 0) { Fail 'no se pudo sacar el archivo del contenedor.' }
}
finally {
    docker exec $db rm -f $inContainer /tmp/dbo-backup.sh | Out-Null
    Remove-Item -LiteralPath $tmpScript -Force -ErrorAction SilentlyContinue
}

$size = (Get-Item -LiteralPath $hostFile).Length
if ($size -lt 1024) { Fail "el archivo $hostFile es demasiado pequeno ($size bytes)." }
$hash = (Get-FileHash -LiteralPath $hostFile -Algorithm SHA256).Hash.ToLower()
[IO.File]::WriteAllText("$hostFile.sha256", "$hash  $name`n", (New-Object Text.UTF8Encoding($false)))

$removed = Remove-OldBackups $Destination $Keep
$secs = [math]::Round(((Get-Date) - $started).TotalSeconds, 1)

Write-Host "Copia hecha: $hostFile"
Write-Host "  $($ok[0])"
Write-Host "  tamano $size bytes, SHA-256 $hash, $secs s, contenedor $db"
Write-Host "  copias antiguas borradas en $Destination`: $removed (se conservan $Keep)"
if ($ok[0] -notmatch 'non_innodb=0( |$)') {
    Write-Host '  AVISO: hay tablas que no son InnoDB; la instantanea de esas tablas no es atomica si los servidores escriben durante la copia.'
}

if ($CopyTo -ne '') {
    New-Item -ItemType Directory -Force -Path $CopyTo | Out-Null
    Copy-Item -LiteralPath $hostFile -Destination $CopyTo -Force
    Copy-Item -LiteralPath "$hostFile.sha256" -Destination $CopyTo -Force
    $copied = Join-Path $CopyTo $name
    $hash2 = (Get-FileHash -LiteralPath $copied -Algorithm SHA256).Hash.ToLower()
    if ($hash2 -ne $hash) { Fail "la copia en $CopyTo no coincide con el original." }
    $removed2 = Remove-OldBackups $CopyTo $Keep
    Write-Host "  segunda copia: $copied (comprobada; antiguas borradas: $removed2)"
}

exit 0
