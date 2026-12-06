/*
 * scripting/AdventureEventDispatcher.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

class IGameEventCallback;
class PlayerColor;
struct ObjectVisitPayload;

namespace scripting
{

/// Calls the adventure map hooks of one script: the map script or an `adventureEvent` mod script.
/// Hooks have fixed names; a script without the function is skipped. Server-only.
class DLL_LINKAGE AdventureEventDispatcher
{
public:
	virtual ~AdventureEventDispatcher() = default;

	/// Hooks without a player run to completion: blocking actions raise a script error there.
	virtual void onGameStart(IGameEventCallback & server) = 0;
	virtual void onDayStart(IGameEventCallback & server) = 0;
	virtual void onWeekStart(IGameEventCallback & server) = 0;
	virtual void onPlayerEliminated(IGameEventCallback & server, PlayerColor player) = 0;

	/// Whether the script defines onObjectVisited, so that a visit can skip the hook without starting it.
	virtual bool handlesObjectVisited() = 0;
	/// Runs onObjectVisited. Returns an opaque coroutine handle if the script paused on a blocking action
	/// (the caller must keep a LuaScriptActivity alive to resume it), or std::nullopt if it ran to completion.
	virtual std::optional<int> onObjectVisited(IGameEventCallback & server, const ObjectVisitPayload & visit) = 0;

	/// Resumes a paused coroutine with the player's reply (nullopt for non-dialog children such as combat).
	/// Returns true if the coroutine finished (its activity may now be removed), false if it paused again.
	virtual bool resumeCoroutine(IGameEventCallback & server, int coroutineHandle, std::optional<int> answer) = 0;
};

}
