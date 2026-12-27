#ifndef MMODERN_TESTS_M44_BASELINE_DIGESTS_H
#define MMODERN_TESTS_M44_BASELINE_DIGESTS_H
// SHA-256 of the final saved state of four original-data process scenarios,
// recorded at the baseline revisions below. The hash is over the raw .mmsave
// bytes; never commit the .mmsave files (they contain original-data bytes).
//
// CTest runs them as xeen_m44_scenario_mainland, xeen_m44_scenario_services,
// xeen_m44_scenario_temple and xeen_m44_scenario_roundtrip
// (tests/XeenM44ScenarioTests.cpp, label `process`): each generates the final
// save in a temporary directory, compares its SHA-256 with the table below, then
// reloads it, saves again and requires identical bytes. The roundtrip scenario
// also resumes from its checkpoints A and B and requires identical finals.
//
// Audit with tools/m44-digest-audit.ps1: Preserve the current build outside the
// repository before rebuilding, then Compare against the candidate build.
// See tools/AGENTS.md for commands, prerequisites, reports and exit codes.
// The tool verifies these hashes but never edits them; replacements still need
// the maintainer's explicit approval of the complete byte/trace/field audit.
//
// The M44 witness drives the production application through presented-frame
// input and saves with the native F9 key at the end ("final" checkpoint);
// mmodern_m44_baseline_restart additionally reloads that save, saves again and
// compares bytes. M50 Part A, based on the step-3 checkpoint below:
// maintainer approved the byte/trace audit and replacements on 2026-10-05.
// Reason: save v5 format-only changes; zero gameplay divergence with old inputs.
// Version, payload length and CRC change; new fields add an empty barrier count
// and a spawnedType per retained city actor. All common payload bytes match.
// Mainland/services/Temple gain 2/94/106 bytes; their complete M49 traces match
// for 7,855/36,316/30,800 lines, including members, actors, RNG and presentation.
// The pre-change executables reproduce all old hashes; each new final save
// reloads and re-saves byte exactly. Local evidence (not committed):
// build-m44/m50-evidence/audit/approval-report.txt and per-route byte/trace JSON.
// Mainland old: d70e358e232c9a4587137630bc54b73ce22bc41d226c3c46fc5685aac02c681d
// Mainland new: aa76a877a74183799490f17b184b281cfa027f3459353b384ea97cd245eee095
// Services old: 6cf28764f2d261858fef8e7bae04806213e7a8580e0adda0d922ad996b90df42
// Services new: 8fc12cb33c7f85a973f6231f1a4c9ab90153ff84f0d63040941f54f3ffa16ae4
// Temple old: b621a290e10b91028419b58e05297d56b916ce42ed0b62dec60ff98ddd59f75e
// Temple new: d7dd4f5ebf5b4bd6632b1fd50b88a5d2c3430f559fc5202e9ff733734a690b4d
//
// M51 Part A: maintainer approved the audit and replacements on 2026-10-06.
// Reason: save v6 format-only changes; food and fire/energy/magic resistances
// added, with zero gameplay divergence in these scenarios. Each save gains
// 182 bytes (2 food + 180 resistance bytes); version, payload length and CRC
// change. Every retained field and all three complete traces are identical.
// Independent format-only projections match; native reload/re-save is exact.
// Local evidence (not committed): build-m44/m51-evidence/approval-report.txt.
// Mainland old: aa76a877a74183799490f17b184b281cfa027f3459353b384ea97cd245eee095
// Mainland new: aae06cee1c21accbdf1869d894b469878ea435f0616ee995738ef800ed97e6a9
// Services old: 8fc12cb33c7f85a973f6231f1a4c9ab90153ff84f0d63040941f54f3ffa16ae4
// Services new: 9a5ca4d79747fe15e70e0c805ebf1c04d06be2141fb531c5fa4b557f916687e1
// Temple old: d7dd4f5ebf5b4bd6632b1fd50b88a5d2c3430f559fc5202e9ff733734a690b4d
// Temple new: 1e231689a02bef951e0e39d370de39ceff674d24ca5c33fbb5f3ea85d05945bd
// M53 Part B: maintainer approved the complete CD byte/trace audit on
// 2026-10-09, before these replacements. Same inputs/seeds and full traces
// (7,855 / 36,316 / 30,800 lines), with zero RNG/time/reward/route divergence.
// Save format remains v6/schema9/content14. Logical encrypted CC size+CRC
// signatures change; Mainland Phirna disabled records 125..135 -> 131..141
// retain identical logical addresses/opcodes/operands after six preceding
// PlayCD insertions. CD Vertigo removes protection/self-disable at
// (15,0,South,4/5), removing Temple's seven-byte {28,764} overlay.
// All other bytes match; payload lengths/CRCs were explicitly recomputed.
// Ten saves/checkpoints reconstructed from only these deltas equal the CD
// candidates byte for byte. Full per-byte and record mapping/raw evidence:
// build-rel/m53-evidence/part-b/digest-audit.txt and digest-audit.json.
// M54 Part A: maintainer approved the v7 format-only audit on 2026-10-09.
// Preserved baseline executables reproduced all three M53 CD hashes.
// Every common gameplay byte and decoded field matches, as do complete traces
// (7,855 / 36,316 / 30,800 lines). All ten checkpoints append only a zero
// absent-name byte; version, payload length and CRC change. Schema 9/content 14
// remain unchanged. First divergence: envelope offset 8. Each final v7 save
// reloads and re-saves exactly. Full byte mapping, CRCs, hashes and evidence:
// build-rel/m54-evidence/digest-audit.json (local, never committed saves).
// M55 Part B: maintainer approved the v8 audit and digest replacement on 2026-10-10.
// Preserved Part A executables reproduced all three v7 hashes. Complete traces
// match for 7,855 / 36,316 / 30,800 lines; every common byte and decoded field
// matches across all ten checkpoints. Each save adds 60 bytes: quickOption and
// currentSpell for all 30 owners, initialized from CHR and retaining accepted
// spell selections. Only envelope version, payload length and CRC also change;
// schema 9/content 14 remain unchanged. Native v8 reload/re-save is exact for
// all three final saves. Full hashes, byte mappings, settings and CRCs:
// build-rel/m55b-evidence/digest-audit.json (local, never committed saves).
// M57 Part A: maintainer approved the v9 audit and digest replacement on 2026-10-10.
// Baseline v8 executables were preserved outside the repository before rebuilding
// and reproduced all three v8 hashes. Complete traces match for
// 7,855 / 36,316 / 30,800 lines; every common byte and decoded field matches
// across all ten checkpoints. Each save adds exactly 3,875 bytes: the awards
// block (1 + 30 * 129 bytes), initialized independently from CHR, and the
// four-byte empty object-override count. Only envelope version, payload length
// and CRC also change; schema 9/content 14 remain unchanged. Independent
// v8-to-v9 projections match, and native v9 reload/re-save is exact for all
// three final saves. No unexplained gameplay, time or RNG differences.
// Full old/new hashes, byte mappings, checkpoint CRCs and validation evidence:
// build-rel/m57a-evidence/digest-audit.json (local, never committed saves).
// M58: maintainer approved the v10 audit and digest replacement on 2026-10-11.
// Clean baseline ba1b41676e0b6c585e5c0b542c445254814a27b8 executables were
// preserved outside the repository before source changes and reproduced all
// three v9 hashes. Complete traces match for 7,855 / 36,316 / 30,800 lines;
// all common decoded fields match across all ten checkpoints, with none removed.
// Each character replaces four skill-presence bytes with all 18 CHR skill bytes:
// 14 * 30 = 420 added bytes. The exploration block adds a two-byte count and
// 35 bytes per physical tile (side, map number and 256-bit mask): 37 bytes for
// Mainland, 107 for Services/Temple. Total growth is 457 / 527 / 527 bytes.
// Only envelope version, payload length and CRC also change; schema 9/content 14
// remain unchanged. Every checkpoint matches the independent v9-to-v10 byte
// projection using CHR skills and masks derived from preserved traces/original
// DAT stepped bits. Native v10 final reload/re-save is exact in all scenarios.
// No unexplained gameplay, time or RNG differences. Full hashes, fields,
// byte alignments and CRCs: build-rel/m58-digest-comparison-01/digest-audit.json.
// Independent byte checks: build-rel/m58-audit-byte-projection.log.
// Evidence stays local; never commit original-data saves.
// Mainland old: 686cc0b27465446b666eecc50c129d611fbda62471eacdc22869a4510116e10f
// Services old: 818c81cec3f060333d0276d2cec4a1e4250205d12127e4405a5dd2679af61f1e
// Temple old: 96b806b150568bc1947ddfc9b27b5ca6e97270a3a7742d8224df24be491278ea
// M59 Part A: maintainer approved the v11 audit and digest replacement on 2026-10-11.
// Clean baseline 7e44908955f6c3b1c356b1e464b737411820587a executables were
// preserved outside the repository before source changes and reproduced all
// three v10 hashes. Complete traces and all common decoded fields are identical
// across all ten checkpoints. Each save grows by exactly 128 bytes: the single
// flag-16 byte becomes 128 world-flag bytes (+127, flag 16 preserved), followed
// later by a zero absent-head-cache byte (+1). Only envelope version 10 -> 11,
// payload length and CRC also change; schema 9/content 14 remain unchanged.
// Every checkpoint matches the independent byte projection, and native v11
// final reload/re-save is exact in all three scenarios. No unexplained changes.
// Preserved baseline: D:/Projetos/MModern/M44-audits/m59-part-a-20261011.
// Local audit: build-rel/m59-digest-comparison/digest-audit.json.
// Independent projection: build-rel/m59-digest-comparison/byte-explanation.json.
// Evidence stays local; never commit original-data saves.
// Mainland old: d296ae3f83cdacb2c2a44828904c89f7f952a5ecf350ffa6f24d09b991a8124a
// Services old: e6dff2020eb0b675643c70923e51c2927e55df525c7d396e66d60f80f2ac7730
// Temple old: 8200689f224f00a977d5df6360a4b2c4d36f65375da6511a155a4975e526722e
// M61 Part C: maintainer approved the v12 audit and replacements on 2026-10-13.
// Clean baseline d5067c44be3ff07e03df90eac4082456a497e225 executables were
// preserved before code changes and reproduced all three v11 hashes.
// Complete traces match for 7,855 / 35,980 / 30,711 lines, and every common
// decoded snapshot field is identical across all ten checkpoints; none removed.
// Each save adds one zero Misc-count byte after the unchanged weapon/armor
// records. The 51 added decoded fields are Misc array size 10 and five zero
// fields per slot (source, material, id, state, frame). Only envelope version
// 11 -> 12, payload length (+1) and CRC also change; schema 9/content 14 remain.
// Every checkpoint matches the independent byte projection; native final
// reload/re-save is exact for all three scenarios. No unexplained differences.
// Preserved baseline: D:/Projetos/MModern/M44-audits/m61c-d5067c44-preserve.
// Local audit: build-rel/m61c-digest-comparison/digest-audit.json.
// Independent projection and every checkpoint's length/CRC deltas:
// build-rel/m61c-digest-comparison/format-explanation.txt and checkpoint-deltas.tsv.
// Evidence stays local; never commit original-data saves.
// Mainland old: d8c361f620b7bb1f5c1d6afb7da88cdbee8fcfb5f82c75a1795acd690ef20d01
// Services old: a08fe83f6ab5267743355cf2138750034a166599cd808fdd6d334faca50989bc
// Temple old: 91b6af7f310ae55f72063add8542c5f1c3d02655e7ba50f2a887860f788c8fb1
// M69 step A1: maintainer approved the fourth scenario's fresh digest on
// 2026-10-15 (no earlier build to compare). "vertigo-f3-roundtrip", save v12:
// a prepared Journey kills the Orc its start view wakes, enters Vertigo, kills
// a Slime and the Slimes a bashed grate releases, searches a crate
// (checkpoint A), returns to F3 (checkpoint B), wounds a second Orc and runs,
// enters and leaves Vertigo, then kills the wounded Orc (final). The
// uninterrupted run and the runs resumed from A and from B end in identical
// finals; native reload/re-save is exact. The other three digests were
// unchanged by A1 (zero-difference audit against 00e84bf). Preserved baseline
// and audits: D:/Projetos/MModern/M44-audits/m69a1-00e84bf, build-rel/m69a1-digest-comparison-2.
// Evidence stays local; never commit original-data saves.
// M69 step A2 (decision 8): maintainer approved the audit and replacements on
// 2026-10-15. Preserved A1 baseline D:/Projetos/MModern/M44-audits/m69a1-a2-baseline reproduced
// all four A1 digests. Every map and game load now rebuilds monsters at MON HP,
// asleep (DOS static: map load 0x0f542 zeroes the array at 0x0f5c7 and refills
// HP at 0x0faa8), so saves project live monsters as MON HP and not woken.
// Mainland/services: traces identical; only the projected activation fields
// (and services' wounded survivor HP 3 -> 25) change. Temple: three trace lines
// show stranded Orcs #10/#11 asleep after the route's return to F3; nothing
// else differs. Roundtrip: Orc #11's flag differs from the first return to F3
// until the next entrance view, and full divergence starts at the second return
// (wounded Orc healed, three more RNG draws); A2 resumes from A and B equal the
// uninterrupted final. Native reload/re-save is exact in all four.
// Local audit: build-rel/m69a2-digest-comparison/digest-audit.json.
// Mainland old: 605fb7ef58148d6ad955faf0951c500dd8f3cc61d079d07710fbf78a9e8a4c27
// Services old: 417bd35216544d12265a116c8750d22953e12161cfeed075fb685a80e3a5d068
// Temple old: 0bd5d8cd9075e42ba3f9681d2c6322a0c23cc81d518654c8c8c48b57b68d0f32
// Roundtrip old: cfdcec346d6584a479e3ded6960ba61c0e79c4cedf52a7e563bbc675c02ba5d8
// M69 step B (save v13): maintainer approved the format-only audit and the
// replacements on 2026-10-15. Preserved A2 baseline D:/Projetos/MModern/M44-audits/m69b-417a1c0
// reproduced all four A2 digests. Complete traces are identical in all four
// scenarios (roundtrip resumes from A and B equal the uninterrupted final);
// every common per-map field is equal across all 14 checkpoints. The per-map
// view loses only each monster's HP and wake fields (not saved, decision 8)
// and gains the generic word/attribute of the two Vertigo grate cells, whose
// faces, mask and unlocked bit are equal. The one changed decoded field,
// roundtrip pendingMask 32 -> 1, indexes the new source list
// {Clouds 23, record 5}. Every byte delta equals the removed v12 blocks
// (actor tables, flat overlay lists) minus the added v13 source list and
// per-map table; saves shrink by 281..968 bytes. Native reload/re-save is
// exact in all four. Local audit: build-rel/digest-comparison-m69b.
// Evidence stays local; never commit original-data saves.
// Mainland old: c453cb54597e04fa2d2bd9fe9c02f951d3438eded5e66e1b1a90c5ec6ce10c62
// Services old: 7d66ab9efe5e6b52f58360c446bcc35f61e1beba602c44c3bd404a71bec69e7c
// Temple old: 8725ee250ffeab5e2a015daebf2caf81af54a95b8d0048b75242ef8d49157503
// Roundtrip old: 9347bfebf93974e807aeca0d641778bf690b3e2d71ded50278bd3b687b6c51b0
// M70 Part A: maintainer approved the audit and replacements on 2026-10-15.
// Preserved foundation baseline D:/Projetos/MModern/M44-audits/m70a-bf49eb3 reproduced all four
// digests. Cause: the Vertigo exit reset's Spawns of slots 50 and 51 are past the
// city's 46 MOB records and stay inert, as in DOS (count byte 0x9c59, which Spawn
// never changes; the .mob writer 0x266e3..0x2671c and map load 0x0f5be stop at
// it), so no script slots 46-51 exist. Temple and roundtrip leave Vertigo
// through that exit: their traces differ only by the six removed ACTOR 46-51
// lines per city actor dump (first at lines 29,450 and 14,301); the filtered
// old traces, including roundtrip resumes A and B, equal the new ones. Only
// map 28's monster table shrinks from 52 to 46 slots (42 bytes); checkpoints
// before the exit are byte-identical. Mainland and services are unchanged.
// Native reload/re-save is exact in all four. Local audit:
// build-rel/m70a-f-digest-comparison/digest-audit.json.
// Evidence stays local; never commit original-data saves.
// Temple old: 63807e54ffb79b4f34cfb5a7d3015425a4571f5cceb0a7311bfbba2c44de4947
// Roundtrip old: 5ec76e2426b856f3cb94e78c4c1a88742b7ab1991abbce035e6ed4c747d55d91
// M71: maintainer approved the complete audit and all four replacements on
// 2026-10-16. DOS makeItem corrections change category/subcategory bounds,
// level-7 selector consumption, weapon effectiveness and Misc charges; level-1
// drops now share makeItem. Ordinary gameplay route repairs preserve paid Fix,
// Training, Heal and resurrection. All 4,713 changed checkpoint fields are
// explained; no fields/checkpoints were added or removed, save v13/schema9/
// content14 and lengths are unchanged. Native final reload/re-save is exact
// in all four scenarios; Roundtrip resumes A and B equal the uninterrupted final.
// Verified Preserve: D:/Projetos/MModern/M44-audits/makeitem-e035c5c.
// Local audit: build-rel/m71-digest-comparison-1/digest-audit.json and
// field-explanations.tsv; approval/repair report: build-rel/m71-report.md.
// Evidence stays local; never commit original-data saves.
// Temple Heal price (maintenance): maintainer approved the audit and the
// services replacement on 2026-10-16. The Heal price follows DOS XEEN.DAT
// 0x1c9ce: HP is compared unsigned (0x1cadb), so the services learner,
// resurrected from Dead at negative HP with level 3, no longer pays the 30-gold
// HP term. The only differences: 137 trace TREASURE lines (210 -> 240,
// 120 -> 150) and the gold field of both checkpoints (120 -> 150), with CRC.
// Mainland, temple and roundtrip are unchanged; per-map views are equal and
// native reload/re-save is exact. Verified Preserve:
// D:/Projetos/MModern/M44-audits/temple-59855e8. Local audit:
// build-rel/digest-comparison-temple/digest-audit.json; report:
// build-rel/temple-price-report.md. Evidence stays local.
// Services old: f902b8f63391083bf592416b27653064d58ba3a56a6a9e1d3faf35a3780ae10f
// M72: maintainer approved all four replacements on 2026-10-17 after the
// complete byte/trace/field audit against preserved e21f398 executables.
// Save v14 adds an absent optional tip-state byte per retained map; schema9/
// content14 stay unchanged. Manual Space now charges time and services the
// original monster opportunity before arrival; repeated paid Temple actions
// add cumulative farewell days. These explain all 45 changed and 38 added
// decoded fields across 14 checkpoints, including mainland contact/damage/RNG.
// An independent v13 byte projection reconstructs every candidate exactly.
// Native reload/re-save is exact in all four scenarios; both roundtrip resumes
// equal the uninterrupted final. No unexplained differences remain.
// Preserve: D:/Projetos/MModern/M44-audits/m72-e21f398. Local evidence (never commit saves):
// build-rel/digest-comparison-m72-e21f398/{digest-audit.json,
// field-explanations.tsv,byte-projection.json}; build-rel/m72-report.md.
// Mainland old: 4e0a9cfffd793ea50532a31b916c7aa126f34429697e2a0267cd763bb5a9cb76
// Services old: fad236725369d0d418c89c80dd2eb34693ed6cd036b0068254773cfcdd0ba826
// Temple old: 7ee0e06f95e230647a14b7f4489cbe166f0a9c9f711b509030efb7d9bb52ccd8
// Roundtrip old: cdceb44457f4a569afb05129992bc1e9705c20cb9e92b0880a28c16bcf15fb32
// M78 Part B: maintainer approved all four v16 replacements on 2026-10-20.
// Unchanged 48a2784 helpers were preserved at D:/Projetos/MModern/M44-audits/m78-part-b-48a2784.
// All 14 paired checkpoints differ only at byte 8 (envelope 15 -> 16).
// Payload, CRC, decoded/per-map fields and all four full traces are unchanged.
// Native reload/re-save and both roundtrip continuations are exact.
// Local evidence: build-rel/m78-b-m44-compare/{digest-audit.json,summary.txt,
// m78-byte-proof.json}. Original-data saves remain local and uncommitted.
// M81 Part A: maintainer approved all four v17 replacements on 2026-10-20.
// Pending treasure became running-program state: save v17 holds the purse
// only (schema 9/content 14 unchanged). Preserved pre-A 30c548a helpers at
// D:/Projetos/MModern/M44-audits/m81-partA-pre-30c548a reproduced all four v16 hashes.
// Every one of the 14 checkpoints changes the envelope version (16 -> 17),
// payload length and CRC and deletes the 12-byte pending block (mask, pending
// gold and source/item counts); the roundtrip final also loses one 5-byte
// source identity (a ready Orc, 23:5, 10 gold). Decoded fields: 0 changed,
// 0 added; only pending fields removed. Per-map views equal; trace line counts
// equal, the only differences being the third TREASURE field (pending mask
// -> readiness). Native reload/re-save and both roundtrip resumes are exact.
// Local audit: build-rel/m81-partA/digest-comparison/digest-audit.json.
// Mainland old: a4bc263a8e7b19c74754c3497e76359b1b0194bc4d525fd4e81b99b0191999a9
// Services old: 70cd62a34b7dcef561819fa104489187cbe53a6a037f97565e513ed2dd26bbe7
// Temple old: 8e34764db2821118943a73ffb0f6f13ed47ee68d3f9b124b3a0be7b9bd24290f
// Roundtrip old: e6341c7cc5633639291fa2a0516f7e766fc23be59f0e7a793db7662fe7216c4a
// M87 Part A: maintainer approved all four v19 replacements on 2026-10-24.
// The old-target/v18 counterfactual reproduces all four hashes and complete
// traces, including the final Temple witness policy. With DOS targeting and
// v18, each first divergence is a six-participant monster target draw.
// With v19, all four traces and every existing decoded/RNG/per-map field match
// the DOS-target/v18 build across 14 checkpoints. Each adds 211 bytes / 181
// fields: all six new roster fields match maze.chr and the Inn flag is false.
// Native final reload/re-save and both roundtrip resumes remain byte-exact.
// Journey schema 9/content 14 are unchanged. Local evidence (never commit saves):
// build-rel/m87-audit-step{1,2,3}.txt, m87-audit-target-v18-final/,
// m87-audit-layout-v19/ and m87-part-a-audit-report.md. Preserved counterfactual:
// D:/Projetos/MModern/M44-audits/m87-counterfactual-final-v18-4ed3a15.
// M88 Part A: maintainer approved all four v20 replacements on 2026-10-24.
// The audit-only v19 build at D:/Projetos/MModern/M44-audits/m88-audit-only-v19 reproduces
// b54f893's four hashes, all 14 checkpoint bytes/dumps and complete traces.
// The v20 audit changes only byte 8 (19 -> 20) in all 14 checkpoints:
// lengths, byte 9, payload, CRC, decoded/per-map fields and traces are equal.
// Native final reload/re-save and both roundtrip resumes remain byte-exact.
// Layout and Journey schema 9/content 14 are unchanged. No v19 writer remains.
// Local evidence: build-rel/m88-v20-audit/{digest-audit.json,summary.txt,
// version-byte-proof.json}, build-rel/m88-v19-reproduction-proof.json.
// Original-data saves stay local and uncommitted.
// M92 Part A: maintainer approved all four v21 replacements on 2026-10-25
// in the implementation session, after the fixed-clock v20 reproduction.
// All 14 checkpoints add the five-byte play-time/completion block; removing
// it and rebuilding version/length/CRC reproduces every v20 byte exactly.
// Decoded state, per-map fields and complete traces are unchanged; final
// reload/re-save and both roundtrip continuations remain byte-exact.
// Local evidence: build-rel/m92-v21-audit-recovered/{digest-audit.json,summary.txt},
// D:/Projetos/MModern/MModern-re/m92/{partA-v20-equivalence.json,partA-wire-projection.json}.
// Original-data saves stay local and uncommitted.
// M96 Part A (save v22): maintainer approved all four v22 replacements on
// 2026-10-29, after the independent implementation review. Each object entry
// adds its MOB picture-table index
// (six bytes); Journey schema 9/content 14 are unchanged. Baseline helpers
// preserved at D:/Projetos/MModern/M44-audits/m96-baseline (ae1373a,
// baseline_verified). An audit-only build writing the v21 layout from the new
// source (never committed; D:/Projetos/MModern/MModern-re/m96/partA/
// counterfactual-v21.patch) reproduces all four v21 hashes with zero
// differences: traces, all 14 checkpoints, decoded and per-map fields, and
// exact native reload/re-save (M44-audits/m96-counterfactual-compare).
// v22 against v21 (M44-audits/m96-v22-compare): all four traces are
// byte-equal; no decoded or per-map field changes or goes; each entry adds its
// index field. Services and Temple saves differ only in the version byte;
// each Mainland and Roundtrip checkpoint also changes its payload length and
// CRC and inserts one index byte, its record's own index (map 23 object 13:
// 8; map 28 object 13: 12): no scenario opens a chest. Native reload/re-save
// and both roundtrip resumes are exact. Original-data saves stay local.
// Mainland old (v21): 84a72d60587cdcde08f43c5660cde0ade17b9c4f95cc7269ad89f56d508332f3
// Services old (v21): 6a5b4c5491660af28929f3f55e655b93caff160069bddaa7890bd770d4f5bfeb
// Temple old (v21): 7f973e65881ebf5b2560d0dec58c46fcfeaf176462346e6ff583590e6dc1a689
// Roundtrip old (v21): ad37fa9577df0467089df6f249a463ca751b74f66962d0a5d1b9539a04811c40
#include <array>
#include <cstdint>
namespace m44_baseline {
inline constexpr const char *revision = "M123 (save v26), baseline 306c611";
struct Scenario { const char *name; std::uint32_t seed; const char *sha256; };
// M101 Part A: maintainer approved the four v23 replacements on 2026-10-30.
// v23 adds only the widened party state and saved map song (1447 bytes);
// Journey schema9/content14 and every prior decoded field are unchanged.
// The audit-only v22 writer reproduced the four v22 hashes and all 14
// checkpoint bytes/traces before it was removed. Projection proof:
// D:/Projetos/MModern/MModern-re/m101/audit-v23/.
// Mainland old (v22): 874eaf0e502958ab90d4e6b55a22b9428fc2104f521549548ca6e60b5788a596
// Services old (v22): 7cea4d4b17bd6bc72dbafc34a733e53400f35ea0adedcfa40ef69cbfc5dc7d76
// Temple old (v22): fa10dd37fcbe45471f244863cfb155e2010f5da777d6abcee78d70c9c6468565
// Roundtrip old (v22): f7381ad7020595a2b9c299b8c74dafda1e27ac0860a4830d63ab64b1a8e1fd0f
// M104 Part A: maintainer approved all four v24 replacements on 2026-11-01.
// The preserved v23 binaries reproduce their approved hashes. All 14 paired
// checkpoints differ only at envelope byte 8 (23 -> 24); payload, CRC and
// length are unchanged. All traces and common/per-map decoded fields match;
// native reload/resave and both roundtrip checkpoint resumes are exact.
// Local evidence: D:/Projetos/MModern/MModern-re/m104/part-a/
// v23-baseline/, v24-comparison/digest-audit.json and m44-explanation.md.
// M106 Part A: maintainer approved all four v25 replacements on 2026-11-01.
// All 14 checkpoints equal the independent v24-to-v25 projection: two false
// completion bytes after cloudsCompleted, plus envelope version/length/CRC.
// Schema9/content14, common/per-map fields and all four traces are unchanged.
// Native reload/resave and roundtrip resumes A/B are exact. Evidence:
// build-rel/m106-v25-final-audit/{digest-audit.json,summary.txt} and
// D:/Projetos/MModern/MModern-re/m106/part-a-byte-audit.{md,json}.
// M110 Part C: maintainer approved all four v26 replacements on 2026-11-03.
// v26 admits save-name bytes 0x80-0xff with the same layout. The
// preserved v25 binaries (efd7d3a) reproduce their four approved hashes. All 14
// paired checkpoints differ only at envelope byte 8 (25 -> 26); all traces,
// common/per-map decoded fields, native reload/resave and both roundtrip
// resumes are exact. Evidence: D:/Projetos/MModern/M44-audits/m110c-v25-baseline/
// and build-rel/m110c-digest-comparison/{digest-audit.json,summary.txt}.
// Mainland old (v25): 20c732527cc4724eb6ed90276415f71865942d3134fab1118bba6fef50fc2a26
// Services old (v25): 357ab35fd53ac63eeb9af1107fd504288f77be7ceb1c6d1b7fff50d7957fa08e
// Temple old (v25): 281f464fc1e6904513cac53d88b867077f4b4e6819a9343a22f5348c3b45f244
// Roundtrip old (v25): 30aa5b3e2d981818d7bfb098f048bd5f93b918dede10dd5a7504a84073cf800a
// M123: maintainer approved all four replacements on 2026-12-27. The save format
// is unchanged. The DOS Physical save doubles Luck, which widens existing draws;
// with only that rule removed the build reproduces the four old hashes. Decoded
// saves differ in the HP of one member (mainland, temple) or two (roundtrip).
// Services moves from seed 7 to 9, because its scripted party no longer earns the
// paid training on 7; on seed 9 both builds finish, and the fights, shop stock,
// experience and HP differ. Native reload/resave and both roundtrip resumes are
// exact. Evidence: D:/Projetos/MModern/M44-audits/m123-luck-baseline/ and
// m123-luck-comparison/digest-audit.json.
// Mainland old (M110): 05fa513cbb0a31b5531f1e376b72fcc3ac14620f9e284851369edf9f4ac4f919
// Services old (M110, seed 7): b7eb41d6caa55046f32d98b730bfe77bce9fea3260ded6b6bc6f7ada260a7dad
// Temple old (M110): 6ec95058b3953573a64bc2cb102ea4bc6aad49278ce166a80e08d0c88055e0f7
// Roundtrip old (M110): 110cf2d0a41087a48a7c5b1a8c39a883b3294a5b8cf8ca2b553b991462a7e433
inline constexpr std::array<Scenario,4> scenarios{{
    {"mainland-combat-myra-phirna",3626689381u,"ab054c33c88fb309fc6377c9c926d8cabbdf8f0d69a63061b60abfe534d4f306"},
    // M75: a member woken after its skipped slot waits for the next round (DOS turn order).
    // M78 Part A: maintainer approved the services replacement on 2026-10-20.
    // Pathfinder wall 3 reroutes the one-holder party; time/exploration and an
    // extra merchant generation explain all fields. Native reload/re-save is exact.
    // Local audit: build-rel/m78-digest-comparison and m78-services-causal-audit.json.
    {"vertigo-buy-repair-training",9u,"a92be41de6d5e6b92a8a36f7d4d99089067aa90c0a0bcd200bb455d4315ce1e7"},
    {"temple-recovery",3626689381u,"f877c7916ad8f2b4ae6f1046ce484970f06fb2adad4fe88555ff98aa74d89f6e"},
    {"vertigo-f3-roundtrip",3626689381u,"72af3b2bee98475aa3aef6d4c4eeb66a601474e594bab471b119001f4d66a4f6"}
}};
}
#endif

