# mod_skip_dk_starting_area

Port of the AzerothCore **Skip Death Knight Starting Area** module to the
MoP 5.4.8 core.

A new Death Knight is created at level 55 inside Acherus (map 609, area 4342).
On the first login the whole Scarlet Enclave quest chain is completed
automatically, the character is raised to level 58, receives the quest
rewards (starter gear, talent points, class spells) and is teleported to
**Stormwind** (Alliance) or **Orgrimmar** (Horde) — the same destination the
last breadcrumb quest of the chain ("Where Kings Walk" / "Saurfang's
Blessing", 13188 / 13189) uses.

## Install

1. Re-run CMake *configure* (the module list and `modules/ModulesLoader.cpp`
   are generated at configure time), then rebuild the server.
2. No extra config file: the options below live in `worldserver.conf`
   (section `SKIP STARTING AREA`, shipped in `worldserver.conf.dist`).
   Without the keys the built-in defaults are used.
3. Optional: apply `data/sql/db-world/mod_skip_dk_starting_area.sql` to the
   world database if you want the Lich King gossip option as well.

## Options (worldserver.conf)

| Key | Default | Meaning |
| --- | --- | --- |
| `Skip.Deathknight.Starter.Enable` | `1` | Automatic skip for normal players. |
| `GM.Skip.Deathknight.Starter.Enable` | `0` | Automatic skip for GM accounts. |
| `Skip.Deathknight.Starter.Announce.Enable` | `1` | Announce the module to Death Knights on login. |
| `Skip.Deathknight.Start.Level` | `58` | Level granted by the skip. |
| `Skip.Deathknight.Start.Trained` | `1` | Teach the spells normally awarded by the starting quests. |
| `Skip.Deathknight.Start.ResetMoney` | `1` | Replace quest gold with a fixed amount. |
| `Skip.Deathknight.Start.Money` | `1000000` | Copper given when `ResetMoney` is enabled (100 gold, same as `StartPlayerMoney`). |
| `Skip.Deathknight.Start.WeaponEnchantment` | `3369` | Runeforge enchant on the Ebon Blade weapons (`0` disables). |
| `Skip.Deathknight.Optional.Enable` | `0` | Offer the skip through the Lich King gossip (requires the SQL). |

## Notes

- The skip only runs while the Death Knight is still inside the starting area
  and has not finished the chain yet, so a character can never be skipped
  twice.
- **Death Gate (50977) is taught by the skip.** The core refuses to teleport
  a Death Knight below level 80 off map 609 unless the character knows Death
  Gate, so leaving the starting zone without it would silently fail.
- The prologue quests are completed, not removed: a player cannot go back and
  replay the Scarlet Enclave after the skip without a GM reset.
- Bots / characters without a session are ignored by the automatic skip.
