-- Teleporter Turtle Egg (900010) could not be right-clicked: the item had no
-- on-use spell, so the client never sent CMSG_USE_ITEM and
-- item_teleporter_pet::OnUse never ran. Mirror the shape used by the other
-- scripted items in this DB (110005/110100): dummy on-use spell 12883. The
-- spell is never cast because the item script handles use itself.
-- The hotfix_data rows force the client to re-request Item.db2 and
-- Item-sparse.db2 for 900010 on next login, so it picks up the new spell
-- fields even if it cached the old record.
-- Idempotent: safe to run multiple times.

UPDATE `item_template`
SET `spellid_1`               = 12883,
    `spelltrigger_1`          = 0,
    `spellcharges_1`          = -1,
    `spellcooldown_1`         = 0,
    `spellcategory_1`         = 4,
    `spellcategorycooldown_1` = 60000
WHERE `entry` = 900010;

DELETE FROM `hotfix_data` WHERE `entry` = 900010 AND `type` IN (1344507586, 2442913102);
INSERT INTO `hotfix_data` (`entry`, `type`, `hotfixDate`) VALUES
(900010, 1344507586, '2026-11-30 00:00:00'), -- Item.db2
(900010, 2442913102, '2026-11-30 00:00:00'); -- Item-sparse.db2
