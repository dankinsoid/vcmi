/*
 * Tile.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "Tile.h"

#include "../../../lib/RiverHandler.h"
#include "../../../lib/RoadHandler.h"
#include "../../../lib/TerrainHandler.h"

namespace scripting::api
{

void TileProxy::registerMethods(MethodRegistrar & R)
{
	R.function<&TileProxy::getTerrain>("getTerrain",
		{"JSON key of the terrain, e.g. 'core:grass'."},
		"Returns the terrain type of this tile.");
	R.method<&TerrainTile::isWater>("isWater", {},
		"True if the terrain of this tile is water.");
	R.method<&TerrainTile::blocked>("isBlocked", {},
		"True if an object blocks this tile, so heroes can not stand on it.");
	R.method<&TerrainTile::visitable>("isVisitable", {},
		"True if at least one object can be visited on this tile.");
	R.function<&TileProxy::getRoad>("getRoad",
		{"JSON key of the road, or nil when the tile has no road."},
		"Returns the road type on this tile.");
	R.function<&TileProxy::getRiver>("getRiver",
		{"JSON key of the river, or nil when the tile has no river."},
		"Returns the river type on this tile.");
}

std::string TileProxy::getTerrain(const TerrainTile & tile)
{
	return tile.getTerrain()->getJsonKey();
}

std::optional<std::string> TileProxy::getRoad(const TerrainTile & tile)
{
	if(!tile.hasRoad())
		return std::nullopt;
	return tile.getRoad()->getJsonKey();
}

std::optional<std::string> TileProxy::getRiver(const TerrainTile & tile)
{
	if(!tile.hasRiver())
		return std::nullopt;
	return tile.getRiver()->getJsonKey();
}

}
