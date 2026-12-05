# Mod script type

Layer 3: `"implements" : "adventureEvent"`.

## Declaration

```json
"scripts" : {
    "unquietLand" : {
        "implements" : "adventureEvent",
        "script" : "adventure/unquietLand",
        "patches" : [ ],
        "schema" : {
            "properties" : {
                "treasurePerDay" : { "type" : "number", "minimum" : 0 }
            },
            "additionalProperties" : false
        },
        "parameters" : { "treasurePerDay" : 2 }
    }
}
```

- `parameters` is new: the `self` of every hook, validated against `schema` at load (`ScriptHandler`). Other script types get parameters from the entity that uses them (spell, bonus); an adventure script has no such entity, so the declaration holds them. A submod or user patches the entry to change how dynamic the map is.
- `script`, `patches`, `schema`, `stringRegistrations`: the shared format of `docs/modders/Lua/Script_Types.md`. Strings registered under `scripts.<mod>.<script>.<parameter>`.
- Every `adventureEvent` script of every enabled mod runs in every game. No per-map opt-in: the mod list is the opt-in.

## Engine pieces

- `LuaScriptFactory`: `createAdventureEventDispatcher(script, gameState)` returns a `MapEventDispatcher` (class `LuaModEventDispatcher` or `LuaMapEventDispatcher` with a scope parameter; the latter if the code stays shared). `LuaModule::createModEventDispatchers(CGameState &)` builds them for `CGameState`.
- No `init`/`MapSetup` step: mods do not bind handlers to instance names; `onGameStart` replaces it.

## Script variables

`AdventureServer:setMapVariable`, `Game:getMapVariable`, `Game:hasMapVariable` take their scope from the calling script: `ModScope::scopeMap()` for the map script (its `LuaScriptInstance` base scope already is the map scope), the mod scope for a mod script. Storage is `CMap::scriptVariables` (`ScriptVariablesStorage`, keyed by scope and name), already serialized; packs `SetScriptVariable` already carry `scope`. Mods cannot read or overwrite each other's or the map's variables.

Binding change: the three bindings become context-aware (the `LuaContext` keeps its script scope in the Lua registry; the bound function reads it). Pool scripts (spells, battle events) do not call them on `develop`; their scope would be their mod.

## Lua state

The dispatcher's `lua_State` lives for the session and is rebuilt on load without any hook call. Globals and upvalues survive between hooks only until the next load, so scripts keep all state in map variables. This is the rule of map scripts today, written down for mods in `docs/modders/Lua/Adventure_Event_Scripts.md` (new page).
