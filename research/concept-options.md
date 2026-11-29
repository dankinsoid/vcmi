# Concept: continuing a game after it is won

Status: open, no decision yet.

## Motivation

Ending a game throws away everything built: towns, heroes, armies. The goal is to keep playing with that progress. A living, changing map is one way to get there, not the goal itself.

## Options, by distance from H3

1. Sandbox after victory: a map without a `VICTORY` event. Works today through the map editor. Weak: once enemies are gone, nothing new happens.
2. Chain of maps with hero carry-over: a campaign mod built from pre-generated random maps, using `heroKeeps` and `keepCreatures`. No engine code. Towns do not carry over.
3. Living world: the map keeps changing (threat waves, refilled treasure, seasons, regenerated areas, new AI players). Needs engine work.

Proposed next step: try 1 and 2 first and see whether they remove the sense of loss before investing in 3.

## Engine route for option 3

Upstream accepts new gameplay as content APIs for mods (see `endless-game.md`). Candidate Lua API extensions, in order:

| Extension | Unlocks |
| --- | --- |
| `adventureEvent` mod script type: `onGameStart`, `onDayStart`, `onWeekStart`, `onPlayerEliminated`, for any map including random | everything below |
| Read API: map size, tiles (terrain, passability), visibility, objects in area, object position | spawning out of sight, choosing areas |
| Victory check as a patchable script, like `damageCalculator` | endless game as a mod |
| `createObject` on top of `CGameHandler::createNewObject` | threat waves, new treasure and towns |
| Player or global bonuses through the `GiveBonus` pack | season rules |
| `setTerrain`: new pack over `CDrawTerrainOperation`, plus invalidation of pathfinder and AI caches | real seasons, living map |
| `revivePlayer`: put an eliminated color back in the game, recreate its AI on the client | new AI players |
| Async native `regenerateArea` over RMG modificators within a mask | iterative generator |

Constraints for regeneration:

- Full RMG runs are too slow per turn. Skip zone placement, fill one zone at a time, compute in the background during player turns, validate the diff against current state before applying.
- Zone ownership must first be persisted in the map.
- Explored tiles always show the current terrain, so a change is visible to players at once.

## Process constraints

- Before any engine PR, the user discusses the idea on the VCMI Discord, per `CONTRIBUTING.md` for AI-assisted work in unfamiliar areas.
- Lua is new in 1.8.0 (`develop`, unreleased); its API is still moving. The main author of the Lua system is IvanSavenko.
