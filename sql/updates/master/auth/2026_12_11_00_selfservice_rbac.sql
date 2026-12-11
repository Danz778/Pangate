-- mod_selfservice: player rescue commands (.stuck / .rez) for realms without
-- staff online. Both are SEC_PLAYER commands, so they are linked to role 199
-- (Player Commands) which every security level inherits. Local ids 1348/1349
-- keep rbac::RBAC.h untouched, same approach as 1346 (.playerbots bot) and
-- 1347 (votekick). Idempotent.

INSERT INTO `rbac_permissions` (`id`, `name`) VALUES
    (1348, 'Command: stuck'),
    (1349, 'Command: rez')
ON DUPLICATE KEY UPDATE `name` = VALUES(`name`);

INSERT INTO `rbac_linked_permissions` (`id`, `linkedId`) VALUES
    (199, 1348),
    (199, 1349)
ON DUPLICATE KEY UPDATE `linkedId` = VALUES(`linkedId`);
