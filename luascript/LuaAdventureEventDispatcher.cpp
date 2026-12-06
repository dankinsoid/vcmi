/*
 * LuaAdventureEventDispatcher.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LuaAdventureEventDispatcher.h"

#include "LuaContext.h"
#include "LuaScriptInstance.h"

#include <vcmi/Environment.h>
#include <vcmi/scripting/MapEventDispatcher.h>

#include "../lib/callback/IGameEventCallback.h"
#include "../lib/callback/IGameInfoCallback.h"
#include "../lib/json/JsonNode.h"
#include "../lib/mapObjects/CGHeroInstance.h"
#include "../lib/mapObjects/CGPandoraBox.h"
#include "../lib/mapObjects/CGTownInstance.h"
#include "../lib/scripting/ObjectVisitPayload.h"

namespace scripting
{

static const std::string ON_GAME_START = "onGameStart";
static const std::string ON_DAY_START = "onDayStart";
static const std::string ON_WEEK_START = "onWeekStart";
static const std::string ON_PLAYER_ELIMINATED = "onPlayerEliminated";
static const std::string ON_OBJECT_VISITED = "onObjectVisited";

template<typename Interface>
LuaHookDispatcher<Interface>::LuaHookDispatcher(std::shared_ptr<const LuaScriptInstance> script, const Environment * env)
	: script(std::move(script))
	, env(env)
	, context(this->script->createContext(env))
{
	context->initialize();
}

template<typename Interface>
LuaHookDispatcher<Interface>::~LuaHookDispatcher() = default;

template<typename Interface>
template<typename... Args>
void LuaHookDispatcher<Interface>::runWithoutPlayer(IGameEventCallback & server, const std::string & hook, Args &&... args)
{
	if(!context->hasFunction(hook))
		return;

	context->callFunction<void>("runWithoutPlayer", hook, env->game(), &server, std::forward<Args>(args)...);
}

template<typename Interface>
void LuaHookDispatcher<Interface>::onGameStart(IGameEventCallback & server)
{
	runWithoutPlayer(server, ON_GAME_START);
}

template<typename Interface>
void LuaHookDispatcher<Interface>::onDayStart(IGameEventCallback & server)
{
	runWithoutPlayer(server, ON_DAY_START);
}

template<typename Interface>
void LuaHookDispatcher<Interface>::onWeekStart(IGameEventCallback & server)
{
	runWithoutPlayer(server, ON_WEEK_START);
}

template<typename Interface>
void LuaHookDispatcher<Interface>::onPlayerEliminated(IGameEventCallback & server, PlayerColor player)
{
	runWithoutPlayer(server, ON_PLAYER_ELIMINATED, player);
}

template<typename Interface>
bool LuaHookDispatcher<Interface>::handlesObjectVisited()
{
	return context->hasFunction(ON_OBJECT_VISITED);
}

template<typename Interface>
std::optional<int> LuaHookDispatcher<Interface>::onObjectVisited(IGameEventCallback & server, const ObjectVisitPayload & visit)
{
	if(!context->hasFunction(ON_OBJECT_VISITED))
		return std::nullopt;

	// startBattle replaces the garrison of its host, so only an event or a Pandora's Box may host it
	const auto * host = dynamic_cast<const CGPandoraBox *>(visit.object);

	int result = context->callFunction<int>("run", ON_OBJECT_VISITED, visit.player, static_cast<const CGObjectInstance *>(host), static_cast<const CGTownInstance *>(nullptr), env->game(), &server, visit);
	return result == 0 ? std::nullopt : std::optional<int>(result);
}

template<typename Interface>
bool LuaHookDispatcher<Interface>::resumeCoroutine(IGameEventCallback & server, int coroutineHandle, std::optional<int> answer)
{
	return context->callFunction<int>("resume", coroutineHandle, answer) == 0;
}

template class LuaHookDispatcher<AdventureEventDispatcher>;
template class LuaHookDispatcher<MapEventDispatcher>;

LuaAdventureEventDispatcher::LuaAdventureEventDispatcher(const LuaScriptInstance * script, const Environment * env, const JsonNode & parameters)
	: LuaHookDispatcher(std::shared_ptr<const LuaScriptInstance>(std::shared_ptr<void>(), script), env)
{
	context->callFunction<void>("setParameters", parameters);
}

}
