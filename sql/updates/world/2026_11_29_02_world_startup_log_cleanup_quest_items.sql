-- Startup log cleanup, part 2: quest items and broken quests.
-- Idempotent: safe to run multiple times.

-- Quest items present in Item.db2 but missing from item_template (quest objectives 29046, 29048,
-- 29056, 29466, 29554, 32470, 32475). Class 12 = Quest, bonding 4 = Quest bind.
INSERT INTO `item_template`
(`entry`, `class`, `subclass`, `name`, `displayid`, `Quality`, `Flags`, `InventoryType`, `ItemLevel`, `RequiredLevel`, `maxcount`, `stackable`, `bonding`, `Material`, `Description`)
VALUES
(68674, 12, 0, 'Steelback''s Claw',     4808,   1, 0, 0, 1, 0, 0, 1, 4, 0, ''),
(68676, 12, 0, 'Grumpfin',             920,    1, 0, 0, 1, 0, 0, 1, 4, 0, ''),
(68680, 12, 0, 'Coconut',              20921,  1, 0, 0, 1, 0, 0, 1, 4, 0, ''),
(71961, 12, 0, 'Plump Frog',           66265,  1, 0, 0, 1, 0, 0, 1, 4, 0, ''),
(73366, 12, 0, 'Waterlogged Scrap',    36571,  1, 0, 0, 1, 0, 0, 1, 4, 0, ''),
(93396, 12, 0, 'Zandalari Offering',   119811, 1, 0, 0, 1, 0, 0, 1, 4, 0, ''),
(93660, 12, 0, 'Thunder-Laced Egg',    119884, 1, 0, 0, 1, 0, 0, 1, 4, 0, '')
ON DUPLICATE KEY UPDATE `entry` = `entry`;

-- Broken quests: 11997 (placeholder, creatures 99418/100290 not in Creature.db2)
-- and 10794 (item 113135 not in Item.db2).
DELETE FROM `quest_objective`       WHERE `QuestID` IN (11997, 10794);
DELETE FROM `quest_poi_points`      WHERE `QuestID` IN (11997, 10794);
DELETE FROM `quest_poi`             WHERE `QuestID` IN (11997, 10794);
DELETE FROM `quest_request_items`   WHERE `ID` IN (11997, 10794);
DELETE FROM `quest_offer_reward`    WHERE `ID` IN (11997, 10794);
DELETE FROM `quest_template_addon`  WHERE `ID` IN (11997, 10794);
DELETE FROM `quest_template`        WHERE `ID` IN (11997, 10794);

-- npc_trainer / npc_vendor rows pointing to creature templates that do not exist.
DELETE FROM `npc_trainer` WHERE `entry` NOT IN (SELECT `entry` FROM `creature_template`);
DELETE FROM `npc_vendor`  WHERE `entry` NOT IN (SELECT `entry` FROM `creature_template`);
