-- Hunter Pet Vendor (entry 900001, created by
-- modules/mod_hunter_pet_vendor/data/sql/hunter_pet_vendor.sql) used display
-- 49, which is not a valid 5.4.8 CreatureDisplayInfo: no other creature in the
-- world database uses it and the NPC showed up as a white, textureless model.
-- Switch it to Hemet Nesingwary's Pandaria display (24969), used by six live
-- templates.
--
-- Idempotent. If the vendor template has not been created yet this is a no-op;
-- the module SQL already ships with the new display for fresh installs.

UPDATE `creature_template_model`
SET `CreatureDisplayID` = 24969
WHERE `CreatureID` = 900001;
