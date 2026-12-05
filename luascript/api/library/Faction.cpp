/*
 * api/Faction.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "Faction.h"

#include "EntityBindings.h"
#include "../Registry.h"

#include "../../../lib/GameLibrary.h"
#include "../../../lib/entities/building/CBuilding.h"
#include "../../../lib/entities/faction/CFaction.h"
#include "../../../lib/entities/faction/CTown.h"
#include "../../../lib/modding/IdentifierStorage.h"
#include "../../../lib/modding/ModScope.h"

namespace scripting::api
{

void FactionProxy::registerMethods(MethodRegistrar & R)
{
	EntityBindings<Faction>::registerMethods(R);

	R.method<&Faction::hasTown>("hasTown", {},
		"True if this faction has town belonging to it in the game. Usually true for all factions other than neutral");
	R.function<&FactionProxy::getBuildingByName>("getBuildingByName",
		{{"name", "Key of the building in the faction's town, such as 'fort', or a scoped key such as 'core:fort'."}},
		{"The building, or nil when the town of this faction has no such building."},
		"Returns a building of this faction's town, including buildings that mods add to it.");
}

const CBuilding * FactionProxy::getBuildingByName(const Faction & faction, const std::string & name)
{
	const CTown * town = faction.getId().toFaction()->getTown();
	if(!town)
		return nullptr;

	const auto building = LIBRARY->identifiers()->getIdentifier(ModScope::scopeGame(), town->getBuildingScope(), name, true);
	if(!building)
		return nullptr;

	return town->buildings.at(BuildingID(*building)).get();
}

}
