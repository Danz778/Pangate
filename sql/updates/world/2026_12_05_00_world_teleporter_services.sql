-- Teleporter services follow-up:
--   * the teleporter companion (900010) becomes a bird ("Teleporter Pet"), not a turtle;
--   * the teleporter also summons the transmogrification NPC (190011).
-- Idempotent: safe to run multiple times.

-- 900010: parrot model (CreatureDisplayInfo 5207) instead of the sea turtle (14659).
UPDATE `creature_template`
SET `name` = 'Teleporter Pet',
    `subname` = 'Teleporter'
WHERE `entry` = 900010;

DELETE FROM `creature_template_model` WHERE `CreatureID` = 900010;
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`, `VerifiedBuild`) VALUES
(900010, 0, 5207, 1, 1, 0);

UPDATE `item_template`
SET `name` = 'Teleporter Egg',
    `description` = 'Summons a Teleporter Pet. Click it to travel to any location for 1 gold.'
WHERE `entry` = 900010;

-- Force the client to re-request the item record after the rename.
DELETE FROM `hotfix_data` WHERE `entry` = 900010 AND `type` IN (1344507586, 2442913102);
INSERT INTO `hotfix_data` (`entry`, `type`, `hotfixDate`) VALUES
(900010, 1344507586, '2026-12-05 00:00:00'), -- Item.db2
(900010, 2442913102, '2026-12-05 00:00:00'); -- Item-sparse.db2

-- 190011: transmogrification NPC summoned by the teleporter service.
DELETE FROM `creature_template` WHERE `entry` = 190011;
INSERT INTO `creature_template`
(`entry`, `name`, `subname`, `minlevel`, `maxlevel`, `faction`, `npcflag`, `speed_walk`, `speed_run`, `scale`, `unit_class`, `unit_flags`, `type`, `ScriptName`, `flags_extra`) VALUES
(190011, 'Transmogrification', 'Transmogrifier', 90, 90, 35, 1, 1, 1.14286, 1, 1, 0, 7, 'npc_transmogrifier', 0);

DELETE FROM `creature_template_model` WHERE `CreatureID` = 190011;
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`, `VerifiedBuild`) VALUES
(190011, 0, 19646, 1, 1, 0); -- ethereal Warpweaver model
