/*
 * LuaMapEventDispatcher.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "LuaMapEventDispatcher.h"

#include "LuaContext.h"
#include "LuaScriptInstance.h"

#include "api/adventure/MapScriptInit.h"

#include <vcmi/Environment.h>

#include "../lib/callback/IGameEventCallback.h"
#include "../lib/callback/IGameInfoCallback.h"
#include "../lib/json/JsonNode.h"
#include "../lib/mapObjects/CGHeroInstance.h"
#include "../lib/mapObjects/CGObjectInstance.h"
#include "../lib/mapObjects/CGPandoraBox.h"
#include "../lib/mapObjects/CGTownInstance.h"
#include "../lib/scripting/ObjectVisitPayload.h"

namespace scripting
{

static const std::string INIT = "init";
static const std::string ON_GAME_START = "onGameStart";
static const std::string ON_DAY_START = "onDayStart";
static const std::string ON_WEEK_START = "onWeekStart";
static const std::string ON_PLAYER_ELIMINATED = "onPlayerEliminated";
static const std::string ON_OBJECT_VISITED = "onObjectVisited";

LuaMapEventDispatcher::LuaMapEventDispatcher(std::shared_ptr<const LuaScriptInstance> script, const Environment * env, CMap & map, bool runInit)
	: script(std::move(script))
	, env(env)
	, context(this->script->createContext(env))
{
	context->initialize(); // runs the script chunk so its handler table becomes available

	if(runInit && context->hasFunction(INIT))
	{
		api::MapScriptInit setup(map);
		context->callMethod<void>(INIT, JsonNode(), &setup);
	}
}

LuaMapEventDispatcher::~LuaMapEventDispatcher() = default;

// The coroutine runtime returns 0 when a handler ran to completion, or a positive handle when it
// paused on a blocking action and must be resumed later.
static std::optional<int> asHandle(int result)
{
	return result == 0 ? std::nullopt : std::optional<int>(result);
}

std::optional<int> LuaMapEventDispatcher::onObjectVisit(IGameEventCallback & server, const std::string & handler,
	const CGObjectInstance * object, const CGHeroInstance * hero)
{
	if(!context->hasFunction(handler))
		return std::nullopt;

	// The visited object doubles as the battle host if the handler calls startBattle, and holds the
	// creatures that the hero has no room for if the handler calls grantCreatures.
	return asHandle(context->callFunction<int>("run", handler, hero->getOwner(), object, static_cast<const CGTownInstance *>(nullptr), env->game(), &server, object, hero));
}

std::optional<int> LuaMapEventDispatcher::onPlayerTurnStart(IGameEventCallback & server, const std::string & handler, PlayerColor player)
{
	if(!context->hasFunction(handler))
		return std::nullopt;

	// Player turn events carry no object, so there is no battle host.
	return asHandle(context->callFunction<int>("run", handler, player, static_cast<const CGObjectInstance *>(nullptr), static_cast<const CGTownInstance *>(nullptr), env->game(), &server, player));
}

std::optional<int> LuaMapEventDispatcher::onTownTurnStart(IGameEventCallback & server, const std::string & handler, const CGTownInstance * town)
{
	if(!context->hasFunction(handler))
		return std::nullopt;

	// Town turn events do not host battles. The town garrison holds the creatures that the hero has no room for.
	return asHandle(context->callFunction<int>("run", handler, town->getOwner(), static_cast<const CGObjectInstance *>(nullptr), town, env->game(), &server, town));
}

template<typename... Args>
void LuaMapEventDispatcher::runWithoutPlayer(IGameEventCallback & server, const std::string & hook, Args &&... args)
{
	if(!context->hasFunction(hook))
		return;

	context->callFunction<void>("runWithoutPlayer", hook, env->game(), &server, std::forward<Args>(args)...);
}

void LuaMapEventDispatcher::onGameStart(IGameEventCallback & server)
{
	runWithoutPlayer(server, ON_GAME_START);
}

void LuaMapEventDispatcher::onDayStart(IGameEventCallback & server)
{
	runWithoutPlayer(server, ON_DAY_START);
}

void LuaMapEventDispatcher::onWeekStart(IGameEventCallback & server)
{
	runWithoutPlayer(server, ON_WEEK_START);
}

void LuaMapEventDispatcher::onPlayerEliminated(IGameEventCallback & server, PlayerColor player)
{
	runWithoutPlayer(server, ON_PLAYER_ELIMINATED, player);
}

bool LuaMapEventDispatcher::handlesObjectVisited()
{
	return context->hasFunction(ON_OBJECT_VISITED);
}

std::optional<int> LuaMapEventDispatcher::onObjectVisited(IGameEventCallback & server, const ObjectVisitPayload & visit)
{
	if(!context->hasFunction(ON_OBJECT_VISITED))
		return std::nullopt;

	// startBattle replaces the garrison of its host, so only an event or a Pandora's Box may host it
	const auto * host = dynamic_cast<const CGPandoraBox *>(visit.object);

	return asHandle(context->callFunction<int>("run", ON_OBJECT_VISITED, visit.player, static_cast<const CGObjectInstance *>(host), static_cast<const CGTownInstance *>(nullptr), env->game(), &server, visit));
}

bool LuaMapEventDispatcher::resumeCoroutine(IGameEventCallback & server, int coroutineHandle, std::optional<int> answer)
{
	return context->callFunction<int>("resume", coroutineHandle, answer) == 0;
}

}
