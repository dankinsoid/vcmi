# VCMI fork notes

Personal design notes for work in `dankinsoid/vcmi`. Lives on the orphan branch `notes`, so it never mixes into code branches or upstream pull requests.

## Layout

- `adr/` - architecture decision records, `NNNN-kebab-title.md`
- `research/` - findings about the engine that decisions rely on
- `design/<slug>/` - design of record for research epics
- `tasks/` - task tracker: `epics/`, `T-NNN-*.md`, protocol in `tasks/AGENTS.md`
- `CLAUDE.md` - agent entry point, symlinked into the repo root

## Wiring

```sh
git worktree add .notes notes          # fresh clone: check out this branch
ln -s .notes/CLAUDE.md CLAUDE.md       # agent entry point
```

`.notes/` and `CLAUDE.md` are listed in `.git/info/exclude`, not in the tracked `.gitignore`.

## ADR format

```markdown
# NNNN. Title

Status: Proposed | Accepted | Superseded by NNNN
Date: YYYY-MM-DD

## Context
## Decision
## Consequences
```

## Upstream policy

`CONTRIBUTING.md` ("Use of AI") requires the contributor to open issues and pull requests and to write their descriptions and comments personally. Agents prepare code, tests and these notes only.
