# Hooks

Fixed function names, called as methods. Map script: `self` is the map's table (as `Base[handler](Base, ...)` in `mapEventRuntime.lua`). Mod script: `self` is built from the script's `parameters` ([Mod script type](mod-script-type.md)) with `__index` = script table, the `LuaContext::callMethod` convention.

`game` is `Game`, `server` is `AdventureServer` (wrapped by the runtime layer). All hooks run on the server thread only.

## onGameStart

`function Script:onGameStart(game, server)`

- Called by: `CGameHandler::start` when `resume == false`, before `onNewTurn()`. Not called on load or on a new scenario of a running campaign save; scripts that may start mid-game initialize lazily (`game:hasMapVariable("init")`).
- Blocking actions: no.
- Use: place initial lairs, record initial town owners.

## onDayStart

`function Script:onDayStart(game, server)`

- Called by: end of `NewTurnProcessor::onNewTurn`, after the `NewTurn` pack, neutral town events, garrison updates and `spawnWanderingMonsters`. Day 1 included. Date from `game:getCalendar()`.
- Blocking actions: no. The day starts before any player's turn, so there is no player to answer.

## onWeekStart

`function Script:onWeekStart(game, server)`

- Called by: `NewTurnProcessor::onNewTurn` right after `onDayStart`, when `newWeek && !firstTurn` (same condition as `updateNeutralTownGarrison`). Week 1 belongs to `onGameStart`.
- Blocking actions: no.
- Week type (`pickWeekType`) is not exposed; seasons are deferred (epic).

## onObjectVisited

`function Script:onObjectVisited(game, server, visit)`

`visit` is a new `ApiSerializable` struct `ObjectVisitPayload` (pattern: `BattleEventPayload`):

| Field | Type | Note |
| --- | --- | --- |
| `object` | `MapObject?` | nil when the visit removed it directly (monster killed, battle) |
| `hero` | `HeroInstance?` | nil when the hero died in the visit |
| `player` | `integer` | owner of the visiting hero at visit start |
| `previousOwner` | `integer` | owner of the object at visit start; detects captures |
| `objectType`, `objectSubtype` | `string` | json keys as accepted by `createObject`, captured at visit start |
| `x`, `y`, `z` | `integer` | visitable position, captured at visit start |

- Called by: `MapObjectVisitActivity::advance` (`server/activities/VisitActivities.cpp`). Today the second `advance()` returns `Done`; it gains one step that pushes a `ScriptHookActivity` and returns `Continue`, then `Done`. The hook runs after the object's own visit and all its children (dialogs, battle, town screen), before `onRemoval` removes a `removeAfterVisit` object. Map event objects with a `scriptHandler` get the hook too, after their handler.
- Blocking actions: yes, through the hook chain ([Layers](layers.md#hook-chain)). The visiting player answers.
- Not covered: town building visits (`TownBuildingVisitActivity`), boarding a boat (`EMBARK` with `DONT_VISIT_DEST`), moves without a visit activity.
- Covered, verified in a 141-day headless run (step 2): hero meetings (type `core:hero`, `object = nil` when the other hero was defeated); town capture after a siege (fires after the siege, `previousOwner` = old owner); teleporters (payload position = entrance); disembarking (visits the landing object); shipyards.
- Fires at every turn start for each hero standing in a town (`TurnStartRoutine::visitNext`). Kept as a visit; captures are recognised by `previousOwner` differing from the owner.
- `object = nil` after picked-up resources, artifacts, scrolls and defeated monsters; `hero = nil` after the hero died. Pandora boxes are still present.
- A player who loses through another player's siege is eliminated before that visit's hook runs.
- Cost: runs on every visit, AI included; skipped for dispatchers without the function.

## onPlayerEliminated

`function Script:onPlayerEliminated(game, server, player)`

- Called by: `CGameHandler::checkVictoryLossConditionsForPlayer`, loss branch, after heroes are removed and objects unflagged, before `checkVictoryLossConditions` for the others. Not called for players that lose because an enemy won.
- Blocking actions: no; the player is out of the game.
- Use: mark the player's former towns as abandoned for decay.

## Blocking

The runtime layer keeps `showQuestion`, `showRewardsMessage`, `startBattle`; `grantCreatures` stays usable everywhere: without a player it takes the non-blocking path and logs creatures that do not fit as lost. Of these (`mapEventRuntime.lua`). In hooks without a player it replaces them with functions that raise a Lua error naming the hook; `showMessage` (non-blocking) stays. `startBattle` needs a host object (`spawnBattle(host, ...)`); in `onObjectVisited` the host is `visit.object` only for event/pandora objects, so mod scripts get no battle in the first slice.

## Deferred

- `onPlayerTurnStart(game, server, player)` with blocking actions, at `TurnStartRoutine` `Step::Events` (where `handleTurnStartEvents` runs). Trigger: a script needs a turn-start question.
- `onBattleEnd`, `onHeroMove`. Trigger: raids on towns.

## onPlayerEliminated ordering (aeb79fd82)

Victory and loss checks are suppressed while the loser's objects are released and the `onPlayerEliminated` hooks run; the remaining players are checked once afterwards, so a hook that adds a player keeps the game going.
