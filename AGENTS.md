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

This file holds the rules for every task. Not every agent loads the files
below automatically, so read each one whose trigger applies before acting.
The root `CLAUDE.md` imports this file for Claude Code.

| File | Read it before |
| --- | --- |
| `docs/AGENTS.md` | Creating or editing `README.md`, any `AGENTS.md` or anything under `docs/`: milestone plans, milestone closure, project status, history, roadmap |
| `tools/AGENTS.md` | Running or delegating the complete CTest suite, rerunning its failed tests, or acting as its test runner |
| `docs/playtests.md` | Preparing a maintainer play-test: its folder of saves, its launchers and its guide |

## Source of truth

- Repository: https://github.com/carbiecarbie/MMModern
- Actual Git state, the working tree and current code/tests establish implemented
  behavior. Inspect them before changing interfaces or relying on prose.
- `docs/roadmap.md` sets direction; the active milestone plan sets scope. Older
  plans and history are background, not current authority. Ignore
  `docs/archive/` unless the maintainer explicitly asks for it.
- Agents without local access must use a verified commit SHA as their baseline
  and report when it cannot be retrieved; do not invent local state.
- At session start or resumption, read `docs/handoff.md` if present and check
  it against the working tree. This file is private to the checkout. Keep it
  out of Git and update it as described in `docs/AGENTS.md`.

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

## Save compatibility (0.x policy)

Throughout the 0.x releases there is **one current save format** (approved by
the maintainer, 2026-10-14; revisit compatibility at 1.0). The README and each
release's notes state this.
- Saves from older builds or releases may be rejected with a clear message; do
  not keep legacy readers, frozen per-milestone behavior or per-milestone
  content/contract numbers.
- The envelope version `kJourneyVersion` and the Journey
  `kJourneySchema`/`kJourneyContent` pair (`src/formats/xeen/XeenSaveFormat.h`)
  legitimately name the current format; older values are recognized only to
  reject them clearly.
- When a save's layout or meaning changes, the plan says so and the envelope
  version is incremented; schema and content change only when the plan requires
  it, and never otherwise. A plan that retains the format is amended first.
- Restoring must still be exact for the current format: no replayed events,
  rewards, time or RNG. A generic save/load round-trip test covers this.

## Milestone workflow

Each milestone is classified in its plan as Tier A or Tier B. Acceptance for
both is tests plus a maintainer play-test. Plan formats are in `docs/AGENTS.md`.
- **Tier A - core** (save format, RNG, timing/scheduling,
  ownership/architecture, ScummVM integration): an independent review of the
  plan and of the implementation is mandatory. These scheduled reviews are part
  of the workflow and need no separate authorization.
- **Tier B - content, UI, services** (areas, Events, monsters, items, spells,
  services, UI, presentation): no mandatory independent review. If a
  significant risk appears, ask the maintainer to authorize one.
- Any other, unplanned mid-task review needs the maintainer's authorization.

Steps:

1. Read `docs/project-status.md` and the milestone plan; inspect relevant code/tests.
2. Implement within the milestone scope. Planning and implementation may be
   one task for Tier B. If the scope proves wrong, stop and say so instead of
   silently widening or narrowing it.
3. Add or update tests for changed behavior: unit tests for rules, and a few
   original-data end-to-end tests where they prove real gameplay. Do not add a
   separate process-continuation witness per feature.
4. Build and run the complete CTest suite as `tools/AGENTS.md` requires. Do not
   declare completion with failing tests.
5. The maintainer plays the result and accepts it. Only after that acceptance,
   record it in the plan's status line (see `docs/AGENTS.md`).

Roadmap approval does not authorize implementation; the maintainer starts each
milestone explicitly.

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
  saves with one double-click launcher per item, and a short numbered guide
  that gives moves as coordinates.

**Maintenance tasks.** Small fixes (a defect, a flaky test, a doc correction)
may be done without a milestone plan: a scoped prompt, tests for a code or test
fix, the complete suites if production code, tests, CMake or the test tools
change (`tools/AGENTS.md`), and the mandatory independent review when the fix
touches Tier A areas. Documentation-only fixes use the documentation check
below. If a fix turns out to be larger or recurring, stop and propose a
milestone instead.

## Building and testing

- **Completion requirement.** A production-code change is never complete
  without a passing complete CTest suite, run through the test-runner protocol
  in `tools/AGENTS.md` (which also says when and on which builds).
- Develop, test and play on native Fedora KDE with Bash, GCC, Ninja and
  `build-linux-rel`. Use RelWithDebInfo with `-O2 -g` and assertions. The
  game retains debug information; `MMODERN_TEST_DEBUG_INFO=ON` also keeps it
  for tools and tests. Windows uses MSYS2 UCRT64 and `build-rel`; Steam Deck
  distribution uses the pinned Ubuntu AppImage build. See
  [dependencies](docs/dependencies.md#native-fedora-development).
- Build affected targets with `cmake --build build-linux-rel --target <name>`,
  run affected tests, then `ctest --test-dir build-linux-rel -L fast -j 8`.
  Preserve `RUN_SERIAL`, `RESOURCE_LOCK` and timeouts. Keep helpers used by
  one test file in that file. Use a Debug build only for debugging.
- The GitHub Actions run never replaces the complete local suite; a red run
  on `main` is a defect, fixed as a maintenance task.
- Register a test that needs original data, DOSBox captures, MT-32 ROMs or CD
  audio through `mmodern_data_test()`, and its named property calls through
  `mmodern_test_properties()`, or the run fails without that material.
- **Documentation-only changes** (no production code or tests changed): check
  the diff and links and run `git diff --check`; do not build or run CTest.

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
- Do not commit, push or tag without the maintainer's explicit authorization.
- When two agents work at the same time, give each its own `git worktree` and
  build directory; at most one agent writes to a given checkout. The one
  exception is the complete suite, which runs in the main agent's checkout
  (`tools/AGENTS.md`).
- After an authorized push, report branch, `git rev-parse HEAD`,
  `git rev-parse origin/main` and `git status --short`. If the tree is dirty or
  diverged before new work, stop and report it; do not repair it silently.

## Efficiency

Prioritize correctness, then credit use, then speed.
- Batch related reads and commands. Prefer completion notifications for long
  commands. Where unavailable, space status checks by expected runtime.
  Complete-suite execution follows `tools/AGENTS.md`.
- Inspect large outputs selectively. Retain required evidence in the project's
  designated locations and report the result with enough detail to verify it.
- Compact or hand off at a meaningful scope boundary when context pressure
  warrants it. Carry forward the plan, evidence and open work so the task
  continues to completion.
- When delegation saves work on disassembly sweeps, inventories, mutation runs
  or digest field explanations, give one lightweight subagent the context it
  needs and ask for a short summary. Choose a model suited to the task.
  The main agent keeps design decisions and code edits.
- When sandbox escalation is required, request it once per validation phase.
- Revisit settled ScummVM or original-data findings when new evidence warrants
  it. Cite the plan and report what the maintainer needs to decide or verify.
- Use other parallel work only when it materially improves correctness.
  Suspend it during complete suites as required by `tools/AGENTS.md`.

## Dependencies

`docs/dependencies.md` is authoritative for the pinned ScummVM revision and
configuration. Never copy the ScummVM source tree into this repository.
MMModern links selected ScummVM portions and is GPL-3.0-or-later.

## Project language

English is canonical for identifiers, comments, diagnostics, command-line
output, tests, documentation and commit messages. Original game text stays
resource-driven. Translate existing non-English development strings when
touching that code.
