# Documentation rules

Read this before creating or editing `README.md`, any `AGENTS.md` or anything
under `docs/`, including milestone plans and milestone closure. The root `AGENTS.md` still
applies, including its documentation-only check and its ban on additional
workflow documents.

## Documents and their responsibilities

| Document | Responsibility | Target size |
| --- | --- | --- |
| `README.md` | Public introduction: what works, how to download and start the game, the main controls, how to build, and where to find the rest. It ships in the Windows zip, so its links to other documents and its pictures (`docs/images/`) are absolute GitHub links | Short |
| `docs/controls.md` | Every key, mouse action and controller button for players | Short |
| `docs/player-guide.md` | What players need beyond the README: Steam Deck setup, the Russian translation, display and sound options, saves and the user folder | Short |
| `docs/development.md` | Developer entry modes, game data sources, tests and developer test saves | Grows by preset |
| `docs/project-status.md` | What can be played and done now; architecture overview; known gaps | ~200-300 lines |
| `docs/project-history.md` | One short entry per completed milestone, with its closing commit | Short: a table row or a few lines each |
| `docs/roadmap.md` | Next milestones and longer-term direction | ~100-150 lines |
| `docs/milestone-N-plan.md` | That milestone's plan; condensed at closure | Closed: ~30-100 lines |
| `docs/original-quirks.md` | Original DOS oddities kept on purpose, unconfirmed cases following the reference, and reference behavior not reproduced; QoL candidates | Grows by entry |
| `docs/scummvm-differences.md` | Public list of where MMModern differs from ScummVM, one item per `**ScummVM:**`-tagged quirk entry, with the master revision checked | Grows by item, one or two lines each |
| `docs/rules/` | Consultable game rules, formulas, evidence and explicit unknowns; playable coverage remains in project status | Grows by topic |
| `docs/dependencies.md` | Toolchain, pinned ScummVM revision and configuration, build setup (authoritative) | - |
| `docs/coverage.md` | Generated original-data mechanic census and per-map readiness; regenerate with `mmodern_census` whenever support changes; checked by `xeen_coverage_original_guard` and the Vertigo/mainland calibration gate `xeen_coverage_calibration` | Generated |
| `docs/archive/` | Plans of milestones 6 and 15-72, kept as a historical record | Exempt |
| `AGENTS.md`, `docs/AGENTS.md`, `tools/AGENTS.md` | Agent instructions for every task, documentation and the complete test suite, respectively | Root under 240 lines |
| `CLAUDE.md` | Imports the root instructions for Claude Code | One line |
| `docs/playtests.md` | Agent instructions for preparing a maintainer play-test: folder, saves, launchers and guide | Short |

## Milestone plans

| | Tier A - core | Tier B - content, UI, services |
| --- | --- | --- |
| Plan | Short plan (~100-150 lines): goal, design decisions, risks, acceptance | Checklist: goal, tasks, acceptance criteria (~30-60 lines) |

Plan lengths are editorial targets. Keep the offsets, evidence, ownership
decisions and acceptance criteria needed to implement or verify the work.
Tier scope, reviews and acceptance are defined in the root `AGENTS.md`.

- Record the maintainer's formal acceptance in the plan's status line
  ("Status: completed and accepted", with the relevant commits).
  Never record acceptance before the maintainer has accepted the milestone.
- At closure, condense the plan to scope, key decisions and results. Git keeps
  everything else; a closed plan is not a transcript.

## Writing rules

- Use parameterized UCRT64 Bash or PowerShell examples for Windows development.
  Label WSL, native Linux and distribution procedures explicitly. Machine paths and
  private test evidence belong in the local handoff.

- In sessions authorized to write, create or refresh the local `docs/handoff.md`
  when another agent needs a decision, result or next step to continue. Update
  it before switching agents or ending the session. Keep a current snapshot of
  the checkout, branch, base revision, relevant local edits, validation (one line,
  as in `tools/AGENTS.md`) and pending work. Read-only findings belong in the conversation.
- Describe capabilities in player terms ("the Temple heals and resurrects"),
  not as lists of contract numbers or acceptance matrices.
- Update `project-status.md` only when a milestone closes, except for narrow
  factual corrections the maintainer explicitly authorizes. It is not a
  development diary.
- Do not record in-progress work, review transcripts, temporary review state or
  commit readiness in durable docs.
- Archived plans in `docs/archive/` are historical, not current rules or scope.
  Closed plans move there as `milestone-N-plan.md` once they no longer give
  context for the current arc; the maintainer decides when.
- `docs/original-quirks.md` is updated in the same change that keeps or
  rejects an original or reference oddity (see the root `AGENTS.md`); it is
  durable, not a work-in-progress list, and is not condensed at closure.
- `docs/rules/` is a reference, not authority over code or plans. A change that
  alters a game rule documented there, or settles one of its open questions,
  updates the affected chapter and its evidence label in the same change.
  Keep evidence labels honest: never upgrade "Reference only" or "Unknown"
  without DOS play or calibrated original program evidence.
