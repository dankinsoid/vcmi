/*
 * Tile.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include "../../LuaWrapper.h"
#include "../MethodRegistrar.h"

#include "../../../lib/mapping/TerrainTile.h"

namespace scripting::api
{

class TileProxy : public RawPointerWrapper<const TerrainTile, TileProxy>
{
public:
	static constexpr std::string_view luaName = "Tile";
	static constexpr std::string_view luaDescription =
		"A tile of the adventure map: its terrain, road, river and whether objects block or occupy it. "
		"Valid only during the call that returned it; do not keep it between calls.";

	static void registerMethods(MethodRegistrar & R);

	static std::string getTerrain(const TerrainTile & tile);
	static std::optional<std::string> getRoad(const TerrainTile & tile);
	static std::optional<std::string> getRiver(const TerrainTile & tile);
};

}
