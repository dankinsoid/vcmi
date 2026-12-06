# TownOptions

Optional settings of a town placed by AdventureServer:createTown. A missing field takes the value a town placed by the map would have.

### owner

Player that gets the town, as a capture gives it, one of ENUM.PlayerColor. Default: neutral.

- type: `integer?`

### buildings

Buildings to erect, from Faction:getBuildingByName, or their numbers. Their requirements and the automatic buildings they enable are erected too, and a village hall always. Default: the starting buildings of a map town - a village hall, a tavern for an owned town and random dwellings.

- type: `(Building|integer)[]?`

### garrison

Up to 7 stacks of the garrison; an empty table gives an empty garrison. Default: a neutral town gets the random garrison of a map town, an owned town none.

- type: [`GarrisonStack[]?`](GarrisonStack.md)

### name

Name shown as is. Default: a random name of the faction that no town on the map has.

- type: `string?`
