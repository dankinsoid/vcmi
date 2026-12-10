/*
 * IGameInfoCallback.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include "../../LuaWrapper.h"
#include "../MethodRegistrar.h"

#include "../../../lib/callback/IGameInfoCallback.h"

#include <vcmi/scripting/Service.h>

class CGObjectInstance;
class CGHeroInstance;
class CGTownInstance;
struct TerrainTile;
class Faction;
class HeroType;
class ResourceType;
class JsonNode;
enum class EMapDifficulty : uint8_t;

namespace scripting::api
{

class IGameInfoCallbackProxy : public RawPointerWrapper<const GameCb, IGameInfoCallbackProxy>
{
public:
	static constexpr std::string_view luaName = "Game";
	static constexpr std::string_view luaDescription =
		"Adventure-map query interface. Provides world-level "
		"lookups: current date, players, towns, heroes, and map objects accessible to the "
		"calling script's owner.";

	static void registerMethods(MethodRegistrar & R);

	static int getMapVariable(lua_State * L);
	static int hasMapVariable(lua_State * L);
	static Calendar getCalendar(const GameCb & object);
	static EMapDifficulty getDifficulty(const GameCb & object);
	static bool playerIsHuman(const GameCb & object, PlayerColor player);
	static EPlayerStatus getPlayerStatus(const GameCb & object, PlayerColor player);
	static int getResource(const GameCb & object, PlayerColor player, const ResourceType & resource);
	static const Faction * getPlayerFaction(const GameCb & object, PlayerColor player);
	static bool wasQuestProposed(const GameCb & object, const CGObjectInstance & target, PlayerColor player);
	static const CGHeroInstance * getHeroByType(const GameCb & object, const HeroType & heroType);
	static bool playerDestroyedObject(const GameCb & object, PlayerColor player, const CGObjectInstance & target);
	/// Resolves a map object by its instance name, or nullptr when the name is empty or unknown.
	static const CGObjectInstance * getObjectByName(const GameCb & object, const std::string & objectName);
	static const TerrainTile * getTile(const GameCb & object, int32_t x, int32_t y, int32_t z);
	static bool isTileFree(const GameCb & object, int32_t x, int32_t y, int32_t z);
	static bool isVisibleFor(const GameCb & object, int32_t x, int32_t y, int32_t z, PlayerColor player);
	static std::vector<const CGObjectInstance *> getObjectsOnTile(const GameCb & object, int32_t x, int32_t y, int32_t z);
	static std::vector<const CGObjectInstance *> getGuardingCreatures(const GameCb & object, int32_t x, int32_t y, int32_t z);
	static std::vector<const CGObjectInstance *> getObjectsInArea(const GameCb & object, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t z);
	static std::vector<const CGTownInstance *> getTowns(const GameCb & object);
	static const CGTownInstance * getTownByObject(const GameCb & object, const CGObjectInstance & target);
};

}
