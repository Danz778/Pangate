-- ============================================================
-- Server Guardian audit log (world DB)
-- Logs automatic actions taken by Server Guardian (kick/ban).
-- source column distinguishes SYSTEM (core auto-action) from GM (manual, if hooked later).
-- ============================================================
CREATE TABLE IF NOT EXISTS `guardian_log` (
  `id` bigint unsigned NOT NULL AUTO_INCREMENT,
  `guid` int unsigned NOT NULL COMMENT 'Player GUID low',
  `name` varchar(64) NOT NULL COMMENT 'Player name at time of action',
  `account` int unsigned NOT NULL COMMENT 'Account id',
  `action` tinyint unsigned NOT NULL COMMENT '0=log, 1=kick, 2=kick+banIP',
  `source` varchar(16) NOT NULL DEFAULT 'SYSTEM' COMMENT 'SYSTEM = core auto-action, GM = manual GM kick/ban',
  `reports` int unsigned NOT NULL COMMENT 'Total anticheat reports at action time',
  `reason` varchar(255) NOT NULL COMMENT 'Reason / cheat type summary',
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  KEY `idx_guardian_log_guid` (`guid`),
  KEY `idx_guardian_log_created` (`created_at`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
