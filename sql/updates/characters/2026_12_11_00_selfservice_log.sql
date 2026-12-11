-- mod_selfservice: audit trail for the player rescue commands (.stuck / .rez).
-- One row per use, written asynchronously by the character DB worker, so the
-- web panel can show who rescued themselves and when without reading game logs.
-- Idempotent.

CREATE TABLE IF NOT EXISTS `character_selfservice_log` (
  `id` int unsigned NOT NULL AUTO_INCREMENT,
  `accountId` int unsigned NOT NULL DEFAULT '0' COMMENT 'auth.account.id',
  `guid` int unsigned NOT NULL DEFAULT '0' COMMENT 'characters.guid',
  `name` varchar(64) NOT NULL DEFAULT '' COMMENT 'character name at the time of use',
  `action` varchar(16) NOT NULL DEFAULT '' COMMENT 'stuck | rez',
  `detail` varchar(64) NOT NULL DEFAULT '' COMMENT 'graveyard, homebind, ghost, sickness ...',
  `createdAt` int unsigned NOT NULL DEFAULT '0' COMMENT 'unix timestamp',
  PRIMARY KEY (`id`),
  KEY `idx_account_created` (`accountId`, `createdAt`),
  KEY `idx_guid_created` (`guid`, `createdAt`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='Self-service command audit';
