# Upstream alignment: who works on Lua and what they plan

Checked 2026-11-29 against `upstream/develop`.

## Who

- Ivan Savenko wrote 234 of about 246 commits to `luascript/` and `scripts/` in 2026. The rest are single fixes.
- His current Lua work is on the adventure map: converting HotA map scripts to Lua (#8089), with `AdventureServer` methods added as converted scripts need them.
- No open upstream PR adds a new script type or adventure-map API.

## Stated plans

`docs/developers/Lua_Scripting_System.md`, TODO:

- expand the API toward ERM parity
- review and clean up `ServerCallbackProxy` (`AdventureServer`)
- scriptable map objects
- move movement point limits and the randomization of starting armies and town buildings to Lua
- switch battle events to scripts

## Stance on new mechanics

- #8213: IvanSavenko is "reluctant to accept new hardcoded mechanics"; "Events is precisely use-case of Lua".
- #8065 (The Hunted) also asks for adventure-map events and objectives.

## Implications

- Any adventure-map Lua API (new script type, hooks, object creation) overlaps with the `AdventureServer` cleanup Ivan has planned. Agree on its shape with him before writing code.
- Areas outside `luascript/` that serve the endless-game goal and conflict with nobody: campaign carry-over (towns), RMG templates as content.
