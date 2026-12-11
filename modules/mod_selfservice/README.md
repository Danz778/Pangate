# mod_selfservice

Player self-service for realms where staff (GM/dev) is rarely online:
players rescue themselves, everything heavy/bug-related still goes through
the web ticket panel.

## Commands (in-game, SEC_PLAYER)

| Command | Effect |
|---|---|
| `.stuck` | alive → nearest graveyard (fallback homebind); ghost → repop at nearest graveyard (no free resurrection, spirit healer still needed) |
| `.rez` | resurrects the caller only, at configurable health %, with optional resurrection sickness |

Why these exist: the core `.unstuck` casts spell 7355, which the spell
engine refuses for a dead caster (`Spell.cpp:6292`), so it never helps
ghosts — the most common stuck case. The core `.revive` takes an arbitrary
target (including offline characters) and must never be granted to players.
NPC gossip is also unusable while dead (`Player.cpp:2646`).

Blocked in: combat, taxi/flight, transport, while being teleported, and
battlegrounds/arenas. `.rez` is additionally blocked in dungeons, raids and
scenarios, so a corpse run cannot be skipped from inside an instance.

Cooldowns are keyed by **account id** (not character), so relogging does
not reset them. They are kept in memory, so a restart clears them.

## Setup

1. Apply the SQL updates (auth RBAC ids 1348/1349 linked to role 199; the
   `character_selfservice_log` audit table).
2. Optional: `SelfService.Enable = 0`, or tune cooldowns in
   `worldserver.conf` (`SelfService.*`).
3. Compile — the module is picked up automatically like every folder in
   `modules/`.

Every use writes one row to `character_selfservice_log` (account, character,
action, detail, timestamp) for the web panel to display.
