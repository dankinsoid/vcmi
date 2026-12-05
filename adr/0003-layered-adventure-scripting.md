# 0003. Layered adventure-map scripting with fixed hook names

Status: Accepted
Date: 2026-12-05

## Context

The living map needs Lua code reacting to adventure-map events on any map. Today only map-embedded scripts react, through handler names stored in map data (`LuaMapEventDispatcher`). Battle scripts use fixed function names checked with `hasFunction`. Design: `design/living-map/layers.md`, `hooks.md`, `forks.md`.

## Decision

- New hooks `onGameStart`, `onDayStart`, `onWeekStart`, `onObjectVisited`, `onPlayerEliminated` go into the existing map-script dispatcher first (layer 1). A mod script type `adventureEvent` implements the same hooks (layer 3). Attaching a script to a map in the editor (layer 2) is optional.
- Scripts subscribe by defining functions with these fixed names, as battle scripts do. No runtime subscription state.
- Dynamic scheduling comes later as a timer API stored in map variables.

## Consequences

- No new serialized state for subscriptions; mod updates do not break saves through renamed handlers.
- `onObjectVisited` calls Lua on every visit, AI included, when the function exists; filtering happens in Lua. Add JSON filters only if measurements show a cost.
- Upstream PR order: read API, layer 1 hooks, write API, layer 3 (`design/living-map/prs.md`).
