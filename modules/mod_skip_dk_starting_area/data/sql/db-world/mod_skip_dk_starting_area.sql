-- mod_skip_dk_starting_area - optional world database script.
--
-- Only needed when Skip.Deathknight.Optional.Enable = 1 in
-- skip_dk_module.conf. It attaches the gossip script to the Lich King of the
-- Death Knight starting area (entry 25462) so the player can also skip by
-- talking to him.
--
-- The automatic skip (Skip.Deathknight.Starter.Enable) does not need any SQL.
--
-- Apply this by hand (the core updater does not scan module directories), or
-- move a copy into an applied world update directory.

UPDATE `creature_template`
SET `npcflag` = `npcflag` | 3,
    `ScriptName` = 'npc_ac_skip_lich'
WHERE `entry` = 25462;
