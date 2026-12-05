# Faction

A town/army faction definition (Castle, Rampart, Inferno, …). Identifies the kind, not a placed town; use Game lookups for the latter.

### getJsonKey

Returns the JSON key (mod-scoped identifier) of this entity.

- returns `string`

### hasTown

True if this faction has town belonging to it in the game. Usually true for all factions other than neutral

- returns `boolean`

### getBuildingByName

Returns a building of this faction's town, including buildings that mods add to it.

- param `name`: `string` — Key of the building in the faction's town, such as 'fort', or a scoped key such as 'core:fort'.

- returns [`Building`](Building.md) — The building, or nil when the town of this faction has no such building.
