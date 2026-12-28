/*
 * IGameEventCallback.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "../GameConstants.h"
#include "../networkPacks/ObjProperty.h"
#include "ObstacleReplacement.h"

#include <vcmi/scripting/ApiTags.h>

class int3;
class JsonNode;
struct GiveBonus;
struct QuestInfo;
struct Component;
struct CPackForClient;
struct SetMovePoints;
struct BattleLayout;
struct ArtifactLocation;
struct InfoWindow;
struct TeleportDialog;
struct BlockingDialog;
struct StackLocation;
struct TownCreationOptions;
struct NewPlayerOptions;

class CStackBasicDescriptor;
class ResourceSet;
class CGHeroInstance;
class CArmedInstance;
class CGTownInstance;
class CCreatureSet;
class CGObjectInstance;
class IObjectInterface;
class MetaString;

using FowTilesType = std::set<int3>;
enum class EOpenWindowMode : uint8_t;

namespace Rewardable
{
struct Configuration;
}

namespace spells
{
class Caster;
}

namespace vstd
{
class RNG;
}

class DLL_LINKAGE IGameEventCallback : public scripting::ApiRawPointer<IGameEventCallback>
{
public:
	/// Sets value of a map script variable.
	virtual void setScriptVariable(const std::string & scope, const std::string & name, const JsonNode & value) = 0;

	virtual void setObjPropertyValue(ObjectInstanceID objid, ObjProperty prop, int32_t value = 0) = 0;
	virtual void setRewardableObjectConfiguration(ObjectInstanceID mapObjectID, const Rewardable::Configuration & configuration) = 0;
	virtual void setRewardableObjectConfiguration(ObjectInstanceID townInstanceID, BuildingID buildingID, const Rewardable::Configuration & configuration) = 0;
	virtual void setObjPropertyID(ObjectInstanceID objid, ObjProperty prop, ObjPropertyID identifier) = 0;

	virtual void showInfoDialog(InfoWindow * iw) = 0;

	virtual void changeSpells(const CGHeroInstance * hero, bool give, const std::set<SpellID> &spells)=0;
	virtual void setResearchedSpells(const CGTownInstance * town, int level, const std::vector<SpellID> & spells, bool accepted)=0;
	virtual void buildStructureForced(ObjectInstanceID townID, BuildingID building)=0; //erects a building ignoring cost and prerequisites
	virtual bool removeObject(const CGObjectInstance * obj, const PlayerColor & initiator) = 0;
	virtual void addQuest(const PlayerColor & player, const QuestInfo & quest) = 0;
	/// Sets the quest-log / hover hint text of an active quest, and icons shown with it in the quest log.
	virtual void setQuestHint(ObjectInstanceID obj, const MetaString & hint, const std::vector<Component> & components) = 0;
	/// Turns off scripted timed event of specified town, or player event of the map if town is NONE
	virtual void disableMapEvent(ObjectInstanceID town, const std::string & scriptHandler) = 0;
	virtual void createBoat(const int3 & visitablePosition, BoatId type, PlayerColor initiator) = 0;
	/// Places a new object of the given type with its visitable tile at the position. A non-empty animation
	/// selects the template with that animation name, compared case-insensitively. Throws std::runtime_error
	/// if the type can not be created at runtime, the object does not fit there, or the animation is not a
	/// template of the type that allows the terrain; anyTerrain, valid only with an animation, skips that terrain check
	virtual const CGObjectInstance * createObject(const int3 & visitablePosition, MapObjectID type, MapObjectSubID subtype, const std::string & animation, bool anyTerrain) = 0;
	/// Places an aggressive wandering monster that grows weekly, with the checks of createObject
	virtual const CGObjectInstance * createWanderingMonster(const int3 & visitablePosition, CreatureID creature, int unitSize) = 0;
	/// Places a town initialized as a map town and gives it to the owner as a capture does. Throws
	/// std::runtime_error if the options are invalid or the town does not fit there
	virtual const CGTownInstance * createTown(const TownCreationOptions & options) = 0;
	/// Brings an AI player into the game in a free colour or in the colour of an eliminated AI and gives
	/// it the town as a capture. Returns the hero standing in the town, nullptr without one. Throws
	/// std::runtime_error if the colour or the options are invalid
	virtual const CGHeroInstance * addPlayer(PlayerColor player, const NewPlayerOptions & options) = 0;
	/// Generates new rewards and guards of an object configured by its type and forgets its visitors
	virtual void resetRewardableObject(ObjectInstanceID object) = 0;
	/// Removes built buildings from a town, without counting them as the town's daily demolition
	virtual void razeBuildings(ObjectInstanceID town, const std::set<BuildingID> & buildings) = 0;
	/// Replaces the static obstacles lying entirely inside the area with obstacles of the filter's sets, so that exactly
	/// the same tiles stay blocked. Obstacles whose tiles can not be refilled stay. Throws std::runtime_error and changes
	/// nothing if a tile is outside the map or more than 4096 tiles are given
	virtual ObstacleReplacementResult replaceObstacles(const std::vector<int3> & tiles, const ObstacleReplacementFilter & filter) = 0;
	/// Lays out the static obstacles lying entirely inside the area anew, in other shapes, without changing the map.
	/// Free tiles stay connected as before. Visitable objects, their neighbour tiles, roads and rivers stay free.
	/// Throws std::runtime_error as replaceObstacles does
	virtual ObstacleLayout planObstacleRelayout(const std::vector<int3> & tiles) = 0;
	/// Removes the named static obstacles and puts in the pieces, ignoring their terrain; returns the new objects.
	/// Throws std::runtime_error and changes nothing if a name is not a static obstacle, a piece names no template
	/// of a static obstacle, or it would cover a visitable tile or lie wholly outside the map
	virtual std::vector<const CGObjectInstance *> changeObstacles(const std::vector<std::string> & removed, const std::vector<ObstaclePiece> & placed) = 0;
	/// Gives the object the template with that animation name, compared case-insensitively. Throws std::runtime_error
	/// and changes nothing unless the template is of the object's type and subtype, blocks and can be visited on the
	/// same tiles, and allows the terrain under the object. A static obstacle may take the template of any other
	/// static obstacle type, which becomes its type and subtype, and with anyTerrain ignores the terrain
	virtual void setObjectTemplate(const CGObjectInstance * object, const std::string & animation, bool anyTerrain = false) = 0;
	/// Repaint tiles, adjusting neighbours as the map editor does, and return the number of changed tiles. Throw
	/// std::runtime_error and change nothing if a changed tile would move an object between land, water and rock
	virtual int changeTerrain(const std::vector<int3> & tiles, TerrainId terrain) = 0;
	/// RoadId::NO_ROAD removes roads
	virtual int changeRoads(const std::vector<int3> & tiles, RoadId road) = 0;
	/// RiverId::NO_RIVER removes rivers
	virtual int changeRivers(const std::vector<int3> & tiles, RiverId river) = 0;
	virtual void setOwner(const CGObjectInstance * objid, PlayerColor owner)=0;
	/// Always ends in experienceApplied() on the object whose visit is running, whether or
	/// not a level was gained.
	virtual void giveExperience(const CGHeroInstance * hero, TExpType val) =0;
	virtual void changePrimSkill(const CGHeroInstance * hero, PrimarySkill which, si64 val, ChangeValueMode mode)=0;
	virtual void changeSecSkill(const CGHeroInstance * hero, SecondarySkill which, int val, ChangeValueMode mode)=0;
	/// Shows a dialog to the player. The answer is delivered to the object being visited.
	virtual void showBlockingDialog(BlockingDialog *iw) =0;

	/// Stores the object's own record of where its visit stopped. It is handed back once the
	/// activity that suspended the visit finishes, so that the object does not have to deduce
	/// its step from state that may have changed. Must be called while that hero's visit runs.
	virtual void setVisitState(const CGHeroInstance * hero, const JsonNode & state) =0;
	virtual void showScriptDialog(BlockingDialog *iw) =0; //dialog spawned by a map script; its reply resumes the paused script coroutine
	virtual void showGarrisonDialog(ObjectInstanceID upobj, ObjectInstanceID hid, const MetaString & customTitle) =0; //cb will be called when player closes garrison window
	virtual void showTeleportDialog(TeleportDialog *iw) =0;
	virtual void showObjectWindow(const CGObjectInstance * object, EOpenWindowMode window, const CGHeroInstance * visitor, bool addActivity) = 0;
	virtual void giveResource(PlayerColor player, GameResID which, int val)=0;
	virtual void giveResources(PlayerColor player, const ResourceSet & resources)=0;

	virtual void giveCreatures(const CGHeroInstance * h, const CCreatureSet &creatures) =0;
	virtual void giveCreatures(const CArmedInstance *objid, const CGHeroInstance * h, const CCreatureSet &creatures, bool remove) =0;
	virtual void takeCreatures(ObjectInstanceID objid, const std::vector<CStackBasicDescriptor> &creatures, bool forceRemoval = false) =0;
	virtual bool changeStackCount(const StackLocation &sl, TQuantity count, ChangeValueMode mode) =0;
	virtual bool changeStackType(const StackLocation &sl, const CCreature *c) =0;
	virtual bool insertNewStack(const StackLocation &sl, const CCreature *c, TQuantity count) =0;
	virtual bool eraseStack(const StackLocation &sl, bool forceRemoval = false) =0;
	virtual bool swapStacks(const StackLocation &sl1, const StackLocation &sl2) =0;
	virtual bool addToSlot(const StackLocation &sl, const CCreature *c, TQuantity count) =0; //makes new stack or increases count of already existing
	virtual void tryJoiningArmy(const CArmedInstance *src, const CArmedInstance *dst, bool removeObjWhenFinished, bool allowMerging) =0; //merges army from src do dst or opens a garrison window
	virtual bool moveStack(const StackLocation &src, const StackLocation &dst, TQuantity count) = 0;

	virtual void removeAfterVisit(const ObjectInstanceID & id) = 0; //object will be destroyed when interaction is over. Do not call when interaction is not ongoing!
	/// Returns true if a hero is currently interacting with this object
	virtual bool isObjectBeingVisited(const ObjectInstanceID & id) const = 0;

	virtual bool giveHeroNewArtifact(const CGHeroInstance * h, const ArtifactID & artId, const ArtifactPosition & pos) = 0;
	virtual bool giveHeroNewScroll(const CGHeroInstance * h, const SpellID & spellId, const ArtifactPosition & pos) = 0;
	virtual bool putArtifact(const ArtifactLocation & al, const ArtifactInstanceID & id, std::optional<bool> askAssemble = std::nullopt) = 0;
	virtual void removeArtifact(const ArtifactLocation& al) = 0;
	virtual bool moveArtifact(const PlayerColor & player, const ArtifactLocation & al1, const ArtifactLocation & al2) = 0;

	virtual void heroVisitCastle(const CGTownInstance * obj, const CGHeroInstance * hero)=0;
	virtual void visitCastleObjects(const CGTownInstance * obj, const CGHeroInstance * hero)=0;
	virtual void stopHeroVisitCastle(const CGTownInstance * obj, const CGHeroInstance * hero)=0;
	virtual void startBattle(const CArmedInstance *army1, const CArmedInstance *army2, int3 tile, const CGHeroInstance *hero1, const CGHeroInstance *hero2, const BattleLayout & layout, const CGTownInstance *town)=0; //use hero=nullptr for no hero
	virtual void startBattle(const CArmedInstance *army1, const CArmedInstance *army2)=0; //if any of armies is hero, hero will be used, visitable tile of second obj is place of battle
	virtual bool moveHero(ObjectInstanceID hid, int3 dst, EMovementMode moveMove, bool transit = false, PlayerColor asker = PlayerColor::NEUTRAL, const EPathfindingLayer & layer = EPathfindingLayer::AUTO)=0;
	virtual void giveHeroBonus(GiveBonus * bonus)=0;
	virtual void setMovePoints(SetMovePoints * smp)=0;
	virtual void setMovePoints(ObjectInstanceID hid, int val)=0;
	virtual void setManaPoints(ObjectInstanceID hid, int val)=0;
	virtual void giveHero(ObjectInstanceID id, PlayerColor player, ObjectInstanceID boatId = ObjectInstanceID()) = 0;
	virtual void changeObjPos(ObjectInstanceID objid, int3 newPos, const PlayerColor & initiator)=0;
	virtual void sendAndApply(CPackForClient & pack) = 0;
	virtual void heroExchange(ObjectInstanceID hero1, ObjectInstanceID hero2)=0; //when two heroes meet on adventure map
	virtual void changeFogOfWar(int3 center, ui32 radius, PlayerColor player, ETileVisibility mode) = 0;
	virtual void changeFogOfWar(const FowTilesType &tiles, PlayerColor player, ETileVisibility mode) = 0;
	/// Reveals the tiles within the radius to the team of the player. Throws std::runtime_error for a player
	/// that is not in the game, a centre outside the map and a negative radius
	virtual void revealArea(const int3 & center, int radius, PlayerColor player) = 0;

	virtual void castSpell(const spells::Caster * caster, SpellID spellID, const int3 &pos) = 0;

	/// Returns global random generator. TODO: remove, replace with IGameRanndomizer as separate parameter to such methods
	virtual vstd::RNG & getRandomGenerator() = 0;
};
