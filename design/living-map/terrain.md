# Runtime terrain change

Lua scripts repaint terrain, roads and rivers and add or remove obstacles during a game. Server-only, like the [write API](write-api.md). Code refs are to branch `living-map` at d3c7b04a1.

## Engine facts the design relies on

- `CDrawTerrainOperation` (`lib/mapping/CMapOperation.cpp`) works on a `CMap *` in place. `expandSelection` also changes the terrain type of neighbours that would form an invalid pattern, so the changed set is larger than the request and not known in advance. `updateTerrainViews` rolls `terView` with the RNG for every tile in `invalidatedTerViews` (changed tiles and their neighbours). `undo` re-rolls views instead of restoring them.
- `CDrawRoadsOperation` / `CDrawRiversOperation` (`lib/mapping/CDrawRoadsOperation.cpp`) set the type on the selection and re-pick `roadDir`/`riverDir` and flip bits on the selection plus a 1-tile border. `RoadId::NO_ROAD` / `RiverId::NO_RIVER` erase.
- `TerrainTile` is saved whole with `CMap`; terrain fields: `terrainType, terView, riverType, riverDir, roadType, roadDir, extTileFlags`. Bit 7 of `extTileFlags` is Favourable Winds (`CGameState` init); the rock pattern path (`diffImages`) writes `extTileFlags = 0`.
- Derived state: `CMap::guardingCreaturePositions` depends on land/water (`CMap::guardingCreaturePosition`) and is serialized; coastal status (`CMap::isCoastalTile`), battlefield (`CGameState::battleGetBattlefieldType`), movement cost and digging are computed live.
- Client renderer: `MapRendererTerrain::checksum` is a constant for non-animated terrain, so `MapViewCache::update` never redraws a repainted tile by itself. `MapViewCache::invalidate` exists only per object. `MapRendererRoad::renderTile` also draws the road of the tile above.
- Minimap: `CMinimap::updateTiles` refreshes given tiles; `AdventureMapInterface::onMapTilesChanged` reaches it.
- Paths: `PathfinderCache` keys on the hero bonus tree version, so terrain changes need `CGameInterface::invalidatePaths` (as `NewObject` does in `ApplyClientNetPackVisitor::visitNewObject`). Nullkiller: `AINodeStorage::getAccessibility` re-reads tiles each pathfinding generation; persistent state is `Nullkiller::pathfinderInvalidated`, the danger hit map and the static `Nullkiller::baseGraph` (only with cheats and `allowObjectGraph`, off by default in `config/ai/nk2ai/nk2ai-settings.json`).
- Fog of war: clients hold the whole map; renderer and minimap hide unrevealed tiles (`tryGetTile`). Revealed tiles never re-fog, so a change on a revealed tile is visible at once.
- Network: `NetworkConnection::messageMaxSize` 64 MB; `BinaryDeserializer::readAndCheckLength` only warns above 10^6 elements.

## Pack

`SetTerrainTiles : CPackForClient` in `lib/networkPacks/PacksForClient.h`, registered as the next id in `lib/serializer/RegisterTypes.h`.

```cpp
struct TileSurface { int3 pos; TerrainId terrain; ui8 terView; RiverId river; ui8 riverDir; RoadId road; ui8 roadDir; ui8 extTileFlags; };
std::vector<TileSurface> tiles; // sorted by pos
```

- The server computes the result; the pack carries final values, clients never run an operation or touch an RNG. One pack type for terrain, roads and rivers.
- Object lists are not in the pack; apply cannot detach objects from tiles.
- Apply, `GameStatePackVisitor::visitSetTerrainTiles`: write the fields through a new `CMap::setTileSurface`, keep bit 7 of the old `extTileFlags`, then `calculateGuardingGreaturePositions` over the bounding box plus 1.
- Size: about 20 bytes per changed tile. Requests are capped at 4096 tiles per call (64x64), so a pack stays under ~150 KB including the expansion.
- Save compatibility: no new serialized state (`TerrainTile` is already saved), no `ESerializationVersion`. Older saves load unchanged; a save made after a change stores the changed tiles.

## Server computation

New lib helper `lib/mapping/MapSurfaceChange.{h,cpp}`:

```cpp
std::vector<TileSurface> computeTerrainChange(CMap &, const std::vector<int3> &, TerrainId, vstd::RNG &);
std::vector<TileSurface> computeRoadChange(CMap &, const std::vector<int3> &, RoadId, vstd::RNG &);
std::vector<TileSurface> computeRiverChange(CMap &, const std::vector<int3> &, RiverId, vstd::RNG &);
```

1. Drop requested tiles that already have the target type (otherwise their views re-roll for nothing).
2. Snapshot the terrain fields of the affected levels (8 bytes per tile, 0.5 MB for 252x252).
3. Construct the operation directly (not through `CMap::getEditManager`, whose undo stack would keep every runtime change) and `execute` it on the server map with `CGameHandler::getRandomGenerator()`; decorations percentage 15, as `RmgMap::getDecorationsPercentage`.
4. For terrain: tiles that became water or rock lose road and river; run the road/river operation with `NO_ROAD`/`NO_RIVER` on them in the same pass so neighbours re-pick directions.
5. Diff against the snapshot, restore the snapshot (RAII guard, also on exception), return the diff.

The server map is touched only on the server thread and restored before the pack, so `sendAndApply` remains the only committed change. Clients and AI read their own `CGameState`.

`IGameEventCallback::changeTerrain / changeRoads / changeRivers(const std::vector<int3> &, id) -> int` (`lib/callback/IGameEventCallback.h`), implemented in `CGameHandler`: validate the request, compute, validate the diff, `sendAndApply(SetTerrainTiles)`, return the diff size.

## Rejections

Throw `std::runtime_error` naming method, tile and reason; the whole call is rejected, nothing changes.

| Check | Where | Why |
| --- | --- | --- |
| Tile outside the map, more than 4096 tiles, unknown terrain/road/river | request | content error |
| A changed tile (diff, not request) holds a visitable or blocking object and changes land/water class or becomes impassable | diff | heroes, boats, towns and objects on water or rock break movement, embarking and visits; expansion near coasts can hit such tiles, so check the result |
| Grail tile becomes water or impassable | diff | `getDiggingStatus` returns `WRONG_TERRAIN`; a grail victory becomes impossible |
| Road or river on water or rock | request | no road/river sprites for them; not walkable as road |

Land-to-land changes under objects are allowed: towns, heroes and mines keep working; terrain-specific object pictures stay as they are (cosmetic). Painting rock on free tiles is allowed; enclosing a hero is the script's choice.

## Client

`ApplyClientNetPackVisitor::visitSetTerrainTiles` (`client/NetPacksClient.cpp`):

- `callAllInterfaces(cl, &CGameInterface::invalidatePaths)`.
- `GAME->map().onTerrainChanged(tiles)`: new `CMapHandler` method and `IMapObjectObserver::onTerrainChanged`; `MapViewController` calls a new `MapViewCache::invalidate(context, const std::vector<int3> &)` that resets checksums of the tiles and the tile below each (road overlap). Every map view (adventure, puzzle, world view) is an observer.
- `callAllInterfaces(cl, &IGameEventsReceiver::terrainChanged, positions)`: new virtual with empty default. `CPlayerInterface` -> `adventureInt->onMapTilesChanged(positions)` (minimap). `AIGateway` -> `invalidatePathfinderData`, `invalidatePaths`, `dangerHitMap->resetTileOwners()`, and `Nullkiller::baseGraph.reset()` when the object graph is in use.
- Threading: apply runs under `CGameState::mutex` in `CClient::handlePack`, as for every pack.

## Lua API

`AdventureServer` methods, server thread only, errors as in [write API](write-api.md):

| Signature | Note |
| --- | --- |
| `server:setTerrain(tiles, terrain) -> integer` | `tiles`: array of `{x, y, z}`; `terrain`: json key (`"core:snow"`, scope optional), as `Tile:getTerrain` returns. Returns the number of changed tiles, including the expansion |
| `server:setRoad(tiles, road?) -> integer` | `road`: `"core:dirtRoad"` ...; `nil` removes |
| `server:setRiver(tiles, river?) -> integer` | `nil` removes |

- `LuaStack` reads `int3` as three stack values; the tile list needs its own `get` for an array of `{x, y, z}` tables (the generic `get(std::vector<T>)` would call the three-slot `get(int3)`).
- Rectangles are a Lua helper building the list, not separate C++ entry points.
- Determinism: the client never re-rolls; scripts take randomness from `server:random`.

## Obstacles

Obstacles are ordinary non-visitable objects (`config/objects/generic.json`, "Decorations": `mountain`, `pineTrees`, `oakTrees`, `rock`, `lake`, ..., handler `static`, subtype `object`). Step 3 `createObject` and `removeObject` already handle them.

Runtime check (throwaway mod with an `adventureEvent` script, `--headless --testmap Maps/Arrogance`, 171 days, no crash; logs in `thr_xkebdyvarj/terrain-check/run1.out`, `run3.out`):

- `removeObject` removed 40 obstacles around towns on day 2; their tiles that no other obstacle covered became unblocked. AI heroes stood on those freed tiles 38 times between days 8 and 171, so paths use them.
- `createObject(type, "object", x, y, z)` placed 17-18 obstacles (pine/oak trees, rock, mound, crater, trees, one mountain). The position is the bottom-right anchor (`CGameHandler::createNewObject`, non-visitable branch). No hero ever stood on a created footprint; AI ran without new errors (9 "cannot reach" goal failures in 171 days vs 470 in 299 days of the step 5 run without obstacles).
- Problem: `createNewObject` and `checkNewObjectPlacement` always take `getTemplates(terrain).front()`. Every `pineTrees` is the same 1-tile picture, and `mountain` is always its 12-tile template, so most mountain placements failed with "tile is occupied" or "outside the map". `lake` has no template for `core:rough`.
- Problem (step 3, not terrain): after `server:removeObject(o)`, `o:getTypeName()` returned `core:nothing`. `RemoveObject` apply frees the object (`CMap::eraseObject`), and the proxy keeps a raw pointer, so a script that uses the object after removal reads freed memory. The binding comment covers only the visited case.

Fix (part of the obstacle PR):

- `checkNewObjectPlacement` returns the chosen template; `createNewObject` takes it. For objects without a visitable tile, choose with the server RNG among the terrain's templates whose blocked tiles are inside the map and free; reject when none fits. Visitable objects keep `front()`, so step 3 behaviour does not change.
- Reject placements whose blocked tiles cover the grail tile (`TILE_OCCUPIED` would block digging).
- Docs of `removeObject`: the object must not be used after the call. Binding-side fix (proxy by `ObjectInstanceID`) deferred.

## PRs

- PR 6a: `SetTerrainTiles`, `MapSurfaceChange`, `IGameEventCallback::changeTerrain/Roads/Rivers`, client invalidation, `IGameEventsReceiver::terrainChanged`, AI. Tests: lib test of compute + diff + restore on a small `CMap` (changed set includes the expansion, snapshot restored, rejected class change leaves the map unchanged); pack apply keeps object lists and winds bit.
- PR 6b: Lua `setTerrain/setRoad/setRiver`, `LuaStack` tile list, `MapScriptTest` cases, docs.
- PR 6c: obstacle template choice and grail check in `createObject`. Independent of 6a.

## Cost and risk

| Part | Cost | Risk |
| --- | --- | --- |
| Lib compute + pack + apply | 1 day | medium: operations were written for the editor; unexpected expansion, "No pattern detected" warnings |
| Server API + rejections | 0.5 day | low |
| Client renderer, minimap, paths | 1 day | high: constant terrain checksum means a missed invalidation shows stale tiles; needs a GUI check on adventure map, world view and both levels |
| AI | 0.25 day | low: same invalidation as `newObject`; object graph only with cheats |
| Lua bindings + tile list | 0.5 day | low |
| Tests + docs | 1 day | |
| Obstacle template fix | 0.5 day | low |

Total about 4.5 days.

## Minimal first version

PR 6c, then 6a + 6b with terrain and roads; rivers come with no extra cost through the same helper but are not needed by the mod. Visible results for the mod: blight spreading around ruins (grass to swamp/wasteland), roads decaying near ruins, forests growing (`pineTrees` at random fitting templates), areas cleared of obstacles. All gameplay-visible changes go through revealed tiles at once, which answers the play-test complaint that changes went unnoticed.

## Implementation notes (step 7, commits 2eca4bbfe..62d7a46d4)

- Object handles in Lua resolve by `ObjectInstanceID` on every use; a removed object raises a Lua error. The deferred `removeObject` fix above is done.
- AI resets the hit map as well as tile owners.
- Error prefixes are `changeTerrain:`, `changeRoads:`, `changeRivers:`.
- "Class change" = change of water or passability (covers land<->water and <->rock).
- `CDrawRiversOperation::updateTile` wipes the Favourable Winds bit; the diff masks it back and apply keeps it.
- Runtime save/load not testable headless; covered by a unit roundtrip test.
