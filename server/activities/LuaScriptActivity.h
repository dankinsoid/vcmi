/*
 * LuaScriptActivity.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "Activity.h"

namespace scripting
{
class AdventureEventDispatcher;
}

/// Keeps a paused adventure script coroutine alive between blocking actions. Sits on the stack
/// between the object visit activity and the dialog or battle that the script started. On
/// removal of that child it is exposed and resumes the coroutine, popping itself at the end.
class LuaScriptActivity : public Activity
{
public:
	static constexpr ActivityType TYPE = ActivityType::LuaScript;

	LuaScriptActivity(CGameHandler * owner, PlayerColor player, scripting::AdventureEventDispatcher & dispatcher);

	void setCoroutine(int handle);
	void setPendingAnswer(std::optional<int32_t> answer);
	void setVisitingHero(ObjectInstanceID hero);

	void onChildCompleted(const ActivityPtr & child) override;

private:
	/// Owned by the game state, which rebuilds dispatchers only on load, when activities are discarded
	scripting::AdventureEventDispatcher & dispatcher;
	int coroutineHandle = 0;
	std::optional<int32_t> pendingAnswer;
	ObjectInstanceID visitingHero; //if set and the hero is gone (lost a scripted combat), the coroutine is abandoned
};

/// Runs a hook that may wait for a player through every event dispatcher in order. A script
/// that pauses suspends the chain until its LuaScriptActivity finishes, so two scripts never
/// show their dialogs at once.
class ScriptHookActivity final : public Activity, public IRoutine
{
public:
	static constexpr ActivityType TYPE = ActivityType::ScriptHook;

	/// Starts the hook in one dispatcher. Reads the game state when called: an earlier script may have changed it.
	using Dispatch = std::function<std::optional<int>(scripting::AdventureEventDispatcher &)>;

	ScriptHookActivity(CGameHandler * owner, PlayerColor player, ObjectInstanceID visitingHero,
		std::vector<scripting::AdventureEventDispatcher *> dispatchers, Dispatch dispatch);

	IRoutine * asRoutine() final { return this; }
	StepResult advance() final;

private:
	std::vector<scripting::AdventureEventDispatcher *> dispatchers;
	Dispatch dispatch;
	ObjectInstanceID visitingHero;
	size_t cursor = 0;
};
