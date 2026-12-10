# mod_skip_pandaren_starting_area

Skips the Pandaren (Wandering Isle) starter quest chain: once a neutral
Pandaren reaches the configured level, the faction choice quest
**"A New Fate" (31450)** is granted directly, and the Alliance/Horde
choice window opens. The player still picks the faction manually.

The core (`WorldSession::HandleSelectFactionOpcode`) applies the choice:
race/team, faction language, hearthstone bind and teleport to
Stormwind/Orgrimmar. The normal post-choice quest then leads to
Pandaria.

## Install

1. Re-run CMake configure (the module list and `modules/ModulesLoader.cpp`
   are generated at configure time), then rebuild the server.
2. No extra config file: the options below live in `worldserver.conf`
   (section `SKIP STARTING AREA`, shipped in `worldserver.conf.dist`).
   Without the keys the built-in defaults are used (enabled, level 20,
   auto-show choice).

## Options (worldserver.conf)

| Key | Default | Meaning |
| --- | --- | --- |
| `Skip.Pandaren.Start.Enable` | `1` | Enable the skip. |
| `Skip.Pandaren.Start.Level` | `20` | Level at which the faction choice becomes available. Set `25` if your DB gates quest 31450 at level 25. |
| `Skip.Pandaren.Start.AutoShowChoice` | `1` | Open the faction choice window automatically. `0` = only grant the quest; use the Spirit of Master Shang Xi gossip. |
| `Skip.Pandaren.Start.Announce.Enable` | `1` | Announce the module to neutral Pandaren on login. |

## Notes

- The prologue quests are not removed; players who want the full
  Wandering Isle story can still play it and simply choose later.
- The faction choice is permanent, as on retail.
- No database changes are required: the quest is granted through
  `Player::AddQuest`, which bypasses the intro chain prerequisites.
