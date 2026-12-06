/*
 * MapSurfaceChange.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"
#include "MapSurfaceChange.h"

#include "CDrawRoadsOperation.h"
#include "CMap.h"
#include "CMapOperation.h"

#include "../TerrainHandler.h"

namespace
{
/// Matches RmgMap::getDecorationsPercentage
constexpr int DECORATIONS_PERCENTAGE = 15;

/// Favourable Winds come from map objects, not from the surface
constexpr ui8 FAVOURABLE_WINDS_FLAG = 128;

TileSurface readSurface(const CMap & map, const int3 & pos)
{
	const TerrainTile & tile = map.getTile(pos);
	return {pos, tile.terrainType, tile.terView, tile.riverType, tile.riverDir, tile.roadType, tile.roadDir, tile.extTileFlags};
}

void writeSurface(CMap & map, const TileSurface & surface)
{
	TerrainTile & tile = map.getTile(surface.pos);
	tile.terrainType = surface.terrain;
	tile.terView = surface.terView;
	tile.riverType = surface.river;
	tile.riverDir = surface.riverDir;
	tile.roadType = surface.road;
	tile.roadDir = surface.roadDir;
	tile.extTileFlags = surface.extTileFlags;
}

/// Surface of whole levels of the map, written back when destroyed, also on exception
class SurfaceSnapshot : boost::noncopyable
{
	CMap & map;
	std::vector<TileSurface> tiles;

public:
	/// Operations never change tiles on other levels than the selected ones
	SurfaceSnapshot(CMap & map, CTerrainSelection & selection)
		: map(map)
	{
		std::set<int> levels;
		for(const auto & pos : selection.getSelectedItems())
			levels.insert(pos.z);

		for(int z : levels)
			for(int y = 0; y < map.height; ++y)
				for(int x = 0; x < map.width; ++x)
					tiles.push_back(readSurface(map, int3(x, y, z)));
	}

	~SurfaceSnapshot()
	{
		for(const auto & surface : tiles)
			writeSurface(map, surface);
	}

	/// Current surface of the tiles that differ from the snapshot
	std::vector<TileSurface> diff() const
	{
		std::vector<TileSurface> result;
		for(const auto & before : tiles)
		{
			TileSurface after = readSurface(map, before.pos);
			after.extTileFlags = (after.extTileFlags & ~FAVOURABLE_WINDS_FLAG) | (before.extTileFlags & FAVOURABLE_WINDS_FLAG);
			if(after != before)
				result.push_back(after);
		}
		std::sort(result.begin(), result.end(), [](const auto & a, const auto & b){ return a.pos < b.pos; });
		return result;
	}
};

template<typename Operation, typename Identifier, typename Getter>
std::vector<TileSurface> computeLineChange(CMap & map, const std::vector<int3> & tiles, Identifier type, vstd::RNG & rng, Getter currentType)
{
	CTerrainSelection selection(&map);
	for(const auto & pos : tiles)
		if(currentType(map.getTile(pos)) != type)
			selection.select(pos);

	if(selection.getSelectedItems().empty())
		return {};

	SurfaceSnapshot snapshot(map, selection);
	Operation(&map, selection, type, &rng).execute();
	return snapshot.diff();
}
}

std::vector<TileSurface> MapSurfaceChange::computeTerrainChange(CMap & map, const std::vector<int3> & tiles, TerrainId terrain, vstd::RNG & rng)
{
	CTerrainSelection selection(&map);
	for(const auto & pos : tiles)
		if(map.getTile(pos).getTerrainID() != terrain)
			selection.select(pos);

	if(selection.getSelectedItems().empty())
		return {};

	SurfaceSnapshot snapshot(map, selection);
	CDrawTerrainOperation(&map, selection, terrain, DECORATIONS_PERCENTAGE, &rng).execute();

	// no road or river pictures exist for water and rock
	CTerrainSelection roads(&map);
	CTerrainSelection rivers(&map);
	for(const auto & surface : snapshot.diff())
	{
		const TerrainTile & tile = map.getTile(surface.pos);
		if(tile.isLand() && tile.getTerrain()->isPassable())
			continue;
		if(tile.hasRoad())
			roads.select(surface.pos);
		if(tile.hasRiver())
			rivers.select(surface.pos);
	}
	if(!roads.getSelectedItems().empty())
		CDrawRoadsOperation(&map, roads, RoadId::NO_ROAD, &rng).execute();
	if(!rivers.getSelectedItems().empty())
		CDrawRiversOperation(&map, rivers, RiverId::NO_RIVER, &rng).execute();

	return snapshot.diff();
}

std::vector<TileSurface> MapSurfaceChange::computeRoadChange(CMap & map, const std::vector<int3> & tiles, RoadId road, vstd::RNG & rng)
{
	return computeLineChange<CDrawRoadsOperation>(map, tiles, road, rng, [](const TerrainTile & tile){ return tile.getRoadID(); });
}

std::vector<TileSurface> MapSurfaceChange::computeRiverChange(CMap & map, const std::vector<int3> & tiles, RiverId river, vstd::RNG & rng)
{
	return computeLineChange<CDrawRiversOperation>(map, tiles, river, rng, [](const TerrainTile & tile){ return tile.getRiverID(); });
}
