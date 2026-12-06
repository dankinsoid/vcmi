# How a .vmap references mod content

Findings behind ADR 0004. Paths are relative to the code checkout, as of `develop` 485732093.

## Three spellings of a reference

| Where | Spelling | Mod of origin recorded? |
| --- | --- | --- |
| Terrain, road, river in `*_terrain.json` | two-letter `shortIdentifier` prefix of each tile string (`gr55_`) | no |
| Object `type` / `subtype` in `objects.json` | bare names (`artifact` / `centaurAxe`), written by `CGObjectInstance::serializeJson` from `getTypeName` / `getSubtypeName` | no; resolved with `ModScope::scopeMap()` |
| Everything else (creatures in armies, heroes, factions, artifacts, spells, skills, allowed lists, quest and event targets) | scoped `mod:id` from `getJsonKey()` | yes |

## Lookup paths in the loader (`lib/mapping/MapFormatJson.cpp`)

- `getTerrainByCode` / `getRoadByCode` / `getRiverByCode`: linear scan; an unknown terrain code returns `TerrainId::NONE` silently, an unknown river code throws.
- Object construction: `CObjectClassesHandler::getHandlerFor(identifiers, scopeMap, type, subtype)` throws `IdentifierResolutionException`.
- `JsonDeserializer` with a local `InstantIdentifierResolver` (header, options, object options).
- Static `X::decode` (`serializeLIC` allowed lists, triggered events, disposed heroes) go to the global `LIBRARY->identifiers()` through `IdentifierBase::resolveIdentifier`, bypassing any resolver passed to the loader.
- `readObject` spell scrolls: `getIdentifier(scopeBuiltin, "spell", ...)` directly.

No single resolver sees every reference. A wrapper around `IIdentifierResolver` would miss the static `decode` calls and tile codes.

## Mod requirement check

- Editor adds a mod to `CMapHeader::mods` when an object from it is placed (`MapController::checkRequiredMods`).
- `CMapService::verifyMapHeaderMods` is all-or-nothing; `LobbyInfo::verifyStateBeforeStart` throws `ModIncompatibility` on any missing mod.
- `CMapHeader` is binary-serialized into saves and lobby packets: a new header field needs an `ESerializationVersion` gate.

## Mod content loading

- `ContentTypeHandler::loadMod` is the one generic loop that hands every entity JSON to its handler: a single place to read a shared field such as `fallback`.
- Entity schemas set `additionalProperties: false`; a new field must be added to each schema.
