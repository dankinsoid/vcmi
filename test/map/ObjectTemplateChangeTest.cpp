/*
 * ObjectTemplateChangeTest.cpp, part of VCMI engine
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
#include "../../lib/mapObjectConstructors/AObjectTypeHandler.h"
#include "../../lib/mapObjectConstructors/CObjectClassesHandler.h"
#include "../../lib/mapObjects/CGHeroInstance.h"
#include "../../lib/networkPacks/PacksForClient.h"
#include "../../lib/serializer/CMemorySerializer.h"

namespace
{
const PlayerColor PLAYER = PlayerColor(0);
const int3 HERO_POS(5, 5, 0);
const int3 MINE_POS(12, 12, 0);

bool sameTiles(const ObjectTemplate & a, const ObjectTemplate & b)
{
	for(int x = 0; x < 8; ++x)
		for(int y = 0; y < 8; ++y)
			if(a.isBlockedAt(x, y) != b.isBlockedAt(x, y) || a.isVisitableAt(x, y) != b.isVisitableAt(x, y))
				return false;
	return true;
}

std::vector<int3> square(const int3 & topLeft, int side)
{
	std::vector<int3> result;
	for(int y = 0; y < side; ++y)
		for(int x = 0; x < side; ++x)
			result.push_back(topLeft + int3(x, y, 0));
	return result;
}
}

class ObjectTemplateChangeTest : public TinyMapGameTest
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
			.hero(HERO_POS, HeroTypeID(0), PLAYER);
		startWithMap(std::move(builder));
		gameState()->getMap().grailPos = int3(30, 30, 0);
		server = std::make_unique<GameHandlerTestServer>(gameState(), PLAYER);
		gameHandler = std::make_unique<CGameHandler>(*server, gameState());

		findMinePictures();
	}

	/// A mine type with a grass picture and a snow picture on the same tiles
	void findMinePictures()
	{
		for(const auto & subtype : LIBRARY->objtypeh->knownSubObjects(Obj::MINE))
		{
			const auto & handler = LIBRARY->objtypeh->getHandlerFor(Obj::MINE, subtype);
			const auto grass = handler.getTemplates(ETerrainId::GRASS);
			const auto snow = handler.getTemplates(ETerrainId::SNOW);
			for(const auto & onGrass : grass)
				for(const auto & onSnow : snow)
					if(onGrass != onSnow && onGrass->animationFile != onSnow->animationFile && sameTiles(*onGrass, *onSnow) && !onSnow->canBePlacedAt(ETerrainId::GRASS))
					{
						mineSubtype = subtype;
						grassPicture = onGrass;
						snowPicture = onSnow;
						return;
					}
		}
	}

	const CGObjectInstance * placeMine()
	{
		const auto * mine = gameHandler->createObject(MINE_POS, Obj::MINE, mineSubtype, grassPicture->animationFile.getName(), false);
		EXPECT_NE(mine, nullptr);
		return mine;
	}

	void paintSnow()
	{
		gameHandler->changeTerrain(square(MINE_POS - int3(3, 3, 0), 6), ETerrainId::SNOW);
	}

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
	MapObjectSubID mineSubtype;
	std::shared_ptr<const ObjectTemplate> grassPicture;
	std::shared_ptr<const ObjectTemplate> snowPicture;
};

TEST_F(ObjectTemplateChangeTest, packReplacesThePictureAndKeepsTheObject)
{
	ASSERT_NE(grassPicture, nullptr) << "no mine has pictures for both grass and snow";
	const auto * mine = placeMine();
	gameHandler->setOwner(mine, PLAYER);
	const auto id = mine->id;
	const auto blocking = gameState()->getMap().getTile(MINE_POS).blockingObjects;
	const auto visitable = gameState()->getMap().getTile(MINE_POS).visitableObjects;

	SetObjectTemplate pack;
	pack.object = id;
	pack.appearance = snowPicture;
	gameState()->apply(pack);

	const auto * same = gameState()->getMap().getObject(id);
	EXPECT_EQ(same, mine);
	EXPECT_EQ(same->appearance->animationFile, snowPicture->animationFile);
	EXPECT_EQ(same->getOwner(), PLAYER);
	EXPECT_EQ(gameState()->getMap().getTile(MINE_POS).blockingObjects, blocking);
	EXPECT_EQ(gameState()->getMap().getTile(MINE_POS).visitableObjects, visitable);
}

TEST_F(ObjectTemplateChangeTest, serverAcceptsAFittingPictureCaseInsensitively)
{
	ASSERT_NE(grassPicture, nullptr);
	const auto * mine = placeMine();
	paintSnow();

	std::string name = snowPicture->animationFile.getName();
	for(auto & c : name)
		c = std::toupper(c);
	gameHandler->setObjectTemplate(mine, name);

	EXPECT_EQ(mine->appearance->animationFile, snowPicture->animationFile);

	gameHandler->setObjectTemplate(mine, snowPicture->animationFile.getName());
	EXPECT_EQ(mine->appearance->animationFile, snowPicture->animationFile) << "the same picture again is not an error";
}

TEST_F(ObjectTemplateChangeTest, serverRejectsUnfitPictures)
{
	ASSERT_NE(grassPicture, nullptr);
	const auto * mine = placeMine();
	const auto before = mine->appearance;

	EXPECT_NE(errorOf([&]{ gameHandler->setObjectTemplate(mine, snowPicture->animationFile.getName()); }).find("does not allow terrain"), std::string::npos)
		<< "snow picture on grass";
	EXPECT_NE(errorOf([&]{ gameHandler->setObjectTemplate(mine, "noSuchPicture"); }).find("is not a template of this object"), std::string::npos);
	EXPECT_NE(errorOf([&]{ gameHandler->setObjectTemplate(mine, "AVLPNTR0"); }).find("is not a template of this object"), std::string::npos)
		<< "picture of another type";
	EXPECT_NE(errorOf([&]{ gameHandler->setObjectTemplate(mine, ""); }).find("template name is empty"), std::string::npos);
	EXPECT_NE(errorOf([&]{ gameHandler->setObjectTemplate(findHeroByOwner(PLAYER), "AH00_E"); }).find("not replaceable"), std::string::npos);
	EXPECT_NE(errorOf([&]{ gameHandler->setObjectTemplate(nullptr, "x"); }).find("not on the map"), std::string::npos);
	EXPECT_EQ(mine->appearance, before);
}

TEST_F(ObjectTemplateChangeTest, serverRejectsPicturesOnOtherTiles)
{
	const auto & handler = LIBRARY->objtypeh->getHandlerFor(Obj::MOUNTAIN, 0);
	const auto templates = handler.getTemplates(ETerrainId::GRASS);
	ASSERT_GT(templates.size(), 1u);

	const auto first = templates.front();
	const auto other = std::find_if(templates.begin(), templates.end(), [&](const auto & candidate) { return !sameTiles(*first, *candidate); });
	ASSERT_NE(other, templates.end()) << "all mountains block the same tiles";

	const auto * mountain = gameHandler->createObject(int3(20, 20, 0), Obj::MOUNTAIN, 0, first->animationFile.getName(), false);
	EXPECT_NE(errorOf([&]{ gameHandler->setObjectTemplate(mountain, (*other)->animationFile.getName()); }).find("other tiles"), std::string::npos);
	EXPECT_EQ(mountain->appearance->animationFile, first->animationFile);
}

TEST_F(ObjectTemplateChangeTest, savedGameKeepsTheNewPicture)
{
	ASSERT_NE(grassPicture, nullptr);
	const auto * mine = placeMine();
	paintSnow();
	gameHandler->setObjectTemplate(mine, snowPicture->animationFile.getName());
	const auto id = mine->id;

	CMemorySerializer save;
	gameState()->saveGame(save.oser);
	CMemorySerializer load(save.extractBuffer());
	auto loadedState = std::make_shared<CGameState>();
	loadedState->preInit(LIBRARY);
	load.iser.cb = loadedState.get();
	loadedState->loadGame(load.iser);

	const auto * loaded = loadedState->getMap().getObject(id);
	ASSERT_NE(loaded, nullptr);
	EXPECT_EQ(loaded->appearance->animationFile, snowPicture->animationFile);
	EXPECT_TRUE(loaded->blockingAt(MINE_POS));
	EXPECT_TRUE(loaded->visitableAt(loaded->visitablePos()));
}
