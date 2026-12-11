-- Starter T3 gear for newly created characters (no box, no loot settings).
-- Copies the vanilla Naxxramas T3 sets (armor + ring) plus one trinket and one
-- class weapon at entry + 910000, lowers RequiredLevel to 1, and grants the
-- class-appropriate pieces through playercreateinfo_item (race 0 = all races).
-- Only affects characters created after this update is applied.
-- Re-runnable: deletes previous copies/grants first.
-- Undo:
--   DELETE FROM `item_template` WHERE `entry` BETWEEN 932400 AND 933300 AND `name` LIKE 'Starter %';
--   DELETE FROM `playercreateinfo_item` WHERE `race` = 0 AND `itemid` BETWEEN 932400 AND 933300;
--   DELETE FROM `playercreateinfo_skills` WHERE `classMask` = 512 AND `skill` = 473;

DELETE FROM `playercreateinfo_item` WHERE `race` = 0 AND `itemid` BETWEEN 932400 AND 933300;
DELETE FROM `item_template` WHERE `entry` BETWEEN 932400 AND 933300 AND `name` LIKE 'Starter %';

-- ---------------------------------------------------------------------------
-- T3 armor sets (8 pieces each). itemset kept so the 8/8 set bonus still works.
-- ---------------------------------------------------------------------------
DROP TEMPORARY TABLE IF EXISTS `_starter_t3_armor`;
CREATE TEMPORARY TABLE `_starter_t3_armor`
SELECT * FROM `item_template`
WHERE (`entry` BETWEEN 22416 AND 22423)   -- Dreadnaught (Warrior)
   OR (`entry` BETWEEN 22424 AND 22431)   -- Redemption (Paladin)
   OR (`entry` BETWEEN 22436 AND 22443)   -- Cryptstalker (Hunter)
   OR (`entry` BETWEEN 22464 AND 22471)   -- Earthshatter (Shaman)
   OR (`entry` BETWEEN 22476 AND 22483)   -- Bonescythe (Rogue)
   OR (`entry` BETWEEN 22488 AND 22495)   -- Dreamwalker (Druid)
   OR (`entry` BETWEEN 22496 AND 22503)   -- Frostfire (Mage)
   OR (`entry` BETWEEN 22504 AND 22511)   -- Plagueheart (Warlock)
   OR (`entry` BETWEEN 22512 AND 22519);  -- Faith (Priest)

UPDATE `_starter_t3_armor` SET
    `AllowableClass` = CASE `itemset`
        WHEN 523 THEN 33    -- Warrior + Death Knight
        WHEN 528 THEN 2     -- Paladin
        WHEN 530 THEN 4     -- Hunter
        WHEN 527 THEN 64    -- Shaman
        WHEN 524 THEN 520   -- Rogue + Monk
        WHEN 521 THEN 1024  -- Druid
        WHEN 526 THEN 128   -- Mage
        WHEN 529 THEN 256   -- Warlock
        WHEN 525 THEN 16    -- Priest
        ELSE `AllowableClass`
    END,
    `RequiredLevel` = 1,
    `RequiredSkill` = 0,
    `RequiredSkillRank` = 0,
    `RequiredSpell` = 0,
    `RequiredHonorRank` = 0,
    `RequiredCityRank` = 0,
    `RequiredReputationFaction` = 0,
    `RequiredReputationRank` = 0,
    `name` = CONCAT('Starter ', `name`);
UPDATE `_starter_t3_armor` SET `entry` = `entry` + 910000;
INSERT INTO `item_template` SELECT * FROM `_starter_t3_armor`;
DROP TEMPORARY TABLE `_starter_t3_armor`;

-- ---------------------------------------------------------------------------
-- T3 rings (9 class rings).
-- ---------------------------------------------------------------------------
DROP TEMPORARY TABLE IF EXISTS `_starter_t3_ring`;
CREATE TEMPORARY TABLE `_starter_t3_ring`
SELECT * FROM `item_template`
WHERE `entry` IN (23059,23060,23061,23062,23063,23064,23065,23066,23067);

UPDATE `_starter_t3_ring` SET
    `AllowableClass` = CASE `entry`
        WHEN 23059 THEN 33    -- Ring of the Dreadnaught (Warrior + DK)
        WHEN 23066 THEN 2     -- Ring of Redemption (Paladin)
        WHEN 23067 THEN 4     -- Ring of the Cryptstalker (Hunter)
        WHEN 23065 THEN 64    -- Ring of the Earthshatterer (Shaman)
        WHEN 23060 THEN 520   -- Bonescythe Ring (Rogue + Monk)
        WHEN 23064 THEN 1024  -- Ring of the Dreamwalker (Druid)
        WHEN 23062 THEN 128   -- Frostfire Ring (Mage)
        WHEN 23063 THEN 256   -- Plagueheart Ring (Warlock)
        WHEN 23061 THEN 16    -- Ring of Faith (Priest)
        ELSE `AllowableClass`
    END,
    `RequiredLevel` = 1,
    `RequiredSkill` = 0,
    `RequiredSkillRank` = 0,
    `RequiredSpell` = 0,
    `RequiredHonorRank` = 0,
    `RequiredCityRank` = 0,
    `RequiredReputationFaction` = 0,
    `RequiredReputationRank` = 0,
    `name` = CONCAT('Starter ', `name`);
UPDATE `_starter_t3_ring` SET `entry` = `entry` + 910000;
INSERT INTO `item_template` SELECT * FROM `_starter_t3_ring`;
DROP TEMPORARY TABLE `_starter_t3_ring`;

-- ---------------------------------------------------------------------------
-- Trinkets: 23041 Slayer's Crest (melee), 23046 Restrained Essence (caster).
-- ---------------------------------------------------------------------------
DROP TEMPORARY TABLE IF EXISTS `_starter_t3_trinket`;
CREATE TEMPORARY TABLE `_starter_t3_trinket`
SELECT * FROM `item_template` WHERE `entry` IN (23041,23046);

UPDATE `_starter_t3_trinket` SET
    `AllowableClass` = -1,
    `RequiredLevel` = 1,
    `RequiredSkill` = 0,
    `RequiredSkillRank` = 0,
    `RequiredSpell` = 0,
    `RequiredHonorRank` = 0,
    `RequiredCityRank` = 0,
    `RequiredReputationFaction` = 0,
    `RequiredReputationRank` = 0,
    `name` = CONCAT('Starter ', `name`);
UPDATE `_starter_t3_trinket` SET `entry` = `entry` + 910000;
INSERT INTO `item_template` SELECT * FROM `_starter_t3_trinket`;
DROP TEMPORARY TABLE `_starter_t3_trinket`;

-- ---------------------------------------------------------------------------
-- Weapons (one per class/role).
-- ---------------------------------------------------------------------------
DROP TEMPORARY TABLE IF EXISTS `_starter_t3_weapon`;
CREATE TEMPORARY TABLE `_starter_t3_weapon`
SELECT * FROM `item_template`
WHERE `entry` IN (22798,22812,22802,22799,22691,23242);

UPDATE `_starter_t3_weapon` SET
    `AllowableClass` = CASE `entry`
        WHEN 22798 THEN 67    -- Might of Menethil, 2H mace (Warrior + Paladin + Shaman)
        WHEN 22812 THEN 4     -- Nerubian Slavemaker, crossbow (Hunter)
        WHEN 22802 THEN 8     -- Kingsfall, dagger (Rogue)
        WHEN 22799 THEN 1424  -- Soulseeker, staff (Priest + Mage + Warlock + Druid)
        WHEN 22691 THEN 32    -- Corrupted Ashbringer, 2H sword (Death Knight)
        WHEN 23242 THEN 512   -- Claw of the Frost Wyrm, fist (Monk)
        ELSE `AllowableClass`
    END,
    `RequiredLevel` = 1,
    `RequiredSkill` = 0,
    `RequiredSkillRank` = 0,
    `RequiredSpell` = 0,
    `RequiredHonorRank` = 0,
    `RequiredCityRank` = 0,
    `RequiredReputationFaction` = 0,
    `RequiredReputationRank` = 0,
    `name` = CONCAT('Starter ', `name`);
UPDATE `_starter_t3_weapon` SET `entry` = `entry` + 910000;
INSERT INTO `item_template` SELECT * FROM `_starter_t3_weapon`;
DROP TEMPORARY TABLE `_starter_t3_weapon`;

-- ---------------------------------------------------------------------------
-- Grant the gear to newly created characters (race 0 = all races).
-- class: 1 Warrior, 2 Paladin, 3 Hunter, 4 Rogue, 5 Priest, 6 Death Knight,
--        7 Shaman, 8 Mage, 9 Warlock, 10 Monk, 11 Druid.
-- ---------------------------------------------------------------------------
INSERT INTO `playercreateinfo_item` (`race`, `class`, `itemid`, `amount`) VALUES
-- Warrior: Dreadnaught + Dreadnaught ring + Slayer's Crest + Might of Menethil
(0, 1, 932416, 1), (0, 1, 932417, 1), (0, 1, 932418, 1), (0, 1, 932419, 1),
(0, 1, 932420, 1), (0, 1, 932421, 1), (0, 1, 932422, 1), (0, 1, 932423, 1),
(0, 1, 933059, 1), (0, 1, 933041, 1), (0, 1, 932798, 1),
-- Paladin: Redemption + Ring of Redemption + Slayer's Crest + Might of Menethil
(0, 2, 932424, 1), (0, 2, 932425, 1), (0, 2, 932426, 1), (0, 2, 932427, 1),
(0, 2, 932428, 1), (0, 2, 932429, 1), (0, 2, 932430, 1), (0, 2, 932431, 1),
(0, 2, 933066, 1), (0, 2, 933041, 1), (0, 2, 932798, 1),
-- Hunter: Cryptstalker + Cryptstalker ring + Slayer's Crest + Nerubian Slavemaker
(0, 3, 932436, 1), (0, 3, 932437, 1), (0, 3, 932438, 1), (0, 3, 932439, 1),
(0, 3, 932440, 1), (0, 3, 932441, 1), (0, 3, 932442, 1), (0, 3, 932443, 1),
(0, 3, 933067, 1), (0, 3, 933041, 1), (0, 3, 932812, 1),
-- Rogue: Bonescythe + Bonescythe Ring + Slayer's Crest + Kingsfall
(0, 4, 932476, 1), (0, 4, 932477, 1), (0, 4, 932478, 1), (0, 4, 932479, 1),
(0, 4, 932480, 1), (0, 4, 932481, 1), (0, 4, 932482, 1), (0, 4, 932483, 1),
(0, 4, 933060, 1), (0, 4, 933041, 1), (0, 4, 932802, 1),
-- Priest: Faith + Ring of Faith + Restrained Essence + Soulseeker
(0, 5, 932512, 1), (0, 5, 932513, 1), (0, 5, 932514, 1), (0, 5, 932515, 1),
(0, 5, 932516, 1), (0, 5, 932517, 1), (0, 5, 932518, 1), (0, 5, 932519, 1),
(0, 5, 933061, 1), (0, 5, 933046, 1), (0, 5, 932799, 1),
-- Death Knight: Dreadnaught + Dreadnaught ring + Slayer's Crest + Corrupted Ashbringer
(0, 6, 932416, 1), (0, 6, 932417, 1), (0, 6, 932418, 1), (0, 6, 932419, 1),
(0, 6, 932420, 1), (0, 6, 932421, 1), (0, 6, 932422, 1), (0, 6, 932423, 1),
(0, 6, 933059, 1), (0, 6, 933041, 1), (0, 6, 932691, 1),
-- Shaman: Earthshatter + Earthshatterer ring + Slayer's Crest + Might of Menethil
(0, 7, 932464, 1), (0, 7, 932465, 1), (0, 7, 932466, 1), (0, 7, 932467, 1),
(0, 7, 932468, 1), (0, 7, 932469, 1), (0, 7, 932470, 1), (0, 7, 932471, 1),
(0, 7, 933065, 1), (0, 7, 933041, 1), (0, 7, 932798, 1),
-- Mage: Frostfire + Frostfire Ring + Restrained Essence + Soulseeker
(0, 8, 932496, 1), (0, 8, 932497, 1), (0, 8, 932498, 1), (0, 8, 932499, 1),
(0, 8, 932500, 1), (0, 8, 932501, 1), (0, 8, 932502, 1), (0, 8, 932503, 1),
(0, 8, 933062, 1), (0, 8, 933046, 1), (0, 8, 932799, 1),
-- Warlock: Plagueheart + Plagueheart Ring + Restrained Essence + Soulseeker
(0, 9, 932504, 1), (0, 9, 932505, 1), (0, 9, 932506, 1), (0, 9, 932507, 1),
(0, 9, 932508, 1), (0, 9, 932509, 1), (0, 9, 932510, 1), (0, 9, 932511, 1),
(0, 9, 933063, 1), (0, 9, 933046, 1), (0, 9, 932799, 1),
-- Monk: Bonescythe + Bonescythe Ring + Slayer's Crest + Claw of the Frost Wyrm
(0, 10, 932476, 1), (0, 10, 932477, 1), (0, 10, 932478, 1), (0, 10, 932479, 1),
(0, 10, 932480, 1), (0, 10, 932481, 1), (0, 10, 932482, 1), (0, 10, 932483, 1),
(0, 10, 933060, 1), (0, 10, 933041, 1), (0, 10, 933242, 1),
-- Druid: Dreamwalker + Dreamwalker ring + Restrained Essence + Soulseeker
(0, 11, 932488, 1), (0, 11, 932489, 1), (0, 11, 932490, 1), (0, 11, 932491, 1),
(0, 11, 932492, 1), (0, 11, 932493, 1), (0, 11, 932494, 1), (0, 11, 932495, 1),
(0, 11, 933064, 1), (0, 11, 933046, 1), (0, 11, 932799, 1);

-- ---------------------------------------------------------------------------
-- Monk has no weapon skill rows at all in this DB; without Fist Weapons the
-- starter fist weapon would be equipped but grant no skill. Only applied when
-- SkillRaceClassInfo.db2 has a Monk/Fist entry.
-- ---------------------------------------------------------------------------
INSERT INTO `playercreateinfo_skills` (`raceMask`, `classMask`, `skill`, `rank`)
SELECT 0, 512, 473, 0 FROM DUAL
WHERE NOT EXISTS (
    SELECT 1 FROM `playercreateinfo_skills` WHERE `classMask` = 512 AND `skill` = 473
);
