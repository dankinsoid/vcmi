# ObjectVisit

A finished visit of a hero to a map object, passed to the `onObjectVisited` function of a map script.

### object

Visited object, or nil if the visit removed it, such as a defeated monster.

- type: [`MapObject`](MapObject.md)

### hero

Visiting hero, or nil if the hero died during the visit.

- type: [`HeroInstance`](HeroInstance.md)

### player

Owner of the visiting hero when the visit started.

- type: `integer`

### previousOwner

Owner of the object when the visit started. Differs from the current owner after a capture.

- type: `integer`

### objectType

Scoped JSON key of the object type, as returned by `MapObject:getTypeName`.

- type: `string`

### objectSubtype

Scoped JSON key of the object subtype, as returned by `MapObject:getSubtypeName`.

- type: `string`

### x

X coordinate of the tile the object is visited from.

- type: `integer`

### y

Y coordinate of the tile the object is visited from.

- type: `integer`

### z

Level of the tile the object is visited from.

- type: `integer`
