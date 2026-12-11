-- Hunter Pet Vendor pets disappeared after a map change or relog because
-- Pet::LoadPetFromDB only reloads a HUNTER_PET when
-- CreatureTemplate::IsTameable() passes, and these vendor entries were missing
-- the TAMEABLE type flag (type_flags = 0). Buying the pet worked because the
-- module creates the pet directly, but the next map load dropped it.
--
-- 50859 Glimmer is a water strider: it is also an exotic pet, so it needs the
-- EXOTIC flag on top of TAMEABLE (the vendor already requires Beast Mastery).
--
-- Idempotent.

UPDATE `creature_template`
SET `type_flags` = `type_flags` | 1    -- CREATURE_TYPEFLAGS_TAMEABLE
WHERE `entry` IN (50850, 50854, 50885, 50998, 51013);

UPDATE `creature_template`
SET `type_flags` = `type_flags` | 65537  -- TAMEABLE | EXOTIC
WHERE `entry` = 50859;
