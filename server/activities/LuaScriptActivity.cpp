/*
 * LuaScriptActivity.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "LuaScriptActivity.h"

#include "ActivityProcessor.h"
#include "../CGameHandler.h"
#include "../../lib/callback/IGameInfoCallback.h"

#include <vcmi/scripting/AdventureEventDispatcher.h>

LuaScriptActivity::LuaScriptActivity(CGameHandler * owner, PlayerColor player, scripting::AdventureEventDispatcher & dispatcher):
	Activity(owner, TYPE),
	dispatcher(dispatcher)
{
	addPlayer(player);
}

void LuaScriptActivity::setCoroutine(int handle)
{
	coroutineHandle = handle;
}

void LuaScriptActivity::setPendingAnswer(std::optional<int32_t> answer)
{
	pendingAnswer = answer;
}

void LuaScriptActivity::setVisitingHero(ObjectInstanceID hero)
{
	visitingHero = hero;
}

void LuaScriptActivity::onChildCompleted(const ActivityPtr & child)
{
	// A hero that lost a scripted combat no longer exists, so the coroutine is abandoned
	// instead of resumed with a hero that is gone.
	bool heroGone = visitingHero.hasValue() && gh->gameInfo().getHero(visitingHero) == nullptr;

	if(heroGone)
	{
		finish();
		return;
	}

	// Resuming may add a new child activity for another blocking action. The coroutine is
	// then not finished and this activity stays on the stack below that child.
	bool finished = dispatcher.resumeCoroutine(*gh, coroutineHandle, pendingAnswer);
	pendingAnswer.reset();

	if(finished)
		finish();
}

ScriptHookActivity::ScriptHookActivity(CGameHandler * owner, PlayerColor player, ObjectInstanceID visitingHero,
	std::vector<scripting::AdventureEventDispatcher *> dispatchers, Dispatch dispatch)
	: Activity(owner, TYPE)
	, dispatchers(std::move(dispatchers))
	, dispatch(std::move(dispatch))
	, visitingHero(visitingHero)
{
	addPlayer(player);
}

StepResult ScriptHookActivity::advance()
{
	if(cursor >= dispatchers.size())
		return StepResult::Done;

	auto * dispatcher = dispatchers.at(cursor++);

	// A hero that died in an earlier script is not passed on, so that a later script that
	// waits for a player is not abandoned for a hero that was already gone when it started
	ObjectInstanceID hero = gh->gameInfo().getHero(visitingHero) ? visitingHero : ObjectInstanceID();
	gh->runScriptedEvent(*dispatcher, getPlayers().front(), hero, dispatch);
	return StepResult::Continue;
}
