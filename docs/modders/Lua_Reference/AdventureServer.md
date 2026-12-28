# AdventureServer

The authoritative adventure-map mutation interface. Available only to scripts running on the server; every call emits a network pack so clients receive the resulting state change. Grants rewards, shows dialogs, creates and removes map objects, razes town buildings and stores script variables.

### setMapVariable

Stores a named value that persists in the save file and can be read back later with Game:getMapVariable. Use it to remember progress across visits, such as whether a one-time reward was already handed out. Variables belong to the calling script: the map script and each mod see only their own.

- param `name`: `string` — Name of the variable to store under.
- param `value`: `any` — Value to store; any value that survives as JSON - number, string, boolean, or a table of those. Overwrites any previous value.

### removeObject

Permanently removes a map object from the adventure map. The object disappears for every player; if it was a town or a hero, ownership and garrison are lost as well. There is no undo. Every handle to a removed object errors when used, except for the object of a running visit, which stays on the map until the visit ends.

- param `target`: [`MapObject`](MapObject.md) — Map object to remove.

### finishQuestOrRemoveObject

Ends the current quest of the given object. A seer hut's active quest is marked complete and cleared, without removing the hut itself; a quest guard is removed from the map. Errors when the object is not a quest source - use removeObject for plain events and pandoras.

- param `target`: [`MapObject`](MapObject.md) — The quest source (seer hut / quest guard) that just finished its quest.

### markQuestProposed

Internal plumbing for registerQuest: remembers that a player has already been offered this quest, so a later visit shows the progression text instead of the proposal text again.

- param `target`: [`MapObject`](MapObject.md) — The quest source (seer hut / quest guard) to mark.
- param `player`: `integer` — Player who has now seen the quest proposed.

### addToQuestLog

Adds the object's active quest to a player's in-game quest log. Calling it again for a quest already in the log does nothing.

- param `target`: [`MapObject`](MapObject.md) — The quest source (seer hut / quest guard) to add.
- param `player`: `integer` — Player whose quest log gains the entry.

### setQuestHint

Sets the hover / quest-log hint of a scripted quest, and the icons shown with it in the quest log.

- param `target`: [`MapObject`](MapObject.md) — The quest source (seer hut / quest guard) whose hint changes.
- param `text`: [`MetaString`](MetaString.md) — New hover / quest-log text for the object's active quest.
- param `components`: [`Component[]?`](Component.md) — Icons shown with the hint in the quest log; nil for none.

### disablePlayerEvent

Turns off a timed player event of the map, so it no longer occurs.

- param `handler`: `string` — Name of the map script handler that the timed player event runs.

### disableTownEvent

Turns off a timed event of a town, so it no longer occurs.

- param `town`: [`TownInstance`](TownInstance.md) — Town that owns the event.
- param `handler`: `string` — Name of the map script handler that the timed town event runs.

### random

Returns a random whole number in the given range. Draws from the game's own random generator, so the result stays consistent with saved games and network play - do not use Lua's math.random for gameplay decisions.

- param `lower`: `integer` — Smallest value that may be returned.
- param `upper`: `integer` — Largest value that may be returned.

- returns `integer` — A whole number between lower and upper, both ends included.

### giveExperience

Awards experience points to a hero, triggering any level-ups (and the level-up dialog for a human player) that result.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that gains the experience.
- param `amount`: `integer` — Experience points to add. The hero levels up automatically if the total crosses a level threshold.

### giveResource

Adds or removes a single resource for one player.

- param `player`: `integer` — Player whose treasury changes.
- param `resource`: [`ResourceType`](ResourceType.md) — Resource to change, as returned by Services:getResourceByName.
- param `amount`: `integer` — How much to add. Use a negative number to take resources away; the treasury is clamped at zero and never goes negative.

### setOwner

Transfers ownership of a map object to another player. For a town or mine this immediately moves its income and control; it does not move any garrisoned army or visiting hero. A player gets a town as with a capture: it stops the countdown of a player left without towns, loses its capitol if the player already has one, and shows its area to the player. Errors for heroes and for players that are not in the game.

- param `object`: [`MapObject`](MapObject.md) — Map object whose owner changes, such as a town, mine or dwelling. Heroes are rejected.
- param `owner`: `integer` — New owner: a player still in the game, or the neutral player to make the object unowned.

### grantSpell

Teaches a spell to a hero, writing it into the hero's spellbook. The hero needs a spellbook for the spell to be usable in battle. Teaching a spell the hero already knows does nothing.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that learns the spell.
- param `spell`: [`Spell`](Spell.md) — Spell to teach, as returned by Services:getSpellByName.

### takeSpell

Removes a spell from a hero's spellbook. Does nothing if the hero did not know the spell.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that forgets the spell.
- param `spell`: [`Spell`](Spell.md) — Spell to remove, as returned by Services:getSpellByName.

### grantPrimarySkill

Permanently raises or lowers one of a hero's four primary skills.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero whose skill changes.
- param `skill`: `integer` — Primary skill to change; use ENUM.PrimarySkill.
- param `amount`: `integer` — How many points to add. Use a negative number to reduce the skill; it is clamped at zero and never goes negative.

### grantSecondarySkill

Teaches a secondary skill to a hero, or changes it to the given mastery. A hero who has no free skill slots left will not learn a brand-new skill.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that learns the skill.
- param `skill`: [`Skill`](Skill.md) — Secondary skill to grant, as returned by Services:getSecondarySkillByName.
- param `level`: `integer` — Mastery to move to: 1 = basic, 2 = advanced, 3 = expert.

### grantArtifact

Gives an artifact to a hero. It is equipped in a matching free slot, or placed in the backpack when no suitable slot is free. The hero gains the artifact's bonuses only while it is equipped.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that receives the artifact.
- param `artifact`: [`Artifact`](Artifact.md) — Artifact to give, as returned by Services:getArtifactByName.

### grantScroll

Gives a spell scroll to a hero. While the scroll is carried the hero may cast that spell even without a spellbook. The scroll occupies an artifact slot like any other artifact.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that receives the scroll.
- param `spell`: [`Spell`](Spell.md) — Spell written on the scroll, as returned by Services:getSpellByName.

### takeArtifact

Removes an artifact from a hero, whether it is equipped or sitting in the backpack. If the artifact is a part of an assembled combination artifact, the combination is taken apart first and the remaining parts stay with the hero. Does nothing if the hero does not own the artifact.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that loses the artifact.
- param `artifact`: [`Artifact`](Artifact.md) — Artifact to remove, as returned by Services:getArtifactByName.

### grantCreatures

Adds creatures to a hero's army.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero whose army grows.
- param `creature`: [`Creature`](Creature.md) — Creature to add, as returned by Services:getCreatureByName.
- param `count`: `integer` — How many creatures to add. They join an existing stack of the same creature, or take a new army slot. If the army has no room, a map script running on an object visit shows a garrison window to choose which creatures to keep, and a town event moves them to the garrison of the town that the hero visits; otherwise they are lost.

### takeCreatures

Removes creatures of one type from a hero's army.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero whose army shrinks.
- param `creature`: [`Creature`](Creature.md) — Creature to remove, as returned by Services:getCreatureByName.
- param `count`: `integer` — How many to remove. If the hero has fewer, all of them are removed. Emptied stacks disappear.

### grantWarMachine

Gives a war machine to a hero, placing it in its dedicated equipment slot. Has no effect if the hero already carries a war machine in that slot.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that receives the war machine.
- param `machine`: [`Artifact`](Artifact.md) — War machine to give, as returned by Services:getArtifactByName.

### takeWarMachine

Removes a war machine from a hero. Does nothing if the hero did not carry it.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that loses the war machine.
- param `machine`: [`Artifact`](Artifact.md) — War machine to remove, as returned by Services:getArtifactByName.

### grantSpellbook

Gives a spellbook to a hero, without which learned spells cannot be cast in battle. Does nothing if the hero already has a spellbook.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that receives the spellbook.

### takeSpellbook

Removes the hero's spellbook. The hero keeps the list of learned spells but can no longer cast them until given a spellbook again. Does nothing if the hero had no spellbook.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that loses the spellbook.

### grantMorale

Gives a hero a temporary morale bonus that lasts until the end of the hero's next battle. Repeated calls each add another separate bonus rather than replacing the previous one.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that receives the morale change.
- param `amount`: `integer` — Morale points to add; use a negative number to lower morale.

### grantLuck

Gives a hero a temporary luck bonus that lasts until the end of the hero's next battle. Repeated calls each add another separate bonus rather than replacing the previous one.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that receives the luck change.
- param `amount`: `integer` — Luck points to add; use a negative number to lower luck.

### grantSpellPoints

Changes a hero's remaining spell points. The mode selects whether the amount is added, subtracted or set as the new total.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero whose spell points change.
- param `amount`: `integer` — Spell points involved in the change.
- param `mode`: `integer` — 0 adds the amount, 1 subtracts it (clamped at zero), 2 sets the total to the amount.

### grantMovementPoints

Changes a hero's remaining movement points for the current turn. The mode selects whether the amount is added, subtracted or set.

- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero whose movement points change.
- param `amount`: `integer` — Movement points involved in the change.
- param `mode`: `integer` — 0 adds the amount, 1 subtracts it (clamped at zero), 2 sets the total to the amount.

### grantCreaturesToHire

Changes the number of creatures available to hire at one tier of a town on the map.

- param `town`: [`TownInstance`](TownInstance.md) — Town whose pool of creatures available to hire changes.
- param `level`: `integer` — Creature tier (0-7) whose available pool is modified.
- param `count`: `integer` — How many extra creatures become available to hire at that tier. Use a negative number to reduce the pool; it is clamped at zero.

### constructBuilding

Erects a building in a town for free, ignoring the usual cost and prerequisites. Erecting a building also erects the automatic buildings whose requirements are now met, such as a village hall that was razed.

- param `town`: [`TownInstance`](TownInstance.md) — Town that gains the building.
- param `building`: `Building|integer` — Building to erect, from TownInstance:getBuildings or Faction:getBuildingByName, or its number.

### razeBuilding

Removes a building from a town together with its upgrades and every building that requires it, directly or through other buildings. A building that stood without its requirements, as maps may place them, stays. Does not count as the town's daily demolition. Errors when the town's faction has no such building.

- param `town`: [`TownInstance`](TownInstance.md) — Town that loses the building.
- param `building`: `Building|integer` — Building to remove, from TownInstance:getBuildings or Faction:getBuildingByName, or its number.

- returns [`Building[]`](Building.md) — The removed buildings, ordered by number; empty when the building was not built.

### createObject

Places a new object with its visitable tile at the given position and lets every player know about it. An object that can not be visited, such as an obstacle, has the position as its bottom-right tile and takes a random picture among those of the terrain that fit there. Rewards, guards and other contents are rolled the same way as for an object placed by the map. A monster type places a wandering monster of a random size, as createWanderingMonster. Errors when a tile of the object is outside the map, occupied or holds the grail, when the type has no picture for the terrain, when the 'template' option names a picture that is not of the type or, without 'anyTerrain', does not allow the terrain, and for types that only maps can place: towns (see createTown), heroes, prisons, quest guards, random objects, artifacts, teleporters and obelisks.

- param `type`: `string` — Object type, as returned by MapObject:getTypeName, e.g. 'core:creatureBank'; the mod scope may be omitted.
- param `subtype`: `string` — Object subtype, as returned by MapObject:getSubtypeName, e.g. 'core:cyclopsStockpile'.
- param `x`: `integer`
- param `y`: `integer`
- param `z`: `integer` — Level, 0 for the surface.
- param `options`: [`ObjectOptions?`](ObjectOptions.md) — Picture to place; nil for a random one.

- returns [`MapObject`](MapObject.md) — The new object.

### setObjectTemplate

Changes the picture of an object in place, keeping its owner, garrison, stock and every other state. For objects whose picture depends on the terrain under them, such as mines, after the terrain was repainted. A static obstacle may take the picture of any other obstacle type, with the same blocked tiles; its type and subtype become those of the picture, and the option 'anyTerrain' skips the terrain check, for seasonal pictures on other ground. Errors when the picture is not of the object's type and subtype (for an obstacle: of no obstacle type), when it blocks or can be visited on other tiles than the current one, when it does not allow the terrain under the object (without 'anyTerrain'), for 'anyTerrain' on an object that is not a static obstacle, and for heroes and boats.

- param `target`: [`MapObject`](MapObject.md) — Map object to repaint.
- param `name`: `string` — Picture to give, as MapObject:getTemplate returns it in 'animation'; case does not matter.
- param `options`: [`ObjectOptions?`](ObjectOptions.md) — Only 'anyTerrain' is read here; nil for the terrain check.

### createWanderingMonster

Places an aggressive wandering monster that grows every week and may flee, like the monsters that appear at the start of a week. Errors as createObject does, and on water.

- param `creature`: [`Creature`](Creature.md) — Creature of the monster, as returned by Services:getCreatureByName.
- param `count`: `integer` — Number of creatures, at least 1.
- param `x`: `integer`
- param `y`: `integer`
- param `z`: `integer` — Level, 0 for the surface.

- returns [`MapObject`](MapObject.md) — The new monster.

### createTown

Places a new town and lets every player know about it. The town gets what a town placed by the map gets: buildings, mage guild spells, a name, a garrison and creatures to hire for one week. An owner gets the town as with a capture: it stops the countdown of a player left without towns, loses its capitol if the owner already has one, and shows its area to the owner. Errors when the faction has no town, when a tile of the town is outside the map, occupied or holds the grail, on water and rock, for a player that is not in the game, for a building the faction does not have, and for more than 7 garrison stacks or a stack without units.

- param `faction`: `string` — Faction of the town, as returned by Faction:getJsonKey, e.g. 'core:necropolis'; the mod scope may be omitted.
- param `x`: `integer`
- param `y`: `integer`
- param `z`: `integer` — Level, 0 for the surface. The position is the gate of the town.
- param `options`: [`TownOptions?`](TownOptions.md) — Owner, buildings, garrison and name of the town; nil for the defaults of a town placed by the map.

- returns [`TownInstance`](TownInstance.md) — The new town.

### addPlayer

Brings an AI player into the game. It gets the town as with a capture, the starting resources of an AI player at the difficulty of the game and its first turn on the next day, or on the day that starts when added in onGameStart, onDayStart or onWeekStart. An eliminated player starts anew, without what it had before. Gaining the town counts for the victory conditions of the map. Errors for a colour that is in the game, was played by a human or is not a player colour, for a town that is owned or, with a hero, has a visiting hero, for a team of a player not in the game and for a faction without towns.

- param `player`: `integer` — Colour of the new player, one of ENUM.PlayerColor: a colour nobody plays, see Game:getPlayerStatus, or the colour of an eliminated AI player.
- param `options`: [`PlayerOptions`](PlayerOptions.md) — Town, faction, team and hero of the new player.

- returns [`HeroInstance`](HeroInstance.md) — The hero standing in the town, or nil when options.hero is false or no hero is left to hire.

### resetObject

Rolls new rewards and guards for an object, as its periodic reset does, and forgets which heroes and players visited it. Errors for objects whose rewards come from the map instead of their type, such as Pandora's Box, events and seer huts, and for objects without rewards.

- param `target`: [`MapObject`](MapObject.md) — Object whose rewards are restored, such as a creature bank or a windmill.

### setTerrain

Repaints tiles with another terrain and shows the change to every player at once. Like the map editor, it also repaints neighbours that would not fit the new terrain and picks new pictures for the tiles around, so more tiles than requested may change. Tiles that become water or rock lose their road and river. Errors, changing nothing, when a tile is outside the map, or when a changed tile would turn between land, water and rock under an object, or put the grail on water or rock. Land to land changes under objects are allowed.

- param `tiles`: `integer[][]` — Tiles to repaint, each a table {x, y, z}; at most 4096.
- param `terrain`: `string` — Terrain, as returned by Tile:getTerrain, e.g. 'core:snow'; the mod scope may be omitted.

- returns `integer` — Number of tiles whose surface changed, including the neighbours.

### replaceObstacles

Replaces the obstacles that lie entirely inside the area, such as trees, mountains and lakes, with others that fit the terrain, and shows the change to every player at once. The tiles they blocked stay blocked and no other tile becomes blocked, so paths do not change; gaps are filled with one-tile obstacles. An obstacle whose tiles no obstacle of the filter fits on its terrain stays, and its tiles are listed in the result. Obstacles reaching outside the area, and obstacles of other types than filter.types, are not touched. Errors, changing nothing, when a tile is outside the map or a type or set is unknown.

- param `tiles`: `integer[][]` — Area, each tile a table {x, y, z}; at most 4096.
- param `filter`: [`ObstacleFilter?`](ObstacleFilter.md) — Obstacle types and sets to put in; nil for any obstacle that fits.

- returns [`ObstacleReplacement`](ObstacleReplacement.md) — Counts of removed and placed obstacles and the tiles of obstacles left in place.

### planObstacleRelayout

Plans new shapes for the obstacles that lie entirely inside the area, so mountains, forests and lakes appear and vanish, with obstacles of the terrain as the random map generator picks them. Changes nothing; apply the plan with AdventureServer:changeObstacles. Passable tiles stay connected as before, and visitable objects, the tiles next to them, roads and rivers stay free. Errors when a tile is outside the map.

- param `tiles`: `integer[][]` — Area, each tile a table {x, y, z}; at most 4096.

- returns [`ObstacleLayout`](ObstacleLayout.md) — The obstacles to remove and to put in, and the tiles whose blocking changes.

### changeObstacles

Removes and places static obstacles and shows the change to every player at once. Pieces ignore the terrain they allow, so the 'removed' pieces of a plan restore the former layout. Errors, changing nothing, when a name is not a static obstacle, a piece has no such picture, or it would cover a visitable tile or lie wholly outside the map.

- param `remove`: `string[]` — Instance names of static obstacles to remove.
- param `place`: [`ObstaclePiece[]`](ObstaclePiece.md) — Obstacles to put in.

- returns [`MapObject[]`](MapObject.md) — The new objects, in the order of 'place'.

### setRoad

Lays or removes a road and shows the change to every player at once. Neighbouring roads change their picture to connect. Errors, changing nothing, when a tile is outside the map, or when a road is laid on water or rock.

- param `tiles`: `integer[][]` — Tiles to change, each a table {x, y, z}; at most 4096.
- param `road`: `string?` — Road, as returned by Tile:getRoad, e.g. 'core:dirtRoad'; nil removes the road.

- returns `integer` — Number of tiles whose surface changed, including the neighbours.

### setRiver

Lays or removes a river and shows the change to every player at once. Neighbouring rivers change their picture to connect. Errors, changing nothing, when a tile is outside the map, or when a river is laid on water or rock.

- param `tiles`: `integer[][]` — Tiles to change, each a table {x, y, z}; at most 4096.
- param `river`: `string?` — River, as returned by Tile:getRiver, e.g. 'core:waterRiver'; nil removes the river.

- returns `integer` — Number of tiles whose surface changed, including the neighbours.

### revealArea

Removes the fog of war around a tile for a player and its allies, as a hero's sight does. Errors for a player that is not in the game, a centre outside the map and a negative radius.

- param `player`: `integer` — Player in the game whose team sees the area.
- param `x`: `integer`
- param `y`: `integer`
- param `z`: `integer` — Level, 0 for the surface.
- param `radius`: `integer` — Tiles revealed around the centre, 0 for the centre only.

### showMessage

Pops up a message box for one player. This call does not wait for the player to react - the script continues immediately and the box is shown at the next opportunity. Use it for notifications, not for questions.

- param `player`: `integer` — Player who should see the message. Other players see nothing.
- param `text`: [`MetaString`](MetaString.md) — The message text, built with MetaString so it can be translated and can embed names and numbers.
- param `components`: [`Component[]?`](Component.md) — Optional icons shown under the text, such as awarded resources or artifacts. Omit for a plain text box.
- param `soundID`: `integer?` — Optional sound to play when the message opens. Omit for the default.
- param `windowType`: `integer?` — Optional look of the window. Omit to let the engine pick automatically based on the contents.

### spawnDialog

Internal plumbing for the blocking showQuestion / showRewardsMessage helpers: shows a modal dialog and registers the question whose answer resumes the paused script. Scripts should call showQuestion / showRewardsMessage instead.

- param `player`: `integer` — Player who must answer the dialog.
- param `text`: [`MetaString`](MetaString.md) — The dialog text, built with MetaString.
- param `mode`: `integer` — 0 shows a plain acknowledge box; any other value shows a yes/no question.
- param `components`: [`Component[]?`](Component.md) — Optional icons shown under the text.

### spawnBattle

Internal plumbing for the startBattle helper: replaces the host object's garrison with the given creatures and starts a battle against the visiting hero. Scripts should call startBattle instead.

- param `host`: [`MapObject`](MapObject.md) — The visited event/pandora whose garrison is replaced with the opposing army.
- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero that fights the army.
- param `army`: `any` — List of {count, creatureKey} pairs describing the opposing army.

### spawnCreatureGrant

Internal plumbing for the grantCreatures helper of object visits. Scripts should call grantCreatures instead.

- param `host`: [`MapObject`](MapObject.md) — The visited object that holds the creatures the hero has no room for.
- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero whose army grows.
- param `creature`: [`Creature`](Creature.md) — Creature to add.
- param `count`: `integer` — How many creatures to add.

- returns `boolean` — True if a garrison window was opened and the script must wait for it to close.

### spawnTownCreatureGrant

Internal plumbing for the grantCreatures helper of town events. Scripts should call grantCreatures instead.

- param `town`: [`TownInstance`](TownInstance.md) — Town of the event, whose garrison takes the creatures the hero has no room for.
- param `hero`: [`HeroInstance`](HeroInstance.md) — Hero whose army grows.
- param `creature`: [`Creature`](Creature.md) — Creature to add.
- param `count`: `integer` — How many creatures to add.

- returns `boolean` — True if a garrison window was opened and the script must wait for it to close.

### discardArmy

Internal plumbing for the grantCreatures helper: removes the creatures that the hero left in the visited object, so they do not stay there as its guards. Scripts should call grantCreatures instead.

- param `host`: [`MapObject`](MapObject.md) — The visited object whose army is removed.
