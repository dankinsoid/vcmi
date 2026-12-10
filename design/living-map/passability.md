# Passability changes

Agreed 2026-12-10. Mod-side; no engine work unless the Lua read API lacks a needed fact.

## Model

Passable tiles form connected regions. Teleporters (monoliths, subterranean gates, whirlpools) and boat crossings are extra edges between regions. A change may reshape regions freely, so route length may change.

## Modes

Parameter `passabilityMode`:
- `preserve` (default): a change must neither merge two regions nor split one.
- `surprises`: merges allowed (bridges, new passes). Splits allowed only if every human town and hero keeps a way out, or the split is a blockage that clears itself after N days.

## Local check

A change touches a window (changed tiles plus a margin of 1-2 tiles). Compute, inside the window before and after the change, which boundary tiles are connected through the window. Boundary tiles are the window edge plus every teleporter entrance/exit, gate and landing tile inside the window. If that partition is unchanged and no important tile (town gate, hero, visitable object) inside the window changes its group, global connectivity is unchanged, because nothing outside the window changed. Cost is O(window), not O(map). Generalises simple points from digital topology.

## Open

- Water: boats make water passable for some heroes. Decide whether land and water are separate regions with shipyards/landings as edges, or water is ignored (land-only connectivity).
- Lua sees `isBlocked`/`isWater`; whether that is enough to compute passability for heroes (rock, impassable terrain, blocking objects) is to verify.

## Implementation (mod f23b571)

- Layers `land` and `water` are checked separately; a tile is `land`, `water` or `wall` (rock terrain, blocking non-visitable object). 8-neighbour connectivity.
- Nodes: passable window-edge tiles (sides on the map edge excluded), visitable tiles, teleporter ends; teleporters of one family inside the window are linked.
- `surprises` permanent land split: every human town and hero (all players' if no humans) keeps at least `passabilityKeepPercent` of its land region, O(map). Sea changes are ignored in this mode.
- Water: no boat model; land and sea are separate regions.
- Shapes unknown in advance (new obstacles, repaints with engine expansion) are committed, checked against the result and rolled back.
- `Land:apply` checks a repaint including engine expansion before rivers and obstacles follow; an obstacle replacement is skipped when opening its tiles is forbidden.

## Guards and routes

Agreed 2026-12-10. A map is regions joined by edges: guards, teleporters, sea. Keeping only the shape of regions misses guards.

- Guards: tiles a monster guards (engine `getGuardingCreatures`, exposed to Lua as `Game:getGuardingCreatures(x, y, z)`), garrisons, border gates and guards, quest guards. In the land partition they are walls; unguarded land tiles next to them are terminals. A new path around a guard then shows as a merge of the regions on its sides.
- `surprises`: parameter `surprisesBypassGuards` (default false) decides whether a ford or pass may join regions a guard separates.
- Routes: hero movement cost between every pair of towns joined by land (terrain and road costs from the game config, diagonal steps, teleporters, guards passable). Baseline is the original map, stored in a map variable; a town created later takes its creation day as baseline. A change is rejected when it moves a route further than `routeTolerancePercent` (default 30) from its baseline and further than before the change. In `surprises`, fords, passes and permanent blockages are exempt; the baseline stays the original.
- Cost: one Dijkstra per town on the map snapshot, only for changes that passed the window check.
- Roads: in `preserve` a road is laid only while every route stays within tolerance and stops at the first tile that would break it; in `surprises` roads are free (agreed 2026-12-10).
