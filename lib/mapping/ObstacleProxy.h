/*
 * ObstacleProxy.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#pragma once

#include "../rmg/RmgObject.h"
#include "../callback/ObstacleReplacement.h"
#include "CMapEditManager.h"

#include <cstddef>
#include <deque>

class CMapEditManager;
class CGObjectInstance;
class ObjectTemplate;
class IGameInfoCallback;
class ObstacleSetFilter;
class CMap;

class DLL_LINKAGE ObstacleProxy
{
    //Base class generating random obstacles for RMG and map editor
public:
	ObstacleProxy() = default;
	virtual ~ObstacleProxy() = default;

	void collectPossibleObstacles(TerrainId terrain);
	bool prepareBiome(const ObstacleSetFilter & filter, vstd::RNG & rand);
	/// Restricts the obstacles to the templates of these sets
	void useObstacleSets(const std::vector<std::shared_ptr<ObstacleSet>> & obstacleSets);

	void addBlockedTile(const int3 & tile);

	void setBlockedArea(const rmg::Area & area);

	void clearBlockedArea();

	virtual bool isProhibited(const rmg::Area& objArea) const;

	virtual std::pair<bool, bool> verifyCoverage(const int3 & t) const;

	virtual void placeObject(rmg::Object & object, std::set<std::shared_ptr<CGObjectInstance>> & instances);

	virtual std::set<std::shared_ptr<CGObjectInstance>> createObstacles(vstd::RNG & rand, IGameInfoCallback * cb);

	virtual bool isInTheMap(const int3& tile) = 0;
	
	void finalInsertion(CMapEditManager * manager, const std::set<std::shared_ptr<CGObjectInstance>> & instances);

	virtual void postProcess(const rmg::Object& object) {};

protected:
	static constexpr size_t DEFAULT_RECENT_OBSTACLE_QUEUE_SIZE = 10;

	int getWeightedObjects(const int3& tile, vstd::RNG& rand, IGameInfoCallback * cb, std::list<rmg::Object>& allObjects, std::vector<std::pair<rmg::Object*, int3>>& weightedObjects);
	void sortObstacles();

	void clearRecentObstacleQueue();
	void recordPlacedObstacleTemplate(const ObjectTemplate * templ);
	bool isObstacleTemplateRecentlyUsed(const ObjectTemplate * templ) const;

	/// Last N successfully placed obstacle templates are avoided on the next rolls (see DEFAULT_RECENT_OBSTACLE_QUEUE_SIZE). A size bucket with no remaining variants is skipped in favor of smaller obstacles.
	size_t recentObstacleQueueMaxSize = DEFAULT_RECENT_OBSTACLE_QUEUE_SIZE;
	std::deque<const ObjectTemplate *> recentPlacedObstacleTemplates;

	rmg::Area blockedArea;

	using ObstacleVector = std::vector<std::shared_ptr<const ObjectTemplate>>;
	std::map<int, ObstacleVector> obstaclesBySize;
	using ObstaclePair = std::pair<int, ObstacleVector>;
	std::vector<ObstaclePair> possibleObstacles;
};

class DLL_LINKAGE EditorObstaclePlacer : public ObstacleProxy
{
public:
	EditorObstaclePlacer(CMap* map);

	bool isInTheMap(const int3& tile) override;

	std::set<std::shared_ptr<CGObjectInstance>> placeObstacles(vstd::RNG& rand);

private:
	CMap* map;
};

struct DLL_LINKAGE ObstacleReplacementPlan
{
	std::vector<ObjectInstanceID> removed;
	std::vector<std::shared_ptr<CGObjectInstance>> placed; ///< not yet in the map
	std::vector<int3> kept; ///< tiles of obstacles that stay because their tiles can not be refilled
};

/// Replaces static obstacles lying entirely inside the area so that exactly the same tiles stay blocked
class DLL_LINKAGE ObstacleReplacementPlacer final : public ObstacleProxy
{
public:
	ObstacleReplacementPlacer(const CMap & map, const rmg::Area & area);

	bool isInTheMap(const int3 & tile) override;
	bool isProhibited(const rmg::Area & objArea) const override;

	/// Tiles that no obstacle covers after createObstacles
	std::vector<int3> unfilledTiles() const;

	/// Reads the map only; the caller removes and adds the objects. Takes randomness from \p rand
	static ObstacleReplacementPlan plan(const CMap & map, IGameInfoCallback * cb, const std::vector<int3> & tiles, const ObstacleReplacementFilter & filter, vstd::RNG & rand);

	/// New shapes for the obstacles lying inside the area, keeping the connectivity of the free tiles. Reads the map only
	static ObstacleLayout planRelayout(const CMap & map, IGameInfoCallback * cb, const std::vector<int3> & tiles, vstd::RNG & rand);

	/// The template of a static obstacle type that changeObstacles puts in for this animation name, or nullptr
	static std::shared_ptr<const ObjectTemplate> findObstacleTemplate(MapObjectID type, MapObjectSubID subtype, const std::string & animation);

private:
	/// Drops templates that findObstacleTemplate would resolve to other blocked tiles
	void keepRestorableTemplates();

	const CMap & map;
};
