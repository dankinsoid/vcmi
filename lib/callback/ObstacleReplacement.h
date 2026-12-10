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
