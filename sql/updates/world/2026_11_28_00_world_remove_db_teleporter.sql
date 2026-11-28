-- Remove the DB-based (SmartAI) world teleporter NPC (entry 190000, gossip 50000-50008, rune gameobject 194394).
-- All teleport destinations now live in npc_world_teleporter (src/server/scripts/Custom/emo_teleporter.cpp).
-- npc_text 300000-300004 is kept: the C++ script still uses those texts.
-- Idempotent: safe to run multiple times.

DELETE FROM `smart_scripts` WHERE `entryorguid` = 190000 AND `source_type` = 0;

DELETE FROM `creature` WHERE `id1` = 190000;
DELETE FROM `creature_template_addon` WHERE `entry` = 190000;
DELETE FROM `creature_template_model` WHERE `CreatureID` = 190000;
DELETE FROM `creature_template` WHERE `entry` = 190000;

DELETE FROM `gameobject` WHERE `id` = 194394 AND `guid` >= 200000;

DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` IN (14, 15) AND `SourceGroup` BETWEEN 50000 AND 50008;
DELETE FROM `gossip_menu_option` WHERE `MenuID` BETWEEN 50000 AND 50008;
DELETE FROM `gossip_menu` WHERE `MenuID` BETWEEN 50000 AND 50008;
