/*
 * AdventureServer.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"

#include "AdventureServer.h"

#include "../../LuaCallWrapper.h"
#include "../../LuaContext.h"
#include "../../LuaStack.h"

#include "../LuaComponent.h"
#include "../LuaObjectOptions.h"
#include "../LuaObstacleReplacement.h"
#include "../LuaPlayerOptions.h"
#include "../LuaTownOptions.h"
#include "../../../lib/GameLibrary.h"
#include "../LuaMetaString.h"

#include <vcmi/Artifact.h>
#include <vcmi/Creature.h>
#include <vcmi/ResourceType.h>
#include <vcmi/Skill.h>
#include <vcmi/spells/Spell.h>

#include "../../../lib/bonuses/Bonus.h"
#include "../../../lib/callback/IGameInfoCallback.h"
#include "../../../lib/callback/NewPlayerOptions.h"
#include "../../../lib/callback/TownCreationOptions.h"
#include "../../../lib/constants/Enumerations.h"
#include "../../../lib/entities/building/CBuilding.h"
#include "../../../lib/entities/faction/CTown.h"
#include "../../../lib/int3.h"
#include "../../../lib/mapObjectConstructors/AObjectTypeHandler.h"
#include "../../../lib/mapObjectConstructors/CObjectClassesHandler.h"
#include "../../../lib/modding/IdentifierStorage.h"
#include "../../../lib/json/JsonNode.h"
#include "../../../lib/mapObjects/CGHeroInstance.h"
#include "../../../lib/mapObjects/CGObjectInstance.h"
#include "../../../lib/mapObjects/CGTownInstance.h"
#include "../../../lib/mapObjects/CRewardableObject.h"
#include "../../../lib/mapObjects/Quest.h"
#include "../../../lib/mapObjects/army/CArmedInstance.h"
#include "../../../lib/mapObjects/army/CCreatureSet.h"
#include "../../../lib/mapObjects/army/CStackBasicDescriptor.h"
#include "../../../lib/modding/ModScope.h"
#include "../../../lib/networkPacks/ArtifactLocation.h"
#include "../../../lib/networkPacks/PacksForClient.h"
#include "../../../lib/networkPacks/StackLocation.h"

#include <vstd/RNG.h>

namespace scripting::api
{

void AdventureServerProxy::registerMethods(MethodRegistrar & R)
{
	R.cfunction<&AdventureServerProxy::setMapVariable>("setMapVariable",
		{
			{"name",  "string", "Name of the variable to store under."},
			{"value", "any",    "Value to store; any value that survives as JSON - number, string, boolean, or a table of those. Overwrites any previous value."}
		}, {},
		"Stores a named value that persists in the save file and can be read back later with Game:getMapVariable. "
		"Use it to remember progress across visits, such as whether a one-time reward was already handed out. "
		"Variables belong to the calling script: the map script and each mod see only their own.");
	R.function<&AdventureServerProxy::removeObject>("removeObject",
		{{"target", "Map object to remove."}}, {},
		"Permanently removes a map object from the adventure map. The object disappears for every player; "
		"if it was a town or a hero, ownership and garrison are lost as well. There is no undo. "
		"Every handle to a removed object errors when used, except for the object of a running visit, "
		"which stays on the map until the visit ends.");
	R.function<&AdventureServerProxy::finishQuestOrRemoveObject>("finishQuestOrRemoveObject",
		{{"target", "The quest source (seer hut / quest guard) that just finished its quest."}}, {},
		"Ends the current quest of the given object. A seer hut's active quest is marked complete and cleared, "
		"without removing the hut itself; a quest guard is removed from the map. Errors when the object is not "
		"a quest source - use removeObject for plain events and pandoras.");
	R.function<&AdventureServerProxy::markQuestProposed>("markQuestProposed",
		{
			{"target", "The quest source (seer hut / quest guard) to mark."},
			{"player", "Player who has now seen the quest proposed."}
		}, {},
		"Internal plumbing for registerQuest: remembers that a player has already been offered this quest, "
		"so a later visit shows the progression text instead of the proposal text again.");
	R.function<&AdventureServerProxy::addToQuestLog>("addToQuestLog",
		{
			{"target", "The quest source (seer hut / quest guard) to add."},
			{"player", "Player whose quest log gains the entry."}
		}, {},
		"Adds the object's active quest to a player's in-game quest log. Calling it again for a quest already "
		"in the log does nothing.");
	R.function<&AdventureServerProxy::setQuestHint>("setQuestHint",
		{
			{"target", "The quest source (seer hut / quest guard) whose hint changes."},
			{"text", "New hover / quest-log text for the object's active quest."},
			{"components", "Icons shown with the hint in the quest log; nil for none."}
		}, {},
		"Sets the hover / quest-log hint of a scripted quest, and the icons shown with it in the quest log.");
	R.function<&AdventureServerProxy::disablePlayerEvent>("disablePlayerEvent",
		{
			{"handler", "Name of the map script handler that the timed player event runs."}
		}, {},
		"Turns off a timed player event of the map, so it no longer occurs.");
	R.function<&AdventureServerProxy::disableTownEvent>("disableTownEvent",
		{
			{"town", "Town that owns the event."},
			{"handler", "Name of the map script handler that the timed town event runs."}
		}, {},
		"Turns off a timed event of a town, so it no longer occurs.");
	R.function<&AdventureServerProxy::random>("random",
		{
			{"lower", "Smallest value that may be returned."},
			{"upper", "Largest value that may be returned."}
		},
		{"A whole number between lower and upper, both ends included."},
		"Returns a random whole number in the given range. Draws from the game's own random generator, so the "
		"result stays consistent with saved games and network play - do not use Lua's math.random for gameplay decisions.");
	R.function<&AdventureServerProxy::giveExperience>("giveExperience",
		{
			{"hero",   "Hero that gains the experience."},
			{"amount", "Experience points to add. The hero levels up automatically if the total crosses a level threshold."}
		}, {},
		"Awards experience points to a hero, triggering any level-ups (and the level-up dialog for a human player) that result.");
	R.function<&AdventureServerProxy::giveResource>("giveResource",
		{
			{"player",   "Player whose treasury changes."},
			{"resource", "Resource to change, as returned by Services:getResourceByName."},
			{"amount",   "How much to add. Use a negative number to take resources away; the treasury is clamped at zero and never goes negative."}
		}, {},
		"Adds or removes a single resource for one player.");
	R.function<&AdventureServerProxy::setOwner>("setOwner",
		{
			{"object", "Map object whose owner changes, such as a town, mine or dwelling. Heroes are rejected."},
			{"owner",  "New owner: a player still in the game, or the neutral player to make the object unowned."}
		}, {},
		"Transfers ownership of a map object to another player. For a town or mine this immediately moves its income "
		"and control; it does not move any garrisoned army or visiting hero. A player gets a town as with a capture: "
		"it stops the countdown of a player left without towns, loses its capitol if the player already has one, and "
		"shows its area to the player. Errors for heroes and for players that are not in the game.");
	R.function<&AdventureServerProxy::grantSpell>("grantSpell",
		{
			{"hero",  "Hero that learns the spell."},
			{"spell", "Spell to teach, as returned by Services:getSpellByName."}
		}, {},
		"Teaches a spell to a hero, writing it into the hero's spellbook. The hero needs a spellbook for the spell to be "
		"usable in battle. Teaching a spell the hero already knows does nothing.");
	R.function<&AdventureServerProxy::takeSpell>("takeSpell",
		{
			{"hero",  "Hero that forgets the spell."},
			{"spell", "Spell to remove, as returned by Services:getSpellByName."}
		}, {},
		"Removes a spell from a hero's spellbook. Does nothing if the hero did not know the spell.");
	R.function<&AdventureServerProxy::grantPrimarySkill>("grantPrimarySkill",
		{
			{"hero",   "Hero whose skill changes."},
			{"skill",  "Primary skill to change; use ENUM.PrimarySkill."},
			{"amount", "How many points to add. Use a negative number to reduce the skill; it is clamped at zero and never goes negative."}
		}, {},
		"Permanently raises or lowers one of a hero's four primary skills.");
	R.function<&AdventureServerProxy::grantSecondarySkill>("grantSecondarySkill",
		{
            {"hero",  "Hero that learns the skill."},
			{"skill", "Secondary skill to grant, as returned by Services:getSecondarySkillByName."},
			{"level", "Mastery to move to: 1 = basic, 2 = advanced, 3 = expert."}
		}, {},
        "Teaches a secondary skill to a hero, or changes it to the given mastery. A hero who has no free skill slots left will not learn a brand-new skill.");
	R.function<&AdventureServerProxy::grantArtifact>("grantArtifact",
		{
			{"hero",     "Hero that receives the artifact."},
			{"artifact", "Artifact to give, as returned by Services:getArtifactByName."}
		}, {},
		"Gives an artifact to a hero. It is equipped in a matching free slot, or placed in the backpack when no suitable "
		"slot is free. The hero gains the artifact's bonuses only while it is equipped.");
	R.function<&AdventureServerProxy::grantScroll>("grantScroll",
		{
			{"hero",  "Hero that receives the scroll."},
			{"spell", "Spell written on the scroll, as returned by Services:getSpellByName."}
		}, {},
		"Gives a spell scroll to a hero. While the scroll is carried the hero may cast that spell even without a spellbook. "
		"The scroll occupies an artifact slot like any other artifact.");
	R.function<&AdventureServerProxy::takeArtifact>("takeArtifact",
		{
			{"hero",     "Hero that loses the artifact."},
			{"artifact", "Artifact to remove, as returned by Services:getArtifactByName."}
		}, {},
		"Removes an artifact from a hero, whether it is equipped or sitting in the backpack. If the artifact is a part of an "
		"assembled combination artifact, the combination is taken apart first and the remaining parts stay with the hero. "
		"Does nothing if the hero does not own the artifact.");
	R.function<&AdventureServerProxy::grantCreatures>("grantCreatures",
		{
			{"hero",     "Hero whose army grows."},
			{"creature", "Creature to add, as returned by Services:getCreatureByName."},
			{"count",    "How many creatures to add. They join an existing stack of the same creature, or take a new army slot. "
				"If the army has no room, a map script running on an object visit shows a garrison window to choose which creatures to keep, "
				"and a town event moves them to the garrison of the town that the hero visits; otherwise they are lost."}
		}, {},
		"Adds creatures to a hero's army.");
	R.function<&AdventureServerProxy::takeCreatures>("takeCreatures",
		{
			{"hero",     "Hero whose army shrinks."},
			{"creature", "Creature to remove, as returned by Services:getCreatureByName."},
			{"count",    "How many to remove. If the hero has fewer, all of them are removed. Emptied stacks disappear."}
		}, {},
		"Removes creatures of one type from a hero's army.");
	R.function<&AdventureServerProxy::grantWarMachine>("grantWarMachine",
		{
			{"hero",    "Hero that receives the war machine."},
			{"machine", "War machine to give, as returned by Services:getArtifactByName."}
		}, {},
		"Gives a war machine to a hero, placing it in its dedicated equipment slot. Has no effect if the hero already "
		"carries a war machine in that slot.");
	R.function<&AdventureServerProxy::takeWarMachine>("takeWarMachine",
		{
			{"hero",    "Hero that loses the war machine."},
			{"machine", "War machine to remove, as returned by Services:getArtifactByName."}
		}, {},
		"Removes a war machine from a hero. Does nothing if the hero did not carry it.");
	R.function<&AdventureServerProxy::grantSpellbook>("grantSpellbook",
		{
			{"hero", "Hero that receives the spellbook."}
		}, {},
		"Gives a spellbook to a hero, without which learned spells cannot be cast in battle. Does nothing if the hero "
		"already has a spellbook.");
	R.function<&AdventureServerProxy::takeSpellbook>("takeSpellbook",
		{
			{"hero", "Hero that loses the spellbook."}
		}, {},
		"Removes the hero's spellbook. The hero keeps the list of learned spells but can no longer cast them until given a "
		"spellbook again. Does nothing if the hero had no spellbook.");
	R.function<&AdventureServerProxy::grantMorale>("grantMorale",
		{
			{"hero",   "Hero that receives the morale change."},
			{"amount", "Morale points to add; use a negative number to lower morale."}
		}, {},
		"Gives a hero a temporary morale bonus that lasts until the end of the hero's next battle. "
		"Repeated calls each add another separate bonus rather than replacing the previous one.");
	R.function<&AdventureServerProxy::grantLuck>("grantLuck",
		{
			{"hero",   "Hero that receives the luck change."},
			{"amount", "Luck points to add; use a negative number to lower luck."}
		}, {},
		"Gives a hero a temporary luck bonus that lasts until the end of the hero's next battle. "
		"Repeated calls each add another separate bonus rather than replacing the previous one.");
	R.function<&AdventureServerProxy::grantSpellPoints>("grantSpellPoints",
		{
			{"hero",   "Hero whose spell points change."},
			{"amount", "Spell points involved in the change."},
			{"mode",   "0 adds the amount, 1 subtracts it (clamped at zero), 2 sets the total to the amount."}
		}, {},
		"Changes a hero's remaining spell points. The mode selects whether the amount is added, subtracted or set as the new total.");
	R.function<&AdventureServerProxy::grantMovementPoints>("grantMovementPoints",
		{
			{"hero",   "Hero whose movement points change."},
			{"amount", "Movement points involved in the change."},
			{"mode",   "0 adds the amount, 1 subtracts it (clamped at zero), 2 sets the total to the amount."}
		}, {},
		"Changes a hero's remaining movement points for the current turn. The mode selects whether the amount is added, subtracted or set.");
	R.function<&AdventureServerProxy::grantCreaturesToHire>("grantCreaturesToHire",
		{
			{"town",  "Town whose pool of creatures available to hire changes."},
			{"level", "Creature tier (0-7) whose available pool is modified."},
			{"count", "How many extra creatures become available to hire at that tier. Use a negative number to reduce the pool; it is clamped at zero."}
		}, {},
		"Changes the number of creatures available to hire at one tier of a town on the map.");
	R.function<&AdventureServerProxy::constructBuilding>("constructBuilding",
		{
			{"town",     "Town that gains the building."},
			{"building", "Building to erect, from TownInstance:getBuildings or Faction:getBuildingByName, or its number."}
		}, {},
		"Erects a building in a town for free, ignoring the usual cost and prerequisites. Erecting a building "
		"also erects the automatic buildings whose requirements are now met, such as a village hall that was razed.");
	R.function<&AdventureServerProxy::razeBuilding>("razeBuilding",
		{
			{"town",     "Town that loses the building."},
			{"building", "Building to remove, from TownInstance:getBuildings or Faction:getBuildingByName, or its number."}
		},
		{"The removed buildings, ordered by number; empty when the building was not built."},
		"Removes a building from a town together with its upgrades and every building that requires it, "
		"directly or through other buildings. A building that stood without its requirements, as maps may "
		"place them, stays. Does not count as the town's daily demolition. Errors when the town's faction "
		"has no such building.");
	R.function<&AdventureServerProxy::createObject>("createObject",
		{
			{"type",    "Object type, as returned by MapObject:getTypeName, e.g. 'core:creatureBank'; the mod scope may be omitted."},
			{"subtype", "Object subtype, as returned by MapObject:getSubtypeName, e.g. 'core:cyclopsStockpile'."},
			{"x"}, {"y"}, {"z", "Level, 0 for the surface."},
			{"options", "Picture to place; nil for a random one."}
		},
		{"The new object."},
		"Places a new object with its visitable tile at the given position and lets every player know about it. "
		"An object that can not be visited, such as an obstacle, has the position as its bottom-right tile and "
		"takes a random picture among those of the terrain that fit there. "
		"Rewards, guards and other contents are rolled the same way as for an object placed by the map. "
		"A monster type places a wandering monster of a random size, as createWanderingMonster. Errors when "
		"a tile of the object is outside the map, occupied or holds the grail, when the type has no picture for the terrain, "
		"when the 'template' option names a picture that is not of the type or, without 'anyTerrain', does not allow the terrain, "
		"and for types that only maps can place: towns (see createTown), heroes, prisons, quest guards, random objects, "
		"artifacts, teleporters and obelisks.");
	R.function<&AdventureServerProxy::setObjectTemplate>("setObjectTemplate",
		{
			{"target", "Map object to repaint."},
			{"name",   "Picture to give, as MapObject:getTemplate returns it in 'animation'; case does not matter."},
			{"options", "Only 'anyTerrain' is read here; nil for the terrain check."}
		}, {},
		"Changes the picture of an object in place, keeping its owner, garrison, stock and every other state. "
		"For objects whose picture depends on the terrain under them, such as mines, after the terrain was repainted. "
		"A static obstacle may take the picture of any other obstacle type, with the same blocked tiles; its type "
		"and subtype become those of the picture, and the option 'anyTerrain' skips the terrain check, for "
		"seasonal pictures on other ground. Errors when the picture is not of the object's type and subtype "
		"(for an obstacle: of no obstacle type), when it blocks or can be visited on "
		"other tiles than the current one, when it does not allow the terrain under the object "
		"(without 'anyTerrain'), for 'anyTerrain' on an object that is not a static obstacle, and for heroes and boats.");
	R.function<&AdventureServerProxy::createWanderingMonster>("createWanderingMonster",
		{
			{"creature", "Creature of the monster, as returned by Services:getCreatureByName."},
			{"count",    "Number of creatures, at least 1."},
			{"x"}, {"y"}, {"z", "Level, 0 for the surface."}
		},
		{"The new monster."},
		"Places an aggressive wandering monster that grows every week and may flee, like the monsters "
		"that appear at the start of a week. Errors as createObject does, and on water.");
	R.function<&AdventureServerProxy::createTown>("createTown",
		{
			{"faction", "Faction of the town, as returned by Faction:getJsonKey, e.g. 'core:necropolis'; the mod scope may be omitted."},
			{"x"}, {"y"}, {"z", "Level, 0 for the surface. The position is the gate of the town."},
			{"options", "Owner, buildings, garrison and name of the town; nil for the defaults of a town placed by the map."}
		},
		{"The new town."},
		"Places a new town and lets every player know about it. The town gets what a town placed by the map gets: "
		"buildings, mage guild spells, a name, a garrison and creatures to hire for one week. An owner gets the town "
		"as with a capture: it stops the countdown of a player left without towns, loses its capitol if the owner "
		"already has one, and shows its area to the owner. Errors when the faction has no town, when a tile of the "
		"town is outside the map, occupied or holds the grail, on water and rock, for a player that is not in the game, "
		"for a building the faction does not have, and for more than 7 garrison stacks or a stack without units.");
	R.function<&AdventureServerProxy::addPlayer>("addPlayer",
		{
			{"player",  "Colour of the new player, one of ENUM.PlayerColor: a colour nobody plays, see Game:getPlayerStatus, "
				"or the colour of an eliminated AI player."},
			{"options", "Town, faction, team and hero of the new player."}
		},
		{"The hero standing in the town, or nil when options.hero is false or no hero is left to hire."},
		"Brings an AI player into the game. It gets the town as with a capture, the starting resources of an AI "
		"player at the difficulty of the game and its first turn on the next day, or on the day that starts when added "
		"in onGameStart, onDayStart or onWeekStart. "
		"An eliminated player starts anew, without what it had before. Gaining the town counts for the victory "
		"conditions of the map. Errors for a colour that is in the game, was played by a human or is not a player "
		"colour, for a town that is owned or, with a hero, has a visiting hero, for a team of a player not in the "
		"game and for a faction without towns.");
	R.function<&AdventureServerProxy::resetObject>("resetObject",
		{{"target", "Object whose rewards are restored, such as a creature bank or a windmill."}}, {},
		"Rolls new rewards and guards for an object, as its periodic reset does, and forgets which heroes and "
		"players visited it. Errors for objects whose rewards come from the map instead of their type, such as "
		"Pandora's Box, events and seer huts, and for objects without rewards.");
	R.function<&AdventureServerProxy::setTerrain>("setTerrain",
		{
			{"tiles",   "Tiles to repaint, each a table {x, y, z}; at most 4096."},
			{"terrain", "Terrain, as returned by Tile:getTerrain, e.g. 'core:snow'; the mod scope may be omitted."}
		},
		{"Number of tiles whose surface changed, including the neighbours."},
		"Repaints tiles with another terrain and shows the change to every player at once. Like the map editor, "
		"it also repaints neighbours that would not fit the new terrain and picks new pictures for the tiles "
		"around, so more tiles than requested may change. Tiles that become water or rock lose their road and river. "
		"Errors, changing nothing, when a tile is outside the map, or when a changed tile would turn between land, "
		"water and rock under an object, or put the grail on water or rock. Land to land changes under objects are allowed.");
	R.function<&AdventureServerProxy::replaceObstacles>("replaceObstacles",
		{
			{"tiles",  "Area, each tile a table {x, y, z}; at most 4096."},
			{"filter", "Obstacle types and sets to put in; nil for any obstacle that fits."}
		},
		{"Counts of removed and placed obstacles and the tiles of obstacles left in place."},
		"Replaces the obstacles that lie entirely inside the area, such as trees, mountains and lakes, with others "
		"that fit the terrain, and shows the change to every player at once. The tiles they blocked stay blocked and "
		"no other tile becomes blocked, so paths do not change; gaps are filled with one-tile obstacles. "
		"An obstacle whose tiles no obstacle of the filter fits on its terrain stays, and its tiles are listed in the "
		"result. Obstacles reaching outside the area, and obstacles of other types than filter.types, are not touched. "
		"Errors, changing nothing, when a tile is outside the map or a type or set is unknown.");
	R.function<&AdventureServerProxy::planObstacleRelayout>("planObstacleRelayout",
		{
			{"tiles", "Area, each tile a table {x, y, z}; at most 4096."}
		},
		{"The obstacles to remove and to put in, and the tiles whose blocking changes."},
		"Plans new shapes for the obstacles that lie entirely inside the area, so mountains, forests and lakes appear "
		"and vanish, with obstacles of the terrain as the random map generator picks them. Changes nothing; apply the plan "
		"with AdventureServer:changeObstacles. Passable tiles stay connected as before, and visitable objects, the tiles "
		"next to them, roads and rivers stay free. Errors when a tile is outside the map.");
	R.function<&AdventureServerProxy::changeObstacles>("changeObstacles",
		{
			{"remove", "Instance names of static obstacles to remove."},
			{"place",  "Obstacles to put in."}
		},
		{"The new objects, in the order of 'place'."},
		"Removes and places static obstacles and shows the change to every player at once. Pieces ignore the terrain "
		"they allow, so the 'removed' pieces of a plan restore the former layout. Errors, changing nothing, when a name "
		"is not a static obstacle, a piece has no such picture, or it would cover a visitable tile or lie wholly outside the map.");
	R.function<&AdventureServerProxy::setRoad>("setRoad",
		{
			{"tiles", "Tiles to change, each a table {x, y, z}; at most 4096."},
			{"road",  "Road, as returned by Tile:getRoad, e.g. 'core:dirtRoad'; nil removes the road."}
		},
		{"Number of tiles whose surface changed, including the neighbours."},
		"Lays or removes a road and shows the change to every player at once. Neighbouring roads change their "
		"picture to connect. Errors, changing nothing, when a tile is outside the map, or when a road is laid on water or rock.");
	R.function<&AdventureServerProxy::setRiver>("setRiver",
		{
			{"tiles", "Tiles to change, each a table {x, y, z}; at most 4096."},
			{"river", "River, as returned by Tile:getRiver, e.g. 'core:waterRiver'; nil removes the river."}
		},
		{"Number of tiles whose surface changed, including the neighbours."},
		"Lays or removes a river and shows the change to every player at once. Neighbouring rivers change their "
		"picture to connect. Errors, changing nothing, when a tile is outside the map, or when a river is laid on water or rock.");
	R.function<&AdventureServerProxy::revealArea>("revealArea",
		{
			{"player", "Player in the game whose team sees the area."},
			{"x"},
			{"y"},
			{"z", "Level, 0 for the surface."},
			{"radius", "Tiles revealed around the centre, 0 for the centre only."}
		}, {},
		"Removes the fog of war around a tile for a player and its allies, as a hero's sight does. "
		"Errors for a player that is not in the game, a centre outside the map and a negative radius.");
	R.function<&AdventureServerProxy::showMessage>("showMessage",
		{
			{"player",     "Player who should see the message. Other players see nothing."},
			{"text",       "The message text, built with MetaString so it can be translated and can embed names and numbers."},
			{"components", "Optional icons shown under the text, such as awarded resources or artifacts. Omit for a plain text box."},
			{"soundID",    "Optional sound to play when the message opens. Omit for the default."},
			{"windowType", "Optional look of the window. Omit to let the engine pick automatically based on the contents."}
		}, {},
		"Pops up a message box for one player. This call does not wait for the player to react - the script continues "
		"immediately and the box is shown at the next opportunity. Use it for notifications, not for questions.");
	R.function<&AdventureServerProxy::spawnDialog>("spawnDialog",
		{
			{"player",     "Player who must answer the dialog."},
			{"text",       "The dialog text, built with MetaString."},
			{"mode",       "0 shows a plain acknowledge box; any other value shows a yes/no question."},
			{"components", "Optional icons shown under the text."}
		}, {},
		"Internal plumbing for the blocking showQuestion / showRewardsMessage helpers: shows a modal dialog and "
		"registers the question whose answer resumes the paused script. Scripts should call showQuestion / showRewardsMessage instead.");
	R.function<&AdventureServerProxy::spawnBattle>("spawnBattle",
		{
			{"host", "The visited event/pandora whose garrison is replaced with the opposing army."},
			{"hero", "Hero that fights the army."},
			{"army", "List of {count, creatureKey} pairs describing the opposing army."}
		}, {},
		"Internal plumbing for the startBattle helper: replaces the host object's garrison with the given "
		"creatures and starts a battle against the visiting hero. Scripts should call startBattle instead.");
	R.function<&AdventureServerProxy::spawnCreatureGrant>("spawnCreatureGrant",
		{
			{"host",     "The visited object that holds the creatures the hero has no room for."},
			{"hero",     "Hero whose army grows."},
			{"creature", "Creature to add."},
			{"count",    "How many creatures to add."}
		},
		{"True if a garrison window was opened and the script must wait for it to close."},
		"Internal plumbing for the grantCreatures helper of object visits. Scripts should call grantCreatures instead.");
	R.function<&AdventureServerProxy::spawnTownCreatureGrant>("spawnTownCreatureGrant",
		{
			{"town",     "Town of the event, whose garrison takes the creatures the hero has no room for."},
			{"hero",     "Hero whose army grows."},
			{"creature", "Creature to add."},
			{"count",    "How many creatures to add."}
		},
		{"True if a garrison window was opened and the script must wait for it to close."},
		"Internal plumbing for the grantCreatures helper of town events. Scripts should call grantCreatures instead.");
	R.function<&AdventureServerProxy::discardArmy>("discardArmy",
		{
			{"host", "The visited object whose army is removed."}
		}, {},
		"Internal plumbing for the grantCreatures helper: removes the creatures that the hero left in the visited object, "
		"so they do not stay there as its guards. Scripts should call grantCreatures instead.");
}

int AdventureServerProxy::setMapVariable(lua_State * L)
{
	LuaStack S(L);

	IGameEventCallback * object;
	S.getNonNull(1, object);
	std::string name;
	S.get(2, name);
	JsonNode value;
	S.get(3, value);

	object->setScriptVariable(LuaContext::scriptScope(L), name, value);
	S.clear();
	return 0;
}

void AdventureServerProxy::removeObject(IGameEventCallback & object, const CGObjectInstance & target)
{
	// visited object stays until its visit ends, so script may keep using it after removal, as HotA allows
	if(object.isObjectBeingVisited(target.id))
		object.removeAfterVisit(target.id);
	else
		object.removeObject(&target, target.getOwner());
}

void AdventureServerProxy::finishQuestOrRemoveObject(IGameEventCallback & object, const CGObjectInstance & target)
{
	if(dynamic_cast<const QuestGate *>(&target))
	{
		// TODO: decide what finishing a quest means for a passage gate; refuse rather than guess
		logScript->warn("finishQuestOrRemoveObject: Quest Gate '%s' is not yet supported, ignoring", target.getObjectNameTextID());
		return;
	}
	if(dynamic_cast<const QuestGuard *>(&target))
	{
		removeObject(object, target);
		return;
	}
	if(dynamic_cast<const SeerHut *>(&target))
	{
		// switches the seer hut to its "empty" state (no active quest) rather than removing the hut itself
		object.setObjPropertyValue(target.id, ObjProperty::SEERHUT_COMPLETE, true);
		return;
	}

	throw LuaApiException("finishQuestOrRemoveObject: object '" + target.getObjectNameTextID() + "' is not a quest source");
}

void AdventureServerProxy::markQuestProposed(IGameEventCallback & object, const CGObjectInstance & target, PlayerColor player)
{
	object.setObjPropertyID(target.id, ObjProperty::SEERHUT_VISITED, player);
}

void AdventureServerProxy::addToQuestLog(IGameEventCallback & object, const CGObjectInstance & target, PlayerColor player)
{
	const auto * questSource = dynamic_cast<const IQuestSource *>(&target);
	if(!questSource)
	{
		logScript->error("addToQuestLog: object '%s' is not a quest source", target.getObjectNameTextID());
		return;
	}
	object.addQuest(player, questSource->getQuestIdentity());
}

void AdventureServerProxy::setQuestHint(IGameEventCallback & object, const CGObjectInstance & target, const LuaMetaString & text, const std::optional<std::vector<LuaComponent>> & components)
{
	std::vector<Component> result;
	if(components)
		for(const auto & component : *components)
			result.push_back(component.toComponent());

	object.setQuestHint(target.id, text.toMetaString(), result);
}

void AdventureServerProxy::disablePlayerEvent(IGameEventCallback & object, const std::string & handler)
{
	object.disableMapEvent(ObjectInstanceID::NONE, handler);
}

void AdventureServerProxy::disableTownEvent(IGameEventCallback & object, const CGTownInstance & town, const std::string & handler)
{
	object.disableMapEvent(town.id, handler);
}

int AdventureServerProxy::random(IGameEventCallback & object, int lower, int upper)
{
	return object.getRandomGenerator().nextInt(lower, upper);
}

void AdventureServerProxy::giveExperience(IGameEventCallback & object, const CGHeroInstance & hero, int64_t amount)
{
	object.giveExperience(&hero, amount);
}

void AdventureServerProxy::setOwner(IGameEventCallback & object, const CGObjectInstance & target, PlayerColor owner)
{
	// the OWNER pack keeps a hero attached to the bonus node of its previous owner, and a hero can not be neutral
	if(dynamic_cast<const CGHeroInstance *>(&target))
		throw std::runtime_error("setOwner: object '" + target.instanceName + "' is a hero; heroes can not change owner");

	// apply of the OWNER pack needs the player state of the new owner, and clients already have the pack by then
	if(owner != PlayerColor::NEUTRAL && (!owner.isValidPlayer() || target.cb->getPlayerStatus(owner) != EPlayerStatus::INGAME))
		throw std::runtime_error("setOwner: owner " + std::to_string(owner.getNum()) + " is neither neutral nor a player in the game");

	const auto * town = dynamic_cast<const CGTownInstance *>(&target);
	if(town && owner.isValidPlayer())
		town->onTownCaptured(object, owner);
	else
		object.setOwner(&target, owner);
}

void AdventureServerProxy::giveResource(IGameEventCallback & object, PlayerColor player, const ResourceType & resource, int amount)
{
	object.giveResource(player, resource.getId(), amount);
}

void AdventureServerProxy::grantSpell(IGameEventCallback & object, const CGHeroInstance & hero, const spells::Spell & spell)
{
	object.changeSpells(&hero, true, {spell.getId()});
}

void AdventureServerProxy::takeSpell(IGameEventCallback & object, const CGHeroInstance & hero, const spells::Spell & spell)
{
	object.changeSpells(&hero, false, {spell.getId()});
}

void AdventureServerProxy::grantPrimarySkill(IGameEventCallback & object, const CGHeroInstance & hero, PrimarySkill skill, int amount)
{
	object.changePrimSkill(&hero, skill, amount, ChangeValueMode::RELATIVE);
}

void AdventureServerProxy::grantSecondarySkill(IGameEventCallback & object, const CGHeroInstance & hero, const Skill & skill, int level)
{
    object.changeSecSkill(&hero, skill.getId(), level, ChangeValueMode::ABSOLUTE);
}

void AdventureServerProxy::grantArtifact(IGameEventCallback & object, const CGHeroInstance & hero, const Artifact & artifact)
{
	object.giveHeroNewArtifact(&hero, artifact.getId(), ArtifactPosition::FIRST_AVAILABLE);
}

void AdventureServerProxy::grantScroll(IGameEventCallback & object, const CGHeroInstance & hero, const spells::Spell & spell)
{
	object.giveHeroNewScroll(&hero, spell.getId(), ArtifactPosition::FIRST_AVAILABLE);
}

namespace
{
// Removes one artifact from a hero, disassembling any combination it is part of first.
void removeHeroArtifact(IGameEventCallback & object, const CGHeroInstance & hero, const ArtifactID & artifact)
{
	if(!hero.hasArt(artifact))
	{
		const auto * assembly = hero.getCombinedArtWithPart(artifact);
		if(assembly)
		{
			DisassembledArtifact da;
			da.al = ArtifactLocation(hero.id, hero.getArtPos(assembly));
			object.sendAndApply(da);
		}
	}
	if(hero.hasArt(artifact))
		object.removeArtifact(ArtifactLocation(hero.id, hero.getArtPos(artifact, false)));
}
}

void AdventureServerProxy::takeArtifact(IGameEventCallback & object, const CGHeroInstance & hero, const Artifact & artifact)
{
	removeHeroArtifact(object, hero, artifact.getId());
}

namespace
{
// Gives the creatures to the hero if its army has room for them. Returns false if the caller has to find room elsewhere.
bool giveCreaturesIfFit(IGameEventCallback & object, const CGHeroInstance & hero, const CCreatureSet & army)
{
	if(!hero.canBeMergedWith(army, true))
		return false;

	object.giveCreatures(&hero, army);
	return true;
}

bool isValidGrant(const Creature & creature, int count)
{
	if(count > 0)
		return true;

	logScript->error("grantCreatures: can not grant %d units of %s", count, creature.getJsonKey());
	return false;
}

void eraseAllStacks(IGameEventCallback & object, const CArmedInstance & army)
{
	for(int slot = 0; slot < GameConstants::ARMY_SIZE && !army.Slots().empty(); ++slot)
		object.eraseStack(StackLocation(army.id, army.Slots().begin()->first), true);
}

void logCreaturesLost(const CGHeroInstance & hero, const Creature & creature, int count)
{
	logScript->warn("grantCreatures: hero '%s' has no room for %d units of %s, they are lost", hero.getNameTextID(), count, creature.getJsonKey());
}
}

void AdventureServerProxy::grantCreatures(IGameEventCallback & object, const CGHeroInstance & hero, const Creature & creature, int count)
{
	if(!isValidGrant(creature, count))
		return;

	CCreatureSet army;
	army.addToSlot(army.getFreeSlot(), creature.getId(), count);
	if(!giveCreaturesIfFit(object, hero, army))
		logCreaturesLost(hero, creature, count);
}

void AdventureServerProxy::takeCreatures(IGameEventCallback & object, const CGHeroInstance & hero, const Creature & creature, int count)
{
	if(count <= 0)
	{
		logScript->error("takeCreatures: can not take %d units of %s", count, creature.getJsonKey());
		return;
	}

	object.takeCreatures(hero.id, {CStackBasicDescriptor(creature.getId(), count)});
}

void AdventureServerProxy::grantWarMachine(IGameEventCallback & object, const CGHeroInstance & hero, const Artifact & machine)
{
	object.giveHeroNewArtifact(&hero, machine.getId(), ArtifactPosition::FIRST_AVAILABLE);
}

void AdventureServerProxy::takeWarMachine(IGameEventCallback & object, const CGHeroInstance & hero, const Artifact & machine)
{
	removeHeroArtifact(object, hero, machine.getId());
}

void AdventureServerProxy::grantSpellbook(IGameEventCallback & object, const CGHeroInstance & hero)
{
	object.giveHeroNewArtifact(&hero, ArtifactID::SPELLBOOK, ArtifactPosition::FIRST_AVAILABLE);
}

void AdventureServerProxy::takeSpellbook(IGameEventCallback & object, const CGHeroInstance & hero)
{
	removeHeroArtifact(object, hero, ArtifactID::SPELLBOOK);
}

void AdventureServerProxy::grantMorale(IGameEventCallback & object, const CGHeroInstance & hero, int amount)
{
	Bonus bonus(BonusDuration::ONE_BATTLE, BonusType::MORALE, BonusSource::OTHER, amount, BonusSourceID());
	GiveBonus gb(GiveBonus::ETarget::OBJECT, hero.id, bonus);
	object.giveHeroBonus(&gb);
}

void AdventureServerProxy::grantLuck(IGameEventCallback & object, const CGHeroInstance & hero, int amount)
{
	Bonus bonus(BonusDuration::ONE_BATTLE, BonusType::LUCK, BonusSource::OTHER, amount, BonusSourceID());
	GiveBonus gb(GiveBonus::ETarget::OBJECT, hero.id, bonus);
	object.giveHeroBonus(&gb);
}

void AdventureServerProxy::grantSpellPoints(IGameEventCallback & object, const CGHeroInstance & hero, int amount, int mode)
{
	int result = amount; // mode 2: set the total directly
	if(mode == 0)
		result = hero.mana + amount;
	else if(mode == 1)
		result = std::max(0, hero.mana - amount);

	object.setManaPoints(hero.id, result);
}

void AdventureServerProxy::grantMovementPoints(IGameEventCallback & object, const CGHeroInstance & hero, int amount, int mode)
{
	int current = hero.movementPointsRemaining();
	int result = amount; // mode 2: set the total directly
	if(mode == 0)
		result = current + amount;
	else if(mode == 1)
		result = std::max(0, current - amount);

	object.setMovePoints(hero.id, result);
}

void AdventureServerProxy::grantCreaturesToHire(IGameEventCallback & object, const CGTownInstance & town, int level, int count)
{
	if(level < 0 || level >= static_cast<int>(town.creatures.size()))
	{
		logScript->error("grantCreaturesToHire: town '%s' has no creature tier %d", town.getNameTextID(), level);
		return;
	}

	SetAvailableCreatures pack;
	pack.tid = town.id;
	pack.creatures = town.creatures;
	pack.creatures[level].first = std::max(0, static_cast<int>(pack.creatures[level].first) + count);

	object.sendAndApply(pack);
}

void AdventureServerProxy::constructBuilding(IGameEventCallback & object, const CGTownInstance & town, BuildingID building)
{
	// HotA scripts re-issue construction every turn and expect existing buildings to be skipped
	if(town.getTown()->buildings.count(building) && !town.hasBuilt(building))
		object.buildStructureForced(town.id, building);
}

std::vector<const CBuilding *> AdventureServerProxy::razeBuilding(IGameEventCallback & object, const CGTownInstance & town, BuildingID building)
{
	const auto & buildings = town.getTown()->buildings;
	if(!buildings.count(building))
		throw std::runtime_error("razeBuilding: town '" + town.getNameTextID() + "' at " + town.visitablePos().toString() + " has no building " + std::to_string(building.getNum()));

	const auto razed = town.getBuildingsToRaze(building);
	if(razed.empty())
		return {};

	std::vector<const CBuilding *> result;
	for(const auto & id : razed)
		result.push_back(buildings.at(id).get());

	object.razeBuildings(town.id, razed);
	return result;
}

const CGObjectInstance * AdventureServerProxy::createObject(IGameEventCallback & object, const std::string & type, const std::string & subtype, int32_t x, int32_t y, int32_t z, const std::optional<LuaObjectOptions> & options)
{
	const auto & identifiers = *LIBRARY->identifiers();
	const auto typeID = identifiers.getIdentifier(ModScope::scopeGame(), "object", type, true);
	if(!typeID)
		throw std::runtime_error("createObject: unknown object type '" + type + "'");

	const auto subtypeID = identifiers.getIdentifier(ModScope::scopeGame(), LIBRARY->objtypeh->getJsonKey(MapObjectID(*typeID)), subtype, true);
	if(!subtypeID)
		throw std::runtime_error("createObject: object type '" + type + "' has no subtype '" + subtype + "'");

	const std::string animation = options && options->templateName ? *options->templateName : std::string();
	if(options && options->templateName && animation.empty())
		throw std::runtime_error("createObject: the template name is empty");

	const bool anyTerrain = options && options->anyTerrain.value_or(false);
	if(anyTerrain && !options->templateName)
		throw std::runtime_error("createObject: anyTerrain needs a template");

	return object.createObject(int3(x, y, z), MapObjectID(*typeID), MapObjectSubID(*subtypeID), animation, anyTerrain);
}

void AdventureServerProxy::setObjectTemplate(IGameEventCallback & object, const CGObjectInstance & target, const std::string & name, const std::optional<LuaObjectOptions> & options)
{
	if(options && options->templateName)
		throw std::runtime_error("setObjectTemplate: the picture is the 'name' argument, not an option");
	object.setObjectTemplate(&target, name, options && options->anyTerrain.value_or(false));
}

const CGObjectInstance * AdventureServerProxy::createWanderingMonster(IGameEventCallback & object, const Creature & creature, int32_t count, int32_t x, int32_t y, int32_t z)
{
	if(count < 1)
		throw std::runtime_error("createWanderingMonster: can not place " + std::to_string(count) + " units of " + creature.getJsonKey());

	return object.createWanderingMonster(int3(x, y, z), creature.getId(), count);
}

const CGTownInstance * AdventureServerProxy::createTown(IGameEventCallback & object, const std::string & faction, int32_t x, int32_t y, int32_t z, const std::optional<LuaTownOptions> & options)
{
	const auto factionID = LIBRARY->identifiers()->getIdentifier(ModScope::scopeGame(), LIBRARY->objtypeh->getJsonKey(Obj::TOWN), faction, true);
	if(!factionID)
		throw std::runtime_error("createTown: faction '" + faction + "' has no town");

	TownCreationOptions request;
	request.faction = FactionID(*factionID);
	request.visitablePosition = int3(x, y, z);
	if(options)
	{
		request.owner = options->owner.value_or(PlayerColor::NEUTRAL);
		request.buildings = options->buildings;
		request.name = options->name;
		if(options->garrison)
		{
			request.garrison.emplace();
			for(const auto & stack : *options->garrison)
				request.garrison->emplace_back(stack.creature ? stack.creature->getId() : CreatureID(CreatureID::NONE), stack.count);
		}
	}
	return object.createTown(request);
}

const CGHeroInstance * AdventureServerProxy::addPlayer(IGameEventCallback & object, PlayerColor player, const LuaPlayerOptions & options)
{
	if(!options.town)
		throw std::runtime_error("addPlayer: options.town is not a town");

	NewPlayerOptions request;
	request.town = options.town->id;
	if(options.faction)
	{
		const auto factionID = LIBRARY->identifiers()->getIdentifier(ModScope::scopeGame(), LIBRARY->objtypeh->getJsonKey(Obj::TOWN), *options.faction, true);
		if(!factionID)
			throw std::runtime_error("addPlayer: faction '" + *options.faction + "' has no town");
		request.faction = FactionID(*factionID);
	}
	request.team = options.team;
	request.hero = options.hero;
	return object.addPlayer(player, request);
}

void AdventureServerProxy::resetObject(IGameEventCallback & object, const CGObjectInstance & target)
{
	object.resetRewardableObject(target.id);
}

namespace
{
template<typename Identifier>
Identifier resolveSurfaceType(const std::string & method, const std::string & kind, const std::string & name)
{
	const auto identifier = LIBRARY->identifiers()->getIdentifier(ModScope::scopeGame(), kind, name, true);
	if(!identifier)
		throw std::runtime_error(method + ": unknown " + kind + " '" + name + "'");
	return Identifier(*identifier);
}
}

void AdventureServerProxy::revealArea(IGameEventCallback & object, PlayerColor player, int32_t x, int32_t y, int32_t z, int32_t radius)
{
	object.revealArea(int3(x, y, z), radius, player);
}

int AdventureServerProxy::setTerrain(IGameEventCallback & object, const std::vector<int3> & tiles, const std::string & terrain)
{
	return object.changeTerrain(tiles, resolveSurfaceType<TerrainId>("setTerrain", "terrain", terrain));
}

LuaObstacleReplacement AdventureServerProxy::replaceObstacles(IGameEventCallback & object, const std::vector<int3> & tiles, const std::optional<LuaObstacleFilter> & filter)
{
	ObstacleReplacementFilter request;
	if(filter && filter->types)
	{
		for(const auto & name : *filter->types)
		{
			static const std::set<std::string> known = {"mountain", "tree", "lake", "crater", "rock", "plant", "structure", "animal", "other"};
			if(!known.count(name))
				throw std::runtime_error("replaceObstacles: unknown obstacle type '" + name + "'");
			request.types.push_back(ObstacleSet::typeFromString(name));
		}
	}
	if(filter && filter->sets)
	{
		for(const auto & name : *filter->sets)
		{
			const auto id = LIBRARY->identifiers()->getIdentifier(ModScope::scopeGame(), "biome", name, true);
			if(!id)
				throw std::runtime_error("replaceObstacles: unknown obstacle set '" + name + "'");
			request.sets.push_back(*id);
		}
	}

	const auto result = object.replaceObstacles(tiles, request);

	LuaObstacleReplacement reply;
	reply.removed = result.removed;
	reply.placed = result.placed;
	for(const auto & tile : result.kept)
		reply.kept.push_back({tile.x, tile.y, tile.z});
	return reply;
}

LuaObstacleLayout AdventureServerProxy::planObstacleRelayout(IGameEventCallback & object, const std::vector<int3> & tiles)
{
	const auto layout = object.planObstacleRelayout(tiles);

	const auto convert = [](const ObstaclePiece & piece)
	{
		LuaObstaclePiece result;
		if(!piece.name.empty())
			result.name = piece.name;
		result.type = LIBRARY->objtypeh->getJsonKey(piece.type);
		result.subtype = LIBRARY->objtypeh->getHandlerFor(piece.type, piece.subtype).getJsonKey();
		result.templateName = piece.animation;
		result.x = piece.position.x;
		result.y = piece.position.y;
		result.z = piece.position.z;
		return result;
	};

	LuaObstacleLayout reply;
	std::ranges::transform(layout.removed, std::back_inserter(reply.removed), convert);
	std::ranges::transform(layout.placed, std::back_inserter(reply.placed), convert);
	for(const auto & tile : layout.opened)
		reply.opened.push_back({tile.x, tile.y, tile.z});
	for(const auto & tile : layout.closed)
		reply.closed.push_back({tile.x, tile.y, tile.z});
	return reply;
}

std::vector<const CGObjectInstance *> AdventureServerProxy::changeObstacles(IGameEventCallback & object, const std::vector<std::string> & removed, const std::vector<LuaObstaclePiece> & placed)
{
	const auto & identifiers = *LIBRARY->identifiers();

	std::vector<ObstaclePiece> pieces;
	for(const auto & piece : placed)
	{
		const auto typeID = identifiers.getIdentifier(ModScope::scopeGame(), "object", piece.type, true);
		if(!typeID)
			throw std::runtime_error("changeObstacles: unknown object type '" + piece.type + "'");
		const auto subtypeID = identifiers.getIdentifier(ModScope::scopeGame(), LIBRARY->objtypeh->getJsonKey(MapObjectID(*typeID)), piece.subtype, true);
		if(!subtypeID)
			throw std::runtime_error("changeObstacles: object type '" + piece.type + "' has no subtype '" + piece.subtype + "'");

		pieces.push_back({"", MapObjectID(*typeID), MapObjectSubID(*subtypeID), piece.templateName, int3(piece.x, piece.y, piece.z)});
	}

	return object.changeObstacles(removed, pieces);
}

int AdventureServerProxy::setRoad(IGameEventCallback & object, const std::vector<int3> & tiles, const std::optional<std::string> & road)
{
	return object.changeRoads(tiles, road ? resolveSurfaceType<RoadId>("setRoad", "road", *road) : RoadId::NO_ROAD);
}

int AdventureServerProxy::setRiver(IGameEventCallback & object, const std::vector<int3> & tiles, const std::optional<std::string> & river)
{
	return object.changeRivers(tiles, river ? resolveSurfaceType<RiverId>("setRiver", "river", *river) : RiverId::NO_RIVER);
}

void AdventureServerProxy::showMessage(IGameEventCallback & object, PlayerColor player, const LuaMetaString & text,
	const std::optional<std::vector<LuaComponent>> & components, const std::optional<int> & soundID, const std::optional<int> & windowType)
{
	InfoWindow iw;
	iw.player = player;
	iw.text = text.toMetaString();
	if(components)
		for(const auto & component : *components)
			iw.components.push_back(component.toComponent());
	if(soundID)
		iw.soundID = static_cast<ui16>(*soundID);
	if(windowType)
		iw.type = static_cast<EInfoWindowMode>(*windowType);

	object.showInfoDialog(&iw);
}

void AdventureServerProxy::spawnDialog(IGameEventCallback & object, PlayerColor player, const LuaMetaString & text,
	int mode, const std::optional<std::vector<LuaComponent>> & components)
{
	// mode 0 is an acknowledge-only reward box; anything else is a yes/no question.
	BlockingDialog bd(mode != 0, false);
	bd.player = player;
	bd.text = text.toMetaString();
	if(components)
		for(const auto & component : *components)
			bd.components.push_back(component.toComponent());

	object.showScriptDialog(&bd);
}

void AdventureServerProxy::spawnBattle(IGameEventCallback & object, const CGObjectInstance & host, const CGHeroInstance & hero, const JsonNode & army)
{
	// The visited event/pandora is reused as the opposing army: its own garrison is discarded and the
	// event's creatures are placed into it, then the hero fights it in place.
	const auto * armedHost = dynamic_cast<const CArmedInstance *>(&host);
	if(!armedHost)
	{
		logScript->error("startBattle: host object '%s' can not hold an army", host.getObjectNameTextID());
		return;
	}

	eraseAllStacks(object, *armedHost);

	int slotIndex = 0;
	for(const auto & slot : army.Vector())
	{
		if(slotIndex >= GameConstants::ARMY_SIZE)
			break;

		const auto & entry = slot.Vector();
		if(entry.size() >= 2 && entry[0].Integer() > 0)
		{
			CreatureID creature = CreatureID::decode(entry[1].String());
			if(creature.hasValue())
				object.insertNewStack(StackLocation(armedHost->id, SlotID(slotIndex)), creature.toCreature(), entry[0].Integer());
		}
		++slotIndex;
	}

	object.startBattle(&hero, armedHost);
}

bool AdventureServerProxy::spawnCreatureGrant(IGameEventCallback & object, const CGObjectInstance & host, const CGHeroInstance & hero, const Creature & creature, int count)
{
	if(!isValidGrant(creature, count))
		return false;

	CCreatureSet army;
	army.addToSlot(army.getFreeSlot(), creature.getId(), count);
	if(giveCreaturesIfFit(object, hero, army))
		return false;

	// Same as creatures granted as a reward: they wait in the visited object while the hero picks what to keep.
	// Only rewardable objects (Pandora's Box, Event, quest objects) are known to have no other use for their army.
	const auto * rewardableHost = dynamic_cast<const CRewardableObject *>(&host);
	if(!rewardableHost || rewardableHost->stacksCount() != 0)
	{
		logScript->error("grantCreatures: hero '%s' has no room for %d units of %s, and object '%s' at %s can not hold them",
			hero.getNameTextID(), count, creature.getJsonKey(), host.getObjectNameTextID(), host.visitablePos().toString());
		return false;
	}

	object.giveCreatures(rewardableHost, &hero, army, false);
	return true;
}

bool AdventureServerProxy::spawnTownCreatureGrant(IGameEventCallback & object, const CGTownInstance & town, const CGHeroInstance & hero, const Creature & creature, int count)
{
	if(!isValidGrant(creature, count))
		return false;

	CCreatureSet army;
	army.addToSlot(army.getFreeSlot(), creature.getId(), count);
	if(giveCreaturesIfFit(object, hero, army))
		return false;

	// A town with a garrison hero has no army of its own - it belongs to that hero
	SlotID slot = town.getGarrisonHero() ? SlotID() : town.getSlotFor(creature.getId());
	if(town.getVisitingHero() != &hero || !slot.validSlot())
	{
		logCreaturesLost(hero, creature, count);
		return false;
	}

	object.addToSlot(StackLocation(town.id, slot), creature.getId().toCreature(), count);
	object.showGarrisonDialog(town.id, hero.id, MetaString());
	return true;
}

void AdventureServerProxy::discardArmy(IGameEventCallback & object, const CGObjectInstance & host)
{
	const auto * armedHost = dynamic_cast<const CArmedInstance *>(&host);
	if(!armedHost)
		throw std::runtime_error("discardArmy: object '" + host.getObjectNameTextID() + "' has no army");

	eraseAllStacks(object, *armedHost);
}

}
