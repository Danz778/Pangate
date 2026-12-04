-- mod_hunter_pet_vendor SQL
-- Run this on your world database to add the hunter pet vendor NPC.
-- Default entry: 900001. Change it if you prefer another ID.

SET @ENTRY := 900001;
SET @MODEL := 0; -- set to a display/model id if desired, else 0 for default

-- Create creature_template if not exists (minimal fields)
INSERT INTO `creature_template` (`entry`, `name`, `subname`, `IconName`, `gossip_menu_id`, `minlevel`, `maxlevel`, `faction`, `npcflag`, `speed_walk`, `speed_run`, `scale`, `rank`, `dmgschool`, `BaseAttackTime`, `RangeAttackTime`, `BaseVariance`, `RangeVariance`, `unit_class`, `unit_flags`, `type`, `type_flags`, `lootid`, `pickpocketloot`, `skinloot`, `resistance1`, `resistance2`, `resistance3`, `resistance4`, `resistance5`, `resistance6`, `spell1`, `spell2`, `spell3`, `spell4`, `spell5`, `spell6`, `spell7`, `spell8`, `PetSpellDataId`, `VehicleId`, `mingold`, `maxgold`, `AIName`, `MovementType`, `HoverHeight`, `HealthModifier`, `ManaModifier`, `ArmorModifier`, `DamageModifier`, `ExperienceModifier`, ` RacialLeader`, `movementId`, `RegenHealth`, `MechanicImmuneMask`, `flags_extra`, `ScriptName`, `VerifiedBuild`) VALUES
(@ENTRY, 'Hunter Pet Vendor', 'Pets for gold', NULL, 0, 80, 80, 35, 1, 1.0, 1.0, 1.0, 0, 0, 2000, 2000, 1.0, 1.0, 1, 0, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 0, 0, 1, 0, 0, 'npc_hunter_pet_vendor', 0)
ON DUPLICATE KEY UPDATE `name`=VALUES(`name`), `subname`=VALUES(`subname`), `ScriptName`=VALUES(`ScriptName`);

-- Spawn the vendor near a home/teleporter location (example: Stormwind). Adjust coordinates as needed.
-- Replace map, position_x, position_y, position_z, orientation with your desired home/teleporter location.
INSERT INTO `creature` (`guid`, `id`, `map`, `zone`, `area`, `spawnMask`, `phaseMask`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawndist`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`, `CreateObject`, `Comment`) VALUES
(900001, @ENTRY, 0, 1519, 1519, 1, 1, @MODEL, 0, -8833.0, 628.0, 94.0, 0.0, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0, 'Hunter Pet Vendor near Stormwind home/teleporter')
ON DUPLICATE KEY UPDATE `id`=VALUES(`id`), `map`=VALUES(`map`), `position_x`=VALUES(`position_x`), `position_y`=VALUES(`position_y`), `position_z`=VALUES(`position_z`), `orientation`=VALUES(`orientation`);

-- Optional: If your teleporter uses gossip menus and you want a direct option, you can add a gossip_menu_option row.
-- This is commented out by default because the vendor has its own script-based gossip.
-- INSERT INTO `gossip_menu_option` (`menu_id`, `id`, `option_icon`, `option_text`, `option_id`, `npc_option_npcflag`, `action_menu_id`, `action_poi_id`, `box_coded`, `box_money`, `box_text`, `ScriptId`, `VerifiedBuild`) VALUES
-- (0, 1, 0, 'Buy Hunter Pet', 1, 1, 0, 0, 0, 0, '', 0, 0)
-- ON DUPLICATE KEY UPDATE `option_text`=VALUES(`option_text`);