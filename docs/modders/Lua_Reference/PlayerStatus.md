# PlayerStatus

Whether a player is still playing, has won, or has lost.

| Key | Value | Description |
| --- | ----- | ----------- |
| `none` | -1 | No player has this colour, so AdventureServer:addPlayer may bring one in. |
| `ingame` | 0 | Player is still playing. |
| `loser` | 1 | Player has been defeated and is out of the game. |
| `winner` | 2 | Player has won the game. |
