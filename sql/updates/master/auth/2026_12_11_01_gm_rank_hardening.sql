-- ============================================================
-- GM rank hardening (anti-abuse / anti-exploit)
--
-- Runs after 2026_12_04_00_gm_rank7_rbac.sql and tightens what each
-- in-game rank can actually do. The rank chain (2000 -> 2001 -> ... ->
-- 2006) is untouched; only the link from 2006 to the console-only role
-- 2015 is cut, so RBAC management stays console-only.
--
-- Prerequisite: 2026_12_04_00_gm_rank7_rbac.sql must have created the
-- rank roles (2000-2015) first. Links to a missing role are ignored by
-- AccountMgr::LoadRBAC (logged in sql.sql) instead of crashing.
--
-- What changed:
--   Rank 1 (Trial GM)  : no teleport/pull, kick, freeze or mute; those
--                        move to rank 2 (moderation) and rank 3 (travel).
--                        Matches the "support/tickets/chat" spec.
--   Rank 3 (Gamemaster): can still add/change spawns, but permanent
--                        deletion (.gobject delete, .npc add delete) moves
--                        to rank 5.
--   Rank 4 (Senior GM) : legacy role 197 no longer leaks economy,
--                        paid-service and server-tool commands:
--                        .account set gmlevel, .send money/mail, paid
--                        character services, .learn all, .pet create,
--                        .ahbot, .itemdelete/.removeitem, warden and
--                        mmap toggles, .titles set/add/remove.
--                        Those are re-granted at rank 5/6 where they belong.
--   Rank 6 (Admin)     : owns the restricted commands above, still bounded
--                        by the core lower-security checks.
--   Rank 0 (Player)    : custom self-service commands stay on role 199.
--
-- Idempotent: safe to re-run (DELETE + INSERT IGNORE).
-- If the 2026_12_04_00 file is re-run manually afterwards, run this file
-- again so the rank 1/3/4 removals are re-applied (that SQL rebuilds
-- 2000-2015 and would otherwise restore the old grants).
-- ============================================================

-- ------------------------------------------------------------
-- 0) RBAC management must never be reachable in-game.
--    - role 196 (Administrator) must not hold any `rbac` command id;
--    - role 2015 (Console Commands) must not be linked from the rank
--      chain, otherwise an in-game gmlevel 7 account could run
--      "`.rbac account grant`" and escalate itself to any permission.
--    The real console bypasses RBAC (ChatHandler::HasPermission returns
--    true when there is no session), so 2015 stays as documentation only.
-- ------------------------------------------------------------
DELETE FROM `rbac_linked_permissions`
WHERE `id` = 196 AND `linkedId` IN (200,201,202,203,204,205,206);

DELETE FROM `rbac_linked_permissions`
WHERE `id` = 2006 AND `linkedId` = 2015;

-- ------------------------------------------------------------
-- 1) Rank 1 (2014): support/tickets/chat only.
--    - teleports (.go/.appear/.recall) -> rank 3 (2012)
--    - kick/freeze/mute                -> rank 2 (2011)
--    - announce/notify/whispers        -> rank 3 (2012)
--    - IGNORE_LOWER_SECURITY_CHECK     -> removed
-- ------------------------------------------------------------
DELETE FROM `rbac_linked_permissions`
WHERE `id` = 2014 AND `linkedId` IN
    (47, 377, 490, 520, 462, 466, 467, 468, 469, 470, 471,
     504, 510, 512, 515, 531, 532,
     -- .go subcommands: the root (377) alone is not enough, the core
     -- checks each subcommand id, so drop them here as well.
     1000, 1001, 1002, 1003, 1004, 1005, 1006, 1007, 1008);

INSERT IGNORE INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
    (2011,504),(2011,510),(2011,512),(2011,515),(2011,531),(2011,532),
    (2012,377),(2012,490),(2012,520),(2012,528),
    (2012,462),(2012,466),(2012,467),(2012,468),(2012,469),(2012,470),(2012,471),
    (2012,1000),(2012,1001),(2012,1002),(2012,1003),(2012,1004),
    (2012,1005),(2012,1006),(2012,1007),(2012,1008);

-- ------------------------------------------------------------
-- 2) Destructive spawn removal: rank 5+ only.
--    Rank 3/4 keep add/move/set but cannot delete permanent spawns.
-- ------------------------------------------------------------
DELETE FROM `rbac_linked_permissions`
WHERE `id` IN (2012, 197) AND `linkedId` IN (391, 576, 577);

INSERT IGNORE INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
    (2013,391),(2013,576),(2013,577);

-- ------------------------------------------------------------
-- 3) Rank 4 (role 197, only reachable through 2003): strip the
--    economy / paid-service / server-tool surface:
--      .send mail/message/money, paid character services (customize/
--      faction/race/rename/deleted/changeclass) and gender change,
--      .account set gmlevel, .ahbot, .itemdelete/.removeitem,
--      server-wide mmap toggles, warden toggles, title grants,
--      .pet create, .learn all, debug tools, .pdump/.cheat.
-- ------------------------------------------------------------
DELETE FROM `rbac_linked_permissions`
WHERE `id` = 197 AND `linkedId` IN (
    485, 486, 487,
    274, 275, 276, 277, 284, 550, 1065, 1067, 1068,
    1046, 1054,
    1213, 1214,
    1222, 1223, 1224, 1225, 1226, 1227, 1228, 1229, 1230, 1231, 1233, 1234,
    1332, 1334, 1335, 1336, 1337, 1338, 1340, 1341, 1342,
    762, 764, 765, 766,
    480, 1147, 1148, 1149, 1150,
    301, 311,
    1071, 1072);

-- Rank 5 (Lead GM / 2013): destructive + debug helpers.
INSERT IGNORE INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
    (2013,301),(2013,311),
    (2013,1213),(2013,1214),
    (2013,480),
    (2013,1147),(2013,1148),(2013,1149),(2013,1150);

-- Rank 6 (Administrator / 196): economy, paid services, server tools.
INSERT IGNORE INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
    (196,485),(196,486),(196,487),
    (196,274),(196,275),(196,276),(196,277),(196,284),(196,550),
    (196,1065),(196,1067),(196,1068),
    (196,1046),(196,1054),
    (196,762),(196,764),(196,765),(196,766),
    (196,1222),(196,1223),(196,1224),(196,1225),(196,1226),(196,1227),
    (196,1228),(196,1229),(196,1230),(196,1231),(196,1233),(196,1234),
    (196,1332),(196,1334),(196,1335),(196,1336),(196,1337),(196,1338),
    (196,1340),(196,1341),(196,1342);

-- ------------------------------------------------------------
-- 4) Rank 0 (player) custom commands stay available on role 199.
-- ------------------------------------------------------------
INSERT IGNORE INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
    (195,199),
    (199,1346),(199,1347),(199,1348),(199,1349);

-- ------------------------------------------------------------
-- 5) Realm-wide defaults. The original rank SQL used
--    "DELETE ... WHERE secId BETWEEN 1 AND 7" which also wiped
--    per-realm (realmId != -1) overrides. Only touch realmId = -1
--    here so a multi-realm setup keeps its own defaults.
-- ------------------------------------------------------------
DELETE FROM `rbac_default_permissions`
WHERE `secId` BETWEEN 1 AND 7 AND `realmId` = -1;

INSERT IGNORE INTO `rbac_default_permissions` (`secId`, `permissionId`, `realmId`) VALUES
    (0,195,-1),
    (1,2000,-1),
    (2,2001,-1),
    (3,2002,-1),
    (4,2003,-1),
    (5,2004,-1),
    (6,2005,-1),
    (7,2006,-1);

-- ------------------------------------------------------------
-- Verification (run manually, not executed by the updater):
--
--   SELECT r.id AS role_id, p.name AS role_name, COUNT(*) AS grants
--   FROM rbac_linked_permissions r
--   JOIN rbac_permissions p ON p.id = r.id
--   WHERE r.id IN (195,199,196,197,2000,2001,2002,2003,2004,2005,2006,2011,2012,2013,2014,2015)
--   GROUP BY r.id, p.name ORDER BY r.id;
--
--   -- must return 0 rows (no in-game role may hold rbac management):
--   SELECT * FROM rbac_linked_permissions
--   WHERE linkedId BETWEEN 200 AND 206 AND id <> 2015;
--
--   -- must return 0 rows (console role not reachable in-game):
--   SELECT * FROM rbac_linked_permissions WHERE id = 2006 AND linkedId = 2015;
-- ------------------------------------------------------------
