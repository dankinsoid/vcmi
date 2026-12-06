# Map Script Hooks

A map may carry a Lua script, `script.lua` inside a `.vmap` or a script converted from a HotA map. Besides the handlers that map objects and events name, the script may define functions with fixed names that the engine calls on adventure map events. A script without such a function is skipped for that event. [Adventure event scripts](Adventure_Event_Scripts.md) of mods receive the same hooks after the map script.

All hooks run on the server. Each receives `game` ([Game](../Lua_Reference/Game.md)) and `server` ([AdventureServer](../Lua_Reference/AdventureServer.md)) after `self`, the table the script returns.

## Hooks

- `onGameStart(game, server)` - once, when a new game or a campaign scenario starts, before the first day. Not called when a saved game is loaded, so a script that may be added to a running game initializes lazily, for example behind `game:hasMapVariable("init")`
- `onDayStart(game, server)` - at the start of every day, day 1 included, after the new day's growth, neutral town events and wandering monsters. `game:getCalendar()` returns the new date
- `onWeekStart(game, server)` - right after `onDayStart` on the first day of every week except the first one
- `onObjectVisited(game, server, visit)` - after a hero visits a map object, once the object and every dialog, battle or window it opened are done. A Pandora's Box or an event is still on the map; a picked-up resource or a defeated monster is already gone. `visit` is an [ObjectVisit](../Lua_Reference/ObjectVisit.md). Also called when a hero meets another hero, after a siege, and at the start of a turn for each hero standing in a town. A teleporter reports its entrance. Not called for visits of town buildings or for boarding a boat
- `onPlayerEliminated(game, server, player)` - when a player loses, after their heroes are removed and their objects become neutral. Not called for players that lose because an enemy won

## Blocking actions

`showQuestion`, `showRewardsMessage` and `startBattle` wait for a player. In `onObjectVisited` the visiting player answers them, and the visit ends once the script finishes. `startBattle` there needs a visited event or Pandora's Box to hold the army.

`onGameStart`, `onDayStart`, `onWeekStart` and `onPlayerEliminated` have no player to wait for: these actions end the hook with an error. `showMessage` and `grantCreatures` work; creatures that do not fit into the hero's army are lost.

```lua
local Map = {}

function Map:onWeekStart(game, server)
	server:setMapVariable("weeks", (game:getMapVariable("weeks") or 0) + 1)
end

function Map:onObjectVisited(game, server, visit)
	if visit.objectType == "core:town" and visit.previousOwner ~= visit.player then
		server:showMessage(visit.player, {append = {"The town is yours."}}, {})
	end
end

return Map
```
