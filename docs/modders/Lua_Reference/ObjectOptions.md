# ObjectOptions

Optional settings of an object placed by AdventureServer:createObject.

### template

Animation name of the picture to place, from MapObject:getTemplate, in any letter case. The picture may share tiles with other obstacles, as pictures on maps do; any other object on a tile still refuses it. Default: a random picture among those of the terrain that fit there, on free tiles.

- type: `string?`

### anyTerrain

Only with 'template': places the picture even where its terrain does not allow it, such as a snow picture on grass, for seasonal pictures. Every other check of createObject stays. AdventureServer:setObjectTemplate reads only this option. Default: false.

- type: `boolean?`
