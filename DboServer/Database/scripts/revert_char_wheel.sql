-- =====================================================================
-- revert_char_wheel.sql
--
-- PURPOSE:
--   Drops dbo_acc.char_wheel. Does not touch accounts, shortcuts or any
--   other table. Slot configuration stored in char_wheel is lost.
--
--   This file is NOT under docker/db-migrations/: initdb applies every
--   *.sql in that folder, and a DROP must never run on first start.
--
-- USAGE:
--   mysql -u root -p dbo_acc < revert_char_wheel.sql
-- =====================================================================

DROP TABLE IF EXISTS `char_wheel`;
