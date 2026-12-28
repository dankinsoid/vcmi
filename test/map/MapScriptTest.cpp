/*
 * MapScriptTest.cpp, part of VCMI engine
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
#include "../mock/mock_IGameEventCallback.h"

#include "../../server/activities/ActivityProcessor.h"

#include "../../lib/CPlayerState.h"
#include "../../lib/GameLibrary.h"
#include "../../lib/mapObjects/CGCreature.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "../../lib/mapObjects/CGPandoraBox.h"
#include "../../lib/mapObjects/CGResource.h"
#include "../../lib/mapObjects/CGDwelling.h"
#include "../../lib/modding/ModScope.h"
#include "../../lib/mapObjects/CGTownInstance.h"
#include "../../lib/mapObjects/Quest.h"
#include "../../lib/mapObjects/army/CStackInstance.h"
#include "../../lib/mapObjects/CRewardableObject.h"
#include "../../lib/mapObjects/ObjectTemplate.h"
#include "../../lib/mapObjects/ObstacleSetHandler.h"
#include "../../lib/modding/IdentifierStorage.h"
#include "../../lib/mapObjectConstructors/AObjectTypeHandler.h"
#include "../../lib/mapObjectConstructors/CObjectClassesHandler.h"
#include "../../lib/networkPacks/PacksForClient.h"
#include "../../lib/networkPacks/StackLocation.h"

#include <vcmi/scripting/MapEventDispatcher.h>
#include <vcmi/scripting/Service.h>

namespace
{
const PlayerColor PLAYER = PlayerColor(0);

/// A map script whose init binds the handler `onVisit` to every Pandora's Box on the map,
/// discovering them by iterating the map objects and matching their instance-name prefix.
constexpr auto ATTACH_SCRIPT = R"lua(
local Map = {}

function Map:init(setup)
	for _, object in ipairs(setup:objects()) do
		if object:getInstanceName():sub(1, 10) == "pandoraBox" then
			setup:attachEventScript("onVisit", object:getInstanceName())
		end
	end
end

function Map:onVisit(game, server, object, hero)
end

return Map
)lua";

/// init that attaches to a name that does not exist - attachEventScript throws, init fails, but the
/// game must still load and no handler is bound.
constexpr auto BAD_NAME_SCRIPT = R"lua(
local Map = {}
function Map:init(setup)
	setup:attachEventScript("onVisit", "doesNotExist")
end
return Map
)lua";

/// Handler that pauses on a yes/no question: the branch grants gold (100 on yes, 5 on no), and a
/// sibling statement after the question grants 1 gem. The gem grant proves the sibling runs only
/// after the player answers - i.e. the blocking action really paused the coroutine.
constexpr auto QUESTION_SCRIPT = R"lua(
local Map = {}

function Map:init(setup)
	for _, object in ipairs(setup:objects()) do
		if object:getInstanceName():sub(1, 10) == "pandoraBox" then
			setup:attachEventScript("onVisit", object:getInstanceName())
		end
	end
end

function Map:onVisit(game, server, object, hero)
	local player = hero:getOwner()
	server:showQuestion{
		text = {append = {"question"}},
		mode = 1,
		components = {},
		onYes = function() server:giveResource(player, LIBRARY:getResourceByName("gold"), 100) end,
		onNo  = function() server:giveResource(player, LIBRARY:getResourceByName("gold"), 5) end,
	}
	server:giveResource(player, LIBRARY:getResourceByName("gems"), 1) -- sibling after the question; must run only after the answer
end

return Map
)lua";

/// Handler that fights the visited pandora: startBattle replaces the box's garrison with 10 pikemen and
/// pauses; the post-combat resource grant must wait until the battle resolves.
constexpr auto COMBAT_SCRIPT = R"lua(
local Map = {}

function Map:init(setup)
	for _, object in ipairs(setup:objects()) do
		if object:getInstanceName():sub(1, 10) == "pandoraBox" then
			setup:attachEventScript("onVisit", object:getInstanceName())
		end
	end
end

function Map:onVisit(game, server, object, hero)
	local player = hero:getOwner()
	server:startBattle(hero, {
		{10, "core:pikeman"}, {0, ""}, {0, ""}, {0, ""}, {0, ""}, {0, ""}, {0, ""}
	})
	server:giveResource(player, LIBRARY:getResourceByName("gold"), 777) -- post-combat; must not run until the battle resolves
end

return Map
)lua";

/// questEvents handler for a HOTA_SCRIPTED seer hut. Mirrors what the registerQuest helper (added to
/// the converter's helpersPrelude) does, but calls the primitives directly so the test doesn't depend
/// on the converter's generated text: first visit shows the proposal and marks/logs the quest, a
/// repeat visit shows progression instead.
constexpr auto SEER_HUT_QUEST_SCRIPT = R"lua(
local Map = {}

function Map:questEvents_7(game, server, object, hero)
	local player = hero:getOwner()
	if game:wasQuestProposed(object, player) then
		server:showMessage(player, {append = {"progression"}}, {})
	else
		server:markQuestProposed(object, player)
		server:addToQuestLog(object, player)
		server:showMessage(player, {append = {"proposal"}}, {})
	end
end

return Map
)lua";

/// questEvents handler that sets the hint of the quest together with an icon.
constexpr auto SEER_HUT_HINT_SCRIPT = R"lua(
local Map = {}

function Map:questEvents_7(game, server, object, hero)
	server:setQuestHint(object, {append = {"hint"}}, {{type = ENUM.ComponentType.artifact, subType = 7}})
end

return Map
)lua";

/// questEvents handler that immediately finishes the quest.
constexpr auto SEER_HUT_FINISH_SCRIPT = R"lua(
local Map = {}

function Map:questEvents_7(game, server, object, hero)
	server:finishQuestOrRemoveObject(object)
end

return Map
)lua";

/// Object-identity predicates. Each handler is fired with the object of interest as `object`, so the
/// object's own instance name feeds the predicate - exercising getObjectByName resolution end to end.
/// Grants 100 gold on the true branch, 5 on the false branch (gems for the difficulty check).
constexpr auto PREDICATE_SCRIPT = R"lua(
local Map = {}

function Map:checkOwnsTown(game, server, object, hero)
	local player = hero:getOwner()
	local town = game:getObjectByName(object:getInstanceName())
	local owns = town ~= nil and town:getOwner() == player
	server:giveResource(player, LIBRARY:getResourceByName("gold"), owns and 100 or 5)
end

function Map:checkDefeatedMonster(game, server, object, hero)
	local player = hero:getOwner()
	local killed = game:playerDestroyedObject(player, object)
	server:giveResource(player, LIBRARY:getResourceByName("gold"), killed and 100 or 5)
end

return Map
)lua";

/// Spell/movement-point grants in each of the three modes. Fired with the hero as `object`.
constexpr auto GRANT_POINTS_SCRIPT = R"lua(
local Map = {}

function Map:grantPoints(game, server, object, hero)
	server:grantSpellPoints(hero, 5, 0)      -- add
	server:grantSpellPoints(hero, 3, 2)      -- set
	server:grantMovementPoints(hero, 100, 0) -- add
end

return Map
)lua";

/// Message components as written by the HotA converter, plus one with an invalid spell that must be rejected.
constexpr auto COMPONENTS_SCRIPT = R"lua(
local Map = {}

function Map:validComponents(game, server, object, hero)
	server:showMessage(hero:getOwner(), {append = {"valid"}}, {
		{type = ENUM.ComponentType.resource, subType = 6, value = -200},
		{type = ENUM.ComponentType.spellScroll, subType = 9},
		{type = ENUM.ComponentType.building, subType = 9, faction = 0},
	})
end

function Map:invalidComponent(game, server, object, hero)
	server:showMessage(hero:getOwner(), {append = {"invalid"}}, {{type = ENUM.ComponentType.spell, subType = -1}})
end

return Map
)lua";

/// Grants 5 angels from an object visit and from a town event. The gold granted after them shows
/// whether the script paused on a garrison window.
constexpr auto GRANT_CREATURES_SCRIPT = R"lua(
local Map = {}

function Map:onVisit(game, server, object, hero)
	server:grantCreatures(hero, LIBRARY:getCreatureByName("core:angel"), 5)
	server:giveResource(hero:getOwner(), LIBRARY:getResourceByName("gold"), 777)
end

function Map:questEvents_7(game, server, object, hero)
	server:grantCreatures(hero, LIBRARY:getCreatureByName("core:angel"), 5)
	server:giveResource(hero:getOwner(), LIBRARY:getResourceByName("gold"), 777)
end

function Map:townEvent(game, server, town)
	local hero = town:getVisitingHero() or town:getGarrisonHero()
	if hero then server:grantCreatures(hero, LIBRARY:getCreatureByName("core:angel"), 5) end
	server:giveResource(town:getOwner(), LIBRARY:getResourceByName("gold"), 777)
end

return Map
)lua";

/// Seven different creatures, so that no new creature fits into the army.
const std::vector<std::pair<CreatureID, uint16_t>> FULL_ARMY = {
	{CreatureID(0), 1}, {CreatureID(2), 1}, {CreatureID(4), 1}, {CreatureID(6), 1},
	{CreatureID(8), 1}, {CreatureID(10), 1}, {CreatureID(14), 1}
};

/// townEvents handler that grows the tier-0 hire pool of the town it runs on.
constexpr auto HIRE_SCRIPT = R"lua(
local Map = {}

function Map:hire(game, server, town)
	server:grantCreaturesToHire(town, 0, 7)
end

return Map
)lua";
}

class MapScriptTest : public TinyMapGameTest
{
public:
	/// Minimal playable map every test starts from: one active player with a hero, plus the script.
	/// Tests add the object under test on top.
	static TinyH3M::TinyH3MBuilder baseMap(EMapFormat format, const std::string & script)
	{
		TinyH3M::TinyH3MBuilder builder(format);
		builder
			.size(36, false)
			.playerActive(PLAYER)
			.hero({5, 5, 0}, HeroTypeID(0), PLAYER)
			.withScript(script);
		return builder;
	}

	int gold() const { return gameState()->players.at(PLAYER).resources[GameResID::GOLD]; }
	int gems() const { return gameState()->players.at(PLAYER).resources[GameResID::GEMS]; }

protected:
	void onMapStarted() override { gameEventCallback->setGameInfoCallback(gameState().get()); }

	std::shared_ptr<GameEventCallbackMock> gameEventCallback = std::make_shared<GameEventCallbackMock>(this);
};

TEST_F(MapScriptTest, initBindsHandlerToPandoraByInstanceName)
{
	auto builder = baseMap(EMapFormat::SOD, ATTACH_SCRIPT);
	builder.pandora({10, 10, 0});

	startWithMap(builder);

	CGPandoraBox * pandora = findFirst<CGPandoraBox>();
	ASSERT_NE(pandora, nullptr) << "the built map has no Pandora's Box";
	EXPECT_EQ(pandora->heroVisitScriptHandler, "onVisit")
		<< "init should have bound onVisit to the pandora via attachEventScript";
}

TEST_F(MapScriptTest, attachToUnknownObjectLeavesGameLoadable)
{
	auto builder = baseMap(EMapFormat::SOD, BAD_NAME_SCRIPT);
	builder.pandora({10, 10, 0});

	startWithMap(builder);

	CGPandoraBox * pandora = findFirst<CGPandoraBox>();
	ASSERT_NE(pandora, nullptr);
	EXPECT_TRUE(pandora->heroVisitScriptHandler.empty())
		<< "a failed attach must not bind any handler";
}

TEST_F(MapScriptTest, showQuestionPausesUntilAnswered)
{
	auto builder = baseMap(EMapFormat::SOD, QUESTION_SCRIPT);
	builder.pandora({10, 10, 0});

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	ASSERT_NE(dispatcher, nullptr);
	CGPandoraBox * pandora = findFirst<CGPandoraBox>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(pandora, nullptr);
	ASSERT_NE(hero, nullptr);

	const int baseGold = gold();
	const int baseGems = gems();

	// Firing the handler must pause on the question: a dialog is shown and nothing after it has run.
	auto handle = dispatcher->onObjectVisit(*gameEventCallback, "onVisit", pandora, hero);
	ASSERT_TRUE(handle.has_value()) << "the handler must pause on showQuestion";
	EXPECT_EQ(gameEventCallback->blockingDialogs.size(), 1u) << "the question dialog must be shown";
	EXPECT_EQ(gold(), baseGold) << "no branch may run before the answer";
	EXPECT_EQ(gems(), baseGems) << "the sibling after showQuestion must not run before the answer";

	// Answering yes runs the onYes branch and then the sibling statement, in that order.
	bool finished = dispatcher->resumeCoroutine(*gameEventCallback, *handle, 1);
	EXPECT_TRUE(finished) << "the coroutine finishes once the reward is granted";
	EXPECT_EQ(gold(), baseGold + 100) << "onYes must grant 100 gold";
	EXPECT_EQ(gems(), baseGems + 1) << "the sibling after showQuestion must run after the answer";
}

TEST_F(MapScriptTest, startBattleReplacesGarrisonAndPauses)
{
	auto builder = baseMap(EMapFormat::SOD, COMBAT_SCRIPT);
	builder.pandora({10, 10, 0});

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGPandoraBox * pandora = findFirst<CGPandoraBox>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(pandora, nullptr);
	ASSERT_NE(hero, nullptr);
	ASSERT_EQ(pandora->stacksCount(), 0) << "the built pandora starts with no army";

	const int baseGold = gold();

	auto handle = dispatcher->onObjectVisit(*gameEventCallback, "onVisit", pandora, hero);
	ASSERT_TRUE(handle.has_value()) << "startBattle must pause the script";

	// The event army replaced the (empty) garrison, and the post-combat grant has not run yet.
	ASSERT_EQ(pandora->stacksCount(), 1) << "the event army must be placed into the pandora";
	ASSERT_NE(pandora->getCreature(SlotID(0)), nullptr);
	EXPECT_EQ(pandora->getCreature(SlotID(0))->getJsonKey(), "core:pikeman") << "the event creature must be placed";
	EXPECT_EQ(pandora->getStackCount(SlotID(0)), 10);
	EXPECT_EQ(gold(), baseGold) << "the post-combat grant must wait for the battle to resolve";
}

TEST_F(MapScriptTest, seerHutScriptedQuestTracksProposalThenProgression)
{
	auto builder = baseMap(EMapFormat::HOTA, SEER_HUT_QUEST_SCRIPT);
	builder.seerHut({10, 10, 0}, TinyH3M::TinyH3MBuilder::missionScripted(7));

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	SeerHut * hut = findFirst<SeerHut>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(hut, nullptr);
	ASSERT_NE(hero, nullptr);
	ASSERT_NE(hut->getActiveQuest(), nullptr) << "the built quest must classify as HOTA_SCRIPTED";
	EXPECT_EQ(hut->getActiveQuest()->missionKind, EQuestMission::HOTA_SCRIPTED);
	EXPECT_FALSE(hut->getActiveQuest()->isKnownTo(PLAYER));

	// First visit: not yet proposed -> proposal branch, marks the quest known and logs it.
	auto handle = dispatcher->onObjectVisit(*gameEventCallback, "questEvents_7", hut, hero);
	EXPECT_FALSE(handle.has_value()) << "this handler never blocks";
	EXPECT_TRUE(hut->getActiveQuest()->isKnownTo(PLAYER)) << "markQuestProposed must record the visit";
	EXPECT_EQ(gameState()->players.at(PLAYER).quests.size(), 1u) << "addToQuestLog must add exactly one entry";
	ASSERT_EQ(gameEventCallback->infoWindows.size(), 1u);

	// Repeat visit: already proposed -> progression branch, no duplicate log entry.
	dispatcher->onObjectVisit(*gameEventCallback, "questEvents_7", hut, hero);
	EXPECT_EQ(gameState()->players.at(PLAYER).quests.size(), 1u) << "a repeat visit must not add a duplicate quest log entry";
	ASSERT_EQ(gameEventCallback->infoWindows.size(), 2u);
}

TEST_F(MapScriptTest, finishQuestOrRemoveObjectEmptiesSeerHutWithoutRemovingIt)
{
	auto builder = baseMap(EMapFormat::HOTA, SEER_HUT_FINISH_SCRIPT);
	builder.seerHut({10, 10, 0}, TinyH3M::TinyH3MBuilder::missionScripted(7));

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	SeerHut * hut = findFirst<SeerHut>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(hut, nullptr);
	ASSERT_NE(hero, nullptr);
	ASSERT_NE(hut->getActiveQuest(), nullptr);

	dispatcher->onObjectVisit(*gameEventCallback, "questEvents_7", hut, hero);

	EXPECT_EQ(hut->getActiveQuest(), nullptr) << "finishQuestOrRemoveObject must empty a seer hut's quest, not remove the hut";
	EXPECT_EQ(findFirst<SeerHut>(), hut) << "the seer hut object itself must remain on the map";
}

TEST_F(MapScriptTest, playerOwnsTownResolvesObjectByName)
{
	auto builder = baseMap(EMapFormat::SOD, PREDICATE_SCRIPT);
	builder.randomTown({10, 10, 0}, PLAYER);

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGTownInstance * town = findFirst<CGTownInstance>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(town, nullptr) << "the built map has no town";
	ASSERT_NE(hero, nullptr);
	ASSERT_EQ(town->getOwner(), PLAYER);

	const int baseGold = gold();
	dispatcher->onObjectVisit(*gameEventCallback, "checkOwnsTown", town, hero);
	EXPECT_EQ(gold(), baseGold + 100) << "playerOwnsTown must resolve the town by name and see PLAYER owns it";
}

TEST_F(MapScriptTest, playerDefeatedMonsterReadsDestroyedObjects)
{
	auto builder = baseMap(EMapFormat::SOD, PREDICATE_SCRIPT);
	builder.monster({10, 10, 0}, CreatureID(0), 10);

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGObjectInstance * monster = findFirst<CGCreature>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(monster, nullptr) << "the built map has no monster";
	ASSERT_NE(hero, nullptr);

	const int baseGold = gold();

	// Not defeated yet -> false branch grants 5 gold.
	dispatcher->onObjectVisit(*gameEventCallback, "checkDefeatedMonster", monster, hero);
	EXPECT_EQ(gold(), baseGold + 5) << "an undefeated monster must read as not-defeated";

	// Record the defeat and fire again -> true branch grants 100 gold.
	gameState()->players.at(PLAYER).destroyedObjects.insert(monster->id);
	dispatcher->onObjectVisit(*gameEventCallback, "checkDefeatedMonster", monster, hero);
	EXPECT_EQ(gold(), baseGold + 5 + 100) << "a monster in the player's destroyedObjects must read as defeated";
}

TEST_F(MapScriptTest, grantPointsRespectMode)
{
	auto builder = baseMap(EMapFormat::SOD, GRANT_POINTS_SCRIPT);

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(hero, nullptr);

	const int baseMana = hero->mana;
	const int baseMove = hero->movementPointsRemaining();

	dispatcher->onObjectVisit(*gameEventCallback, "grantPoints", hero, hero);

	ASSERT_EQ(gameEventCallback->manaPointsSet.size(), 2u);
	EXPECT_EQ(gameEventCallback->manaPointsSet[0].second, baseMana + 5) << "mode 0 adds to the current mana";
	EXPECT_EQ(gameEventCallback->manaPointsSet[1].second, 3)            << "mode 2 sets the total directly";
	ASSERT_EQ(gameEventCallback->movePointsSet.size(), 1u);
	EXPECT_EQ(gameEventCallback->movePointsSet[0].second, baseMove + 100) << "mode 0 adds to the current movement";
}

TEST_F(MapScriptTest, grantCreaturesToHireChangesTownPool)
{
	auto builder = baseMap(EMapFormat::SOD, HIRE_SCRIPT);
	builder.randomTown({10, 10, 0}, PLAYER);

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGTownInstance * town = findFirst<CGTownInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(town, nullptr);
	ASSERT_FALSE(town->creatures.empty());

	const int base = town->creatures[0].first;

	dispatcher->onTownTurnStart(*gameEventCallback, "hire", town);

	EXPECT_EQ(town->creatures[0].first, base + 7) << "grantCreaturesToHire adds to the town's tier-0 pool";
}

TEST_F(MapScriptTest, showMessageBuildsComponentsAndRejectsInvalidOnes)
{
	auto builder = baseMap(EMapFormat::SOD, COMPONENTS_SCRIPT);

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(hero, nullptr);

	dispatcher->onObjectVisit(*gameEventCallback, "validComponents", hero, hero);
	ASSERT_EQ(gameEventCallback->infoWindows.size(), 1u);
	const auto & components = gameEventCallback->infoWindows[0].components;
	ASSERT_EQ(components.size(), 3u);
	EXPECT_EQ(components[0].type, ComponentType::RESOURCE);
	EXPECT_EQ(components[0].subType.as<GameResID>(), GameResID::GOLD);
	EXPECT_EQ(components[0].value, -200);
	EXPECT_EQ(components[1].type, ComponentType::SPELL_SCROLL);
	EXPECT_EQ(components[1].subType.as<SpellID>(), SpellID(9));
	EXPECT_EQ(components[2].type, ComponentType::BUILDING);
	EXPECT_EQ(components[2].subType.as<BuildingTypeUniqueID>(), BuildingTypeUniqueID(FactionID::CASTLE, BuildingID::CASTLE));

	dispatcher->onObjectVisit(*gameEventCallback, "invalidComponent", hero, hero);
	EXPECT_EQ(gameEventCallback->infoWindows.size(), 1u) << "a component no client can show must not be sent";
}

TEST_F(MapScriptTest, scriptedQuestHintCarriesComponentsToTheQuestLog)
{
	auto builder = baseMap(EMapFormat::HOTA, SEER_HUT_HINT_SCRIPT);
	builder.seerHut({10, 10, 0}, TinyH3M::TinyH3MBuilder::missionScripted(7));

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	SeerHut * hut = findFirst<SeerHut>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(hut, nullptr);

	dispatcher->onObjectVisit(*gameEventCallback, "questEvents_7", hut, hero);
	ASSERT_EQ(gameEventCallback->questHintComponents.size(), 1u);
	EXPECT_EQ(gameEventCallback->questHintComponents[0].type, ComponentType::ARTIFACT);
	EXPECT_EQ(gameEventCallback->questHintComponents[0].subType.as<ArtifactID>(), ArtifactID(7));

	// the quest log takes the icons of a scripted quest from its hint
	hut->getQuest().scriptHintComponents = gameEventCallback->questHintComponents;
	MetaString text;
	std::vector<Component> components;
	hut->getActiveQuest()->getVisitText(gameState().get(), text, components, true);
	ASSERT_EQ(components.size(), 1u);
	EXPECT_EQ(components[0].subType.as<ArtifactID>(), ArtifactID(7));
}

namespace
{
bool hasAngels(const CArmedInstance & army, TQuantity count)
{
	for(const auto & slot : army.Slots())
		if(slot.second->getCreature()->getJsonKey() == "core:angel")
			return slot.second->getCount() == count;
	return false;
}

/// Moves the hero onto the entrance of the town; map tiles are not updated, so the hero can not move afterwards.
void placeHeroInTown(CGHeroInstance & hero, CGTownInstance & town)
{
	hero.setAnchorPos(hero.convertFromVisitablePos(town.visitablePos()));
}
}

TEST_F(MapScriptTest, grantCreaturesJoinsArmyWithRoom)
{
	auto builder = baseMap(EMapFormat::SOD, GRANT_CREATURES_SCRIPT);
	builder.pandora({10, 10, 0});

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGPandoraBox * pandora = findFirst<CGPandoraBox>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(pandora, nullptr);
	ASSERT_NE(hero, nullptr);

	const int baseGold = gold();
	auto handle = dispatcher->onObjectVisit(*gameEventCallback, "onVisit", pandora, hero);

	EXPECT_FALSE(handle.has_value()) << "creatures that fit must not pause the script";
	EXPECT_TRUE(hasAngels(*hero, 5));
	EXPECT_TRUE(gameEventCallback->garrisonDialogs.empty());
	EXPECT_EQ(gold(), baseGold + 777);
}

TEST_F(MapScriptTest, grantCreaturesToFullArmyWaitsInPandoraWhileGarrisonWindowIsOpen)
{
	auto builder = baseMap(EMapFormat::SOD, GRANT_CREATURES_SCRIPT);
	builder.heroGarrison(FULL_ARMY);
	builder.pandora({10, 10, 0});

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGPandoraBox * pandora = findFirst<CGPandoraBox>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(pandora, nullptr);
	ASSERT_NE(hero, nullptr);
	ASSERT_EQ(hero->stacksCount(), GameConstants::ARMY_SIZE);

	const int baseGold = gold();
	auto handle = dispatcher->onObjectVisit(*gameEventCallback, "onVisit", pandora, hero);

	ASSERT_TRUE(handle.has_value()) << "the script must wait for the garrison window";
	ASSERT_EQ(gameEventCallback->garrisonDialogs.size(), 1u);
	EXPECT_EQ(gameEventCallback->garrisonDialogs[0].first, pandora->id);
	EXPECT_EQ(gameEventCallback->garrisonDialogs[0].second, hero->id);
	EXPECT_TRUE(hasAngels(*pandora, 5)) << "the creatures must wait in the box";
	EXPECT_EQ(gold(), baseGold);

	EXPECT_TRUE(dispatcher->resumeCoroutine(*gameEventCallback, *handle, std::nullopt));
	EXPECT_EQ(pandora->stacksCount(), 0) << "creatures left in the box must be removed";
	EXPECT_EQ(gold(), baseGold + 777);
}

TEST_F(MapScriptTest, grantCreaturesToFullArmyLeavesNoGuardsInSeerHut)
{
	auto builder = baseMap(EMapFormat::HOTA, GRANT_CREATURES_SCRIPT);
	builder.heroGarrison(FULL_ARMY);
	builder.seerHut({10, 10, 0}, TinyH3M::TinyH3MBuilder::missionScripted(7));

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	SeerHut * hut = findFirst<SeerHut>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(hut, nullptr);
	ASSERT_NE(hero, nullptr);

	auto handle = dispatcher->onObjectVisit(*gameEventCallback, "questEvents_7", hut, hero);

	ASSERT_TRUE(handle.has_value()) << "the script must wait for the garrison window";
	ASSERT_EQ(gameEventCallback->garrisonDialogs.size(), 1u);
	EXPECT_EQ(gameEventCallback->garrisonDialogs[0].first, hut->id);
	EXPECT_TRUE(hasAngels(*hut, 5));

	EXPECT_TRUE(dispatcher->resumeCoroutine(*gameEventCallback, *handle, std::nullopt));
	EXPECT_EQ(hut->stacksCount(), 0) << "creatures left in the hut must not become its guards";
}

TEST_F(MapScriptTest, grantCreaturesToFullVisitingHeroMovesThemToTownGarrison)
{
	auto builder = baseMap(EMapFormat::SOD, GRANT_CREATURES_SCRIPT);
	builder.heroGarrison(FULL_ARMY);
	builder.randomTown({10, 10, 0}, PLAYER);

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGTownInstance * town = findFirst<CGTownInstance>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(town, nullptr);
	ASSERT_NE(hero, nullptr);
	ASSERT_EQ(town->stacksCount(), 0);
	placeHeroInTown(*hero, *town);
	town->setVisitingHero(hero);

	const int baseGold = gold();
	auto handle = dispatcher->onTownTurnStart(*gameEventCallback, "townEvent", town);

	ASSERT_TRUE(handle.has_value()) << "the script must wait for the garrison window";
	ASSERT_EQ(gameEventCallback->garrisonDialogs.size(), 1u);
	EXPECT_EQ(gameEventCallback->garrisonDialogs[0].first, town->id);
	EXPECT_EQ(gameEventCallback->garrisonDialogs[0].second, hero->id);
	EXPECT_TRUE(hasAngels(*town, 5));

	EXPECT_TRUE(dispatcher->resumeCoroutine(*gameEventCallback, *handle, std::nullopt));
	EXPECT_TRUE(hasAngels(*town, 5)) << "creatures left in the town garrison stay there";
	EXPECT_EQ(gold(), baseGold + 777);
}

TEST_F(MapScriptTest, grantCreaturesToFullGarrisonHeroIsSkipped)
{
	auto builder = baseMap(EMapFormat::SOD, GRANT_CREATURES_SCRIPT);
	builder.heroGarrison(FULL_ARMY);
	builder.randomTown({10, 10, 0}, PLAYER);

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGTownInstance * town = findFirst<CGTownInstance>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(town, nullptr);
	ASSERT_NE(hero, nullptr);
	placeHeroInTown(*hero, *town);
	town->setGarrisonedHero(hero);

	const int baseGold = gold();
	auto handle = dispatcher->onTownTurnStart(*gameEventCallback, "townEvent", town);

	EXPECT_FALSE(handle.has_value()) << "without a place for the creatures the script must not wait";
	EXPECT_TRUE(gameEventCallback->garrisonDialogs.empty());
	EXPECT_EQ(town->stacksCount(), 0) << "a town with a garrison hero has no army of its own";
	EXPECT_EQ(gold(), baseGold + 777);
}

namespace
{
/// Handlers that read the map and store what they see in map variables, which the mock records.
constexpr auto READ_MAP_SCRIPT = R"lua(
local Map = {}

local function ids(objects)
	local result = {}
	for i, object in ipairs(objects) do
		result[i] = object:getId()
	end
	return result
end

function Map:readTiles(game, server, object, hero)
	local width, height, levels = game:getMapSize()
	server:setMapVariable("size", {width, height, levels})

	local grass = game:getTile(5, 5, 0)
	local water = game:getTile(7, 7, 0)
	server:setMapVariable("grass", {grass:getTerrain(), grass:isWater(), grass:getRoad() == nil, grass:getRiver() == nil})
	server:setMapVariable("water", {water:getTerrain(), water:isWater()})
	server:setMapVariable("outside", {game:getTile(-1, 0, 0) == nil, game:getTile(width, 0, 0) == nil, game:getTile(0, 0, levels) == nil})

	local x, y, z = object:getPosition()
	local tile = game:getTile(x, y, z)
	server:setMapVariable("objectTile", {tile:isBlocked(), tile:isVisitable()})
	server:setMapVariable("free", {
		game:isTileFree(30, 5, 0),
		game:isTileFree(x, y, z),
		game:isTileFree(7, 7, 0),
		game:isTileFree(21, 21, 0),
		game:isTileFree(-1, 0, 0),
	})
end

function Map:readObjects(game, server, object, hero)
	local x, y, z = object:getPosition()
	server:setMapVariable("identity", {object:getId(), object:getTypeName(), object:getSubtypeName(), x, y, z})
	server:setMapVariable("onTile", ids(game:getObjectsOnTile(x, y, z)))

	local hx, hy, hz = hero:getPosition()
	server:setMapVariable("hero", {hero:getId(), hero:getTypeName(), hx, hy, hz})

	server:setMapVariable("area", ids(game:getObjectsInArea(12, 12, 0, 0, 0)))
	server:setMapVariable("emptyCounts", {#game:getObjectsInArea(30, 30, 35, 35, 0), #game:getObjectsInArea(0, 0, 35, 35, 1), #game:getObjectsOnTile(-1, -1, 0)})
	server:setMapVariable("monster", ids(game:getObjectsOnTile(20, 20, 0)))
	server:setMapVariable("guards", {
		ids(game:getGuardingCreatures(21, 21, 0)),
		ids(game:getGuardingCreatures(20, 20, 0)),
		ids(game:getGuardingCreatures(25, 25, 0)),
		ids(game:getGuardingCreatures(-1, -1, 0)),
	})
end

function Map:readTowns(game, server, object, hero)
	local towns = game:getTowns()
	local tx, ty, tz = towns[1]:getPosition()
	local townsInArea = 0
	for _, candidate in ipairs(game:getObjectsInArea(0, 0, 35, 35, 0)) do
		if game:getTownByObject(candidate) ~= nil then
			townsInArea = townsInArea + 1
		end
	end
	server:setMapVariable("towns", {#towns, towns[1]:getId(), towns[1]:getTypeName(), tx, ty, tz, game:getTownByObject(object):getId(), townsInArea})
end

function Map:readVisibility(game, server, object, hero)
	local player = hero:getOwner()
	server:setMapVariable("visible", {
		game:isVisibleFor(5, 5, 0, player),
		game:isVisibleFor(35, 35, 0, player),
		game:isVisibleFor(-1, 0, 0, player),
		game:isVisibleFor(5, 5, 0, ENUM.PlayerColor.neutral),
	})
	game:isVisibleFor(5, 5, 0, ENUM.PlayerColor.purple)
	server:setMapVariable("afterInvalidPlayer", true)
end

return Map
)lua";

std::vector<si64> integers(const JsonNode & node)
{
	std::vector<si64> result;
	for(const auto & entry : node.Vector())
		result.push_back(entry.Integer());
	return result;
}
}

TEST_F(MapScriptTest, readsTilesAndFreeTiles)
{
	auto builder = baseMap(EMapFormat::SOD, READ_MAP_SCRIPT);
	builder.terrain({7, 7, 0}, TerrainId::WATER);
	builder.pandora({10, 10, 0});
	builder.monster({20, 20, 0}, CreatureID(0), 10);

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGPandoraBox * pandora = findFirst<CGPandoraBox>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(pandora, nullptr);
	ASSERT_NE(hero, nullptr);

	dispatcher->onObjectVisit(*gameEventCallback, "readTiles", pandora, hero);
	const auto & vars = gameEventCallback->scriptVariables;

	ASSERT_TRUE(vars.count("free")) << "the handler must run to the end";
	EXPECT_EQ(integers(vars.at("size")), (std::vector<si64>{36, 36, 1}));

	const auto & grass = vars.at("grass").Vector();
	EXPECT_EQ(grass.at(0).String(), "core:grass");
	EXPECT_FALSE(grass.at(1).Bool());
	EXPECT_TRUE(grass.at(2).Bool()) << "a tile without a road returns nil";
	EXPECT_TRUE(grass.at(3).Bool()) << "a tile without a river returns nil";

	const auto & water = vars.at("water").Vector();
	EXPECT_EQ(water.at(0).String(), "core:water");
	EXPECT_TRUE(water.at(1).Bool());

	for(const auto & outside : vars.at("outside").Vector())
		EXPECT_TRUE(outside.Bool()) << "getTile returns nil outside the map";

	const TerrainTile & pandoraTile = gameState()->getMap().getTile(pandora->visitablePos());
	const auto & objectTile = vars.at("objectTile").Vector();
	EXPECT_EQ(objectTile.at(0).Bool(), pandoraTile.blocked());
	EXPECT_TRUE(objectTile.at(1).Bool());

	const auto & free = vars.at("free").Vector();
	EXPECT_TRUE(free.at(0).Bool()) << "empty grass is free";
	EXPECT_FALSE(free.at(1).Bool()) << "a tile with an object is not free";
	EXPECT_FALSE(free.at(2).Bool()) << "water is not free";
	EXPECT_FALSE(free.at(3).Bool()) << "a tile guarded by a monster is not free";
	EXPECT_FALSE(free.at(4).Bool()) << "a tile outside the map is not free";
}

TEST_F(MapScriptTest, readsObjectsOnTilesAndInAreas)
{
	auto builder = baseMap(EMapFormat::SOD, READ_MAP_SCRIPT);
	builder.pandora({10, 10, 0});
	builder.monster({20, 20, 0}, CreatureID(0), 10);

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGPandoraBox * pandora = findFirst<CGPandoraBox>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(pandora, nullptr);
	ASSERT_NE(hero, nullptr);

	dispatcher->onObjectVisit(*gameEventCallback, "readObjects", pandora, hero);
	const auto & vars = gameEventCallback->scriptVariables;
	ASSERT_TRUE(vars.count("emptyCounts")) << "the handler must run to the end";

	const int3 pandoraPos = pandora->visitablePos();
	const auto & identity = vars.at("identity").Vector();
	EXPECT_EQ(identity.at(0).Integer(), pandora->id.getNum());
	EXPECT_EQ(identity.at(1).String(), "core:pandoraBox");
	EXPECT_EQ(identity.at(2).String(), "core:object");
	EXPECT_EQ(identity.at(3).Integer(), pandoraPos.x);
	EXPECT_EQ(identity.at(4).Integer(), pandoraPos.y);
	EXPECT_EQ(identity.at(5).Integer(), pandoraPos.z);

	EXPECT_EQ(integers(vars.at("onTile")), (std::vector<si64>{pandora->id.getNum()}));

	const int3 heroPos = hero->visitablePos();
	const auto & heroIdentity = vars.at("hero").Vector();
	EXPECT_EQ(heroIdentity.at(0).Integer(), hero->id.getNum());
	EXPECT_EQ(heroIdentity.at(1).String(), "core:hero");
	EXPECT_EQ(heroIdentity.at(2).Integer(), heroPos.x);
	EXPECT_EQ(heroIdentity.at(3).Integer(), heroPos.y);
	EXPECT_EQ(heroIdentity.at(4).Integer(), heroPos.z);

	std::vector<si64> expectedArea{hero->id.getNum(), pandora->id.getNum()};
	std::sort(expectedArea.begin(), expectedArea.end());
	EXPECT_EQ(integers(vars.at("area")), expectedArea) << "corners in any order, both included; the monster at 20,20 is outside";

	EXPECT_EQ(integers(vars.at("emptyCounts")), (std::vector<si64>{0, 0, 0}));

	const auto monster = integers(vars.at("monster"));
	ASSERT_EQ(monster.size(), 1u);
	const auto & guards = vars.at("guards").Vector();
	EXPECT_EQ(integers(guards.at(0)), monster) << "a neighbour of the monster is guarded, fog of war notwithstanding";
	EXPECT_EQ(integers(guards.at(1)), monster) << "the monster tile itself is guarded";
	EXPECT_TRUE(guards.at(2).Vector().empty()) << "a far tile is not guarded";
	EXPECT_TRUE(guards.at(3).Vector().empty()) << "outside the map";
}

TEST_F(MapScriptTest, readsTowns)
{
	auto builder = baseMap(EMapFormat::SOD, READ_MAP_SCRIPT);
	builder.randomTown({10, 10, 0}, PLAYER);
	builder.pandora({15, 15, 0});

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGTownInstance * town = findFirst<CGTownInstance>();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(town, nullptr);
	ASSERT_NE(hero, nullptr);

	dispatcher->onObjectVisit(*gameEventCallback, "readTowns", town, hero);
	const auto & vars = gameEventCallback->scriptVariables;
	ASSERT_TRUE(vars.count("towns")) << "the handler must run to the end";

	const int3 townPos = town->visitablePos();
	const auto & towns = vars.at("towns").Vector();
	EXPECT_EQ(towns.at(0).Integer(), 1);
	EXPECT_EQ(towns.at(1).Integer(), town->id.getNum());
	EXPECT_EQ(towns.at(2).String(), "core:town");
	EXPECT_EQ(towns.at(3).Integer(), townPos.x);
	EXPECT_EQ(towns.at(4).Integer(), townPos.y);
	EXPECT_EQ(towns.at(5).Integer(), townPos.z);
	EXPECT_EQ(towns.at(6).Integer(), town->id.getNum()) << "getTownByObject returns the town of a town object";
	EXPECT_EQ(towns.at(7).Integer(), 1) << "getTownByObject returns nil for the hero and the pandora";
}

TEST_F(MapScriptTest, readsVisibilityAndRejectsUnknownPlayer)
{
	auto builder = baseMap(EMapFormat::SOD, READ_MAP_SCRIPT);

	startWithMap(builder);

	auto * dispatcher = gameState()->getMapEventDispatcher();
	CGHeroInstance * hero = findFirst<CGHeroInstance>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(hero, nullptr);
	ASSERT_TRUE(gameState()->isVisibleFor(int3(5, 5, 0), PLAYER));
	ASSERT_FALSE(gameState()->isVisibleFor(int3(35, 35, 0), PLAYER));

	dispatcher->onObjectVisit(*gameEventCallback, "readVisibility", hero, hero);
	const auto & vars = gameEventCallback->scriptVariables;

	ASSERT_TRUE(vars.count("visible"));
	const auto & visible = vars.at("visible").Vector();
	EXPECT_TRUE(visible.at(0).Bool()) << "the tile of the hero is revealed";
	EXPECT_FALSE(visible.at(1).Bool()) << "a far corner is under fog of war";
	EXPECT_FALSE(visible.at(2).Bool()) << "outside the map nothing is visible";
	EXPECT_FALSE(visible.at(3).Bool()) << "the neutral player sees nothing";
	EXPECT_FALSE(vars.count("afterInvalidPlayer")) << "a player that is not in the game must end the handler with an error";
}

namespace
{
/// Hooks that record their calls, in order, into the map variable `events`.
constexpr auto HOOK_LOG_SCRIPT = R"lua(
local Map = {}

local function record(game, server, event)
	local events = game:getMapVariable("events") or {}
	events[#events + 1] = event
	server:setMapVariable("events", events)
end

function Map:onGameStart(game, server)
	record(game, server, "gameStart")
end

function Map:onDayStart(game, server)
	record(game, server, "day" .. game:getCalendar():getCurrentDay())
end

function Map:onWeekStart(game, server)
	record(game, server, "week" .. game:getCalendar():getCurrentDay())
end

function Map:onPlayerEliminated(game, server, player)
	record(game, server, "eliminated" .. player)
end

return Map
)lua";

/// Day hook that tries to ask a question, which needs a player to answer.
constexpr auto BLOCKING_DAY_SCRIPT = R"lua(
local Map = {}

function Map:onDayStart(game, server)
	server:setMapVariable("before", true)
	server:showQuestion{text = {append = {"question"}}, components = {}}
	server:setMapVariable("after", true)
end

return Map
)lua";

/// Records every field of the visit, with -1 for an object or hero that is gone.
constexpr auto VISIT_LOG_SCRIPT = R"lua(
local Map = {}

function Map:onObjectVisited(game, server, visit)
	server:setMapVariable("visit", {
		visit.object and visit.object:getId() or -1,
		visit.hero and visit.hero:getId() or -1,
		visit.player,
		visit.previousOwner,
		visit.object and visit.object:getOwner() or -1,
		visit.objectType,
		visit.objectSubtype,
		visit.x, visit.y, visit.z,
	})
end

return Map
)lua";

/// Visit hook that asks the visiting player and grants 100 gold on yes.
constexpr auto VISIT_QUESTION_SCRIPT = R"lua(
local Map = {}

function Map:onObjectVisited(game, server, visit)
	server:showQuestion{
		text = {append = {"question"}},
		components = {},
		onYes = function() server:giveResource(visit.player, LIBRARY:getResourceByName("gold"), 100) end,
	}
end

return Map
)lua";
}

/// Brings players into the game and revives an eliminated one.
constexpr auto PLAYER_SCRIPT = R"lua(
local Map = {}

local function try(server, method, ...)
	local ok, message = pcall(server[method], server, ...)
	return ok and "ok" or tostring(message)
end

local function firstNeutralTown(game)
	for _, town in ipairs(game:getTowns()) do
		if town:getOwner() == ENUM.PlayerColor.neutral then
			return town
		end
	end
end

function Map:addFreePlayer(game, server, object, hero)
	local wasFree = game:getPlayerStatus(2) == ENUM.PlayerStatus.none
	local newHero = server:addPlayer(2, {town = game:getTownByObject(object), faction = "castle"})
	server:setMapVariable("added", {
		wasFree = wasFree,
		status = game:getPlayerStatus(2),
		hero = newHero:getId(),
		heroOwner = newHero:getOwner(),
	})
end

function Map:rejectPlayers(game, server, object, hero)
	local town = game:getTownByObject(object)
	server:setMapVariable("playerErrors", {
		try(server, "addPlayer", 0, {town = town}),
		try(server, "addPlayer", 2, {}),
		try(server, "addPlayer", 2, {town = town, team = 5}),
		try(server, "addPlayer", 2, {town = town, faction = "neutral"}),
		try(server, "addPlayer", 2, {town = town, faction = "core:noSuchFaction"}),
	})
end

function Map:onPlayerEliminated(game, server, player)
	-- clears the map first, as a mod does with the site of a new town
	for _, object in ipairs(game:getObjectsOnTile(30, 30, 0)) do
		server:removeObject(object)
	end
	local hero = server:addPlayer(player, {town = firstNeutralTown(game), hero = false})
	server:setMapVariable("revived", hero == nil)
end

return Map
)lua";

class MapScriptHookTest : public TinyMapGameTest
{
protected:
	const Services * gameServices() override { return LIBRARY; }

	void startGame(TinyH3M::TinyH3MBuilder builder)
	{
		startWithMap(std::move(builder));
		server = std::make_unique<GameHandlerTestServer>(gameState(), PLAYER);
		gameHandler = std::make_unique<CGameHandler>(*server, gameState());
	}

	const JsonNode & variable(const std::string & name) const
	{
		return gameState()->getMap().getScriptVariables().get(ModScope::scopeMap(), name);
	}

	std::vector<std::string> events() const
	{
		std::vector<std::string> result;
		for(const auto & entry : variable("events").Vector())
			result.push_back(entry.String());
		return result;
	}

	int gold() const { return gameState()->players.at(PLAYER).resources[GameResID::GOLD]; }

	std::unique_ptr<GameHandlerTestServer> server;
	std::unique_ptr<CGameHandler> gameHandler;
};

TEST_F(MapScriptHookTest, gameStartRunsBeforeTheFirstDay)
{
	startGame(MapScriptTest::baseMap(EMapFormat::SOD, HOOK_LOG_SCRIPT));

	gameHandler->start(false);

	EXPECT_EQ(events(), (std::vector<std::string>{"gameStart", "day1"}));
}

TEST_F(MapScriptHookTest, dayHookRunsEveryDayAndWeekHookFromTheSecondWeek)
{
	startGame(MapScriptTest::baseMap(EMapFormat::SOD, HOOK_LOG_SCRIPT));

	for(int day = 1; day <= 15; ++day)
		gameHandler->onNewTurn();

	std::vector<std::string> expected;
	for(int day = 1; day <= 15; ++day)
	{
		expected.push_back("day" + std::to_string(day));
		if(day == 8 || day == 15)
			expected.push_back("week" + std::to_string(day));
	}
	EXPECT_EQ(events(), expected);
}

TEST_F(MapScriptHookTest, eliminationHookReceivesTheLosingPlayerOnly)
{
	const PlayerColor enemy(1);
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, HOOK_LOG_SCRIPT);
	builder.playerActive(enemy).hero({20, 20, 0}, HeroTypeID(1), enemy);
	startGame(std::move(builder));

	auto * enemyHero = findHeroByOwner(enemy);
	ASSERT_NE(enemyHero, nullptr);

	gameHandler->removeObject(enemyHero, PLAYER);

	ASSERT_EQ(gameState()->getPlayerState(enemy)->status, EPlayerStatus::LOSER);
	ASSERT_EQ(gameState()->getPlayerState(PLAYER)->status, EPlayerStatus::WINNER);
	EXPECT_EQ(events(), (std::vector<std::string>{"eliminated1"})) << "the winner is not reported as eliminated";
}

class MapScriptPlayerTest : public MapScriptHookTest
{
protected:
	void configurePlayer(PlayerSettings & settings) const override
	{
		if(settings.color == ENEMY)
			settings.connectedPlayerIDs.clear();
	}

	void startGame(const int3 & townPosition)
	{
		auto builder = MapScriptTest::baseMap(EMapFormat::SOD, PLAYER_SCRIPT);
		builder.playerActive(ENEMY).hero({20, 5, 0}, HeroTypeID(1), ENEMY);
		builder.town(townPosition, FactionID::NECROPOLIS, PlayerColor::NEUTRAL);
		builder.resource({30, 30, 0}, GameResID::GOLD);
		MapScriptHookTest::startGame(std::move(builder));
		gameState()->getMap().grailPos = int3(0, 35, 0);
		town = findFirst<CGTownInstance>();
		ASSERT_NE(town, nullptr);
	}

	const PlayerColor ENEMY = PlayerColor(1);
	CGTownInstance * town = nullptr;
};

TEST_F(MapScriptPlayerTest, scriptAddsAPlayerInAFreeColour)
{
	startGame({20, 20, 0});

	gameState()->getMapEventDispatcher()->onObjectVisit(*gameHandler, "addFreePlayer", town, findHeroByOwner(PLAYER));

	const auto & added = variable("added");
	ASSERT_FALSE(added.isNull()) << "the handler must run to the end";
	EXPECT_TRUE(added["wasFree"].Bool());
	EXPECT_EQ(added["status"].Integer(), static_cast<int>(EPlayerStatus::INGAME));
	EXPECT_EQ(added["heroOwner"].Integer(), 2);
	EXPECT_EQ(town->getOwner(), PlayerColor(2));
	EXPECT_EQ(gameState()->getStartInfo()->getIthPlayersSettings(PlayerColor(2)).castle, FactionID::CASTLE);
	EXPECT_EQ(gameState()->getHero(ObjectInstanceID(added["hero"].Integer()))->getOwner(), PlayerColor(2));
}

TEST_F(MapScriptPlayerTest, scriptErrorsNameTheReason)
{
	startGame({20, 20, 0});

	gameState()->getMapEventDispatcher()->onObjectVisit(*gameHandler, "rejectPlayers", town, findHeroByOwner(PLAYER));

	const auto & errors = variable("playerErrors").Vector();
	const std::vector<std::string> expected = {
		"is still in the game",
		"options.town is not a town",
		"is not the team of another player in the game",
		"faction 'neutral' has no town",
		"faction 'core:noSuchFaction' has no town",
	};
	ASSERT_EQ(errors.size(), expected.size());
	for(size_t i = 0; i < expected.size(); ++i)
		EXPECT_THAT(errors[i].String(), ::testing::HasSubstr(expected[i]));
	EXPECT_FALSE(gameState()->tryGetPlayerState(PlayerColor(2)));
}

TEST_F(MapScriptPlayerTest, revivalOnEliminationKeepsTheGameGoing)
{
	startGame({20, 20, 0});

	gameHandler->removeObject(findHeroByOwner(ENEMY), PLAYER);

	EXPECT_TRUE(variable("revived").Bool());
	EXPECT_EQ(gameState()->getPlayerStatus(ENEMY), EPlayerStatus::INGAME);
	EXPECT_EQ(gameState()->getPlayerStatus(PLAYER), EPlayerStatus::INGAME) << "the other player has an enemy left";
	EXPECT_EQ(town->getOwner(), ENEMY);
	EXPECT_EQ(findFirst<CGResource>(), nullptr);
	EXPECT_NE(server->getState(), EServerState::SHUTDOWN);
}

TEST_F(MapScriptPlayerTest, revivalOfAPlayerLosingWithHeroesKeepsTheGameGoing)
{
	startGame({20, 20, 0});
	gameState()->players.at(ENEMY).daysWithoutCastle = 7;

	gameHandler->checkVictoryLossConditionsForPlayer(ENEMY);

	EXPECT_TRUE(variable("revived").Bool());
	EXPECT_EQ(findHeroByOwner(ENEMY), nullptr);
	EXPECT_EQ(gameState()->getPlayerStatus(ENEMY), EPlayerStatus::INGAME);
	EXPECT_EQ(gameState()->getPlayerStatus(PLAYER), EPlayerStatus::INGAME) << "the other player has an enemy left";
	EXPECT_NE(server->getState(), EServerState::SHUTDOWN);
}

TEST_F(MapScriptHookTest, hookWithoutPlayerRefusesToAskAQuestion)
{
	startGame(MapScriptTest::baseMap(EMapFormat::SOD, BLOCKING_DAY_SCRIPT));

	gameHandler->onNewTurn();

	EXPECT_TRUE(variable("before").Bool());
	EXPECT_TRUE(variable("after").isNull()) << "showQuestion must end the hook with an error";
	EXPECT_EQ(gameHandler->activities->topActivity(PLAYER), nullptr) << "no dialog may be left waiting";
}

TEST_F(MapScriptHookTest, visitHookRunsAfterTheDialogOfTheObject)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, VISIT_LOG_SCRIPT);
	builder.pandora({6, 5, 0});
	startGame(std::move(builder));

	auto * hero = findHeroByOwner(PLAYER);
	auto * pandora = findFirst<CGPandoraBox>();
	ASSERT_NE(hero, nullptr);
	ASSERT_NE(pandora, nullptr);
	const auto pandoraID = pandora->id;
	const auto pandoraOwner = pandora->getOwner();
	const int3 pandoraPos = pandora->visitablePos();

	gameHandler->objectVisited(pandora, hero);

	auto dialog = gameHandler->activities->topActivity(PLAYER);
	ASSERT_NE(dialog, nullptr);
	ASSERT_EQ(dialog->getType(), ActivityType::BlockingDialog);
	EXPECT_TRUE(variable("visit").isNull()) << "the hook waits for the object's own dialog";

	ASSERT_EQ(gameHandler->activities->submitReply(dialog->getActiveQuestionID(), PLAYER, 1), ReplyOutcome::Accepted);

	const auto & visit = variable("visit").Vector();
	ASSERT_EQ(visit.size(), 10u);
	EXPECT_EQ(visit.at(0).Integer(), pandoraID.getNum()) << "an object removed after its visit is still there";
	EXPECT_EQ(visit.at(1).Integer(), hero->id.getNum());
	EXPECT_EQ(visit.at(2).Integer(), PLAYER.getNum());
	EXPECT_EQ(visit.at(3).Integer(), pandoraOwner.getNum());
	EXPECT_EQ(visit.at(5).String(), "core:pandoraBox");
	EXPECT_EQ(visit.at(6).String(), "core:object");
	EXPECT_EQ(visit.at(7).Integer(), pandoraPos.x);
	EXPECT_EQ(visit.at(8).Integer(), pandoraPos.y);
	EXPECT_EQ(visit.at(9).Integer(), pandoraPos.z);

	EXPECT_EQ(gameHandler->activities->topActivity(PLAYER), nullptr);
	EXPECT_EQ(gameState()->getObjInstance(pandoraID), nullptr);
}

TEST_F(MapScriptHookTest, visitHookReportsTheOwnerBeforeACapture)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, VISIT_LOG_SCRIPT);
	builder.dwelling({6, 5, 0}, MapObjectSubID(0), PlayerColor::NEUTRAL);
	startGame(std::move(builder));

	auto * hero = findHeroByOwner(PLAYER);
	auto * dwelling = findFirst<CGDwelling>();
	ASSERT_NE(hero, nullptr);
	ASSERT_NE(dwelling, nullptr);
	ASSERT_EQ(dwelling->stacksCount(), 0);

	gameHandler->objectVisited(dwelling, hero);

	// The captured dwelling offers to recruit, the hook waits until the offer is declined
	auto dialog = gameHandler->activities->topActivity(PLAYER);
	ASSERT_NE(dialog, nullptr);
	ASSERT_EQ(dialog->getType(), ActivityType::BlockingDialog);
	ASSERT_EQ(gameHandler->activities->submitReply(dialog->getActiveQuestionID(), PLAYER, 0), ReplyOutcome::Accepted);
	ASSERT_EQ(gameHandler->activities->topActivity(PLAYER), nullptr);

	const auto & visit = variable("visit").Vector();
	ASSERT_EQ(visit.size(), 10u);
	EXPECT_EQ(visit.at(0).Integer(), dwelling->id.getNum());
	EXPECT_EQ(visit.at(3).Integer(), PlayerColor::NEUTRAL.getNum());
	EXPECT_EQ(visit.at(4).Integer(), PLAYER.getNum()) << "the hook sees the dwelling already captured";
	EXPECT_EQ(visit.at(5).String(), "core:creatureGeneratorCommon");
}

TEST_F(MapScriptHookTest, visitHookMayAskTheVisitingPlayer)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, VISIT_QUESTION_SCRIPT);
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
	EXPECT_EQ(gold(), baseGold);

	ASSERT_EQ(gameHandler->activities->submitReply(dialog->getActiveQuestionID(), PLAYER, 1), ReplyOutcome::Accepted);

	EXPECT_EQ(gold(), baseGold + 100);
	EXPECT_EQ(gameHandler->activities->topActivity(PLAYER), nullptr) << "the visit ends once the hook finishes";
}

TEST_F(MapScriptHookTest, scriptWithoutHooksLeavesVisitsAndDaysAlone)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, ATTACH_SCRIPT);
	builder.resource({6, 5, 0}, GameResID(GameResID::WOOD), 5);
	startGame(std::move(builder));

	auto * dispatcher = gameState()->getMapEventDispatcher();
	auto * hero = findHeroByOwner(PLAYER);
	auto * resource = findFirst<CGResource>();
	ASSERT_NE(dispatcher, nullptr);
	ASSERT_NE(hero, nullptr);
	ASSERT_NE(resource, nullptr);
	EXPECT_FALSE(dispatcher->handlesObjectVisited());

	gameHandler->onNewTurn();
	gameHandler->objectVisited(resource, hero);

	EXPECT_EQ(gameHandler->activities->topActivity(PLAYER), nullptr);
}

namespace
{
/// Handlers that change the map through the write API. `object` is the object the handler copies,
/// resets or razes. Errors raised by the API are caught with pcall and stored in map variables.
constexpr auto WRITE_MAP_SCRIPT = R"lua(
local Map = {}

local function try(server, method, ...)
	local ok, message = pcall(server[method], server, ...)
	return ok and "ok" or tostring(message)
end

local function keys(buildings)
	local result = {}
	for i, building in ipairs(buildings) do
		result[i] = building:getJsonKey()
	end
	return result
end

function Map:createObjects(game, server, object, hero)
	local bank = server:createObject("creatureBank", "cyclopsStockpile", 15, 15, 0)
	local copy = server:createObject(object:getTypeName(), object:getSubtypeName(), 20, 10, 0)
	local monster = server:createWanderingMonster(LIBRARY:getCreatureByName("pikeman"), 7, 25, 25, 0)
	local rolledMonster = server:createObject("core:monster", "core:pikeman", 25, 30, 0)
	server:setMapVariable("created", {bank:getId(), copy:getId(), monster:getId(), rolledMonster:getId()})
end

function Map:rejectObjects(game, server, object, hero)
	local x, y, z = object:getPosition()
	local pikeman = LIBRARY:getCreatureByName("pikeman")
	server:setMapVariable("errors", {
		try(server, "createObject", "noSuchType", "object", 20, 20, 0),
		try(server, "createObject", "pandoraBox", "noSuchSubtype", 20, 20, 0),
		try(server, "createObject", "pandoraBox", "object", -1, 20, 0),
		try(server, "createObject", "pandoraBox", "object", x, y, z),
		try(server, "createObject", "creatureBank", "cyclopsStockpile", 35, 35, 0),
		try(server, "createObject", "pandoraBox", "object", 7, 7, 0),
		try(server, "createObject", "town", "castle", 20, 20, 0),
		try(server, "createObject", "randomMonster", "object", 20, 20, 0),
		try(server, "createObject", "spellScroll", "object", 20, 20, 0),
		try(server, "createObject", "obelisk", "object", 20, 20, 0),
		try(server, "createWanderingMonster", pikeman, 0, 20, 20, 0),
		try(server, "createWanderingMonster", pikeman, 5, 7, 7, 0),
	})
	server:setMapVariable("objectsAfter", #game:getObjectsInArea(0, 0, 35, 35, 0))
end

function Map:resetObject(game, server, object, hero)
	server:resetObject(object)
	server:setMapVariable("reset", true)
end

function Map:razeFort(game, server, object, hero)
	local town = game:getTownByObject(object)
	local fort = town:getFaction():getBuildingByName("fort")
	server:setMapVariable("razed", keys(server:razeBuilding(town, fort)))
	server:setMapVariable("razedAgain", keys(server:razeBuilding(town, fort)))
	server:setMapVariable("unknownBuilding", town:getFaction():getBuildingByName("noSuchBuilding") == nil)
	server:setMapVariable("razeErrors", {
		try(server, "razeBuilding", town, 150),
		try(server, "razeBuilding", town, -50),
	})
end

function Map:removeThenUse(game, server, object, hero)
	local sameObject = game:getObj(object:getId())
	server:removeObject(object)
	server:setMapVariable("afterRemove", {
		try(object, "getTypeName"),
		try(sameObject, "getOwner"),
		try(server, "resetObject", object),
	})
end

function Map:paintSurface(game, server, object, hero)
	local lake = {}
	for x = 14, 16 do
		for y = 14, 16 do
			lake[#lake + 1] = {x, y, 0}
		end
	end
	server:setMapVariable("changed", {
		server:setTerrain({{20, 20, 0}, {21, 20, 0}}, "snow"),
		server:setRoad({{10, 12, 0}, {11, 12, 0}, {12, 12, 0}}, "core:dirtRoad"),
		server:setRoad({{12, 12, 0}}),
		server:setRiver({{10, 20, 0}, {10, 21, 0}}, "waterRiver"),
		server:setTerrain(lake, "water"),
		server:setTerrain({{20, 20, 0}}, "core:snow"),
	})
	local x, y, z = hero:getPosition()
	server:setMapVariable("surfaceErrors", {
		try(server, "setTerrain", {{x, y, z}}, "water"),
		try(server, "setTerrain", {{40, 0, 0}}, "snow"),
		try(server, "setTerrain", {{1, 1, 0}}, "noSuchTerrain"),
		try(server, "setTerrain", {{1, 1}}, "snow"),
		try(server, "setTerrain", {1, 1, 0}, "snow"),
		try(server, "setRoad", {{15, 15, 0}}, "dirtRoad"),
		try(server, "setRiver", {{1, 1, 0}}, "noSuchRiver"),
	})
	server:setMapVariable("surface", {
		game:getTile(21, 20, 0):getTerrain(),
		game:getTile(10, 12, 0):getRoad(),
		game:getTile(12, 12, 0):getRoad() == nil,
		game:getTile(10, 21, 0):getRiver(),
		game:getTile(15, 15, 0):isWater(),
	})
end

local function area(x0, y0, x1, y1)
	local tiles = {}
	for x = x0, x1 do
		for y = y0, y1 do
			tiles[#tiles + 1] = {x, y, 0}
		end
	end
	return tiles
end

function Map:replaceTrees(game, server, object, hero)
	server:setMapVariable("replaced", server:replaceObstacles(area(8, 8, 20, 20), {types = {"tree"}}))
end

function Map:replaceAutumnTrees(game, server, object, hero)
	server:setMapVariable("replaced", server:replaceObstacles(area(8, 8, 20, 20), {sets = {"autumnOakTrees"}}))
end

function Map:replaceSwampTrees(game, server, object, hero)
	server:setMapVariable("replaced", server:replaceObstacles(area(8, 8, 20, 20), {sets = {"swampTrees"}}))
end

function Map:replaceAny(game, server, object, hero)
	server:setMapVariable("replaced", server:replaceObstacles(area(8, 8, 20, 20)))
end

function Map:replaceErrors(game, server, object, hero)
	server:setMapVariable("obstacleErrors", {
		try(server, "replaceObstacles", {{40, 0, 0}}),
		try(server, "replaceObstacles", {{1, 1, 0}}, {types = {"bush"}}),
		try(server, "replaceObstacles", {{1, 1, 0}}, {sets = {"noSuchSet"}}),
	})
end

function Map:relayout(game, server, object, hero)
	server:setRoad({{8, 20, 0}, {9, 20, 0}, {10, 20, 0}, {11, 20, 0}, {12, 20, 0}}, "core:dirtRoad")
	local plan = server:planObstacleRelayout(area(6, 6, 26, 26))
	local untouched = game:getObjectByName(plan.removed[1].name) ~= nil
	local names = {}
	for _, piece in ipairs(plan.removed) do
		names[#names + 1] = piece.name
	end
	local placed = {}
	for _, obstacle in ipairs(server:changeObstacles(names, plan.placed)) do
		placed[#placed + 1] = obstacle:getInstanceName()
	end
	server:setMapVariable("layout", {removed = plan.removed, placed = placed, planned = #plan.placed,
		opened = #plan.opened, closed = #plan.closed, untouched = untouched})
end

function Map:restoreLayout(game, server, object, hero)
	local layout = game:getMapVariable("layout")
	server:changeObstacles(layout.placed, layout.removed)
end

function Map:rejectLayouts(game, server, object, hero)
	local x, y, z = object:getPosition()
	local picture = server:createObject("core:rock", "core:object", 5, 20, 0):getTemplate().animation
	local rock = {type = "core:rock", subtype = "core:object", template = picture, x = x, y = y, z = z}
	local outside = {type = "core:rock", subtype = "core:object", template = picture, x = 50, y = 50, z = 0}
	server:setMapVariable("layoutErrors", {
		try(server, "planObstacleRelayout", {{40, 0, 0}}),
		try(server, "changeObstacles", {object:getInstanceName()}, {}),
		try(server, "changeObstacles", {}, {{type = "core:rock", subtype = "core:object", template = "noSuchPicture", x = 5, y = 5, z = 0}}),
		try(server, "changeObstacles", {}, {rock}),
		try(server, "changeObstacles", {}, {outside}),
	})
end

function Map:placeSummerPine(game, server, object, hero)
	local pine = server:createObject("core:pineTrees", "core:object", 10, 10, 0, {template = "avlpntr0"})
	local template = pine:getTemplate()
	server:setMapVariable("pine", pine:getId())
	server:setMapVariable("pineTemplate", {template.animation, template.type, template.subtype})
end

function Map:placeSnowPine(game, server, object, hero)
	server:removeObject(game:getObj(game:getMapVariable("pine")))
	local area = {}
	for x = 8, 14 do
		for y = 8, 14 do
			area[#area + 1] = {x, y, 0}
		end
	end
	server:setTerrain(area, "snow")
	local pine = server:createObject("core:pineTrees", "core:object", 10, 10, 0, {template = "AVLSNTR0"})
	server:setMapVariable("snowPine", pine:getId())
	server:setMapVariable("snowPineTemplate", pine:getTemplate().animation)
end

function Map:rejectTemplates(game, server, object, hero)
	server:setMapVariable("templateErrors", {
		try(server, "createObject", "core:rock", "core:object", 10, 10, 0, {template = "AVLPNTR0"}),
		try(server, "createObject", "core:pineTrees", "core:object", 10, 10, 0, {template = "AVLSNTR0"}),
		try(server, "createObject", "core:pineTrees", "core:object", 10, 10, 0, {template = "noSuchPicture"}),
		try(server, "createObject", "core:pineTrees", "core:object", 10, 10, 0, {template = ""}),
		try(server, "createObject", "core:pineTrees", "core:object", 10, 10, 0, {}),
	})
end

function Map:placeSnowPineOnGrass(game, server, object, hero)
	local pine = server:createObject("core:pineTrees", "core:object", 10, 10, 0, {template = "AVLSNTR0", anyTerrain = true})
	server:setMapVariable("snowPine", pine:getId())
end

function Map:placeAnyTerrainWithoutTemplate(game, server, object, hero)
	server:setMapVariable("anyTerrainError", try(server, "createObject", "core:pineTrees", "core:object", 10, 10, 0, {anyTerrain = true}))
end

function Map:reveal(game, server, object, hero)
	local player = hero:getOwner()
	server:revealArea(player, 30, 30, 0, 2)
	server:setMapVariable("revealErrors", {
		try(server, "revealArea", ENUM.PlayerColor.blue, 30, 30, 0, 2),
		try(server, "revealArea", player, 40, 30, 0, 2),
		try(server, "revealArea", player, 30, 30, 0, -1),
	})
end

function Map:createTowns(game, server, object, hero)
	local default = server:createTown("castle", 20, 20, 0)
	local citadel = default:getFaction():getBuildingByName("citadel")
	local owned = server:createTown("core:necropolis", 30, 20, 0, {
		owner = hero:getOwner(),
		buildings = {citadel, 30},
		name = "Scripted",
	})
	local guarded = server:createTown("tower", 20, 30, 0, {
		garrison = {{creature = LIBRARY:getCreatureByName("pikeman"), count = 5}},
	})
	local empty = server:createTown("tower", 30, 30, 0, {garrison = {}})
	server:setMapVariable("towns", {default:getId(), owned:getId(), guarded:getId(), empty:getId()})
end

function Map:rejectTowns(game, server, object, hero)
	local pikeman = LIBRARY:getCreatureByName("pikeman")
	local eight = {}
	for i = 1, 8 do
		eight[i] = {creature = pikeman, count = 1}
	end
	server:setMapVariable("townErrors", {
		try(server, "createTown", "noSuchFaction", 20, 20, 0),
		try(server, "createTown", "neutral", 20, 20, 0),
		try(server, "createTown", "castle", 7, 7, 0),
		try(server, "createTown", "castle", 20, 20, 0, {owner = 100}),
		try(server, "createTown", "castle", 20, 20, 0, {buildings = {150}}),
		try(server, "createTown", "castle", 20, 20, 0, {garrison = eight}),
		try(server, "createTown", "castle", 20, 20, 0, {garrison = {{pikeman, 5}}}),
	})
end

function Map:captureTown(game, server, object, hero)
	server:setOwner(game:getTownByObject(object), hero:getOwner())
end

function Map:giveTownToBlue(game, server, object, hero)
	server:setOwner(game:getTownByObject(object), ENUM.PlayerColor.blue)
end

function Map:setOwners(game, server, object, hero)
	local town = game:getTownByObject(object)
	server:setMapVariable("ownerErrors", {
		try(server, "setOwner", hero, ENUM.PlayerColor.neutral),
		try(server, "setOwner", town, ENUM.PlayerColor.blue),
		try(server, "setOwner", town, 100),
	})
	server:setMapVariable("ownerAfterErrors", town:getOwner())
	server:setOwner(town, ENUM.PlayerColor.neutral)
end

return Map
)lua";
}

class MapScriptWriteTest : public MapScriptHookTest
{
protected:
	void startGame(TinyH3M::TinyH3MBuilder builder)
	{
		MapScriptHookTest::startGame(std::move(builder));
		// the rolled grail may lie under an object the test places
		gameState()->getMap().grailPos = int3(0, 35, 0);
		dispatcher = gameState()->getMapEventDispatcher();
		hero = findHeroByOwner(PLAYER);
		ASSERT_NE(dispatcher, nullptr);
		ASSERT_NE(hero, nullptr);
	}

	void run(const std::string & handler, const CGObjectInstance * object)
	{
		dispatcher->onObjectVisit(*gameHandler, handler, object, hero);
	}

	scripting::MapEventDispatcher * dispatcher = nullptr;
	CGHeroInstance * hero = nullptr;
};

TEST_F(MapScriptWriteTest, createsObjectsFromTheKeysTheReadApiReturns)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.seerHut({10, 10, 0});
	startGame(std::move(builder));

	auto * seerHut = findFirst<SeerHut>();
	ASSERT_NE(seerHut, nullptr);
	run("createObjects", seerHut);

	const auto & created = variable("created").Vector();
	ASSERT_EQ(created.size(), 4u) << "the handler must run to the end";

	const auto * bank = gameState()->getObjInstance(ObjectInstanceID(created.at(0).Integer()));
	ASSERT_NE(bank, nullptr);
	EXPECT_EQ(bank->ID, Obj::CREATURE_BANK);
	EXPECT_EQ(bank->visitablePos(), int3(15, 15, 0));
	EXPECT_GT(dynamic_cast<const CArmedInstance *>(bank)->stacksCount(), 0) << "a bank gets the guards of its configuration";
	EXPECT_TRUE(gameState()->getMap().getTile(int3(15, 15, 0)).visitable());

	const auto * copy = gameState()->getObjInstance(ObjectInstanceID(created.at(1).Integer()));
	ASSERT_NE(copy, nullptr);
	EXPECT_EQ(copy->ID, seerHut->ID);
	EXPECT_EQ(copy->subID, seerHut->subID);
	EXPECT_EQ(copy->visitablePos(), int3(20, 10, 0));

	const auto * monster = dynamic_cast<const CGCreature *>(gameState()->getObjInstance(ObjectInstanceID(created.at(2).Integer())));
	ASSERT_NE(monster, nullptr);
	EXPECT_EQ(monster->getCreatureID(), CreatureID(0));
	EXPECT_EQ(monster->getStackCount(SlotID(0)), 7);
	EXPECT_FALSE(monster->notGrowingTeam);
	EXPECT_TRUE(gameState()->guardingCreaturePosition(int3(24, 24, 0)).isValid()) << "tiles around the monster are guarded";

	const auto * rolledMonster = dynamic_cast<const CGCreature *>(gameState()->getObjInstance(ObjectInstanceID(created.at(3).Integer())));
	ASSERT_NE(rolledMonster, nullptr);
	EXPECT_GT(rolledMonster->getStackCount(SlotID(0)), 0);
}

TEST_F(MapScriptWriteTest, rejectsObjectsThatCanNotBePlaced)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.terrain({7, 7, 0}, TerrainId::WATER);
	builder.pandora({10, 10, 0});
	startGame(std::move(builder));

	auto * pandora = findFirst<CGPandoraBox>();
	ASSERT_NE(pandora, nullptr);
	const size_t objectsBefore = gameState()->getMap().getObjects().size();
	run("rejectObjects", pandora);

	const auto & errors = variable("errors").Vector();
	ASSERT_EQ(errors.size(), 12u) << "the handler must run to the end";
	const std::vector<std::string> expected = {
		"unknown object type 'noSuchType'",
		"has no subtype 'noSuchSubtype'",
		"position is outside the map",
		"is occupied",
		"of the object is outside the map",
		"no template for terrain core:water",
		"initialized only by map loading",
		"initialized only by map loading",
		"initialized only by map loading",
		"initialized only by map loading",
		"can not place 0 units",
		"monsters need land",
	};
	for(size_t i = 0; i < expected.size(); ++i)
		EXPECT_NE(errors.at(i).String().find(expected.at(i)), std::string::npos) << "call " << i << ": " << errors.at(i).String();

	EXPECT_EQ(gameState()->getMap().getObjects().size(), objectsBefore) << "rejected calls place nothing";
}

TEST_F(MapScriptWriteTest, resetObjectRestoresGuardsAndForgetsVisitors)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.seerHut({10, 10, 0});
	startGame(std::move(builder));

	run("createObjects", findFirst<SeerHut>());
	const auto bankID = ObjectInstanceID(variable("created").Vector().at(0).Integer());
	const auto * bank = dynamic_cast<const CRewardableObject *>(gameState()->getObjInstance(bankID));
	ASSERT_NE(bank, nullptr);

	// what a hero leaves behind after looting the bank
	while(bank->stacksCount() > 0)
		gameHandler->eraseStack(StackLocation(bankID, bank->Slots().begin()->first), true);
	gameHandler->setObjPropertyValue(bankID, ObjProperty::REWARD_CLEARED, true);
	ChangeObjectVisitors visit(ChangeObjectVisitors::VISITOR_ADD_HERO, bankID, hero->id);
	gameHandler->sendAndApply(visit);
	ASSERT_TRUE(bank->wasVisited(hero));

	run("resetObject", bank);

	EXPECT_TRUE(variable("reset").Bool());
	EXPECT_GT(bank->stacksCount(), 0);
	EXPECT_FALSE(bank->wasVisited(hero));
	EXPECT_FALSE(bank->wasVisited(PLAYER));
}

TEST_F(MapScriptWriteTest, resetObjectRejectsObjectsWithoutTypeRewards)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.pandora({10, 10, 0});
	startGame(std::move(builder));

	run("resetObject", findFirst<CGPandoraBox>());
	EXPECT_TRUE(variable("reset").isNull()) << "Pandora's Box takes its rewards from the map";

	run("resetObject", hero);
	EXPECT_TRUE(variable("reset").isNull()) << "a hero has no rewards";
}

TEST_F(MapScriptWriteTest, razeBuildingRemovesUpgradesAndDependants)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.town({10, 10, 0}, FactionID::CASTLE, PLAYER);
	startGame(std::move(builder));

	auto * town = findFirst<CGTownInstance>();
	ASSERT_NE(town, nullptr);
	for(BuildingID building : {BuildingID::FORT, BuildingID::CITADEL, BuildingID::TAVERN, BuildingID::BLACKSMITH,
			BuildingID::DWELL_LVL_1, BuildingID::DWELL_LVL_1_UP, BuildingID::DWELL_LVL_2, BuildingID::DWELL_LVL_4, BuildingID::DWELL_LVL_6})
		gameHandler->buildStructureForced(town->id, building);
	ASSERT_FALSE(town->hasBuilt(BuildingID::SPECIAL_2)) << "the level 6 dwelling stands without its requirement";
	const auto destroyedBefore = town->destroyed;

	run("razeFort", town);

	std::vector<std::string> razed;
	for(const auto & key : variable("razed").Vector())
		razed.push_back(key.String());
	EXPECT_EQ(razed, (std::vector<std::string>{"core:fort", "core:citadel", "core:dwellingLvl1", "core:dwellingLvl2", "core:dwellingLvl4", "core:dwellingUpLvl1"}));
	for(BuildingID building : {BuildingID::FORT, BuildingID::CITADEL, BuildingID::DWELL_LVL_1, BuildingID::DWELL_LVL_1_UP, BuildingID::DWELL_LVL_2, BuildingID::DWELL_LVL_4})
		EXPECT_FALSE(town->hasBuilt(building)) << building.getNum();
	for(BuildingID building : {BuildingID::TAVERN, BuildingID::BLACKSMITH, BuildingID::DWELL_LVL_6})
		EXPECT_TRUE(town->hasBuilt(building)) << building.getNum();
	EXPECT_EQ(town->destroyed, destroyedBefore);
	EXPECT_EQ(town->fortLevel(), CGTownInstance::NONE);

	EXPECT_TRUE(variable("razedAgain").Vector().empty()) << "razing a building that is not built does nothing";
	EXPECT_TRUE(variable("unknownBuilding").Bool());
	const auto & errors = variable("razeErrors").Vector();
	ASSERT_EQ(errors.size(), 2u);
	for(const auto & error : errors)
		EXPECT_NE(error.String().find("has no building"), std::string::npos) << error.String();
}

TEST_F(MapScriptWriteTest, removedObjectErrorsWhenUsed)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.pandora({10, 10, 0});
	startGame(std::move(builder));

	auto * pandora = findFirst<CGPandoraBox>();
	ASSERT_NE(pandora, nullptr);
	const auto pandoraID = pandora->id;
	run("removeThenUse", pandora);

	EXPECT_EQ(gameState()->getMap().getObject(pandoraID), nullptr);
	const auto & errors = variable("afterRemove").Vector();
	ASSERT_EQ(errors.size(), 3u) << "the handler must run to the end";
	for(const auto & error : errors)
		EXPECT_NE(error.String().find("was removed from the map"), std::string::npos) << error.String();
}

TEST_F(MapScriptWriteTest, setOwnerAcceptsTownsAndRejectsHeroesAndAbsentPlayers)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.town({10, 10, 0}, FactionID::CASTLE, PLAYER);
	startGame(std::move(builder));

	auto * town = findFirst<CGTownInstance>();
	ASSERT_NE(town, nullptr);
	run("setOwners", town);

	const auto & errors = variable("ownerErrors").Vector();
	ASSERT_EQ(errors.size(), 3u) << "the handler must run to the end";
	EXPECT_NE(errors.at(0).String().find("is a hero"), std::string::npos) << errors.at(0).String();
	EXPECT_NE(errors.at(1).String().find("is neither neutral nor a player in the game"), std::string::npos) << errors.at(1).String();
	EXPECT_NE(errors.at(2).String().find("is neither neutral nor a player in the game"), std::string::npos) << errors.at(2).String();
	EXPECT_EQ(variable("ownerAfterErrors").Integer(), PLAYER.getNum()) << "rejected calls change nothing";
	EXPECT_EQ(town->getOwner(), PlayerColor::NEUTRAL);
	EXPECT_EQ(hero->getOwner(), PLAYER);
}

namespace
{
/// Tiles an object with this template blocks when its anchor is at the origin, as offsets towards the top left.
int3 blockedExtent(const ObjectTemplate & appearance)
{
	int3 extent;
	for(int w = 0; w < appearance.getWidth(); ++w)
		for(int h = 0; h < appearance.getHeight(); ++h)
			if(appearance.isBlockedAt(w, h))
				extent = int3(std::max(extent.x, w), std::max(extent.y, h), 0);
	return extent;
}
}

TEST_F(MapScriptWriteTest, obstacleTakesARandomTemplateThatFits)
{
	startGame(MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT));

	const auto templates = LIBRARY->objtypeh->getHandlerFor(Obj::MOUNTAIN, 0).getTemplates(ETerrainId::GRASS);
	ASSERT_GT(templates.size(), 1u);
	const auto smallest = *std::min_element(templates.begin(), templates.end(), [](const auto & a, const auto & b)
	{
		const int3 lhs = blockedExtent(*a);
		const int3 rhs = blockedExtent(*b);
		return lhs.x + lhs.y < rhs.x + rhs.y;
	});
	// the closest anchor to the map corner at which the smallest mountain fits, and the first one does not
	const int3 anchor = blockedExtent(*smallest);
	const int3 firstExtent = blockedExtent(*templates.front());
	ASSERT_TRUE(firstExtent.x > anchor.x || firstExtent.y > anchor.y);

	const auto * mountain = gameHandler->createObject(anchor, Obj::MOUNTAIN, 0, "", false);
	ASSERT_NE(mountain, nullptr);
	EXPECT_EQ(mountain->anchorPos(), anchor);
	for(const auto & tile : mountain->getBlockedPos())
		EXPECT_TRUE(gameState()->isInTheMap(tile)) << tile.toString();

	const auto treeTemplates = LIBRARY->objtypeh->getHandlerFor(Obj::PINE_TREES, 0).getTemplates(ETerrainId::GRASS);
	ASSERT_GT(treeTemplates.size(), 1u);
	std::set<std::shared_ptr<const ObjectTemplate>> pictures;
	for(int i = 0; i < 6; ++i)
		pictures.insert(gameHandler->createObject(int3(8 + 4 * i, 30, 0), Obj::PINE_TREES, 0, "", false)->appearance);
	EXPECT_GT(pictures.size(), 1u) << "every tree took the same picture";
}

TEST_F(MapScriptWriteTest, objectCanNotCoverTheGrail)
{
	startGame(MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT));
	gameState()->getMap().grailPos = int3(20, 20, 0);
	const size_t objectsBefore = gameState()->getMap().getObjects().size();

	for(MapObjectID type : {MapObjectID(Obj::ROCK), MapObjectID(Obj::PANDORAS_BOX)})
	{
		try
		{
			gameHandler->createObject(int3(20, 20, 0), type, 0, "", false);
			ADD_FAILURE() << "object " << type.getNum() << " was placed on the grail";
		}
		catch(const std::runtime_error & e)
		{
			EXPECT_NE(std::string(e.what()).find("holds the grail"), std::string::npos) << e.what();
		}
	}
	EXPECT_EQ(gameState()->getMap().getObjects().size(), objectsBefore);
	EXPECT_EQ(gameState()->getMap().getTile(int3(20, 20, 0)).getDiggingStatus(), EDiggingStatus::CAN_DIG);
}

TEST_F(MapScriptWriteTest, setsTerrainRoadsAndRivers)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.pandora({30, 30, 0});
	startGame(std::move(builder));

	run("paintSurface", findFirst<CGPandoraBox>());

	const auto & changed = variable("changed").Vector();
	ASSERT_EQ(changed.size(), 6u) << "the handler must run to the end";
	EXPECT_GE(changed.at(0).Integer(), 2);
	EXPECT_GE(changed.at(1).Integer(), 3);
	EXPECT_GE(changed.at(2).Integer(), 1);
	EXPECT_GE(changed.at(3).Integer(), 2);
	EXPECT_GT(changed.at(4).Integer(), 9) << "the shore around the lake changes as well";
	EXPECT_EQ(changed.at(5).Integer(), 0) << "a tile that has the terrain already does not change";

	const auto & surface = variable("surface").Vector();
	ASSERT_EQ(surface.size(), 5u);
	EXPECT_EQ(surface.at(0).String(), "core:snow");
	EXPECT_EQ(surface.at(1).String(), "core:dirtRoad");
	EXPECT_TRUE(surface.at(2).Bool());
	EXPECT_EQ(surface.at(3).String(), "core:waterRiver");
	EXPECT_TRUE(surface.at(4).Bool());

	const auto & errors = variable("surfaceErrors").Vector();
	const std::vector<std::string> expected = {
		"under an object",
		"is outside the map",
		"unknown terrain 'noSuchTerrain'",
		"is not a {x, y, z} table",
		"is not a {x, y, z} table",
		"is not passable land",
		"unknown river 'noSuchRiver'",
	};
	ASSERT_EQ(errors.size(), expected.size()) << "the handler must run to the end";
	for(size_t i = 0; i < expected.size(); ++i)
		EXPECT_NE(errors.at(i).String().find(expected.at(i)), std::string::npos) << "call " << i << ": " << errors.at(i).String();
}

class MapScriptObstacleTest : public MapScriptWriteTest
{
protected:
	/// Trees, a rock and a mountain inside 8..20 x 8..20, and a mountain that reaches out of it
	/// Tiles with x in 0..snowUntilX and y in 6..22 are snow when snowUntilX is given
	void startWithObstacles(std::optional<int> snowUntilX = std::nullopt)
	{
		auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
		if(snowUntilX)
			for(int x = 0; x <= *snowUntilX; ++x)
				for(int y = 6; y <= 22; ++y)
					builder.terrain(int3(x, y, 0), ETerrainId::SNOW);
		builder.pandora({30, 30, 0});
		startGame(std::move(builder));

		for(const int3 & anchor : {int3(10, 10, 0), int3(13, 10, 0), int3(16, 10, 0), int3(10, 14, 0), int3(14, 14, 0), int3(17, 13, 0)})
			trees.push_back(gameHandler->createObject(anchor, snowUntilX || anchor.x % 2 ? Obj::PINE_TREES : Obj::OAK_TREES, 0, "", false)->id);
		rock = gameHandler->createObject(int3(12, 18, 0), Obj::ROCK, 0, "", false)->id;
		inner = gameHandler->createObject(int3(19, 19, 0), Obj::MOUNTAIN, 0, "", false)->id;
		partial = gameHandler->createObject(int3(21, 12, 0), Obj::MOUNTAIN, 0, "", false)->id;

		bool inside = false;
		bool outside = false;
		for(const auto & tile : gameState()->getMap().getObject(partial)->getBlockedPos())
			(isInArea(tile) ? inside : outside) = true;
		ASSERT_TRUE(inside && outside) << "the mountain must lie partly in the area";
		for(const auto & tile : gameState()->getMap().getObject(inner)->getBlockedPos())
			ASSERT_TRUE(isInArea(tile)) << "the mountain must lie in the area";
	}

	static bool isInArea(const int3 & tile) { return tile.x >= 8 && tile.x <= 20 && tile.y >= 8 && tile.y <= 20; }

	std::set<int3> blockedTiles() const
	{
		std::set<int3> result;
		const CMap & map = gameState()->getMap();
		for(int x = 0; x < map.width; ++x)
			for(int y = 0; y < map.height; ++y)
				if(map.getTile(int3(x, y, 0)).blocked())
					result.insert(int3(x, y, 0));
		return result;
	}

	bool exists(ObjectInstanceID id) const { return gameState()->getMap().getObject(id) != nullptr; }

	std::set<std::string> objectNames() const
	{
		std::set<std::string> result;
		for(const auto * object : gameState()->getMap().getObjects())
			if(object)
				result.insert(object->instanceName);
		return result;
	}

	std::multiset<std::pair<std::string, int3>> obstaclePictures() const
	{
		std::multiset<std::pair<std::string, int3>> result;
		for(const auto * object : gameState()->getMap().getObjects())
			if(object && object->getObjectHandler().isStaticObject())
				result.emplace(object->appearance->animationFile.getName(), object->anchorPos());
		return result;
	}

	/// Region number of every tile of the surface a hero can stand on, joined over all eight neighbours
	std::map<int3, int> passableRegions() const
	{
		const CMap & map = gameState()->getMap();
		const auto passable = [&map](const int3 & t)
		{
			return map.isInTheMap(t) && (map.getTile(t).visitable() || !map.getTile(t).blocked());
		};

		std::map<int3, int> result;
		int regions = 0;
		for(int x = 0; x < map.width; ++x)
			for(int y = 0; y < map.height; ++y)
			{
				std::vector<int3> queue{int3(x, y, 0)};
				if(!passable(queue.front()) || !result.emplace(queue.front(), regions).second)
					continue;
				for(size_t i = 0; i < queue.size(); ++i)
					for(int dx = -1; dx <= 1; ++dx)
						for(int dy = -1; dy <= 1; ++dy)
						{
							const int3 next = queue[i] + int3(dx, dy, 0);
							if(passable(next) && result.emplace(next, regions).second)
								queue.push_back(next);
						}
				++regions;
			}
		return result;
	}

	std::vector<const CGObjectInstance *> newObstacles(const std::set<std::string> & namesBefore) const
	{
		std::vector<const CGObjectInstance *> result;
		for(const auto * object : gameState()->getMap().getObjects())
			if(object && !namesBefore.count(object->instanceName))
				result.push_back(object);
		return result;
	}

	std::vector<ObjectInstanceID> trees;
	ObjectInstanceID rock;
	ObjectInstanceID inner;
	ObjectInstanceID partial;
};

TEST_F(MapScriptObstacleTest, replacementKeepsTheBlockedTilesAndTheFilteredObstacleTypes)
{
	startWithObstacles();
	const auto blockedBefore = blockedTiles();
	const auto namesBefore = objectNames();

	run("replaceTrees", findFirst<CGPandoraBox>());

	EXPECT_EQ(blockedTiles(), blockedBefore) << "no tile may open or close";
	const auto & replaced = variable("replaced");
	EXPECT_EQ(replaced["removed"].Integer(), static_cast<int>(trees.size()));
	EXPECT_GT(replaced["placed"].Integer(), 0);
	EXPECT_TRUE(replaced["kept"].Vector().empty());
	for(const auto & id : trees)
		EXPECT_FALSE(exists(id)) << id.getNum();
	EXPECT_TRUE(exists(rock)) << "only trees are replaced";
	EXPECT_TRUE(exists(inner));
	EXPECT_TRUE(exists(partial));

	const auto placed = newObstacles(namesBefore);
	EXPECT_EQ(placed.size(), static_cast<size_t>(replaced["placed"].Integer()));
	for(const auto * obstacle : placed)
	{
		EXPECT_EQ(LIBRARY->biomeHandler->convertObstacleClass(obstacle->ID), ObstacleSet::TREES) << obstacle->instanceName;
		for(const auto & tile : obstacle->getBlockedPos())
			EXPECT_TRUE(isInArea(tile)) << tile.toString();
	}
}

TEST_F(MapScriptObstacleTest, replacementWithoutFilterTouchesOnlyObstaclesInsideTheArea)
{
	startWithObstacles();
	const auto blockedBefore = blockedTiles();
	const auto partialTiles = gameState()->getMap().getObject(partial)->getBlockedPos();

	run("replaceAny", findFirst<CGPandoraBox>());

	EXPECT_EQ(blockedTiles(), blockedBefore);
	const auto & replaced = variable("replaced");
	EXPECT_EQ(replaced["removed"].Integer(), static_cast<int>(trees.size() + 2));
	EXPECT_FALSE(exists(rock));
	EXPECT_FALSE(exists(inner));
	ASSERT_TRUE(exists(partial)) << "an obstacle that reaches outside the area stays";
	EXPECT_EQ(gameState()->getMap().getObject(partial)->getBlockedPos(), partialTiles);
}

TEST_F(MapScriptObstacleTest, replacementTakesTheObstaclesOfTheNamedSet)
{
	startWithObstacles();
	const auto blockedBefore = blockedTiles();
	const auto namesBefore = objectNames();

	run("replaceAutumnTrees", findFirst<CGPandoraBox>());

	EXPECT_EQ(blockedTiles(), blockedBefore);
	const auto & replaced = variable("replaced");
	EXPECT_EQ(replaced["removed"].Integer(), static_cast<int>(trees.size()));
	EXPECT_TRUE(exists(rock));

	const auto setID = LIBRARY->identifiers()->getIdentifier(ModScope::scopeGame(), "biome", "autumnOakTrees", true);
	ASSERT_TRUE(setID.has_value());
	std::set<std::string> autumnPictures;
	for(const auto & set : LIBRARY->biomeHandler->getObstacles(ObstacleSetFilter(ObstacleSet::TREES, ETerrainId::GRASS, EMapLevel::ANY, FactionID::ANY, EAlignment::ANY)))
		if(set->id == *setID)
			for(const auto & temp : set->getObstacles())
				autumnPictures.insert(temp->animationFile.getName());
	ASSERT_FALSE(autumnPictures.empty());

	const auto placed = newObstacles(namesBefore);
	EXPECT_FALSE(placed.empty());
	for(const auto * obstacle : placed)
		EXPECT_TRUE(autumnPictures.count(obstacle->appearance->animationFile.getName())) << obstacle->appearance->animationFile.getName();
}

TEST_F(MapScriptObstacleTest, obstaclesThatNoSetFitsStayInPlace)
{
	startWithObstacles();
	const auto blockedBefore = blockedTiles();
	const size_t objectsBefore = gameState()->getMap().getObjects().size();

	run("replaceSwampTrees", findFirst<CGPandoraBox>());

	EXPECT_EQ(blockedTiles(), blockedBefore);
	const auto & replaced = variable("replaced");
	EXPECT_EQ(replaced["removed"].Integer(), 0) << "swamp trees do not grow on grass";
	EXPECT_EQ(replaced["placed"].Integer(), 0);
	EXPECT_EQ(gameState()->getMap().getObjects().size(), objectsBefore);
	for(const auto & id : trees)
		EXPECT_TRUE(exists(id));

	std::set<int3> kept;
	for(const auto & tile : replaced["kept"].Vector())
		kept.insert(int3(tile.Vector().at(0).Integer(), tile.Vector().at(1).Integer(), tile.Vector().at(2).Integer()));
	for(const auto & id : trees)
		for(const auto & tile : gameState()->getMap().getObject(id)->getBlockedPos())
			EXPECT_TRUE(kept.count(tile)) << tile.toString();
}

TEST_F(MapScriptObstacleTest, onlyTheObstaclesThatFitTheirTerrainAreReplaced)
{
	startWithObstacles(12);
	const auto blockedBefore = blockedTiles();

	run("replaceAutumnTrees", findFirst<CGPandoraBox>());

	EXPECT_EQ(blockedTiles(), blockedBefore);
	const auto & replaced = variable("replaced");
	EXPECT_GT(replaced["removed"].Integer(), 0) << "trees on grass are replaced";
	EXPECT_LT(replaced["removed"].Integer(), static_cast<int>(trees.size())) << "autumn trees do not grow on snow";
	ASSERT_FALSE(replaced["kept"].Vector().empty());
	for(const auto & tile : replaced["kept"].Vector())
	{
		const int3 pos(tile.Vector().at(0).Integer(), tile.Vector().at(1).Integer(), tile.Vector().at(2).Integer());
		EXPECT_TRUE(gameState()->getMap().getTile(pos).blocked()) << pos.toString();
	}
	size_t survivors = 0;
	for(const auto & id : trees)
		survivors += exists(id) ? 1 : 0;
	EXPECT_EQ(survivors, trees.size() - replaced["removed"].Integer());
}

TEST_F(MapScriptObstacleTest, replacementWorksOnSnow)
{
	startWithObstacles(24);
	const auto blockedBefore = blockedTiles();
	const auto namesBefore = objectNames();

	run("replaceAny", findFirst<CGPandoraBox>());

	EXPECT_EQ(blockedTiles(), blockedBefore);
	const auto & replaced = variable("replaced");
	EXPECT_GT(replaced["removed"].Integer(), 0);
	EXPECT_GT(replaced["placed"].Integer(), 0);
	for(const auto * obstacle : newObstacles(namesBefore))
		EXPECT_TRUE(obstacle->appearance->canBePlacedAt(ETerrainId::SNOW)) << obstacle->instanceName;
	EXPECT_TRUE(exists(partial));
}

TEST_F(MapScriptObstacleTest, relayoutMovesObstaclesAndKeepsThePassableRegions)
{
	startWithObstacles();
	for(int x = 9; x <= 24; x += 5)
		for(int y = 24; y >= 22; y -= 5)
			gameHandler->createObject(int3(x, y, 0), Obj::MOUNTAIN, 0, "", false);

	const auto blockedBefore = blockedTiles();
	const auto picturesBefore = obstaclePictures();
	const auto regionsBefore = passableRegions();

	run("relayout", findFirst<CGPandoraBox>());

	const auto & layout = variable("layout");
	ASSERT_FALSE(layout["removed"].Vector().empty());
	EXPECT_TRUE(layout["untouched"].Bool()) << "planning changes nothing";
	EXPECT_EQ(layout["placed"].Vector().size(), static_cast<size_t>(layout["planned"].Integer()));
	EXPECT_GT(layout["opened"].Integer(), 0);
	EXPECT_GT(layout["closed"].Integer(), 0);
	const auto blockedAfter = blockedTiles();
	EXPECT_NE(blockedAfter, blockedBefore);

	const CMap & map = gameState()->getMap();
	for(const auto & tile : blockedAfter)
	{
		if(blockedBefore.count(tile))
			continue;
		EXPECT_FALSE(map.getTile(tile).hasRoad()) << tile.toString();
		for(int dx = -1; dx <= 1; ++dx)
			for(int dy = -1; dy <= 1; ++dy)
				if(map.isInTheMap(tile + int3(dx, dy, 0)))
					EXPECT_FALSE(map.getTile(tile + int3(dx, dy, 0)).visitable()) << tile.toString();
	}

	// tiles passable in both states are connected after exactly when they were before, and no new region appears
	const auto regionsAfter = passableRegions();
	std::map<int, int> forward;
	std::map<int, int> backward;
	for(const auto & [tile, region] : regionsBefore)
	{
		if(!regionsAfter.count(tile))
			continue;
		const int after = regionsAfter.at(tile);
		EXPECT_EQ(forward.emplace(region, after).first->second, after) << "split at " << tile.toString();
		EXPECT_EQ(backward.emplace(after, region).first->second, region) << "merge at " << tile.toString();
	}
	for(const auto & [tile, region] : regionsAfter)
		EXPECT_TRUE(backward.count(region)) << "enclosed tile " << tile.toString();

	run("restoreLayout", findFirst<CGPandoraBox>());

	EXPECT_EQ(blockedTiles(), blockedBefore);
	EXPECT_EQ(obstaclePictures(), picturesBefore);
}

TEST_F(MapScriptObstacleTest, relayoutRejectsInvalidRequests)
{
	startWithObstacles();
	const auto treesBefore = trees.size();

	run("rejectLayouts", findFirst<CGPandoraBox>());

	const auto & errors = variable("layoutErrors").Vector();
	const std::vector<std::string> expected = {"is outside the map", "is not a static obstacle", "is not a template", "would cover the object", "is outside the map"};
	ASSERT_EQ(errors.size(), expected.size());
	for(size_t i = 0; i < expected.size(); ++i)
		EXPECT_NE(errors.at(i).String().find(expected.at(i)), std::string::npos) << errors.at(i).String();
	// only the rock that the script creates is added
	EXPECT_EQ(obstaclePictures().size(), treesBefore + 4);
}

TEST_F(MapScriptObstacleTest, replacementRejectsInvalidRequests)
{
	startWithObstacles();

	run("replaceErrors", findFirst<CGPandoraBox>());

	const auto & errors = variable("obstacleErrors").Vector();
	const std::vector<std::string> expected = {"is outside the map", "unknown obstacle type 'bush'", "unknown obstacle set 'noSuchSet'"};
	ASSERT_EQ(errors.size(), expected.size());
	for(size_t i = 0; i < expected.size(); ++i)
		EXPECT_NE(errors.at(i).String().find(expected.at(i)), std::string::npos) << errors.at(i).String();
}

TEST_F(MapScriptWriteTest, createsAnObstacleWithTheNamedTemplate)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.pandora({30, 30, 0});
	startGame(std::move(builder));

	run("placeSummerPine", findFirst<CGPandoraBox>());

	const auto & read = variable("pineTemplate").Vector();
	ASSERT_EQ(read.size(), 3u) << "the handler must run to the end";
	EXPECT_EQ(read.at(0).String(), "AVLPNTR0");
	EXPECT_EQ(read.at(1).String(), "core:pineTrees");
	EXPECT_EQ(read.at(2).String(), "core:object");

	const auto * summer = gameState()->getObjInstance(ObjectInstanceID(variable("pine").Integer()));
	ASSERT_NE(summer, nullptr);
	EXPECT_EQ(summer->anchorPos(), int3(10, 10, 0));
	const auto summerBlocked = summer->getBlockedPos();
	ASSERT_FALSE(summerBlocked.empty());

	run("placeSnowPine", findFirst<CGPandoraBox>());

	EXPECT_EQ(variable("snowPineTemplate").String(), "AVLSNTR0");
	const auto * snow = gameState()->getObjInstance(ObjectInstanceID(variable("snowPine").Integer()));
	ASSERT_NE(snow, nullptr);
	EXPECT_EQ(snow->anchorPos(), int3(10, 10, 0));
	EXPECT_EQ(snow->getBlockedPos(), summerBlocked);
	for(const auto & tile : snow->getBlockedPos())
		EXPECT_TRUE(gameState()->getMap().getTile(tile).blocked()) << tile.toString();
}

TEST_F(MapScriptWriteTest, rejectsTemplatesOfAnotherTypeOrTerrain)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.pandora({30, 30, 0});
	startGame(std::move(builder));
	const size_t objectsBefore = gameState()->getMap().getObjects().size();

	run("rejectTemplates", findFirst<CGPandoraBox>());

	const auto & errors = variable("templateErrors").Vector();
	const std::vector<std::string> expected = {
		"'AVLPNTR0' is not a template of this object",
		"template 'AVLSNTR0' does not allow terrain core:grass",
		"'noSuchPicture' is not a template of this object",
		"the template name is empty",
		"ok",
	};
	ASSERT_EQ(errors.size(), expected.size()) << "the handler must run to the end";
	for(size_t i = 0; i < expected.size(); ++i)
		EXPECT_NE(errors.at(i).String().find(expected.at(i)), std::string::npos) << "call " << i << ": " << errors.at(i).String();

	EXPECT_EQ(gameState()->getMap().getObjects().size(), objectsBefore + 1) << "only the call without a template places an object";
}

TEST_F(MapScriptWriteTest, anyTerrainPlacesAWinterPictureOnGrass)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.pandora({30, 30, 0});
	startGame(std::move(builder));

	run("placeSummerPine", findFirst<CGPandoraBox>());
	const auto summerBlocked = gameState()->getObjInstance(ObjectInstanceID(variable("pine").Integer()))->getBlockedPos();
	gameHandler->removeObject(gameState()->getObjInstance(ObjectInstanceID(variable("pine").Integer())), PlayerColor::NEUTRAL);

	run("placeSnowPineOnGrass", findFirst<CGPandoraBox>());

	const auto * snow = gameState()->getObjInstance(ObjectInstanceID(variable("snowPine").Integer()));
	ASSERT_NE(snow, nullptr);
	EXPECT_EQ(snow->appearance->animationFile.getName(), "AVLSNTR0");
	EXPECT_EQ(gameState()->getMap().getTile(int3(10, 10, 0)).getTerrainID(), ETerrainId::GRASS);
	EXPECT_EQ(snow->getBlockedPos(), summerBlocked);

	run("placeAnyTerrainWithoutTemplate", findFirst<CGPandoraBox>());
	EXPECT_NE(variable("anyTerrainError").String().find("anyTerrain needs a template"), std::string::npos);
}

TEST_F(MapScriptWriteTest, anyTerrainPlacesATypeThatHasNoPictureForTheTerrain)
{
	startGame(MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT));
	const auto & handler = LIBRARY->objtypeh->getHandlerFor(Obj::FROZEN_LAKE, 0);
	ASSERT_TRUE(handler.getTemplates(ETerrainId::GRASS).empty()) << "frozen lakes grow on snow only";
	const std::string animation = handler.getTemplates().front()->animationFile.getName();

	EXPECT_THROW(gameHandler->createObject(int3(10, 10, 0), Obj::FROZEN_LAKE, 0, animation, false), std::runtime_error);

	const auto * lake = gameHandler->createObject(int3(10, 10, 0), Obj::FROZEN_LAKE, 0, animation, true);
	ASSERT_NE(lake, nullptr);
	EXPECT_EQ(lake->appearance->animationFile.getName(), animation);
	EXPECT_EQ(gameState()->getMap().getTile(int3(10, 10, 0)).getTerrainID(), ETerrainId::GRASS);
	EXPECT_TRUE(gameState()->getMap().getTile(int3(10, 10, 0)).blocked());
}

TEST_F(MapScriptWriteTest, aChosenPictureMayShareTilesWithObstaclesOnly)
{
	startGame(MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT));
	gameState()->getMap().grailPos = int3(0, 35, 0);

	const auto * mountain = gameHandler->createObject(int3(20, 20, 0), Obj::MOUNTAIN, 0, "", false);
	const auto mountainTiles = mountain->getBlockedPos();
	ASSERT_FALSE(mountainTiles.empty());
	const int3 shared = *mountainTiles.begin();
	EXPECT_THROW(gameHandler->createObject(shared, Obj::PINE_TREES, 0, "", false), std::runtime_error);

	const auto * pine = gameHandler->createObject(shared, Obj::PINE_TREES, 0, "AVLPNTR0", false);
	ASSERT_NE(pine, nullptr);
	ASSERT_TRUE(vstd::contains(pine->getBlockedPos(), shared)) << "the pine must cover the shared tile";
	EXPECT_EQ(gameState()->getMap().getTile(shared).blockingObjects.size(), 2u);

	gameHandler->removeObject(mountain, PlayerColor::NEUTRAL);
	const auto & tile = gameState()->getMap().getTile(shared);
	ASSERT_EQ(tile.blockingObjects.size(), 1u);
	EXPECT_EQ(tile.blockingObjects.front(), pine->id);
	EXPECT_TRUE(tile.blocked());
	EXPECT_FALSE(tile.isClear(&tile));

	gameHandler->removeObject(pine, PlayerColor::NEUTRAL);
	EXPECT_FALSE(gameState()->getMap().getTile(shared).blocked());
}

TEST_F(MapScriptWriteTest, aChosenPictureStillRefusesTilesOfOtherObjects)
{
	startGame(MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT));
	gameState()->getMap().grailPos = int3(0, 35, 0);

	const int3 heroTile = findHeroByOwner(PLAYER)->visitablePos();
	EXPECT_THROW(gameHandler->createObject(heroTile, Obj::PINE_TREES, 0, "AVLPNTR0", false), std::runtime_error);

	const auto * monster = gameHandler->createObject(int3(20, 20, 0), Obj::MONSTER, 0, "", false);
	ASSERT_NE(monster, nullptr);
	EXPECT_THROW(gameHandler->createObject(int3(20, 20, 0), Obj::PINE_TREES, 0, "AVLPNTR0", false), std::runtime_error);
}

TEST_F(MapScriptWriteTest, revealsAnAreaToAPlayerInTheGame)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.pandora({10, 10, 0});
	startGame(std::move(builder));
	ASSERT_FALSE(gameState()->isVisibleFor(int3(30, 30, 0), PLAYER));

	run("reveal", findFirst<CGPandoraBox>());

	EXPECT_TRUE(gameState()->isVisibleFor(int3(30, 30, 0), PLAYER));
	EXPECT_TRUE(gameState()->isVisibleFor(int3(32, 30, 0), PLAYER));
	EXPECT_FALSE(gameState()->isVisibleFor(int3(33, 30, 0), PLAYER)) << "tiles beyond the radius stay hidden";

	const auto & errors = variable("revealErrors").Vector();
	const std::vector<std::string> expected = {"is not in the game", "is outside the map", "is negative"};
	ASSERT_EQ(errors.size(), expected.size()) << "the handler must run to the end";
	for(size_t i = 0; i < expected.size(); ++i)
		EXPECT_NE(errors.at(i).String().find(expected.at(i)), std::string::npos) << "call " << i << ": " << errors.at(i).String();
}

TEST_F(MapScriptWriteTest, createsTownsWithOptions)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.playerActive(PlayerColor(1)).hero({5, 30, 0}, HeroTypeID(1), PlayerColor(1));
	startGame(std::move(builder));

	run("createTowns", hero);

	const auto & ids = variable("towns").Vector();
	ASSERT_EQ(ids.size(), 4u) << "the handler must run to the end";
	std::vector<const CGTownInstance *> towns;
	for(const auto & id : ids)
		towns.push_back(gameState()->getTown(ObjectInstanceID(id.Integer())));
	for(const auto * town : towns)
		ASSERT_NE(town, nullptr);

	EXPECT_EQ(towns.at(0)->getFactionID(), FactionID::CASTLE);
	EXPECT_EQ(towns.at(0)->getOwner(), PlayerColor::NEUTRAL);
	EXPECT_TRUE(towns.at(0)->hasBuilt(BuildingID::VILLAGE_HALL));

	EXPECT_EQ(towns.at(1)->getFactionID(), FactionID::NECROPOLIS);
	EXPECT_EQ(towns.at(1)->getOwner(), PLAYER);
	for(BuildingID building : {BuildingID::FORT, BuildingID::CITADEL, BuildingID::DWELL_LVL_1})
		EXPECT_TRUE(towns.at(1)->hasBuilt(building)) << building.getNum();
	EXPECT_EQ(MetaString::createFromTextID(towns.at(1)->getNameTextID()).toString(gameState()->getMap().texts.get()), "Scripted");

	EXPECT_EQ(towns.at(2)->stacksCount(), 1);
	EXPECT_EQ(towns.at(2)->getStackCount(SlotID(0)), 5);
	EXPECT_EQ(towns.at(3)->stacksCount(), 0);
}

TEST_F(MapScriptWriteTest, rejectsTownsThatCanNotBeCreated)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.terrain({7, 7, 0}, TerrainId::WATER);
	startGame(std::move(builder));
	const size_t objectsBefore = gameState()->getMap().getObjects().size();

	run("rejectTowns", hero);

	const auto & errors = variable("townErrors").Vector();
	const std::vector<std::string> expected = {
		"faction 'noSuchFaction' has no town",
		"faction 'neutral' has no town",
		"towns need passable land",
		"is neither neutral nor a player in the game",
		"the faction has no building 150",
		"at most 7 fit",
		"invalid garrison stack",
	};
	ASSERT_EQ(errors.size(), expected.size()) << "the handler must run to the end";
	for(size_t i = 0; i < expected.size(); ++i)
		EXPECT_NE(errors.at(i).String().find(expected.at(i)), std::string::npos) << "call " << i << ": " << errors.at(i).String();
	EXPECT_EQ(gameState()->getMap().getObjects().size(), objectsBefore) << "rejected calls place nothing";
}

TEST_F(MapScriptWriteTest, setOwnerGivesTownsAsACapture)
{
	auto builder = MapScriptTest::baseMap(EMapFormat::SOD, WRITE_MAP_SCRIPT);
	builder.playerActive(PlayerColor(1)).hero({5, 30, 0}, HeroTypeID(1), PlayerColor(1));
	builder.town({10, 10, 0}, FactionID::CASTLE, PLAYER);
	builder.town({28, 20, 0}, FactionID::CASTLE, PlayerColor::NEUTRAL);
	startGame(std::move(builder));

	auto towns = findAll<CGTownInstance>();
	ASSERT_EQ(towns.size(), 2u);
	auto * owned = towns.at(0)->getOwner() == PLAYER ? towns.at(0) : towns.at(1);
	auto * neutral = owned == towns.at(0) ? towns.at(1) : towns.at(0);
	gameHandler->buildStructureForced(owned->id, BuildingID::CAPITOL);
	gameHandler->buildStructureForced(neutral->id, BuildingID::CAPITOL);
	ASSERT_FALSE(gameState()->isVisibleFor(neutral->visitablePos(), PLAYER));

	run("captureTown", neutral);

	EXPECT_EQ(neutral->getOwner(), PLAYER);
	EXPECT_FALSE(neutral->hasCapitol()) << "a player keeps one capitol";
	EXPECT_TRUE(owned->hasCapitol());
	EXPECT_TRUE(gameState()->isVisibleFor(neutral->visitablePos(), PLAYER));

	gameState()->players.at(PlayerColor(1)).daysWithoutCastle = 6;
	run("giveTownToBlue", neutral);

	EXPECT_EQ(neutral->getOwner(), PlayerColor(1));
	EXPECT_FALSE(gameState()->players.at(PlayerColor(1)).daysWithoutCastle.has_value()) << "the loss countdown stops";
}
