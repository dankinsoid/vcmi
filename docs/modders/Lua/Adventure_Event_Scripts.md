# Adventure Event Scripts

`"implements" : "adventureEvent"` in a mod's [scripts](Script_Types.md) section declares an adventure event script. It reacts to adventure map events in every game played with the mod: on `.h3m` and `.vmap` maps, random maps and campaigns. The mod list is the only opt-in; a map does not need to know about the script.

## Declaration

```json
"unquietLand" : {
    "implements" : "adventureEvent",
    "script" : "adventure/unquietLand",
    "patches" : [ ],
    "schema" : {
        "required" : [ "treasurePerDay" ],
        "properties" : {
            "treasurePerDay" : { "type" : "number", "minimum" : 0 }
        },
        "additionalProperties" : false
    },
    "parameters" : { "treasurePerDay" : 2 }
}
```

Fields on top of the [shared format](Script_Types.md#shared-format):

- `parameters` - values of the parameters, validated against `schema` when the mod loads. A script whose parameters do not match the schema is not loaded. Declare an empty object when the script takes none

Another mod or a submod changes a parameter by patching the declaration:

```json
"mymod:unquietLand" : {
    "parameters" : { "treasurePerDay" : 0 }
}
```

Parameters listed in `stringRegistrations` are registered for translation as `scripts.<mod>.<script>.<parameter>`.

## Hooks

The script defines the same functions as a map script, described in [Map Script Hooks](Map_Script_Hooks.md): `onGameStart`, `onDayStart`, `onWeekStart`, `onObjectVisited` and `onPlayerEliminated`. Blocking actions follow the same rules. `self` holds the parameters, and missing fields fall back to the script table:

```lua
local Script = {}

function Script:onDayStart(game, server)
	for i = 1, self.treasurePerDay do
		-- place an object
	end
end

return Script
```

The map script runs first, then the adventure event scripts of all mods in the order of their identifiers, `<mod>:<script>`. In `onObjectVisited` a script that waits for the player delays the scripts after it until the player answers.

`startBattle` needs a visited event or Pandora's Box to hold the army, so it is only available in `onObjectVisited` of such objects.

## State

Scripts run on the server only. The Lua state of a script lives until the game is saved and loaded again, when it is recreated without calling any hook. Global variables and upvalues do not survive a load. Keep everything that must survive in script variables:

- `server:setMapVariable(name, value)` stores a value in the save
- `game:getMapVariable(name)` and `game:hasMapVariable(name)` read it back

Variables belong to the mod that declares the script. A mod cannot read or overwrite the variables of another mod or of the map script; scripts of one mod share them. Variables do not carry over to the next scenario of a campaign.

`onGameStart` is not called when a saved game is loaded. A script that may join a running game initializes lazily, for example behind `game:hasMapVariable("init")`.
