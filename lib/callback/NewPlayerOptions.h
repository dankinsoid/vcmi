/*
 * NewPlayerOptions.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../constants/EntityIdentifiers.h"

/// AI player brought into a running game by IGameEventCallback::addPlayer
struct NewPlayerOptions
{
	/// Neutral town the player gets as a capture
	ObjectInstanceID town;
	/// Faction of the player's tavern heroes; absent gives the faction of the town
	std::optional<FactionID> faction;
	/// Player whose team the new player joins; absent gives a team allied with nobody
	std::optional<PlayerColor> team;
	/// Whether a native tavern hero with a full army stands in the town
	bool hero = true;
};
