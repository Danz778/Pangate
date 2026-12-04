-- ============================================================
-- GM rank ladder: 0 player, 1-6 in-game ranks, 7 console (auth DB)
--
-- Ranks (low -> high):
--   1 Trial GM     - support/tickets/chat, no teleport/summon/admin
--   2 Junior GM    - + ban/unban/deserter family
--   3 Gamemaster   - + event/spawn/quest/teleport/waypoints
--   4 Senior GM    - + normal GM command role (197)
--   5 Lead GM      - + debug/cheat/pdump
--   6 Administrator- + administrator command role (196)
--   7 Console      - rank 6 + RBAC management (real console bypasses RBAC)
--
-- All rank logic lives in RBAC (no per-rank code in the core). The core only
-- knows the numeric security levels; every command still goes through
-- WorldSession::HasPermission.
-- ============================================================

-- ------------------------------------------------------------
-- Role definitions (idempotent, no REPLACE: it would cascade-delete links)
-- ------------------------------------------------------------
INSERT INTO `rbac_permissions` (`id`, `name`) VALUES
(2000, 'Role: Sec Level Trial GM (rank 1)'),
(2001, 'Role: Sec Level Junior GM (rank 2)'),
(2002, 'Role: Sec Level Gamemaster (rank 3)'),
(2003, 'Role: Sec Level Senior GM (rank 4)'),
(2004, 'Role: Sec Level Lead GM (rank 5)'),
(2005, 'Role: Sec Level Administrator (rank 6)'),
(2006, 'Role: Sec Level Console (rank 7)'),
(2011, 'Role: Junior GM Commands'),
(2012, 'Role: Gamemaster Commands'),
(2013, 'Role: Lead GM Commands'),
(2014, 'Role: Trial GM Commands'),
(2015, 'Role: Console Commands')
ON DUPLICATE KEY UPDATE `name` = VALUES(`name`);

-- ------------------------------------------------------------
-- Linked permissions
-- ------------------------------------------------------------
DELETE FROM `rbac_linked_permissions` WHERE `id` IN (2000,2001,2002,2003,2004,2005,2006,2011,2012,2013,2014,2015);

-- RBAC grant/list is console-only: remove it from the normal administrator role
-- so the highest in-game rank cannot grant itself rank-7 permissions.
DELETE FROM `rbac_linked_permissions` WHERE `id` = 196 AND `linkedId` IN (202,203,204,205,206);

-- Role 197 (core Gamemaster) still contains the parent .pdump/.cheat commands.
-- Remove them so Senior GM (rank 4) cannot use them; Lead GM (rank 5) gets
-- both the parent ids and the subcommands through role 2013 below.
DELETE FROM `rbac_linked_permissions` WHERE `id` = 197 AND `linkedId` IN (1071,1072);

-- Sec level chain: each rank inherits the previous one, then adds its own set.
INSERT INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
(2000, 195), (2000, 2014),
(2001, 2000), (2001, 2011),
(2002, 2001), (2002, 2012),
(2003, 2002), (2003, 197),
(2004, 2003), (2004, 2013),
(2005, 2004), (2005, 196),
(2006, 2005), (2006, 2015);

-- Console-only commands (in-game security level 7; the real console bypasses RBAC).
INSERT INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
(2015, 202), (2015, 203), (2015, 204), (2015, 205), (2015, 206);

-- Rank 1 (Trial GM): staff permissions + chat/ticket/info commands only.
INSERT INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
(2014,1),(2014,2),(2014,9),(2014,11),(2014,13),(2014,14),(2014,15),(2014,16),(2014,17),(2014,18),(2014,19),(2014,20),(2014,22),(2014,23),(2014,25),(2014,26),(2014,27),(2014,28),(2014,29),(2014,30),(2014,31),(2014,32),(2014,33),(2014,34),(2014,35),(2014,36),(2014,37),(2014,38),(2014,39),(2014,40),(2014,41),(2014,44),(2014,46),(2014,47),(2014,51),(2014,632),
(2014,371),(2014,372),(2014,374),(2014,375),(2014,376),(2014,377),(2014,412),(2014,413),(2014,415),(2014,430),(2014,431),(2014,432),(2014,462),(2014,466),(2014,467),(2014,468),(2014,469),(2014,470),(2014,471),(2014,490),(2014,504),(2014,510),(2014,512),(2014,515),(2014,520),(2014,531),(2014,532),(2014,742),(2014,744),(2014,745),(2014,746),(2014,747),(2014,749),(2014,751),(2014,752),(2014,754),(2014,755),(2014,756),(2014,759),(2014,760),
(2014,1000),(2014,1001),(2014,1002),(2014,1003),(2014,1004),(2014,1005),(2014,1006),(2014,1007),(2014,1008),
(2014,1017),(2014,1018),(2014,1019),(2014,1020),(2014,1021),(2014,1022),(2014,1023),(2014,1024),(2014,1025),(2014,1026),(2014,1027),(2014,1028),(2014,1029),(2014,1030),(2014,1031),(2014,1032),(2014,1033),(2014,1034),(2014,1035),(2014,1036);

-- Rank 2 (Junior GM): ban/unban + deserter management.
INSERT INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
(2011,239),(2011,240),(2011,241),(2011,242),(2011,243),(2011,244),(2011,245),(2011,246),(2011,247),(2011,248),(2011,249),(2011,250),(2011,251),(2011,252),(2011,253),(2011,254),(2011,255),(2011,256),
(2011,341),(2011,342),(2011,343),(2011,344),(2011,345),(2011,346),(2011,347);

-- Rank 3 (Gamemaster): world events, temporary spawns, quests, teleport and waypoints.
INSERT INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
(2012,367),(2012,368),(2012,369),(2012,370),
(2012,387),(2012,388),(2012,389),(2012,390),(2012,391),(2012,392),(2012,393),(2012,394),(2012,395),(2012,396),(2012,397),(2012,398),(2012,399),
(2012,571),(2012,572),(2012,573),(2012,574),(2012,575),(2012,576),(2012,577),(2012,578),(2012,579),(2012,580),(2012,581),(2012,582),(2012,583),(2012,584),(2012,585),(2012,586),(2012,587),(2012,588),(2012,589),(2012,590),(2012,591),(2012,592),(2012,593),(2012,594),(2012,595),(2012,596),(2012,597),(2012,598),(2012,599),(2012,600),(2012,601),
(2012,602),(2012,603),(2012,604),(2012,605),(2012,606),
(2012,737),(2012,738),(2012,739),(2012,740),(2012,741),
(2012,767),(2012,768),(2012,769),(2012,770),(2012,771),(2012,772),(2012,773),(2012,774),
(2012,856),(2012,857),(2012,858),(2012,859),(2012,860),(2012,861),(2012,862),(2012,863),(2012,864),(2012,865),
(2012,884),(2012,885);

-- Rank 5 (Lead GM): debug/cheat/pdump tools only (never on lower ranks).
INSERT INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
(2013,288),(2013,289),(2013,290),(2013,291),(2013,292),(2013,293),(2013,294),(2013,295),(2013,296),(2013,297),(2013,298),(2013,299),(2013,300),(2013,301),(2013,302),(2013,303),(2013,304),(2013,305),(2013,306),(2013,307),(2013,308),(2013,309),(2013,310),(2013,311),(2013,312),(2013,313),(2013,314),(2013,315),(2013,316),(2013,317),(2013,318),(2013,319),(2013,320),(2013,321),(2013,322),(2013,323),(2013,324),(2013,325),(2013,326),(2013,327),(2013,328),(2013,329),(2013,330),(2013,331),(2013,332),(2013,333),(2013,334),(2013,335),(2013,336),(2013,337),(2013,338),(2013,339),(2013,340),(2013,400),(2013,499),(2013,836),(2013,841),(2013,852),(2013,855),(2013,870),(2013,871),(2013,872),(2013,874),(2013,878),(2013,879),(2013,880),(2013,1071),(2013,1072);

-- ------------------------------------------------------------
-- Default permissions per security level (realm-wide)
-- ------------------------------------------------------------
DELETE FROM `rbac_default_permissions` WHERE `secId` BETWEEN 1 AND 7;
INSERT INTO `rbac_default_permissions` (`secId`, `permissionId`, `realmId`) VALUES
(1, 2000, -1),
(2, 2001, -1),
(3, 2002, -1),
(4, 2003, -1),
(5, 2004, -1),
(6, 2005, -1),
(7, 2006, -1);

-- ------------------------------------------------------------
-- One-time remap of legacy account_access.gmlevel
--   1 Moderator -> 1     (Trial GM)
--   2 Gamemaster -> 3    (new Gamemaster)
--   3 Administrator -> 6 (Administrator)
--   4 Console -> 7
-- The marker table keeps the remap from running twice.
-- ------------------------------------------------------------
CREATE TABLE IF NOT EXISTS `_gm_rank_migration_marker` (
  `id` tinyint unsigned NOT NULL,
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb3;

SET @gm_rank_remap = (SELECT COUNT(*) FROM `_gm_rank_migration_marker` WHERE `id` = 1) = 0;

UPDATE `account_access`
SET `gmlevel` = CASE
    WHEN `gmlevel` = 2 THEN 3
    WHEN `gmlevel` = 3 THEN 6
    WHEN `gmlevel` = 4 THEN 7
    WHEN `gmlevel` > 4 THEN 7
    ELSE `gmlevel`
END
WHERE @gm_rank_remap = 1;

INSERT IGNORE INTO `_gm_rank_migration_marker` (`id`) VALUES (1);
