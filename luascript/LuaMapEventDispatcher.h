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

#include <vcmi/scripting/MapEventDispatcher.h>

class Environment;
class CMap;

namespace scripting
{

class LuaScriptInstance;
class LuaContext;

/// Runs a map's generated Lua event script, forwarding engine triggers to the script's dispatcher.
class LuaMapEventDispatcher final : public MapEventDispatcher
{
public:
	/// Creates the script context. When runInit is set, runs the script's init method (if present) to
	/// bind handlers to map objects; on a rebuild after load those bindings come from the save instead.
	LuaMapEventDispatcher(std::shared_ptr<const LuaScriptInstance> script, const Environment * env, CMap & map, bool runInit);
	~LuaMapEventDispatcher();

	std::optional<int> onObjectVisit(IGameEventCallback & server, const std::string & handler,
		const CGObjectInstance * object, const CGHeroInstance * hero) override;
	std::optional<int> onPlayerTurnStart(IGameEventCallback & server, const std::string & handler, PlayerColor player) override;
	std::optional<int> onTownTurnStart(IGameEventCallback & server, const std::string & handler, const CGTownInstance * town) override;

	void onGameStart(IGameEventCallback & server) override;
	void onDayStart(IGameEventCallback & server) override;
	void onWeekStart(IGameEventCallback & server) override;
	void onPlayerEliminated(IGameEventCallback & server, PlayerColor player) override;

	bool handlesObjectVisited() override;
	std::optional<int> onObjectVisited(IGameEventCallback & server, const ObjectVisitPayload & visit) override;

	bool resumeCoroutine(IGameEventCallback & server, int coroutineHandle, std::optional<int> answer) override;

private:
	template<typename... Args>
	void runWithoutPlayer(IGameEventCallback & server, const std::string & hook, Args &&... args);

	std::shared_ptr<const LuaScriptInstance> script;
	const Environment * env;
	std::shared_ptr<LuaContext> context;
};

}
