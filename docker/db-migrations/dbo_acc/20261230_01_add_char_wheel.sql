-- =====================================================================
-- 20261230_01_add_char_wheel.sql
--
-- PURPOSE:
--   Adds dbo_acc.char_wheel: per-account character-wheel slot config
--   (D66). One row per account. Slot 0 is the login character (fixed
--   principal). Slots 1 and 2 are allies. 0 = empty slot.
--   max_slots defaults to 3 and can grow later.
--
--   CharIDs live in dbo_char.characters.id (other schema): indexed here,
--   not a cross-database FOREIGN KEY. 0 is not a valid character id, so
--   a FK on the slot columns is not used. The server validates ownership
--   on save.
--
-- USAGE (existing database):
--   mysql -u root -p dbo_acc < 20261230_01_add_char_wheel.sql
--
-- Fresh installs: docker/mysql/initdb applies every *.sql in
-- docker/db-migrations/dbo_acc/ after loading DboServer/Database/dbo_acc.sql.
-- The same table is also defined in dbo_acc.sql.
-- =====================================================================

CREATE TABLE IF NOT EXISTS `char_wheel` (
  `account_id` int(10) unsigned NOT NULL COMMENT 'dbo_acc.accounts.id',
  `slot0_char_id` int(10) unsigned NOT NULL DEFAULT 0 COMMENT 'principal fijo = personaje del login; 0 = vacio',
  `slot1_char_id` int(10) unsigned NOT NULL DEFAULT 0 COMMENT 'aliado izquierda; 0 = vacio',
  `slot2_char_id` int(10) unsigned NOT NULL DEFAULT 0 COMMENT 'aliado derecha; 0 = vacio',
  `max_slots` tinyint(3) unsigned NOT NULL DEFAULT 3 COMMENT 'tope de ranuras; 3 por ahora, ampliable',
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `updated_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`account_id`),
  KEY `idx_char_wheel_slot0` (`slot0_char_id`),
  KEY `idx_char_wheel_slot1` (`slot1_char_id`),
  KEY `idx_char_wheel_slot2` (`slot2_char_id`),
  CONSTRAINT `fk_char_wheel_account` FOREIGN KEY (`account_id`) REFERENCES `accounts` (`id`) ON DELETE CASCADE ON UPDATE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
