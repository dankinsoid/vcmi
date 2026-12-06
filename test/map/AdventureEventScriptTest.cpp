/*
 * AdventureEventScriptTest.cpp, part of VCMI engine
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

#include "../../server/activities/ActivityProcessor.h"

#include "../../lib/CPlayerState.h"
#include "../../lib/GameLibrary.h"
#include "../../lib/mapObjects/CGResource.h"
#include "../../lib/modding/ModManager.h"
#include "../../lib/modding/ModScope.h"
#include "../../lib/modding/ModSnapshot.h"
#include "../../lib/scripting/ScriptService.h"

namespace
{
const PlayerColor PLAYER = PlayerColor(0);

/// The map script writes the variable names the mod scripts use, to show that each script sees its own.
constexpr auto MAP_SCRIPT = R"lua(
local Map = {}

function Map:onGameStart(game, server)
	server:setMapVariable("shared", "map")
	server:setMapVariable("events", {"map"})
end

return Map
)lua";

/// Library with test mods `test-adventure` (its script patched by submod `tuning`) and `test-adventure-other`
std::unique_ptr<const GameLibrary> loadAdventureLibrary()
{
	JsonNode required;
	required["test-adventure"]["submods"].Vector().emplace_back("tuning");
	required["test-adventure-other"].Struct();

	ModManager mods(JsonNode(), true);
	auto library = std::make_unique<GameLibrary>();
	library->initializeFilesystem(mods.createSnapshot(required, false));
	library->initializeLibrary();
	return library;
}
}

class AdventureEventScriptTest : public TinyMapGameTest
{
public:
	static void SetUpTestSuite()
	{
		testPresetLibrary = setGameLibrary(loadAdventureLibrary());
	}

	static void TearDownTestSuite()
	{
		setGameLibrary(std::move(testPresetLibrary));
	}

protected:
	const Services * gameServices() override { return LIBRARY; }

	void startGame(TinyH3M::TinyH3MBuilder builder)
	{
		startWithMap(std::move(builder));
		server = std::make_unique<GameHandlerTestServer>(gameState(), PLAYER);
		gameHandler = std::make_unique<CGameHandler>(*server, gameState());
	}

	static TinyH3M::TinyH3MBuilder baseMap()
	{
		TinyH3M::TinyH3MBuilder builder(EMapFormat::SOD);
		builder
			.size(36, false)
			.playerActive(PLAYER)
			.hero({5, 5, 0}, HeroTypeID(0), PLAYER)
			.withScript(MAP_SCRIPT);
		return builder;
	}

	const JsonNode & variable(const std::string & scope, const std::string & name) const
	{
		return gameState()->getMap().getScriptVariables().get(scope, name);
	}

	std::vector<std::string> events(const std::string & scope) const
	{
		std::vector<std::string> result;
		for(const auto & entry : variable(scope, "events").Vector())
			result.push_back(entry.String());
		return result;
	}

	int gold() const { return gameState()->players.at(PLAYER).resources[GameResID::GOLD]; }

	std::unique_ptr<GameHandlerTestServer> server;
	std::unique_ptr<CGameHandler> gameHandler;

private:
	static std::unique_ptr<const GameLibrary> testPresetLibrary;
};

std::unique_ptr<const GameLibrary> AdventureEventScriptTest::testPresetLibrary;

TEST_F(AdventureEventScriptTest, declarationKeepsValidScriptsWithPatchedParameters)
{
	std::vector<std::string> identifiers;
	for(const auto * script : LIBRARY->scriptTypes()->getAdventureEventScripts())
		identifiers.push_back(script->scriptId);

	EXPECT_EQ(identifiers, (std::vector<std::string>{"test-adventure-other:logger", "test-adventure:logger"}))
		<< "scripts run in identifier order; a script whose parameters fail its schema is not loaded";

	const auto * patched = LIBRARY->scriptTypes()->getAdventureEventScripts().back();
	EXPECT_EQ(patched->parameters["label"].String(), "first");
	EXPECT_EQ(patched->parameters["step"].Integer(), 10) << "the submod patch replaces the declared value";
}

TEST_F(AdventureEventScriptTest, hooksRunForEveryModScriptAfterTheMapScript)
{
	startGame(baseMap());

	gameHandler->start(false);
	gameHandler->onNewTurn();

	EXPECT_EQ(events(ModScope::scopeMap()), (std::vector<std::string>{"map"}));
	EXPECT_EQ(events("test-adventure"), (std::vector<std::string>{"gameStart", "day1", "day2"}));
	EXPECT_EQ(events("test-adventure-other"), (std::vector<std::string>{"gameStart", "day1", "day2"}));
}

TEST_F(AdventureEventScriptTest, variablesBelongToTheScriptThatSetsThem)
{
	startGame(baseMap());

	gameHandler->start(false);

	EXPECT_EQ(variable(ModScope::scopeMap(), "shared").String(), "map");
	EXPECT_EQ(variable("test-adventure", "shared").String(), "first");
	EXPECT_EQ(variable("test-adventure-other", "shared").String(), "other");
}

TEST_F(AdventureEventScriptTest, parametersArriveAsSelf)
{
	startGame(baseMap());

	for(int day = 1; day <= 3; ++day)
		gameHandler->onNewTurn();

	EXPECT_EQ(variable("test-adventure", "total").Integer(), 30) << "step patched by the submod";
	EXPECT_EQ(variable("test-adventure-other", "total").Integer(), 6) << "step as declared";
}

TEST_F(AdventureEventScriptTest, visitHookOfAModMayAskTheVisitingPlayer)
{
	auto builder = baseMap();
	builder.resource({6, 5, 0}, GameResID(GameResID::WOOD), 5);
	startGame(std::move(builder));

	auto * hero = findHeroByOwner(PLAYER);
	auto * resource = findFirst<CGResource>();
	ASSERT_NE(hero, nullptr);
	ASSERT_NE(resource, nullptr);
	const int baseGold = gold();

	gameHandler->objectVisited(resource, hero);

	auto dialog = gameHandler->activities->topActivity(PLAYER);
	ASSERT_NE(dialog, nullptr);
	ASSERT_EQ(dialog->getType(), ActivityType::ScriptDialog);
	EXPECT_EQ(events("test-adventure-other"), (std::vector<std::string>{"visit"})) << "the earlier script ran without asking";

	ASSERT_EQ(gameHandler->activities->submitReply(dialog->getActiveQuestionID(), PLAYER, 1), ReplyOutcome::Accepted);

	EXPECT_EQ(gold(), baseGold + 100);
	EXPECT_EQ(events("test-adventure"), (std::vector<std::string>{"visit"}));
	EXPECT_EQ(gameHandler->activities->topActivity(PLAYER), nullptr);
}
