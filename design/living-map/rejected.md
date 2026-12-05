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
