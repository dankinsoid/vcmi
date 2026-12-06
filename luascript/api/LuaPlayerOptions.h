/*
 * LuaPlayerOptions.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include <vcmi/scripting/ApiTags.h>

#include "../../lib/constants/EntityIdentifiers.h"

class CGTownInstance;

namespace scripting::api
{

struct LuaPlayerOptions final : ApiSerializable<LuaPlayerOptions>
{
	static constexpr std::string_view luaName = "PlayerOptions";
	static constexpr std::string_view luaDescription = "Settings of an AI player brought into the game by AdventureServer:addPlayer.";

	const CGTownInstance * town = nullptr;
	std::optional<std::string> faction;
	std::optional<PlayerColor> team;
	bool hero = true;

	template<typename Serializer>
	void serializeScript(Serializer & s)
	{
		s("town",    town,    "Neutral town the player gets as a capture. Required.");
		s("faction", faction, "Faction of the heroes the player's tavern offers, as returned by Faction:getJsonKey, e.g. 'core:necropolis'; "
			"the mod scope may be omitted. "
			"Default: the faction of the town.");
		s("team",    team,    "Player in the game whose team the new player joins, one of ENUM.PlayerColor; its allies see "
			"what the new player sees. Default: a team allied with nobody, or the old team of an eliminated player that "
			"was alone in it, with the map it explored.");
		s("hero",    hero,    "Whether a hero native to the faction with a full army stands in the town, for free. Default: true.");
	}
};

}
