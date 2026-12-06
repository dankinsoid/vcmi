/*
 * PlayerJoinTest.cpp, part of VCMI engine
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

#include "../../lib/CPlayerState.h"
#include "../../lib/GameLibrary.h"
#include "../../lib/bonuses/BonusSelector.h"
#include "../../lib/callback/NewPlayerOptions.h"
#include "../../lib/entities/hero/CHeroClass.h"
#include "../../lib/gameState/TavernHeroesPool.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "../../lib/mapObjects/CGTownInstance.h"
#include "../../lib/networkPacks/PacksForClient.h"

namespace
{
const PlayerColor HUMAN = PlayerColor(0);
const PlayerColor AI = PlayerColor(1);
const PlayerColor FREE = PlayerColor(2);
const int3 HUMAN_HERO_POS(5, 5, 0);
const int3 AI_HERO_POS(30, 5, 0);
const int3 TOWN_POS(20, 20, 0);
const int3 SECOND_TOWN_POS(10, 28, 0);
}

class PlayerJoinTest : public TinyMapGameTest
{
protected:
	const Services * gameServices() override { return LIBRARY; }

	void configurePlayer(PlayerSettings & settings) const override
	{
		if(settings.color == AI)
			settings.connectedPlayerIDs.clear();
	}

	void startGame()
	{
		TinyH3M::TinyH3MBuilder builder(EMapFormat::SOD);
		builder.size(36, false)
			.playerActive(HUMAN)
			.hero(HUMAN_HERO_POS, HeroTypeID(0), HUMAN)
			.playerActive(AI)
			.hero(AI_HERO_POS, HeroTypeID(1), AI)
			.town(TOWN_POS, FactionID::NECROPOLIS, PlayerColor::NEUTRAL)
			.town(SECOND_TOWN_POS, FactionID::TOWER, PlayerColor::NEUTRAL);
		setRandomSeed(4321);
		startWithMap(std::move(builder));
		server = std::make_unique<GameHandlerTestServer>(gameState(), HUMAN);
		gameHandler = std::make_unique<CGameHandler>(*server, gameState());
		gameState()->getMap().grailPos = int3(0, 35, 0);

		// the second state receives the packs through serialization, as a client does
		server->clientState = std::make_shared<CGameState>();
		server->clientState->preInit(LIBRARY);
		server->clientState->loadFromMemory(gameState()->saveToMemory(), nullptr);
	}

	const CGTownInstance * townAt(const int3 & position) const
	{
		for(const auto & townID : gameState()->getMap().getAllTowns())
			if(gameState()->getTown(townID)->anchorPos() == position)
				return gameState()->getTown(townID);
		return nullptr;
	}

	NewPlayerOptions options(const int3 & townPosition) const
	{
		NewPlayerOptions result;
		result.town = townAt(townPosition)->id;
		return result;
	}

	std::string errorOf(PlayerColor player, const NewPlayerOptions & request)
	{
		try
		{
			gameHandler->addPlayer(player, request);
		}
		catch(const std::runtime_error & e)
		{
			return e.what();
		}
		return "no error";
	}

	void eliminateAi()
	{
		auto * hero = findHeroByOwner(AI);
		ASSERT_NE(hero, nullptr);
		// a third player keeps the human from winning when the AI is out
		gameHandler->addPlayer(FREE, options(SECOND_TOWN_POS));
		gameHandler->removeObject(hero, HUMAN);
		ASSERT_EQ(gameState()->getPlayerStatus(AI), EPlayerStatus::LOSER);
	}

	TResources aiStartingResources() const
	{
		const JsonNode config = CGameState::loadDifficultyConfig();
		PlayerState reference(gameState().get());
		reference.color = FREE;
		gameState()->initPlayerDifficulty(reference, config);
		return reference.resources;
	}

	std::unique_ptr<GameHandlerTestServer> server;
	std::unique_ptr<CGameHandler> gameHandler;
};

TEST_F(PlayerJoinTest, freeColourJoinsWithTheTownAndANativeHero)
{
	startGame();
	const auto * town = townAt(TOWN_POS);

	const auto * hero = gameHandler->addPlayer(FREE, options(TOWN_POS));

	const PlayerState * state = gameState()->getPlayerState(FREE);
	EXPECT_EQ(state->status, EPlayerStatus::INGAME);
	EXPECT_FALSE(state->human);
	EXPECT_NE(state->team, gameState()->getPlayerState(HUMAN)->team);
	EXPECT_NE(state->team, gameState()->getPlayerState(AI)->team);
	EXPECT_EQ(gameState()->teams.at(state->team).players, std::set<PlayerColor>{FREE});
	EXPECT_EQ(gameState()->getPlayerRelations(FREE, HUMAN), PlayerRelations::ENEMIES);
	EXPECT_EQ(state->resources, aiStartingResources());

	const PlayerSettings & settings = gameState()->getStartInfo()->getIthPlayersSettings(FREE);
	EXPECT_TRUE(settings.isControlledByAI());
	EXPECT_TRUE(settings.compOnly);
	EXPECT_EQ(settings.castle, FactionID::NECROPOLIS);
	EXPECT_FALSE(gameState()->getInitialStartInfo()->playerInfos.count(FREE)) << "a restart replays the original game";
	const PlayerInfo & mapPlayer = gameState()->getMap().players.at(FREE.getNum());
	EXPECT_TRUE(mapPlayer.canComputerPlay);
	EXPECT_FALSE(mapPlayer.canHumanPlay);
	EXPECT_EQ(mapPlayer.team, state->team);
	EXPECT_EQ(server->addedAiPlayers, std::vector<PlayerColor>{FREE});

	EXPECT_EQ(town->getOwner(), FREE);
	EXPECT_TRUE(gameState()->isVisibleFor(TOWN_POS, FREE));
	EXPECT_FALSE(gameState()->isVisibleFor(TOWN_POS, HUMAN));
	ASSERT_NE(hero, nullptr);
	EXPECT_EQ(hero->getOwner(), FREE);
	EXPECT_EQ(hero->getVisitedTown(), town);
	EXPECT_EQ(hero->getHeroClass()->faction, FactionID::NECROPOLIS);
	EXPECT_GT(hero->stacksCount(), 1) << "a tavern hero of a new week comes with a full army";
	EXPECT_EQ(state->resources, aiStartingResources()) << "the hero is free";
	EXPECT_EQ(gameState()->heroesPool->getHeroesFor(FREE).size(), 2u) << "the tavern refills its slot";
}

TEST_F(PlayerJoinTest, clientsApplyTheSameChanges)
{
	startGame();

	const auto * hero = gameHandler->addPlayer(FREE, options(TOWN_POS));

	const auto & client = *server->clientState;
	const PlayerState * serverState = gameState()->getPlayerState(FREE);
	const PlayerState * clientState = client.getPlayerState(FREE);
	ASSERT_NE(clientState, nullptr);
	EXPECT_EQ(clientState->status, EPlayerStatus::INGAME);
	EXPECT_EQ(clientState->team, serverState->team);
	EXPECT_EQ(clientState->resources, serverState->resources);
	EXPECT_EQ(clientState->getExportedBonusList().size(), serverState->getExportedBonusList().size());
	EXPECT_EQ(client.getStartInfo()->playerInfos.at(FREE).castle, FactionID::NECROPOLIS);
	EXPECT_TRUE(client.getMap().players.at(FREE.getNum()).canComputerPlay);
	EXPECT_EQ(client.getTown(townAt(TOWN_POS)->id)->getOwner(), FREE);
	ASSERT_NE(client.getHero(hero->id), nullptr);
	EXPECT_EQ(client.getHero(hero->id)->getOwner(), FREE);

	const auto & serverFog = gameState()->teams.at(serverState->team).fogOfWarMap;
	const auto & clientFog = client.teams.at(clientState->team).fogOfWarMap;
	for(int x = 0; x < 36; ++x)
		for(int y = 0; y < 36; ++y)
			ASSERT_EQ(clientFog[int3(x, y, 0)], serverFog[int3(x, y, 0)]) << int3(x, y, 0).toString();
}

TEST_F(PlayerJoinTest, eliminatedAiReturnsWithFreshStateAndItsExploredMap)
{
	startGame();
	const PlayerState * before = gameState()->getPlayerState(AI);
	const TeamID oldTeam = before->team;
	grantResources(AI, EGameResID::GOLD, 5000);
	gameState()->players.at(AI).visitedObjects.insert(townAt(TOWN_POS)->id);
	ASSERT_TRUE(gameState()->isVisibleFor(AI_HERO_POS, AI));
	eliminateAi();

	const auto * hero = gameHandler->addPlayer(AI, options(TOWN_POS));

	const PlayerState * state = gameState()->getPlayerState(AI);
	EXPECT_EQ(state, before) << "clients and AI keep pointers to the player state";
	EXPECT_EQ(state->status, EPlayerStatus::INGAME);
	EXPECT_EQ(state->resources, aiStartingResources());
	EXPECT_TRUE(state->visitedObjects.empty());
	EXPECT_EQ(state->team, oldTeam) << "a player alone in its team keeps it";
	EXPECT_TRUE(gameState()->isVisibleFor(AI_HERO_POS, AI)) << "and the map it explored";
	EXPECT_EQ(townAt(TOWN_POS)->getOwner(), AI);
	ASSERT_NE(hero, nullptr);
	EXPECT_EQ(hero->getOwner(), AI);
	EXPECT_EQ(gameState()->getStartInfo()->getIthPlayersSettings(AI).castle, FactionID::NECROPOLIS);
	EXPECT_EQ(gameState()->getPlayerStatus(HUMAN), EPlayerStatus::INGAME);

	EXPECT_EQ(server->clientState->getPlayerState(AI)->status, EPlayerStatus::INGAME);
	EXPECT_EQ(server->clientState->getPlayerState(AI)->resources, state->resources);
}

TEST_F(PlayerJoinTest, playerJoinsTheTeamOfAnotherPlayer)
{
	startGame();

	gameHandler->addPlayer(FREE, [&]{ auto o = options(TOWN_POS); o.team = HUMAN; return o; }());

	EXPECT_EQ(gameState()->getPlayerState(FREE)->team, gameState()->getPlayerState(HUMAN)->team);
	EXPECT_EQ(gameState()->getPlayerRelations(FREE, HUMAN), PlayerRelations::ALLIES);
	EXPECT_TRUE(gameState()->isVisibleFor(TOWN_POS, HUMAN)) << "allies share their view";
	EXPECT_TRUE(gameState()->isVisibleFor(HUMAN_HERO_POS, FREE));
}

TEST_F(PlayerJoinTest, revivedPlayerThatJoinsAnotherTeamLeavesItsEmptyTeam)
{
	startGame();
	const TeamID oldTeam = gameState()->getPlayerState(AI)->team;
	eliminateAi();

	gameHandler->addPlayer(AI, [&]{ auto o = options(TOWN_POS); o.team = FREE; return o; }());

	EXPECT_EQ(gameState()->getPlayerState(AI)->team, gameState()->getPlayerState(FREE)->team);
	EXPECT_FALSE(gameState()->teams.count(oldTeam));
	EXPECT_FALSE(server->clientState->teams.count(oldTeam));
	EXPECT_EQ(gameState()->teams.at(gameState()->getPlayerState(FREE)->team).players, (std::set<PlayerColor>{AI, FREE}));
}

TEST_F(PlayerJoinTest, optionsChooseTheFactionAndLeaveTheHeroOut)
{
	startGame();

	auto request = options(TOWN_POS);
	request.faction = FactionID::CASTLE;
	request.hero = false;
	EXPECT_EQ(gameHandler->addPlayer(FREE, request), nullptr);

	EXPECT_TRUE(gameState()->getPlayerState(FREE)->getHeroes().empty());
	EXPECT_EQ(gameState()->getStartInfo()->getIthPlayersSettings(FREE).castle, FactionID::CASTLE);
	const auto tavern = gameState()->heroesPool->getHeroesFor(FREE);
	ASSERT_FALSE(tavern.empty());
	EXPECT_EQ(tavern.front()->getHeroClass()->faction, FactionID::CASTLE) << "the first slot offers a native hero";
}

TEST_F(PlayerJoinTest, invalidRequestsChangeNothing)
{
	startGame();
	const auto withTeam = [&](PlayerColor team){ auto o = options(TOWN_POS); o.team = team; return o; };
	const auto withFaction = [&](FactionID faction){ auto o = options(TOWN_POS); o.faction = faction; return o; };

	EXPECT_THAT(errorOf(PlayerColor(8), options(TOWN_POS)), ::testing::HasSubstr("is not a player colour"));
	EXPECT_THAT(errorOf(PlayerColor::NEUTRAL, options(TOWN_POS)), ::testing::HasSubstr("is not a player colour"));
	EXPECT_THAT(errorOf(AI, options(TOWN_POS)), ::testing::HasSubstr("is still in the game"));
	EXPECT_THAT(errorOf(FREE, NewPlayerOptions{}), ::testing::HasSubstr("is not a town"));
	EXPECT_THAT(errorOf(FREE, withTeam(FREE)), ::testing::HasSubstr("is not the team of another player in the game"));
	EXPECT_THAT(errorOf(FREE, withTeam(PlayerColor(5))), ::testing::HasSubstr("is not the team of another player in the game"));
	EXPECT_THAT(errorOf(FREE, withFaction(FactionID(9))), ::testing::HasSubstr("has no town"));

	gameHandler->setOwner(townAt(SECOND_TOWN_POS), HUMAN);
	EXPECT_THAT(errorOf(FREE, options(SECOND_TOWN_POS)), ::testing::HasSubstr("is not neutral"));

	EXPECT_FALSE(gameState()->tryGetPlayerState(FREE));
	EXPECT_TRUE(server->addedAiPlayers.empty());
}

TEST_F(PlayerJoinTest, eliminatedHumanColourIsRejected)
{
	startGame();
	gameHandler->addPlayer(FREE, options(SECOND_TOWN_POS));
	gameHandler->removeObject(findHeroByOwner(HUMAN), AI);
	ASSERT_EQ(gameState()->getPlayerStatus(HUMAN), EPlayerStatus::LOSER);

	EXPECT_THAT(errorOf(HUMAN, options(TOWN_POS)), ::testing::HasSubstr("was played by a human"));
	EXPECT_EQ(gameState()->getPlayerStatus(HUMAN), EPlayerStatus::LOSER);
}

TEST_F(PlayerJoinTest, savedGameKeepsTheNewPlayer)
{
	startGame();
	const auto * hero = gameHandler->addPlayer(FREE, options(TOWN_POS));
	const TeamID team = gameState()->getPlayerState(FREE)->team;

	auto loaded = std::make_shared<CGameState>();
	loaded->preInit(LIBRARY);
	loaded->loadFromMemory(gameState()->saveToMemory(), nullptr);

	const PlayerState * state = loaded->getPlayerState(FREE);
	ASSERT_NE(state, nullptr);
	EXPECT_EQ(state->status, EPlayerStatus::INGAME);
	EXPECT_EQ(state->team, team);
	EXPECT_TRUE(vstd::contains(state->getParentNodes(), &loaded->teams.at(team))) << "the bonus tree is rebuilt";
	EXPECT_TRUE(loaded->getStartInfo()->playerInfos.at(FREE).compOnly);
	EXPECT_TRUE(loaded->getMap().players.at(FREE.getNum()).canComputerPlay);
	EXPECT_EQ(loaded->getHero(hero->id)->getOwner(), FREE);
	EXPECT_EQ(loaded->getTown(townAt(TOWN_POS)->id)->getOwner(), FREE);
}
