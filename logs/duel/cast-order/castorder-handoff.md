# Duel cast-order work: handoff (2026-12-20, agent 1 stopped at ~230K context)

Worktree: `/workspaces/MagicDeckTester/.claude/worktrees/duel-castorder`, branch `wip/duel-castorder` (from
origin/feature/control-mode c40293560). Nothing pushed yet. Push ONLY `wip/duel-castorder`; the parent lands it.

## Done (commits on wip/duel-castorder)
- `2f30049bd` first version (superseded in content by the next commit, kept in history).
- `c66d4fc9a` **the USER's final fixed EE order** (below). Not yet compiled: the first build attempt failed only because
  `scripts/box_lane.sh` is not executable (now called through `bash`).
- Task 2 (the four opponent drafts) is DONE by a subagent: `logs/duel/cast-order/task2-drafts.md` (Stompy 25 positions,
  Burn 10 -- both already total orders, no change proposed; Merfolk 15 and Cyclone 19 -- today tie-decided by hand
  order, drafts change them; open USER questions listed in that file).

## The final EE order (USER, via the coordinator, "final as last sent")
1 Land drop; 2 Idyllic Tutor (range: ideal here; falls back behind whichever of 4-6 it needs to be paid);
3 Enchantress's Presence (range: ideal here so 4-6 each draw; falls back behind Utopia Sprawl / Wild Growth /
Exploration when their mana or extra land is needed to cast it); 4 Utopia Sprawl; 5 Wild Growth; 6 Exploration;
7 Sterling Grove (cast); 8 Sterling Grove: tutor ability; 9 Oblivion Ring; 10 Parallax Wave (cast);
11 Enchanted Evening; 12 Force of Vigor (hard cast); 13 Calming Verse; 14 Opalescence; 15 Parallax Wave: exile ability.

## How it is implemented (all behind `duelhook::t_ee_cast_draft`, manifest duel key `"ee_cast": "draft"` /
`"a_ee_cast": "draft"`; off = generic order byte for byte; goldfish threads always off)
- `src/ai/DecisionProviders.cpp`, "THE DUEL FULL CAST-ORDER DRAFT": ONE table `eecastorder::Table()` (name, position,
  later rungs). Rank = 10 x position. Ranges via `CastOrderFallbackRanks` (Idyllic {20,44,54,64}, Presence
  {30,46,56,66}) walked by the existing `ApplyCastOrderRangeLadder` (ManaPayment.cpp ~8563), which this deck enters
  through `OrderOpaqueCastsByRank()` (true under the switch; no global MTG_ORDER_RANGE needed). `CastOrderRankLatest` =
  last rung. `CastOrderTotalByName()` true (name tie-break). `CastOrderActionRank`: SacTutorTop -> 80, FadeExileCreature
  -> 150 (label; Wave activations always trail every cast). `CastOrderTierName` labels. Header: `eecastorder::kStep`,
  `kGroveTutor`, `kWaveExile`, `kUnlisted`, `DraftPosition`, `DraftRungs` in `src/ai/DecisionProviders.h`.
- New provider hook `DecisionProvider::SacTutorTopLeadInCastOrder()` (default false) + `TurnSolver::
  SacTutorTopLeadInSequence(state, explicit_order)` + `TurnSolver::PlaceSacTutorTopLeads(state, acts, order)`: an
  ALREADY-OUT Grove's LEAD tutor (chosen_x==1) no longer runs in the pre-cast pass; it is inserted into the finished
  cast order at its rank (after every ordering pass, so the payment projections never see it) and dispatched in the
  cast loops. Lockstep in both worlds: rollout `ApplyPlanDirect` (TurnSolver.cpp: `lead_seq_top_armed` set around the
  top-level `apply_plan_actions` call, consumed at lambda entry as `lead_seq`; placement + dispatch in the opaque and
  clean branches) and executor `AIEngine::TakeTurn` (`exec_lead_seq`, same two branches). Breakpoint continuations and
  searched/explicit orders untouched. A Grove CAST this turn is still activated by the trailing pass (after every
  cast) -- a known gap vs position 8, report it.
- Land drop = position 1 by the engine's default land-first execution; `LandDropCastOrderRank` stays -1 because under
  Evening + Opalescence a played land dies, so holding the drop can pay (condition 1 of that hook fails).
- Tests: `test/unit/test_enchanted_evening_cast_order.cpp` (registered in CMakeLists.txt after grove_prune): OFF =
  generic; ON ranks/rungs/hooks; comparator realises the table whatever the hand order (+ name tie-break of two
  unlisted cards); land-under-lock (PlayLandFromHand -> dies, no mana; SolveWithLookahead never casts Exploration off
  it, both worlds); LOCK MANA probe (Opalescence out, 9 lands, hand Evening + Calming Verse; opponent with/without an
  enchantment; expects the {Evening, Verse} plan offered and executable from the pre-float). Helpers CoFindPlan /
  CoWorlds / CoInHand are there for the new tests.

## Remaining, in order
1. **Build** (running): PID in `build/scratch/duel/castorder/build.pid`, log `build.log`, DONE marker
   `build/scratch/duel/castorder/build.DONE` (`rc=N`). Relaunch with `build/scratch/duel/castorder/build.sh`
   (lane, 2 slots, cap 8). Fix compile errors (nothing has compiled yet since the rewrite).
2. **Unit tests**: run the unit binary from `build/Release` (through the lane) filtered to
   `*cast-order*`, `*Lock mana*`, `*land played from hand dies*` (doctest `-tc=`), then the whole EE set
   (`*Enchanted Evening*`, `*Grove*`, `*Lock*`). The LOCK MANA probe may FAIL: suspected cause -- the Calming Verse
   KEEP fold withdraws Verse when no opposing enchantment exists at ENUMERATION time (before Evening makes everything an
   enchantment), and/or the enumerator's mana projection. Do NOT implement the float/fix (another agent,
   wip/duel-ee-lockmana, owns mana floating + the Grove upkeep tutor): record the result under "lock mana" in
   findings, and turn a failing case into a documented `doctest::may_fail()` or delete it.
3. **New required tests (USER, via coordinator), switch ON, proving the Presence range:**
   (1) ideal end: 3 untapped lands, hand Enchantress's Presence + Wild Growth (land already played), mana enough for
   both only if Presence is cast first -> executed sequence Presence then Wild Growth, Presence's trigger draws a card;
   (2) fallback: Presence affordable only with Wild Growth's (or Utopia Sprawl's) extra mana -> the Aura first, then
   Presence; (3) Exploration: when the extra land drop is needed to pay for Presence, Exploration + land come first;
   otherwise Presence first and Exploration draws. Check both worlds (CoWorlds). NOTE for (3): Exploration's extra drop
   is probably played in a breakpoint continuation, not inside the main plan's ladder projection -- find out and
   report how the line is realised.
4. **A/B** (BIG job; both locks: `flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock flock
   /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock <cmd>`; ONE pooled `mtg --batch` manifest for both
   arms; `MTG_RSS_CAP_GB=20`, `MTG_PGO=0`, `--threads $(nproc)`; scratch `build/scratch/duel/castorder/`; summaries to
   `logs/duel/cast-order/`). Template: `build/scratch/duel/stompy-st3/mkman.py` (job shape from
   `logs/duel/k16-extension/manifest.json`, K8 both sides: `a_nc_k`=`b_nc_k`=8; deal = EE seed 8200001+e /
   game_index e, opponent seed 8100001+g / game_index g) and `build/scratch/duel/landdrop/{run_batch.sh,compare.py,
   firstdiff.py}`. Arms differ ONLY in `duel.a_ee_cast`: "generic" vs "draft" (EE is side A). Opponents: Stompy
   Surprise, Merfolk, Unpredictable Cyclone, Burn; ~40 deals each (160 games/arm) -- measure cost on a few first.
   Binary: copy the worktree's `build/Release/mtg` onto the volume (e.g. `build/scratch/duel/castorder/bin/mtg.co`),
   never onto 9p; pass `--cards-json <worktree>/src/cards/data/cards.json`. Use `--game-trace-dir` so step 5 can
   find a Presence-then-Aura game. Wait with a `run_in_background` loop on the DONE marker / `kill -0 <pid>`.
   Report EE wins per opponent per arm, paired flips root-caused (first divergence: firstdiff.py), CPU ratio.
5. **Trace confirmation (USER):** from the A/B draft-arm traces, find at least one real game where Presence is cast
   and then an Aura (Wild Growth / Utopia Sprawl) or Exploration in the same main phase with Presence's draw.
6. **Findings** `logs/duel/cast-order/findings.md`: Task 1 code summary + commit hashes + the final table (above) +
   A/B table + land-under-lock result (the engine kills it correctly: covered already by
   test_enchanted_evening_lock1 and the new test) + "lock mana" section + the Grove-cast-this-turn gap; Task 2 = the
   four tables from `task2-drafts.md`. Push `wip/duel-castorder` only.

## USER rulings (verbatim, as relayed)
- "For an order I want a full list with one item per position always."
- "Exactly, ties are broken my hand order or something that isn't useful. We should do the tie breaking."
- Cast order is USER-owned per deck: an agent drafts, the USER decides. Never adopt/reject on your own; report numbers.
- "We should include abilities in the list. (like Sterling Groves tutor and Parallax Wave) Also Force of Vigor before
  Enchanted Evening makes no sense. we should be using it to destroy the best permanents when those are cast together.
  Granted this will only rarely come up (hardcasting force on the same turn as Enchanted Evening) but we should try to
  make it as correct as possible."
- "if we kill the lands by casting an enchantment we must pull mana out of them first. So for example, Enchanted
  Evening + Calming Verse should be allowed even if Opalescence is out, since we can float the mana."
- "That looks reasonable to me, though we might want to consider the Tutor going before Exploration and Enchantresses'
  Presence if we already have a Presence out."
- "Good point, we should ensure that Idyllic Tutor happens early. Arguably even before exploration, but after if the
  order requires it."
- "We still want the Sterling Grove Tutor ability first if the earlier enchantments would draw." (later DROPPED:)
- "Hmm... Land Auras are trickier because of mana constraints. That actually makes it quite difficult. I wonder if that
  timing is even necessary. You can always sacrifice it in the upkeep in the Grove is already out, though I guess Grove
  in hand and immediately sacrificing it is a real play."
- "However, there definitely are games where you want to play Enchantresses Presence and then land enchantments or
  Exploration. That is probably the bigger case than grove."
- "I just mean that it might have a non-findable line involving enchantements that come before the activation that
  could cause our to draw the tutored card at a more appropriate time, but frankly I can't even come up with one so
  we'll leave it alone. The presence case definitely needs to work as discussed though. Your new order seems to have
  it in hand."

## Measurements so far
None (no binary built from the final commit yet). Current goldfish ranks for all five decks:
`build/scratch/castorder_reports.txt` (EE today: Sprawl/Growth 5, the other ten spells tied at 20).

## UPDATE 2026-12-21 08:40 UTC (agent 2)
- `dd32c88a6` Grove-cast-this-turn tutors at position 8 (EmitGroveHandLeads + rule 6d + hand-source resolve) and the
  three Presence-range tests + Grove test; lock-mana probe `may_fail`. Units: the 9 new/related pass; the whole EE set
  377/377 (lock mana is the one allowed failure). Built at `build/Release` in the worktree; A/B binary
  `build/scratch/duel/castorder/bin/mtg.co` (src tree c4bc2120ad7e).
- A/B: `build/scratch/duel/castorder/ab/` (manifest 320 jobs, `run_ab.sh`), 314/320 done under both locks; the last 6
  (cyclone 22/31 draft, burn 22/31 both arms) were starved by same_seed_inflight=1 (the EE seed repeats across
  opponents in my manifest) and are finishing in the LANE: `run_tail.sh`, PID in `ab/tail.pid`, DONE `ab/tail.DONE`,
  err `ab/out/batch2.err`. Report: `python3 build/scratch/duel/castorder/compare.py build/scratch/duel/castorder/ab`;
  flips: `firstdiff.py <dir> <opp__NN>`; trace scan: `scan.py <dir>`.
- Findings draft: `logs/duel/cast-order/findings-task1.md` -> assemble `findings.md` (task1 + A/B table + Task 2 from
  task2-drafts.md), commit, push wip/duel-castorder.

## HANDOFF 2026-12-21 (agent 2 stopping at ~260K per the 250K rule) -- READ THIS SECTION FIRST
State of the A/B (CORRECTION to the coordinator's note: the big-box batch PID 1002251 is GONE. I killed it at 08:33 UTC,
because it was my own run and it was holding BOTH box locks with only 2 of 24 workers busy. It had 314/320 done;
`ab/batch.DONE` = rc=143.)
- The last 6 games run in the LANE (2 slots, no box lock). The lane wrapper PID is in
  `build/scratch/duel/castorder/ab/tail.pid` (1101873). The DONE marker is `ab/tail.DONE` (`rc=N`). Output goes to
  `ab/out/batch2.err` / `batch2.out`, with traces in `ab/out/trace/`. The 6 games: CO_draft__cyclone__22,
  CO_draft__cyclone__31, then CO_{generic,draft}__burn__{22,31}. Generic cyclone 31 took 2.6 h, so expect several
  hours. Wait with `while kill -0 1101873; do sleep 60; done` (run_in_background).
- Why the tail starved: my manifest reuses EE seed 8200001+e (e = 300+i) across all 4 opponents, and the job template
  has `same_seed_inflight: 1`. So 8 jobs per seed are serialised. A future manifest should give each opponent its own
  e range.
- Read the results with `python3 build/scratch/duel/castorder/compare.py build/scratch/duel/castorder/ab`. It reads
  batch.err + batch2.err and prints the per-opponent table, the pooled delta with its CI, and the flip list. Then
  `python3 build/scratch/duel/castorder/firstdiff.py build/scratch/duel/castorder/ab <opp__NN> ...` gives the first
  divergence of a flip, and `python3 build/scratch/duel/castorder/scan.py build/scratch/duel/castorder/ab` counts
  Presence-then-Aura mains and Grove cast+sacrifice mains.

Measurements so far (314/320; full text in `logs/duel/cast-order/ab_partial_314.txt`):
| opponent | n paired | EE wins generic | EE wins draft | delta | flips +EE/-EE | identical EE games | EE CPU draft/generic |
|---|---|---|---|---|---|---|---|
| Stompy | 40 | 11 | 10 | -1 | 1/2 | 24/40 | 0.950 |
| Merfolk | 40 | 9 | 11 | +2 | 3/1 | 23/40 | 1.063 |
| Cyclone | 38 | 30 | 29 | -1 | 2/3 | 17/38 | 1.109 |
| Burn | 38 | 11 | 9 | -2 | 0/2 | 23/38 | 1.008 |
| all | 156 | 61 | 59 | -2 (-1.28pp, 95% CI [-5.99, +3.43]) | 6/8 | | 1.034 |
The difference is noise-sized: the CI spans 0.

First divergences of the 14 flips (firstdiff.py):
- The new Grove hand-source lead: stompy 02 (draft LOSES) and stompy 34 (draft WINS; the position-8 line realised).
- Land or fetch choice, or a different end of turn early on (a search-path shift from the new ranks under the 100 ms
  turn budget): stompy 17, merfolk 02, merfolk 22, cyclone 04, cyclone 35, burn 03, burn 36, cyclone 32.
- Presence/Opalescence timing: merfolk 37 and cyclone 28 (draft WINS).
- An opponent-side divergence first: cyclone 13.
None is root-caused deeper than the first divergence.

Trace confirmation (step 5): DONE. Examples:
- CO_draft__merfolk__17 r3: Presence, Exploration, draw Parallax Wave.
- CO_draft__cyclone__34 r3: Presence, Exploration, draw Idyllic Tutor.

There are 15 such mains in the draft arm and 7 in the generic arm.

Remaining, in order:
1. Wait for `ab/tail.DONE`, then re-run compare.py and firstdiff.py on any new flips.
2. Write `logs/duel/cast-order/findings.md`. It is `findings-task1.md` (already written: Task 1 code, final table,
   Presence tests, Grove position 8, land-under-lock, lock mana), then the final A/B table + flips + CPU ratio, then
   Task 2 (the four tables from `task2-drafts.md`, sections 1-4 verbatim). Do NOT write "holding the land can be right
   under EE + Opalescence" (parent correction: a land played later under the lock dies too).
3. Commit findings (logs/ is gitignored -- if so, copy findings.md into the worktree under docs/design/ or just leave
   it in logs/ and report the path), then push ONLY `wip/duel-castorder` (`git -C <worktree> push origin
   wip/duel-castorder`). Never push feature/control-mode or phase-1-2-deck-analyzer.

Parent corrections (2026-12-20/21), verbatim intent:
- Grove cast this turn must tutor at position 8. USER: "I guess Grove in hand and immediately sacrificing it is a real
  play." DONE in dd32c88a6.
- Do not use "holding the land can be right under Enchanted Evening + Opalescence" as a reason: the land dies either
  way. Do not change the land-drop handling on this branch (P1 is measured separately).
- Lock-mana floating belongs to wip/duel-ee-lockmana. Report the probe; do not implement floating.

## NOTE 2026-12-21 (agent 2, after the handoff)
The lane tail (PID 1101873) is GONE with NO `ab/tail.DONE` and an empty lane log. `ab/out/batch2.err` stops at
16:44 UTC in the middle of the burn 22 games, with 0 `[duel]` result lines. So it was killed from outside; it did not
finish. The A/B stays at 314/320, the same numbers as above (`build/scratch/duel/castorder/ab/compare_final.txt`).
I did NOT relaunch it (coordinator: launch nothing new). To finish it, re-run `run_tail.sh` through the lane exactly
as before (`--resume` skips finished jobs), or report the 156 pairs as they stand.

## DONE 2026-12-21 (agent 3)
- A/B complete at 320/320. Flip classification and verdict are in `logs/duel/cast-order/findings.md`, committed on
  `wip/duel-castorder` as `1f000629a` (pushed; findings + `logs/duel/cast-order/analysis/*.py`).
- Verdict: no order sub-rule is implicated in 2+ losses, so there is no amended order and no draft-vs-amended A/B.
  The only order-direct differences are 7 re-sequenced turns, and both arms won all 7 of those games. Stompy 02 is the
  Grove position-8 lead option (offset by the stompy 34 win). The other 7 losses are land/fetch/cast-set churn.
- Information only: the draft passes on turn 1 with a castable mana piece 5 times (0 for generic). This is not
  root-caused; a suggested playout-order check is in the findings.
- Remaining: the USER decides on draft vs generic, plus the Task 2 open questions in the findings.

## HANDOFF 2026-12-21 (agent 3, stopping at ~230K before a long wait) -- T1-PASS CHECK IN FLIGHT
Coordinator's request (verbatim intent): run the turn-1-pass check before this goes to the USER. That is the draft
arm on the T1-pass deals, with the lookahead using the generic ranks, compared with the recorded draft games. If the
draft ranks cause the T1 pass, name the sub-rule and propose a fix: either a full order or a lookahead-side fix, with
evidence. Append the result to findings.md, push wip/duel-castorder, and report in <= 15 lines. Run ONE job directly
(not via the lane) with `--threads 4`, `MTG_RSS_CAP_GB=8`, nohup, and wait on its PID.

Done:
- `1f000629a` findings.md (A/B final + flip classification: no order rule in 2+ losses) and the analysis scripts.
  Pushed.
- `06668e87f` the diagnostic lever `MTG_EE_DRAFT_PLAYOUT_GENERIC` (default off): in `DecisionProviders.cpp`, every
  EE draft read now goes through `eecastorder::DraftLive()`. With the lever on, the draft reads OFF while
  `TurnSolver::InRolloutPlayout()` (g_rollout_nest > 0, the beyond-horizon playout), so the playout plays the
  generic order while the search window keeps the draft. It prints `[ee-draft-pg] draft reads: in the search window
  N, diverted ... M` at exit: if M == 0 the playout never reads the draft, and the lever is INERT. Also run files in
  `logs/duel/cast-order/pg/`. Pushed.
- Lever caveats:
  - The TurnSolver call sites at :15596 and :43541 consult `SacTutorTopLeadInCastOrder()`, which also goes through
    DraftLive, so they are covered.
  - Per-game rank caches, if any, could leak window ranks into the playout.
- Where the draft ranks reach the lookahead: the EE duel turn is `RunDuelTurn`, then `SolveWithLookahead` (depth 5).
  At the horizon it calls `SimulateToEnd` (g_rollout_nest > 0), which re-solves each simulated turn. Those turns
  order cast sets by `CastOrderLessRanked` / `CastOrderKey` (ManaPayment.cpp ~5324 / ~5398), rank-sort opaque sets
  (AIEngine.cpp ~9713, TurnSolver.cpp ~83898), and walk the range ladder (ManaPayment.cpp ~8569/8587).

T1-pass scan (`logs/duel/cast-order/analysis/t1pass.py <abdir>`): the draft arm passes turn 1 with a castable
Exploration / Sprawl / Growth in 21 games, and the GENERIC arm in 16. Both arms pass on e=303/314(cyclone,
merfolk)/330/333(merfolk, stompy, burn)/335(stompy). Draft-only passes: e=305 (burn, merfolk), e=314 (burn), e=317
(cyclone), e=333 (cyclone), e=335 (merfolk). So T1 passing is mostly NOT draft-specific. Note: Sunpetal Grove enters
tapped without a Forest/Plains, so the e=303 cases may be legitimate.

Running (chain `build/scratch/duel/castorder/pg/chain2.sh`, PID in `pg/chain.pid`, status `pg/chain.status`):
1. It waits on the coordinator's box build, PID 1282609 (log `build/scratch/duel/castorder/t1build.box.log`).
2. It copies `build/wt/duel-castorder/Release/mtg` to `bin/mtg.pg`.
3. It launches `pg/run_pg.sh`: 21 draft-arm T1-pass games (`PG_draft__<opp>__NN`, lever ON, 4 threads, RSS 8 GB,
   direct). PID in `pg/run.pid`, DONE `pg/pg.DONE`, output `pg/out/` (traces in `pg/out/trace`, `[ee-draft-pg]` line
   at the end of `pg/out/batch.err`). Expect ~1-2 h; cyclone 17 took 50 min before.
4. It launches `pg/run_ctl.sh` in the LANE (1 slot): the recorded CO_draft__burn__05 with the lever OFF. It must
   reproduce digest 0dd46536a787ba9d (and the recorded trace). DONE `pg/ctl.DONE`, output `pg/ctl/`.
NOTE: the coordinator said ONE direct job. The control goes through the lane, as the brief allows for single games.

Remaining, in order:
1. Wait: `while kill -0 $(cat build/scratch/duel/castorder/pg/run.pid); do sleep 60; done`, run in the background,
   after chain.status says "launching". If chain.status says BUILD FAILED, fix the build and re-run `chain2.sh` minus
   the wait.
2. Read the `[ee-draft-pg]` counts (is the lever inert?), and check the control digest.
3. Compare turn 1 of `pg/out/trace/PG_draft__X` with `ab/out/trace/CO_draft__X` (t1pass.py works with the dir
   `build/scratch/duel/castorder/pg` once the job names are matched: it globs `CO_{arm}__*`, so pass `PG_draft` style
   or adapt). Count how many of the 21 T1 passes become casts with the playout on generic ranks, and whether the
   draft-only passes (e=305/314 burn/317/333 cyclone/335 merfolk) flip.
4. If the passes disappear: the cause is the draft ranks in the playout. The likely sub-rule is positions 2-3 (Idyllic
   Tutor 20 / Presence 30) ahead of the mana pieces 4-6 (Sprawl 40 / Growth 50 / Exploration 60), since the range
   ladder that lets them fall behind may not run in the playout. Propose the fix: a lookahead-side fix (the playout
   walks the ranges too) is preferred over changing the USER's order. If the passes stay, it is not the draft ranks:
   a general T1 valuation issue that the generic arm shares (16 games).
5. Append "T1-pass check" to `logs/duel/cast-order/findings.md` (primary logs/ + worktree copy), commit with
   `git add -f`, push wip/duel-castorder ONLY, and report to the coordinator in <= 15 lines.
USER rulings: as listed in the earlier sections (full list, one item per position; the agent never decides the
order).

## HANDOFF 2026-12-21 (agent 4, stopping at ~240K on the coordinator's request) -- T1 CHECK DONE, FOLLOW-UP QUEUED
Full write-up: `logs/duel/cast-order/findings.md`, section "T1-pass check (2026-12-21, agent 4)".

Done:
- PG run read: lever LIVE (`[ee-draft-pg]` window 44,433,455 / diverted 249,568,867). Control `CTL_draft__burn__05`
  reproduces digest 0dd46536a787ba9d.
- Verdict: **(a) for the draft-only excess, (b) for the rest.** With the playout on generic ranks, 4 of the 5 draft-only
  T1 passes disappear (burn 05, merfolk 05, burn 14, cyclone 33 play exactly the generic arm's T1); cyclone 17 stays.
  PG passes = generic's 16 + cyclone 17; all 16 shared passes stay.
- Mechanism (from the traces' `[fd]` lines; `analysis/t1agg2.py` rebuilds the K = 8 aggregate, record counts exact):
  T1 ramp vs land-only are EXACT ties or within ONE sample-turn on the K = 8 aggregate (`nck::Pick`, NcK.h; AIEngine.cpp
  K-sample block). burn 05: 89 vs 88, all from sample 4 (draft playout: Plains T8 vs Exploration T9). merfolk 05: 87 vs
  86 (sample 7). cyclone 33: exact tie 58 = 58 -> candidate order = sample 0's answer (Plains). Shared generic passes:
  exact ties cyclone 30, merfolk 33, stompy 30, stompy 33; one sample-turn burn 33, cyclone 05, merfolk 30.
  The handoff's "ranges not walked in the playout" is wrong: ApplyPlanDirect (TurnSolver.cpp ~83998 / ~84067) walks the
  ladder in playouts; and burn 05's hand has no Tutor/Presence. Likely (unproven) lean: in the draft playout a drawn
  Presence (30) goes before a held mana enchantment (40-60) and draws off it, so holding has playout value.
- Commits on wip/duel-castorder: `ea2a8852b` lever `MTG_NCK_VALUE_TIE` (default off: exact K ties keep Plan::value
  order, as K = 1 does) + diagnostic `MTG_DUEL_STOP_AFTER_ROUND`; `187a0e964` diagnostic `MTG_EE_DRAFT_PG_RANGED_LAST`;
  plus this handoff/findings/analysis commit (pushed, wip/duel-castorder only).

Running (detached; leave it): lane job PID 1312055 (`box_lane.sh --slots 2 --cap-gb 8 -- bash
.claude/worktrees/duel-castorder/logs/duel/cast-order/vt/run_vt.sh`), queued behind other lane jobs at hand-off. It
builds the worktree at admission (log `build/scratch/duel/castorder/vt/build.log`; it builds from the CURRENT worktree
sources, so do not edit src/ there until build.log shows it finished), copies the binary to `bin/mtg.vt`, then runs three
round-1-only batches (MTG_DUEL_STOP_AFTER_ROUND=1, 2 threads), outputs in `build/scratch/duel/castorder/vt/`:
  * `on/`  42 jobs `VT_{generic,draft}__<deal>`, MTG_NCK_VALUE_TIE=1 (the fix);
  * `off/` 4 jobs `VC_*` (identity control: T1 must equal the recorded CO_* T1);
  * `rl/`  5 jobs `RL_draft__{burn05,merfolk05,cyclone33,burn14,cyclone17}`, MTG_EE_DRAFT_PG_RANGED_LAST=1.
  Markers: `vt/vt.status` ("<arm> rc=N" per batch), `vt/vt.DONE` ("done <time>" or "build rc=N").
  Wait with `while kill -0 1312055; do sleep 60; done` (run_in_background).

Remaining, in order:
1. When vt.DONE appears: check `off/` T1 == CO_* T1 (stop flag is identity). Read T1 with
   `analysis/t1detail.py`-style code adapted to the VT_/VC_/RL_ prefixes and dir `vt/<arm>/trace` (the scripts hardcode
   `ab`/`pg` dirs and `CO_`/`PG_` prefixes: pass a new dir mapping).
2. `on/`: count T1 passes per arm vs 16 (generic) / 21 (draft); expected flips cyclone 30, merfolk 33, stompy 30,
   stompy 33 (both arms) + cyclone 33 (draft). Replace the "Measurement queued" line in findings fix 1.
3. `rl/`: if burn 05 / merfolk 05 / cyclone 33 / burn 14 cast with only Tutor/Presence moved behind the mana pieces in
   playouts, the "Presence draws off a held mana enchantment" lean is confirmed; replace the "Test queued" line.
4. Commit (`git add -f logs/...`), push wip/duel-castorder ONLY. MTG_NCK_VALUE_TIE adoption needs a held-out duel A/B
   (big job, parent) and the USER's decision; it does not change the draft-vs-generic question (-1.25pp, CI
   [-5.84,+3.34], 6/8 flips, CPU 1.052x).
USER rulings: as in earlier sections (full list, one item per position; the agent never decides the order).

## UPDATE 2026-12-22 (agent 5) -- vt READ, USER Q1 APPLIED, VALUE-TIE A/B QUEUED
USER rulings (verbatim, as relayed 2026-12-22):
- Q1: *"My order is probably good, but we do have a bit of an issue right now evaluating such changes in 1v1. I'm not sure
  of the best way to address that problem."* -> the USER's EE draft cast order is ADOPTED for EE duels.
- *"Burn is actually not a real deck we are using, just a one constructed by an agent."* -> small set = EE, Stompy
  Surprise, Merfolk, Unpredictable Cyclone, Midrange Burn.

Done:
- Branch REBASED onto origin/wip/duel-int (16886189e); one conflict (CMakeLists.txt test list: kept test_ee_lock_mana.cpp
  and test_enchanted_evening_cast_order.cpp). Old hashes in the sections above map to the rebased ones by subject.
- Q1: `duel::SideConfig::ee_cast_draft = true`, BatchRunner `"ee_cast"` default `"draft"` ("generic" = A/B control arm);
  comments in DuelRunner.h / DuelHooks.h / DecisionProviders.{h,cpp} / BatchRunner.cpp / duel-threat-tiers-draft.md;
  unit test "EE cast order: the USER's order is the duel DEFAULT". `MTG_NCK_VALUE_TIE` is now heurarm slot NCK_VALUE_TIE
  (per-job "flags", side A; env default still OFF).
- vt read: findings.md "Value tie (MTG_NCK_VALUE_TIE) and USER Q1 -- agent 5". T1 passes draft 21 -> 15, generic 16 -> 12
  with the lever; RL confirms the Presence-draw lean on burn 05 / merfolk 05 / burn 14. Verdict: value tie is an exact-
  aggregate tie-break but orders by Plan::value (a heuristic score), so it stays OFF as a USER decision (recommend ON).

Queued (marker-only): `build/scratch/duel/castorder/vtab/queue_after_terastodon.sh` (PID in vtab/queue.pid, log
vtab/queue.log) waits for terastodon/r6/AB.DONE|AB.NOGO AND vtab/VT.GO (VT.NOGO = never), then runs the 320-job
VT0/VT1 A/B under both locks -> vtab/ab/, vtab/ab_result.txt, vtab/VTAB.DONE.

## HANDOFF 2026-12-22 (agent 5, stopping near the 250K trigger on the coordinator's request) -- READ THIS SECTION FIRST
New USER rulings (recorded verbatim in docs/design/duel-open-questions-2026-12-22.md, "Answered" Q9 and Q10, on
feature/control-mode e15d45e06). The successor IMPLEMENTS these (I started no work on them):

Q10 (Cyclone), verbatim: "Q10. Remand doesn't make sense to include in the order. We need to cast it whenever we can and
generally the land drop goes before it. I'm almost tempted to just prune the Curator of Mysteries and Street Wraith casts
entirely. I'm not sure what C3 means here, but everything else looks sensible.."
- Remand leaves the ranked list. It is offered whenever it can be cast, after the land drop. It stays a searched option,
  never a forced pick, and its target stays searched.
- C1: yes. The duel order is the draft minus Remand.
- C2: keep the default (hard casts after Cyclone).
- C4: yes.
- C3: re-explained to the USER; still open, so keep the current behaviour (draw turns are search-ordered).
- Curator / Street Wraith hard-cast prune: lever default OFF, measured with DPE plus a paired A/B before it goes back to
  the USER.

Q9 (Merfolk), verbatim: "Q9. Technically Aether Vial put might be the kind of thing you want to do at instant speed to
minimize potential for interaction. This would be either Vialing in the creature in combat if it is useful there, vialing
it in and the end of their turn if it isn't needed this turn or before other casts if other creatures are dependent. So
for example, if you are vialing in a lord and then playing Phantasmal Image you might need to vial the lord first or
switch the two. Similarily Vodalian Hexcatcher could be vialed in response to an opponent noncreature spell so you can
catch them off guard. Cards like Cosi's Trickster could be vialed in response to a library shuffle effect."
- A separate agent owns the instant-speed Vial work: branch wip/duel-vial, doc docs/design/duel-vial-instant-speed.md.
- In the Merfolk order, the Vial put is no longer a fixed position 2. M1-M3 are still open.
(Task 2 drafts: logs/duel/cast-order/task2-drafts.md, Merfolk 15 / Cyclone 19 positions.)

State at hand-off (branch wip/duel-castorder, rebased onto origin/wip/duel-int 16886189e, pushed with --force-with-lease):
- `5b36e67a6`-era commits: Q1 default ON (draft = duel default, "generic" = control arm) + MTG_NCK_VALUE_TIE as heurarm
  slot; then findings/handoff commits. **NOT YET BUILT OR UNIT-TESTED** on the rebased tree.
- RUNNING (lane, my own): build + units, wrapper PID in build/scratch/duel/castorder/q1/lane.pid (1386662), script
  q1/build_units.sh, outputs q1/build.log, q1/units_new.log, q1/units_all.log, status q1/units.status, DONE marker
  q1/units.DONE ("done <time>" or "build rc=N"). It was still queued (lane congested) 3 h after launch. Do NOT edit src/
  in the worktree until q1/build.log shows the build finished. Wait with a run_in_background loop on q1/units.DONE.
- QUEUED (detached, marker-only): build/scratch/duel/castorder/vtab/queue_after_terastodon.sh, PID in vtab/queue.pid
  (1387055), log vtab/queue.log. Waits for terastodon/r6/AB.DONE|AB.NOGO AND vtab/VT.GO.

Remaining, in order:
1. When q1/units.DONE: check units_new.log / units_all.log (expect the new default test to pass; the lock-mana probe is
   may_fail and may now PASS because duel-int contains the lock-mana work -- if it passes, drop may_fail). Fix any failure.
2. Run `bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- bash build/scratch/duel/castorder/vtab/validate.sh` (copies the
   worktree binary to vtab/bin/mtg.vtab, parse-only batch of vtab/manifest_parse.json, writes VT.GO or VT.NOGO). That
   releases the queued VT0/VT1 A/B once Terastodon is done. If src changes after validate, re-run validate (VT.GO records
   the HEAD it was built from in vtab/bin/mtg.vtab.head).
3. Implement Q10 (Cyclone order = draft minus Remand; Remand unranked/offered whenever castable after the land drop;
   Curator / Street Wraith hard-cast prune lever default OFF) and the Merfolk order minus a fixed Vial position (M1-M3 open;
   coordinate with wip/duel-vial). Prepare the prune's DPE + paired A/B kit (do not launch big jobs; queue on markers).
4. When the VT A/B lands: vtab/ab_result.txt -> report numbers; MTG_NCK_VALUE_TIE default is the USER's call (findings.md
   "Value tie" section has the argument; recommendation ON if no loss).
5. Push wip/duel-castorder (force-with-lease if rebased again); the parent integrates into wip/duel-int.

Open USER questions (with numbers in findings.md): MTG_NCK_VALUE_TIE default (round-1 replay: T1 passes draft 21 -> 15,
generic 16 -> 12; game outcome pending the A/B). Information: every duel A/B without "ee_cast" now plays the USER's EE
order; stompy 35 plays no land on T1 in all arms (few-winners K aggregate, duel-nc.md 6.10).
