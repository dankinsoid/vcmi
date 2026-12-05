# Sample mod: unquiet land

Proves the API covers the first slice. One mod, two `adventureEvent` scripts, ruins content from [Ruins](ruins.md). Lives in the fork (`living-map` branch or a separate mod repo), not in upstream PRs.

## Parameters

| Script | Parameter | Meaning |
| --- | --- | --- |
| `unquietLand` | `treasurePerDay` | objects placed per day out of sight |
| | `treasure` | weighted list of `{type, subtype, weight}` |
| | `refillDays` | days before a looted object returns |
| | `lairsPerWeek`, `lairCreatures` | lairs spawned per week, creature keys and count ranges |
| | `lairSpread` | extra monster stacks a lair adds around itself each week |
| | `placementAttempts` | random tiles tried per placement |
| `ruins` | `decayDays`, `decayInitiallyNeutral` | decay of abandoned towns |
| | `askOnCapture` | ask the capturing player to raze |

All zero means a static map: the scripts register and do nothing.

## Flow

| Hook | Action | API used |
| --- | --- | --- |
| `onGameStart` | write `init`; record town owners | `getTowns`, `setMapVariable` |
| `onDayStart` | place `treasurePerDay` objects: random tile, `isTileFree`, not `isVisibleFor` any player in game | `getMapSize`, `random`, `isTileFree`, `isVisibleFor`, `getPlayerStatus`, `createObject` |
| `onDayStart` | due refills: object alive and not visible -> `resetObject`; removed and tile free and not visible -> `createObject` with stored type, subtype, position | `getObjectByName`, `resetObject`, `createObject` |
| `onWeekStart` | spawn lairs; each lair adds `lairSpread` stacks on free tiles within 3 tiles | `createWanderingMonster`, `getObjectsInArea` |
| `onObjectVisited` | rewardable or pickup visited -> store refill record `{name or type, subtype, x, y, z, due}` | `visit` payload |
| `onObjectVisited` | town captured and `askOnCapture` -> question, raze on yes | `showQuestion`, `razeBuilding`, `constructBuilding` |
| `onPlayerEliminated` | mark former towns abandoned | `getTowns` |
| `onDayStart` | abandoned towns past `decayDays` -> ruin | `razeBuilding`, `constructBuilding`, `setOwner` |

"Lairs grow": engine weekly growth of wandering monsters (`notGrowingTeam = false`, `weeklyGrowthPercent`) plus `lairSpread`. Growth of a lair's own stack count needs `setMonsterCount`, deferred.

## State

Map variables in the mod's scope: `init`, `refill.<n>`, `lair.<instanceName>`, `abandoned.<townInstanceName>`. Lists stored as JSON arrays; record counts bounded by parameters. No Lua globals across hooks.

## Gaps the sample exposes

- Areas: no zones on existing maps (epic open question). The sample uses "out of sight of every player" instead of zones.
- Placement on water, underground balance and distance to towns are script heuristics over `getTile` and `getObjectsInArea`.
