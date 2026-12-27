# Complete CTest suite protocol

Read this before running or delegating the complete CTest suite, before
rerunning its failed tests, and when acting as its test runner. The root
`AGENTS.md` still applies.

## When

- **Windows** (native UCRT64, `build-rel`): the complete original-data suite passes
  on the final build before a change to the game is pushed. The game includes
  production code and build files that affect it.
- **Linux** (Ubuntu under WSL 2, `build-linux-rel`): the complete suite runs at the
  end of each milestone, before a release, and before pushing a Linux-specific change
  to the game. Until then say that Linux is pending; that does not block other pushes.
- **Tests, test tools and CI only:** run the affected tests and `ctest -L fast` on the
  platform they concern, no complete suite.
- When both suites are due, run them **sequentially**. Real-clock tests require
  machine isolation even across boots, VMs and WSL.
- Use the [Windows procedure](../docs/dependencies.md#validating-the-same-snapshot-on-windows)
  and the [WSL setup](../docs/dependencies.md#linux-build-under-wsl-build-linux-rel).
  A [native Fedora](../docs/dependencies.md#native-fedora-development) host can
  replace WSL for the Linux suite.
  Use original data, CD audio, captures, ROMs and the Russian translation
  where installed. One full run covers both languages. Debug builds are for
  diagnosis. A long run merits checking for a hang or competing work.
- Do not run redundant complete suites. Run it again only when a later
  production-code change invalidates the previous result, or failures require
  it (see Failures and reruns).
- The GitHub Actions run ([continuous integration](../docs/dependencies.md#continuous-integration))
  builds from a clean machine and runs only the tests that need no original
  data; it never replaces the complete local suite. A red run on `main` is a
  defect, handled as a maintenance task like any other; a red run on a work
  branch is a defect of that branch.
- Batch fixes: collect the review and play-test fixes of one round and run one
  complete suite for the whole batch, not one per fix. Each fix still gets its
  affected tests and `ctest -L fast` while iterating; the batch is pushed only
  after its suite passes.

## How it runs

- Use a durable background command with completion notification, or a
  lightweight runner that remains alive until exit. A supported equivalent is
  suitable when it preserves the validated environment, isolation and exit
  evidence. A specific provider or model is optional.
- Run as a normal user. On Linux, WSL included, use
  `bash tools/run-full-ctest.sh --build-dir build-linux-rel`. The runner
  checks the CMake source, rebuilds, and checks identity before the build,
  after it and after CTest. Keep its `build.log`, `full.log` and `summary.txt`.
  The default is half of `nproc`, bounded to 1..8. Use `-j 1..256` for an
  explicit setting. Retain the conservative default until benchmarked.
- Both platforms test the same commit or content; the runners check their own
  source, cache and executable. For a release on independent machines, also compare
  HEAD, full binary diff SHA-256 (including relevant untracked files) and
  working-byte SHA-256. After importing a snapshot, use a fresh build directory:
  preserved source mtimes can otherwise hide changes from Ninja. Use
  `tools/validate-windows-suite.ps1 -BuildDir build-rel` for Windows evidence.
  Only the disposable WSL clone uses `--sync-from` or `--sync-only`.
- The Windows suite runs `tools/run-full-ctest.ps1 -BuildDir <build>` using the local
  machine preference. Job-count precedence is explicit `-Jobs 1..256`, then
  `%LOCALAPPDATA%\MMModern\ctest-jobs.json` when its `computerName` matches
  this computer, then half the logical processors (at least 1, at most 8).
  Omitted `-Jobs` or `-Jobs 0` selects the local preference or fallback.
  The maintainer's `GCC` workstation is set to 12 jobs (measured and
  approved 2026-10-30). This local file applies across checkouts and is not
  distributed with the repository. Other machines keep
  the conservative fallback until measured; see the
  [configuration example](../docs/dependencies.md#optimized-test-build-build-rel).
  Use `-Jobs` for an explicit machine setting, reproductions or authorized
  benchmarks. CMake runs the real-clock and native-window tests
  alone (`RUN_SERIAL`), locks the tests that share a fixed path, and gives every
  test a generous hang-guard timeout (1800 s process, 300 s fast) that no
  machine load can break; a timeout is therefore a hang, never load.
- Run the suite with normal native-user access. Where a sandbox restricts it,
  request escalation once for the validation phase. The
  script refuses to start when `TEMP` points into an app sandbox and puts the
  configured compiler's directory on `PATH` itself. A sandboxed run is
  invalid, not a test result: process tests fail with Windows
  error 5 (save directory, save publication, junction creation), temporary
  paths point into `AppData\Local\Packages\sandbox.{...}\AC\Temp`, and
  `xeen_item_catalog_generation` hangs to its 300 s timeout. Do not diagnose or
  change code for such failures; rerun the complete suite unsandboxed.
- It runs on the current checkout and build directory, including uncommitted
  changes. This is an exception to the separate-worktree rule. While tests
  run, the main agent does not modify either, and launches no other subagents,
  unrelated reviews or parallel work unless the maintainer authorizes it.
- Wait for completion without short polls. A delegated runner returns the
  command, exit code, duration, counts, failures or skips and evidence paths.
  It leaves diagnosis, edits and reruns to the coordinating agent. Read the
  final `summary.txt` and inspect the full log when required.

## Failures and reruns

- If the complete suite fails only because of stale test expectations, the
  main agent investigates and fixes the tests (test code only). It then
  reruns just the failed tests
  (`ctest --test-dir <build> --rerun-failed --output-on-failure`) using the
  same execution safeguards, and runs `ctest -L fast` instead of another
  complete run.
- Any production-code change requires another complete run.
- A passing process test deletes its working directory; a failing one keeps
  it for diagnosis, under the build directory or `%TEMP%` and named after the
  test (for example `mmodern-m38-process-*` or `m42-process-*`).

## When the runner is unavailable

When the preferred executor is unavailable, use an equivalent that can run
the prescribed script to completion. If the environment, isolation or
completion evidence cannot be secured, report full-suite validation pending.
A passing complete Windows suite remains required before pushing a change to the
game.

## Evidence

Record one line per suite: the platform, the commit (or its base plus "pending
changes") and the result, naming failures and skips. Only a published release keeps
the full record for each host: checkout and build, command and executor, counts,
evidence paths, HEAD and both portable hashes.

## M44 digest audits

Use `m44-digest-audit.ps1` before and after a change that could alter the M44
hashes. Requires Windows, Python 3 and UCRT64 `objdump` on PATH (or `-Python`
and `-Objdump`). First build the helpers with the **old source still present**:

```powershell
cmake --build build-rel --target mmodern_save_dump mmodern_m44_baseline_witness mmodern_m43_cli_witness mmodern_m44_baseline_restart
$game = $env:MMODERN_XEEN_DATA_DIR
$preserved = Join-Path $env:MMODERN_AUDIT_ROOT 'baseline' # new directory outside the repository
./tools/m44-digest-audit.ps1 -Step Preserve -BuildDir build-rel -PreservedDir $preserved -GameDir $game
# After changing/rebuilding the same four targets:
./tools/m44-digest-audit.ps1 -Step Compare -BuildDir build-rel -PreservedDir $preserved -GameDir $game -OutputDir build-rel/digest-comparison
```

Both destinations must be new directories; failed runs retain their evidence.
Preserve copies the four executables and recursively resolved non-system DLLs,
records their hashes and source Git state, and verifies every recorded header
hash; a scenario whose digest still awaits approval is generated but not verified.
Windows system DLLs remain OS-provided. Compare verifies the preserved binaries,
reruns the scenarios the preserved build knows with the original seeds/inputs
(a newer scenario is reported with its candidate digest, not compared), compares full traces
and every checkpoint, and checks native final reload/re-save equality. Each
build's `mmodern_save_dump` uses its own reader, checks CRC and canonical
re-encoding, and dumps all snapshot fields. Maintain its stable field paths and
visitor when persisted fields change; no legacy reader belongs in the new build.
It also writes a per-map view (`maps[side:number]...`, marked by
`view.perMap`) keyed by map identity and record, independent of the save
layout; the audit compares it only when both builds write it. The roundtrip
scenario also resumes from checkpoints A and B in `resume-A/` and `resume-B/`
(outside the checkpoint glob) and requires both finals to equal the
uninterrupted one.

`digest-audit.json` (report schema 1) and `summary.txt` contain results and
candidate hashes. Byte ranges are zero-based, half-open sequence alignments;
repeated bytes can have ambiguous alignments, so ranges are evidence rather than
an automatic explanation of format changes. Common decoded fields are compared;
added/removed fields and checkpoints are reported separately. Exit 0 means the
baseline was verified or Compare found zero differences; 2 means differences
need review; 1 means the audit failed. Digests are never edited. Approval of a
replacement remains the maintainer's decision. Evidence contains original-data
save bytes: keep it local and never commit it. Test the comparison helpers with
`python -B -m unittest discover -s tools -p test_m44_digest_audit.py`; the C++ dump
self-test is also part of `ctest -L fast`.

The preservation backend currently resolves PE imports and launches the
preserved readers with an isolated Windows DLL search path. An ELF backend
requires capturing the interpreter, recursive DT_NEEDED resolution with
RPATH/RUNPATH and SONAME links, and verifying which libraries each preserved
reader actually loads after relocation. Test it with two builds and changed
libraries, all traces, checkpoints and native re-saves before accepting a
Linux preservation result. The [M113 exchange](../docs/dependencies.md#offline-m113-save-audit)
checks current save equivalence independently.
