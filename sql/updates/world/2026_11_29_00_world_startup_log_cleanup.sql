-- Startup log cleanup: resolves DB errors reported by worldserver at load time.
-- Idempotent: safe to run multiple times.

-- item_loot_template: pet supply bags and treasure caches (2026_10_04_87) are
-- openable only with ITEM_FLAG_HAS_LOOT (4). Their loot rows already exist.
UPDATE `item_template` SET `Flags` = `Flags` | 4
  WHERE `entry` IN (89125, 93146, 93147, 93148, 93149, 94207, 98095, 98134, 98546, 104014)
    AND (`Flags` & 4) = 0;

-- creature_loot_template: Galleon (62346) points to a loot id with no loot rows.
UPDATE `creature_template` SET `lootid` = 0 WHERE `entry` = 62346 AND `lootid` = 62346;

-- gameobject_loot_template: data1 is the lootId for CHEST (3) and FISHINGHOLE (25).
UPDATE `gameobject_template` SET `data1` = 0
  WHERE `type` IN (3, 25) AND `data1` IN (220196, 221776, 218197, 218577);

-- game_event: holidays 442 and 443 have no Date/Duration in Holidays.dbc.
UPDATE `game_event` SET `holidayStage` = 0
  WHERE `holiday` IN (442, 443) AND `holidayStage` <> 0;

-- UNIT_NPC_FLAG_SPELLCLICK (0x01000000) without any npc_spellclick_spells row.
UPDATE `creature_template` SET `npcflag` = `npcflag` & ~0x01000000
  WHERE `entry` = 37927 AND (`npcflag` & 0x01000000) <> 0;

-- Teleporter Turtle (900010) was created without unit_class.
UPDATE `creature_template` SET `unit_class` = 1 WHERE `entry` = 900010 AND `unit_class` = 0;

-- spell_gen_pet_calculate: spells 19591, 61013, 61017 do not exist in Spell.dbc.
DELETE FROM `spell_script_names`
  WHERE `spell_id` IN (19591, 61013, 61017) AND `ScriptName` = 'spell_gen_pet_calculate';

-- linked_respawn: drop rows whose creature/gameobject side no longer exists.
-- linkType: 0 creature->creature, 1 creature->GO, 2 GO->GO, 3 GO->creature.
DELETE lr FROM `linked_respawn` lr WHERE
    (lr.`linkType` IN (0, 1) AND NOT EXISTS (SELECT 1 FROM `creature` c WHERE c.`guid` = lr.`guid`))
 OR (lr.`linkType` IN (2, 3) AND NOT EXISTS (SELECT 1 FROM `gameobject` g WHERE g.`guid` = lr.`guid`))
 OR (lr.`linkType` IN (0, 3) AND NOT EXISTS (SELECT 1 FROM `creature` c WHERE c.`guid` = lr.`linkedGuid`))
 OR (lr.`linkType` IN (1, 2) AND NOT EXISTS (SELECT 1 FROM `gameobject` g WHERE g.`guid` = lr.`linkedGuid`));

-- vehicle_template_accessory: accessories are skipped unless the vehicle has
-- npc_spellclick_spells. 46598 is Ride Vehicle (present in Spell.dbc).
DELETE FROM `npc_spellclick_spells`
  WHERE `npc_entry` IN (57464, 65476, 65477) AND `spell_id` = 46598;
INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) VALUES
(57464, 46598, 0, 0),
(65476, 46598, 0, 0),
(65477, 46598, 0, 0);
