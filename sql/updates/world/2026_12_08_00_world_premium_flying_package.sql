-- #980 (2026-12-08): Premium mount shop packages.
--
-- Each premium mount product (400-405, added by
-- 2026_12_03_00_world_wowtoken_shop_fix.sql) also mails a Pandaria flying
-- licence token (item 110020). Using the token learns Wisdom of the Four Winds
-- (115913) and Artisan Riding (300), the 5.4.8 Pandaria flight gate
-- (Player::IsKnowHowFlyIn), so one purchase = mount + flight. Cloud Serpent
-- Riding (130487) is included too, because the Heavenly Jade Cloud Serpent
-- package needs that licence.
--
-- Prices: 40/45/50 -> 51/47/53 (Cloud Serpent 405 stays 60); the package now
-- includes the flying skill, so the price covers both.
--
-- Mount spell ids: nothing new is needed. The mount is still the reins item
-- (94228/94230/94229/94231/95564/87775) mailed in the same bundle, so the
-- player learns the mount the normal way.
--
-- Idempotent.

-- =====================================================================
-- 1. Prices (the price lives only in battle_pay_product)
-- =====================================================================
UPDATE `battle_pay_product` SET `price` = 51 WHERE `id` IN (400, 401); -- Cobalt, Amber
UPDATE `battle_pay_product` SET `price` = 47 WHERE `id` IN (402, 403); -- Slate, Jade
UPDATE `battle_pay_product` SET `price` = 53 WHERE `id` = 404;         -- Golden Primal

-- Package description now mentions the included flying licence (title stays
-- under battle_pay_product.title varchar(50)).
UPDATE `battle_pay_product`
SET `description` = 'Premium mount + Pandaria flying licence (Wisdom of the Four Winds, level 85+). Bind on pickup.'
WHERE `id` BETWEEN 400 AND 405;

UPDATE `battle_pay_entry`
SET `description` = 'Premium mount + Pandaria flying licence (Wisdom of the Four Winds, level 85+). Bind on pickup.'
WHERE `id` BETWEEN 500 AND 505;

-- =====================================================================
-- 2. Flying licence item 110020 (row copied from the level-up token so every
--    item_template column keeps a sane 5.4.8 value)
-- =====================================================================
DELETE FROM `item_template` WHERE `entry` = 110020;
INSERT INTO `item_template` (`entry`, `class`, `subclass`, `SoundOverrideSubclass`, `name`, `displayid`, `Quality`, `Flags`, `FlagsExtra`, `Flags3`, `Unk430_1`, `Unk430_2`, `BuyCount`, `BuyPrice`, `SellPrice`, `InventoryType`, `AllowableClass`, `AllowableRace`, `ItemLevel`, `RequiredLevel`, `RequiredSkill`, `RequiredSkillRank`, `requiredspell`, `requiredhonorrank`, `RequiredCityRank`, `RequiredReputationFaction`, `RequiredReputationRank`, `maxcount`, `stackable`, `ContainerSlots`, `stat_type1`, `stat_value1`, `stat_unk1_1`, `stat_unk2_1`, `stat_type2`, `stat_value2`, `stat_unk1_2`, `stat_unk2_2`, `stat_type3`, `stat_value3`, `stat_unk1_3`, `stat_unk2_3`, `stat_type4`, `stat_value4`, `stat_unk1_4`, `stat_unk2_4`, `stat_type5`, `stat_value5`, `stat_unk1_5`, `stat_unk2_5`, `stat_type6`, `stat_value6`, `stat_unk1_6`, `stat_unk2_6`, `stat_type7`, `stat_value7`, `stat_unk1_7`, `stat_unk2_7`, `stat_type8`, `stat_value8`, `stat_unk1_8`, `stat_unk2_8`, `stat_type9`, `stat_value9`, `stat_unk1_9`, `stat_unk2_9`, `stat_type10`, `stat_value10`, `stat_unk1_10`, `stat_unk2_10`, `ScalingStatDistribution`, `ScalingStatValue`, `DamageType`, `delay`, `RangedModRange`, `spellid_1`, `spelltrigger_1`, `spellcharges_1`, `spellcooldown_1`, `spellcategory_1`, `spellcategorycooldown_1`, `spellid_2`, `spelltrigger_2`, `spellcharges_2`, `spellcooldown_2`, `spellcategory_2`, `spellcategorycooldown_2`, `spellid_3`, `spelltrigger_3`, `spellcharges_3`, `spellcooldown_3`, `spellcategory_3`, `spellcategorycooldown_3`, `spellid_4`, `spelltrigger_4`, `spellcharges_4`, `spellcooldown_4`, `spellcategory_4`, `spellcategorycooldown_4`, `spellid_5`, `spelltrigger_5`, `spellcharges_5`, `spellcooldown_5`, `spellcategory_5`, `spellcategorycooldown_5`, `bonding`, `description`, `PageText`, `LanguageID`, `PageMaterial`, `startquest`, `lockid`, `Material`, `sheath`, `RandomProperty`, `RandomSuffix`, `itemset`, `MaxDurability`, `area`, `Map`, `BagFamily`, `TotemCategory`, `socketColor_1`, `socketContent_1`, `socketColor_2`, `socketContent_2`, `socketColor_3`, `socketContent_3`, `socketBonus`, `GemProperties`, `ArmorDamageModifier`, `duration`, `ItemLimitCategory`, `HolidayId`, `StatScalingFactor`, `CurrencySubstitutionId`, `CurrencySubstitutionCount`, `RequiredDisenchantSkill`, `flagsCustom`) VALUES
(110020,0,1,-1,"Pandaria Flying Licence",99832,4,64,0,0,1,1,1,0,0,0,-1,-1,1,32,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,12883,0,-1,0,4,60000,0,0,0,-1,0,-1,0,0,0,-1,0,-1,0,0,0,-1,0,-1,0,0,0,-1,0,-1,1,"Grants Wisdom of the Four Winds and Artisan Riding, unlocking flight in Pandaria. Requires level 85.",0,0,0,0,0,4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0);

-- The script does the level check, with a friendly message instead of the
-- client's "requires level" error.
UPDATE `item_template` SET `RequiredLevel` = 0, `BuyPrice` = 0, `SellPrice` = 0 WHERE `entry` = 110020;

DELETE FROM `item_script_names` WHERE `Id` = 110020;
INSERT INTO `item_script_names` (`Id`, `ScriptName`) VALUES (110020, 'battle_pay_service_pandaria_flying');

-- =====================================================================
-- 3. Add the licence token to every premium mount package (one bundle)
-- =====================================================================
DELETE FROM `battle_pay_product_items` WHERE `id` BETWEEN 406 AND 411;
INSERT INTO `battle_pay_product_items` (`id`, `itemId`, `count`, `productId`) VALUES
(406, 110020, 1, 400),
(407, 110020, 1, 401),
(408, 110020, 1, 402),
(409, 110020, 1, 403),
(410, 110020, 1, 404),
(411, 110020, 1, 405);
