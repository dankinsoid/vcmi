/*
 * LuaObjectOptions.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include <vcmi/scripting/ApiTags.h>

namespace scripting::api
{

struct LuaObjectTemplate final : ApiSerializable<LuaObjectTemplate>
{
	static constexpr std::string_view luaName = "ObjectTemplate";
	static constexpr std::string_view luaDescription = "The picture of a map object: its animation and the type and subtype it belongs to.";

	std::string animation;
	std::string type;
	std::string subtype;

	template<typename Serializer>
	void serializeScript(Serializer & s)
	{
		s("animation", animation, "Name of the animation as the engine stores it; accepted by the 'template' option of AdventureServer:createObject.");
		s("type",      type,      "Scoped JSON key of the object type, as MapObject:getTypeName returns it.");
		s("subtype",   subtype,   "Scoped JSON key of the object subtype, as MapObject:getSubtypeName returns it.");
	}
};

struct LuaObjectOptions final : ApiSerializable<LuaObjectOptions>
{
	static constexpr std::string_view luaName = "ObjectOptions";
	static constexpr std::string_view luaDescription = "Optional settings of an object placed by AdventureServer:createObject.";

	std::optional<std::string> templateName;
	std::optional<bool> anyTerrain;

	template<typename Serializer>
	void serializeScript(Serializer & s)
	{
		s("template", templateName, "Animation name of the picture to place, from MapObject:getTemplate, in any letter case. "
			"The picture may share tiles with other obstacles, as pictures on maps do; any other object on a tile still refuses it. "
			"Default: a random picture among those of the terrain that fit there, on free tiles.");
		s("anyTerrain", anyTerrain, "Only with 'template': places the picture even where its terrain does not allow it, such as a "
			"snow picture on grass, for seasonal pictures. Every other check of createObject stays. "
			"AdventureServer:setObjectTemplate reads only this option. Default: false.");
	}
};

}
