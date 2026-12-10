/*
 * TerrainChangeTest.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "CGameHandler.h"

#include "../mock/GameHandlerTestServer.h"
#include "../mock/TinyMapGameTest.h"

#include "../../lib/GameLibrary.h"
#include "../../lib/TerrainHandler.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "../../lib/mapping/MapSurfaceChange.h"
#include "../../lib/networkPacks/PacksForClient.h"
#include "../../lib/serializer/CMemorySerializer.h"

namespace
{
const PlayerColor PLAYER = PlayerColor(0);
const int3 HERO_POS(5, 5, 0); ///< anchor; the hero stands on its visitable tile next to it
const int3 MONSTER_POS(20, 20, 0);

std::vector<int3> square(const int3 & topLeft, int side)
{
	std::vector<int3> result;
	for(int y = 0; y < side; ++y)
		for(int x = 0; x < side; ++x)
			result.push_back(topLeft + int3(x, y, 0));
	return result;
}
}

class TerrainChangeTest : public TinyMapGameTest
{
protected:
	const Services * gameServices() override { return LIBRARY; }

	void SetUp() override
	{
		TinyMapGameTest::SetUp();
		TinyH3M::TinyH3MBuilder builder(EMapFormat::SOD);
		builder
			.size(36, false)
			.playerActive(PLAYER)
			.hero(HERO_POS, HeroTypeID(0), PLAYER)
			.monster(MONSTER_POS, CreatureID(0), 10);
		startWithMap(std::move(builder));
		server = std::make_unique<GameHandlerTestServer>(gameState(), PLAYER);
		gameHandler = std::make_unique<CGameHandler>(*server, gameState());
	}

	std::vector<TileSurface> surfaceOfLevel(int z) const
	{
		std::vector<TileSurface> result;
		const CMap & map = gameState()->getMap();
		for(int y = 0; y < map.height; ++y)
			for(int x = 0; x < map.width; ++x)
			{
				const TerrainTile & tile = map.getTile(int3(x, y, z));
				result.push_back({int3(x, y, z), tile.terrainType, tile.terView, tile.riverType, tile.riverDir, tile.roadType, tile.roadDir, tile.extTileFlags});
			}
		return result;
	}

	const TerrainTile & tile(const int3 & pos) const { return gameState()->getMap().getTile(pos); }

	template<typename Call>
	std::string errorOf(Call && call)
	{
		try
		{
			call();
		}
		catch(const std::runtime_error & e)
		{
			return e.what();
		}
		return "no error";
	}

	std::unique_ptr<GameHandlerTestServer> server;
	std::unique_ptr<CGameHandler> gameHandler;
};

TEST_F(TerrainChangeTest, computeReturnsTheChangedTilesAndRestoresTheMap)
{
	const auto before = surfaceOfLevel(0);
	const auto requested = square(int3(14, 14, 0), 3);

	const auto changes = MapSurfaceChange::computeTerrainChange(gameState()->getMap(), requested, ETerrainId::WATER, *getRNG());

	EXPECT_TRUE(surfaceOfLevel(0) == before) << "computing a change must leave the map as it was";

	std::set<int3> changed;
	for(const auto & surface : changes)
		changed.insert(surface.pos);
	for(const auto & pos : requested)
		EXPECT_TRUE(changed.count(pos)) << pos.toString();
	EXPECT_GT(changed.size(), requested.size()) << "tiles around the lake change their picture";
	EXPECT_TRUE(std::is_sorted(changes.begin(), changes.end(), [](const auto & a, const auto & b){ return a.pos < b.pos; }));

	EXPECT_TRUE(MapSurfaceChange::computeTerrainChange(gameState()->getMap(), {int3(1, 1, 0)}, ETerrainId::GRASS, *getRNG()).empty())
		<< "tiles that already have the terrain change nothing";
}

TEST_F(TerrainChangeTest, changeTerrainAppliesTheChangeToTheGame)
{
	const auto requested = square(int3(14, 14, 0), 3);
	const int changed = gameHandler->changeTerrain(requested, ETerrainId::SNOW);

	EXPECT_GT(changed, static_cast<int>(requested.size()));
	for(const auto & pos : requested)
		EXPECT_EQ(tile(pos).getTerrainID(), ETerrainId::SNOW) << pos.toString();
}

TEST_F(TerrainChangeTest, changeTerrainRejectsInvalidRequestsWithoutChanges)
{
	gameState()->getMap().grailPos = int3(30, 30, 0);
	const int3 heroPos = findHeroByOwner(PLAYER)->visitablePos();
	const auto before = surfaceOfLevel(0);

	EXPECT_NE(errorOf([&]{ gameHandler->changeTerrain({int3(36, 0, 0)}, ETerrainId::SNOW); }).find("is outside the map"), std::string::npos);
	EXPECT_NE(errorOf([&]{ gameHandler->changeTerrain(std::vector<int3>(4097, int3(1, 1, 0)), ETerrainId::SNOW); }).find("at most 4096"), std::string::npos);
	EXPECT_NE(errorOf([&]{ gameHandler->changeTerrain({int3(1, 1, 0)}, TerrainId(1000)); }).find("unknown terrain"), std::string::npos);
	EXPECT_NE(errorOf([&]{ gameHandler->changeTerrain(square(heroPos - int3(1, 1, 0), 3), ETerrainId::WATER); }).find("under an object"), std::string::npos);
	// a single land tile can not stay inside a lake, so the operation floods the tile of the monster as well
	auto ring = square(MONSTER_POS - int3(1, 1, 0), 3);
	vstd::erase(ring, MONSTER_POS);
	EXPECT_NE(errorOf([&]{ gameHandler->changeTerrain(ring, ETerrainId::WATER); }).find("under an object"), std::string::npos)
		<< "the request touches only free tiles, the expansion reaches the monster";
	EXPECT_NE(errorOf([&]{ gameHandler->changeTerrain(square(int3(29, 29, 0), 3), ETerrainId::WATER); }).find("holds the grail"), std::string::npos);

	EXPECT_TRUE(surfaceOfLevel(0) == before) << "rejected calls change nothing";

	EXPECT_GT(gameHandler->changeTerrain(square(heroPos - int3(1, 1, 0), 3), ETerrainId::SNOW), 0) << "land to land under objects is allowed";
	EXPECT_EQ(tile(heroPos).getTerrainID(), ETerrainId::SNOW);
}

TEST_F(TerrainChangeTest, roadsAndRiversAreAddedRemovedAndCleanedOffWater)
{
	const std::vector<int3> line = {int3(10, 12, 0), int3(11, 12, 0), int3(12, 12, 0), int3(13, 12, 0)};

	EXPECT_GE(gameHandler->changeRoads(line, RoadId::DIRT_ROAD), 4);
	for(const auto & pos : line)
		EXPECT_EQ(tile(pos).getRoadID(), RoadId::DIRT_ROAD) << pos.toString();

	EXPECT_GE(gameHandler->changeRoads({line.at(3)}, RoadId::NO_ROAD), 1);
	EXPECT_FALSE(tile(line.at(3)).hasRoad());
	EXPECT_EQ(gameHandler->changeRoads({line.at(3)}, RoadId::NO_ROAD), 0) << "removing a missing road changes nothing";

	const std::vector<int3> river = {int3(10, 20, 0), int3(10, 21, 0), int3(10, 22, 0)};
	EXPECT_GE(gameHandler->changeRivers(river, RiverId::WATER_RIVER), 3);
	for(const auto & pos : river)
		EXPECT_EQ(tile(pos).getRiverID(), RiverId::WATER_RIVER) << pos.toString();

	// a lake over the road and the river takes both away
	gameHandler->changeTerrain(square(int3(9, 11, 0), 3), ETerrainId::WATER);
	EXPECT_TRUE(tile(int3(10, 12, 0)).isWater());
	EXPECT_FALSE(tile(int3(10, 12, 0)).hasRoad());
	gameHandler->changeTerrain(square(int3(9, 20, 0), 3), ETerrainId::WATER);
	EXPECT_FALSE(tile(int3(10, 21, 0)).hasRiver());

	const auto before = surfaceOfLevel(0);
	EXPECT_NE(errorOf([&]{ gameHandler->changeRoads({int3(10, 12, 0)}, RoadId::DIRT_ROAD); }).find("is not passable land"), std::string::npos);
	EXPECT_NE(errorOf([&]{ gameHandler->changeRivers({int3(10, 21, 0)}, RiverId::WATER_RIVER); }).find("is not passable land"), std::string::npos);
	EXPECT_NE(errorOf([&]{ gameHandler->changeRoads({int3(1, 1, 0)}, RoadId(100)); }).find("unknown road"), std::string::npos);
	EXPECT_TRUE(surfaceOfLevel(0) == before) << "rejected calls change nothing";
}

TEST_F(TerrainChangeTest, applyKeepsObjectsAndWindsAndUpdatesGuards)
{
	const int3 guarded = MONSTER_POS + int3(1, 1, 0);
	ASSERT_EQ(gameState()->guardingCreaturePosition(guarded), MONSTER_POS);

	const int3 heroPos = findHeroByOwner(PLAYER)->visitablePos();
	TerrainTile & heroTile = gameState()->getMap().getTile(heroPos);
	heroTile.extTileFlags |= 128;
	const auto heroObjects = heroTile.visitableObjects;
	ASSERT_FALSE(heroObjects.empty());

	SetTerrainTiles pack;
	pack.tiles.push_back({heroPos, ETerrainId::SNOW, 3, RiverId::NO_RIVER, 0, RoadId::DIRT_ROAD, 2, 1});
	pack.tiles.push_back({guarded, ETerrainId::WATER, 5, RiverId::NO_RIVER, 0, RoadId::NO_ROAD, 0, 0});
	gameState()->apply(pack);

	EXPECT_EQ(heroTile.getTerrainID(), ETerrainId::SNOW);
	EXPECT_EQ(heroTile.terView, 3);
	EXPECT_EQ(heroTile.getRoadID(), RoadId::DIRT_ROAD);
	EXPECT_EQ(heroTile.roadDir, 2);
	EXPECT_EQ(heroTile.extTileFlags, 128 | 1) << "Favourable Winds come from objects and stay";
	EXPECT_EQ(heroTile.visitableObjects, heroObjects);
	EXPECT_FALSE(gameState()->guardingCreaturePosition(guarded).isValid()) << "a land monster does not guard water";
}

TEST_F(TerrainChangeTest, savedGameKeepsTheChangedSurface)
{
	// the rolled grail may lie on a tile the test turns into water or lava
	gameState()->getMap().grailPos = int3(30, 30, 0);
	gameHandler->changeTerrain(square(int3(14, 14, 0), 3), ETerrainId::WATER);
	gameHandler->changeTerrain(square(int3(24, 10, 0), 2), ETerrainId::LAVA);
	gameHandler->changeRoads({int3(10, 12, 0), int3(11, 12, 0), int3(12, 12, 0)}, RoadId::GRAVEL_ROAD);
	gameHandler->changeRivers({int3(28, 20, 0), int3(28, 21, 0)}, RiverId::LAVA_RIVER);
	const auto changed = surfaceOfLevel(0);

	CMemorySerializer save;
	gameState()->saveGame(save.oser);
	CMemorySerializer load(save.extractBuffer());
	auto loadedState = std::make_shared<CGameState>();
	loadedState->preInit(LIBRARY);
	load.iser.cb = loadedState.get();
	loadedState->loadGame(load.iser);

	const CMap & loadedMap = loadedState->getMap();
	size_t differences = 0;
	for(const auto & surface : changed)
	{
		const TerrainTile & tile = loadedMap.getTile(surface.pos);
		const TileSurface loaded{surface.pos, tile.terrainType, tile.terView, tile.riverType, tile.riverDir, tile.roadType, tile.roadDir, tile.extTileFlags};
		if(loaded != surface)
			++differences;
	}
	EXPECT_EQ(differences, 0u);
	EXPECT_TRUE(loadedMap.getTile(int3(15, 15, 0)).isWater());
	EXPECT_EQ(loadedMap.getTile(int3(11, 12, 0)).getRoadID(), RoadId::GRAVEL_ROAD);
}
