# ObstacleFilter

Selects the obstacles that AdventureServer:replaceObstacles puts in.

### types

Obstacle types: 'mountain', 'tree', 'lake', 'crater', 'rock', 'plant', 'structure', 'animal', 'other'. Only obstacles of these types are replaced. Default: the types of 'sets', or every type.

- type: `string[]?`

### sets

Obstacle sets, by the keys of the biomes in config/biomes.json or of mods, e.g. 'autumnOakTrees'; the mod scope may be omitted. Default: every set of the types.

- type: `string[]?`
