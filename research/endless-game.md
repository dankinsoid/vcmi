# Endless game and a living map: engine findings

Checked against `develop` at 485732093 (1.8.0 in development).

## Upstream stance

- `CONTRIBUTING.md`, "Project goals": gameplay absent from H3 must be a mod or a mod-controlled setting. New engine toggles must work with every existing feature; the preferred route is extending content APIs.
- `docs/developers/Lua_Scripting_System.md`, TODO: "expand API to make scripts actually usable for modding", ERM as the reference; "implement support for scriptable map objects".

## Victory

- Victory is data: `VICTORY` entries of `CMap::triggeredEvents`, evaluated in `CGameState::checkForVictoryAndLoss`. `CMapHeader::setupEvents` adds `standardVictory` by default; the RMG never changes it.
- With no `VICTORY` event the game continues after the last enemy is eliminated; only per-player loss checks remain (`CGameHandler::checkVictoryLossConditionsForPlayer`).
- Map editor: a special victory condition plus unchecked "standard victory" removes `standardVictory`.

## Lua today

- Mod script types: `spellEffect`, `combatEvent`, `damageCalculator`. None run on the adventure map.
- Map scripts: `script.lua` inside a `.vmap`, run by `LuaMapEventDispatcher` on object visits and on player/town turn start (timed events with `scriptHandler`, `NewTurnProcessor`). Only for that map; random maps have none.
- `AdventureServer` writes: rewards, creatures, artifacts, spells, `setOwner`, `removeObject`, `constructBuilding`, dialogs, combat with a visited event object. No object creation, terrain change or player changes.
- Read API: `MapObject` exposes only owner and instance name; no position, tiles, visibility or map size.

## Engine pieces to reuse

- `CGameHandler::createNewObject` + `NewObject` pack: runtime object creation (summoned monsters, boats, holes).
- `CDrawTerrainOperation` (`lib/mapping/CMapOperation.h`): terrain painting with transitions; editor and RMG only, no netpack.
- `CMap::addLevel`: editor only.
- Client `MapViewCache` keeps per-tile terrain checksums.
- RMG zone ownership (`RmgMap::zoneColouring`) exists only during generation and is not stored in `CMap`.
- Rewardable objects, creature banks included, support `resetParameters`.
- `gameConfig` settings: `weeklyGrowthPercent`, `weeklyGrowthCap` for neutral stacks.
- Campaigns carry heroes across scenarios: `heroKeeps`, `keepCreatures` (`docs/modders/Campaign_Format.md`); towns do not carry.
