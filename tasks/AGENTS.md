# Task tracker protocol

One file per task, directly in the tracker dir. Epic files in `epics/`. Status lives in frontmatter; files never move or get renamed.

## Storage modes

Configured in the user's global `~/.claude/tasks-config.json`, keyed by repo identity (origin `owner/repo`), not by path; the effective config for this repo is appended at the bottom of this file.

- **Tracked** (`commit: true`, default): tasks live in the repo, every status/log change is committed. Active tasks are current only on their worker's branch — read them via `git show <branch>:<path>`.
- **Untracked** (`commit: false`): tasks live in a gitignored or out-of-repo dir shared by all worktrees; resolve it against the main-worktree root, never the current worktree. No commits — edits are visible instantly.

With `jira` configured, epics are Jira issues: epic key = issue key, `jira: <issue-url>` in epic frontmatter. Status stays local; nothing is pushed to Jira automatically.

## Epic file: `epics/<slug>.md`

The single source of the epic's state. Owned by its orchestrator dialog; workers read it, never write it.

```markdown
---
dose: standard      # light | standard | research — chosen with the user at creation
mode:               # optional: supervised
jira:               # with jira configured
---

## Goal
What done looks like; scope and non-goals.

## Checklist
- [x] Done item
- [~] Partly done — names what is left
- [ ] Open item — T-042 when a worker owns it

## Decisions
- 2026-08-22 Chose X over Y: <why>. Rejected Z: <why not>.

## Open questions          <!-- standard, research -->
- Q — decided 2026-08-23: <answer>

## Deferred                <!-- standard, research -->
- Known simplification. Trigger: <what makes it worth doing>.

## External requirements   <!-- when the work depends on another team or system -->
- R-1 <need> — proposed | agreed | implemented

## Design                  <!-- research -->
docs/design/<slug>/ in the repo
```

**Doses** — how much of the template the epic carries:
- `light` — Goal, Checklist, Decisions. Clear, bounded work.
- `standard` — adds Open questions and Deferred. Most product work.
- `research` — adds a design of record in the repo: `docs/design/<slug>/index.md` (one line per section → file), one file per section, `rejected.md` (`Idea | Why not`). Headings are citation anchors — code, commits and the epic cite them, so they are never renamed or renumbered. For work where *what* to build is itself uncertain.

**`mode: supervised`** — every decision, even a small one, is proposed to the user with options and a recommendation, and waits for approval. Delegated agents and workers return forks as questions instead of deciding.

## Task file: `T-NNN-<slug>.md`

Only for work handed to a separate session (`/take`). Agents the orchestrator delegates to inside its own session get a cold-start brief instead; their results go straight into the epic's checklist.

```markdown
---
id: T-042
epic: <epic-slug>   # optional, matches epics/<epic-slug>.md
status: queued      # queued | active | done | blocked
branch:             # filled on take
session:            # filled on take: agent + date, e.g. "claude 2026-08-22"
---

Goal, acceptance criteria, and every input the worker can't rediscover on its
own: file paths, constraints, decisions already made. A task file must be
sufficient without reading any dialog history.

## Log
- 2026-08-22 <dated append-only entries>
```

## Rules

- **Claim before work.** Set `status: active` + `session`, *then* branch off. In tracked mode commit the claim on the branch the queue lives on — an uncommitted claim is invisible to parallel sessions. In untracked mode the edit itself is the claim.
- A worker edits only its own task file. Epic files are owned by the epic's orchestrator dialog: workers read them for context, never write.
- The worker appends a `## Log` entry at every meaningful step — decision, direction change, blocker, result — not only at the end. The log is the only channel the orchestrator reads: undocumented work is invisible work.
- `done` means acceptance criteria verifiably met. Anything less is `blocked` with a log entry explaining what's missing.
- **State lives in one place**: the epic's checklist. Task logs record how, not status copies; the orchestrator folds results into the checklist.
- **Nothing open without a reason**: every `[~]` names what is left, every deferred item names its trigger.
- **Decisions that outlive the epic** — architecture, conventions, anything a future change must respect — become ADRs in the repo (`docs/adr/NNNN-<slug>.md`: decision, why, consequences in a few lines; a changed decision gets a new ADR that supersedes the old one). The epic's Decisions links them. Epic-local choices stay in the epic.
- **Docs move with code**: a commit that changes behaviour updates the ADRs and design files it affects in the same commit.
- Distilled state only — never paste dialog transcripts, benchmark dumps or status logs into epic or design files.

## Effective config for this repo

- Key: `dankinsoid/vcmi`; `dir: .notes/tasks`; `commit: true`.
- The tracker lives on the orphan branch `notes` (worktree `.notes/`), never on code branches. Commit task and epic changes there.
- Repo-specific paths: ADRs are `.notes/adr/NNNN-<slug>.md`, design of record is `.notes/design/<slug>/`, not `docs/` — `docs/` belongs to upstream.
