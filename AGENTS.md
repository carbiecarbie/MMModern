# MMModern - Agent Instructions

MMModern is an open-source reimplementation of the engine used by
Might and Magic IV: Clouds of Xeen and
Might and Magic V: Darkside of Xeen / World of Xeen.

**The goal is a faithful reimplementation**: the game must behave, look and
feel like the original - rules, formulas, timing, input, interface, text and
presentation - using the original resources and the pinned ScummVM reference
as the authority. Within that goal, judge every task by whether more of the
original game becomes continuously playable, or whether the next piece of
content becomes cheaper to add.

Deviations from the original are allowed only when the maintainer explicitly
approves them, and must be documented where they live. Quality-of-life options
are allowed only as opt-in additions that leave faithful behavior as the
default; the maintainer starts each one as its own milestone, and it is
recorded as an approved deviation.

## Specialized instruction files

Read the applicable instructions before starting the work below.

| File | Read it before |
| --- | --- |
| `docs/AGENTS.md` | Creating or editing `README.md`, any `AGENTS.md` or anything under `docs/`: milestone plans, milestone closure, project status, history, roadmap |
| `tools/AGENTS.md` | Running or delegating the complete CTest suite, rerunning its failed tests, or acting as its test runner |
| `docs/playtests.md` | Preparing a maintainer play-test: its folder of saves, its launchers and its guide |

## Source of truth

- Repository: https://github.com/carbiecarbie/MMModern
- Check Git state, working files, code and tests before changing interfaces or
  relying on documentation. Without local access, use a verified commit SHA
  and report if you cannot obtain it.
- Follow `docs/roadmap.md` for direction and the active milestone plan for scope.
  Older plans are background. Ignore `docs/archive/` unless explicitly requested.
- At start or resumption, check the private `docs/handoff.md`, if present,
  against the working tree. Keep it out of Git. Follow `docs/AGENTS.md` to
  replace outdated state with a current snapshot instead of appending a diary.

## Development principles

- **Fidelity first.** Observable behavior of the original DOS game takes
  precedence; evidence from normal DOSBox play or from the original program
  (below) overrides the reference. When a plan, prompt or code is unclear about
  a behavior and the pinned ScummVM reference shows what the original does,
  reproduce it without asking. Ask the maintainer when the original itself is
  ambiguous, when the evidence is contradictory or cannot be reliably verified
  (except the condition-counter cases below), or when reproducing it would
  leave the milestone scope. Never invent behavior the original does not have,
  including to get past uncertainty.
- **Original program evidence.** Read-only static analysis of the original
  CD program (`WORLD/XEEN.DAT`, for example through REA/Ghidra) counts as DOS
  evidence when it is calibrated against a known behavior, cites file offsets
  and reaches high confidence. Work copies and analysis projects stay outside
  the repository; never copy decompiled code, assembly or original bytes into
  it, except bytes that only validate the installed program (`XeenDosText`).
  Record each settled rule in `docs/original-quirks.md`.
- **Condition counter edge cases follow ScummVM** when neither normal DOSBox
  play nor program analysis settles them (values unreachable in ordinary play):
  follow the pinned reference without asking and mark the site "follows
  ScummVM; not confirmed in DOS". Any other unverifiable case goes to the
  maintainer.
- **Playable by default.** Load whole original maps, actors and events from the
  original resources. When play reaches something not yet implemented (an Event
  opcode, monster ability, service, spell or item effect), show a clear
  "not supported yet" notice and keep the game running when that is safe.
  Do not certify content cell by cell or gate areas behind per-route manifests.
- **Implement mechanics generically.** Follow the original semantics and
  implement each mechanic once, for every place the original game uses it,
  instead of for one selected address or witness.
- **Reuse existing owners.** Keep the party/roster, world/actor, combat, Event,
  Service and Flow owners; add an owner or coordinator only for a stated reason.
- **Faithful UI.** Use the original interface (buttons, portraits, dialogs) by
  mouse and keyboard; project-specific menus only as a temporary stopgap.
- Never modify or include original commercial Might and Magic game data.

## Save compatibility

**Every 1.x version opens the saves of 0.16.0 and later 0.x releases (format 26)
and of every earlier 1.x version**, with the same game data (approved by the
maintainer, 2026-12-26). Formats before 26, DOS and ScummVM saves stay outside
it: refuse them with a clear message and add no reader for them.
- The envelope version `kJourneyVersion` and the Journey
  `kJourneySchema`/`kJourneyContent` pair (`src/formats/xeen/XeenSaveFormat.h`)
  name the format being written. Today it is also the only one read.
- Display, sound device, controller and interface preferences belong in the
  settings files. Change the save only for something the game must remember.
- When a save's layout or meaning changes, the plan says so and the envelope
  version is incremented; schema and content change only when the plan requires
  it, and never otherwise. A plan that retains the format is amended first.
- The change that adds a format keeps a reader for each supported older one. It
  converts to the current snapshot and gives each new value a default that
  leaves an older game as it was. Loading leaves the file as it is, and the
  first save over it keeps a copy of the original.
- A new or stricter rule must not refuse a save that an earlier supported
  version wrote, even when the format does not change.
- `xeen_save_collection` and `xeen_save_collection_original` open the
  [frozen saves](docs/development.md#save-collection). Never rewrite, replace or
  remove one to make a test pass. A new format adds its own.
- Restoring must be exact: no replayed events, rewards, time or RNG. A generic
  save/load round-trip test covers this.

## Milestone workflow

The maintainer starts each milestone explicitly. Roadmap approval does not
authorize implementation. State the tier in the plan per `docs/AGENTS.md`.
- **Tier A - core** (save format, RNG, timing/scheduling,
  ownership/architecture, ScummVM integration): the plan gets an independent
  review before implementation.
- **Tier B - content, UI, services** (areas, Events, monsters, items, spells,
  services, UI, presentation): the plan needs no review.

**Review.** Every change to game code, in a milestone or not, gets one
independent review before it is pushed. Documentation, text and trivial
adjustments do not. These reviews need no separate authorization.
- Astra (`gpt-6.3-astra`, effort `high`, read-only) reviews. If you are Codex or
  Astra cannot run, use a fresh agent without this conversation. Give it the goal,
  the diff and the project rules, not your opinion.
- Confirm each finding, fix the real ones and rerun the affected tests. Ask for a
  second review only after a large fix. If no review can run, do not push.
- The coordinating agent asks for it; delegated agents and reviewers do not.

Read `docs/project-status.md`, the plan and the relevant code and tests.
Planning and implementation may share a Tier B task. Stop and report any
scope mismatch. Cover changed rules with unit tests and real gameplay with
a few original-data end-to-end tests. Do not add a separate process-continuation
witness per feature.

Both complete suites below pass at the end of the milestone. The maintainer then
play-tests and accepts the result. Only then record acceptance in the plan's status
line as specified in `docs/AGENTS.md`.

**Play-tests.** Maintainer play-time is the scarcest resource; spend it only
where nothing cheaper settles a change, without lowering the evidence bar.
- Settle each change first with original-data tests, DOSBox captures,
  calibrated program analysis, the pinned reference, and frames or audio the
  agent renders and inspects itself. Play-test only the rest (audible or
  visible equivalence without a capture, input feel, real devices, a case only
  DOSBox play resolves), saying why for each item.
- Hold one session per milestone, after its last part, Tier A included; an
  earlier one only when a later part depends on its result, as the plan says.
  With nothing unsettled it is a short check of the main result. Re-tests
  after fixes cover only the failed items.
- Prepare the session as `docs/playtests.md` describes: a folder of preset
  saves with one double-click launcher per item, and a `Guia.md` written before
  you ask for the test. Each item says **what to watch** and **why we are testing it**.

**Maintenance tasks.** Small defects, flaky tests and documentation fixes
need only a scoped request. Run targeted checks for code or test fixes
and the checks below.
If the issue grows or recurs, stop and propose a milestone.

## Building and testing

- A change to the game, including build files that affect it, passes the complete
  Windows suite before it is pushed. The complete Linux suite runs at the end of
  each milestone, before a release, and for Linux-specific changes to the game.
  A change only to tests, test tools or CI runs the affected tests and
  `ctest -L fast`. `tools/AGENTS.md` has the procedure.
- Before calling a change to game behavior done, check it in the real game with
  the `verify` skill (`.claude/skills/verify/SKILL.md`).
- Develop, test and play on native Windows with MSYS2 UCRT64, Ninja and
  `build-rel`. Use RelWithDebInfo with `-O2 -g` and assertions. The
  game retains debug information; `MMODERN_TEST_DEBUG_INFO=ON` also keeps it
  for tools and tests. Linux checks use Ubuntu under WSL 2 and
  `build-linux-rel`; Steam Deck distribution uses the pinned Ubuntu AppImage
  build. See [Windows](docs/dependencies.md#mmmodern-configuration-and-validation)
  and [WSL](docs/dependencies.md#linux-build-under-wsl-build-linux-rel).
- Build affected targets with `cmake --build build-rel --target <name>`,
  run affected tests, then `ctest --test-dir build-rel -L fast -j 8`.
  Preserve `RUN_SERIAL`, `RESOURCE_LOCK` and timeouts. Keep helpers used by
  one test file in that file. Use a Debug build only for debugging.
- The GitHub Actions run never replaces the complete local suite; a red run
  on `main` is a defect, fixed as a maintenance task.
- Register a test that needs original data, DOSBox captures, MT-32 ROMs or CD
  audio through `mmodern_data_test()`, and its named property calls through
  `mmodern_test_properties()`, or the run fails without that material.
- For documentation-only changes, including agent instructions and handoffs,
  review the diff, verify links and run `git diff --check`. Skip builds and
  test suites. If code, tests, build scripts or CI also change, follow the
  usual validation rules for those changes.

## Documentation

Do not create additional workflow or work-in-progress documents (progress
reports, temporary workflow notes, redundant plans or duplicated
instructions) beyond the specialized instruction files and the local handoff.

**Original quirks.** When a task deliberately keeps an oddity of the original
or of the pinned reference (an original bug kept on purpose, a case following
the reference because DOS cannot be checked, or a reference behavior not
followed), record it with evidence and location in `docs/original-quirks.md` in
the same change, even outside milestone scope. Entries where MMModern differs
from ScummVM, and approved deviations, also get an anchor, a `**ScummVM:**`
tag and an item in `docs/scummvm-differences.md`.

## Git

- `main` is the stable branch. Prefer focused commits with clear messages.
- Never force-push or rewrite history. Do not commit build directories or
  original data.
- Commit and push requested work, to `main` too, once its required checks and
  review pass; no separate authorization is needed. If one fails or cannot run,
  do not push: report it. A delegated agent commits or pushes only when its
  request says so.
- Starting or accepting a milestone, tags and releases need the maintainer's
  explicit word.
- When two agents work at the same time, give each its own `git worktree` and
  build directory; at most one agent writes to a given checkout. The one
  exception is the complete suite, which runs in the main agent's checkout
  (`tools/AGENTS.md`).
- After a push, report branch, `git rev-parse HEAD`,
  `git rev-parse origin/main` and `git status --short`. If the tree is dirty or
  diverged before new work, stop and report it; do not repair it silently.

## Efficiency

Prioritize correctness, then credit use, then speed. Keep design and edits
with the lead. Delegate independent analysis when it saves work. Use parallel
work only when it materially improves correctness. Suspend it during full
suites as required by `tools/AGENTS.md`. Preserve evidence for verification.
Revisit settled findings when new evidence warrants it.

## Dependencies

`docs/dependencies.md` is authoritative for the pinned ScummVM revision and
configuration. Never copy the ScummVM source tree into this repository.
MMModern links selected ScummVM portions and is GPL-3.0-or-later.

## Project language

English is canonical for identifiers, comments, diagnostics, command-line
output, tests, documentation and commit messages. Original game text stays
resource-driven. Translate existing non-English development strings when
touching that code.
