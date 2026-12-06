/*
 * TownCreationOptions.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../constants/EntityIdentifiers.h"
#include "../int3.h"

/// Town placed during the game by IGameEventCallback::createTown
struct TownCreationOptions
{
	FactionID faction;
	int3 visitablePosition;
	PlayerColor owner = PlayerColor::NEUTRAL;
	/// Built together with their requirements; absent gives the starting buildings of a map town
	std::optional<std::vector<BuildingID>> buildings;
	/// Absent gives a neutral town the random garrison of a map town and an owned town none
	std::optional<std::vector<std::pair<CreatureID, int>>> garrison;
	/// Absent gives a random name of the faction that no town on the map has
	std::optional<std::string> name;
};
