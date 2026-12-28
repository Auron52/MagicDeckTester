# Check of TurnSolver_cpp_8.md

Read only; nothing was built or run. Line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless named. All 12 findings were checked.
None is refuted outright, and none repeats a first-review item (8-6 says how it relates to search 7).

| Id | Verdict | In one line |
|---|---|---|
| 8-1 | corrected | The shapes and size are right. Three supporting claims need changing, and the hook it asks for already exists |
| 8-2 | confirmed | The two builders match token for token; only the human suffix differs |
| 8-3 | confirmed | Counts exact, and there is a measurement: 3.9% self on one repro. More than two scans always run |
| 8-4 | corrected | The six probe counters are ungated; `dupactfold::g_pushed` is not a hot-path write |
| 8-5 | corrected | Off by default, but the "dud" numbers predate the current wiring |
| 8-6 | confirmed | Stage boundaries checked for stages 5, 6, 7, 8, 9 and 10 |
| 8-7 | corrected | Pair and land resets are real; the "41 lines" count is too low (I get 65) |
| 8-8 | confirmed | 12 calls, 11 variant copies |
| 8-9 | confirmed | All three comments contradict the code |
| 8-10 | confirmed | Six flags have no reader or setter outside this file; 11 flags in all |
| 8-11 | confirmed | Ten objects; four go with 8-2 and 8-10 |
| 8-12 | corrected | Right pattern; `EnvInt` alone drops a clamp |

## 8-1 corrected

**Holds.** 21 `*_ORDER` readers, all default ON; ten `std::optional<Plan>` variants at 107528-108070; ten push copies; every block is gated on
the provider name "Worldfire". The tests in `test_worldfire.cpp` return early when their flag is off, so they must be rewritten, not just left.

**Corrections.**
1. *"Built only when the board matches"* is not true of all. `MTG_WF_PONDER_OVERMASTER_ORDER` (`normal`, 107542) has no board
   condition: it applies to every two-cast Overmaster/Ponder plan.
2. *"Not to improve play"* is not true of all. `handoff-mana-chain-to-claude-2026-11-17.md:3802` records that `MTG_WF_BRAINSTORM_PONDER_ORDER`
   moved the shipped average 4.2066 -> 4.2064 (one turn in 5,000 games) and changed the digest on the held-out block as well.
   `MTG_WF_PONDER_OVERMASTER_ORDER` changed three game digests in 2,000 with no win turn moved (`worldfire-residual-cpu-2026-11-30.md`,
   section "2026-12-01"). The other entries I read record unchanged shipped play.
3. The file has **45** `EnvOn("MTG_WF` readers, not 40: 21 orders and 24 others.

**Evidence the report missed, against a simple general rule.** Broader versions were tried and narrowed:
- the first Brainstorm/Ponder form cleared flags but added three new ones, and the next form added two on held-out games (same doc, about 3788-3793);
- a broader Song/Halberdier sibling was removed because its two reports remained (`worldfire-residual-cpu-2026-11-30.md:355`).

So acceptance needs the payment-oracle blocks behind `test/mana_clean.json` re-run, not only smoke and work units. The rule must still offer
every order the shapes offer.

**A better route.** No new `PlanCastOrderMatters` hook is needed. `DecisionProvider` already has `WantsCastOrderingSearch` (`DecisionProvider.h:4553`)
and `CastOrderingCandidates` (`:2141`), used at 111767-111773.
`HINATA_GAMBLE_SEARCHED` and `STOMPY_ORDER_SEARCH` (`HeuristicArm.h:482, 484`) already use them for searched two-way orders, default ON.
Worldfire can do the same. The generic permutation path keeps only the canonical order above 5 casts, and each tried order costs one
`ApplyPlanDirect`, so use a targeted candidate list.

## 8-2 confirmed

I compared the two builders with comments removed (102205-102654 against 109764-110484). Every `CastFromHand` tag, every `Action::Kind` case, the
bucket order and the trailing order tags correspond. The only differences are `rep_sig && !s_human_play_sig` (109988) and the suffix (110403-110465).
- No test, script or unit file sets `MTG_PLAN_SIG_FAST`; the only other mention outside docs is the lockstep script's docstring.
- The 14.4M-signature check is from October and many tags were added since. A later run is recorded in `coin-flip-codex-handoff.md:241`
  (1,395,912 signatures, 0 mismatches). Run the verifier once more just before deleting.
- `ds_on` (108973) also reads `PlanSigFastOn()`; drop that term with the flag.

## 8-3 confirmed, with a number

- 18 battlefield loops and 22 action loops: same counts from my grep.
- **Cost is recorded.** `blood-sun-pipeline.md:2126`: `PlanOpensBreakpoint` is 3.9% self in a perf run of repro fm1. That is one deck's heavy
  repro, not a suite average, but it replaces "not measured".
- **"At least two always run" is an understatement.** With default flags the watcher scans at 112853-112915, the subtype scan at 112961 and the
  creature-watcher scan at 113011 also run on every call, until an early `break`. When bit 9 is still clear, the post-entry block adds more.
- **Limit on the gain.** The node-host loops (147166, 150198-150211) stop at the first plan that opens a breakpoint. The full walks are
  114097 (stops at `MTG_BP_MAXBASE`) and 114981 (every base plan), so 114981 is the one to convert first.

## 8-4 corrected

- **Confirmed ungated:** 115008, 115424, 115430, 115451, 115456, 115495. Of these 115495 cannot run at default settings (it needs
  `MTG_BP_NSKIP_GLOBAL`), so five are live. The values are printed only by the probe.
- **Wrong:** `dupactfold::g_pushed` (107520) is not a hot unconditional write. It runs only when `dup_twin` is set, and `t_twin` is set
  only for positions the fold would have skipped, which are walked only under `MTG_DUP_ACTION_FOLD_VERIFY` (comment at 26844-26849).
- **Right:** `selgate::g_refused` (108537) is ungated, once per refused selection when the red gate is armed.
- The thread-scaling link stays a guess, as the report says. The fix is worth making for tidiness; do not expect a measured gain.

## 8-5 corrected

**Holds.** Default 0, inert under a budget without the second flag, and no tier sets it.

**The evidence for "rejected" is weaker than stated.**
- The quoted result (`records=4607 ... skips=3`) is from the first wiring. The comment at 115344-115350 says so, and says the walker's `Report` is now
  the record site "that matters".
- So the caveat is out of date too: the record site has already been widened. I found no isolated measurement of the present wiring.
- `per-decision-work-census.md` (section "The lever bundle") has a four-flag bundle that includes this one at -9.01% units, against -5.76% for
  `MTG_CAND_DEDUP` alone. The share due to this flag is not separated.

**A better reason to delete it.** The memo cannot know whether *this* node applied a past-the-end rank, so the beam-cut case is not covered (comment
at 115480-115484; `wave-slot-waste-and-the-stale-wave0-mark.md`, "The cross-node memo"). It could skip a slot whose EMPTY was never scored,
which the completeness rule forbids. It also drifts with cache history. Delete on that ground, or measure it once first.

**Also touch:** the second record condition at 150546, comments at 36651, 36703, 41220 and 116505, and the "all" arm in `scripts/lever_sweep.sh:37`,
which would otherwise set flags that do nothing.

## 8-6 and 8-7

- **8-6 confirmed.** The dedup sort starts at 109680, the provider top-K prunes at 110841, diagnostics at 111131 and ordering at 111472, as listed. One
  caution: stages 7-10 are not pure list-to-list steps. They also read `cands`, `state`, `ds_cache`, `pay_store` and the human flags, so
  each extracted function needs those passed in.
- **8-7 corrected.** Searching 104073-111957 for `lockstep twin`, `mirrors Solve`, `twin of` or `twin in Solve` gives 65 lines, not 41.
  The two land resets are the same eight assignments, but the equip one is conditional on `EquipRouteLandDeferEnabled()`; keep that test at
  the call site. The Solve side saves and restores `best` instead of popping a plan, so only the facts and the route lookup can be shared.

## 8-8 to 8-12

- **8-8 confirmed.** The final push (108060) defers its counters until after the grow trace and also bumps `xwearly`, so leave that one as it is and
  use the helper for the eleven variants.
- **8-9 confirmed.** `test/play_cap_coverage_check.py:102` does set the legacy flag, though that check reports NOT RUN without a gitignored artifact.
- **8-10 confirmed.** For all six flags a search of `src test scripts tools docs cmake` finds readers only in `TurnSolver.cpp`; other hits are docs and one
  marker string in the lockstep script. None is a per-job slot. When the stream verifier goes, also remove `s_ds_dupact_clash` (108972) and
  the tag reset at 110809-110819, and keep `dupactfold`'s own use of `land_tie_key`.
- **8-11 confirmed.** The four that go are `aurasortskip`, `plansigfast`, `dsverify` and `rhmemo`.
- **8-12 corrected.** `EnvInt` treats unset and empty the same way as these readers, so that risk is nil. But `MTG_BP_MAXBASE` and
  `MTG_BP_WAVES` also clamp negatives to 0; write `std::max(0, EnvInt(...))`. The same hand parsing occurs outside the region for
  `MTG_BP_SEARCH`, `_DEPTH`, `_SITES`, `_NEST_DISCOVER`, `_W0_SITES` and `_NEST_FANOUT`
  (35226, 36167, 39628, 40939, 40954, 41082), so do them together.

## Not covered

- I did not read all 21 Worldfire order entries in full; I read the passage for most of them.
- History: my `git log -S` queries were too slow, so I stopped them; dates come from docs and comments. I stopped them with
  `pkill -f "log -S"`, a pattern that could also have matched another reviewer's history search running at that moment. If a sibling
  report shows a history query that died early, that is the likely cause.
