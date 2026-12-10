/*
 * IGameInfoCallback.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "IGameInfoCallback.h"

#include <vcmi/Faction.h>
#include <vcmi/HeroType.h>
#include <vcmi/Player.h>
#include <vcmi/ResourceType.h>

#include "../../LuaCallWrapper.h"
#include "../../LuaContext.h"

#include "../adventure/HeroInstance.h"
#include "../library/MapObjectBindings.h"

#include "../../../lib/GameLibrary.h"
#include "../../../lib/CPlayerState.h"
#include "../../../lib/StartInfo.h"
#include "../../../lib/callback/IGameInfoCallback.h"
#include "../../../lib/constants/Enumerations.h"
#include "../../../lib/gameState/CGameState.h"
#include "../../../lib/mapObjects/CGHeroInstance.h"
#include "../../../lib/mapObjects/CGObjectInstance.h"
#include "../../../lib/mapObjects/CGTownInstance.h"
#include "../../../lib/mapObjects/Quest.h"
#include "../../../lib/mapping/CMap.h"
#include "../../../lib/mapping/TerrainTile.h"
#include "../../../lib/mapping/MapDifficulty.h"

namespace scripting::api
{

void IGameInfoCallbackProxy::registerMethods(MethodRegistrar & R)
{
	R.method<&GameCb::getHero>("getHero",
		{{"objectID", "Map object identifier of the hero to fetch."}}, {},
		"Returns the hero by its object identifier, or nil if not found.");
	R.method<&GameCb::tryGetObj>("getObj",
		{{"objectID", "Map object identifier of the object to fetch."}}, {},
		"Returns the map object by its identifier, or nil if not found.");
	R.function<&IGameInfoCallbackProxy::getResource>("getResource",
		{
			{"player",   "Player whose treasury is queried."},
			{"resource", "Resource to read, as returned by Services:getResourceByName."}
		},
		{"Amount of that resource the player currently owns."},
		"Returns the amount of the given resource owned by the player.");
	R.function<&IGameInfoCallbackProxy::getCalendar>("getCalendar",
		{"Calendar for the current in-game date."},
		"Returns the calendar object for the current in-game date.");
	R.function<&IGameInfoCallbackProxy::getDifficulty>("getDifficulty",
		{"Current game difficulty; compare against ENUM.Difficulty (pawn..king)."},
		"Returns the current game difficulty level.");
	R.cfunction<&IGameInfoCallbackProxy::getMapVariable>("getMapVariable",
		{
			{"name", "string", "Name of the variable to read, as stored with AdventureServer:setMapVariable."}
		},
		{"any", "The stored value, or nil when nothing was ever stored under that name."},
		"Reads back a named value saved earlier with AdventureServer:setMapVariable. "
		"Values survive saving and loading, so this is how a script remembers state between visits. "
		"Variables belong to the calling script: the map script and each mod see only their own.");
	R.cfunction<&IGameInfoCallbackProxy::hasMapVariable>("hasMapVariable",
		{
			{"name", "string", "Name of the variable to check."}
		},
		{"boolean", "True when a value has been stored under that name."},
		"Checks whether a variable of the calling script has ever been set, which lets a script tell \"unset\" apart from a stored value of 0 or false.");
	R.function<&IGameInfoCallbackProxy::playerIsHuman>("playerIsHuman",
		{{"player", "Player color index to check."}},
		{"True when that player is controlled by a human, false for an AI or an unused color."},
		"Tells whether the given player is controlled by a human.");
	R.function<&IGameInfoCallbackProxy::getPlayerStatus>("getPlayerStatus",
		{{"player", "Player whose status is queried."}},
		{"Current status; compare against ENUM.PlayerStatus."},
		"Returns whether the player is still playing, has won, or has been defeated.");
	R.function<&IGameInfoCallbackProxy::getPlayerFaction>("getPlayerFaction",
		{{"player", "Player whose starting faction is queried."}},
		{"The town faction the player began the map with, or nil when the player has none."},
		"Returns the town faction a player started the map with.");
	R.function<&IGameInfoCallbackProxy::wasQuestProposed>("wasQuestProposed",
		{
			{"target", "The quest source (seer hut / quest guard) to check."},
			{"player", "Player to check."}
		},
		{"True once the player has already been offered the object's active quest."},
		"Tells whether a player has already seen the object's current quest proposed, so a script can show "
		"the progression text instead of the proposal text on a repeat visit.");
	R.function<&IGameInfoCallbackProxy::getHeroByType>("getHeroByType",
		{{"heroType", "Hero type to look for, as returned by Services:getHeroTypeByName."}},
		{"The hero of that type currently on the map, or nil when no such hero exists."},
		"Finds the hero of the given type placed on the map.");
	R.function<&IGameInfoCallbackProxy::playerDestroyedObject>("playerDestroyedObject",
		{
			{"player", "Player to check."},
			{"target", "Map object to check, e.g. a wandering monster or a hero."}
		},
		{"True when that player destroyed the object."},
		"Tells whether the given player destroyed the given map object.");
	R.function<&IGameInfoCallbackProxy::getObjectByName>("getObjectByName",
		{{"objectName", "Instance name of the object, as resolved through the questObjects table."}},
		{"The map object with that instance name, or nil when the name is empty or unknown."},
		"Looks up a map object by its instance name.");
	R.method<&GameCb::getMapSize>("getMapSize",
		{"Width, height and number of levels (2 for maps with an underground)."},
		"Returns the dimensions of the map. Valid coordinates are 0 to width - 1, 0 to height - 1 and 0 to levels - 1.");
	R.function<&IGameInfoCallbackProxy::getTile>("getTile",
		{{"x"}, {"y"}, {"z", "Level, 0 for the surface."}},
		{"The tile, or nil when the position is outside the map."},
		"Returns the tile at the given position.");
	R.function<&IGameInfoCallbackProxy::isTileFree>("isTileFree",
		{{"x"}, {"y"}, {"z", "Level, 0 for the surface."}},
		{"False outside the map."},
		"True if the tile is land of a passable terrain, not blocked by an object and not guarded by a wandering "
		"monster: the tiles the engine spawns wandering monsters on.");
	R.function<&IGameInfoCallbackProxy::isVisibleFor>("isVisibleFor",
		{{"x"}, {"y"}, {"z", "Level, 0 for the surface."}, {"player", "Player whose team fog of war is checked."}},
		{"False outside the map and for the neutral player."},
		"True if the tile is revealed to the team of the player.");
	R.function<&IGameInfoCallbackProxy::getObjectsOnTile>("getObjectsOnTile",
		{{"x"}, {"y"}, {"z", "Level, 0 for the surface."}},
		{"Objects ordered by identifier; empty outside the map."},
		"Returns the objects that can be visited on the tile or block it.");
	R.function<&IGameInfoCallbackProxy::getGuardingCreatures>("getGuardingCreatures",
		{{"x"}, {"y"}, {"z", "Level, 0 for the surface."}},
		{"Monsters ordered by identifier; empty outside the map."},
		"Returns the monsters that attack a hero stepping on the tile, regardless of fog of war.");
	R.function<&IGameInfoCallbackProxy::getObjectsInArea>("getObjectsInArea",
		{{"x1"}, {"y1"}, {"x2"}, {"y2"}, {"z", "Level, 0 for the surface."}},
		{"Objects ordered by identifier."},
		"Returns the objects whose position, as returned by MapObject:getPosition, lies in the rectangle between "
		"the two corners, both included.");
	R.function<&IGameInfoCallbackProxy::getTowns>("getTowns",
		{"Towns ordered by identifier."},
		"Returns every town on the map.");
	R.function<&IGameInfoCallbackProxy::getTownByObject>("getTownByObject",
		{{"target", "Map object, for example one returned by getObjectsOnTile."}},
		{"The same object as a town, or nil when it is not a town."},
		"Returns the town interface of a map object.");
}

int IGameInfoCallbackProxy::getMapVariable(lua_State * L)
{
	LuaStack S(L);

	const GameCb * object;
	S.getNonNull(1, object);
	std::string name;
	S.get(2, name);

	JsonNode value = object->gameState().getMap().getScriptVariables().get(LuaContext::scriptScope(L), name);
	S.clear();
	S.push(value);
	return 1;
}

int IGameInfoCallbackProxy::hasMapVariable(lua_State * L)
{
	LuaStack S(L);

	const GameCb * object;
	S.getNonNull(1, object);
	std::string name;
	S.get(2, name);

	bool result = object->gameState().getMap().getScriptVariables().has(LuaContext::scriptScope(L), name);
	S.clear();
	S.push(result);
	return 1;
}

Calendar IGameInfoCallbackProxy::getCalendar(const GameCb & object)
{
	return object.getCalendar();
}

EMapDifficulty IGameInfoCallbackProxy::getDifficulty(const GameCb & object)
{
	return static_cast<EMapDifficulty>(object.getStartInfo()->difficulty);
}

bool IGameInfoCallbackProxy::playerIsHuman(const GameCb & object, PlayerColor player)
{
	const auto * state = object.tryGetPlayerState(player);
	return state && state->isHuman();
}

EPlayerStatus IGameInfoCallbackProxy::getPlayerStatus(const GameCb & object, PlayerColor player)
{
	return object.getPlayerStatus(player);
}

int IGameInfoCallbackProxy::getResource(const GameCb & object, PlayerColor player, const ResourceType & resource)
{
	return object.getResource(player, resource.getId());
}

const Faction * IGameInfoCallbackProxy::getPlayerFaction(const GameCb & object, PlayerColor player)
{
	const auto & players = object.getStartInfo()->playerInfos;
	auto it = players.find(player);
	if(it == players.end() || !it->second.castle.hasValue())
		return nullptr;

	return it->second.castle.toEntity(LIBRARY);
}

bool IGameInfoCallbackProxy::wasQuestProposed(const GameCb & object, const CGObjectInstance & target, PlayerColor player)
{
	const auto * questSource = dynamic_cast<const QuestSource *>(&target);
	const Quest * activeQuest = questSource ? questSource->getActiveQuest() : nullptr;
	return activeQuest && activeQuest->isKnownTo(player);
}

const CGHeroInstance * IGameInfoCallbackProxy::getHeroByType(const GameCb & object, const HeroType & heroType)
{
	for(const auto & mapObject : object.gameState().getMap().objects)
	{
		const auto * heroObject = dynamic_cast<const CGHeroInstance *>(mapObject.get());
		if(heroObject && heroObject->getHeroTypeID() == heroType.getId())
			return heroObject;
	}
	return nullptr;
}

bool IGameInfoCallbackProxy::playerDestroyedObject(const GameCb & object, PlayerColor player, const CGObjectInstance & target)
{
	const auto * state = object.tryGetPlayerState(player);
	return state && state->destroyedObjects.count(target.id) != 0;
}

const CGObjectInstance * IGameInfoCallbackProxy::getObjectByName(const GameCb & object, const std::string & objectName)
{
	if(objectName.empty())
		return nullptr;

	const auto & names = object.gameState().getMap().instanceNames;
	auto it = names.find(objectName);
	return it != names.end() ? it->second.get() : nullptr;
}

const TerrainTile * IGameInfoCallbackProxy::getTile(const GameCb & object, int32_t x, int32_t y, int32_t z)
{
	const int3 pos(x, y, z);
	if(!object.isInTheMap(pos))
		return nullptr;
	return object.getTile(pos);
}

bool IGameInfoCallbackProxy::isTileFree(const GameCb & object, int32_t x, int32_t y, int32_t z)
{
	const int3 pos(x, y, z);
	return object.isInTheMap(pos) && object.gameState().isTileFree(pos, true);
}

bool IGameInfoCallbackProxy::isVisibleFor(const GameCb & object, int32_t x, int32_t y, int32_t z, PlayerColor player)
{
	// CGameState::isVisibleFor dereferences the team of any other player without a check
	if(player != PlayerColor::NEUTRAL && !player.isSpectator() && object.getPlayerTeam(player) == nullptr)
		throw std::runtime_error("Game:isVisibleFor: player " + std::to_string(player.getNum()) + " is not in the game");

	return object.isVisibleFor(int3(x, y, z), player);
}

std::vector<const CGObjectInstance *> IGameInfoCallbackProxy::getObjectsOnTile(const GameCb & object, int32_t x, int32_t y, int32_t z)
{
	const int3 pos(x, y, z);
	if(!object.isInTheMap(pos))
		return {};

	const TerrainTile * tile = object.getTile(pos);
	std::vector<ObjectInstanceID> ids = tile->visitableObjects;
	ids.insert(ids.end(), tile->blockingObjects.begin(), tile->blockingObjects.end());
	std::sort(ids.begin(), ids.end());
	ids.erase(std::unique(ids.begin(), ids.end()), ids.end());

	std::vector<const CGObjectInstance *> result;
	result.reserve(ids.size());
	for(const auto & id : ids)
		result.push_back(object.getObj(id));
	return result;
}

std::vector<const CGObjectInstance *> IGameInfoCallbackProxy::getGuardingCreatures(const GameCb & object, int32_t x, int32_t y, int32_t z)
{
	const int3 pos(x, y, z);
	if(!object.isInTheMap(pos))
		return {};

	// GameCb::getGuardingCreatures throws on tiles hidden from the viewer
	auto result = object.gameState().guardingCreatures(pos);
	std::sort(result.begin(), result.end(), [](const CGObjectInstance * a, const CGObjectInstance * b) { return a->id < b->id; });
	// CGameState::guardingCreatures lists a monster standing on the tile twice
	result.erase(std::unique(result.begin(), result.end()), result.end());
	return result;
}

std::vector<const CGObjectInstance *> IGameInfoCallbackProxy::getObjectsInArea(const GameCb & object, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t z)
{
	const auto [minX, maxX] = std::minmax(x1, x2);
	const auto [minY, maxY] = std::minmax(y1, y2);

	std::vector<const CGObjectInstance *> result;
	// CMap::objects is indexed by object identifier, so the result is ordered by it
	for(const auto & mapObject : object.gameState().getMap().objects)
	{
		if(!mapObject)
			continue;

		const int3 pos = scriptPositionOf(*mapObject);
		if(pos.z == z && pos.x >= minX && pos.x <= maxX && pos.y >= minY && pos.y <= maxY)
			result.push_back(mapObject.get());
	}
	return result;
}

std::vector<const CGTownInstance *> IGameInfoCallbackProxy::getTowns(const GameCb & object)
{
	std::vector<ObjectInstanceID> ids = object.gameState().getMap().getAllTowns();
	std::sort(ids.begin(), ids.end());

	std::vector<const CGTownInstance *> result;
	result.reserve(ids.size());
	for(const auto & id : ids)
	{
		const CGTownInstance * town = object.getTown(id);
		if(!town)
			throw std::runtime_error("Game:getTowns: town list holds object " + std::to_string(id.getNum()) + ", which is not a town");
		result.push_back(town);
	}
	return result;
}

const CGTownInstance * IGameInfoCallbackProxy::getTownByObject(const GameCb & object, const CGObjectInstance & target)
{
	return object.getTown(target.id);
}

}
