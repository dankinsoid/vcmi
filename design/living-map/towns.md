# Runtime towns

A script creates a town during the game, as complete as a town placed by the map: buildings, name, garrison, mage guild spells, available creatures, bonuses, ownership. PR: after [write API](prs.md#pr-3-map-write-api), slice-2 step 8.

## What a map town gets

Init order in `CGameState::init` for towns placed by the map, and what each step gives:

| Step | Code | Result | Runtime need |
| --- | --- | --- | --- |
| create + configure | `CTownInstanceConstructor::initializeObject`, `randomizeObject` | owner neutral, appearance for the tile | `randomizeObject` reads `getTile(object->pos)` before the anchor is set: throws in `CGameHandler::createNewObject` (experiment) |
| owner, faction | map / `pickRandomObject` | `tempOwner`, `subID` | from the script |
| buildings | `CGameState::initTowns` | `DEFAULT` -> village hall, tavern if owned, dwellings by `TOWNS_STARTING_DWELLING_CHANCES`; village hall always; horde placeholders; drop undefined ids (#1444); drop shipyard without water | same body, per town |
| mage guild | `CGameState::initTowns` | `spells` resized to `SPELL_LEVELS`, rolled from `possibleSpells` minus `isAllowed`, weighted by faction | same; `possibleSpells` = `spellh->getDefaultAllowed()` as `TownPlacer::addNewTowns` sets it |
| name | `CGameState::initTownNames` | random faction name not used by another town | same pool minus names of existing towns |
| object init | `CGTownInstance::initObj` | `creatures` dwelling slots, rewardable buildings (`initializeConfigurableBuildings`, randomizer), neutral garrison (`initializeNeutralTownGarrison`), building bonuses, appearance | runs already in `CGameHandler::newObject` |
| map lists | `CMap::addNewObject` -> `CGTownInstance::afterAddToMap` -> `CMap::townAddedToMap` | `CMap::towns`, instance name | `NewObject` apply does it |
| bonus tree | `CGameState::buildBonusSystemTree` | `townAndVis` attached to player/global node | `GameStatePackVisitor::visitNewObject` (`attachToBonusSystem`) |
| player state | `initOwnedObjects` / OWNER apply | `PlayerState` owned objects, `daysWithoutCastle` reset | OWNER pack, not `NewObject` |
| first week growth | `NewTurnProcessor::generateTownGrowth(firstDay)` | dwellings filled on day 1 | fill on creation (see below) |
| fog of war | `initFogOfWar` | owner sees the town area | `changeFogOfWar` as in capture |
| events, campaign | map `events`, `campaign->initTowns` | - | none for runtime towns |

All of it is in serialized `CGTownInstance` fields (`CGTownInstance::serialize`: `nameTextId`, `builtBuildings`, `spells`, `possibleSpells`, `rewardableBuildings`, `townAndVis`, stacks, `creatures`), so `NewObject` ships a fully initialized town and clients roll nothing.

## Experiment (throwaway, reverted)

`Obj::TOWN` removed from `mapOnlyTypes` in `CGameHandler::createObject`; a mod created a castle and a necropolis on day 2 of SoD Arrogance (headless, AI only). Log: `thr_xkebdyvarj/town-check/run3.out`.

- `CTownInstanceConstructor::randomizeObject` throws `(-1 -1 -1) is not visible`: `createNewObject` configures before it anchors. Patched with `tryGetTile` to go on.
- Towns appear, blocking and visitable; clients deserialize them; AI captures both (day 5, day 19) and builds in them.
- Created towns have no buildings at all: no village hall (`initTowns` not run), so no income until the AI builds one.
- Name empty (`initTownNames` not run).
- Crash on day 81: `CGameHandler::giveSpells` -> `std::out_of_range`, `spells` never resized; the AI bought in a town with a mage guild.
- `server:setOwner(town, 0)` with a `TownInstance` fails: `Failed to retrieve class CGObjectInstance* from stack`. The binding accepts only `MapObject` userdata.

## Lua API

`server:createTown(faction, x, y, z [, options]) -> TownInstance`

- `faction`: json key, scoped allowed (`"castle"`, `"core:necropolis"`), resolved as `createObject` resolves subtypes of `town`.
- `x, y, z`: visitable tile (the gate), as `createObject`.
- `options` (all optional):
  - `owner`: `PlayerColor`; default neutral.
  - `buildings`: list of `Building` or `BuildingID`. Requirements are added transitively, then `BUILD_AUTO` buildings whose requirements hold, as `CGameHandler::buildStructure` adds them. Village hall is always added. Absent: the map default (`BuildingID::DEFAULT`): village hall, tavern if owned, dwellings by `TOWNS_STARTING_DWELLING_CHANCES`.
  - `garrison`: list of `{creature, count}` (`Creature` from `LIBRARY:getCreatureByName`), up to 7. Absent: a neutral town rolls the map garrison (`initializeNeutralTownGarrison`), an owned town gets none. `{}` gives an empty garrison.
  - `name`: string, shown as is (`ChangeTownName`, `CGTownInstance::setCustomName`). Absent: random unused faction name.
- Returns the `TownInstance` from game state after apply.

Rejects (throws `std::runtime_error` with method, faction and position):

- unknown faction, faction without town (`Faction::hasTown`);
- position checks of `CGameHandler::checkNewObjectPlacement`, against the appearance the town ends up with, not `getTemplates(terrain).front()` (for towns that is `capitol`, alphabetically first);
- water under the visitable tile;
- `owner` that is not `EPlayerStatus::INGAME` (adding players is `players.md`);
- building the faction lacks, `BuildingID::DEFAULT` in the list, garrison over 7 slots or `count < 1`.

No town count limit: the engine has none (`IGameSettings`, `NumericConstants`).

Also changed: `server:setOwner` accepts `TownInstance` and `HeroInstance` (shared `MapObjectBindings` base) and, for towns, takes the capture path below. `players.md` gives towns to new players through the same call.

## Server sequence

New `IGameEventCallback::createTown(const TownCreationOptions &) -> const CGTownInstance *`, implemented by `CGameHandler::createTown`. All randomness on the server before `NewObject`:

1. `handler.create`; anchor set from the visitable tile before `configureObject` (fixes `randomizeObject`; the generic `createNewObject` gets the same order).
2. `tempOwner` = requested owner; `builtBuildings` = requested closure or `DEFAULT`; `possibleSpells` = `spellh->getDefaultAllowed()`; garrison stacks if given.
3. `CGameState::initTown(CGTownInstance &, vstd::RNG &)`: the per-town body of `CGameState::initTowns`, extracted; `initTowns` loops over it.
4. Name: `CGameState::pickTownName(const CGTownInstance &, vstd::RNG &) -> std::string`, extracted from `initTownNames`, pool minus names of towns on the map.
5. `initObj` (in `CGameHandler::newObject`); an explicit empty garrison is cleared after it.
6. Each dwelling gets one week of base growth (`CCreature::getGrowth`), as `buildStructure` fills a newly built dwelling.
7. `tempOwner` = neutral; placement check with the final `appearance`; `NewObject`.
8. `name` given: `ChangeTownName`.
9. Owner given: capture path, `CGTownInstance::onTownCaptured`: `removeCapitols` (`RazeStructures`), `IGameEventCallback::setOwner` (OWNER pack: `PlayerState` owned objects, `daysWithoutCastle` reset, client town list, AI `dangerHitMap` reset; portal dwelling; `checkVictoryLossConditions`), `changeFogOfWar` over the sight radius.

Why neutral in `NewObject` and the owner after: OWNER apply (`GameStatePackVisitor::visitSetObjectProperty`) updates player state, `CPlayerInterface::objectPropertyChanged` adds the town to the town list, `AIGateway::objectPropertyChanged` resets the danger map. `NewObject` apply does none of these.

## Ownership

- Player without towns: the OWNER apply clears `daysWithoutCastle`, so the 7-day loss countdown stops, as on capture. A player at day 6 without a town is saved by a script giving one before `NewTurnProcessor::onPlayerTurnEnded` checks.
- Capitol: if the owner has one, the new town loses its capitol as a captured town does.
- Neutral towns: random garrison by default, grow weekly through `NewTurnProcessor::updateNeutralTownGarrison` like map towns.
- Eliminated colours are rejected here; reviving one is `players.md`.

## Save compatibility, packs

- No new serialized field, no `ESerializationVersion`. A created town saves and loads like a map town.
- Packs: `NewObject`, `ChangeTownName`, `SetObjectProperty`, `RazeStructures`, `FoWChange`. No new pack.
- Saves need the mod, as for any script content.

## Interaction with ruins and `razeBuilding`

- A created town is an ordinary town: `razeBuilding`, `constructBuilding`, the ruins decay and capture routes work unchanged.
- The ruins look filter of the sample mod ("none of fort, townHall, tavern, ...") matches a neutral created town with the default preset when no dwelling was rolled. Scripts that create towns pass `buildings`, or the engine fix in the epic's Deferred (filter names in the mod's scope) lands first.
- Decay counts created neutral towns by instance name (`town_N` from `generateUniqueInstanceName`); `decayInitiallyNeutral` does not see them as initially neutral unless the script marks them.

## AI

- `AIGateway::newObject` memorizes the town; OWNER pack resets the danger map for an owned town. Towns are read from callbacks every turn. In the experiment AI captured and developed created towns.
- `Nullkiller::baseGraph` (object graph, when `isObjectGraphAllowed`) is built once and not updated for new objects; same gap as `createObject`.

## Tests

- `CGameState::initTown` unit tests: default preset, hordes, shipyard without water, spells by level.
- `createTown` binding tests in `MapScriptTest` style: rejects, options.
- Headless: create neutral and owned towns, give a town to a player without towns at day 6, AI capture, mage guild purchase (the crash path), save/load mid-game.

## Implementation notes (step 8, commits 751de6227..76cacbb91)

- `randomizeObject` failed twice: setup ran before the position was set, and it read the anchor tile, which is outside the map when the gate is at the right edge. It reads the gate tile now.
- `NewObject` delivered objects to clients without their exported bonuses (no village hall no-retreat bonus → AI retreat loop in a siege). Fixed by deserializing with `loadingGamestate=true`; affects every runtime object, so it is a separate upstream PR.
- Garrison stacks are `{creature = ..., count = ...}`; for requirements with alternatives the first is built; runtime names exclude all map town names; a shipyard without water is dropped.
- All core town pictures share one blocked-tile shape and gate offset.
- `CGTownInstance::onTownCaptured` is public. Giving a town on a map with a capture victory condition can win the game at once, as a real capture does.
- `TownCreationTest.mapTownsInitializeAsRecorded` must be re-recorded when town or spell configs change.
