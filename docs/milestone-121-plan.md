# Milestone 121 — Release validation

**Tier B. Status: proposed.** A visitor to the project page should be able
to install the 0.21.0 preview or upgrade from 0.20.1 and keep playing World
of Xeen CD. Retain [save v26, schema 9 and content 14](milestone-120-plan.md).
[Campaign coverage and release 1.0](roadmap.md#towards-10) remain separate.

## A. Review the documentation and project page on GitHub

- [ ] Give three independent agents the same public revision and one role
  each. Withhold conversation history, this plan, private notes, suggested
  fixes and other reviewers' findings. Collect their assessments separately.
  - A new visitor reads the [project page](https://github.com/carbiecarbie/MMModern)
    and [README](../README.md). What works, what must they own and where
    would they go next? Inspect the rendered page on wide and narrow screens
    for readability, About, badges, images, headings and reading order.
  - A player follows download, setup, upgrade, backup, recovery and
    [reporting](../.github/ISSUE_TEMPLATE/bug_report.yml) instructions on
    each platform. Compare the [guide](player-guide.md), [controls](controls.md)
    and release notes. Distinguish the latest release, preview and main.
  - A contributor reviews all active docs for gaps, conflicts and duplication.
    Check status, roadmap, rules, build and test instructions against code,
    dependencies, tests and distributed files.
- [ ] Rate each task as clear, confusing or blocked. Cite what the reader
  saw and understood, the impact, a fix and a way to verify it. Separate
  preferences from errors. Resolve disagreements against the relevant version.
- [ ] Fix verified problems before packaging. Keep the README short and
  preserve what readers understood. Put package choice and backup advice
  near the start. Explain automatic saves and recovery by version. Check
  links, anchors, images and shell examples. Keep review notes private.

## B. Prepare both packages

- [ ] Check the [Windows packager](../tools/package-release.ps1) before building.
  Resolve the build path from the checkout. Verify UCRT64 `strip`, MSYS2
  `ldd`, `pacman`, the installed package database and license files against
  the compiler and libraries used. Keep the tested build for packaging.
- [ ] Set [CMake](../CMakeLists.txt) to 0.21.0. Run both [complete suites](../tools/AGENTS.md)
  sequentially on matching sources. With approval, commit and push the
  candidate and require green [CI](../.github/workflows/ci.yml) at that SHA.
- [ ] Build the [Windows ZIP](dependencies.md#release-packaging) from the tested executable
  and run the manual [AppImage workflow](../.github/workflows/linux-appimage.yml)
  at that commit. Check version, source references, notices, licenses and
  dependencies. Exclude game data, ROMs, profiles, logs and build trees.
  Record filenames and SHA-256 hashes. Keep saves and evidence private.

## C. Test what players will download

- [ ] Follow the [README](../README.md#download-and-play) on clean profiles.
  Unpack the ZIP into an empty folder. Check the bundled README's image and
  license links. Start `MMModern.bat` without MSYS2 on PATH. On Fedora run
  the AppImage through FUSE and separately with `--appimage-extract-and-run`
  without library overrides.
- [ ] Try an invalid folder, then find or select the right one. Check the
  first picker, Play, remembered paths, diagnostics, saves and logs. Try
  reporting an early startup failure and a Proton issue without submitting.
- [ ] Start a party, move, save, quit and reload. Check keyboard, mouse,
  opt-in controller, fullscreen, both aspect ratios, all filters, music,
  effects, CD speech and the missing MT-32 ROM notice. Save a Cyrillic name
  in [Russian](player-guide.md#russian) and reload in English. Check fallback
  with missing translation files. Confirm the original files stayed intact.
- [ ] Create a named slot and change settings in each official 0.20.1 package.
  Upgrade a profile copy with matching CD data. Verify settings, load, move,
  use Save As in an empty slot and restart. Check the new position and compare
  every old slot byte for byte.
- [ ] On a physical [Steam Deck](player-guide.md#steam-deck) test clean starts
  and upgrades. Run the AppImage natively in Desktop and Game Mode. Launch
  `mmodern.exe` with the game path through Proton in a separate prefix. Check
  touch, trackpad, typing, Steam Input without double actions, sound, filters
  and save continuity on each route.
- [ ] Have three fresh agents repeat the review on the candidate without hints.
  Compare their answers with package behavior. Resolve misleading claims and
  blocked tasks before publication. Recheck changed instructions and packages.
- [ ] Reserve one short [maintainer session](playtests.md) for remaining
  device, input and audiovisual checks before the preview. Describe actions
  and results in game terms. Retest failed items.

## D. Public preview and acceptance

- [ ] With explicit authorization, tag the tested commit and publish 0.21.0
  as a preview. Include the 0.x save policy, backup advice, known limits
  and reporting steps. Download both assets and match the tested hashes.
- [ ] Count 14 days from publication. Reproduce reports on copies, add
  regression tests for fixes and retest affected downloads. Record each
  replacement's revision and hash. If no reports arrive, complete the checks
  and keep the original end date.
- [ ] Close after the window, all checks and maintainer acceptance. Document
  limitations. Leave no known blocker to launching, keeping progress or
  finishing the game.
