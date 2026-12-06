# Ruins

A ruin is a town object that keeps its identity (owner, garrison, events, AI knowledge) and gets a ruined look and an empty building list. No engine "ruined" flag: the look is content, the destruction is `razeBuilding` + `constructBuilding`.

## Look

How the town picture is chosen (`upstream/develop`):

- `CGTownInstance::updateAppearance` -> `AObjectTypeHandler::getOverride(terrain, town)`: walks the town's templates in stored order and returns the first one whose filter passes (`CTownInstanceConstructor::objectFilter`). A template without a filter never matches (castle and citadel templates of `config/factions/*.json` have none).
- Template order is the key order of `town.mapObject.templates`, a `JsonMap` (`std::map`), so alphabetical: `capitol`, `castle`, `citadel`, `fort`, `ruins`, `village`.
- Filters: `config/objects/moddables.json` `town.base.filters` (village: noneOf fort; fort: fort and noneOf capitol; capitol: capitol), inherited into each faction's `mapObject` by `CObjectClassesHandler::loadSubObject`. Building names in filters resolve per faction (`CTownInstanceConstructor::afterLoadFinalization`); an unknown name becomes `BuildingID(-1)` after an identifier error, so a filter may only name buildings every faction it applies to has.
- `RazeStructures` and `NewStructures` both call `updateAppearance`; the client handler re-adds the object to the map view. The appearance change itself works today.

Mod content, per faction (patching `core:castle` etc.):

```json
"core:castle" : { "town" : {
    "buildings" : { "ruins" : { "mode" : "special", "cost" : {} } },
    "mapObject" : {
        "templates" : { "ruins" : { "animation" : "livingMap/ruins.def" } },
        "filters" : {
            "ruins" : [ "ruins" ],
            "village" : [ "allOf", [ "noneOf", [ "fort" ] ], [ "noneOf", [ "ruins" ] ] ]
        }
    }
} }
```

- `ruins` is the template stringID and the filter key; its mask and `visitableFrom` come from `town.base`, so blocking tiles do not change (no hide/show of tiles needed).
- The `village` override removes the dependence on alphabetical order. With only `"ruins" : ["ruins"]` the look also works, because `ruins` sorts before `village` and razing removes `fort`; the override makes that explicit.
- Rebuilding a fort in a ruin gives the fort look back (fort filter matches first). Scripts that want permanent ruins raze `ruins` too or leave it.
- To verify: patching another mod's faction through a scoped key merges into `town.buildings` and `town.mapObject` before `loadSubObject`; factions of other mods need their own patch (sample mod: core factions only; others keep the village look).

## Unbuildable by the player

`"mode" : "special"`: `CGameHandler::buildStructure` rejects player requests for `BUILD_SPECIAL` ("can not be constructed normally"); `buildStructureForced` (used by `constructBuilding`) skips the check. Not in `hallSlots`, so the hall window does not list it. No `structures` entry needed; one with a rubble picture is optional.

## Destruction routine (script side)

```lua
local function ruinTown(game, server, town)
    for _, building in ipairs(town:getBuildings()) do
        if not building:isUpgrade() then server:razeBuilding(town, building) end
    end
    server:constructBuilding(town, town:getFaction():getBuildingByName("ruins"))
    server:setOwner(town, ENUM.PlayerColor.NEUTRAL) -- if the script wants an abandoned ruin
end
```

`getBuildings` returns a snapshot; upgrades go with their base through the closure, and entries already removed by an earlier closure are no-ops. Creatures available in razed dwellings stay in `town->creatures` but are unreachable without the dwelling.

## When: decay

State in map variables keyed by town instance name. `onPlayerEliminated` and `onDayStart` mark neutral towns; `onDayStart` counts days without an owner and ruins a town after `decayDays`. Parameter `decayInitiallyNeutral` decides whether towns neutral from the start decay.

## When: player action without new UI

`onObjectVisited` with `visit.object` a town, `visit.previousOwner ~= visit.player` and the town now owned by `visit.player` is a capture. The script asks `server:showQuestion{ text = ..., onYes = function() ruinTown(...) end }` through the hook chain; the capturing player answers after the town screen closes (to verify: the town screen is a child activity of the visit).

Rejected route: a town building whose visit opens a script dialog. Town buildings are rewardable configurations (`TownBuildingVisitActivity` -> `onHeroVisit`); no reward runs a script and no hook covers building visits. It needs scriptable map objects (upstream TODO). See [Rejected](rejected.md).

## Implementation findings (step 5)

- A filter naming a mod-added building fails: `CTownInstanceConstructor::initTypeData` resolves filter building names in the faction's scope (`core`), and a mod building also needs a numeric `id`. The sample mod defines `ruins` as "none of fort, townHall, tavern, marketplace, mageGuild1, blacksmith, dwellingLvl1-7"; `ruins` sorts before `village`, so it wins.
- Art: WoG `sprites/towns/AVC<faction>4` (Inferno: 3), 192x192 like normal towns, copied into the mod under new names because `wogGraphicFix` overrides the same file names. `ruins/WFdest*` are 2-4 tile decorations and do not fit a 6x6 town.
- Rebuild: the first new building restores the normal look (fort gives the fort look).
