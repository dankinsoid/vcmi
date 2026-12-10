# Seasons

Agreed 2026-12-10. Replaces random land shifts as the default terrain behaviour.

## Model

Every tile cycles winter → spring → summer → autumn, one season per `seasonDays` (default 56). Its phase comes from its original terrain: original snow starts in winter, everything else in summer. Summer is the original map. No moving front; order across the map comes from how the map was drawn. Tiles of one original kind change together.

## Season table

A script parameter, per terrain: terrain, river and obstacle set for each season. A submod can override it (the user's autumn mod is the intended consumer). Defaults:
- grass, dirt, rough, highlands: winter snow; spring original terrain, winter and summer obstacles mixed, muddy rivers; autumn original terrain with H3 autumn trees and bushes.
- snow: summer grass unless the table says otherwise.
- sand, wasteland, lava, subterranean, rock, water: unchanged.
- swamp and mod terrains: change only if the table gives a winter form.
Rivers: winter icy, spring muddy, summer and autumn original.

## Transition

At a season boundary, connected regions of one kind change one whole region at a time, spread over a week. Seasons are exempt from `routeTolerancePercent`: snow is slower for everyone and the cycle repeats. Passability check still applies (terrain changes never open or close tiles; obstacles keep their blocked tiles).

## Obstacles: `server:replaceObstacles(tiles, filter)`

Engine API on `ObstacleProxy`, shared by the random map generator and the map editor's obstacle fill. Removes static obstacles inside the area and refills exactly the same blocked tiles with obstacles fitting the current terrain and the filter (obstacle set type or season set). No blocked tile opens, no free tile closes; gaps take one-tile obstacles. Server-side randomness, results shipped as `NewObject`/`RemoveObject`.

## Magic land

Parameter, default off: the former land shifts, rare and slow, whole regions of one terrain; drift back to the original by whole regions. `originAnchor` applies only here.

## Roads and rivers

Whole or nothing: a road is laid completely or not at all, overgrowth covers a whole segment between junctions, a river changes type as a whole connected river.
