# Tile

A tile of the adventure map: its terrain, road, river and whether objects block or occupy it. Valid only during the call that returned it; do not keep it between calls.

### getTerrain

Returns the terrain type of this tile.

- returns `string` — JSON key of the terrain, e.g. 'core:grass'.

### isWater

True if the terrain of this tile is water.

- returns `boolean`

### isBlocked

True if an object blocks this tile, so heroes can not stand on it.

- returns `boolean`

### isVisitable

True if at least one object can be visited on this tile.

- returns `boolean`

### getRoad

Returns the road type on this tile.

- returns `string?` — JSON key of the road, or nil when the tile has no road.

### getRiver

Returns the river type on this tile.

- returns `string?` — JSON key of the river, or nil when the tile has no river.
