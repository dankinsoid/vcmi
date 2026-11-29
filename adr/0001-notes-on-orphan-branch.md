# 0001. Keep design notes on an orphan branch

Status: Accepted
Date: 2026-11-29

## Context

ADRs and research notes need version history and a remote backup. Upstream has no place for personal design notes, and anything committed on a code branch ends up in its pull request diff.

## Decision

Notes live on the orphan branch `notes` of the fork, checked out as the worktree `.notes/`. `.notes/` and the root `CLAUDE.md` symlink are excluded through `.git/info/exclude`.

## Consequences

- Code branches stay clean; no cherry-picking notes out of pull requests.
- The fork is public, so the notes are public too. Anything private goes to a separate private repository.
- A fresh clone needs the two wiring commands from `README.md`.
