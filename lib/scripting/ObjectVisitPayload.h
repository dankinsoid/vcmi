/*
 * ObjectVisitPayload.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include <vcmi/scripting/ApiTags.h>

#include "../constants/EntityIdentifiers.h"

class CGObjectInstance;
class CGHeroInstance;

/// Visit of a map object reported to the onObjectVisited hook of adventure map scripts.
/// Everything except `object` and `hero` is captured when the visit starts.
struct DLL_LINKAGE ObjectVisitPayload final : public scripting::ApiSerializable<ObjectVisitPayload>
{
	static constexpr std::string_view luaName = "ObjectVisit";
	static constexpr std::string_view luaDescription =
		"A finished visit of a hero to a map object, passed to the `onObjectVisited` function of a map script.";

	const CGObjectInstance * object = nullptr;
	const CGHeroInstance * hero = nullptr;
	PlayerColor player;
	PlayerColor previousOwner;
	std::string objectType;
	std::string objectSubtype;
	int32_t x = 0;
	int32_t y = 0;
	int32_t z = 0;

	template<typename Serializer>
	void serializeScript(Serializer & s)
	{
		s("object",        object,        "Visited object, or nil if the visit removed it, such as a defeated monster.");
		s("hero",          hero,          "Visiting hero, or nil if the hero died during the visit.");
		s("player",        player,        "Owner of the visiting hero when the visit started.");
		s("previousOwner", previousOwner, "Owner of the object when the visit started. Differs from the current owner after a capture.");
		s("objectType",    objectType,    "Scoped JSON key of the object type, as returned by `MapObject:getTypeName`.");
		s("objectSubtype", objectSubtype, "Scoped JSON key of the object subtype, as returned by `MapObject:getSubtypeName`.");
		s("x",             x,             "X coordinate of the tile the object is visited from.");
		s("y",             y,             "Y coordinate of the tile the object is visited from.");
		s("z",             z,             "Level of the tile the object is visited from.");
	}
};
