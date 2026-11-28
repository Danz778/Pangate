-- Teleporter pet: companion item (Turtle Egg model) that summons creature 900010 running npc_world_teleporter (emo_teleporter.cpp).
-- Every newly created character receives the item through playercreateinfo_item (race 0, class 0 = all races and classes).
-- Idempotent: safe to run multiple times.
DELETE FROM `creature_template` WHERE `entry` = 900010;
INSERT INTO `creature_template` (`entry`, `name`, `subname`, `minlevel`, `maxlevel`, `faction`, `npcflag`, `speed_walk`, `speed_run`, `scale`, `unit_flags`, `type`, `ScriptName`, `flags_extra`) VALUES
(900010, 'Teleporter Turtle', 'Teleporter', 90, 90, 35, 1, 1, 1.14286, 1, 2, 8, 'npc_world_teleporter', 2);

DELETE FROM `creature_template_model` WHERE `CreatureID` = 900010;
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`, `VerifiedBuild`) VALUES
(900010, 0, 14659, 1, 1, 0);

DELETE FROM `item_template` WHERE `entry` = 900010;
INSERT INTO `item_template` (`entry`, `class`, `subclass`, `name`, `displayid`, `Quality`, `Flags`, `BuyCount`, `BuyPrice`, `SellPrice`, `InventoryType`, `AllowableClass`, `AllowableRace`, `ItemLevel`, `RequiredLevel`, `maxcount`, `stackable`, `bonding`, `description`, `MaxDurability`, `Material`, `flagsCustom`) VALUES
(900010, 15, 2, 'Teleporter Turtle Egg', 18048, 1, 0, 1, 0, 0, 0, -1, -1, 1, 0, 1, 1, 0, 'Summons a Teleporter Turtle. Click it to travel to any location for 1 gold.', 0, 0, 0);

DELETE FROM `item_script_names` WHERE `Id` = 900010;
INSERT INTO `item_script_names` (`Id`, `ScriptName`) VALUES
(900010, 'item_teleporter_pet');

DELETE FROM `playercreateinfo_item` WHERE `race` = 0 AND `class` = 0 AND `itemid` = 900010;
INSERT INTO `playercreateinfo_item` (`race`, `class`, `itemid`, `amount`) VALUES
(0, 0, 900010, 1);
