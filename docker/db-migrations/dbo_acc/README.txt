Migraciones de dbo_acc. docker/mysql/initdb/10-dbo-schemas.sh aplica cada *.sql de esta carpeta en orden de nombre, despues de cargar DboServer/Database/dbo_acc.sql.

No poner aqui scripts de reversion (DROP). La reversion de char_wheel esta en DboServer/Database/scripts/revert_char_wheel.sql.
