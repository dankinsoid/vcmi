# Runtime rules

Cross-cutting constraints for every element of the slice.

## Persistence

- Script state: `CMap::scriptVariables`, scope per script ([Mod script type](mod-script-type.md#script-variables)). Already serialized; no `ESerializationVersion`.
- Game changes: existing packs only (`NewObject`, `SetRewardableConfiguration`, `ChangeObjectVisitors`, `SetObjectProperty`, `RazeStructures`, `NewStructures`, `SetScriptVariable`). The slice adds no serialized field and no pack.
- Not saved: Lua states, paused coroutines, `ScriptHookActivity` (activities are not serialized, as today for map scripts).
- Saves made with the mod need the mod to load, the usual mod rule. A game where the hooks start after day 1 never sees `onGameStart`; scripts initialize lazily.

## Determinism

- Scripts run on the server only; results reach clients as packs. Client `CGameState` must not run hooks; the dispatchers are only called from `server/`.
- Randomness: `server:random` (server randomizer). `math.random` is removed from the sandbox.
- Lists returned to scripts are sorted by object id. Lua `pairs` order is not used for gameplay in the sample.

## Threading

- Hooks run on the server thread (`runServer`), from `CGameHandler`, `NewTurnProcessor` and server activities. Dispatcher contexts are never shared with `LuaScriptPool` threads or AI (TBB) threads.
- AI threads read game state while the server applies packs; creating objects from hooks is the same situation as `createBoat` or `spawnWanderingMonsters` today.

## Errors

- Lua error in a hook: logged with the script identifier by `LuaContext`; the hook ends, the game continues (content error rule of `AGENTS.md`).
- Invalid arguments to write methods: `std::runtime_error` with method, type and position.
- Engine invariants (dispatcher missing for a paused activity): assert or throw.
