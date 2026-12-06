/*
 * LuaTownOptions.h, part of VCMI engine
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

class Creature;

namespace scripting::api
{

struct LuaGarrisonStack final : ApiSerializable<LuaGarrisonStack>
{
	static constexpr std::string_view luaName = "GarrisonStack";
	static constexpr std::string_view luaDescription = "One stack of a town garrison: a creature and the number of its units.";

	const Creature * creature = nullptr;
	int count = 0;

	template<typename Serializer>
	void serializeScript(Serializer & s)
	{
		s("creature", creature, "Creature of the stack, as returned by Services:getCreatureByName.");
		s("count",    count,    "Number of units, at least 1.");
	}
};

struct LuaTownOptions final : ApiSerializable<LuaTownOptions>
{
	static constexpr std::string_view luaName = "TownOptions";
	static constexpr std::string_view luaDescription =
		"Optional settings of a town placed by AdventureServer:createTown. A missing field takes the value a town "
		"placed by the map would have.";

	std::optional<PlayerColor> owner;
	std::optional<std::vector<BuildingID>> buildings;
	std::optional<std::vector<LuaGarrisonStack>> garrison;
	std::optional<std::string> name;

	template<typename Serializer>
	void serializeScript(Serializer & s)
	{
		s("owner",     owner,     "Player that gets the town, as a capture gives it, one of ENUM.PlayerColor. Default: neutral.");
		s("buildings", buildings, "Buildings to erect, from Faction:getBuildingByName, or their numbers. Their requirements and the "
			"automatic buildings they enable are erected too, and a village hall always. Default: the starting buildings of a map town - "
			"a village hall, a tavern for an owned town and random dwellings.");
		s("garrison",  garrison,  "Up to 7 stacks of the garrison; an empty table gives an empty garrison. Default: a neutral town gets "
			"the random garrison of a map town, an owned town none.");
		s("name",      name,      "Name shown as is. Default: a random name of the faction that no town on the map has.");
	}
};

}
