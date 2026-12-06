/*
 * MapObject.h, part of VCMI engine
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

#include "../../../lib/mapObjects/CGObjectInstance.h"

namespace scripting::api
{

class MapObjectProxy : public RawPointerWrapper<const CGObjectInstance, MapObjectProxy>
{
public:
	static constexpr std::string_view luaName = "MapObject";
	static constexpr std::string_view luaDescription =
		"A handle to an adventure-map object (event, town, monster, resource, ...): its identity, owner, "
		"type and position. Parameters of this type also accept a TownInstance or a HeroInstance. A handle "
		"errors when used after its object is removed from the map.";

	static void registerMethods(MethodRegistrar & R);
};

}
