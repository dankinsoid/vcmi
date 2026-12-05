# Map write API

`AdventureServer` methods (`luascript/api/callback/AdventureServer.*`). Server thread only. Each call ends in an existing pack, so clients apply results and never re-roll. Invalid input from a script throws `std::runtime_error` naming the method, object type and position; the wrapper turns it into a Lua error, `LuaContext` logs it and the hook ends. No new serialized state, no `ESerializationVersion`. PR: [write API](prs.md#pr-3-map-write-api).

## createObject

`server:createObject(type, subtype, x, y, z) -> MapObject`

- `type`, `subtype`: json keys as in `config/objects/*.json` (`"creatureBank"`, `"cyclopsStockpile"`; `"resource"`, `"gold"`); scoped names allowed. Resolved by `CObjectClassesHandler::getHandlerFor(identifiers, scope, type, subtype)`.
- Position: visitable tile, as `CGameHandler::createNewObject` takes it.
- Calls: new `IGameEventCallback::createObject(int3, MapObjectID, MapObjectSubID)` -> `CGameHandler::createNewObject` + `newObject` (`NewObject` pack). Returns the object from game state after apply.
- Rejects (throws): position outside the map; any tile of the template's block mask outside the map, blocked or holding a visitable object; no template for the terrain (`getTemplates(terrain)` empty, apart from the artifact/monster exception in `AObjectTypeHandler::getTemplates`); types `town`, `hero`, `prison`, `heroPlaceholder` and all `random*` types (their randomization runs only in `CGameState::randomizeMapObjects`). Towns stay out until `initTowns` runs for created towns.
- Determinism: `configureObject` and `initObj` use the server randomizer; `NewObject` ships the configured object.
- AI: `NewObject` already reaches `AIGateway::newObject`. Placing next to a guarded tile breaks Nullkiller paths (comment in `getFreeTiles`); `isTileFree` excludes guarded tiles.

## createWanderingMonster

`server:createWanderingMonster(creature, count, x, y, z) -> MapObject`

- `creature`: `Creature` (from `LIBRARY:getCreatureByName`), as `grantCreatures` takes it.
- Calls: `CGameHandler::createWanderingMonster` moved to `IGameEventCallback` and changed to return the object. Aggressive, grows weekly (`notGrowingTeam = false`), may flee: the engine's spawn behavior.
- Same position checks as `createObject`. `count >= 1`.
- Character, growth and flee flags are not parameters in the first slice (they need new `ObjProperty` values or a pre-`NewObject` setter; `research/erm-parity.md`).

## resetObject

`server:resetObject(object)`

- Refills a rewardable object now, whatever its `resetParameters`: new configuration (rewards and guards of creature banks) and cleared visitors.
- Calls: the body of `CRewardableObject::newTurn` extracted into `CRewardableObject::resetRewards(IGameEventCallback &, IGameRandomizer &, bool rewards, bool visitors) const`; `newTurn` keeps its schedule and calls it. Packs: `SetRewardableConfiguration` (its apply runs `initializeGuards`), `ObjProperty::REWARD_CLEARED`, `ChangeObjectVisitors::VISITOR_CLEAR`.
- Rejects objects that are not `CRewardableObject`. Pickups removed by their visit (resources, chests, artifacts) are refilled by `createObject` at the stored position; dwellings (`SetAvailableCreatures`) and mines are out of the first slice.
- Determinism: `generateConfiguration` uses the server randomizer.

## razeBuilding

`server:razeBuilding(town, building) -> Building[]`

- `building`: `Building` or integer `BuildingID`. `LuaStack::get` for `BuildingID` accepts both, as `get(int, BattleHex &)` accepts a number or userdata. `constructBuilding` gains the same, so a script can name a mod building through `TownInstance:getBuildings()` or the new `Faction:getBuildingByName(name) -> Building?`.
- Removes the building and every built building that upgrades or requires it, transitively (requirements from the faction's `CBuilding::requirements`, `upgrade`). One `RazeStructures` pack; its apply runs `updateAppearance` and `recreateBuildingsBonuses`; the client handler already refreshes the map view. Returns the removed buildings.
- Does not change `CGTownInstance::destroyed` (the player's daily demolition count), unlike `CGameHandler::razeStructure`, which has no caller on `develop` and stays as it is.
- A building that is not built is a no-op returning an empty list, as `constructBuilding` skips built ones; so a script can raze from a snapshot whose entries an earlier closure already removed. Rejects `BuildingID::DEFAULT` and buildings the town's faction lacks. Village hall razing is allowed; whether a town without a village hall works (income, hall window, AI) must be tested before the sample relies on it.
- Calls: new `IGameEventCallback::razeBuildings(ObjectInstanceID, const std::set<BuildingID> &)` that sends the pack; the closure is computed in lib (`CGTownInstance` helper) so AI and scripts share it.

## Not in the first slice

`setMonsterCount`, `changeFogOfWar`, terrain painting, `removeObject` for towns with heroes. `removeObject` exists.
