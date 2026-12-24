# Line-payer step 1a (count-only probe, float-aware): handoff (2026-12-24)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/line-payer`, branch `wip/line-payer-20261224`. Plan:
`docs/design/line-payer-plan-2026-12-24.md`. Step-0 report: `logs/line-payer/step0-probe-report.md`. Step-0 handoff
(design, hook sites, helper scripts): `logs/line-payer/step0-handoff.md`. The previous agent handed off at ~266K context.

## Done (commits)

- `4cc2201f1`: step 1a probe, first iteration.
  - **Float stage** in `src/ai/LinePayProbe.cpp` (`EnumerateFloat`), tried per cast only after every hold-out
    option failed. The DFS is staged: stage 0 = payer choice + hold-outs (step 0), stage 1 = float. Moves, in order:
    1. stash 1 or all floating units of one colour, then pay;
    2. pre-tap one source for one face (`ApplyEnginePreTap`), then pay;
    3. pre-tap + stash one unit of a colour the pre-tap made;
    4. a fed conversion (filter land, Signet) fed by one plain pre-tap first.
    Caps: 24 options, 64 payer calls per cast. Dedupe by `Key` across both stages. The last cast of a line also tries
    float moves when the plain payer fails (`last_float`). `MTG_LINEPAY_PROBE_FLOAT=0` gives step 0's enumeration.
    All moves use the payer's mechanics: `ApplyEnginePreTap` (ManaPayment.cpp), MakeLineKeepOption's stash arithmetic,
    `TapForCostDirect`. No `manaoracle::*` call. Legality comes from a new export, `EnginePreTapOfferFor`
    (ManaPayment.cpp, after `ApplyEnginePreTap`). It mirrors `ApplyPreTapImpl`'s choice: the engine untapper projection
    for `untap_target_land` (Arbor Elf), `HumanPreTapOfferFor` otherwise. It is declared locally in LinePayProbe.cpp,
    NOT in ManaPayment.h, so editing it does not rebuild every includer. SacAction routes are excluded (MTG_LKR_NO_SAC_ACTION's rule).
  - **Summed bound fix**: `Transfer(..., restore_removed=true)` in `RestBound` puts back a permanent of ours that left
    between two casts (Natural Order's sacrifice). The arrival-aware tightening (Sol Ring paying its own cost) was NOT
    done. The step-0 `PrefixBound` diagnostic was removed.
  - **Mana snapshots**: `SnapCopy` copies GameState with the three libraries swapped out (std::swap with an empty
    Library, restored in an RAII guard). `MTG_LINEPAY_PROBE_FULLSNAP=1` copies everything.
    `MTG_LINEPAY_PROBE_SNAPCHECK=1` pays both the full and the stripped board and counts mismatches.
  - **Hook-B gap diagnostic** (`GapAt`): on a miss, the first line-keep payment whose result is not among the
    enumerated options on its own recorded board, with line-keep's taps and float against the payer's
    (`gap_*` JSON fields). Counters `B gap` / `B nogap`.
  - JSONL caps are now separate for A and B (4000 each per job@ctx).
  - `logs/line-payer/classify_b.py`: classifies the B misses from the JSONL.
- `d2d03db73` (WIP, built as `build/scratch/line-payer/mtg.probe1a2`, NOT yet measured): float moves 5 and 6.
  - 5: feed + conversion + stash one unit of a colour the two pre-taps made.
  - 6: conversion fed by another conversion that is fed by a plain pre-tap (a Signet chain).
  Both target the remaining misses (below).

## Measurements (iteration 1 = `4cc2201f1`, binary `mtg.probe1a`; scratch `/workspaces/MagicDeckTester/build/scratch/line-payer/`)

Corpus: `corpus.json` (13 decks x 40 games, seed 7310001), 28 threads, `MTG_PGO=0`. Script `run_1a.sh`, outputs
`c1a.{base,off,on,nofloat,fullsnap}.{out,err}`, `c1a.on.jsonl`, `snapchk.*`, `oracle1a.*`.

- **Byte-identity: PASS.** `mtg.base` (pre-probe), off, on, nofloat and fullsnap give identical played / avg / digest /
  units for all 13 jobs (`c1a.*.dig`). The quick set (`q1a.*`) also matches.
- **Snapshot soundness:** SNAPCHECK on 13 x 10 games: 2,250,113 checks, **0 mismatches**.
- **CPU** (user s / wall / max RSS KB):

  | arm | user s | wall | RSS |
  |---|---:|---:|---:|
  | base | 648.2 | 35.1 | 2.79M |
  | off | 644.6 | 35.0 | 2.75M |
  | on | 802.2 (+24.4% vs off) | 43.0 | 2.67M |
  | on, FLOAT=0 | 759.1 (+17.8%) | 40.0 | 2.71M |
  | on, FULLSNAP | 838.7 (+30.1%) | 46.6 | 2.67M |

  - Lighter snapshots save 36.5 s (fullsnap -> on), about 4.4 points of the overhead.
  - The float stage costs 43 s (nofloat -> on). Hook A's time goes from 42.1 s to 80.6 s, mostly in proving
    exhaustion: 6.4M of A's 10.5M payer calls are float calls.
  - Step 0 ran the flag on at 797 s.
- **Hook B** (search):

  | | step 0 | iteration 1 |
  |---|---:|---:|
  | greedy strands | 15,965 | 15,965 |
  | realised | 12,850 (80.5%) | **15,860 (99.34%)** |
  | of which via float | n/a | 3,001 |
  | same end board | ~12,730 | 15,443 |
  | misses | 3,115 | **105 (0.66%)** |

  - All 105 misses are enumeration gaps (gap 105, nogap 0): bruna 60, nivmizzetcombo 45.
  - FLOAT=0 reproduces step 0: 12,859 realised, 3,106 misses.
  - Real play: 6 of 6 strands realised (step 0: 5 of 6). The niv filter-land real miss is now realised via float.
  - Hook-B cost: 6.4 s, 333,744 payer calls (98,250 of them float).
- **Remaining misses, classified** (`classify_b.py c1a.on.jsonl`; 62 of the 105 are in the sampled JSONL):
  - bruna: Skycloud Expanse (a filter fed by Sol Ring's {C}) plus a choice of which unit stays floating. For example,
    Troyan {1}{U}{G}: line-keep leaves W1 G1 C1, the payer leaves W1 G2. Somberwald Sage's creature-only {G} cannot pay
    Open the Armory's {1}, so the {C} must stay. Move 5 targets this. Signatures: Troyan x24, Somberwald Sage x12,
    Bruna x4.
  - bruna: line-keep taps Troyan's big-spell-only {G}{U} (restricted, so it cannot be pre-tapped) or an Azorius
    Chancery karoo instead of Botanical Sanctum / Forest, and leaves {W} floating for Glittering Wish. Cards: Mythic
    Proportions, Almost Perfect, Indrik Umbra, Eldrazi Conscription. Expressing this needs a hold-out plus control of
    which surplus unit remains. NOT covered by moves 5 or 6. Candidate: hold-out x stash of a payer-made surplus colour,
    or a restricted-pool pre-tap (the payer has none today, by design).
  - niv: Izzet Signet {3}{U}: line-keep taps 3 Signets + Sol Ring and floats {U}; the payer taps 2 Signets + Sol Ring.
    A Signet chain; move 6 targets it.
- **Hook A** (search, iteration 1, against step 0):

  | | step 0 | iteration 1 |
  |---|---:|---:|
  | drops | 745,612 | 745,612 |
  | single | 257,877 | 257,877 |
  | root-infeasible | 262,711 | **253,441** (bound fix; 14,086 bound proofs used a restored source) |
  | realised | 42,753 | **67,180** (29,177 via float) |
  | exhausted | 182,271 | 167,057 |
  | capped | 0 | **57** (new; cap 3000 payer calls) |

  - FLOAT=0: 43,769 realised (the bound fix alone adds ~1,000).
  - Real play: 103 drops; **2 realised** (both via float), 33 root-infeasible, 45 exhausted, 23 single. Step 0
    realised 0. One of them: stompy gi1 T4, Llanowar Elves > Natural Order > World War Hulk, the oracle's APPLY-DROP
    that step 0's bound refused, now realised by pre-tapping Fyndhorn Elves + the bound fix.
- **Oracle cross-check** (`oracle_xcheck.py oracle1a.err oracle1a.on.jsonl`, 6 decks x 20 games): 137 probe events on
  oracle applies, 119 paired.
  - Realised against a pure PHANTOM: **0**. Realised against pure APPLY-DROP: 2 of 2 (five_colour gi6 and stompy gi1).
  - Realised against mixed classes: shades gi13 (APPLY-DROP-ORDER/PHANTOM). Pairing is ambiguous: the sibling plans
    differ by Exsanguinate's X. Not judged a contradiction; worth one check.
  - Exhausted against APPLY-DROP: 0. The remaining singles are five_colour gi17 (the payer refuses a payable single
    cast, Deathrite) and bruna gi1 (the auraswap activation case).

## Extra-search sites (for the USER list; probe-only so far)

1. Hook A: the backtracker at an applier mana drop. In search, 82 drops per 1k applies. 10.5M payer calls, 80.6 s over
   the corpus (about 10% of CPU). Most of the cost is exhaustion proofs.
2. Hook B: the backtracker at a line-keep strand, 6.4 s.
3. Inside both: the float stage. 6.5M calls. It fires only after the hold-outs fail at a cast node.

In step 1b only (1) and (3) would be live: the backtracker replaces line-keep. Its cost is then the real cost of the
change; the probe's other cost (recording) shrinks with the lighter snapshots.

## Running jobs

- **PID 836677**: `run_1b.sh corpus.json c1b 28` with binary `mtg.probe1a2` (commit `d2d03db73`). Arms: off, on, then
  the oracle cross-check. Outputs: `c1b.{off,on}.{out,err}`, `c1b.on.jsonl`, `oracle1a2.{out,err}`,
  `oracle1a2.on.jsonl`. **DONE marker `c1b.DONE`.** About 3-5 min total. This is an agent experiment, so it can be
  stopped freely. Identity check: compare `c1b.{off,on}` digests against `c1a.base.dig` (strip ms= / cpu=).

## Remaining steps, in order

1. When `c1b.DONE` exists, read the results:
   - identity: `c1b.off` and `c1b.on` digests equal `c1a.base.dig`;
   - hook-B misses: the summarize snippet in step 0's handoff, or `summarize.py c1b.on.err ctx`;
   - classification: `python3 logs/line-payer/classify_b.py <S>/c1b.on.jsonl`;
   - CPU against `c1a.on` (802.2 s);
   - `oracle_xcheck.py <S>/oracle1a2.err <S>/oracle1a2.on.jsonl`.
2. If bruna's hold-out-surplus misses remain (expected), decide: either add a "hold-out x surplus-colour stash" move,
   or classify them as needing payer-side surplus control and leave them. Watch CPU: the float stage is already
   +43 s, mostly in exhaustion proofs. A cheaper ordering, or a tighter bound before the float stage, would help
   step 1b.
3. Optionally, an arrival-aware bound (sources that enter mid-line cannot pay earlier casts). Not done.
4. Write `logs/line-payer/step1a-report.md` (`git add -f`), covering:
   - hook B miss rate and the classification of every remaining miss;
   - hook A real against search;
   - CPU;
   - byte-identity and snapshot check;
   - oracle cross-check;
   - every extra-search site with its firing rate and cost (USER asked for this list);
   - what step 1b needs.
   Update the plan's Status section.
5. Step 1b inventory, to put in the report (line-keep paths it would delete, ManaPayment.cpp unless noted):
   - `LineReducerKeepHold` (~12998-13560): the hold-out repair, then the oracle table (`manaoracle::MinimalPayments`
     + `MakeLineKeepOption`, ~12700). This is the payer's only oracle use.
   - Its gate in `TapForCostSharedCore` (~14783-14840: `lrk`, `PayHoldingSet`, `MakeLineKeepOption`).
   - `LineKeepPlan`, `LineKeepCritGate` (~12801), `LineKeepCritLaterAuraHostUp`, `LkrFloatAlonePays` / `LkrFloatExitExactOn`,
     `LineKeepRockFor` / `PutLineKeepRock` (~12508), and the LineSeqRest walk (`LineSeqRestPays*` ~15329-15640;
     check its other users first).
   - Flags in `EngineFlags.h` ~584-991: MTG_LINE_REDUCER_KEEP, _KEEP_ALL, _KEEP_ROCK, _KEEP_CRIT(_MULTI/_FILTER),
     _KEEP_SUSPEND, _KEEP_RITUAL, _KEEP_SEQ_WALK, MTG_LKR_*.
   - The binding side: `LineKeepBound` (TurnSolver.cpp:82748, its callers at 13997 / 15090 / 17269 / 85768), and
     `g_line_keep_bound` / `g_line_unpaid_cost` / `g_line_reducer_credit`. The backtracker needs the line itself; the
     applier has it.
   - Also MTG_LINE_SPARE_* and MTG_PAY_EXCESS_RELEASE (EngineFlags.h ~584-618, 1262). Each is deleted one at a time and
     measured.
   - The 3,035 `last` firings (line-keep protecting an activation or a later phase, not a recorded cast) must be looked
     at before deleting.
6. Commit, push `wip/line-payer-20261224`. Never push `phase-1-2-deck-analyzer`.

## USER rulings (verbatim, from the brief)

- "My more than native just means that I was recognizing the lack of convergence under native previously. I'll let you
  decide what was causing it and work from there. So essentially I want any compromises on performance to be well-used
  to significantly speed up convergence."
- "a full line payer does not replace smart payment on smaller lines. This is especially true for the non-clairvoyant
  player using the viewer and non-clairvoyant 1v1 play"
- "Most cases we want to be solved without any extra search." and "If there are ordering issues I think we can take
  those up explictly. I don't want to search every order."
- The mana oracle stays a separate implementation: the payer must not reuse oracle code.
- "With the extra search I think it could be okay under some circumstances, but I would want to review them because we
  want to keep this to a minimum." So list every extra-search site, with its firing rate and cost, in the report.

## Repo rules reminders

- Build: `bash scripts/box_lane.sh --slots 2 -- ./build.sh`. Write the rc file in the same foreground command; do not
  background with `&` inside a background call.
- Quick syntax check without a build: the compile command from `build/compile_commands.json` plus `-fsyntax-only`.
- One big engine process at a time. PIDs 313252 and 2570806 belong to other work; leave them alone.
- No `timeout`, `pkill -f` or `pgrep -f` in waiters. Wait on PIDs with `kill -0` loops.
