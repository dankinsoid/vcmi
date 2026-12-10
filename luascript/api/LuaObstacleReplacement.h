/*
 * LuaObstacleReplacement.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include <vcmi/scripting/ApiTags.h>

namespace scripting::api
{

struct LuaObstacleFilter final : ApiSerializable<LuaObstacleFilter>
{
	static constexpr std::string_view luaName = "ObstacleFilter";
	static constexpr std::string_view luaDescription = "Selects the obstacles that AdventureServer:replaceObstacles puts in.";

	std::optional<std::vector<std::string>> types;
	std::optional<std::vector<std::string>> sets;

	template<typename Serializer>
	void serializeScript(Serializer & s)
	{
		s("types", types, "Obstacle types: 'mountain', 'tree', 'lake', 'crater', 'rock', 'plant', 'structure', 'animal', 'other'. "
			"Only obstacles of these types are replaced. Default: the types of 'sets', or every type.");
		s("sets",  sets,  "Obstacle sets, by the keys of the biomes in config/biomes.json or of mods, e.g. 'autumnOakTrees'; "
			"the mod scope may be omitted. Default: every set of the types.");
	}
};

struct LuaObstacleReplacement final : ApiSerializable<LuaObstacleReplacement>
{
	static constexpr std::string_view luaName = "ObstacleReplacement";
	static constexpr std::string_view luaDescription = "Result of AdventureServer:replaceObstacles.";

	int removed = 0;
	int placed = 0;
	std::vector<std::vector<int>> kept;

	template<typename Serializer>
	void serializeScript(Serializer & s)
	{
		s("removed", removed, "Number of obstacles removed.");
		s("placed",  placed,  "Number of obstacles placed.");
		s("kept",    kept,    "Tiles {x, y, z} of the old obstacles that stay, because no obstacle of the filter fits their tiles.");
	}
};

}
