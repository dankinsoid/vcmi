# Game

Adventure-map query interface. Provides world-level lookups: current date, players, towns, heroes, and map objects accessible to the calling script's owner.

### getHero

Returns the hero by its object identifier, or nil if not found.

- param `objectID`: `integer` — Map object identifier of the hero to fetch.

- returns [`HeroInstance`](HeroInstance.md)

### getObj

Returns the map object by its identifier, or nil if not found.

- param `objectID`: `integer` — Map object identifier of the object to fetch.

- returns [`MapObject`](MapObject.md)

### getResource

Returns the amount of the given resource owned by the player.

- param `player`: `integer` — Player whose treasury is queried.
- param `resource`: [`ResourceType`](ResourceType.md) — Resource to read, as returned by Services:getResourceByName.

- returns `integer` — Amount of that resource the player currently owns.

### getCalendar

Returns the calendar object for the current in-game date.

- returns [`Calendar`](Calendar.md) — Calendar for the current in-game date.

### getDifficulty

Returns the current game difficulty level.

- returns [`Difficulty`](Difficulty.md) — Current game difficulty; compare against ENUM.Difficulty (pawn..king).

### getMapVariable

Reads back a named value saved earlier with AdventureServer:setMapVariable. Values survive saving and loading, so this is how a script remembers state between visits. Variables belong to the calling script: the map script and each mod see only their own.

- param `name`: `string` — Name of the variable to read, as stored with AdventureServer:setMapVariable.

- returns `any` — The stored value, or nil when nothing was ever stored under that name.

### hasMapVariable

Checks whether a variable of the calling script has ever been set, which lets a script tell "unset" apart from a stored value of 0 or false.

- param `name`: `string` — Name of the variable to check.

- returns `boolean` — True when a value has been stored under that name.

### playerIsHuman

Tells whether the given player is controlled by a human.

- param `player`: `integer` — Player color index to check.

- returns `boolean` — True when that player is controlled by a human, false for an AI or an unused color.

### getPlayerStatus

Returns whether the player is still playing, has won, or has been defeated.

- param `player`: `integer` — Player whose status is queried.

- returns [`PlayerStatus`](PlayerStatus.md) — Current status; compare against ENUM.PlayerStatus.

### getPlayerFaction

Returns the town faction a player started the map with.

- param `player`: `integer` — Player whose starting faction is queried.

- returns [`Faction`](Faction.md) — The town faction the player began the map with, or nil when the player has none.

### wasQuestProposed

Tells whether a player has already seen the object's current quest proposed, so a script can show the progression text instead of the proposal text on a repeat visit.

- param `target`: [`MapObject`](MapObject.md) — The quest source (seer hut / quest guard) to check.
- param `player`: `integer` — Player to check.

- returns `boolean` — True once the player has already been offered the object's active quest.

### getHeroByType

Finds the hero of the given type placed on the map.

- param `heroType`: [`HeroType`](HeroType.md) — Hero type to look for, as returned by Services:getHeroTypeByName.

- returns [`HeroInstance`](HeroInstance.md) — The hero of that type currently on the map, or nil when no such hero exists.

### playerDestroyedObject

Tells whether the given player destroyed the given map object.

- param `player`: `integer` — Player to check.
- param `target`: [`MapObject`](MapObject.md) — Map object to check, e.g. a wandering monster or a hero.

- returns `boolean` — True when that player destroyed the object.

### getObjectByName

Looks up a map object by its instance name.

- param `objectName`: `string` — Instance name of the object, as resolved through the questObjects table.

- returns [`MapObject`](MapObject.md) — The map object with that instance name, or nil when the name is empty or unknown.

### getMapSize

Returns the dimensions of the map. Valid coordinates are 0 to width - 1, 0 to height - 1 and 0 to levels - 1.

- returns `integer, integer, integer` — Width, height and number of levels (2 for maps with an underground).

### getTile

Returns the tile at the given position.

- param `x`: `integer`
- param `y`: `integer`
- param `z`: `integer` — Level, 0 for the surface.

- returns [`Tile`](Tile.md) — The tile, or nil when the position is outside the map.

### isTileFree

True if the tile is land of a passable terrain, not blocked by an object and not guarded by a wandering monster: the tiles the engine spawns wandering monsters on.

- param `x`: `integer`
- param `y`: `integer`
- param `z`: `integer` — Level, 0 for the surface.

- returns `boolean` — False outside the map.

### isVisibleFor

True if the tile is revealed to the team of the player.

- param `x`: `integer`
- param `y`: `integer`
- param `z`: `integer` — Level, 0 for the surface.
- param `player`: `integer` — Player whose team fog of war is checked.

- returns `boolean` — False outside the map and for the neutral player.

### getObjectsOnTile

Returns the objects that can be visited on the tile or block it.

- param `x`: `integer`
- param `y`: `integer`
- param `z`: `integer` — Level, 0 for the surface.

- returns [`MapObject[]`](MapObject.md) — Objects ordered by identifier; empty outside the map.

### getGuardingCreatures

Returns the monsters that attack a hero stepping on the tile, regardless of fog of war.

- param `x`: `integer`
- param `y`: `integer`
- param `z`: `integer` — Level, 0 for the surface.

- returns [`MapObject[]`](MapObject.md) — Monsters ordered by identifier; empty outside the map.

### getObjectsInArea

Returns the objects whose position, as returned by MapObject:getPosition, lies in the rectangle between the two corners, both included.

- param `x1`: `integer`
- param `y1`: `integer`
- param `x2`: `integer`
- param `y2`: `integer`
- param `z`: `integer` — Level, 0 for the surface.

- returns [`MapObject[]`](MapObject.md) — Objects ordered by identifier.

### getTowns

Returns every town on the map.

- returns [`TownInstance[]`](TownInstance.md) — Towns ordered by identifier.

### getTownByObject

Returns the town interface of a map object.

- param `target`: [`MapObject`](MapObject.md) — Map object, for example one returned by getObjectsOnTile.

- returns [`TownInstance`](TownInstance.md) — The same object as a town, or nil when it is not a town.
