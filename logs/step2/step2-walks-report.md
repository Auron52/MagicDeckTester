# Step 2.0 -- the enumerator's payability walks ask the one applier (`MTG_LINEPAYS_WALKS`)

Branch `wip/step2-walks-20261227` (from `wip/step2-scope-20261227`). Default OFF. Flag-off is byte-identical
(25 decks x 12 games: every digest and every unit count equal to the census1227 binary).

## What is built

`lpwalk::Route` sits at the top of the three enumerator walks (`SubsetPayableSequential` = SPS,
`SubsetPayableWithFilters` = SPWF, `SubsetPayableAsExecuted`). Inside `EnumeratePlansCoreOnBoard` only (outside
it, and inside an apply, a Solve, human play, a deferred Karoo branch, or a trial, the native walk answers), the
verdict comes from `LinePaysWalkRoute`: the subset applied as a plan on a scratch board through
`ApplyPlanDirectLinePay` (the engine's own order chain, the line payer live). Yes = no cast drop and no
activation drop (the mana oracle's own sinks, `g_play_dropped_cast_sink` and `g_act_drop_sink`). A yes/no verdict
on a plan the enumerator already produced: no search branch, no cast-order enumeration. Under the NC guard, a
trial that consumed hidden information answers nothing (the native walk does). Memoised in the walks'
cross-enumeration memo (`SpsCrossEnumMemo`, salted apart). The order deciders (`PayableCastOrderCoreImpl`,
`OrderPaysSequentially`, `SeqWalkFixedOrder`) and `Solve::consider` are untouched.

Modes (value-carrying flag):

| mode | meaning |
|---|---|
| 0 | off (default) |
| 1 | FULL: the trial answers every routed walk (rescues AND vetoes) |
| 2 | native first, trial only where it refused (rescues only) |
| 3 | SHADOW, diagnostic: the trial runs, the native verdict is kept |
| 4 | CONFIRM: native first, trial only where it admitted (the applier vetoes the walk's phantom yes) |

Cost cuts in place: the walk's own sound supply pre-test (`SpwfProvablySupplyShort` / `SeqWalkProvablyShort`) runs
before a trial (cut 1.56M of 2.46M trial candidates on the cmp5 probe); FAIL-FAST (the trial stops at its first
cast drop, `MTG_LINEPAYS_WALKS_FAILFAST`, default on); a warm per-thread scratch board and the enumerated board as
the applier's rewind entry (two GameState allocations fewer per trial); optional pricing
(`MTG_LINEPAYS_TRIAL_UNITS`, default 0).

(Sections below are filled in from the measurements.)

## CPU: where the trial's cost goes

| probe | arms | result |
|---|---|---|
| ab1 (v2, 25 decks, 8000 games, 32 threads) | off vs FULL, no pre-test, no fail-fast | net +5 turns (4 faster, 9 slower); CPU +40.2% total; EDF +189%, Jumbo +154%, Sea +153%, AA +97%, Beasts +84%, Hinata +57% |
| cpu1 (v4, 8 decks x 48, 32 thr) | FULL / native-first / no fail-fast / 2 units per trial | +70.6% / +92.3% / +77.1% / +37.2% (Jumbo still +180%) |
| cpu2 (v5, +pre-test) | FULL; SPS-only | +25.3% (EDF +76%, Beasts +36%, Jumbo +31%, AA +30%); SPS-only +18.2% (EDF +47%) |
| lp1 (v6, cmp5 = 5 decks x 24, 1 thread, arms concurrent) | SHADOW | +133.7% CPU, **every digest identical** (the trial leaves no trace on play); trial_ms 277.6 s = the whole excess; 1.80M trials at ~154 us |
| lp2 (v7, cmp5, 1 thread, concurrent) | FULL | +35.7% (EDF +62%, Jumbo +46%, Beasts +42%, AA +21%, Sea +20%) |
| lp2 (v7) | CONFIRM | **+14.7%** (EDF +31.1%, Sea +14.4%, Beasts +11.3%, Jumbo +10.8%, AA +8.2%); 134K trials, 86% confirm the walk, 14% veto |

The excess is the trial itself (the shadow run proves it: identical play, CPU = trial time). A trial is the full
apply: the engine's order chain (`PayableCastOrderCore` -> `SeqWalkFixedOrder` / `OrderPaysSequentially`, i.e. the
walks themselves), `BatchPrepayMainCasts`, two board copies (one removed in v7), the memo key, and the fail-fast
unwind (~13% of a trial's samples). ~150 us against a walk's ~10-20 us. The memo hits ~20-27%.

## CMP (cmp5, v5 then v7): the trial against the native walk, per walk kind

v5 (before the companion fix): SPWF both-no 2.02M, lp-only 201K, native-only 26.6K, both-yes 132K; SPS both-no 341K,
lp-only 4.1K, native-only 294, both-yes 986. The lp-only (trial yes, walk no) SPWF verdicts were dominated by
**Kaheera to hand on T1**: the applier's CompanionToHand branch dropped an unpaid {3} fee with a bare `continue`, so
neither the trial nor the mana oracle saw a drop. v7 reports it (and v8 an equip that neither attached nor was
attached); lp-only fell to ~43K. v7's CMP still shows BOUND-VIOLATIONs (the pre-test says short, the trial pays) on
Beasts T3 {Chariot of Victory x2 + equips, Arbor Elf, Utopia Sprawl}: an equip drop the v7 build still could not see.

## Play A/B at play settings (v8, chain8: ab.json, 25 decks, 8000 games, seed 8910001, 32 threads, MTG_PGO=0)

Flag-off identity: ab8.off digests equal ab1.off on 25/25 jobs.

CONFIRM (mode 4): CPU **+5.6% total**, but **EDF +56.9%, Jumbo Cactuar +29.1%** (over the +25% kill line);
Treasure Hunt +18.5%, Wellwisher +17.7%, Sea +14.5%, Beasts +12.3%, others within about +/-9%. Play: **net +14 turns
(2 faster, 16 slower)**, most of it **Maze's End +13 (1 faster, 14 slower)**; Hinata +1, Walls +1, EDF -1.
FULL (mode 1): CPU **+54.9% total**, net +3 (5 faster, 8 slower). Stats: FULL 78.7M trials, 6,913 s of trial time;
CONFIRM 3.94M trials, 549 s.

Neither mode meets the bar: both fail the CPU kill criterion, and CONFIRM is net worse in play (Maze's End).
The Maze's End slower games are not yet checked at --depth 8 --budget-ms 0 (`/workspaces/MagicDeckTester/build/scratch/step2-walks/ab8.m4.moved.tsv`).
Default stays OFF; no walk deletion.

## Handoff 2 (2026-12-27 evening): uniform drop reporting, reuse ceiling, confirm-mode soundness

### Uniform activation-drop reporting (commit 7dbc97e60; reporting only)

`ReportActDrop(state, a, why)` (TurnSolver.cpp, next to NoteGraveyardReturnDrop) names a declared activation the applier
did not make to the per-drop sink (`g_act_drop_sink`) and the act-drop audit, whenever either reader is armed.

| | kinds that reached the per-drop sink when the oracle / a trial armed it |
|---|---|
| before | GraveyardReturnAbility, GraveyardExileAbility (mode 3 only), ActivatePermAbility (unpaid / tapped, top level only, via the CAST sink), PutFromHandAbility (top level, via the cast sink); this branch had added CompanionToHand and Equip (unpaid). UntapCreature, ActivateUntap and a dead PermAbility source reported only under MTG_ACT_DROP_AUDIT. |
| after (28) | SacCreatureOutlet (both forms), Channel/Transmute, ActivateRevealTop, ActivatePod, GraveyardExileGrow, TapMillToughness (single source), PharikaExile, BronzePut, BankManaTap, Eternalize, Unearth, ActivateBlink, ActivatePermAbility (every reason, nested continuations too, except a morph the lead flips already turned up), ActivatePump (every failure), UntapCreature, ActivateUntap, GraveyardExileAbility (all modes), GraveyardReturnAbility, CompanionToHand, GraveyardPlayAbility, AnimateLand, TapForTokenPay, AttachAllEquipment, PutFromHandAbility (nested too), AuraSwap (single swap and the chain's first link), Equip (unpaid, or its target no longer a creature), GarthActivate (trailing and in-sequence), Suspend (cost unpaid). |
| not applicable (no cost to pay) | ComboRoute, AttachAllFreeEquipment, JitteModeAbility, ActivateLoyalty, the mass mill, SacForMana (a mana ability), the Vial put. |

Also found and fixed (reporting only): `ApplyRewind` did not rewind `g_act_drop_sink` on a line-payer restart, so an
abandoned attempt's activation drops stayed in the sink (the oracle read drops the realised attempt never made).

Flag-off identity: v9 vs v8 digests equal on ident.json (25 decks x 12). (8000-game check: chain9 `ab9.off` vs `ab8.off`.)
8000-game flag-off identity: `ab9.off` (v9) digests == `ab8.off` (v8) on all 25 jobs.

Census movement it causes (flag off, light set, `c8-off-light` -> `c9-off-light`; the NEW baseline is c9-off-*):
APPLY-DROP 36 -> 171 (+67 regressions at common decisions, 0 fixed), APPLY-DROP-ORDER 39 -> 49, PHANTOM 6772 -> 6991,
ORACLE-GAP 72 -> 53 (6 fixed), ENUM-GAP 145 -> 145. Every new flag is a silent drop the oracle could not see before:
Beasts Kaheera companion fee (702) and Migloz pump (336) unpaid; Wirewood Lodge (UntapCreature) "tapped" / "noTap" in
Elves (80), Wellwisher Elves (92), Selesnya Lifegain (34); Imperious Perfect unpaid (7); Siege-Gang Commander outlet
"gone" (4). These are real enumeration-vs-execution divergences the redesign must close, now visible.

### Reuse of the trial's result board: measured ceiling (MTG_LINEPAYS_REUSE_PROBE, cmp5, 2 threads)

Both sides key at the same point of the apply (ApplyPlanDirectBody, before the main action loop, land played) on
BuildDedupKey + the actions:

| mode | trials | yes | trial_ms | later applies keyed identically to a yes-trial (root / nested) |
|---|---|---|---|---|
| 4 CONFIRM | 134,125 | 107,861 | 30,900 | 64,910 / 36,800 (94% of yes-trials have a matching later apply) |
| 1 FULL | 525,191 | 118,227 | 90,322 | 66,117 / 38,400 |

So in CONFIRM most of the trial's work is a duplicate of an apply the search makes anyway (ceiling: ~3/4 of the excess),
while in FULL the yes-trials are 22% of trials and the cost is dominated by "no" trials (315K fail-fast) that no later
apply repeats: reuse alone cannot bring FULL mode under +25%.

Why it is NOT implemented in this handoff (exactness): the match is mid-apply, not at a function boundary. The trial's
entry is the enumerated board with the land already played and a bare probe plan; the search's apply enters on the
pre-land board with the emitted plan (land_to_play, pins, land_search_act_slot, breakpoint_actions), through the
attack-release wrapper, and with its own output channels (bp_capture, passive events, g_bp_* report globals) and work
meters that folds read afterwards (pofold harvest, etbc/stf witnesses read budget->Used()). An exact reuse must (a) key on
the full board + the full plan + every context global the remainder reads, (b) snapshot the trial's END board and every
output it would have written, and replay them (work counters via workctr::IncReplayed, as SpsCrossEnumMemo does), and
(c) cope with the line payer's restart loop (a restart re-enters the body from the top). A design for a successor:
`docs`-level note in the handoff file.

### Slower games at --depth 8 --budget-ms 0 (mtg.r10, 18 games slower in ab8 m4 or m1)
17 of 18 recover in both CONFIRM and FULL. Not recovered: Maze's End gi 266 (m0 T6, m4 T7, m1 T7). Maze gi 4 (the
confirm-mode example) recovers at d5 b0 and d8 b0 and is not caused by the trial's billing (MTG_LINEPAYS_TRIAL_NOBILL) or
by routing inside an apply; its vetoes (MTG_LINEPAYS_WALKS_TRACE=4) are drops the applier really makes. Details and next
tests: logs/step2/step2-walks-handoff2.md.

## Handoff 3 (2026-12-27 night): soundness first, the cheap refusal, the activation-only ENUM-GAP

Rebased onto origin/phase-1-2-deck-analyzer 4df8cc9d7 (batch 9, payer strands: activation payments as line records,
MTG_LINE_PAYER_ACTS) with no conflicts. Flag-off identity against the landed batch-9 binary: see "Identity" below.

### Maze's End gi 4 (seed 8910005, d5 b20: off T5, CONFIRM / FULL T6) -- not a false "no"

* Memo hypothesis REFUTED: with the verdict memo bypassed (`MTG_LINEPAYS_WALKS_NOMEMO=1`, new diagnostic) CONFIRM and FULL
  still win T6. (The game-scoped memo key already carries every library in full, `spsx::LibSig`.)
* Every trial of the game runs inside a ROLLOUT (`rnest=1`, `MTG_LINEPAYS_WALKS_TRACE` on turns 2-5; none at the search's
  own nodes): 17 on T4, 4 on T5, all on `{X, Maze's End activation}` subsets that the applier really drops (the
  activation unpaid after Guild Summit's ETB, or `noTap`). They are vetoes of real phantoms inside the beyond-horizon
  playout (the permitted greedy), which changes the playout's pick and so the root's estimate at a finite budget. The
  game recovers at d5 b0 and d8 b0 (handoff 2), i.e. it meets the d8 b0 bar. Not caused by billing (NOBILL), routing
  inside an apply, the memo, or activation-only verdicts (`MTG_LINEPAYS_ACT_DROP_OK=1`, new diagnostic: still T6).

### Maze's End gi 266 (seed 8910267, d8 b0: off T6, CONFIRM / FULL T7) -- the veto of activation-only drops, fixed

* Play first differs at T4 (off: Boros Guildgate + Maze's End activation, fetching Baldur's Gate; CONFIRM: the land only).
  No trial runs on T2-T5 boards; all 257 run on T6 boards inside the T4 search (`rnest` 0 and 1), and CONFIRM vetoed
  every one (0 yes): `{..., Maze's End activation}` -> `Maze's End (activation)` unpaid (a few `noTap` on doubles).
* SHADOW mode (trial runs, native verdict kept) wins T6: the trial leaves no trace; the verdict is the cause.
* The vetoes are TRUE drops (trace with drop reasons, v12): e.g. `{Exploration, Guild Summit, Maze's End act}` off
  Rakdos, Boros, Baldur's Gate and two Gond Gates: "Maze's End's ability costs {3}; only 2 mana available" -- 6 mana
  for a 7-mana subset; the native walk's yes was a phantom.
* But the phantom is a DISTINCT payable cast line: the declared activation shapes the casts' own choices (Guild Summit's
  pay-first Gate count holds the Gates the activation would spend), so its realisation is reproduced by no other plan
  on the menu, and vetoing it loses the line. Proof: with activation-only drops (act sink, or the cast sink's
  "<card> (activation)" names) answering YES (`MTG_LINEPAYS_ACT_DROP_OK=1`), CONFIRM and FULL both win T6 (25 trials,
  25 yes).
* Fix: `MTG_LINEPAYS_ACT_DROP_OK` is now DEFAULT ON under the trial (=0 restores the strict veto). The trial vetoes a
  subset only when a CAST of it drops. Same rule as the census's (item 3 below). Not yet re-measured on the 18 d8slow
  games or the A/B (needs the next build).
* Also in: Guild Summit's searched ETB count is pinned to N = 0 (decline) in the trial's probe (an unpinned cast
  resolves at the provider's default and answers for one clone only). It did NOT change gi 266 by itself (still T7).

### Item 3: the activation-only ENUM-GAP (unit test_mana_oracle.cpp:915)

`EnumGapPlan` (ManaOracle.cpp): when no full realisation of the gate-refused plan exists and the engine's own apply pays
every cast but drops activations, the plan less those activations (each removed once, by the card name in the drop
text) is judged instead -- an ENUM-GAP exactly when that reduced plan is nowhere on the menu or in the enumeration, as
the silent skip used to give. The test's expectation is unchanged. (Unit run pending: the post-rebase mtg-test rebuild.)

### FULL mode's CPU: the two routes the parent asked to compare

**Route A, a cheap refusal before the trial (`MTG_LINEPAYS_CHEAP_NO`, built; 1 refuses, 2 shadow-verifies).**
`LinePaysColourShort` (TurnSolver.cpp, after `SpwfProvablySupplyShort`): the SUMMED bill of the subset, paid by the payer
itself (`TapForCostDirect`, colour-exact) from a copy of the enumerated board, with the subset's own arrivals credited
as wild floating mana (any colour, `{C}` included). The arrival credit is exactly the supply terms of the walk's
existing sound bound (`SpwfProvablySupplyShort` now reports them through an optional `out_credit`: land-Aura bonuses,
devotion and scaled growth, an untapper's lands); where that bound bails (a member it does not price) the refusal
bails too, and it also bails on any member that is not a hand cast, a ritual, a mana-permanent cast, and any cost not
stated as mana (alternative / free / evoke / convoke / delve / emerge / phyrexian / twobrid / Soulfire / surge /
spectacle / madness / kicked / adventure / bestow / face-down / replicate / splice). Soundness argument: paying the
casts one at a time in any order from that board spends disjoint untapped sources and floats, so a sequence that pays
them all pays the sum from the union of its taps (the line payer's own RestBound relaxation). It runs muted (no work
counters) and outside any activation line record. Shadow verification: below.

**Route B, keep the walks and let each walk step pay through the line payer.** This is, in substance, what the native
walks already do since the line payer became unconditional: `SeqWalkFixedOrderImpl` pays every cast with the line
payer's per-cast hooks (`CastPre` / `PinPay` / `TapForCostDirect` / `CastPost`), and a failed walk re-runs under
`linepay::WalkLinePay` with the restart backtracker (walk pass 2; `SubsetPayableWithFiltersWalk` likewise). What the
walks do NOT share with the applier is everything between the payments: they model each cast's resolution themselves
(creatures pushed onto the board, producers through their own branches, ETBs not fired -- Guild Summit's Gate taps,
Maze's End's put -- no Treasure from an instant or sorcery, SacForMana / Suspend / most activations refused as
unmodelled). The CMP census (v7) put the disagreement there: ~43K trial-yes/walk-no and the CONFIRM vetoes (14% of the
native yeses) are resolution-model differences, not payment differences. So route B costs what the native walk costs
(~10-20 us a walk, i.e. no excess), and is sound exactly as far as the native walk is: it keeps both the phantom yeses
and the false noes the step exists to remove. It cannot replace the trial; making it sound means making the walk an
applier, which is route A's trial. Route B is therefore not a candidate; the comparison is route A's cheap refusal
against no refusal.

### Identity on the rebased tree

v11 (rebased onto batch 9, every change of this handoff, flag off) vs the landed batch-9 smoke binary on ident.json (25
decks x 12 games, seed 8800001, 32 threads): all 25 digests IDENTICAL (`$S/cn1/{b9,v11}.dig`; only bottom_msec timing
differs).

### Route A measured: the summed-bill refusal is UNSOUND and too narrow -- not adoptable as built

FULL mode + `MTG_LINEPAYS_CHEAP_NO=2` (shadow), v11, the 51 census decks (352 games, seed 7320001, 32 threads):

| | |
|---|---|
| trials | 474,599 (ok 45,311; fail-fast no 411,169) |
| trial time by verdict | yes 6.0 s, **fail-fast no 25.8 s (75%)**, activation-only no 2.4 s; total 34.1 s |
| refusals | 44,900 of 830,728 routed calls; of the classed: 31.0K fail-fast no, **2,198 yes = VIOLATIONS (3,201 incl. memo hits)** |
| time the refusals would save | 4.4 s of the 25.8 s fail-fast time (17%); the bound itself costs 1.2 s |

The violations name what a parameter-based arrival credit cannot see: `{Galadhrim Brigade, Concordant Crossroads,
Llanowar Elves}` (a haste enabler makes the subset's own dorks tap the same turn), `{Glittering Wish, Wild Growth}`
and `+ Birds of Paradise / Avacyn's Pilgrim` (a wished Aura and a dork arriving). Most subsets also bail (the walk bound
bails on most producers), so coverage is small exactly where the cost is. Conclusion: a refusal whose arrivals are
PREDICTED from card parameters is the second-applier problem again; it is not sound by construction. Default stays 0.

What the data says instead: the fail-fast "no" trials are 75% of FULL's trial time, so a sound cheap refusal is still
the lever. The sound shape is the line payer's own RestBound relaxation with OBSERVED arrivals: carry the board through
the subset's resolutions WITHOUT paying (every source that arrives is then on the board, `ArrivalColours` reads what it
can make, a sacrificed source is put back), and refuse only if the summed bill (plus the arrival-aware split) cannot be
paid from it. Sound for the same reason RestBound is; its cost is one unpaid apply (no payer, no backtracker), which is
what has to be measured against the ~60 us fail-fast trial. Not built in this handoff.

## Handoff 4 (2026-12-28 early): unit triage, the observed-arrivals refusal (built, measured, deleted), the viewer-mode sink bug

Builds: v14/v15 (identical binaries: the 01:14 edits were not compiled, a 9p-clock staleness), v16 (= 5cea592a0: all of
the below except the deletion), v17 compile check of the deletion (b3dbd88b6). Flag-off identity, v16 vs the landed
batch-9 binary on ident.json (25 decks x 12 games, seed 8800001): all 25 digests IDENTICAL (`$S/cn2/v16.dig`).

### Item 1: the 18 slower games at d8 b0

`MTG_LINEPAYS_ACT_DROP_OK` default ON (v12 + the flag = HEAD 097857c24), then v15 (casts-made check): all 18 games
identical in off / CONFIRM / FULL, Maze gi 266 T6 in every mode (was T7 under CONFIRM / FULL). v16 (memo-key fix,
pause order): all 18 identical across the three modes again. Every slower game recovers at d8 b0.

### Item 2: unit tests

* Mode 0: 5453/5453 pass (v14, v15). test_mana_oracle.cpp:915 passes with its expectation unchanged; :912 had started
  failing after handoff 3's `EnumGapPlan` change and is fixed (ManaOracle.cpp: a reduced plan that is itself on the menu
  or observed is no gap).
* CONFIRM (mode 4), 2 failures, both EXPECTED changes (the trial vetoes a phantom the test pinned as payable):
  test_accomplished_alchemist.cpp:3678 (`{Wild Growth, Living Wish}`), test_merfolk_turns.cpp:1501 (the "bound alone"
  lever arm; its phantom is now vetoed by the casts-made check).
* FULL (mode 1), v15: AA:3678 and merfolk:1501 as above; edf_pay_rescue:290, jumbo_cactuar:1038/1045,
  seq_free_attach:144/208 EXPECTED (lever-off arms that pin the walk's own model: the trial answers by the applier, which
  pays the line, or applies the equip the walk never applies). beasts_cards:3219 was a BUG (the salted trial memo key
  lacked the prepay credits, `prepay_wild_true` / `floating_prepay_c`): fixed, passes in v15.
* FULL, order-dependent failures (garth_lotus_crack 213-226, panglacial_ramp:653): a REAL BUG, not test noise. Bisected
  to one case, test_extra_turns_permanents "native combat declaration: live per-attacker choices ...", which sets the
  sticky `g_play_hooks_installed`. With that flag set (every viewer and claude-play process), `RevealLogPause` takes its
  full save/null path, and the trial constructed its pause AFTER installing its drop sinks: the pause nulled the trial's
  own cast sink, so no cast drop was seen, fail-fast never fired, and FULL / CONFIRM answered yes to phantoms in the
  viewer while batch answered no. Fixed (5cea592a0: pause first, then sinks). v16 unit run, FULL: garth and panglacial
  pass in the full-suite order; the only failures left are the seven expected ones above. Mode 0: 5453/5453.
* A related PRE-EXISTING hazard, not fixed (outside this step): a search-time drop sink (the Elves cast-order shortfall
  probe, DecisionProviders.cpp ~87791; AIEngine's line-validation trial; the mana oracle's EngineApply; this trial)
  installed under a pause still behaves differently in batch and in the viewer when a NESTED pause (a sub-search inside
  a resolution) drops a cast: batch's fast path leaves the sink live, so the sub-search's drops land in it; the viewer
  nulls it. One fix is for `RevealLogPause`'s fast path to also require a null cast sink (one more load); it moves
  default batch play wherever the Elves probe meets such a sub-search, so it is a play change for its own A/B.

### Item 3: the observed-arrivals refusal -- built, shadow-verified, unsound and too costly, deleted

Built as designed in handoff 3 (`MTG_LINEPAYS_CHEAP_NO`, c839e7e9e): the subset applied on a board copy with every
payment answering yes and tapping nothing (`TapForCostDirect`), each top-level cast's bill summed at the cast site, then
the summed bill paid by the payer from the relaxed board (own permanents put back and untapped as at entry). Bails on
untappers, convoke / untap effects, an unpinned X, a non-activation drop in the unpaid apply, NC hiding, no casts.

FULL + shadow (mode 2), v16, the 51 census decks (censusdecks.json, 32 threads):

| | |
|---|---|
| trials | 474,437 (ok 57,779; fail-fast no 411,194; casts_unmade 5,452) |
| refusals | 102,771; of them the trial said yes 1,775 = **VIOLATIONS** |
| refusal cost | **116.2 s** (bails 245,674, 242K of them convoke / untap) |
| trial time it would save | 20.2 s (the refused fail-fast noes); 35.6 s of fail-fast time it missed |

Violations: Tooth and Nail (entwined, puts creatures unpaid), Green Sun's Zenith, Open the Armory (a tutor resolves into
more than the paid line can afford), Urza's Incubator (a cost reducer's credit the summed bill ignores). The small run
(5 decks) already showed the cost shape: an unpaid apply costs about as much as a trial (~113 us vs ~66 us). So there is
no cheap refusal: the trial's cost is the apply machinery itself (profile: BatchPrepayMainCasts 22%, TapForCostShared
18%, the order chain 13%, CastPost 8%, GameState copy 7%; the line payer's backtracker is small). Deleted (b3dbd88b6),
with the measurement recorded at `LinePaysWalkEligible`.

### Later item (recorded, not built)

The enumerator could emit the REALISED plan (the spells without the unpayable activation) so the gate can refuse the
phantom that `MTG_LINEPAYS_ACT_DROP_OK` now lets through as a payable cast line.

### Item 4: paired A/B at play settings (v16, ab15.json: 25 decks, 8000 games, held-out seed 8940001, three concurrent 10-thread processes, MTG_PGO=0)

| | CPU total | over the +25% kill line | play (faster / slower / net turns) |
|---|---|---|---|
| CONFIRM (4) | **+0.3%** | Sea Creatures +30.1% (Jumbo +20.0%, EDF +11.9%, Beasts +10.2%) | 7 / 51 / **+44**: Maze's End +34 (1/35), AA +10 (0/10) |
| FULL (1) | **+12.5%** | Jumbo +76.8%, Sea +65.1%, Beasts +43.1%, AA +34.5%, EDF +31.4% | 12 / 65 / **+53**: Maze's End +47 (5/52), AA +7 (0/7) |

FULL: 31.4M trials, 3,246 s of trial time (fail-fast noes 2,282 s = 70%). CONFIRM: 3.33M trials, 495 s. (v8's FULL was
+54.9% CPU: the casts-made check, fail-fast and ACT_DROP_OK roughly quartered the excess, but five decks are still
over the line.) Per-deck tables: `$S/ab15/{m4,m1}.cmp.txt`, moved games `$S/ab15/{m4,m1}.moved.tsv`.

**The play result does not reproduce.** Re-running the A/B's Maze's End job alone (same binary, same manifest entry,
CONFIRM, 2 threads, `$S/mz/m400.m4.*`): all 400 games equal the off arm, 0 slower. The 36 games where the A/B's
CONFIRM arm differs from off: all 36 equal off when re-run alone, also with the plan cache shrunk to 1 MB (every store
refused: not a plan-cache history effect). gi 304 equals off standalone, after five Maze games on one thread, and
after one game of each of the other 24 decks on one thread. So in the A/B's configuration (three 10-thread processes at
once, a loaded box) the trial arms played differently from the same arms in any smaller configuration. Off is stable:
its A/B outcomes equal every rerun. Being measured: the A/B shape repeated (off once, CONFIRM twice, concurrently) to
see whether CONFIRM is reproducible against itself, and the AA job re-run alone.

## Handoff 5 (2026-12-28): the nondeterminism, root-caused

### The reproducer

* AA (gi 0-199, CONFIRM, v18 = HEAD b3dbd88b6 + the `MTG_DUMP_WINS_DETAIL` diagnostic) at `--threads 2`, run twice:
  **10 of 200 games differ in units (1 in digest)**, all on one worker after a different set of predecessor games.
  Off, same shape, twice: **0 of 200**. (`$S/nd/aad.{m4a,m4b,m0a,m0b}.*`, compare `python3 $S/nd/wcmp.py A.err B.err`.)
* Single-threaded, history fixed by `skip_games` (`$S/hb/`): gi 127 alone = 3,772 units; after worker 0's history from
  run A = 3,772; after run B's history (which adds gi 124-126) = **3,478**, exactly what run B reported. A per-thread
  carrier, not a race: a game's play depended on what its worker had played before it.
* The A/B shape repeated (v18, three concurrent 10-thread processes, `$S/ab15/r_*`): off equals the v16 off arm on
  every game; the two CONFIRM processes differ from each other on **1,180 of 8,000 games** (digest or units; 67 in win
  turn), across Maze's End 203, Walls 184, AA 173, Sea 166, Shades 165, Niv-Mizzet 159, EDF 82, Storage 31, Hinata 17.
  Both CONFIRM runs are slower than off by about the same amount (+57 / +56 net turns), so the contamination is
  systematic in aggregate while per-game random; the solo Maze runs (only Maze games on a worker) never met it.

### The mechanism

In batch, `RevealLogPause` takes its fast path whenever no HUMAN hook is installed (`g_play_hooks_installed`), and that
test does not see a search-time drop sink. The trial installs one (`g_play_dropped_cast_sink = &t_cast_drops`), so a
pause NESTED inside the trial's apply -- a sub-search, e.g. a breakpoint continuation's searched plan, or a native walk's
unlock apply -- left the sink live. A nested `ApplyPlanDirectBody` has its own empty `sink_stack`, so its drops passed
`semantic_sink_empty()`: they were recorded in the trial's sink and **fail-fast threw `TrialAbort` from inside the
sub-search**, unwinding search code that is not exception-safe (manual save/restore pairs such as
`g_plan_reserved_sources` around `ApplyManaUnlockEquips`, `g_live_d0_pass2_handoff`, `g_bp_hook_site_empty_default`).
What it left behind outlived the game. In the viewer the same nested pause takes the full path and nulls the sink, so
the trial also answered differently there (a sub-search's hypothetical drop vetoed the plan in batch only).

### The fix (cdd1e1c0a)

* The trial holds `g_pause_sink_strict` (core/GameLogger.h) for its apply: a pause built while the cast sink is live
  takes the full path, so nested scopes see a null sink, as the viewer always did. The sink is the trial's own apply's.
* Fail-fast throws only at the trial's own apply depth (`lpwalk::t_trial_apd`); a deeper drop that still reaches the
  sink (a sub-apply without a pause) is counted (`nested_drop=` on the stats line) and not thrown.
* `MTG_PAUSE_SINK_STRICT` (heurarm slot, DEFAULT OFF, A/B lever): the same rule for every search-time sink (the
  handoff-4 batch/viewer divergence of the Elves probe, AIEngine line validation and the mana oracle).
* `MTG_LINEPAYS_WALKS` is now value-carrying per job (manifest `"flags": {"MTG_LINEPAYS_WALKS": 4}`), so the arms
  pool in one batch. `MTG_DUMP_WINS_DETAIL` (diagnostic): per game digest, units, worker, worker ordinal.

### The paired A/B again (v19 = cdd1e1c0a; ONE pooled batch, 32 threads; `$S/ab19/big.*`, split with `armsplit.py`)

Arms off / CONFIRM / FULL as per-job flags, 25 decks, 8,000 games per arm, held-out seed 8960001, play settings,
MTG_PGO=0, pooled with the MTG_PAUSE_SINK_STRICT screen below (28,080 games, 42 min). `nested_drop=0` on the stats line.

| | CPU total | over +25% | play vs off (faster / slower / net turns) |
|---|---|---|---|
| CONFIRM (4) | **+1.5%** | EDF +25.4% (Jumbo +16.3, Beasts +14.7, Sea +12.5) | **0 / 1 / +1** (Treasure Hunt gi 123, T4 -> T5) |
| FULL (1) | **+8.8%** | EDF +48.9, Beasts +42.4, Sea +37.6, Jumbo +35.1 (AA +12.5, Hinata +9.0) | **1 / 3 / +2** (EDF gi 87 faster; Treasure Hunt gi 123, Cyclone gi 219 / 239 slower) |

So the v16 A/B's +44 / +53 was the carrier, not the trial's verdict: Maze's End and AA are now digest-identical to off
in CONFIRM, and win-turn identical in FULL. Per-deck tables `$S/ab19/big.{m4,m1}.cmp.txt`, moved games
`big.{m4,m1}.moved.tsv`. (The plan pool refused 2,489 stores in this 32-thread run; the `[determinism]` line reports
the shared admission as hit-equals-miss priced.)

### MTG_PAUSE_SINK_STRICT (the handoff-4 batch/viewer divergence): adopted, lever deleted (e8379211d)

Same batch, trial off, 51 census decks x 40 games, seed 8970001: **0 of 2,040 games moved** (digest), CPU -0.0%. No
mover, so no 300-game follow-up and no slower game to replay. The fast path of `RevealLogPause` now requires a null cast
sink unconditionally (one more load), which also makes the trial's own strict counter redundant (removed; its
depth guard stays). It is a play change in principle (wherever a search-time sink meets a nested sub-search), so the
landing needs smoke + regression GT through the normal flow.

### Thread invariance after the fix (v19)

AA200 (seed 8940001) CONFIRM at 2 threads twice and at 1 thread: identical per-game digests and units (0/200), and the
previously contaminated games (gi 127-142) take their clean values; off v19 == off v18. AA + Maze's End gi 0-99 of the
A/B's seed, all three arms, at 2 threads (`$S/v19/inv2`) and at 1 thread (`$S/v19/inv1`): equal to the 32-thread
pooled run's games on digest and units, 0/200 per arm per configuration.

### Slower games at d8 b0 (v19)

Cyclone gi 219 / 239 (FULL) recover (T4 = off). Treasure Hunt gi 123 does not: off T4, CONFIRM T5, FULL T5 at d8 b0.
The MTG_NC_SEARCH=1 clairvoyance check is queued (`$S/th/`); open for handoff 6.

## Session 6 (2026-12-28): v20 identity, the pause-sink branch, Treasure Hunt, the census

### v20 (= e8379211d) identity

AA200 (seed 8940001) off and CONFIRM at 2 threads: 0/200 games differ from v19 (digest and units). AA + Maze's End gi
0-99 of seed 8960001, all three arms pooled at 2 threads (`$S/v20/inv2`): 0/200 per arm against v19. The pause-sink
rule moves nothing here, in any arm (the trial's own strict counter it replaced had the same effect inside the trial).

### Treasure Hunt gi 123: clear clairvoyance (excepted)

d8 b0 (`$S/th/`, v19): off T4, CONFIRM T5, FULL T5. With MTG_NC_SEARCH=1 all three arms play the same game (one
digest, 422d1332...) and win T5. The off arm's T4 holds Treasure Hunt on turn 2 (plays the tapped Sandstone Needle)
because it can see the top card is a second Treasure Hunt: casting on turn 2 (the CONFIRM line) reveals only that
card, while waiting draws it and the turn-3 Hunt then digs 18 lands deep, so turn 4 has Hunt -> Land's Edge. That
choice is worth a turn only with the library order in view; the honest search makes it in no arm.
Why CONFIRM's clairvoyant search parts from off at all: the trial's refusals in off's own tree (shadow mode,
MTG_LINEPAYS_WALKS=3, trace at turns 3 and 4) are correct ones. The walks admit `Treasure Hunt` on Reliquary Tower +
Cascade Bluffs (two colourless sources: the filter's {U/R}{U/R} input cannot be made, so no {U}) and double-Hunt
subsets no board here can pay; the trial refuses them (9 at turn 3, 22 at turn 4, all ok=0). These are walk
PHANTOMs, and removing them reshapes the clairvoyant tree. One oddity, not a wrong verdict: some double-Hunt refusals
report the second Hunt as "not in hand" rather than unpayable (each such board has one blue source, so the subset is
unpayable either way).
