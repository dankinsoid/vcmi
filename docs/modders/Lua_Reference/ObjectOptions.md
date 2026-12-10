# ObjectOptions

Optional settings of an object placed by AdventureServer:createObject.

### template

Animation name of the picture to place, from MapObject:getTemplate, in any letter case. Default: a random picture among those of the terrain that fit there.

- type: `string?`

### anyTerrain

Only with 'template': places the picture even where its terrain does not allow it, such as a snow picture on grass, for seasonal pictures. Every other check of createObject stays. Default: false.

- type: `boolean?`
