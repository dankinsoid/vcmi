# TownInstance

A town on the adventure map. Provides its owner and what has been built in it.

### getOwner

Returns the owner of this map object.

- returns `integer` — Player that owns this object, or the neutral player when unowned.

### getInstanceName

Returns the map-unique instance name identifying this object. Store it in a map variable to refer to the object later and resolve it with Game:getObjectByName.

- returns `string` — The object's unique instance name, as set in the map editor or auto-generated.

### getId

Returns the identifier of this object. Identifiers of removed objects may be reused, so store the instance name to refer to an object across turns.

- returns `integer` — Object identifier, as accepted by Game:getObj.

### getPosition

Returns the tile a hero visits this object from, or the anchor tile of an object that can not be visited.

- returns `integer, integer, integer` — x, y and z (level) of the tile.

### getTypeName

Returns the type of this object as declared in the object configuration.

- returns `string` — Scoped JSON key of the object type, e.g. 'core:creatureBank'.

### getSubtypeName

Returns the subtype of this object as declared in the object configuration.

- returns `string` — Scoped JSON key of the object subtype, e.g. 'core:cyclopsStockpile'.

### getTemplate

Returns the picture the object is drawn with. Placing an object of the same type and subtype with this animation as the 'template' option of AdventureServer:createObject gives the same picture.

- returns [`ObjectTemplate`](ObjectTemplate.md) — The picture of this object.

### getBuildings

Returns the buildings that have been built in this town, upgrades of other buildings among them.

- returns [`Building[]`](Building.md) — Every building standing in this town.

### getVisitingHero

Returns the hero that stands in the town entrance, or nil when there is none.

- returns [`HeroInstance`](HeroInstance.md) — Hero visiting the town, or nil.

### getGarrisonHero

Returns the hero that guards the town as part of its garrison, or nil when there is none.

- returns [`HeroInstance`](HeroInstance.md) — Hero in the town garrison, or nil.

### getFaction

Returns the faction (Castle, Rampart, Tower...) of this town.

- returns [`Faction`](Faction.md) — Faction of the town, comparable with the result of Services:getFactionByName.
