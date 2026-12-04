-- ============================================================
-- GM rank display names for the 7-level ladder (world DB)
--
-- Language.h keeps the legacy LANG_ICORE_ACC_* ids, but their text now
-- follows the new rank names used by `cs_gm.cpp` (SendGMInGame) and
-- `.server plimit`:
--   1 Trial GM, 2 Junior GM, 3 Gamemaster,
--   4 Senior GM, 5 Lead GM, 6 Administrator
-- Rank 0 is a normal player and rank 7 is console-only, so neither is shown.
--
-- INSERT ... ON DUPLICATE KEY UPDATE keeps this safe on installs where the
-- rows already exist (older world dumps) and on fresh ones where they do not.
-- ============================================================

INSERT INTO `trinity_string` (`entry`, `content_default`) VALUES
(11016, '[Trial GM] '),
(11017, '[Junior GM] '),
(11018, '[Gamemaster] '),
(11019, '[Senior GM] '),
(11020, '[Lead GM] '),
(11021, '[Administrator] ')
ON DUPLICATE KEY UPDATE `content_default` = VALUES(`content_default`);

-- Takes effect after a worldserver restart.
-- ROLLBACK: restore the previous content_default values for 11016-11021.
