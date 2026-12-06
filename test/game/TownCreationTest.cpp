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

#include "../mock/TinyMapGameTest.h"

#include "../../lib/GameLibrary.h"
#include "../../lib/mapObjects/CGTownInstance.h"

namespace
{
const PlayerColor PLAYER = PlayerColor(0);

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
