# Rejected

| Idea | Why not |
| --- | --- |
| Build the living map on WoG/ERA with ERM | Windows-only binary patches to the closed H3 executable; the user is on macOS; no path to share the work |
| Engine toggle "endless game" in core | Upstream accepts new gameplay only as content APIs for mods (`CONTRIBUTING.md`, Project goals) |
| Map scripts only (layers 1 and 2, no mod script type) | Random maps and unedited `.h3m` carry no script; the epic requires existing maps. Kept as layer 1, not the whole design |
| Ruins by `removeObject` + creating a ruin object | Loses town identity, events, AI knowledge and campaign data; `createObject` cannot create towns (`initTowns` not run) |
| `ruined` flag on `CGTownInstance` | New serialized state and an engine toggle for one mod; buildings and filters already express it |
| Player razes via a town building whose visit opens a script dialog | Building visits run rewardable configurations; no reward runs a script and no hook covers building visits. Needs scriptable map objects |
| Expose `getFreeTiles` as a list to Lua | Full-map scan and a list of positions every call; random sampling with `isTileFree` is cheaper and needs no position type |
| Script-side scope prefixes in variable names (`"mod.x"` under the map scope) | Mixes with map variables, any script can overwrite them; storage is already keyed by scope |
| Day/week hooks through `LuaScriptPool` contexts | Pool contexts are per thread and must not hold state or coroutines; the dispatcher-owned context is the existing exception |
| Reserve dormant AI colours in the lobby at game start | Players without towns or heroes are eliminated by `checkVanquished` on the first check; needs lobby UI, an engine toggle |
| Run added AI players in the server process | AIs live in clients (`AIFactory` in `CClient`); the server has no AI hosting |
| Revive an eliminated human colour as AI | Its client keeps a `CPlayerInterface` and the lobby maps it to a connection; AI-only colours are enough for the living map |
| Separate `revivePlayer` beside `addPlayer` | Same steps; the colour's state already tells them apart |
| Replace the `PlayerState` object on revival | Clients and AI hold `const PlayerState *`; reset in place instead |
| Sync the client's lobby `StartInfo` with `LobbyUpdateState` during the game | Lobby pack, handled by lobby screens; `PlayerJoinsGame` updates the client copy itself |
| Start a new player's town by capturing another player's town | Can eliminate that player inside `addPlayer`; the script can call `setOwner` afterwards |
| Allow `town` in `createObject` | Skips `initTowns`/`initTownNames`: no village hall, no name, unsized `spells` (crash in `giveSpells`), and no way to pass buildings, garrison, owner (experiment in `towns.md`) |
| Run town init on clients after `NewObject` | Rolls dwellings, spells, names on each client; randomness belongs to the server and `NewObject` already ships every town field |
| New `NewTown` pack | `NewObject` serializes the whole `CGTownInstance`; nothing is missing |
| Send the owner inside `NewObject` | Its apply skips `PlayerState` owned objects, `daysWithoutCastle`, the client town list and the AI danger map; the OWNER pack does all of them |
| Clients run the terrain operation from a seed in the pack | Every client must consume the RNG identically on an identical map; any divergence desyncs silently. Shipping final tiles costs ~20 bytes per tile |
| Ship whole `TerrainTile` in the terrain pack | Carries object lists; apply could detach objects from tiles. Only surface fields are sent |
| ERM-style single-tile set with an explicit view (`TR:T`) | Scripts would compute transitions themselves; without `expandSelection` borders render broken |
| Skip tiles under objects instead of rejecting the terrain call | Leaves holes whose transitions were computed for the full set; the result differs from what the script asked |
| Re-pick object pictures after a terrain change | Needs a new appearance pack for a cosmetic gain |
| `createObject` with an explicit template index for obstacles | Needs a template read API (sizes, masks) in Lua; a random fitting template gives variety and placement in tight spots |
