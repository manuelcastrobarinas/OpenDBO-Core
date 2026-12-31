-- =====================================================================
-- add_char_wheel.sql
--
-- PURPOSE:
--   Adds the char_wheel table (per-account character-wheel slots) to an
--   EXISTING dbo_acc database. Fresh databases created from dbo_acc.sql
--   already have it. Same DDL as
--   docker/db-migrations/dbo_acc/20261230_01_add_char_wheel.sql.
--
-- USAGE:
--   mysql -u root -p dbo_acc < add_char_wheel.sql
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
