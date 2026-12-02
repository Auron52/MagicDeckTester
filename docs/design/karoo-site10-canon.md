# Karoo bounce and the site-10 canon default (deferred, 2026-12-02)

Status: **DEFERRED** -- a variant-fan fix is built and measured (branch `wip/karoo-site10-variants`, commit
`4ef022b22`); it failed the per-deck adoption bar, so it was taken out of the Clerics landing. The proposed
replacement is an exact fold (below).

## The defect (a real in-window greedy pick)

A Karoo (`etb_bounce_land`: Orzhov Basilica, Selesnya Sanctuary, ...) returns a land to HAND every time it is
played. That is a non-cast hand entry, so the section-level `MTG_BP_HAND_ENTRY` arming
(`ApplyPlanDirect`, `SectionHandGainedACard` on `hand_at_section`; executor twin `AIEngine::TakeTurn`) fires
site 10 after the plan's casts. `PlanOpensBreakpoint` has no clause for it, so the plan opens no breakpoint, no wave or
node fans it, and the continuation is `BpUnbranchedCanon`'s `cands.front()` at ANY budget.

That front casts OLD hand cards the base plan declined: on Clerics, idle pass + Basilica became "cast Ancestor's
Prophet", and "Basilica + one Speaker" became "...and the second Speaker". They pass `MTG_BP_NEW_ONLY` because the
continuation's own cast makes an activation "new" (Prophet, Speaker's tap-token), and `MTG_CANON_CONT_NOACTS` then
applies the casts without the activation. So **"play the Karoo and hold" is unfindable** whenever the front casts
something.

Measured (`MTG_BP_CANON_AUDIT=1`, Clerics d5 b20, 12 games, seed 7101): 659 site-10 canon defaults, 51
UNCHALLENGEABLE + 88 site-unmarked, every one on a plan playing Orzhov Basilica. Swapping Basilica for Plains, or
`MTG_BP_HAND_ENTRY=0`, leaves no canon default at all (same average). The 88 site-unmarked are the same Karoo plans
when site 9 selects them. `apply@129826` is FSLineWin's main-1 candidate-loop apply; `apply@108683` is the Well of
Lost Dreams recording probe applying the same Karoo plan. Caveat: `g_apply_caller_line` is set at `ApplyPlanDirect`
entry and never restored, so a nested apply can mislabel a later canon in the outer apply.

## The built fix and why it is not adopted

`4ef022b22`: `PlanOpensBreakpoint` marks bit 10 for a plan whose decided land drop is a Karoo
(`EffectiveLandDef`, Blood Sun aware), gated `BpHandEntryEnabled() && BpPutInHandEnabled()`. Clerics canon audit after:
**0 UNCHALLENGEABLE**, avg unchanged. Unit test "Clerics canon site 10: ..." (in that commit, `test_clerics_well.cpp`).

Held-out A/B (seed 7400001, play depth, `logs/clerics/ab/`, per-game wins `build/scratch/clerics-ab/wins-{old,new}`),
old = pre-fix binary, new = fix (+ the Clerics watcher order, which only ClericsProvider reads):

| deck | games | slower | faster | net turns |
|---|---|---|---|---|
| Bruna | 1000 | 0 | 0 | 0 |
| Bruna 2HG | 300 | 0 | 0 | 0 |
| Melira Pod (b120) | 1000 | 0 | 0 | 0 |
| Landfall Elementals | 1000 | 1 (gi332 4->5) | 0 | **+1** |
| Landfall | 1000 | 1 (gi492 5->6) | 0 | **+1** |
| Martyr Lifegain | 1000 | 1 (gi382 4->5) | 0 | **+1** |
| Martyr Lifegain 2HG | 300 | 1 (gi142 5->6) | 0 | **+1** |
| Clerics (watcher order OFF, Karoo fix only) | 600 | 0 | 0 | 0 |

Every slower game recovers at d8 b0 (Elementals T4, Landfall T5, Martyr T4, Martyr 2HG T5), so the variant fan is a
budget re-pricing, not a lost line. But four decks are net +1 ("+1 is not neutral. 0 is neutral."), which fails the
no-greedy adoption bar, so it was not landed. Smoke on the fix: 0 slower, 2 faster, 7 same-score play changes, all in
Karoo decks.

## Proposed replacement: an exact fold at the arming (USER question)

Fanning variants spends budget on a continuation that, for a bounced land, usually has nothing new to decide. The
cheaper exact shape is to NOT ARM site 10 when the only new hand material is a land that nothing can use this turn:
then the continuation never runs, the base plan executes as enumerated, "Karoo and hold" is an ordinary enumerated
plan, and the greedy front disappears with no fan. Precedent: the inert-land fold for the battlefield-put half
(`TurnSolver::PutLandFoldCandidate` / `LandPutReaderLive`, `docs/design/bpput-inert-land-fold.md`).

What it needs, both worlds in lockstep (`ApplyPlanDirect` section arming and `AIEngine::TakeTurn`'s twin):
1. Every card in `SectionHandGainedACard`'s diff is a land, and no land drop is open (`LandDropNewlyOpen` keeps its own
   half for the extra-drop case).
2. A reviewed HAND-land reader whitelist, failing toward "reader": anything that can use a land card in hand this turn
   (discard costs and discard-a-land effects such as Land's Edge, land cycling / any activation from hand, retrace and
   other "discard a card" costs, hand-size or lands-in-hand counts, reveal costs, madness-style discard payoffs). A live
   reader in any zone an option can act from (the `LandPutReaderLive` zone list) keeps the arming.
3. A unit test per side (fold fires on Basilica + plain hand; stands down with a reader live), and the canon audit on
   Clerics back to 0 UNCHALLENGEABLE.
4. Measure as a play change on the Karoo decks (Angels, Beasts, Blood Sun, Boars, Bruna, Clerics, Creature Giving,
   Dragons, Eldrazi Displacer Flicker, Hinata, Landfall Elementals, Landfall, Martyr Lifegain, Melira Pod, Minotaur,
   Mirrorwing Dragon, Morph, Spirits, Stuffy Doll): held-out A/B per deck, net <= 0, slower games recover at d8 b0.

Where the fold does not apply (a reader is live), keep the variant mark from `4ef022b22`, so the line stays findable
there too. The two together are the complete shape.
