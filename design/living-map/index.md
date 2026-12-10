# Living map: design of record

One line per section. Headings are citation anchors; never rename or renumber them.

- `rejected.md` - ideas considered and rejected
- `layers.md` - scripting layers 1-3, shared dispatcher model, hook chain
- `hooks.md` - the five hooks: signatures, call sites, blocking rules
- `mod-script-type.md` - `adventureEvent` declaration, parameters, variable scope, Lua state
- `read-api.md` - `Game`, `Tile`, `MapObject` read bindings
- `write-api.md` - `createObject`, `createWanderingMonster`, `resetObject`, `razeBuilding`
- `ruins.md` - ruins look via building and filters, decay and capture routes
- `sample-mod.md` - unquiet land sample mod outline and parameters
- `rules.md` - persistence, determinism, threading, errors
- `prs.md` - split into upstream PRs
- `forks.md` - open API-shape choices with recommendations
- `players.md` - new AI players during a running game: free and eliminated colours, `addPlayer`, `PlayerJoinsGame`
- `towns.md` - runtime town creation: `createTown`, init steps shared with `initTowns`, ownership through the capture path
- `terrain.md` - runtime terrain, roads, rivers and obstacles: `SetTerrainTiles` pack, rejections, client and AI invalidation, obstacle check
- `passability.md` - reachability-preserving and surprise modes, local topology check
- `seasons.md` - season cycle per tile from the original map, season table, `replaceObstacles`, magic land mode
