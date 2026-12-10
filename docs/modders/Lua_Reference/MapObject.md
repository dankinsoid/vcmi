# MapObject

A handle to an adventure-map object (event, town, monster, resource, ...): its identity, owner, type and position. Parameters of this type also accept a TownInstance or a HeroInstance. A handle errors when used after its object is removed from the map.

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
