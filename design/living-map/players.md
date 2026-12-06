# New players in a running game

A script brings a colour into the game with an AI, a starting town and a hero. Engine paths are on `living-map` at d3c7b04a1. PR: one engine PR "players joining a running game", plus a separate fix for `setOwner` (see [Fixes on the way](#fixes-on-the-way)).

## Which colours

- Free colour: `PlayerColor` 0..7 without a `PlayerState` (`CGameState::players` holds only colours in `StartInfo::playerInfos`, `CGameState::initPlayerStates`). This covers map colours nobody can play, colours the lobby left out and colours pruned by RMG.
- Eliminated colour: `PlayerState::status == LOSER` and `PlayerSettings::isControlledByAI()`. A colour a human played is rejected: its client still holds a `CPlayerInterface` and the lobby maps it to a connection.
- Rejected: `INGAME`, `WINNER`, `NEUTRAL`, `SPECTATOR`, out-of-range values. The limit is the 8 colours; no new colour values.
- Team: by default a new team, allied with nobody: the lowest `TeamID` not in `CGameState::teams` (at most 7 other teams exist, so one is always free). A revived colour that was alone in its team keeps that team and its fog. `options.team = <colour>` joins the team of an `INGAME` player; joining a human's team gives an allied AI (`adventureAlliedAI`, `CClient::aiNameForPlayer`) and shared vision.

## Lua API

`AdventureServer` (server thread, all hooks; non-blocking):

```lua
server:addPlayer(color, {
	town = townInstance,  -- required; neutral town
	faction = faction,    -- optional; default the town's faction
	team = allyColor,     -- optional; default a new team
	hero = true,          -- optional, default true: native tavern hero with full army stands in the town
}) -> HeroInstance?       -- the hero, nil when hero = false or the hero pool is empty
```

- One method for free and eliminated colours: the colour's state decides. A Lua caller cannot tell the two apart more cheaply than the engine can.
- Rejects (`std::runtime_error` naming the method, colour and reason): colour not free/eliminated-AI as above; `town` not neutral, not a town, or with a visiting hero while `hero = true`; `team` not an `INGAME` player; faction not playable (`FactionID` without towns).
- `ENUM.PlayerStatus` gains `none` = `EPlayerStatus::WRONG`, so `game:getPlayerStatus(color) == ENUM.PlayerStatus.none` finds free colours (`Enums::exportPlayerStatus`).
- Resources: the AI difficulty start of `config/difficulty.json`; more through `giveResource`.
- Bound in `AdventureServerProxy::addPlayer` over a new `IGameEventCallback::addPlayer(PlayerColor, const NewPlayerOptions &)`; `NewPlayerOptions { ObjectInstanceID town; FactionID faction; std::optional<TeamID> team; bool hero; }` lives in `lib/callback/`.

## Pack

New `PlayerJoinsGame : CPackForClient` (`lib/networkPacks/PacksForClient.h`), registered as the next free id in `lib/serializer/RegisterTypes.h`. Fields: `player`, `team`, `PlayerSettings settings` (castle, `name` = `allTexts[468]`, `compOnly = true`, empty `connectedPlayerIDs`).

`GameStatePackVisitor::visitPlayerJoinsGame`, the same on server and clients:

1. `scenarioOps->playerInfos[player] = settings`. `initialOpts` stays: a restart replays the original game.
2. `map->players[player]`: `canComputerPlay = true`, `canHumanPlay = false`, `team`. The save header (`CGameState::saveHeader`) then lists the colour as AI-only for the load lobby.
3. `PlayerState`: `players.try_emplace(player, &gs)` for a free colour. A revived colour keeps its object (clients and AI hold `const PlayerState *`) and is reset in place: `status = INGAME`, `daysWithoutCastle`, `resources`, `quests`, `visitedObjects`, `visitedObjectsGlobal`, `destroyedObjects`, `battleBonuses`, its own bonuses removed.
4. Team: leave the old `TeamState` if it changes (detach, erase from `players`; an emptied team is erased); join or create the new one (`attachTo(globalEffects)`, `fogOfWarMap` sized as in `initFogOfWar`, all hidden; `map->obelisksVisited[team] = 0`); `PlayerState::attachTo(team)`.
5. Difficulty: the per-player body of `CGameState::initDifficulty` (lambda `setDifficulty`) becomes `CGameState::initPlayerDifficulty(PlayerState &, const JsonNode & config)`; start of game and this pack call it. Clients read the same `config/difficulty.json`, so the result matches.

## Server steps

`CGameHandler::addPlayer` (validation as in the Lua section, then):

1. `sendAndApply(PlayerJoinsGame)`.
2. `gameServer().addAiPlayer(player, settings)`: new `IGameServer` method; `CVCMIServer` writes `si->playerInfos[player]`, so `LobbyInfo::getAllClientPlayers(hostClientId)` includes the colour and `hasPlayerAt` accepts the host's AI requests. `GameHandlerTestServer` gets a stub.
3. `turnTimerHandler->onGameplayStart(player)`; `heroPool->onNewWeek(player)` fills the two tavern slots.
4. `TurnOrderProcessor::addPlayerForNextDay(player)` inserts into `actedPlayers`: the first turn is the next day, whatever hook added the player. During `onDayStart` this is still the coming day: `doStartNewDay` swaps `actedPlayers` into `awaitingPlayers` after `onNewTurn`. Before the first turn (`onGameStart`) it uses `addPlayer` (awaiting) instead.
5. Town: `setOwner(town, player)`; for towns it takes the capture path of [towns.md](towns.md) (`CGTownInstance::onTownCaptured`: capitols, OWNER pack, fog over the town's sight radius).
6. Hero: `HeroPoolProcessor::recruitFree(player, town, TavernHeroSlot::NATIVE)`, the tail of `hireHero` (`HeroRecruited`, refill the slot, fog) without gold, tavern checks and the town visit. Empty pool: no hero, warning in the log.

The colour holds no town or hero between steps 1 and 5. Steps 1-4 send no pack that runs `checkVictoryLossConditions`; the first check is in `setOwner`, after the town has changed hands. Map-specific victory conditions are checked for the newcomer there too: a town named in a "capture town" condition can win the game for the new AI.

Elimination use: `onPlayerEliminated` runs before `checkVictoryLossConditions` for the others (`hooks.md`), so `addPlayer` there keeps a standard-victory game going.

## Client steps

`ApplyClientNetPackVisitor::visitPlayerJoinsGame` (after the game state apply):

1. `GAME->server().si->playerInfos[player] = settings`: the client's `LobbyInfo` copy, which `getAllClientPlayers` reads.
2. If `getAllClientPlayers(logicConnection->connectionID)` contains the colour (only the host for AI colours) and `!cl.observerMode` (replays apply packs without acting): `CClient::installAiForPlayer(color)`, extracted from the AI branch of `initPlayerInterfaces`: create `playerEnvironments[color]` if missing (as `installObserverInterface` does), `installNewPlayerInterface(AIFactory::createAdventureAI(aiNameForPlayer(...)), color)`. `toggleAiSolo` already installs AI interfaces mid-game this way.
3. A revived colour already has an `AIGateway` that stopped in `gameOver`; installing replaces it. Its destructor runs `AIGateway::finish`, which waits for its async tasks on the network thread: must be checked for a deadlock (an eliminated AI should have none pending).

Other clients only apply the pack; their UIs read the colour from game state.

## Multiplayer

- AI colours are hosted by the host client (`LobbyInfo::getAllClientPlayers`: `isClientHost && isControlledByAI`); the new colour follows the same rule.
- Host disconnect: `CVCMIServer::clientDisconnected` shuts the server down for everyone, as for the AI colours from game start. Nothing new to handle.
- Simturns: the colour enters `computeContactStatus` at the next day; `hasBothPlayersAtSameConnection` treats it as one more host AI.

## Saves and load

- No new serialized field, no `ESerializationVersion`: `PlayerState`, `TeamState`, `CMapHeader::players`, `StartInfo::playerInfos`, `TurnOrderProcessor` sets and `TavernHeroesPool` are serialized already.
- A save holds the new pack in `CGameState::replayLog`, so builds without the pack cannot load it: the usual rule for saves with a mod.
- Load: `CMapInfo::saveInit` reads the header `StartInfo` with the colour; `CVCMIServer::updateStartInfoOnMapChange` maps it to `PLAYER_AI` (`compOnly`, so the load lobby offers it to nobody); `CGameState::updateOnLoad` and `CClient::initPlayerInterfaces` treat it as any AI colour; `buildGlobalTeamPlayerTree` rebuilds the bonus tree.

## Determinism

Validation, team choice, hero pick and town transfer run on the server; clients receive `PlayerJoinsGame`, `SetAvailableHero`, `SetObjectProperty`, `HeroRecruited`, `FoWChange`. The only client-side computation is `initPlayerDifficulty` from shared config.

## Fixes on the way

- `AdventureServerProxy::setOwner` with a `TownInstance`/`HeroInstance` argument fails to marshal today; towns.md fixes the binding.
- `AdventureServerProxy::setOwner` to a colour without a `PlayerState` reaches `GameStatePackVisitor` `ObjProperty::OWNER`, where `getPlayerState` throws after the pack went to clients. Reject owners that are not `NEUTRAL` and not `INGAME` in the binding. Separate PR.

## Tests

- `GameStatePackVisitor`: free colour and revived colour (state reset, team moves, fog size, emptied team erased).
- Server (`GameHandlerTestServer`): rejections; turn order next day; hero and town owned.
- Headless runtime: a mod that adds a colour on day 3 on a 2-player map and revives an eliminated AI; save and load in between; check `vcmi.log` for rejected AI requests ("wrongIdentified").

## Implementation notes (step 9, commits 12b9dd293..63cd39002)

- Replacing a revived colour's AI deadlocked: `~AIGateway` → `finish()` on the network thread waited for the old turn task, which waited for a reply only the network thread could deliver. Replaced interfaces are kept until the game ends (`CClient::replacedInterfaces`), and Nullkiller2 gets `AIGateway::ownGameOver` so the old gateway stops instead of spamming `EndTurn`.
- Replays: `PlayerJoinsGame` is classified INTERACTIVE in `ReplayPackFilter` instead of an `observerMode` check.
- First turn: next day; when added from `onGameStart`, `onDayStart` or `onWeekStart`, the day that is starting.
- `faction` is a JSON key string, as in `createTown`.
- The free hero does not visit the town on arrival, so it learns guild spells only on its next visit.
- Nullkiller2's day-1 map-reveal cheat is not applied to late players (decided: leave).
- `resetForRejoin` also clears control history, the scenario event journal and cheat flags.
- `setOwner` owner checks landed in step 7.

- With all 8 colours taken in the lobby list, joiners got EmptyAI; fixed in c177590e3 (regular AI for joiners).
- Fixed in aeb79fd82: releasing the loser's heroes, or a hook's own object changes before `addPlayer`, re-ran victory checks for everyone, and an idle remaining player won before the new player existed. `CGameHandler::releasingEliminatedPlayer` suppresses those checks until the hooks have run; the check after the hooks covers every remaining player.
