# Mana redesign handoff to Claude — 2026-12-12

The user requested this handoff. Continue the redesign; it is **not complete or adopted**.
Do not restart from the original December 10 handoff or rerun completed experiments.

## Worktree and first reads

Work only in `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a`,
branch `wip/mana-proto-a-20261210`. Scratch is
`/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8` (S8).
Push this private branch directly. Do not land on the shared branch, change
heuristic defaults, accept ground truth, or update the clean-deck ledger.

Read, in order:

1. Root `CLAUDE.md` and applicable authoritative `.claude/skills/*.md`.
2. This file, then `docs/design/mana-redesign-checkpoint.md`.
3. `docs/design/mana-proto-a-report.md` **sections 160–164**, targeted reads.
4. `docs/design/mana-resource-coverage.md`: current checkpoint, feature table,
   completion criteria. Historical checkpoints describe older sources.
5. `docs/design/gods-early-magus-continuation-review.md` from line 114 for the
   user's latest timing/clairvoyance request.
6. `logs/mana-proto-a/handoff.md` and `ordering-rulings.md` for earlier verbatim
   rulings. That large handoff is historical below its latest sections.

Publication parent before this handoff: **487e221834a74ac8dd7162ee498d0a77100df52b**.
Production engine commit: **adb758cff117e2cec0286e27b4b67bc3f47f13b0**.
Production src tree: **05d13aa249401592b75f83181f08d1891bbc930e**.
This handoff publication changes documentation/evidence only. No temporary C++
trace remains in source. Verify the branch and source tree before working.

## User's objective and decisions

The three priorities remain per-deck quality at least even, useful missing-line
recoverability, and mitigation of major CPU costs. A is an **additive completeness
layer**, preserving the old engine's accepted lines; it is not adopted as a
replacement. Keep both ordinary payments and strict/both-SAFE certificate proof.
Do not confuse alternative payments with additional strategic branches.

Recent user rulings, verbatim:

> Yes, at this point the only cost of finding a better way to pay is CPU, which is easily measured. My concern was additional branches that would impact quality. We may need these under some specific circumstances, but the user review is to make sure they are actually necessary.

> It is also true that ideally we want to reserve additional effort for where it actually helps improve quality. It may be a mistake to implement changes that hit CPU heavily and do not move the needle at all, even over a large set of games.

> That said, there is some benefit to completeness, so I'm not going to push back on adding a small amount of CPU to find additional lines. It is mostly when they are costly that this ceases to be worthwhile.

> As long as we can find examples of cases where the original solution could not recover those lines at depth 8 budget 0 (unlimited) we do need to apply a solution. This is in line with the no unrecoverable rule, except the other way around. (the problem being in the original version and needing a fix)

> So that is primarily what we are looking for to justify any notable costs by finding real lines that we need to support. Ideally we can optimize it if the costs are notable, though.

> So, essentially, I'm trying to give us criterion that allows us to support every useful line, but not necessarily worry about 100% of all lines, since some are a waste of time to consider. (the Cloud of Faeries line you mentioned being one of them)

> Though the line like the Cloud of Faeries line discussed are still worth evaluating as useful or not. I don't want to skip this step as it is important to ensure we can be confident in the engine.

> I mean, I expect it to be excluded, but our process should evaluate that rather than assume.

Therefore evaluate a suspected wasteful line against a retained alternative
**from the same state**. Preference, a capped audit, or no selected report is
not an exclusion proof. Keep raw reports after a scoped disposition.

Untapper doctrine: hold Cloud/Drake for the go-off turn; Drake can enable a
mana-neutral combo, and Cloud can too with Training Grounds. Mana-positive
noncombo use remains provisionally considered. The reviewed early Cloud/Trace
case favors holding Cloud, with a concrete next-turn alternative; no universal
body-only prune follows. Overgrowth on a tapped host can be correct before an
untap; readiness alone does not decide ordering. Preserve approved A–E ordering
rules and their funding/untap qualifications. Pure life-gain spells are held
until they fuel mana (goldfish); the user noted defensive 1v1 exceptions.

## Validated production changes

### Aura host execution — 205074f8a

AIEngine now mirrors rollout EngineStepSpan: an explicit certified payment may
tap the Aura host. Ordinary/engine-step reservation plus unreserved retry remain
one payment step. No debug capture/logging seam remains.

Fresh focused979 passes 1 case/41 assertions. Full981 passes 4,862 cases,
3,858,466 assertions, zero skips. All716 controls982 retain win/digest/work/
final fingerprint exactly versus932 and the same26 forecast reports.

### Recorded-child payment — adb758cff

After ordinary whole payment and the previous complete-certificate path fail:

- Re-prove the selected plan's empty-child prefix, only for the supported
  recorded-child shape (selected rank; no pre/all/nested main-action records).
- `CompletePrefixScript` observes the existing engine suffix on the same full
  plan; match every recorded Action field and traits/line holds by value.
- Reject drops, failed/abandoned payment hooks, death or record mismatch.
- Expand the observed suffix to explicit engine-step entries, then require
  strict whole replay and BOTH SAFE contexts, with exactly the script consumed.

No strategic branch or Plan/Action data member is added. ContPins/site9 segment
identities stay deliberately strict; conservative refusal remains possible.
Source: `src/ai/manasolve/Certificate.{h,cpp}`, `Play.cpp`, `PlanContext.h`,
`TurnSolver.h`; tests in `test/unit/test_manasolve_resource.cpp`.

**Useful original miss:** exact reachable EDF1060992 T5 state: original actual
8/budget0 scores6; a legal prefix-fed witness wins5. A previously scored5 but
failed normal committed replay. Now normal A wins5 under both holding policies.
The witness uses7 prefix payment entries plus325 existing engine suffix entries.

Fresh992 focused guards pass. Full993's one failure was an old assertion that
selected recorded land children were unsupported. Corrected996 checks the real
committed executor and keeps altered-land rejection; 2 cases/51 assertions pass.
Full997: **4,863 cases / 3,858,495 assertions / zero skips**, own exit0.
All red/green attempts are preserved, including initial986 compile failure.

Control994: 204 jobs/756 games, own0. All716 previous controls exact play/work/
finalFP. Only the two target EDF holdingOFF/ON outcomes change6→5, work-2 each;
every other754 game exact, every original-payer game exact. Two new A-only
forecast disagreements disappear; remaining26 raw reports match982. No
board/enabler mismatch. This is not a refreshed population quality result.

## Canonical binaries and measured cost

Execute frozen production binaries from S8, never from the host-mounted logs:

| Artifact | SHA256 |
|---|---|
| `mtg-i129-pgo` (canonical PGO) |590ebeb95ec0320a0dada4394b77bda6fc2aab008fb2ed9b7e9f812b3a037480|
| `mtg-i127-prefix` (Release) |04869f357ee3cf3bb96ebafea1fc3962b6e7f5a1ec703d8c3e9f7da2432f0569|
| `mtg-test-i128-prefix` (final production unit) |dbc49b184d27d06ce57bb0a3584d9794ed027a07222a6d6f140a447009ac16d3|

**The current default `build/Release/mtg` and `mtg-test` are diagnostic artifacts.**
Their source patches were restored after freezing. Use i129/i127 for production;
build the current mtg-test target before claiming evidence for a new source.
Build only via `./build.sh`; never edit C++ while a build is live.

PGO1001 completed the standard360-job/9,526-game training, fresh nproc32.
Exact manifest and every training played/avg/digest/work match935; this is
training parity, not held-out quality. Parity1002 preserves all756 Release994
win/digest/work/finalFP records, own0.

CPU1003 compares old i119 with i129 in four serial756-game ABBA PGO blocks,
3,024 games total. Every source-own play/work/finalFP matches its controls,
all engine/driver exits0, no metrics recovered from interleaved output.
Observed ratios new/old: overall1.002509, A1.004458, nonaugment1.000496,
unchanged7161.002077, target40 1.007421. Overall about+0.25%, A+0.45% on this
fixed sample. Block variation is comparable to the small effect; no all-deck
cost, quality or precision causal claim. Useful original8 miss plus small
measured incremental cost justifies retaining this repair privately.

## Latest work: Cyclone duplicate applications — report164

All local diagnostic owners are terminal. No production edit or prune was made.
Archive `logs/mana-proto-a/cyclone1008-1015-reviewed/` has **65 verified members**,
archiveSHA123144b0e31278494ae8a2ad2fad65ac97c391ad7083fddb5d291b39f8607c21.

Current exact root885 Cyclone1060419 manifest reproduces originalT4/34755units
versus A T5/56556units. Current opening leaflessP3 costs7495 versus7581: **86**
extra units. The earlier81 belongs to an earlier source; do not call that
current diagnostic perturbation.

1008 global shape counters were insufficient to isolate opening work.
1009/1011 temporarily print per-pass wave records under existing P16/P17 and
FSW_TURN, using already-computed keys (no extra combat-pin key-read witness).
Both fresh engine/unit builds own0 and restore exact source. Initial descriptions
truncate at int8 land_slot's NUL; 1011 casts to int. First test invocation used
an ignored positional doctest filter, accidentally started the full suite, and
was terminated143. It is neither a suite pass nor a production failure. Both
correct focused `--test-case=` invocations pass2 cases/66 assertions.

Corrected frozen diagnostic `mtg-i131-wave-diag` SHA
a402add580d1495a5a7664d46e1eb4f8cd45b8fd1d8dd94737916861d8d5e77a.
Trace1013 two-arm/one-slot run own0 preserves canonical1012 every win/digest/
work, P16 pass row and P17 count. P17's first elapsed-ns field per pass is
excluded from count comparisons. No diagnostic CPU conclusion.

OpeningP3 original4607 applications =1066retired+2838duplicates+703fresh;
A4693 =1069retired+2921duplicates+703fresh. All86 extra applications are in
four matching T3/depth1 nodes. For EACH node, the observed whole post-key sets
and fresh-key sets match between arms. Thus these options have been evaluated
against retained alternatives under existing post-state dedup. Same names or
fingerprints alone are not being treated as a new pre-apply equality theorem.

Analysis1014 saves a concrete pair: A parent `Cascade Bluffs: Ponder + Brainstorm`
with a dropped cast, versus original `Cascade Bluffs: Ponder` with no drop;
both record Brainstorm/cycling Curator and reach the same existing post key.
Full labels/limits/table are in report164 and the archive, not a general prune.
The extra work crosses a finite spending boundary: original reaches H2/T4;
A ends after FIT/T5. The finite quality deficit remains.

**Next narrow investigation:** can repeated continuation applications be
identified exactly and cheaply BEFORE application? Preserve full prefix state,
Action/ContPins and payment context. `BpPrefixSnap` also carries record output,
script cursors, remaining line cost, cycle traits, entry keys, pass counts and
optional remaining SAFE script; an exhausted hook's presence matters. Existing
prefix keys are (parent base, breakpoint slot), with separate compound slots.
A board-key-only or action-name-only cache merge is unsound. Measure any real
collapse, including useful recovery controls, before keeping it. If no cheap
proof emerges, do not grow a generic search rewrite around this one seed;
return to useful-line coverage. No budget changes to hide the loss.

## Magus: user's latest response and what is actually proved

The user replied to a proposed one-ready-Magus “hold until main” timing branch:

> I would test this to make sure it isn't just clairvoyance. If it isn't I would like more details as to what exactly is going on in the line.

**No new timing branch/policy was implemented.** The old commonT2 original8/b0
T6 versus main-policyT5 witness changes T3/T4/T5 timings and uses two Magi later.
It does not isolate the proposed first one-ready delay.

Main-policy line: T3 natural draw Xenagos; Looting draws Mine+second Magus,
discard dredgers; first Magus dredges; play Mine/cast second Magus. T4 Retrieval
returns Replenish, then both Magi; end hand Replenish+Troll. T5 first Magus finds
fourth land; play it/cast Replenish BEFORE consuming the second activation.

990 forces firstT3 activation in upkeep, provider discards, then natural draw.
From that identical resulting T3 state, original8/b0 future-upkeep policy6,
future-main policy5. FirstT3 delay is not necessary for the old T5 witness.
Those investigator choices used an already revealed trace. CLI reveal omitted
is not a blind policy. `reveal-erratum.json` corrects overly strong raw wording
without rewriting receipts.

991 separately proves a **nonclairvoyant reason to decline**: authored exact
60-card composition, one known Replenish in hand, four ready Cities, one ready
Magus, visible lethal Gods in graveyard. Upkeep draw2/discard3 MUST discard
Replenish for ANY hidden order and cannot winT5. Main holds/casts the known
payoff and winsT5, opponent-8/own16. This is a tactical proof, not exact-seed
reachability, frequency, CPU or a general main-only policy verdict. Original
T5 still needs a helpful land draw. Narrow visible-information necessity still
needs isolation/review before a revised strategic widening proposal.

## Major unresolved requirements and rejected experiments

- Whole798 is frozen i106:177,000 reused games/87groups. Fixed-policy main69:
  7better/59tie/3worse means,42earlier/7later/0lost; balancedCPU+10.1%.
  All19 later contexts recover actual8/b0, which does not waive finite means.
- Gods5.541/5.542 and Cyclone4.737/4.738 still fail the per-deck quality bar.
- EDF957 i119:8,000 games/four cohorts, original/A means4.019/4.015,
  4.017/4.013holding,4.032/4.030fresh standard,4.038/4.037fresh2HG.
  Matched EDF CPU+41.3% remains material. Fresh1199992 finite losses recoverT5
  actual8 both payers/formats. Prefix repair is not a population refresh.
- Fresh89666-deck/1,126-game census is not clean convergence. Heavy AA/EDF/
  Galadriel families remain incomplete/capped. Raw class reports and scoped
  usefulness reviews remain in coverage/report; do not re-open already bounded
  Beasts/Merfolk/Cyclone same-turn alternatives without new evidence.
- Earlier source27ba useful authored filter-fuel continuation: original8 T7,
  legal prefundedT6, A nowT6 with Emrakul+extra turn. Full931/controls932 and
  PGO935/parity936 validate it; retain it in any future optimization control.

Do not repeat these failed directions:

- Global native-tailOFF18k trial: rejected; finite quality not repaired.
- Policy-key placement831–835: same38selected games exact play/work/finalFP,
  no benefit, reverted. Do not merge native/A cache domains.
- Early-walk-bound942–947: full units pass but target outcomes/work unchanged;
  removed, evidence retained.
- Drawn-Bluffs950–956: both original/A actual8 alreadyT6; no useful miss;
  diagnostic removed.
- Broad Magus main-only883/890/893: memory guards at32/16/8workers; only420
  completion-selected paired games. No mean/CPU/policy verdict and no more
  broad resumes without a concrete new plan.

## Live owners at handoff

**Only Windows CI watchers remain live.** All builds, local tests, batches,
reference scans and archive creation are terminal and collected.

| Stage | Run / source | Existing owner / files |
|---|---|---|
| Windows985 |49028423234 /205074f8a|pythonPID4097967; S8/ci985.json and .log; old unified32981|
| Windows1000 |49030834289 /80505c686|pythonPID4128285; S8/ci1000.json and .log; old unified56203|

Both PIDs live and metadata WATCHING at22:46UTC. Windows985 is building Release;
1000 waits behind it. Previous source272a Windows938 passed. Do not infer failure
from age. A red CI run takes priority. Docs-only publication does not trigger a
new workflow. Other conversations cannot reuse these unified sessions; inspect
PIDs/metadata/logs first. If a watcher dies without terminal status, recover the
exact run using `gh run watch <id> --interval 60 --exit-status`; avoid duplicate
watchers and GitHub's shared API quota. No same-conversation wakeup is guaranteed
for Claude by an old Codex waiter.

Fresh full refs1015 collected exit0 at **22:45UTC**: all145 worktrees safe, no
warnings. No viewer or reference mutation occurred. Do not start the viewer
from this worktree.

## Practical next actions

1. Verify private branch, clean src tree, frozen binary SHAs and CI owners.
   Finish exact-SHA Windows reports when terminal; pivot if red.
2. Read report164 and narrow the repeated-continuation identity proof above.
   Do not rerun the diagnostic merely to obtain already archived descriptions.
3. Continue finite Gods/Cyclone quality and unresolved useful-line/model coverage.
   Preserve original actual8/b0 counterexamples and every useful prior recovery.
4. Complete current-source held-out quality/CPU only after a justified change;
   do not run another large unchanged pool as a substitute for diagnosing a gap.
5. Keep checkpoint current; batch private pushes. Adoption remains user-owned.

Use fresh `nproc`; one big run through `scripts/heavy_run.sh`. Small diagnostic
lane: `bash scripts/box_lane.sh`, at most2slots/job,4total, capGB is PER SLOT.
Never timeout engine runs or use `pgrep -f` waiters. Do not edit C++ during builds.
Communicate concrete findings at least every60seconds; avoid multi-minute
speculation, repeated status-only turns and broad tests without a remaining risk.
