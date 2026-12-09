-- #982 (2026-12-03): In-game autobroadcast seed (auth DB)
--
-- World::LoadAutobroadcasts() reads `autobroadcast` from LoginDatabase (the
-- auth DB), so the table and its rows must be seeded here, not in the world DB.
-- realmid = -1 broadcasts on every realm; change it to your realm id to scope it.
-- Idempotent.

CREATE TABLE IF NOT EXISTS `autobroadcast` (
	`realmid` INT NOT NULL DEFAULT '-1',
	`id` TINYINT UNSIGNED NOT NULL AUTO_INCREMENT,
	`weight` TINYINT UNSIGNED NULL DEFAULT '1',
	`text` LONGTEXT NOT NULL COLLATE 'utf8mb4_bin',
	PRIMARY KEY (`id`, `realmid`) USING BTREE
)
COLLATE='utf8mb4_bin'
ENGINE=InnoDB
ROW_FORMAT=DYNAMIC
;

DELETE FROM `autobroadcast` WHERE `realmid` IN (-1, 1) AND `id` BETWEEN 1 AND 5;

INSERT INTO `autobroadcast` (`realmid`, `id`, `weight`, `text`) VALUES
(-1, 1, 1, '[|cffff8000SERVER] World chat enabled: you can talk in the world by typing #world <message>. You now have a way to chat. Check the forum for more chat details.'),
(-1, 2, 1, '[|cffff8000SERVER] Teleporter service is now online. Check the forum for teleporter details.'),
(-1, 3, 1, '[|cffff8000SERVER] Shop / battle pay service is now online. Check the web for item details.'),
(-1, 4, 1, '[|cffff8000SERVER] Bot commands are now online. Check the forum for more command details.'),
(-1, 5, 1, '[|cffff8000SERVER] Vote kick / vote mute / anticheat system updates enabled. Check the forum and news for more info.');
