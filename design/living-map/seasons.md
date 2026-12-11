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

## Obstacle pictures

Agreed 2026-12-10, replaces refilling for seasons (`research/seasonal-obstacle-twins.md`). A season swaps each static obstacle to its seasonal twin: a picture with the same blocked mask, at the same anchor, so blocked tiles never change. The original picture is recorded and restored in summer, so summer is exactly the original map. Twins come from a table the mod generates from OBJECTS.TXT: same type and mask first, then tree types of the same mask, then any snow obstacle of the same mask; ties broken deterministically by tile. The season table can add twins (autumn mod). No twin: the obstacle stays. Spring: per obstacle, deterministically, either the winter or the summer picture.

Engine: `MapObject:getTemplate()` (animation name, type, subtype) and `createObject(..., {template = name})`; the server checks the template belongs to the type and subtype and fits the terrain. With `template`, a tile blocked only by static obstacles counts as free: original maps overlap obstacles (70-77% of swaps on Twins hit a neighbour). Option `anyTerrain` (only with `template`) skips the terrain-allowance check, for spring winter pictures on grass. Twins go both ways: snow-origin tiles take summer twins on grass and get their original snow pictures back in winter. `replaceObstacles` stays for magic land and lair blight.

## Other objects

Found in play 2026-12-11: a mine kept its snow picture on summer grass. Mines and other objects with per-terrain pictures keep the picture they had, while seasons, blight and magic land repaint the ground under them. Recreating them would lose their state (owner, garrison, stock), so the engine changes the picture in place: `server:setObjectTemplate(object, name)` with a new client pack carrying the object id and the template. The server accepts only a template of the same type and subtype, with identical blocked and visitable tiles, allowing the anchor terrain. After any repaint the mod gives each such object in the area a picture fitting the new terrain and restores the original when the original terrain returns.

## Fixes after play (2026-12-11)

- Obstacle swaps go in place: `setObjectTemplate` accepts, for static obstacles only, a template of another static obstacle type (the object's type and subtype change) and `anyTerrain`, with identical blocked tiles. Remove-and-create refused ~230 of ~1700 winter swaps where an obstacle shares tiles with a mine, dwelling or monster.
- Transition: all regions of one original kind change on the same day of the transition window, in a fixed kind order. No per-region random day.
- Spring: ground thaws on the first spring day; winter pictures melt during spring by groves (connected groups of obstacles), the winter share falling day by day to zero. No per-obstacle random mix.
- Tiles touched by other scripts (healed blight, former changes) take part in seasons again once they match the original map; live blight stays out.
- Towns have no seasonal pictures in H3; out of scope without new art.

## Magic land

Parameter, default off: the former land shifts, rare and slow, whole regions of one terrain; drift back to the original by whole regions. `originAnchor` applies only here.

## Roads and rivers

Whole or nothing: a road is laid completely or not at all, overgrowth covers a whole segment between junctions, a river changes type as a whole connected river.
