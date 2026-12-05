# ERM parity for a living map

Checked against `upstream/develop` at b61c2aebb. ERM syntax from the 3.58f reference (azethmeron.github.io, `receivers/*_right.htm`, `other/trigger_right.htm`); the tail of the UN page (`UN:U`, `UN:X`) was read from a summary, not verbatim.

Gap levels: **none** - Lua already does it; **binding** - engine call exists, Lua lacks it; **pack** - engine logic exists but no network pack carries it; **engine** - new game logic or state.

## Capabilities

| Capability | ERM | VCMI engine | Lua today | Gap |
| --- | --- | --- | --- | --- |
| **Read** | | | | |
| Map size, levels | `UN:X` | `IGameInfoCallback::getMapSize` | no | binding |
| Tile terrain, road, river | `TR:T` | `IGameInfoCallback::getTile` -> `TerrainTile` | no | binding |
| Tile passable / free for placement | `TR:P`, `UN:E` | `TerrainTile::blocked/visitable`, `CGameInfoCallback::getFreeTiles` (used by `spawnWanderingMonsters`) | no | binding |
| Tile visible to player | `TR:V` | `IGameInfoCallback::isVisibleFor(pos, player)` | no | binding |
| Object position, type, subtype | `OB:T/U`, `CA:P` | `CGObjectInstance::pos/ID/subID` | `MapObject` has only `getOwner`, `getInstanceName` | binding |
| Objects on a tile / in an area / by type | `OB x/y/l`, `UN:U` | `TerrainTile::visitableObjects/blockingObjects`, `getTilesInRange` | `MapSetup:objects()` in `init` only | binding |
| Guards of a tile | none | `getGuardingCreatures` | no | binding |
| Player status, human/AI | `OW:I`, `OW:C` | `PlayerState` | `getPlayerStatus`, `playerIsHuman` | none |
| Calendar | `!?TM` args | `Calendar` | `getCalendar` | none |
| **Events** | | | | |
| Visit of a specific object | `!?OB x/y/l`, `!?LE` | `MapEventDispatcher::onObjectVisit` | event/pandora only, via `attachEventScript` | engine: dispatch for any object type |
| Visit by type, pre and post | `!?OB type`, `!$OB` | `VisitActivities` | no | engine |
| Day / player turn start | `!?TM` timers, `TM:S` | `NewTurnProcessor::handleTimeEvents`, `handleTownEvents` call `onPlayerTurnStart`/`onTownTurnStart` | only through map-defined timed events with `scriptHandler` | engine: hooks without a map event, for any map |
| Week / month start | `!?CI1`, `UN:M` | `NewTurnProcessor::onNewTurn`, `pickWeekType` | no | engine |
| Hero step | `!?HM` | `CGameHandler::moveHero` | no | engine |
| Battle start / end | `!?BA0/1` | `BattleProcessor`, `BattleResultProcessor` | battle scripts only, not adventure-side | engine |
| Player eliminated | none (`OW:I#/$/killed` read) | `checkVictoryLossConditionsForPlayer`, `PlayerEndsGame` | no | engine |
| Game start | `!?PI` | `CGameHandler::start` | map `init` (setup only, no `AdventureServer`) | engine |
| **Objects** | | | | |
| Create any object | `UN:I` | `CGameHandler::createNewObject` + `newObject` -> `NewObject` | no | binding; towns untested (`CGameState::initTowns` path is not run) |
| Create wandering monster with count | `UN:I` + `MO:G` | `CGameHandler::createWanderingMonster` | no | binding |
| Monster count | `MO:G` | `changeStackCount` / `ObjProperty::MONSTER_COUNT` | no | binding |
| Monster aggression, growth, flee | `MO:R/O/U` | `CGCreature::character/notGrowingTeam/neverFlees`, set only at creation | no | pack: new `ObjProperty` values, or set before `NewObject` |
| Remove object | `UN:O` | `CGameHandler::removeObject` -> `RemoveObject` | `removeObject` | none |
| Move / teleport hero | `HE:P` | `CGameHandler::moveHero` (teleport mode), `changeObjPos` -> `ChangeObjPos` | no | binding |
| Owner | `CA:O`, `HE:O` | `CGameHandler::setOwner` | `setOwner` | none |
| Enable/disable object for a player | `OB:D/E/S/R` | none | no | engine |
| Hint text | `OB:H` | `setQuestHint` for quest objects only | `setQuestHint` | engine for other objects |
| Per-tile storage | `PO` | `CMap::scriptVariables` (`SetScriptVariable`) | `setMapVariable` keyed by tile | none |
| **Treasure** | | | | |
| Refill rewardable objects | `OB:C`, none direct | `CRewardableObject::newTurn` -> `setRewardableObjectConfiguration` + `ChangeObjectVisitors::VISITOR_CLEAR` | no | binding: a `resetObject` that calls the same code on demand |
| Artifact / resource pile on the map | `UN:I` type 5/79, `AR:G/V` | `createNewObject` | no | binding (via create) |
| Dwelling stock | `CA:M1`, `UN:P7` | `SetAvailableCreatures` | towns only: `grantCreaturesToHire` | binding for dwellings |
| **Terrain and fog** | | | | |
| Change terrain of tiles | `TR:T` | `CDrawTerrainOperation` (editor, RMG) | no | pack + engine: see notes |
| Roads, rivers | `TR:T` | `CDrawRoadsOperation`, `CDrawRiversOperation` | no | pack + engine |
| Reveal / hide area | `UN:S`, `UN:H` | `CGameHandler::changeFogOfWar` -> `FoWChange` | no | binding |
| Water passable for heroes | `UN:D`, `UN:W` | none | no | engine; not needed for a living map |
| **Towns** | | | | |
| Build | `CA:B1/B6` | `buildStructureForced` -> `NewStructures` | `constructBuilding` | none |
| Demolish building | `CA:B2` | `RazeStructures`; `CGameHandler::razeStructure` is the player request with its checks | no | binding: send `RazeStructures` without player checks |
| Ruined look | `CA:I-1` | none; `CGTownInstance::destroyed` counts demolitions per day | no | engine, or replace town with a ruin object (`removeObject` + create) |
| Garrison, hero in town | `CA:M2`, `CA:H` | garrison packs | no | binding |
| **Players and rules** | | | | |
| Resources | `OW:R` | `giveResource(s)` -> `SetResources` | `giveResource` | none |
| Global/player bonus (season rules) | `UN:M`, `UN:K` | `GiveBonus` with `ETarget::PLAYER` | no | binding |
| Week type | `UN:M2/M3` | `NewTurnProcessor::pickWeekType` | no | engine: override hook |
| Win / lose | `UN:Q0/1` | `PlayerEndsGame`, `CMap::triggeredEvents` | no | binding |
| Toggle AI/human, revive player | `OW:I` | none; interfaces are created at game start | no | engine (client side too) |
| New player color mid-game | none in ERM | none | no | engine; beyond ERM |
| Area regeneration | none in ERM | RMG modificators, generation time only | no | engine; beyond ERM |
| RNG | ERM `R` | `IGameEventCallback::getRandomGenerator` | `random` | none |

## Notes

- Most read gaps are bindings over `IGameInfoCallback`; one `MapObject` extension (`getPosition`, `getTypeId`, `getSubtypeId`) and a `Tile` proxy cover most of them. Reads must respect what the calling script may know: adventure server scripts may read the whole map.
- Events are the main blocker. `MapEventDispatcher` has three hooks, all tied to map data (event objects, timed events). A mod-level adventure script type needs a dispatcher owned by the game, not by `CMap`, and new hooks at `NewTurnProcessor::onNewTurn`, `VisitActivities`, battle end and `checkVictoryLossConditionsForPlayer`.
- Terrain change: `TerrainTile` is already saved with `CMap`, so no save layout change. `CDrawTerrainOperation::updateTerrainViews` picks views with an RNG; run it on the server and send the resulting tiles in the pack, so clients do not reroll. Clients must invalidate `MapViewCache`, the pathfinder and Nullkiller caches. Objects whose templates or blocking depend on terrain (land to water) need a check or a rejection.
- Determinism: object creation, refill and terrain must take randomness from the server randomizer and ship results in packs; never re-run randomized init on clients (`NewObject` already sends the initialized object).
- New state, save compatibility: mod-level hook registration and Lua state live outside the save today; persistent data goes through `scriptVariables`. Per-player object disabling, a town "ruined" flag and AI/human switching each add serialized fields and need `ESerializationVersion` gating. Zone ownership for regeneration also must be persisted first (`concept-options.md`).
- ERM itself cannot add player colors or regenerate areas; those two items are beyond parity and stay the costliest.
