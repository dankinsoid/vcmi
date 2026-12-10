# ObjectTemplate

The picture of a map object: its animation and the type and subtype it belongs to.

### animation

Name of the animation as the engine stores it; accepted by the 'template' option of AdventureServer:createObject.

- type: `string`

### type

Scoped JSON key of the object type, as MapObject:getTypeName returns it.

- type: `string`

### subtype

Scoped JSON key of the object subtype, as MapObject:getSubtypeName returns it.

- type: `string`
