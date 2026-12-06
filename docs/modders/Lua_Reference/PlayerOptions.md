# PlayerOptions

Settings of an AI player brought into the game by AdventureServer:addPlayer.

### town

Neutral town the player gets as a capture. Required.

- type: [`TownInstance`](TownInstance.md)

### faction

Faction of the heroes the player's tavern offers, as returned by Faction:getJsonKey, e.g. 'core:necropolis'; the mod scope may be omitted. Default: the faction of the town.

- type: `string?`

### team

Player in the game whose team the new player joins, one of ENUM.PlayerColor; its allies see what the new player sees. Default: a team allied with nobody, or the old team of an eliminated player that was alone in it, with the map it explored.

- type: `integer?`

### hero

Whether a hero native to the faction with a full army stands in the town, for free. Default: true.

- type: `boolean`
