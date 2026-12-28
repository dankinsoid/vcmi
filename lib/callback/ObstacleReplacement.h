/*
 * ObstacleReplacement.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../mapObjects/ObstacleSetHandler.h"
#include "../int3.h"
#include "../constants/EntityIdentifiers.h"

/// Selects the obstacle sets that fill the area in IGameEventCallback::replaceObstacles; both lists empty selects every static object
struct ObstacleReplacementFilter
{
	std::vector<ObstacleSet::EObstacleType> types; ///< also selects which old obstacles are replaced
	std::vector<si32> sets; ///< ids of obstacle sets
};

struct ObstacleReplacementResult
{
	int removed = 0;
	int placed = 0;
	std::vector<int3> kept; ///< tiles of obstacles that stay because their tiles can not be refilled
};

/// A static obstacle on the map, or one to put there
struct ObstaclePiece
{
	std::string name; ///< instance name of an obstacle on the map, empty for one to put there
	MapObjectID type;
	MapObjectSubID subtype;
	std::string animation;
	int3 position; ///< bottom-right tile of the picture
};

/// Result of IGameEventCallback::planObstacleRelayout; applying it is IGameEventCallback::changeObstacles
struct ObstacleLayout
{
	std::vector<ObstaclePiece> removed;
	std::vector<ObstaclePiece> placed;
	std::vector<int3> opened; ///< tiles that the removed obstacles cover and the placed ones do not
	std::vector<int3> closed; ///< tiles that only the placed obstacles cover
};
