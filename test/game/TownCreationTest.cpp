/*
 * TownCreationTest.cpp, part of VCMI engine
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

#include "../../lib/CCreatureHandler.h"
#include "../../lib/CPlayerState.h"
#include "../../lib/GameLibrary.h"
#include "../../lib/callback/TownCreationOptions.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "../../lib/mapObjects/CGTownInstance.h"
#include "../../lib/mapObjects/ObjectTemplate.h"
#include "../../lib/networkPacks/PacksForClient.h"
#include "../../lib/serializer/CMemorySerializer.h"

namespace
{
const PlayerColor PLAYER = PlayerColor(0);
const PlayerColor OTHER_PLAYER = PlayerColor(1);
const int3 HERO_POS(5, 5, 0);

std::string describeTown(const CGTownInstance & town)
{
	std::string result = town.getFaction()->getJsonKey() + " owner " + std::to_string(town.getOwner().getNum()) + " name " + town.getNameTextID() + "\nbuildings";
	for(const auto & building : town.getBuildings())
		result += " " + std::to_string(building.getNum());
	for(const auto & level : town.spells)
	{
		result += "\nspells";
		for(const auto & spell : level)
			result += " " + std::to_string(spell.getNum());
	}
	return result + "\n";
}
}

class TownCreationTest : public TinyMapGameTest
{
protected:
	const Services * gameServices() override { return LIBRARY; }
};

// Recorded from initTowns before its per-town body was extracted; town or spell config changes need a new record
TEST_F(TownCreationTest, mapTownsInitializeAsRecorded)
{
	TinyH3M::TinyH3MBuilder builder(EMapFormat::SOD);
	builder.size(36, false)
		.playerActive(PLAYER)
		.town({10, 10, 0}, FactionID::CASTLE, PLAYER)
		.town({20, 10, 0}, FactionID::NECROPOLIS, PlayerColor::NEUTRAL)
		.town({10, 20, 0}, FactionID::CASTLE, PlayerColor::NEUTRAL)
		.town({20, 20, 0}, FactionID::TOWER, PlayerColor::NEUTRAL);
	setRandomSeed(12345);
	startWithMap(std::move(builder));

	std::string actual;
	for(const auto & townID : gameState()->getMap().getAllTowns())
		actual += describeTown(*gameState()->getTown(townID));

	const std::string expected = R"(core:castle owner 0 name faction.core.castle.randomName.5
buildings 5 7 10 30 31
spells 15 35 41 27 46 3 32 53 37 31 54 0 5
spells 16 44 62 64 17 13 1 47 30 10 51 45 2 4
spells 20 14 49 11 63 25 33 61 12 28 21 34 52 60
spells 56 19 58 9 7 22 38 48 65 50 59 29 23 55
spells
core:necropolis owner -1 name faction.core.necropolis.randomName.5
buildings 7 10 30
spells 46 27 43 15 5 53 42 54 3 0 31 35 32
spells 44 24 13 17 62 1 16 64 51 2 4 10 45 47 30
spells 34 49 11 33 20 63 21 52 12 14 39 28 61
spells 26 38 59 58 9 56 65 23 29 50 55 7 19 22
spells 69 6 67 40 8 18
core:castle owner -1 name faction.core.castle.randomName.14
buildings 7 10 30
spells 41 27 15 32 35 37 5 3 0 53 54 46 31
spells 13 47 16 62 10 64 4 2 44 1 51 17 45 30
spells 25 20 14 34 21 28 52 11 60 63 61 33 12 49
spells 7 55 19 23 48 58 38 50 9 29 56 22 65 59
spells
core:tower owner -1 name faction.core.tower.randomName.3
buildings 7 10 30 31
spells 15 3 37 5 54 35 53 42 27 32 0 31 46 41
spells 17 2 45 16 30 47 13 10 64 51 1 44 4 62
spells 11 21 20 25 63 28 34 14 49 60 12 61 33 52
spells 19 38 59 65 23 55 9 22 50 29 7 48 56 58
spells 69 8 68 67 6 18 36
)";
	EXPECT_EQ(actual, expected);
}

class RuntimeTownTest : public TinyMapGameTest
{
protected:
	const Services * gameServices() override { return LIBRARY; }

	void startGame(TinyH3M::TinyH3MBuilder builder)
	{
		startWithMap(std::move(builder));
		server = std::make_unique<GameHandlerTestServer>(gameState(), PLAYER);
		gameHandler = std::make_unique<CGameHandler>(*server, gameState());
		// the rolled grail may lie under a town the test places
		gameState()->getMap().grailPos = int3(0, 35, 0);
	}

	static TinyH3M::TinyH3MBuilder baseMap()
	{
		TinyH3M::TinyH3MBuilder builder(EMapFormat::SOD);
		// a second player keeps the first one from winning when it gets a town
		builder.size(36, false)
			.playerActive(PLAYER)
			.hero(HERO_POS, HeroTypeID(0), PLAYER)
			.playerActive(OTHER_PLAYER)
			.hero(int3(30, 5, 0), HeroTypeID(1), OTHER_PLAYER);
		return builder;
	}

	static TownCreationOptions options(FactionID faction, const int3 & position)
	{
		TownCreationOptions result;
		result.faction = faction;
		result.visitablePosition = position;
		return result;
	}

	std::string errorOf(const TownCreationOptions & request)
	{
		try
		{
			gameHandler->createTown(request);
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

TEST_F(RuntimeTownTest, defaultTownIsInitializedAsAMapTown)
{
	auto builder = baseMap();
	builder.town({10, 10, 0}, FactionID::CASTLE, PlayerColor::NEUTRAL);
	startGame(std::move(builder));
	const auto * mapTown = findFirst<CGTownInstance>();
	ASSERT_NE(mapTown, nullptr);

	const auto * town = gameHandler->createTown(options(FactionID::CASTLE, int3(20, 20, 0)));

	ASSERT_NE(town, nullptr);
	EXPECT_EQ(gameState()->getTown(town->id), town);
	EXPECT_EQ(town->visitablePos(), int3(20, 20, 0));
	EXPECT_EQ(town->getOwner(), PlayerColor::NEUTRAL);
	EXPECT_TRUE(vstd::contains(gameState()->getMap().getAllTowns(), town->id));
	EXPECT_TRUE(gameState()->getMap().getTile(int3(20, 20, 0)).visitable());

	EXPECT_TRUE(town->hasBuilt(BuildingID::VILLAGE_HALL));
	EXPECT_FALSE(town->hasBuilt(BuildingID::TAVERN)) << "a neutral town starts without a tavern";
	EXPECT_FALSE(town->hasBuilt(BuildingID::DEFAULT));
	EXPECT_EQ(town->appearance->stringID, "village");

	ASSERT_EQ(town->spells.size(), GameConstants::SPELL_LEVELS);
	for(int level = 0; level < 4; ++level)
		EXPECT_FALSE(town->spells.at(level).empty()) << "level " << level + 1;

	EXPECT_FALSE(town->getNameTextID().empty());
	EXPECT_NE(town->getNameTextID(), mapTown->getNameTextID());

	for(const auto & [available, creatures] : town->creatures)
		if(!creatures.empty())
			EXPECT_EQ(available, creatures.front().toCreature()->getGrowth()) << creatures.front().toCreature()->getJsonKey();
}

TEST_F(RuntimeTownTest, ownedTownIsCapturedByItsOwner)
{
	startGame(baseMap());
	gameState()->players.at(PLAYER).daysWithoutCastle = 6;
	ASSERT_FALSE(gameState()->isVisibleFor(int3(25, 25, 0), PLAYER));

	const auto * town = gameHandler->createTown(options(FactionID::NECROPOLIS, int3(25, 25, 0)));
	EXPECT_EQ(town->getOwner(), PlayerColor::NEUTRAL);
	EXPECT_EQ(gameState()->players.at(PLAYER).daysWithoutCastle, 6);

	auto request = options(FactionID::NECROPOLIS, int3(25, 15, 0));
	request.owner = PLAYER;
	const auto * owned = gameHandler->createTown(request);

	EXPECT_EQ(owned->getOwner(), PLAYER);
	EXPECT_TRUE(owned->hasBuilt(BuildingID::TAVERN));
	EXPECT_EQ(owned->stacksCount(), 0) << "an owned town gets no random garrison";
	ASSERT_EQ(gameState()->getPlayerState(PLAYER)->getTowns().size(), 1u);
	EXPECT_EQ(gameState()->getPlayerState(PLAYER)->getTowns().front(), owned);
	EXPECT_FALSE(gameState()->players.at(PLAYER).daysWithoutCastle.has_value()) << "the loss countdown stops";
	EXPECT_TRUE(gameState()->isVisibleFor(int3(25, 15, 0), PLAYER));
	EXPECT_FALSE(gameState()->isVisibleFor(int3(25, 25, 0), PLAYER)) << "only the owned town reveals its area";
}

TEST_F(RuntimeTownTest, requestedBuildingsBringTheirRequirements)
{
	startGame(baseMap());

	auto request = options(FactionID::CASTLE, int3(20, 20, 0));
	request.buildings = std::vector<BuildingID>{BuildingID::CASTLE, BuildingID::DWELL_LVL_2_UP};
	const auto * town = gameHandler->createTown(request);

	for(BuildingID building : {BuildingID::FORT, BuildingID::CITADEL, BuildingID::CASTLE, BuildingID::VILLAGE_HALL,
			BuildingID::DWELL_LVL_1, BuildingID::DWELL_LVL_2, BuildingID::DWELL_LVL_2_UP})
		EXPECT_TRUE(town->hasBuilt(building)) << building.getNum();
	EXPECT_FALSE(town->hasBuilt(BuildingID::TAVERN)) << "only the default set has a tavern";
	EXPECT_FALSE(town->hasBuilt(BuildingID::DWELL_LVL_3));
	EXPECT_EQ(town->appearance->stringID, "fort");
	EXPECT_EQ(town->fortLevel(), CGTownInstance::CASTLE);
}

TEST_F(RuntimeTownTest, secondCapitolOfAnOwnerIsRazed)
{
	startGame(baseMap());

	auto capitol = options(FactionID::CASTLE, int3(10, 20, 0));
	capitol.buildings = std::vector<BuildingID>{BuildingID::CAPITOL};
	capitol.owner = PLAYER;
	const auto * first = gameHandler->createTown(capitol);
	EXPECT_TRUE(first->hasCapitol());

	capitol.visitablePosition = int3(20, 20, 0);
	const auto * second = gameHandler->createTown(capitol);
	EXPECT_FALSE(second->hasCapitol());
	EXPECT_TRUE(second->hasBuilt(BuildingID::CITY_HALL));

	capitol.owner = PlayerColor::NEUTRAL;
	capitol.visitablePosition = int3(30, 20, 0);
	EXPECT_TRUE(gameHandler->createTown(capitol)->hasCapitol()) << "neutral towns keep their capitol";
}

TEST_F(RuntimeTownTest, garrisonAndNameFollowTheOptions)
{
	startGame(baseMap());

	auto guarded = options(FactionID::TOWER, int3(20, 20, 0));
	guarded.garrison = std::vector<std::pair<CreatureID, int>>{{CreatureID(0), 5}, {CreatureID(2), 3}};
	guarded.name = "Scripted";
	const auto * town = gameHandler->createTown(guarded);
	EXPECT_EQ(town->stacksCount(), 2);
	EXPECT_EQ(town->getCreature(SlotID(0)), CreatureID(0).toCreature());
	EXPECT_EQ(town->getStackCount(SlotID(0)), 5);
	EXPECT_EQ(town->getStackCount(SlotID(1)), 3);
	EXPECT_EQ(MetaString::createFromTextID(town->getNameTextID()).toString(gameState()->getMap().texts.get()), "Scripted");

	auto empty = options(FactionID::TOWER, int3(8, 30, 0));
	empty.garrison = std::vector<std::pair<CreatureID, int>>{};
	for(int i = 0; i < 3; ++i)
	{
		empty.visitablePosition = int3(8 + 8 * i, 30, 0);
		EXPECT_EQ(gameHandler->createTown(empty)->stacksCount(), 0) << "an explicitly empty garrison stays empty";
	}
}

TEST_F(RuntimeTownTest, rejectsInvalidRequests)
{
	auto builder = baseMap();
	builder.terrain({7, 7, 0}, TerrainId::WATER);
	startGame(std::move(builder));
	const size_t objectsBefore = gameState()->getMap().getObjects().size();

	auto request = [](auto && change)
	{
		auto result = options(FactionID::CASTLE, int3(20, 20, 0));
		change(result);
		return result;
	};
	const std::vector<std::pair<TownCreationOptions, std::string>> cases = {
		{request([](auto & o){ o.faction = FactionID(9999); }), "has no town"},
		{request([](auto & o){ o.faction = FactionID::NEUTRAL; }), "has no town"},
		{request([](auto & o){ o.visitablePosition = int3(-1, 20, 0); }), "outside the map"},
		{request([](auto & o){ o.visitablePosition = int3(7, 7, 0); }), "towns need passable land"},
		{request([this](auto & o){ o.visitablePosition = findHeroByOwner(PLAYER)->visitablePos(); }), "is occupied"},
		{request([](auto & o){ o.visitablePosition = int3(1, 1, 0); }), "outside the map"},
		{request([](auto & o){ o.visitablePosition = int3(35, 20, 0); }), "outside the map"},
		{request([](auto & o){ o.owner = PlayerColor(2); }), "is neither neutral nor a player in the game"},
		{request([](auto & o){ o.buildings = std::vector<BuildingID>{BuildingID::DEFAULT}; }), "has no building"},
		{request([](auto & o){ o.buildings = std::vector<BuildingID>{BuildingID(150)}; }), "has no building"},
		{request([](auto & o){ o.garrison = std::vector<std::pair<CreatureID, int>>(8, {CreatureID(0), 1}); }), "at most 7"},
		{request([](auto & o){ o.garrison = std::vector<std::pair<CreatureID, int>>{{CreatureID(0), 0}}; }), "invalid garrison stack"},
		{request([](auto & o){ o.garrison = std::vector<std::pair<CreatureID, int>>{{CreatureID::NONE, 1}}; }), "invalid garrison stack"},
	};
	for(const auto & [invalid, expected] : cases)
	{
		const std::string error = errorOf(invalid);
		EXPECT_NE(error.find(expected), std::string::npos) << expected << ": " << error;
	}
	EXPECT_EQ(gameState()->getMap().getObjects().size(), objectsBefore) << "rejected calls place nothing";
}

TEST_F(RuntimeTownTest, savedGameKeepsCreatedTowns)
{
	startGame(baseMap());
	auto request = options(FactionID::RAMPART, int3(20, 20, 0));
	request.owner = PLAYER;
	request.name = "Saved";
	const auto * town = gameHandler->createTown(request);

	CMemorySerializer save;
	gameState()->saveGame(save.oser);
	CMemorySerializer load(save.extractBuffer());
	auto loadedState = std::make_shared<CGameState>();
	loadedState->preInit(LIBRARY);
	load.iser.cb = loadedState.get();
	loadedState->loadGame(load.iser);

	const auto * loaded = loadedState->getTown(town->id);
	ASSERT_NE(loaded, nullptr);
	EXPECT_EQ(loaded->getOwner(), PLAYER);
	EXPECT_EQ(loaded->getBuildings(), town->getBuildings());
	EXPECT_EQ(loaded->spells, town->spells);
	EXPECT_EQ(loaded->creatures, town->creatures);
	EXPECT_EQ(MetaString::createFromTextID(loaded->getNameTextID()).toString(loadedState->getMap().texts.get()), "Saved");
	EXPECT_EQ(loadedState->getPlayerState(PLAYER)->getTowns().size(), 1u);
}

TEST_F(RuntimeTownTest, clientCopyOfACreatedTownKeepsBuildingBonuses)
{
	startGame(baseMap());
	const auto * town = gameHandler->createTown(options(FactionID::CASTLE, int3(20, 20, 0)));
	// the village hall keeps defenders from retreating
	ASSERT_LT(town->valOfBonuses(BonusType::BATTLE_CAN_FLEE), 0);

	NewObject pack;
	pack.newObject = map()->objects.at(town->id.getNum());
	const auto received = CMemorySerializer::deepCopy(pack, gameState().get());
	const auto * receivedTown = dynamic_cast<const CGTownInstance *>(received->newObject.get());
	ASSERT_NE(receivedTown, nullptr);
	EXPECT_EQ(receivedTown->valOfBonuses(BonusType::BATTLE_CAN_FLEE), town->valOfBonuses(BonusType::BATTLE_CAN_FLEE));
}
