/*
 * MapObjectBindings.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include "../LuaObjectOptions.h"
#include "../MethodRegistrar.h"

#include "../../../lib/GameLibrary.h"
#include "../../../lib/int3.h"
#include "../../../lib/mapObjectConstructors/AObjectTypeHandler.h"
#include "../../../lib/mapObjectConstructors/CObjectClassesHandler.h"
#include "../../../lib/mapObjects/CGObjectInstance.h"
#include "../../../lib/mapObjects/ObjectTemplate.h"

namespace scripting::api
{

/// Position of an object as scripts see it: the visitable tile, or the anchor tile for objects that can not be visited.
inline int3 scriptPositionOf(const CGObjectInstance & object)
{
	return object.isVisitable() ? object.visitablePos() : object.anchorPos();
}

/// Shared bindings for proxies whose underlying C++ type derives from CGObjectInstance.
template<class Leaf>
class MapObjectBindings
{
public:
	static void registerMethods(MethodRegistrar & R)
	{
		R.template method<&CGObjectInstance::getOwner, Leaf>("getOwner",
			{"Player that owns this object, or the neutral player when unowned."},
			"Returns the owner of this map object.");
		R.template function<&getInstanceName>("getInstanceName",
			{"The object's unique instance name, as set in the map editor or auto-generated."},
			"Returns the map-unique instance name identifying this object. Store it in a map variable "
			"to refer to the object later and resolve it with Game:getObjectByName.");
		R.template function<&getId>("getId",
			{"Object identifier, as accepted by Game:getObj."},
			"Returns the identifier of this object. Identifiers of removed objects may be reused, so "
			"store the instance name to refer to an object across turns.");
		R.template function<&getPosition>("getPosition",
			{"x, y and z (level) of the tile."},
			"Returns the tile a hero visits this object from, or the anchor tile of an object that "
			"can not be visited.");
		R.template function<&getTypeName>("getTypeName",
			{"Scoped JSON key of the object type, e.g. 'core:creatureBank'."},
			"Returns the type of this object as declared in the object configuration.");
		R.template function<&getSubtypeName>("getSubtypeName",
			{"Scoped JSON key of the object subtype, e.g. 'core:cyclopsStockpile'."},
			"Returns the subtype of this object as declared in the object configuration.");
		R.template function<&getTemplate>("getTemplate",
			{"The picture of this object."},
			"Returns the picture the object is drawn with. Placing an object of the same type and subtype with "
			"this animation as the 'template' option of AdventureServer:createObject gives the same picture.");
	}

private:
	static std::string getInstanceName(const Leaf & object)
	{
		return object.instanceName;
	}

	static ObjectInstanceID getId(const Leaf & object)
	{
		return object.id;
	}

	static int3 getPosition(const Leaf & object)
	{
		return scriptPositionOf(object);
	}

	static std::string getTypeName(const Leaf & object)
	{
		return LIBRARY->objtypeh->getJsonKey(object.ID);
	}

	static LuaObjectTemplate getTemplate(const Leaf & object)
	{
		if(!object.appearance)
			throw std::runtime_error("getTemplate: object " + object.instanceName + " has no template");

		LuaObjectTemplate result;
		result.animation = object.appearance->animationFile.getName();
		result.type = getTypeName(object);
		result.subtype = getSubtypeName(object);
		return result;
	}

	static std::string getSubtypeName(const Leaf & object)
	{
		return object.getObjectHandler().getJsonKey();
	}
};

}
