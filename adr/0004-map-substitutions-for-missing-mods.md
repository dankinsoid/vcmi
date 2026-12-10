# 0004. Map-stored substitutions for content of missing mods

Status: Proposed
Date: 2026-12-06

## Context

A map that uses mod content cannot start without that mod: `verifyMapHeaderMods` blocks it, and the map file alone does not say what a missing terrain code or object means. Goal: a map author can make a mod optional, a mod author can declare a replacement for each entity, and a sensible default always exists. Findings: `research/map-mod-references.md`.

The loader resolves references through four unrelated paths (tile codes, object type/subtype, `IIdentifierResolver`, static `X::decode`), so a resolver hook cannot see all of them.

## Decision

- **Mod content API.** Any entity config may set `"fallback": "<identifier>"`, or `null` to drop the entity. `ContentTypeHandler::loadMod` reads it for every entity type into one registry. Each entity schema gains the field.
- **The editor decides, the map stores.** On save the editor writes `substitutions` into `header.json`, one block per non-core mod the map uses: `{ "complete": bool, "terrain": {code: code}, "road": {...}, "river": {...}, "object": {"type/subtype": "type/subtype" | null}, "id": {"mod:id": "core:id" | null} }`. Priority per entry: map author override, mod `fallback`, built-in default. Built-in defaults exist only in the editor; the game never needs the missing mod's configs.
- **`complete`.** The editor sets it when every reference to the mod has an entry and `script.lua` does not mention the mod's scope. The editor verifies it by applying the substitutions to its own output and loading the result.
- **The loader rewrites JSON before parsing.** For each inactive mod with `complete: true`, a pre-pass over the map JSON rewrites tile code prefixes, `type`/`subtype` pairs in `objects.json`, and string values or keys equal to a scoped `mod:id`. A `null` drops the array element, key, or object. A `null` in any other position, or a reference without an entry, fails the load with mod, entity, and JSON path. All four lookup paths stay unchanged.
- **Substituted objects keep position, `instanceName`, and owner.** Their `options` and `template` reset to the replacement's defaults, so nested references (town buildings, garrisons) do not leak into the new type.
- **Mod check.** `verifyMapHeaderMods` skips inactive mods with `complete: true`. The lobby lists them as substituted instead of blocking.

Built-in defaults: terrain by `type` (`WATER` → water, `ROCK` → rock, else dirt) with tile views recalculated by `updateTerrainViews`; road and river → none; object → the H3 random object of the same class (random town, random monster of the same level), else removed; artifact, spell, skill → removed from lists and rewards; hero → random hero of the same class. Entries with no safe default leave `complete: false`.

## Consequences

- Substitution is a pure function of the map file and the active mod set, so all clients get the same result.
- Only maps saved by an editor with this feature carry `substitutions`; older maps behave as before.
- `CMapHeader` gains a serialized field: needs an `ESerializationVersion` gate.
- Maps with mod references in `script.lua` keep the mod mandatory.
- A replacement object can block different tiles than the original; the editor's load check warns about overlaps.
- First slice: terrain, road, river (header block, editor writer, pre-pass, `complete`, mod check). Objects and scoped identifiers reuse the same block and pre-pass later.

## Implementation notes (slice 1, branch `feature/map-substitutions`)

Deviations from the decision above, found while implementing terrain, road and river:

- `fallback` is a member of `TerrainType`, `RoadType`, `RiverType`, parsed by their handlers. `ContentTypeHandler` lives only during loading, so a shared registry has no owner yet; revisit when objects join.
- A removed road or river is stored as an empty string, not `null`: absent and `null` fields are indistinguishable in `JsonNode`.
- `complete` is computed by scanning header and objects JSON for `mod:` prefixes, the object handlers' mod scope, and `script.lua` text. No trial load: the editor cannot unload a mod in-process. A bare (unscoped) reference that the scan misses fails the load loudly.
- Upstream replaced `verifyMapHeaderMods` with `ScenarioMetadata::verifyMods`. Maps go through `ScenarioMetadata::mapModsToJson`, which marks a root mod `optional` when every listed mod of that root is `complete`. The map editor keeps all mods mandatory, otherwise saving would drop substituted content.
- Substitution applies to every mod in the table that is not active, complete or not. Substituted tiles and their neighbours only get new views (`CDrawTerrainOperation::updateTerrainViews`); terrain of other tiles never changes. The terrain brush was rejected: it repainted neighbouring tiles to satisfy transitions.
- A terrain `fallback` must keep passability class (land, water, rock); otherwise the mod gets an error and the default replacement is used.
- Unknown terrain codes now fail the load instead of producing `TerrainId::NONE`.
- The lobby list shows mod problems only for incompatible entries, so substituted mods are reported when the host starts a new game from a map: a yes/no dialog lists them (`ScenarioMetadata::getSubstitutedMods`). Other clients in a multiplayer lobby do not see it.
- An unknown replacement, or two inactive mods replacing one short identifier differently, fails the load with mod, code and replacement in the message.
- Every entity `getJsonKey` is scoped; bare references in map JSON are object type/subtype (checked by handler scope) and numeric building IDs, which belong to a town of the same mod.
