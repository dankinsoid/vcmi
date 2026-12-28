---
dose: research
mode:
---

## Goal

A living adventure map in VCMI: the map keeps changing while the game runs (threat waves, refilled treasure, seasons, ruined towns, regenerated areas, new AI players), so a long or post-victory game stays interesting.

Done: the mechanics agreed in the design run as a mod on the fork branch `living-map` on top of `upstream/develop`, through content APIs (Lua script types, `AdventureServer` methods, JSON). Every engine change is split so it can become a separate upstream PR.

Non-goals: opening upstream PRs or issues (the user does that), engine toggles in core, support for 1.7.x.

## Checklist

- [x] Engine, Lua and upstream research: `research/endless-game.md`, `research/concept-options.md`, `research/upstream-alignment.md`
- [x] Options 1 and 2 prepared for play: `research/endless-test-results.md`. The user has not played them; that is no longer a blocker (ADR 0002)
- [x] Build environment: worktree `/Users/danil/Code/vcmi-living-map`, tools pinned in its `mise.local.toml` (cmake from PyPI), Conan prebuilt deps, preset `macos-arm-conan-ninja-release` built as RelWithDebInfo. Rebuild: `mise exec -- cmake --build --preset macos-arm-conan-ninja-release`. Temporary HOME: `/Users/danil/.bb/thread-storage/thr_xkebdyvarj/vcmi-home`
- [x] ERM parity map: `research/erm-parity.md`. Most gaps are Lua bindings over existing engine calls; mod-level event hooks, terrain change, new players and area regeneration need engine work
- [x] Mechanics proposal: first slice = unquiet land + ruins (see Decisions)
- [x] AI-only runs on `develop`: 1.7.5 crashes gone. `--headless --testmap` ran 311 days in 77 s; `--onlyAI --spectate --spectate-skip-battle` runs. GUI spectator without skip crashes at the end of the first battle (`BattleStacksController::getHoveredStacksUnitIds`), see Deferred
- [x] Architecture and Lua API design for the first slice: `design/living-map/`, ADR 0003
- [ ] Implementation of the first slice on `living-map`, in `design/living-map/prs.md` order, sequential:
  - [x] 1. Map read API: commits 5d73f2c29..d5e4850af on `living-map`, `MapScriptTest` 21/21, headless runtime check passed
  - [x] 2. Hooks in the map-script dispatcher: commits 63dffc52a..a6889a37c, `MapScriptHookTest` 8 tests, full suite 1555 pass, 141-day headless run
  - [x] 3. Map write API: commits c362df199..2ee0eaedd. `createObject` rejects artifacts, scrolls, teleporters, obelisks, quest guards and map-only types; `resetObject` rejects map-configured rewards (Pandora, events, seer huts). Headless run to day 38 and save/load mid-game kept created objects
  - [x] 4. `adventureEvent` mod script type: commits fa1144f69..d3c7b04a1. Hook-only `AdventureEventDispatcher` base; variables scoped to the calling script; clients build no adventure contexts. Headless runs on SoD Arrogance (147 days), a random map (99 days) and save/load
  - [x] 5. Sample mod: repo `/Users/danil/Code/vcmi-mod-living-map` (8e834f5, e264d5d). Headless runs: SoD 322 days, random 108x108x2 261 days, raze submod 493 days, 0 script errors, no AI loops. Ruins look not yet seen on screen. Play setup: `/Users/danil/.bb/thread-storage/thr_xkebdyvarj/vcmi-play-home/play.sh`
- [ ] Second slice (approved 2026-12-06; endless-game/resource quick fix skipped by the user):
  - [x] 6. Design: `design/living-map/terrain.md`, `towns.md`, `players.md`. Obstacles: `removeObject` works; `createObject` works but always picks the first template
  - [x] 7. Binding fixes + terrain: commits 2eca4bbfe..62d7a46d4. 154-day headless run: 744 terrain packs, client tiles match server (5005/0), AI unaffected. GUI rendering not yet seen by eye
  - [x] 8. Runtime towns: commits 751de6227..76cacbb91. 201-day headless run, AI captures, develops and buys mage guilds in created towns; a gifted town stops the 7-day countdown
  - [x] 9. New players: commits 12b9dd293..63cd39002 (+ faction key change). 195-day run: added colours play, revived twice, fight, get eliminated again; save/load at day 45 keeps their AIs; 0 rejected requests
  - [x] 10. Mod rework: mod commits 39afb53, 2bb5975, 0db5fa7 (chronicle: settlements, new powers, roads, land shifts; blighted lairs; lighter treasure; ruins in 6 weeks); engine 50fd3336d `revealArea`, c177590e3 regular AI for joiners. Runs 190-230 days on 36x36, 72x72, 108x108, 0 script errors. Victory-despite-raised-power fixed in aeb79fd82
- [x] Third slice (2026-12-10):
  - [x] 11. Rivers/obstacles follow terrain + `originAnchor` — mod 2924a28 (`livingMapLand.lua`, `lm.origin`, `driftPerDay`). Open: save/load of `lm.origin` untested; mod roads never drift; engine lacks object template read and template choice in `createObject`
  - [x] 12. Passability modes — mod 2250713..f23b571 on `main` (`passability.lua`, window check in `livingMapCommon.lua`). Verified: pure-Lua test 22/22, 60-day headless runs on Twins, Dragon Pass, Emerald Isles; `preserve` changed regions on 0 days (full-map BFS each day). Open: one-way monoliths treated as two-way; impassable mod terrains other than `core:rock`; boats/landings not modelled, sea splits ignored in `surprises`; blocking visitable tiles count as passable; town footprint approximated; repaint rollback restores types but not views; a promised power after an elimination may skip the check; `passabilityMode` repeated in three scripts; no run past 60 days
  - [x] 13. Guards as region edges, `surprisesBypassGuards`, route limit `routeTolerancePercent` — engine 52e2f03c0 (`Game:getGuardingCreatures`), mod 51b1cbe..cdeb100 (`livingMapRoutes.lua`, `auditCheck`). Roads: `preserve` cuts `layRoad` at tolerance (0 cuts in games, unit-tested), `surprises` free. Route check p50 ~130 ms on 144x144x2. r5 (6 runs, 60 days): 0 audit steps or BFS days with a bypass, `pass_paint_stuck` 0. A refused repaint whose revert to rock the engine refuses (expansion reaches an object) is walled off with obstacles (`Land:wallOff`). Remaining: promised power may still be placed without the check on small maps (WARNING, `pass_power_waived`); tw-pres and em-pres not rerun after 7f98102
- [x] Fourth slice (2026-12-10): seasons (`design/living-map/seasons.md`)
  - [x] 14. Engine `server:replaceObstacles(tiles, filter)` on `ObstacleProxy` — 57db91505 (`ObstacleReplacementPlacer`, filter by type and `config/biomes.json` set keys; no season tags, `autumnOakTrees` exists). 744605647: unfiltered fill through `prepareBiome` like the RMG, partial-fill and snow tests; 164 tests green. flaky `TerrainChangeTest.savedGameKeepsTheChangedSurface` fixed in 3597ce298 (grail placed explicitly)
  - [x] 15. Mod: season table (`seasonTable`), `seasons` script (default on, 56 days; fast-preview 10), magic land (`magicLand`, off), whole roads and rivers, obstacles through `replaceObstacles` — mod d52a125..07d4038. 45-day runs on Twins, Dragon Pass, Titans Winter (`pass-runs/s1`, PNG sheets): 0 merges/splits, 0 new road stubs or free river ends. Open: spring has no winter/summer obstacle mix (snow templates do not fit grass); summer on grass uses only `greenOakTrees` (pines become oaks); seasons also replace lair obstacles; lair blight stays round patches; `lm.origin` grows with seasonal tiles
- [x] Fifth slice (2026-12-10): seasonal obstacle twins (`seasons.md` "Obstacle pictures")
  - [x] 16. Engine `MapObject:getTemplate()`, `createObject` options `template` and `anyTerrain` — 43d1136c5, 2eca6583f (no terrain-template assert with an explicit template); flaky grail in `TerrainChangeTest` fixed for the whole fixture in 977a3a5b6
  - [x] 17. Mod: twin table from OBJECTS.TXT (`pictures`, `twins` in livingMapTerrainData), `livingMapPictures.lua` swaps pictures, `lm.pics` restores originals, spring mix with `anyTerrain` — mod 11db153, b2ad8a7; engine 597353156 lets a template overlap static obstacles. Two 40-day cycles on Twins, Dragon Pass, Titans Winter (`pass-runs/s2`): every summer equals the original map (type, picture, anchor), footprints unchanged, 0 refusals. Without a twin in winter: Twins 13, Dragon Pass 207, Titans 133. Left: obstacles whose picture belongs to another type in OBJECTS.TXT stay; `obstacleSets` output unused
- [x] 18. Mines and other objects keep a picture of the old terrain (play 2026-12-11) — engine 96719ac52 (`server:setObjectTemplate`, pack `SetObjectTemplate` id 284, `onObjectTemplateChanged` in map view), mod 3b82e47 (`livingMapObjects.lua`, `objectGroups`, `lm.objpics`). New mismatches in winter: Titans 76→11, Dragon Pass 72→39; summer 0. Left: objects with a single picture (fountains, gardens, water wheels, resources…) and mines whose mask differs on sand and swamp
- [x] 19. Season fixes after play — engine 41b83eff1 (static obstacle type change and `anyTerrain` in `setObjectTemplate`), mod 1dbd4bd (in-place swaps, kind-ordered transitions, grove melting, daily settling of regions, per-tile fallback on engine refusals). Pandora's Box and Titans Winter: 0 refusals, 0 tiles missing the season (live blight and chronicle town land excluded), full cycle restores the original. `lm.pics` format changed: older saves lose original pictures. Left: ~19% of winter obstacles have no twin; town land and blight stay round patches; picture names shared across types may flip an obstacle to a sibling type
- [x] 20. Visual review series instead of play-testing — engine f232cd8c8 (`vcmieditor --render <dir> <saves|maps>`, `VCMI_SNAPSHOT_DAYS` daily saves in headless runs). Gallery in thread storage `series/` (rebuild: `series/tools/all.sh`, `series/tools/build.py`): Arrogance, Dragon Pass, Titans Winter, Pandora's Box × seasons on / relief only, 41 days each, plus the user's playthrough autosaves. Relief only is a test submod nulling `seasonTable`; the mod has no seasons switch. Relief radical series (surprises, surprises + magicLand) added: over 41 days most relief events find no place (Pandora: 1 rockfall, 1 tide, 1 ford; magic land 1 shift in 4 maps), surprises mainly cuts settlement site rejections (Dragon Pass 49 → 0)
- [x] 21. Relief events find their places — rockfall, overgrowth, tide, ford, pass and landShift mostly end "None" over 41 days (series step 20). Find what rejects places and fix the search, not the passability guarantees. Mod a684bec, 9e414f5. Cause 1: the relief-only test submod nulled every seasonTable entry and livingMapLand crashed daily, so the step-20 relief series were invalid. Cause 2: 60 random probes rarely hit a road, coast or narrow place; events now enumerate all cheap-test candidates. Default pace about one relief change per 5-7 days, fast-preview every 1-2 days. Left: magic land can never shift on Arrogance (every region has a tile near a town or under blight); a refused blight repaint that cannot be reverted (Pandora preserve day 29, sea split)
- [x] 22. Vegetation creeps — a new passability event: tree, bush, reed or cactus clusters grow or recede by 1-3 tiles at an edge, pulled back toward their original extent; growth checked like a rockfall, recession like a ford; new obstacles take the tile's seasonal picture. Mountains, lakes and craters never move. Mod 41bc5c1, 2184201 (`livingMapCreep.lua`, event `creep`, state `lm.creep`, within 2 tiles of original vegetation, at most 30% loss). Left: at default pace 1-2 creep events in 41 days, probably needs its own schedule; a tile may grow and recede within days
- [x] 23. Magic land relays obstacles — a landShift region gets a new obstacle layout from the random map generator's placer (mountains may appear or vanish), checked for passability, falling back to same-mask replacement. Engine ec5491578, a2cbb7d90, e7a61c98b (`server:planObstacleRelayout(tiles)` plans without changing anything, `server:changeObstacles(names, pieces)` applies or restores; no new netpacks, no save change). Mod b6a1286 (`livingMapRelayout.lua`: record originals, plan, passability check, apply or fall back; restore on return). Left: obstacles crossing the region edge stay, so mountain ridges rarely change; creep may act inside a magic region and its lost records may regrow a relaid picture after restore
- [~] Play-test for several days, fix what comes up; then decide on PRs. First session 2026-12-06 (small map "Близнецы", 33 days): changes went unnoticed — spawns happen out of sight and look like ordinary objects; resource refills too generous; the game ended on victory before anything showed. Left: next slice (see Open questions)

## Decisions

- 2026-12-05 Living map first, built in the fork, decomposed into PRs later: ADR 0002 (`adr/0002-living-map-epic-in-fork.md`).
- 2026-12-05 Tracker in `.notes/tasks` on branch `notes`, research dose, normal mode (mechanics and architecture still go to the user per the user's rules).
- 2026-12-05 Build tools through mise; dependencies through Conan, the route `docs/developers/Building_macOS.md` recommends, so Homebrew is not needed. Homebrew only if Conan fails, after asking the user.
- 2026-12-05 The product is the Lua capability; living-map mechanics are a sample mod that exercises it. Mod authors decide how dynamic a map is (for example a magic forest area that changes every day).
- 2026-12-05 First playable slice: unquiet land (treasure and lairs appear out of sight, looted objects refill, lairs grow) and ruins. Seasons left for later.
- 2026-12-05 No raids on towns in the first slice: experiment with raids once the Lua API exists.
- 2026-12-05 Ruins: the API gives the destruction mechanic and its look; when to call it is up to the script: decay of an abandoned town on a timer, or a player action. Both in the sample mod.
- 2026-12-05 First-slice plan approved: mod-level event script type, map read API, map write API (`createObject`, `createWanderingMonster`, `resetObject`, `razeBuilding`), sample mod with a ruins building from JSON.
- 2026-12-05 Layered scripting: (1) new hooks in the existing map-script dispatcher, (3) a mod script type on the same hooks; (2) attaching a script to any map in the map editor is optional, for map authors. Order 1 → 3. Rejected a separate mod-only event system: it would bypass IvanSavenko's dispatcher.
- 2026-12-05 API forks: F1 fixed hook function names (ADR 0003), F2-F8 as recommended in `design/living-map/forks.md`.
- 2026-12-05 Implementation plan approved; steps run sequentially. PRs only after the user has played the slice for several days.
- 2026-12-06 `MapObject:getTypeName`/`getSubtypeName` return scoped json keys (`core:creatureBank`, `core:cyclopsStockpile`), the form `createObject` accepts.
- 2026-12-06 Turn-start town visits stay reported as visits; dispatcher interface split deferred to PR 4.
- 2026-12-06 Test HOME keeps its own copy of `Maps`: a symlink let a test map leak into the user's data dir.
- 2026-12-06 Second-slice forks accepted as recommended (user approved the slice; gameplay defaults overridable by scripts):
  - terrain: `setTerrain/setRoad/setRiver(tiles, ...)` with `{x,y,z}` lists; land<->water allowed only where no object is affected; the whole call is rejected otherwise; obstacles get a random fitting template from the server RNG
  - towns: `createTown(faction, x, y, z, {owner, buildings, garrison, name})`; map-default buildings, one week of growth, capitol lost if the owner has one, random garrison for neutral towns only; `setOwner` on towns takes the capture path
  - players: one `addPlayer(color, {town, faction, team, hero})` for free and eliminated AI colours; human colours rejected; new team by default; revived colour keeps its explored map; first turn next day; free native hero by default
- 2026-12-07 A "fast preview" submod (frequent events, land shifts, blight) for seeing changes quickly; the main mod keeps its pace. Map reshaping (forests closing trails, rockfalls, spreading water) postponed: terrain repaint only for now.
- 2026-12-10 Second play-test feedback: a changing map is interesting even minimal. Rivers and obstacles must follow repainted terrain (same day). `originAnchor` knob 0..1 (default 0.5): changes drift back to the original map vs accumulate.
- 2026-12-10 Passability changes wanted, two modes chosen by parameter: reachability-preserving (route length may change) by default, and "surprises" (blockages, bridges, new passes). Design in progress: topological view (passable regions must not merge or split), portals and gates as extra edges.
- 2026-12-05 Living-map scripts must work on existing maps (H3 `.h3m`, user maps), not only on newly generated ones.

## Open questions

- Next slice after the first play-test — decided 2026-12-06: design, then terrain, towns, players, mod rework; endless-game quick fix skipped.

- Artifacts through `createObject` — decided 2026-12-06: stay rejected; treasure refills use resources, chests, windmills, banks.
- Ruins and the village hall — decided 2026-12-06: ruins keep the village hall; everything else is razed and the `ruins` building gives the look.

- Which mechanics form the first playable slice? — decided 2026-12-05: unquiet land and ruins.
- Without raids, what turns a town into ruins? — decided 2026-12-05: both decay and a player action; the script chooses.
- How does a script on an existing map choose areas without RMG zone data?
- New mod script type for adventure events vs extending map scripts — decided 2026-12-05: layered, see Decisions. Agree the shape with IvanSavenko before PRs.

## Deferred

- `Game` read API exposes the whole map regardless of the caller's player. Fine for server-side adventure scripts; check before the upstream PR whether client-side scripts (combat) can reach it. Trigger: preparing PR 1.
- Discord discussion with IvanSavenko. Trigger: the first slice's API shape is designed.
- GUI spectator crash at battle end: `StackQueue::StackBox` redrawn after `BattleInterface` is destroyed (hypothesis: `pendingRedraws` from 321fb040d). Upstream bug, not ours. Trigger: we need watched battles in AI-only runs. Crash reports in `thr_xkebdyvarj/vcmi-home/runs/`.
- Conan cache `~/.conan2` (436 MB) lives outside the worktree. Trigger: removing the worktree; delete it too.
- `ModDescription::affectsGameplay` ignored `scripts` (fixed in fa1144f69) and still ignores `bonuses` and `battleActions`. Upstream-worthy as a separate fix. Trigger: preparing PRs.
- Variable scoping changes semantics for pool scripts of mods (spells, battle events): they read their mod scope, not the map scope. No script in the repo relied on it. Trigger: PR 4 review.
- Timer API (call a handler in N days, repeat), stored in map variables, like ERM `TM`. Trigger: a script needs scheduling that `onDayStart` cannot express cleanly.
- JSON filters for hooks (e.g. visits of towns only). Trigger: profiling shows `onObjectVisited` slows AI turns.
- Artifacts on the map through `createObject` (new pack field + `ESerializationVersion`). Trigger: play-testing shows refills without artifacts feel flat.
- Building names in town appearance filters resolve only in the faction's scope, so a mod-added `ruins` building cannot drive the look; the mod filters on "no buildings except the village hall" instead, which also marks towns a map starts empty. Engine fix: resolve filter building names in the scope of the mod that adds the filter. Trigger: play-testing confirms ruins are worth keeping.
- `TownInstance` exposes no garrison, so decay counts only weeks as neutral. Trigger: decay of guarded neutral towns feels wrong in play.
- Ruins look exists only for the 9 SoD factions (WoG `AVC<faction>4`, Inferno stage 3, copied into the mod; attribution needed if published). Trigger: playing with other factions or publishing.
- `setOwner` rejects heroes: the OWNER pack leaves the hero on its old owner's bonus node and appearance. Trigger: a script needs to transfer heroes (needs a GiveHero-based path).
- `NewObject` bonus-export fix (1890f341c) goes upstream as its own PR, not inside the towns PR. Trigger: preparing PRs.
- Nullkiller retries a refused retreat forever (seen as an endless "Cannot retreat!" loop). Upstream AI bug. Trigger: seen again in play or preparing PRs.
- Multiplayer and simultaneous turns with added players untested. Trigger: playing online with the mod.
- Small maps run out of room for new towns after 2-3. Trigger: play-test on small maps feels static late.
- Raids on towns by real armies. Trigger: the first-slice Lua API is in place.
- Seasons: player bonuses and a week-type hook. Trigger: first slice playable.
- Area regeneration for any area, not only cleared ones, at a frequency the script sets. Trigger: first slice playable; needs zone or area data on existing maps.
- Endless game after victory. Trigger: the user plays options 1 and 2 and finds them lacking, or the living map needs it.

## Design

`.notes/design/living-map/`
