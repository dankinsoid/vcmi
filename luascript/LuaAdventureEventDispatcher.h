/*
 * LuaAdventureEventDispatcher.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include <vcmi/scripting/AdventureEventDispatcher.h>

class Environment;
class JsonNode;

namespace scripting
{

class LuaScriptInstance;
class LuaContext;

/// Calls the hooks of one Lua script. Its Lua state lives for the game session and is not saved.
template<typename Interface>
class LuaHookDispatcher : public Interface
{
public:
	void onGameStart(IGameEventCallback & server) override;
	void onDayStart(IGameEventCallback & server) override;
	void onWeekStart(IGameEventCallback & server) override;
	void onPlayerEliminated(IGameEventCallback & server, PlayerColor player) override;

	bool handlesObjectVisited() override;
	std::optional<int> onObjectVisited(IGameEventCallback & server, const ObjectVisitPayload & visit) override;

	bool resumeCoroutine(IGameEventCallback & server, int coroutineHandle, std::optional<int> answer) override;

protected:
	/// Creates the Lua state and runs the script chunk.
	LuaHookDispatcher(std::shared_ptr<const LuaScriptInstance> script, const Environment * env);
	~LuaHookDispatcher();

	std::shared_ptr<const LuaScriptInstance> script;
	const Environment * env;
	std::shared_ptr<LuaContext> context;

private:
	template<typename... Args>
	void runWithoutPlayer(IGameEventCallback & server, const std::string & hook, Args &&... args);
};

/// Runs an `adventureEvent` script of a mod. `self` of every hook holds the declared parameters.
class LuaAdventureEventDispatcher final : public LuaHookDispatcher<AdventureEventDispatcher>
{
public:
	/// The script is owned by the script store, which outlives every game.
	LuaAdventureEventDispatcher(const LuaScriptInstance * script, const Environment * env, const JsonNode & parameters);
};

}
