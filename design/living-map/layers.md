# Scripting layers

Checked against `upstream/develop` at b61c2aebb. Decided by the user 2026-12-05: layered scripting, order 1 -> 3, layer 2 optional.

## Layers

| Layer | What | Covers | Does not cover |
| --- | --- | --- | --- |
| 1 | New hooks in the existing map-script dispatcher (`MapEventDispatcher`, `LuaMapEventDispatcher`) | Maps that carry `script.lua`: `.vmap` with a script, HotA `.h3m` converted by `HotaScriptConverter`. Multiplayer: yes, the script ships inside the map | Plain `.h3m`, random maps, user maps without a script |
| 2 | Map editor attaches a `script.lua` to any map and saves it as `.vmap` (`CMapFormatJson` already loads and saves the archive entry; `mapeditor` has no UI) | Any map a user opens and re-saves in the editor. Multiplayer: yes | Random maps; unedited `.h3m`; conflicts with a converted HotA script (one script per map) |
| 3 | Mod script type `"implements" : "adventureEvent"` subscribing to the same hooks | Every map: `.h3m`, `.vmap`, random maps, campaigns. Multiplayer: yes, mods are synced by the lobby | Nothing map-specific: a mod script has no map instance names unless it reads them |

The living-map goal (epic Decisions, "must work on existing maps") needs layer 3. Layer 1 is the cheapest first upstream PR: it extends IvanSavenko's HotA map-script work and fixes the hook call sites that layer 3 reuses.

## Dispatch model

- One C++ interface for both layers: `scripting::MapEventDispatcher` (`include/vcmi/scripting/MapEventDispatcher.h`) gains the five hook methods of [Hooks](hooks.md). The map dispatcher and every mod dispatcher implement it.
- Hooks use fixed function names on the script table, the `battleEvent` pattern (`LuaBattleEventScript.cpp`: `onRoundStart`, ...). The dispatcher checks `hasFunction` once per context and skips scripts without the hook. Map handlers named by map data (`objectEvents_3`, ...) keep working unchanged; converter names never collide with `on*` names.
- Ownership: `CGameState` holds `mapEventDispatcher` (existing) and `modEventDispatchers` (new, one per `adventureEvent` script, ordered by script identifier). Both are rebuilt in `CGameState::init` and `CGameState::loadGame`, the place where the map dispatcher is rebuilt today. `CGameState::getEventDispatchers()` returns the map dispatcher first, then the mods.
- Each dispatcher owns its `LuaContext` (as `LuaMapEventDispatcher` does), so the pool rule "script global state must not change" keeps its existing exception. Mod scripts run through a runtime layer equal to `scripts/mapEventRuntime.lua` (coroutines and blocking helpers), stacked the same way as `"mapEventRuntime"` in `LuaModule::createMapScriptDispatcher`.
- `LuaScriptActivity` stores the dispatcher that paused (runtime pointer; activities are not serialized) instead of calling `gameState().getMapEventDispatcher()` in `onChildCompleted`.

## Hook chain

A hook that allows blocking actions runs the dispatchers one after another through a new server activity `ScriptHookActivity` (`server/activities/`): `advance()` calls the next dispatcher through `CGameHandler::runScriptedEvent`; if the script pauses, its `LuaScriptActivity` sits above and the chain continues when it finishes. Without the chain, two scripts that both open a dialog in one visit would show two dialogs at once.

Hooks without a player (game, day, week start, elimination) call the dispatchers directly in order; blocking helpers raise a Lua error there (see [Hooks](hooks.md#blocking)).

## Layer 2 sketch

`mapeditor`: a "Map script" page in map settings with import/export of a `.lua` file into `CMap::scriptSource`, and a warning when the map already holds a converted HotA script. No engine change. Separate PR, independent of the others.
