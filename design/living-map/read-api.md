# Map read API

Bindings over `IGameInfoCallback` / `CGameInfoCallback`. No packs, no serialized state, no `ESerializationVersion`. Available to every script that receives `Game` (pool scripts too); on the server it reads the full state. Thread: whatever thread calls the script; all methods are const reads. Positions follow `LuaStack::push(const int3 &)`: three values `x, y, z`. PR: [read API](prs.md#pr-1-map-read-api).

## Game

| Signature | Engine call | Note |
| --- | --- | --- |
| `game:getMapSize() -> width, height, levels` | `IGameInfoCallback::getMapSize` | |
| `game:getTile(x, y, z) -> Tile?` | `IGameInfoCallback::getTile` | nil outside the map (`isInTheMap`) |
| `game:isTileFree(x, y, z) -> boolean` | predicate of `CGameInfoCallback::getFreeTiles`, extracted into a function | land, passable terrain, not blocked; also false when a monster guards the tile (`guardingCreaturePosition`), the Nullkiller workaround in `getFreeTiles` |
| `game:isVisibleFor(x, y, z, player) -> boolean` | `IGameInfoCallback::isVisibleFor(int3, PlayerColor)` | fog of war of the player's team |
| `game:getObjectsOnTile(x, y, z) -> MapObject[]` | `TerrainTile::visitableObjects` + `blockingObjects` | deduplicated, sorted by object id |
| `game:getObjectsInArea(x1, y1, x2, y2, z) -> MapObject[]` | scan of `CMap::objects` by visitable position | rectangle, inclusive; iterates objects, not tiles; sorted by object id |
| `game:getTowns() -> TownInstance[]` | `CMap::getAllTowns` | sorted by object id |
| `game:getTownByObject(object) -> TownInstance?` | `getTown(object->id)` | nil for non-towns |

`getFreeTiles` itself is not exposed: scanning a 252x252x2 map each day in Lua is the cost to avoid. Scripts sample random coordinates with `server:random` and test them with `isTileFree` and `isVisibleFor`.

## Tile

New proxy `Tile` (`RawPointerWrapper<const TerrainTile>`, `luascript/api/adventure/Tile.*`). Valid during the hook call only; scripts do not keep it.

| Signature | Source |
| --- | --- |
| `tile:getTerrain() -> string` | `getTerrain()->getJsonKey()`, e.g. `core:grass` |
| `tile:isWater() -> boolean` | `TerrainTile::isWater` |
| `tile:isBlocked() -> boolean` | `TerrainTile::blocked` |
| `tile:isVisitable() -> boolean` | `TerrainTile::visitable` |
| `tile:getRoad() -> string?`, `tile:getRiver() -> string?` | json keys, nil when none |

## MapObject

Added to `MapObjectProxy` (`luascript/api/adventure/MapObject.*`):

| Signature | Source |
| --- | --- |
| `object:getPosition() -> x, y, z` | `visitablePos()` (anchor for non-visitable objects) |
| `object:getTypeName() -> string` | `getObjectHandler().getTypeName()`, scoped like `createObject` expects |
| `object:getSubtypeName() -> string` | `getObjectHandler().getSubTypeName()` |
| `object:getId() -> integer` | `id`; matches `Game:getObj` |

Persisting a reference: store `getInstanceName()` in a map variable, resolve with `game:getObjectByName`. Instance names of created objects come from `CMap::generateUniqueInstanceName`.

`TownInstance` and `HeroInstance` get the same methods through a shared binding group `MapObjectBindings<Leaf>` (`EntityBindings` pattern; the methods live on `CGObjectInstance`).
