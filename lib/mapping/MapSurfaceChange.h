/*
 * MapSurfaceChange.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include "../int3.h"
#include "../constants/EntityIdentifiers.h"

class CMap;

namespace vstd
{
class RNG;
}

/// Terrain, river and road fields of one tile
struct DLL_LINKAGE TileSurface
{
	int3 pos;
	TerrainId terrain;
	ui8 terView = 0;
	RiverId river;
	ui8 riverDir = 0;
	RoadId road;
	ui8 roadDir = 0;
	ui8 extTileFlags = 0;

	bool operator==(const TileSurface & other) const = default;

	template <typename Handler> void serialize(Handler & h)
	{
		h & pos;
		h & terrain;
		h & terView;
		h & river;
		h & riverDir;
		h & road;
		h & roadDir;
		h & extTileFlags;
	}
};

/// Runs a map editor operation on the map, returns the resulting surface of every tile it changed, sorted by
/// position, and restores the map. The operations also change neighbours of the requested tiles, so the result
/// may hold more tiles than requested. Requested tiles that already have the type are left alone.
namespace MapSurfaceChange
{
/// Tiles that become water or rock also lose their road and river
DLL_LINKAGE std::vector<TileSurface> computeTerrainChange(CMap & map, const std::vector<int3> & tiles, TerrainId terrain, vstd::RNG & rng);
/// RoadId::NO_ROAD removes roads
DLL_LINKAGE std::vector<TileSurface> computeRoadChange(CMap & map, const std::vector<int3> & tiles, RoadId road, vstd::RNG & rng);
/// RiverId::NO_RIVER removes rivers
DLL_LINKAGE std::vector<TileSurface> computeRiverChange(CMap & map, const std::vector<int3> & tiles, RiverId river, vstd::RNG & rng);
}
