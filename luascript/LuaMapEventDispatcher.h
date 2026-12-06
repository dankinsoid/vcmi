/*
 * LuaMapEventDispatcher.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include "LuaAdventureEventDispatcher.h"

#include <vcmi/scripting/MapEventDispatcher.h>

class CMap;

namespace scripting
{

/// Runs a map's Lua event script: the hooks, and the handlers that map objects and events name.
class LuaMapEventDispatcher final : public LuaHookDispatcher<MapEventDispatcher>
{
public:
	/// Creates the script context. When runInit is set, runs the script's init method (if present) to
	/// bind handlers to map objects; on a rebuild after load those bindings come from the save instead.
	LuaMapEventDispatcher(std::shared_ptr<const LuaScriptInstance> script, const Environment * env, CMap & map, bool runInit);

	std::optional<int> onObjectVisit(IGameEventCallback & server, const std::string & handler,
		const CGObjectInstance * object, const CGHeroInstance * hero) override;
	std::optional<int> onPlayerTurnStart(IGameEventCallback & server, const std::string & handler, PlayerColor player) override;
	std::optional<int> onTownTurnStart(IGameEventCallback & server, const std::string & handler, const CGTownInstance * town) override;
};

}
