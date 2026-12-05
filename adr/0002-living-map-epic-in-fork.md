# 0002. Living map first, built in the fork, decomposed later

Status: Accepted
Date: 2026-12-05

## Context

Two directions were considered: an endless game that keeps going after victory, and a living map that keeps changing (`research/concept-options.md`). Options 1 and 2 were prepared as test setups but not played (`research/endless-test-results.md`). The Lua adventure-map API belongs to IvanSavenko, who is actively extending `AdventureServer` (`research/upstream-alignment.md`).

## Decision

- Build the living map. The endless game is secondary.
- Build the whole feature on one fork branch first, then split it into upstream pull requests if the user decides to.
- Shape the engine changes as content APIs for mods (Lua script types, `AdventureServer` methods, JSON content), so that the later split follows upstream policy.

## Consequences

- The fork branch will diverge from `develop` for a while; rebase it on `upstream/develop` regularly to catch `AdventureServer` changes early.
- Commits should map to future PRs: one API per commit series, gameplay mod content kept separate from engine changes.
- Before any PR, the user discusses the API shape with IvanSavenko on the VCMI Discord.
