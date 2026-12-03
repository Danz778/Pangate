-- #979 (2026-12-03): WoW Token / Pandaria-Coins shop fix
--
-- 1. Hapus produk "WoW Token - 01/02/05/10" dari battle_pay_product.
--    Token adalah resi donasi (cash -> website -> account.dp), bukan barang
--    yang dijual ulang di shop in-game. Shop langsung potong dp, jadi
--    menjual token di shop = rugi (beli 2 dp dapat item yang nilai 1 dp).
--
--    Harga rekomendasi di WEBSITE (donasi cash), BUKAN di shop in-game:
--      Token - 01 (1 coin)  = $2
--      Token - 02 (2 coin)  = $3
--      Token - 05 (5 coin)  = $7
--      Token - 10 (10 coin) = $13
--
--    Jika PAKSA ingin menjual token di shop in-game, harga harus sama dengan
--    nilainya (1/2/5/10 coin), tapi tidak direkomendasikan karena sia-sia.
--
-- 2. Perbaiki harga gear: 496 ilvl = 7 coin (dari 8), 502 ilvl = 8 coin (dari 7).
--    Harga sebelumnya terbalik (502 lebih murah dari 496).
--
-- 3. Perbaiki harga gold agar konsisten dan lebih murah (1k = 1, 5k = 3,
--    10k = 5, 30k = 12, 80k = 25, 150k = 40 coin).
--
-- 4. Tambah kategori premium / special mount untuk donasi (coin).
--
-- Idempotis. Undo harga gear: UPDATE battle_pay_product SET price = 8 WHERE id BETWEEN 220 AND 305;
-- Undo harga gear (ilvl 502): UPDATE battle_pay_product SET price = 7 WHERE id BETWEEN 100 AND 182;

-- =====================================================================
-- 1. Hapus wow token dari shop (produk + item yang dikirim saat beli)
-- =====================================================================
DELETE FROM `battle_pay_product_items` WHERE `productId` IN (1, 2, 3, 4);
DELETE FROM `battle_pay_product` WHERE `id` IN (1, 2, 3, 4);

-- Jika battle_pay_entry masih ada dan merujuk produk 1-4, buang entri tersebut.
DELETE FROM `battle_pay_entry` WHERE `productId` IN (1, 2, 3, 4);

-- =====================================================================
-- 2. Perbaiki harga gear (coin = dp)
-- =====================================================================
-- Gear ilvl 496 (id 220-305): 8 -> 7 coin
UPDATE `battle_pay_product` SET `price` = 7 WHERE `id` BETWEEN 220 AND 305 AND `price` = 8;

-- Gear ilvl 502 (id 100-182): 7 -> 8 coin
UPDATE `battle_pay_product` SET `price` = 8 WHERE `id` BETWEEN 100 AND 182 AND `price` = 7;

-- =====================================================================
-- 3. Perbaiki harga gold (id 369-374) -- lebih murah dan konsisten
-- =====================================================================
UPDATE `battle_pay_product` SET `price` = 1  WHERE `id` = 369;  -- 1.000 gold
UPDATE `battle_pay_product` SET `price` = 3  WHERE `id` = 370;  -- 5.000 gold
UPDATE `battle_pay_product` SET `price` = 5  WHERE `id` = 371;  -- 10.000 gold
UPDATE `battle_pay_product` SET `price` = 12 WHERE `id` = 372;  -- 30.000 gold
UPDATE `battle_pay_product` SET `price` = 25 WHERE `id` = 373;  -- 80.000 gold
UPDATE `battle_pay_product` SET `price` = 40 WHERE `id` = 374;  -- 150.000 gold

-- =====================================================================
-- 4. Premium / Special Mount untuk donasi (coin)
--    Harga 40-60 coin. Item harus ada di item_template (5.4.8).
-- =====================================================================
DELETE FROM `battle_pay_product` WHERE `id` BETWEEN 400 AND 405;
DELETE FROM `battle_pay_product_items` WHERE `productId` BETWEEN 400 AND 405;
DELETE FROM `battle_pay_entry` WHERE `id` BETWEEN 500 AND 505;
INSERT INTO `battle_pay_product` (`id`, `title`, `description`, `icon`, `price`, `discount`, `displayId`, `type`, `choiceType`, `flags`, `flagsInfo`) VALUES
(400, 'Shop: Premium - Reins of the Cobalt Primordial Direhorn', 'Premium flying mount (Pandaria). Bind on pickup.', 236232, 40, 0, 0, 0, 1, 47, 0),
(401, 'Shop: Premium - Reins of the Amber Primordial Direhorn', 'Premium flying mount (Pandaria). Bind on pickup.', 236232, 40, 0, 0, 0, 1, 47, 0),
(402, 'Shop: Premium - Reins of the Slate Primordial Direhorn', 'Premium flying mount (Pandaria). Bind on pickup.', 236232, 45, 0, 0, 0, 1, 47, 0),
(403, 'Shop: Premium - Reins of the Alabaster Primordial Direhorn', 'Premium flying mount (Pandaria). Bind on pickup.', 236232, 45, 0, 0, 0, 1, 47, 0),
(404, 'Shop: Premium - Reins of the Onyx Primordial Direhorn', 'Premium flying mount (Pandaria). Bind on pickup.', 236232, 50, 0, 0, 0, 1, 47, 0),
(405, 'Shop: Premium - Reins of the Heavenly Jade Cloud Serpent', 'Premium flying mount (Pandaria). Bind on pickup.', 461146, 60, 0, 0, 0, 1, 47, 0);

INSERT INTO `battle_pay_product_items` (`id`, `itemId`, `count`, `productId`) VALUES
(400, 101544, 1, 400), -- Reins of the Cobalt Primordial Direhorn
(401, 101551, 1, 401), -- Reins of the Amber Primordial Direhorn
(402, 101552, 1, 402), -- Reins of the Slate Primordial Direhorn
(403, 101553, 1, 403), -- Reins of the Alabaster Primordial Direhorn
(404, 101554, 1, 404), -- Reins of the Onyx Primordial Direhorn
(405, 92930,  1, 405); -- Reins of the Heavenly Jade Cloud Serpent

-- Group baru untuk kategori Premium Mount di shop UI
INSERT INTO `battle_pay_group` (`id`, `idx`, `name`, `icon`, `type`) VALUES
(15, 15, 'Premium Mount', 939379, 0)
ON DUPLICATE KEY UPDATE `name` = 'Premium Mount';

-- Entry agar produk premium muncul di shop (kelompokkan under group 15)
INSERT INTO `battle_pay_entry` (`id`, `productId`, `groupId`, `idx`, `title`, `description`, `icon`, `displayId`, `banner`, `flags`) VALUES
(500, 400, 15, 0, 'Premium - Cobalt Primordial Direhorn', 'Premium flying mount (Pandaria). Bind on pickup.', 236232, 0, 2, 0),
(501, 401, 15, 1, 'Premium - Amber Primordial Direhorn', 'Premium flying mount (Pandaria). Bind on pickup.', 236232, 0, 2, 0),
(502, 402, 15, 2, 'Premium - Slate Primordial Direhorn', 'Premium flying mount (Pandaria). Bind on pickup.', 236232, 0, 2, 0),
(503, 403, 15, 3, 'Premium - Alabaster Primordial Direhorn', 'Premium flying mount (Pandaria). Bind on pickup.', 236232, 0, 2, 0),
(504, 404, 15, 4, 'Premium - Onyx Primordial Direhorn', 'Premium flying mount (Pandaria). Bind on pickup.', 236232, 0, 2, 0),
(505, 405, 15, 5, 'Premium - Heavenly Jade Cloud Serpent', 'Premium flying mount (Pandaria). Bind on pickup.', 461146, 0, 2, 0);
