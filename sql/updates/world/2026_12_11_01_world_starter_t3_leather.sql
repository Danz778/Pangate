-- Starter T3 armor: mail and plate copies become leather so every class can
-- equip them at level 1. Mail/Plate proficiency is only learned at level 40,
-- so the originals kept showing "requires level 40" for hunters, shamans,
-- warriors, paladins and death knights.
--
-- Cloth sets (Priest, Mage, Warlock) stay cloth: cloth classes cannot wear
-- leather. Rings, trinkets and weapons are not touched; the item sets keep
-- their 8/8 bonus because the entries stay the same.
--
-- Idempotent. Undo: set subclass back to 3 for the mail and 4 for the plate
-- entries (see 2026_12_11_00_world_starter_t3_gear.sql for the item ranges).

UPDATE `item_template`
SET `subclass` = 2
WHERE `entry` BETWEEN 932416 AND 932519
  AND `class` = 4
  AND `subclass` IN (3, 4);
