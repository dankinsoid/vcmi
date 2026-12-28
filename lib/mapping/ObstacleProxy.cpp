/*
 * ObstacleProxy.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"
#include "ObstacleProxy.h"
#include "CMap.h"
#include "../mapObjectConstructors/AObjectTypeHandler.h"
#include "../mapObjectConstructors/CObjectClassesHandler.h"
#include "../mapObjects/CGObjectInstance.h"
#include "../mapObjects/ObjectTemplate.h"
#include "../mapObjects/ObstacleSetHandler.h"
#include "../GameLibrary.h"
#include "TerrainTile.h"
#include "../callback/IGameInfoCallback.h"

#include <algorithm>
#include <vstd/RNG.h>

namespace
{

TObstacleTypes getObstacleSetsForType(ObstacleSetFilter filter, ObstacleSet::EObstacleType type)
{
	filter.setType(type);
	return LIBRARY->biomeHandler->getObstacles(filter);
}

bool addMountainSet(ObstacleSetFilter & localFilter, vstd::RNG & rand, std::vector<std::shared_ptr<ObstacleSet>> & obstacleSets, size_t & selectedSets)
{
	localFilter.setType(ObstacleSet::EObstacleType::MOUNTAINS);
	TObstacleTypes mountainSets = LIBRARY->biomeHandler->getObstacles(localFilter);

	if (mountainSets.empty())
		return false;

	obstacleSets.push_back(*RandomGeneratorUtil::nextItem(mountainSets, rand));
	selectedSets++;
	logGlobal->info("Mountain set added");
	return true;
}

void addTreeSets(ObstacleSetFilter & localFilter, vstd::RNG & rand, std::vector<std::shared_ptr<ObstacleSet>> & obstacleSets, size_t & selectedSets)
{
	localFilter.setType(ObstacleSet::EObstacleType::TREES);
	TObstacleTypes treeSets = LIBRARY->biomeHandler->getObstacles(localFilter);

	const size_t treeSetsCount = std::min<size_t>(treeSets.size(), rand.nextInt(1, 2));
	for (size_t i = 0; i < treeSetsCount; i++)
	{
		obstacleSets.push_back(*RandomGeneratorUtil::nextItem(treeSets, rand));
		selectedSets++;
	}
	logGlobal->info("Added %d tree sets", static_cast<int>(treeSetsCount));
}

void addLargeLakeOrCraterSet(ObstacleSetFilter & localFilter, vstd::RNG & rand, std::vector<std::shared_ptr<ObstacleSet>> & obstacleSets, size_t & selectedSets)
{
	localFilter.setTypes({ObstacleSet::EObstacleType::LAKES, ObstacleSet::EObstacleType::CRATERS});
	TObstacleTypes largeSets = LIBRARY->biomeHandler->getObstacles(localFilter);

	if (largeSets.empty())
		return;

	obstacleSets.push_back(*RandomGeneratorUtil::nextItem(largeSets, rand));
	selectedSets++;
	logGlobal->info("Added large set of type %s", obstacleSets.back()->getType());
}

size_t addRockSets(ObstacleSetFilter & localFilter, vstd::RNG & rand, std::vector<std::shared_ptr<ObstacleSet>> & obstacleSets, size_t & selectedSets, int minCount, int maxCount)
{
	localFilter.setType(ObstacleSet::EObstacleType::ROCKS);
	TObstacleTypes rockSets = LIBRARY->biomeHandler->getObstacles(localFilter);

	const size_t rockSetsCount = std::min<size_t>(rockSets.size(), rand.nextInt(minCount, maxCount));
	for (size_t i = 0; i < rockSetsCount; i++)
	{
		obstacleSets.push_back(*RandomGeneratorUtil::nextItem(rockSets, rand));
		selectedSets++;
	}
	logGlobal->info("Added %d rock sets", static_cast<int>(rockSetsCount));
	return rockSetsCount;
}

void addPlantSets(ObstacleSetFilter & localFilter, vstd::RNG & rand, std::vector<std::shared_ptr<ObstacleSet>> & obstacleSets, size_t & selectedSets, size_t rockSetsCount)
{
	localFilter.setType(ObstacleSet::EObstacleType::PLANTS);
	TObstacleTypes plantSets = LIBRARY->biomeHandler->getObstacles(localFilter);

	const auto plantUpper = static_cast<int>(std::max<size_t>(3 - rockSetsCount, 2));
	const size_t plantSetsCount = std::min<size_t>(plantSets.size(), rand.nextInt(1, plantUpper));
	for (size_t i = 0; i < plantSetsCount; i++)
	{
		obstacleSets.push_back(*RandomGeneratorUtil::nextItem(plantSets, rand));
		selectedSets++;
	}
	logGlobal->info("Added %d plant sets", static_cast<int>(plantSetsCount));
}

/// Adds up to \p maxAdd sets (1 or 2) from two categories. If maxAdd >= 2 and both pools non-empty, adds one from each (distinct types).
/// If maxAdd == 1 or a full pair is impossible, adds one random set from any non-empty pool. Returns count added (0, 1, or 2).
size_t addFromCategoryPair(
	vstd::RNG & rand,
	TObstacleTypes & poolA,
	TObstacleTypes & poolB,
	std::vector<std::shared_ptr<ObstacleSet>> & obstacleSets,
	size_t & selectedSets,
	size_t maxAdd)
{
	if (maxAdd == 0)
		return 0;

	if (maxAdd >= 2 && !poolA.empty() && !poolB.empty())
	{
		std::shared_ptr<ObstacleSet> first;
		std::shared_ptr<ObstacleSet> second;

		if (rand.nextInt(0, 1) == 0)
		{
			auto itA = RandomGeneratorUtil::nextItem(poolA, rand);
			first = *itA;
			poolA.erase(itA);
			auto itB = RandomGeneratorUtil::nextItem(poolB, rand);
			second = *itB;
			poolB.erase(itB);
		}
		else
		{
			auto itB = RandomGeneratorUtil::nextItem(poolB, rand);
			first = *itB;
			poolB.erase(itB);
			auto itA = RandomGeneratorUtil::nextItem(poolA, rand);
			second = *itA;
			poolA.erase(itA);
		}

		obstacleSets.push_back(first);
		obstacleSets.push_back(second);
		selectedSets += 2;
		return 2;
	}

	if (poolA.empty() && poolB.empty())
		return 0;

	TObstacleTypes * pool = nullptr;
	if (!poolA.empty() && !poolB.empty())
		pool = (rand.nextInt(0, 1) == 0) ? &poolA : &poolB;
	else if (!poolA.empty())
		pool = &poolA;
	else
		pool = &poolB;

	auto it = RandomGeneratorUtil::nextItem(*pool, rand);
	std::shared_ptr<ObstacleSet> one = *it;
	pool->erase(it);
	obstacleSets.push_back(one);
	selectedSets++;
	return 1;
}

void addLeftoverPairedSmallSets(
	ObstacleSetFilter localFilter,
	vstd::RNG & rand,
	std::vector<std::shared_ptr<ObstacleSet>> & obstacleSets,
	size_t & selectedSets,
	size_t maxSmallSets,
	size_t minSmallSets)
{
	if (maxSmallSets < minSmallSets)
		return;

	const int targetSmall = rand.nextInt(static_cast<int>(minSmallSets), static_cast<int>(maxSmallSets));
	size_t addedSmall = 0;

	TObstacleTypes structurePool = getObstacleSetsForType(localFilter, ObstacleSet::EObstacleType::STRUCTURES);
	TObstacleTypes animalPool = getObstacleSetsForType(localFilter, ObstacleSet::EObstacleType::ANIMALS);
	TObstacleTypes rockPool = getObstacleSetsForType(localFilter, ObstacleSet::EObstacleType::ROCKS);
	TObstacleTypes plantPool = getObstacleSetsForType(localFilter, ObstacleSet::EObstacleType::PLANTS);
	TObstacleTypes otherPool = getObstacleSetsForType(localFilter, ObstacleSet::EObstacleType::OTHER);

	RandomGeneratorUtil::randomShuffle(structurePool, rand);
	RandomGeneratorUtil::randomShuffle(animalPool, rand);
	RandomGeneratorUtil::randomShuffle(rockPool, rand);
	RandomGeneratorUtil::randomShuffle(plantPool, rand);
	RandomGeneratorUtil::randomShuffle(otherPool, rand);

	while (addedSmall < static_cast<size_t>(targetSmall))
	{
		const size_t budget = static_cast<size_t>(targetSmall) - addedSmall;

		const size_t beforeIter = addedSmall;

		{
			const size_t n = addFromCategoryPair(
				rand,
				structurePool,
				animalPool,
				obstacleSets,
				selectedSets,
				std::min<size_t>(budget, 2));
			addedSmall += n;
			if (n > 0)
				logGlobal->info("Added %d structure/animal obstacle set(s)", static_cast<int>(n));
		}

		// One OTHER set after structures/animals attempt (mirrors former small-set + other fill).
		{
			const size_t bAfterSa = static_cast<size_t>(targetSmall) - addedSmall;
			if (bAfterSa >= 1 && !otherPool.empty())
			{
				obstacleSets.push_back(otherPool.back());
				otherPool.pop_back();
				selectedSets++;
				addedSmall++;
				logGlobal->info("Added set of other obstacles");
			}
		}

		if (addedSmall >= static_cast<size_t>(targetSmall))
			break;

		const size_t bAfterOther = static_cast<size_t>(targetSmall) - addedSmall;
		{
			const size_t n = addFromCategoryPair(
				rand,
				rockPool,
				plantPool,
				obstacleSets,
				selectedSets,
				std::min<size_t>(bAfterOther, 2));
			addedSmall += n;
			if (n > 0)
				logGlobal->info("Added %d rock/plant obstacle set(s)", static_cast<int>(n));
		}

		if (addedSmall == beforeIter)
			break;
	}
}

} // namespace

void ObstacleProxy::collectPossibleObstacles(TerrainId terrain)
{
	//get all possible obstacles for this terrain
	for(auto primaryID : LIBRARY->objtypeh->knownObjects())
	{
		for(auto secondaryID : LIBRARY->objtypeh->knownSubObjects(primaryID))
		{
			auto & handler = LIBRARY->objtypeh->getHandlerFor(primaryID, secondaryID);
			if(handler.isStaticObject())
			{
				for(const auto & temp : handler.getTemplates())
				{
					if(temp->canBePlacedAt(terrain) && temp->getBlockMapOffset().isValid())
						obstaclesBySize[temp->getBlockedOffsets().size()].push_back(temp);
				}
			}
		}
	}
	sortObstacles();
	clearRecentObstacleQueue();
}

void ObstacleProxy::sortObstacles()
{
	for(const auto & o : obstaclesBySize)
	{
		possibleObstacles.emplace_back(o);
	}
	std::ranges::sort(possibleObstacles, [](const ObstaclePair &p1, const ObstaclePair &p2) -> bool
	{
		return p1.first > p2.first; //bigger obstacles first
	});
}

void ObstacleProxy::clearRecentObstacleQueue()
{
	recentPlacedObstacleTemplates.clear();
}

void ObstacleProxy::recordPlacedObstacleTemplate(const ObjectTemplate * templ)
{
	if (!templ || recentObstacleQueueMaxSize == 0)
		return;

	recentPlacedObstacleTemplates.push_back(templ);
	while (recentPlacedObstacleTemplates.size() > recentObstacleQueueMaxSize)
		recentPlacedObstacleTemplates.pop_front();
}

bool ObstacleProxy::isObstacleTemplateRecentlyUsed(const ObjectTemplate * templ) const
{
	if (!templ || recentObstacleQueueMaxSize == 0)
		return false;

	return std::find(recentPlacedObstacleTemplates.begin(), recentPlacedObstacleTemplates.end(), templ)
		!= recentPlacedObstacleTemplates.end();
}

bool ObstacleProxy::prepareBiome(const ObstacleSetFilter & filter, vstd::RNG & rand)
{
	possibleObstacles.clear();

	std::vector<std::shared_ptr<ObstacleSet>> obstacleSets;
	size_t selectedSets = 0;

	const size_t MINIMUM_SETS = 3; // Original Lava has only 4 types of sets
	const size_t MAXIMUM_SETS = 7;
	const size_t MIN_SMALL_SETS = 3;
	const size_t MAX_SMALL_SETS = 5;

	const auto terrain = filter.getTerrain();
	auto localFilter = filter;

	if (!addMountainSet(localFilter, rand, obstacleSets, selectedSets))
	{
		logGlobal->warn("No mountain sets found for terrain %s", TerrainId::encode(terrain.getNum()));
		// FIXME: Do we ever want to generate obstacles without any mountains?
	}

	addTreeSets(localFilter, rand, obstacleSets, selectedSets);
	addLargeLakeOrCraterSet(localFilter, rand, obstacleSets, selectedSets);

	const size_t rockSetsCount = addRockSets(localFilter, rand, obstacleSets, selectedSets, 1, 2);
	addPlantSets(localFilter, rand, obstacleSets, selectedSets, rockSetsCount);

	// Up to maxSmallSets paired small sets (structures+animals, then rocks+plants per iteration).
	const size_t maxSmallSets = std::min<size_t>(MAX_SMALL_SETS, std::max(MIN_SMALL_SETS, MAXIMUM_SETS - selectedSets));
	addLeftoverPairedSmallSets(localFilter, rand, obstacleSets, selectedSets, maxSmallSets, MIN_SMALL_SETS);

	if (selectedSets >= MINIMUM_SETS || (terrain == TerrainId::WATER && selectedSets > 0))
	{
		useObstacleSets(obstacleSets);
		return true;
	}

	return false; // Proceed with old method
}

void ObstacleProxy::useObstacleSets(const std::vector<std::shared_ptr<ObstacleSet>> & obstacleSets)
{
	obstaclesBySize.clear();
	possibleObstacles.clear();
	for (const auto & os : obstacleSets)
	{
		for (const auto & temp : os->getObstacles())
		{
			if (temp->getBlockMapOffset().isValid())
				obstaclesBySize[temp->getBlockedOffsets().size()].push_back(temp);
		}
	}

	sortObstacles();
	clearRecentObstacleQueue();
}

void ObstacleProxy::addBlockedTile(const int3& tile)
{
	blockedArea.add(tile);
}

void ObstacleProxy::setBlockedArea(const rmg::Area& area)
{
	blockedArea = area;
}

void ObstacleProxy::clearBlockedArea()
{
	blockedArea.clear();
}

bool ObstacleProxy::isProhibited(const rmg::Area& objArea) const
{
	return false;
};

int ObstacleProxy::getWeightedObjects(const int3 & tile, vstd::RNG & rand, IGameInfoCallback * cb, std::list<rmg::Object> & allObjects, std::vector<std::pair<rmg::Object*, int3>> & weightedObjects)
{
	int maxWeight = std::numeric_limits<int>::min();
	for(auto & possibleObstacle : possibleObstacles)
	{
		if(!possibleObstacle.first)
			continue;

		auto shuffledObstacles = possibleObstacle.second;
		RandomGeneratorUtil::randomShuffle(shuffledObstacles, rand);

		ObstacleVector templatesToTry;
		for (const auto & temp : shuffledObstacles)
		{
			if (!isObstacleTemplateRecentlyUsed(temp.get()))
				templatesToTry.push_back(temp);
		}
		// All variants in this bucket were used recently: skip tier and try smaller obstacles.
		if (templatesToTry.empty())
			continue;

		for(const auto & temp : templatesToTry)
		{
			auto & handler = LIBRARY->objtypeh->getHandlerFor(temp->id, temp->subid);
			auto obj = handler.create(cb, temp);
			allObjects.emplace_back(obj);
			rmg::Object * rmgObject = &allObjects.back();
			for(const auto & offset : obj->getBlockedOffsets())
			{
				auto newPos = tile - offset;

				if(!isInTheMap(newPos))
					continue;

				rmgObject->setPosition(newPos);

				bool isInTheMapEntirely = true;
				for (const auto & t : rmgObject->getArea().getTiles())
				{
					if (!isInTheMap(t))
					{
						isInTheMapEntirely = false;
						break;
					}

				}
				if (!isInTheMapEntirely)
				{
					continue;
				}

				if(isProhibited(rmgObject->getArea()))
					continue;

				int coverageBlocked = 0;
				int coveragePossible = 0;
				//do not use area intersection in optimization purposes
				for(const auto & t : rmgObject->getArea().getTilesVector())
				{
					auto coverage = verifyCoverage(t);
					if(coverage.first)
						++coverageBlocked;
					if(coverage.second)
						++coveragePossible;
				}

				int coverageOverlap = possibleObstacle.first - coverageBlocked - coveragePossible;
				int weight = possibleObstacle.first + coverageBlocked - coverageOverlap * possibleObstacle.first;
				assert(coverageOverlap >= 0);

				if(weight > maxWeight)
				{
					weightedObjects.clear();
					maxWeight = weight;
					weightedObjects.emplace_back(rmgObject, rmgObject->getPosition());
					if(weight > 0)
						break;
				}
				else if(weight == maxWeight)
					weightedObjects.emplace_back(rmgObject, rmgObject->getPosition());

			}
		}

		if(maxWeight > 0)
			break;
	}

	return maxWeight;
}

std::set<std::shared_ptr<CGObjectInstance>> ObstacleProxy::createObstacles(vstd::RNG & rand, IGameInfoCallback * cb)
{
	//reverse order, since obstacles begin in bottom-right corner, while the map coordinates begin in top-left
	auto blockedTiles = blockedArea.getTilesVector();
	int tilePos = 0;
	std::set<std::shared_ptr<CGObjectInstance>> objs;

	while(!blockedArea.empty() && tilePos < blockedArea.getTilesVector().size())
	{
		auto tile = blockedArea.getTilesVector()[tilePos];

		std::list<rmg::Object> allObjects;
		std::vector<std::pair<rmg::Object*, int3>> weightedObjects;
		int maxWeight = getWeightedObjects(tile, rand, cb, allObjects, weightedObjects);

		if(weightedObjects.empty())
		{
			tilePos += 1;
			continue;
		}

		auto objIter = RandomGeneratorUtil::nextItem(weightedObjects, rand);
		objIter->first->setPosition(objIter->second);
		placeObject(*objIter->first, objs);

		for (const auto * inst : objIter->first->instances())
		{
			if (inst->object().appearance)
			{
				recordPlacedObstacleTemplate(inst->object().appearance.get());
				break;
			}
		}

		blockedArea.subtract(objIter->first->getArea());
		tilePos = 0;

		postProcess(*objIter->first);

		if(maxWeight < 0)
			logGlobal->warn("Placed obstacle with negative weight at %s", objIter->second.toString());

		for(auto & o : allObjects)
		{
			if(&o != objIter->first)
				o.clear();
		}
	}

	return objs;
}

//FIXME: Only editor placer obstacles directly

void ObstacleProxy::finalInsertion(CMapEditManager * manager, const std::set<std::shared_ptr<CGObjectInstance>> & instances)
{
	manager->insertObjects(instances); //insert as one operation - for undo purposes
}

std::pair<bool, bool> ObstacleProxy::verifyCoverage(const int3 & t) const
{
	return {blockedArea.contains(t), false};
}

void ObstacleProxy::placeObject(rmg::Object & object, std::set<std::shared_ptr<CGObjectInstance>> & instances)
{
	for (const auto * instance : object.instances())
	{
		instances.insert(instance->pointer());
	}
}

EditorObstaclePlacer::EditorObstaclePlacer(CMap* map):
	map(map)
{
}

bool EditorObstaclePlacer::isInTheMap(const int3& tile)
{
	return map->isInTheMap(tile);
}

std::set<std::shared_ptr<CGObjectInstance>> EditorObstaclePlacer::placeObstacles(vstd::RNG & rand)
{
	auto obstacles = createObstacles(rand, map->cb);
	finalInsertion(map->getEditManager(), obstacles);
	return obstacles;
}

ObstacleReplacementPlacer::ObstacleReplacementPlacer(const CMap & map, const rmg::Area & area):
	map(map)
{
	setBlockedArea(area);
	// a size bucket skipped as recently used would leave one-tile gaps unfilled
	recentObstacleQueueMaxSize = 0;
}

bool ObstacleReplacementPlacer::isInTheMap(const int3 & tile)
{
	return map.isInTheMap(tile);
}

bool ObstacleReplacementPlacer::isProhibited(const rmg::Area & objArea) const
{
	return !blockedArea.contains(objArea);
}

std::vector<int3> ObstacleReplacementPlacer::unfilledTiles() const
{
	return blockedArea.getTilesVector();
}

ObstacleReplacementPlan ObstacleReplacementPlacer::plan(const CMap & map, IGameInfoCallback * cb, const std::vector<int3> & tiles, const ObstacleReplacementFilter & filter, vstd::RNG & rand)
{
	const std::set<int3> area(tiles.begin(), tiles.end());
	const bool restricted = !filter.types.empty() || !filter.sets.empty();

	std::vector<ObstacleSet::EObstacleType> allTypes;
	for (int type = ObstacleSet::MOUNTAINS; type <= ObstacleSet::OTHER; ++type)
		allTypes.push_back(static_cast<ObstacleSet::EObstacleType>(type));

	auto selectSets = [&](TerrainId terrain, EMapLevel level)
	{
		auto sets = LIBRARY->biomeHandler->getObstacles(ObstacleSetFilter(filter.types.empty() ? allTypes : filter.types, terrain, level, FactionID::ANY, EAlignment::ANY));
		if (!filter.sets.empty())
			vstd::erase_if(sets, [&](const auto & set) { return !vstd::contains(filter.sets, set->id); });
		return sets;
	};

	std::set<ObstacleSet::EObstacleType> replacedTypes(filter.types.begin(), filter.types.end());
	if (replacedTypes.empty())
		for (const auto & set : selectSets(TerrainId::ANY_TERRAIN, EMapLevel::ANY))
			replacedTypes.insert(set->getType());

	std::set<ObjectInstanceID> selected;
	for (const auto & tile : area)
	{
		for (const auto & id : map.getTile(tile).blockingObjects)
		{
			const auto * obj = map.getObject(id);
			if (!obj || !obj->getObjectHandler().isStaticObject())
				continue;
			if (restricted && !replacedTypes.count(LIBRARY->biomeHandler->convertObstacleClass(obj->ID)))
				continue;

			const auto blocked = obj->getBlockedPos();
			if (std::ranges::all_of(blocked, [&](const int3 & t) { return area.count(t) > 0; }))
				selected.insert(id);
		}
	}

	ObstacleReplacementPlan result;
	std::vector<ObjectInstanceID> kept;
	while (true)
	{
		std::set<int3> refill;
		for (const auto & id : selected)
		{
			const auto blocked = map.getObject(id)->getBlockedPos();
			refill.insert(blocked.begin(), blocked.end());
		}
		// a tile that another object still blocks stays blocked without a new obstacle
		std::erase_if(refill, [&](const int3 & t)
		{
			return std::ranges::any_of(map.getTile(t).blockingObjects, [&](const ObjectInstanceID & id) { return !selected.count(id); });
		});

		std::map<std::pair<TerrainId, int>, rmg::Tileset> groups;
		for (const auto & tile : refill)
			groups[{map.getTile(tile).getTerrainID(), tile.z}].insert(tile);

		result.placed.clear();
		std::set<int3> unfilled;
		for (const auto & [key, groupTiles] : groups)
		{
			rmg::Area groupArea;
			groupArea.assign(groupTiles);
			ObstacleReplacementPlacer placer(map, groupArea);
			if (restricted)
				placer.useObstacleSets(selectSets(key.first, static_cast<EMapLevel>(key.second)));
			else
			{
				const ObstacleSetFilter biomeFilter(ObstacleSet::EObstacleType::INVALID, key.first, static_cast<EMapLevel>(key.second), FactionID::ANY, EAlignment::ANY);
				if (!placer.prepareBiome(biomeFilter, rand))
					placer.collectPossibleObstacles(key.first);
			}

			const auto placed = placer.createObstacles(rand, cb);
			result.placed.insert(result.placed.end(), placed.begin(), placed.end());
			for (const auto & tile : placer.unfilledTiles())
				unfilled.insert(tile);
		}

		if (unfilled.empty())
			break;

		// each pass keeps at least one obstacle, so the loop ends
		for (auto it = selected.begin(); it != selected.end();)
		{
			const auto blocked = map.getObject(*it)->getBlockedPos();
			if (std::ranges::any_of(blocked, [&](const int3 & t) { return unfilled.count(t) > 0; }))
			{
				kept.push_back(*it);
				it = selected.erase(it);
			}
			else
				++it;
		}
	}

	std::ranges::sort(result.placed, [](const auto & a, const auto & b) { return a->anchorPos() < b->anchorPos(); });
	result.removed.assign(selected.begin(), selected.end());

	std::set<int3> keptTiles;
	for (const auto & id : kept)
	{
		const auto blocked = map.getObject(id)->getBlockedPos();
		keptTiles.insert(blocked.begin(), blocked.end());
	}
	result.kept.assign(keptTiles.begin(), keptTiles.end());
	return result;
}

namespace
{

/// Whether removing the obstacle and putting it back by its animation name restores its blocked tiles
bool isRestorable(MapObjectID type, MapObjectSubID subtype, const ObjectTemplate & templ)
{
	const auto found = ObstacleReplacementPlacer::findObstacleTemplate(type, subtype, templ.animationFile.getName());
	return found && found->getBlockedOffsets() == templ.getBlockedOffsets();
}

/// Moves the boundary between blocked and free land one tile at a time, so that free tiles are never cut apart or joined
class ObstacleShapeShifter
{
public:
	ObstacleShapeShifter(const CMap & map, const IGameInfoCallback & cb, const std::set<int3> & area, std::set<int3> & blocked, vstd::RNG & rand)
		: map(map), cb(cb), area(area), blocked(blocked), initial(blocked), rand(rand)
	{
	}

	void run()
	{
		const int target = static_cast<int>(initial.size());

		int eroded = 0;
		const int toErode = target * rand.nextInt(50, 80) / 100;
		while(eroded < toErode)
		{
			const int changed = changeClump(rand.nextInt(4, 24), false);
			if(changed == 0)
				break;
			eroded += changed;
		}

		// land without obstacles gets some too
		const int land = static_cast<int>(std::ranges::count_if(area, [this](const int3 & t) { return isWalkable(t); }));
		const int goal = rand.nextInt(std::max(target * 7 / 10, land / 10), std::max(target * 13 / 10, land / 4));

		int grown = 0;
		const int toGrow = goal - static_cast<int>(blocked.size());
		while(grown < toGrow)
		{
			const int changed = changeClump(std::min(rand.nextInt(6, 30), toGrow - grown), true);
			if(changed == 0)
				break;
			grown += changed;
		}
	}

private:
	/// Land that a hero can walk on once no obstacle covers it
	bool isWalkable(const int3 & t) const
	{
		if(!map.isInTheMap(t))
			return false;
		const TerrainTile & tile = map.getTile(t);
		return tile.isLand() && tile.getTerrain()->isPassable();
	}

	bool isFree(const int3 & t) const
	{
		if(!isWalkable(t) || blocked.count(t))
			return false;
		const TerrainTile & tile = map.getTile(t);
		// tiles of the shifted obstacles are free once they leave the blocked set
		return initial.count(t) || tile.visitable() || !tile.blocked();
	}

	bool isGuarded(const int3 & t) const
	{
		return map.isInTheMap(t) && !cb.getGuardingCreatures(t).empty();
	}

	/// Visitable objects and the tiles they are approached from keep their surroundings
	bool isNearVisitable(const int3 & t) const
	{
		for(int dx = -1; dx <= 1; ++dx)
			for(int dy = -1; dy <= 1; ++dy)
			{
				const int3 other = t + int3(dx, dy, 0);
				if(map.isInTheMap(other) && map.getTile(other).visitable())
					return true;
			}
		return false;
	}

	/// Whether the free tiles around \p t are connected to each other without it
	bool hasOneNeighbourGroup(const int3 & t, bool guardsBlock) const
	{
		std::vector<int3> ring;
		for(int dx = -1; dx <= 1; ++dx)
			for(int dy = -1; dy <= 1; ++dy)
			{
				const int3 other = t + int3(dx, dy, 0);
				if(other != t && isFree(other) && !(guardsBlock && isGuarded(other)))
					ring.push_back(other);
			}

		if(ring.empty())
			return false;

		std::vector<int3> connected{ring.back()};
		ring.pop_back();
		for(size_t i = 0; i < connected.size(); ++i)
		{
			std::erase_if(ring, [&](const int3 & other)
			{
				if(std::abs(other.x - connected[i].x) > 1 || std::abs(other.y - connected[i].y) > 1)
					return false;
				connected.push_back(other);
				return true;
			});
		}
		return ring.empty();
	}

	bool canChange(const int3 & t, bool block) const
	{
		if(block)
		{
			if(blocked.count(t) || eroded.count(t) || !isWalkable(t) || t == map.grailPos)
				return false;
			const TerrainTile & tile = map.getTile(t);
			if((!initial.count(t) && tile.blocked()) || tile.hasRoad() || tile.hasRiver())
				return false;
		}
		else if(!blocked.count(t) || !isWalkable(t))
			return false;

		if(isNearVisitable(t) || !hasOneNeighbourGroup(t, false))
			return false;

		// a second partition, in which guarded tiles can not be crossed, must stay too
		for(int dx = -1; dx <= 1; ++dx)
			for(int dy = -1; dy <= 1; ++dy)
				if(isGuarded(t + int3(dx, dy, 0)))
					return hasOneNeighbourGroup(t, true);
		return true;
	}

	void change(const int3 & t, bool block)
	{
		if(block)
			blocked.insert(t);
		else
		{
			blocked.erase(t);
			eroded.insert(t);
		}
	}

	/// Number of blocked tiles around, which growth prefers so that clumps stay compact enough for large obstacles
	int blockedNeighbours(const int3 & t) const
	{
		int count = 0;
		for(int dx = -1; dx <= 1; ++dx)
			for(int dy = -1; dy <= 1; ++dy)
				count += blocked.count(t + int3(dx, dy, 0));
		return count;
	}

	int changeClump(int size, bool block)
	{
		std::vector<int3> candidates;
		for(const auto & t : block ? area : blocked)
			if(canChange(t, block))
				candidates.push_back(t);

		if(candidates.empty() || size <= 0)
			return 0;

		const int3 seed = *RandomGeneratorUtil::nextItem(candidates, rand);
		change(seed, block);
		std::set<int3> frontier;
		int changed = 1;
		int3 last = seed;
		while(changed < size)
		{
			for(const int3 & step : {int3(1, 0, 0), int3(-1, 0, 0), int3(0, 1, 0), int3(0, -1, 0)})
				if(area.count(last + step))
					frontier.insert(last + step);

			std::vector<int3> best;
			int bestWeight = -1;
			for(const auto & t : frontier)
			{
				if(!canChange(t, block))
					continue;
				const int weight = block ? blockedNeighbours(t) : 0;
				if(weight > bestWeight)
				{
					bestWeight = weight;
					best.clear();
				}
				if(weight == bestWeight)
					best.push_back(t);
			}

			if(best.empty())
				break;

			last = *RandomGeneratorUtil::nextItem(best, rand);
			frontier.erase(last);
			change(last, block);
			++changed;
		}
		return changed;
	}

	const CMap & map;
	const IGameInfoCallback & cb;
	const std::set<int3> & area;
	std::set<int3> & blocked;
	const std::set<int3> initial;
	std::set<int3> eroded; ///< do not regrow, so that the shapes move
	vstd::RNG & rand;
};

}

std::shared_ptr<const ObjectTemplate> ObstacleReplacementPlacer::findObstacleTemplate(MapObjectID type, MapObjectSubID subtype, const std::string & animation)
{
	const auto & handler = LIBRARY->objtypeh->getHandlerFor(type, subtype);
	if(!handler.isStaticObject())
		return nullptr;

	for(const auto & templ : handler.getTemplates())
		if(boost::iequals(templ->animationFile.getName(), animation) && !templ->isVisitable())
			return templ;
	return nullptr;
}

void ObstacleReplacementPlacer::keepRestorableTemplates()
{
	for(auto & [size, templates] : possibleObstacles)
		std::erase_if(templates, [](const auto & templ) { return !isRestorable(templ->id, templ->subid, *templ); });
}

ObstacleLayout ObstacleReplacementPlacer::planRelayout(const CMap & map, IGameInfoCallback * cb, const std::vector<int3> & tiles, vstd::RNG & rand)
{
	const std::set<int3> area(tiles.begin(), tiles.end());

	std::set<ObjectInstanceID> selected;
	for(const auto & tile : area)
	{
		for(const auto & id : map.getTile(tile).blockingObjects)
		{
			const auto * obj = map.getObject(id);
			if(!obj || !obj->getObjectHandler().isStaticObject() || obj->isVisitable())
				continue;

			const auto blocked = obj->getBlockedPos();
			const bool inside = std::ranges::all_of(blocked, [&](const int3 & t) { return area.count(t) > 0 && !map.getTile(t).visitable(); });
			// obstacles over water stay, their tiles are not land to shift
			const bool onLand = std::ranges::all_of(blocked, [&](const int3 & t) { return map.isInTheMap(t) && map.getTile(t).isLand(); });
			if(inside && onLand && isRestorable(obj->ID, obj->subID, *obj->appearance))
				selected.insert(id);
		}
	}

	ObstacleLayout result;
	std::set<int3> covered;
	for(const auto & id : selected)
	{
		const auto * obj = map.getObject(id);
		result.removed.push_back({obj->instanceName, obj->ID, obj->subID, obj->appearance->animationFile.getName(), obj->anchorPos()});
		const auto blocked = obj->getBlockedPos();
		covered.insert(blocked.begin(), blocked.end());
	}
	std::erase_if(covered, [&](const int3 & t)
	{
		return std::ranges::any_of(map.getTile(t).blockingObjects, [&](const ObjectInstanceID & id) { return !selected.count(id); });
	});

	std::set<int3> shape = covered;
	ObstacleShapeShifter(map, *cb, area, shape, rand).run();

	std::map<std::pair<TerrainId, int>, rmg::Tileset> groups;
	for(const auto & tile : shape)
		groups[{map.getTile(tile).getTerrainID(), tile.z}].insert(tile);

	std::set<std::pair<int3, std::shared_ptr<CGObjectInstance>>> placed;
	std::set<int3> filled;
	for(const auto & [key, groupTiles] : groups)
	{
		rmg::Area rest;
		rest.assign(groupTiles);

		// the biome of the terrain first, then one of every template for the gaps it leaves
		for(const bool useBiome : {true, false})
		{
			ObstacleReplacementPlacer placer(map, rest);
			const ObstacleSetFilter filter(ObstacleSet::EObstacleType::INVALID, key.first, static_cast<EMapLevel>(key.second), FactionID::ANY, EAlignment::ANY);
			if(!useBiome || !placer.prepareBiome(filter, rand))
				placer.collectPossibleObstacles(key.first);
			placer.keepRestorableTemplates();

			for(const auto & obstacle : placer.createObstacles(rand, cb))
				placed.emplace(obstacle->anchorPos(), obstacle);

			rest = placer.blockedArea;
		}

		const rmg::Tileset unfilled = rest.getTiles();
		for(const auto & tile : groupTiles)
			if(!unfilled.count(tile))
				filled.insert(tile);
	}

	for(const auto & [position, obstacle] : placed)
		result.placed.push_back({"", obstacle->ID, obstacle->subID, obstacle->appearance->animationFile.getName(), position});
	// pointer order of equal positions differs between runs
	std::ranges::sort(result.placed, [](const ObstaclePiece & a, const ObstaclePiece & b)
	{
		return std::tie(a.position, a.type, a.subtype, a.animation) < std::tie(b.position, b.type, b.subtype, b.animation);
	});

	std::ranges::set_difference(covered, filled, std::back_inserter(result.opened));
	std::ranges::set_difference(filled, covered, std::back_inserter(result.closed));
	return result;
}
