# Open forks

Choices that change the API shape. Each lists options and a recommendation; the user decides. Decided forks move to the epic's Decisions.

## F1. Hook registration

- A. Fixed function names on the script table (`onDayStart`, ...), presence checked with `hasFunction`. Pattern of `battleEvent` scripts.
- B. Registration in `onGameStart`/`init` (`server:subscribe("dayStart", "myHandler")`), stored in map variables.
- Recommend A: matches IvanSavenko's existing pattern, no registration state to save, no ordering problem after load.

## F2. Player context of day hooks

- A. `onDayStart`/`onWeekStart` without a player, no blocking actions; add `onPlayerTurnStart` later.
- B. Run day hooks per player at turn start, with dialogs.
- Recommend A for the slice: the sample needs no dialogs at day start; B multiplies calls by players and ties map changes to turn order.

## F3. Positions in Lua

- A. Three values `x, y, z` (existing `LuaStack` `int3` marshalling); APIs return objects, never position lists.
- B. A `Position` table or copyable type everywhere.
- Recommend A: no new type; B only when a list-of-tiles API is needed (area regeneration).

## F4. Scope of script variables

- A. Implicit: the bindings take the scope of the calling script.
- B. Explicit methods `setModVariable`/`getModVariable` with the mod scope.
- Recommend A: map scripts unchanged, mods cannot collide, no new names. B if upstream prefers bindings without context lookups.

## F5. Script parameters

- A. `parameters` in the script declaration, patched by submods.
- B. Lobby/game options per game.
- Recommend A for the slice; B needs lobby UI and serialized options.

## F6. Raze semantics

- A. `razeBuilding` removes dependants and upgrades transitively in one pack.
- B. Removes exactly one building; the script orders the removals.
- Recommend A: B leaves impossible states (citadel without fort, wrong look) when a script gets the order wrong.

## F7. Dispatcher ownership

- A. `CGameState`, next to `mapEventDispatcher`, rebuilt in `init`/`loadGame`.
- B. `CGameHandler`, server-only by construction.
- Recommend A for one rebuild point and symmetry with the map dispatcher. To check: whether clients run `CGameState::init`/`loadGame` and so build Lua contexts they never use; if they do, B or a server-only guard.

## F8. Ruins look

- A. Per-faction `ruins` building, template and filters patched by the mod (content only).
- B. Engine field for a replacement appearance on razed towns.
- Recommend A: works on `develop` without engine change; B is an engine feature for one mod.

## Decided 2026-12-05

All recommendations accepted: F1 A (fixed function names), F2-F8 as recommended. Dynamic subscription is replaced by a later timer API (`scheduleIn`-style, stored in map variables), see the epic's Deferred.
