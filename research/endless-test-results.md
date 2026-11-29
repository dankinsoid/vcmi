# Options 1 and 2: test setups on VCMI 1.7.5

Prepared 2026-11-29 by @thread:thr_rn2px7b9q6 on the installed 1.7.5 release, without code changes. Not played yet.

## Setups

- `Maps/endless-test-sandbox-arrogance.h3m`: SoD Arrogance with standard victory off. The only victory condition is to accumulate 2^31-1 gold, which never fires because resources are capped at `PLAYER_RESOURCES_CAP` = 1e9.
- `Maps/endless-test-chain.vcmp`: 3 scenarios, 36x36 maps written by a custom generator, not the RMG. `heroKeeps` has all attributes; `keepCreatures` lists the 126 SoD creatures. Scenarios 2 and 3 start red with two `heroPlaceholder`s.

## Verified at runtime

All four maps load up to `Gamestate initialized!`. An AI-only game cannot run any further on 1.7.5:
- `--headless`: `CServerHandler::onConnectionEstablished` locks `ENGINE->interfaceMutex` while `ENGINE` is null.
- `--onlyAI`: `CClient::initPlayerEnvironments` turns on the spectator, and `CPlayerInterface::initializeHeroTownList` crashes on `getPlayerState(SPECTATOR)`.

Both crashes are unchecked against `develop`.

## Verified in code only (1.7.5)

- With no firing `VICTORY` event, only loss conditions are checked (`CGameState::checkForVictoryAndLoss`).
- The last remaining player keeps getting new days. `TurnOrderProcessor::doStartNewDay` ends the game only when no player is left.

## Campaign carry-over

- Carried: all heroes of the winner, with experience, skills, spells, artifacts and the listed creatures.
- Lost: towns, resources, mines, other troops.
- Heroes appear only on `heroPlaceholder`s; power placeholders are filled for human players only. Surplus heroes are dropped, together with their artifacts when `artifacts` is in `heroKeeps` (`CGameStateCampaign::transferMissingArtifacts` runs only when artifacts are not kept).
- `docs/modders/Campaign_Format.md` documents `playerColor` as a number, but `CampaignHandler` reads a string (`PlayerColor::decode`).
- `vcmieditor` 1.7.5 has no CLI random map generation; `develop` has `vcmieditor --generate`.
