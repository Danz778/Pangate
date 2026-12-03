-- #980 (2026-12-03): Bersihkan sisa data DB yang memunculkan warning di startup worldserver.
--
-- 1. `locales_battle_pay_entry` id 3-6: entry token sudah dihapus oleh
--    2026_12_03_00_world_wowtoken_shop_fix.sql, locale-nya ketinggalan.
-- 2. Quest 2460 punya PrevQuestID = 10794, padahal quest 10794 sudah dihapus oleh
--    2026_11_29_02_world_startup_log_cleanup_quest_items.sql -> kosongkan referensinya.
-- 3. `creature_questender` masih menyimpan quest 10794 untuk entry 3401 -> hapus.
-- 4. `spell_scripts` id 130973 (Powder Round): effect 0 di SpellEffect.dbc = 32
--    (SPELL_EFFECT_TRIGGER_MISSILE), bukan SCRIPT_EFFECT/DUMMY, jadi baris ini tidak
--    pernah dieksekusi core. Datanya juga salah (command 8 = POWER_DRAIN, datalong
--    66200/66203 bukan event id) -> hapus, tidak ada perubahan perilaku.
-- 5. `spell_script_names`: 127650 (rank 1), 127649 (rank 2), 113873 (rank 3) satu chain
--    "Remove Talent" (spell_ranks.first_spell_id = 127650). Pakai id negatif (-127650)
--    supaya core memasang script ke SEMUA rank sekaligus, bukan per-rank (warning
--    "is ranked spell. Perhaps not all ranks are assigned to this script").
-- 6. `wow_token_1/2/5/10`: wow_token.cpp sudah dihapus dari core dan token di shop sudah
--    dibuang (lihat 2026_12_03_00), item 110001-110004 tidak punya handler -> buang
--    ScriptName-nya dari `item_script_names`.
--
-- Idempotent. Undo:
--   UPDATE quest_template_addon SET PrevQuestID = 10794 WHERE ID = 2460;
--   INSERT INTO spell_script_names VALUES (127650,'spell_common_unlearn_talent'),
--     (127649,'spell_common_unlearn_talent'),(113873,'spell_common_unlearn_talent');
--   INSERT INTO item_script_names VALUES (110001,'wow_token_1'),(110002,'wow_token_2'),
--     (110003,'wow_token_5'),(110004,'wow_token_10');

-- 1. Locale battle pay yatim (entry sudah tidak ada)
DELETE l FROM `locales_battle_pay_entry` l
    LEFT JOIN `battle_pay_entry` e ON e.`id` = l.`id`
    WHERE e.`id` IS NULL;

-- 2. Referensi quest 10794 yang sudah dihapus
UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `PrevQuestID` = 10794;

-- 3. Endpoint quest 10794 yang sudah dihapus
DELETE FROM `creature_questender` WHERE `quest` = 10794;

-- 4. spell_scripts untuk effect yang bukan SCRIPT_EFFECT/DUMMY (tidak pernah jalan)
DELETE FROM `spell_scripts` WHERE `id` = 130973;

-- 5. Script unlearn talent dipasang untuk seluruh rank (first rank = 127650)
DELETE FROM `spell_script_names`
    WHERE `spell_id` IN (113873, 127649, 127650)
      AND `ScriptName` = 'spell_common_unlearn_talent';
INSERT INTO `spell_script_names` (`spell_id`, `ScriptName`)
    VALUES (-127650, 'spell_common_unlearn_talent')
    ON DUPLICATE KEY UPDATE `ScriptName` = 'spell_common_unlearn_talent';

-- 6. Script token lama yang sudah tidak ada di core
DELETE FROM `item_script_names` WHERE `ScriptName` LIKE 'wow_token%';
