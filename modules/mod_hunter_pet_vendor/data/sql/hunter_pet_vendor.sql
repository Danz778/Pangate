-- mod_hunter_pet_vendor SQL
-- Run this on your world database to add the hunter pet vendor NPC.
-- Default entry: 900001. Change it if you prefer another ID.
--
-- Columns follow this core's 5.4.8 schema: models live in
-- creature_template_model, and creature spawns use zoneId/areaId/wander_distance.

SET @ENTRY := 900001;
SET @GUID  := 900001;
SET @MODEL := 49; -- human male display; change to any valid CreatureDisplayInfo id

-- Create/update the vendor template (minimal columns; the rest use table defaults).
INSERT INTO `creature_template`
(`entry`, `name`, `subname`, `minlevel`, `maxlevel`, `faction`, `npcflag`, `speed_walk`, `speed_run`, `scale`, `unit_class`, `unit_flags`, `type`, `ScriptName`, `flags_extra`)
VALUES
(@ENTRY, 'Hunter Pet Vendor', 'Pets for gold', 80, 80, 35, 1, 1.0, 1.14286, 1.0, 1, 0, 7, 'npc_hunter_pet_vendor', 0)
ON DUPLICATE KEY UPDATE `name` = VALUES(`name`), `subname` = VALUES(`subname`), `ScriptName` = VALUES(`ScriptName`);

-- This core reads models from creature_template_model, not creature_template.modelid*.
DELETE FROM `creature_template_model` WHERE `CreatureID` = @ENTRY;
INSERT INTO `creature_template_model`
(`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`, `VerifiedBuild`)
VALUES
(@ENTRY, 0, @MODEL, 1, 1, 0);

-- Spawn the vendor near Stormwind. Adjust map/zone/area/coordinates as needed.
-- If guid @GUID is already used by another creature, change @GUID: the INSERT
-- fails instead of overwriting that spawn.
DELETE FROM `creature` WHERE `guid` = @GUID AND `id` = @ENTRY;
INSERT INTO `creature`
(`guid`, `id`, `map`, `zoneId`, `areaId`, `spawnMask`, `phaseMask`, `modelid`, `equipment_id`, `position_x`, `position_y`, `position_z`, `orientation`, `spawntimesecs`, `spawntimesecs_max`, `wander_distance`, `currentwaypoint`, `curhealth`, `curmana`, `MovementType`, `npcflag`, `unit_flags`, `dynamicflags`, `ScriptName`, `VerifiedBuild`)
VALUES
(@GUID, @ENTRY, 0, 1519, 1519, 1, 1, 0, 0, -8833.0, 628.0, 94.0, 0.0, 300, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0);

-- Optional: If your teleporter uses gossip menus and you want a direct option, you can add a gossip_menu_option row.
-- This is commented out by default because the vendor has its own script-based gossip.
-- INSERT INTO `gossip_menu_option` (`menu_id`, `id`, `option_icon`, `option_text`, `option_id`, `npc_option_npcflag`, `action_menu_id`, `action_poi_id`, `box_coded`, `box_money`, `box_text`, `ScriptId`, `VerifiedBuild`) VALUES
-- (0, 1, 0, 'Buy Hunter Pet', 1, 1, 0, 0, 0, 0, '', 0, 0)
-- ON DUPLICATE KEY UPDATE `option_text`=VALUES(`option_text`);
