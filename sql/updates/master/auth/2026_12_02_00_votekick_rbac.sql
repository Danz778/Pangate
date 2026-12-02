-- Vote kick (.votekick / .voteyes / .voteno) is a player command (SEC_PLAYER).
-- Permission 1347 is linked to role 199 (Player Commands), which every security
-- level inherits. A local id in src/server/scripts/Custom/vote_kick.cpp keeps
-- RBAC.h untouched (same approach as permission 1346 for ".playerbots bot").
-- Idempotent.
INSERT INTO `rbac_permissions` (`id`, `name`) VALUES
    (1347, 'Command: votekick') ON DUPLICATE KEY UPDATE `name` = VALUES(`name`);
INSERT INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
    (199, 1347) ON DUPLICATE KEY UPDATE `linkedId` = VALUES(`linkedId`);
