# Upstream PRs

Order 1 -> 3; layer 2 independent. Each PR builds and has tests on its own. Fork branch `living-map` carries them in this order.

## PR 1: map read API

`Game:getMapSize/getTile/isTileFree/isVisibleFor/getObjectsOnTile/getObjectsInArea/getTowns/getTownByObject`, `Tile` proxy, `MapObject:getPosition/getTypeName/getSubtypeName/getId`, `MapObjectBindings`. Pure bindings, useful to HotA map scripts on its own. Layer: shared.

## PR 2: map-script hooks (layer 1)

Five hooks on `MapEventDispatcher` with fixed names, call sites in `CGameHandler::start`, `NewTurnProcessor::onNewTurn`, `MapObjectVisitActivity`, `checkVictoryLossConditionsForPlayer`; `ObjectVisitPayload`; `ScriptHookActivity`; `LuaScriptActivity` keeps its dispatcher; runtime-layer guards for non-blocking hooks. Docs: map script hooks page. Test: a `.vmap` test map with `script.lua`.

## PR 3: map write API

`createObject`, `createWanderingMonster`, `resetObject` (with `CRewardableObject::resetRewards` refactor), `razeBuilding` (with the lib closure helper), `BuildingID` from `Building`, `Faction:getBuildingByName`. May split into 3a objects and 3b towns. Depends on nothing; useful with PR 2.

## PR 4: `adventureEvent` mod script type (layer 3)

`parameters` field, `LuaModule::createModEventDispatchers`, `CGameState::modEventDispatchers` and `getEventDispatchers`, scope-aware map variables, docs page `Adventure_Event_Scripts.md`, entry in `Script_Types.md`. Depends on PR 2.

## PR 5: editor script attachment (layer 2, optional)

`mapeditor` page to import/export `script.lua`. Independent.

## Not upstream

Sample mod and ruins content ([Sample mod](sample-mod.md)): a mod, shipped separately.
