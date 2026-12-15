# Triple terminal verifier — 2026-12-15 Codex

Owner `/root/triple_terminal_verifier`; explicit same-type backup `/root` acknowledged
2026-12-15. Objective: independently review combined current-source full/focused
unit and native priority-protocol terminal evidence and report exact limits to root.
Goal remains active. Runtime/source and PRIMARY deployment belong exclusively to root.

Frozen source `6b63bd916d387fd7efb42ac3a848d19021efab8b`, test
`72527a521a6ff5bdbd0f5dddda29887d95047acf`, scripts
`f7346342062bc4fc5d530ab0f7f9f4934c4eda46`. No source changes authorized here.
Only this verifier report belongs to this agent. Main handoff/integration docs,
BROAD checkout, all running processes, references, decks, build.lock and run4.pid
belong to root/other agents. Never modify or launch their work.

Current stage: checker/guard review complete; unit R2 running under root;
supplemental exact8 human-only runner PREPARED, never launched by this verifier.
Root PGO R2 driver `654505` start `78384994`, owned SID `654640` start
`78385541`, exact-PID completion waiter root cell2255/session93519 READY.
Root serializes unit R2 after PGO for disk peak. Do not launch duplicates.
Update: root admitted unit R2 after additional lossless stderr compression,
driver656225/start78403363, SID656264/start78403557, root completion2262/
session12496 READY. Root permits the two guarded processes concurrently after
measured disk headroom. This verifier's read-only receipt observer session19293
only reports R2 state changes; no runtime/build/server/CI launched.

Verifier status timer: active functions.exec cell3, recurring 30-minute status
notification; printed armed/live. Root provides same-type backup. These only
work while the conversations stay active; no verified closed-host wake guarantee.
No long process is owned by this verifier, so no separate completion waiter yet.

Original unit driver645430/SID645460 and PGO driver645793/SID645887 stopped
at11:04:31 solely on hostdisk<4GiB. Root review
`build/scratch/triple-viewer-readiness-20261215/disk-guard-reviewed-20261215.json`
records exact owned sessions empty and all pins exact. Neither is an engine
failure or a test PASS. Original unit attempt did not reach full/focused tests.

Next action: inspect BROAD
`docs/design/combined-viewer-unit-validation-r2-20261215-codex.py`, native protocol
checker and scope; wait for root-provided exact unit R2 IDs, then review every
terminal receipt/log/hash/session independently. Root owns actual PRIMARY HTTP
choices; no viewer-readiness claim before that evidence. No generation/research.

## Independent pre-terminal review

Both failed original receipts independently rehashed with all pins exact:
PGO22/22, unit29/29. Their owned sessions are empty. Both record
`host_disk_free_bytes=4292038656`, below4GiB; unit memory1.158GB and host
available18.714GB show no memory stop. Unit directory contains only driver,
unfinished official build log and failure receipt; build stopped at163/416.
No full/focused/protocol stage executed in R1. Receipt SHA256 values:

- PGO `57430b218119568b18bb91cde05eb4f3ea638e78b610b36df43361d97560d0bf`
- Unit `7eeb7a57c6c50bd9f684899b69b3fbdc9b21069f2697d789b810b0afca0a0815`
- Disk review `1a8db0506f07a43240f070c5c1f91cbeff03456fa22a4b2c6b2d4688bcbb3cc6`

R2 helper inspected at SHA256
`dd9d97f31a9ade24624d21a24ebbf0e45adff395968a30b1ffb4a70dd70482e6`.
It requires official `./build.sh release -- --target mtg-test`, copies/hashes
the newly built target, runs full units, then its explicit focused filter, then
the native protocol checker. Every stage gets rc/log SHA256 and must rc0.
Completion requires session empty, frozen trees and all pinned files unchanged.
Runtime guards retain8GiB owned session/host4GiB/swap10GiB/disk4GiB; initial
disk floor6GiB. It preserves immutable R1 and pins prior/resource-review bytes.
The focused wildcard matches11source files with332static TEST_CASE declarations;
this is scope evidence only, not an executed test count.

Native checker SHA256
`2a5f08f81609139d54542756e6ffb478cddd18b9b3b7f07b7f95ea7b24727dc6`.
It invokes production `mtg --scenario` for five printed PASS groups:

1. Four physical Arbor Elf/Forest source-target pairs, distinct numbered labels,
   contiguous indices, augmented Forest mana and Generator Servant sacrifice mana.
2. Current Intent tutor-resolution source9001 and hand-destination label.
3. Cleanup window, contiguous indices and repeat-cleanup pass label.
4. Captured attack trigger source/head/count fields and combat-close pass label.
5. Two distinct physical attackers, each offering both defending heads0/1indices.

Scope limit: scenario seams call the real `CollectUpkeepResponses` and JSON
writers, capture attack triggers and construct defender declarations. They do
not consume live HTTP choices, run the full external decision loop, or establish
PRIMARY deployment. Full/focused unit evidence and root's actual viewer check
must remain separate claims. Native protocol uses reviewed current Release
snapshot `8e1146c1dc279508258fd169acea9dbcf712d0bb0bddcf0b4741cfb91b38a5ca`.
No terminal PASS yet.

## Coverage finding requiring a supplemental human-mode run

R2 sanitizes all inherited MTG flags and enables only build/RSS settings.
Eight focused test cases return before their human-specific assertions when
`!HumanPlayActive()`; seven do so immediately, while the Aura case first checks
the autonomous protection restriction. `HumanPlayActive()` caches
`MTG_HUMAN_PLAY` on its first call.
Thus a normal full/focused PASS will not establish these paths. Root notified;
retain the normal run (three other Triad cases intentionally require autonomous
mode), then use the same fresh snapshot in a new process with
`MTG_HUMAN_PLAY=1 MTG_UNPRUNED=1` for the human-only subset:

- `test_triad_permissions.cpp`: four `native human priority:*` cases at2374,
  2414,2434,2681, including the actual viewer cost-trigger host.
- `test_free_cast_sources.cpp`: Aura protection/Greaves case at925 and Human
  live-sacrifice priority override at1004.
- `test_manual_tap_sources.cpp`: full physical human untapper menu at1606 and
  no implicit tap of an untapped target at1654.

This requires no engine/source/build change and must not interrupt current R2.
Root owns its supplemental command/guard/receipt and actual PRIMARY checks.

### Exact supplemental command plan — root executes after the fresh snapshot exists

Use ONE new guarded subprocess, cwd the candidate checkout, same R2 snapshot.
Start from the R2 sanitized environment; then set and assert the literal values
`MTG_HUMAN_PLAY=1`, `MTG_UNPRUNED=1`, and the root-chosen session RSS cap. Record
both values, full argv, binary SHA256, frozen src/test/scripts and exact PID/start
in its receipt. A single doctest invocation pools these eight cases; keep the
normal R2 run to exercise autonomous-only coverage.

```python
names = [
    "native human priority: quiet preview certifies an announced prefix and restores capture sinks",
    "native human priority: preview refuses to certify queued steps beyond the pending trigger",
    "native human priority: actual viewer host answers a cost trigger and returns to a fresh main",
    "native human priority: incomplete menu proofs preserve proposals without escaping into real play",
    "free cast source: Aura protection injection preserves a Human Greaves release and restricted enabler",
    "free cast source: a Human live sacrifice override opens priority before the parent effect",
    "literal land untappers: human production menu exposes every physical legal target",
    "literal land untappers: an untapped target does not silently tap for mana",
]
assert len(names) == 8 and all("," not in name for name in names)
command = [str(fresh_r2_snapshot), "--no-colors=true", "--success=true",
           "--duration=true", "--test-case=" + ",".join(names)]
env.update(MTG_HUMAN_PLAY="1", MTG_UNPRUNED="1")
assert env["MTG_HUMAN_PLAY"] == env["MTG_UNPRUNED"] == "1"
```

Doctest2.4.11's checked-in build dependency parses comma-separated `test-case`
and boolean `success`, `duration`, `no-colors` explicitly. The names have no
commas/wildcards, so the one argument selects precisely these eight cases.
`--success=true` is intentional: the terminal log must contain passed assertions
from every selected case, including the human-specific lines below, rather than
only an8-case footer that could count early returns as successful tests.

Expected substantive assertions, in name order:

1. Preview reports pending priority, no mutation/error/unrequested prompt,
   restores external capture sinks, and keeps the implicit payment continuation.
2. A queued Bolt beyond Culling's cost trigger is refused as unpayable, while
   exact state remains unchanged; legacy preview also rejects the suffix.
3. Actual external host preserves pending Culling+shuffle stack, accepts an
   instant response, then either returns to fresh main or retains the lethal
   pending stack; covers both mains and lethal/nonlethal response.
4. Enumeration restores all outer sinks and real state; retains single Culling,
   both Culling/Bolt orders and the Karoo position without firing a live prompt.
5. `REQUIRE(selected != nullptr)` after the human guard, then both actual Auras
   attach to71 after moving Greaves to72. Autonomous protection assertions alone
   are insufficient evidence for this case.
6. Actual live sacrifice override selects Eldrazi10, retains preselected Arbor12,
   opens parent+shuffle priority before ritual mana, then Bolt wins with exactly
   one main prompt/one sacrifice prompt/two priority prompts.
7. Actual human `EnumerateMainPlans` activation target set equals exactly
   `{(3721,3723),(3722,3723),(3722,3724)}`; no physical target disappears.
8. Both rollout and executor leave target3742 untapped and create no unsolicited
   mana; explicit prior Forest tap retains exactly one green without another tap,
   for both Arbor and Satyr.

Acceptance: normal rc0; footer8/8passed/0failed, actual nonzero successful
assertions logged from each case and each guarded branch; source and binary
hashes unchanged; owned session empty; no guard fired. Dynamic assertion count
is measured from the actual footer, not predicted from static macros. This is
supplementary unit evidence, not a substitute for PRIMARY HTTP choices.

### Supplemental runner prepared

`docs/design/triple-human-only-validation-20261215-codex.py` is prepared only.
Root explicitly owns launch, exact-PID completion/status watcher and backup.
It requires normal R2 complete/no guard/all4stages rc0/unchanged logs, snapshot,
pins and frozen trees before admitting the single fresh SL1 process. Pins include
the helper itself, normal R2 receipt/stage receipts/snapshot, all three source
files for the exact8 cases, inherited R2 pins and protected PRIMARY three files.
Output is immutable BUILD `human-only-validation-r1`; no build step.
Initial floors8GiBavailable/10GiBswap/6GiBdisk, runtime own4GiB ceiling and
host4GiB/swap10GiB/disk4GiB floors; same verified pidfd session guard, no timeout.
Child independently asserts both mode values before invoking the snapshot and
records them. Success requires normal8/8footer, measured assertion footer,
successful assertions and a human-branch expression in each case's log section,
source/pins exact and owned session empty. Nothing auto-retries or overwrites.

Preparation validation: py_compile PASS with pyc on BUILD; checked doctest
console/parser implementation; synthetic log parser accepts expected formatting
and rejects zero-case, missing human-branch marker and wrong-scope examples.
`git diff --check` PASS. These are helper checks, not engine test results.
