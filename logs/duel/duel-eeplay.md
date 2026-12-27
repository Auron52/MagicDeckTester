# Fix agent C: Enchanted Evening duel misplays (set6 review row C)

Branch `wip/duel-eeplay`, off `origin/wip/ctl-int9` (5ee326efe). Reviews: `logs/duel/set6-review/EE-*.md`, SHORTLIST row C.

## C1. Parallax Wave exiles EE's own untapped Enchantress's Presence before combat (all 3 EE wins vs Cyclone)

**Mechanism (three layers, all fixed):**

1. **The attack projection credited the exiled attacker.** Cyclone__EE__00 seq 76: the Presence cast drew a second
   Wave, so the executor re-solved mid-turn (`SolveWithLookahead`). The land drop was spent and the hand empty, so the
   candidates were only Wave activations. The subset emitter's `wins_this_turn` is
   `PendingAttackDamage - AttackTapLoss + ...`; `AttackTapCtx` knew about creatures a plan TAPS, not about one the plan
   EXILES with our own Wave. So "Wave exiles our 3/3 Presence" still projected Presence 3 + O-Ring 3 + Wave 4 = 10 >= 9
   and every activation read as lethal.
   Fix: `BuildAttackTapCtx` marks a `FadeExileCreature` activation's own-side, untapped, attack-willing target (or the
   Wave itself for the WP10e loop-sweep pin) as taken out of the attack, exactly like a tap (stage 1 re-projects it
   tapped). Twin-locked with `Solve` through the shared ctx. Affects every Parallax Wave deck's projection (goldfish EE
   too, which is goldfish-disabled).
2. **`SolveWithLookahead` returned the first projected-lethal candidate UNSCORED**, before the idle pass was even appended
   ("no pass committed (a forced or single line)" in the trace). The first enumerated activation was "exile the old
   Presence". In a duel the projection is the goldfish no-blocker number, the same reason `UseLethalShortCircuit` is
   already off for duel sides (X11). Fix: `DecisionProvider::TrustProjectedLethal()` (default true, `DuelBase` false);
   a duel side always takes the scored loop (which verifies a kill with simulated combat).
3. **Exact ties (EE__Cyclone__00 seq 111, EE__Cyclone__01 seq 86)**: the pass is appended last, so an activation with
   the same score (same win turn) wins the tie. Fix: `EnchantedEveningDuel::PlanMoveOrderBack` puts a plan that
   Wave-exiles one of our own BLINK-INERT permanents (anything whose leave/re-entry does nothing: not an O-Ring, Wave,
   Opalescence, Enchanted Evening, Sterling Grove; no Calming Verse in the plan) in the back tier, and
   `IdlePassBeforeBackTier` moves the back tier behind the pass (`TurnSolver BackTierBehindIdlePass`, both the SWL and
   FSLineWin roots, `bp_base` remapped). ORDER only: nothing is removed, every plan is still searched.
   Lever `MTG_EE_SELF_HARM_BACK` (heurarm slot `EE_SELF_HARM_BACK`), default ON.

Test: `test/unit/test_ee_selfharm.cpp` (projection numbers, TrustProjectedLethal per provider, SWL on the seq-76 board
returns the pass for EE-duel, the tie board with lever on/off, SelfHarmPlan cases).

## C2. Oblivion Ring with no opposing target exiles EE's own Utopia Sprawl (Cyclone__EE__00 seq 30)

Mechanism: "cast O-Ring" and "cast Sprawl alone" both won on turn 6 in the FD ranking; the pass was offered; the O-Ring's
enters trigger is mandatory (targeting forced, legal: our own nonland permanent), and the tie broke on the theme-1 value
(O-Ring + Sprawl v=200 > v=100). So it was offered, not forced, and lost a tie it should not have won.
Fix: same back tier: a cast of an `etb_exile_nonland_until_leaves` card with no opposing nonland permanent in
`EtbExileNonlandLegal` is a self-harm plan. Test: SelfHarmPlan cases (O-Ring with only an opposing land = true; with an
opposing Unpredictable Cyclone = false).

## C3. EE attacks with an animated non-Wave Opalescence (Merfolk__EE__00 seq 44)

Mechanism: not the USER's Wave rule (the Wave is the provider's always-attacker; Opalescence is not). The attack passed
the standing hold-back rule (`ctrlblock::HoldBackAttacker` -> `TeamHeld` -> `RuleKills`). RulePlan's declaration vs the
4/4 Opalescence is a single Silvergill Adept (4/3) TRADE, and Q3 counts a single trade as safe ("not dying for nothing").
The premise is false here: Opalescence #1's death also turns Opalescence #2 back into a plain enchantment, so EE loses
both of its creatures for one Merfolk (it was then creatureless against a lord board at 14 vs 20).
Fix: `RuleKills` counts a single trade as a threat when the attacker's death costs its controller other creatures
(`CreaturesLostWithIt`: a type-static source re-typed away on a board copy; no copy for any other attacker). The clock
projection then decides as for any threatened attacker (EE's 4 power vs 20 life does not pay, so it is held).
Lever `MTG_CTRL_TRADE_CASCADE` (heurarm slot `CTRL_TRADE_CASCADE`), default ON. Generic in ctrlblock, but only a
type-static attacker (Opalescence, Enchanted Evening) can reach it. Test: test_ee_selfharm.cpp C3 case (Opal #1
trading = threat; an animated Presence trading = not; lever off = not).
Not addressed (out of scope, noted): the review's broader point that EE has no survival term in the duel (no-win ties)
belongs to the winprob/scoring owner; the defender's lord-SBA survival bug is x3b's.

## C4. EE passes with Wild Growths castable (EE__Cyclone__01 r2)

`[nc-k] seed=9500022 T2 ... pick=1 changed=1`: the NC-K vote's tally was empty 56 vs Wild Growth x2 57, one turn-sample
apart, so the strict vote picked the empty line by sample noise under the win-turn objective. No EE-provider defect
found; it is NC-K/winprob aggregation territory. No change.

## C5. Note only: the two_drop curve check mulligans EE's lock hands (USER-owned keep policy)

`Enchanted Evening.profile.json` mulligan `curve_check: "two_drop"`; `AIEngine.cpp` ~L1503 rejects a 7 (mulligan_count
< 2) when `land_count < 2 || count_mv2 == 0`. Census over 256 EE duel games (stage3_stack traces + set6):
78 first-7 mulligans, 44 of them are exactly this shape (2-5 lands, no spell of MV <= 2); no kept 7 has that shape.
Win rates: games after a two_drop mulligan 3/44 (7%); kept-7 games 43/178 (24%); other mulligans 14/34.
The 7 distinct dealt hands (each played in several matchups):

| gi | dealt 7 | kept | EE wins |
|---|---|---|---|
| 7032 | Presence x2, Enchanted Evening x2, Forest, Plains, Foothills | 5 | 0/6 |
| 7010 | Idyllic Tutor, Opalescence, Windswept Heath, Plains, Temple Garden, Plains, Parallax Wave | 6 | 0/8 |
| 7012 | Idyllic Tutor, Calming Verse, Enchanted Evening, Forest, Presence, Opalescence, Sunpetal Grove | 5 | 0/6 |
| 7002 | Heath x2, Parallax Wave, Enchanted Evening, Presence, Temple Garden, Forest | 5 | 0/6 |
| 7004 | 5 lands, Presence, Force of Vigor | 6 | 3/6 |
| 7007 | Forest, Opalescence x2, Presence, Foothills, Temple Garden, Plains | 5 | 0/6 |
| 7008 | Opalescence x2, Parallax Wave, Presence x2, Sunpetal Grove, Heath | 5 | 0/6 |

Proposal for the USER (default: no change until the USER rules): set EE's `curve_check` to `none` (or a deck rule that
keeps 3-5 lands + any 3-4 drop). Caveat: the win-rate gap is confounded (a mulligan to 5 or 6 is itself a cost), and the
hands rejected were often strong (gi 7010: 4 lands + the Opalescence/Wave lock + a tutor).

## C2 follow-up: MTG_EE_ORING_HOLD (default OFF) and why the score prefers the self-exile

Re-run of CEN__Cyclone__EE__00 on the fixed binary (d7ad1510f): it diverged at the mulligan BOTTOM (seq 2: bottomed
Force of Vigor + Utopia Sprawl instead of + Wild Growth; the bottom is chosen by playouts, which the EE provider changes
reach), so it is a different game, and EE LOST it (Cyclone won round 5; the probe game EE won round 7). The deciding
error was the same C2 misplay: round 3 seq 30, the mid-turn re-solve (SWL) after the Presence draw scored
`win T6 v=100 spells[Oblivion Ring]` against `win T7 v=0 <pass>`, strictly better, so the self-harm ORDER could not
help. The O-Ring exiled our Utopia Sprawl, the only white source besides Temple Garden, so Parallax Wave ({2}{W}{W}) was
uncastable on turn 4 (EE cast a Presence instead), and the O-Ring, EE's answer to Unpredictable Cyclone, was gone. Cyclone
resolved on round 3 and killed with two Emrakul attacks on round 5.

Why the evaluation prefers it (evidence, not a full proof):
* The T6 vs T7 gap is the goldfish clock: the O-Ring cast triggers Enchantress's Presence (a draw), and the O-Ring is a
  3/3 body under a later Opalescence. The lost Sprawl's mana does not cost a turn in the rollouts that found T6.
* The opponent's notional turn shows no threat. The `[duel-dev]` forecast lines for Cyclone in this game read
  `burn=0 atk=0` for every forecast turn from round 1 to round 5, including the round-5 line printed on the turn Cyclone
  attacked for 15 + 15. The Unpredictable Cyclone / Emrakul kill is not in the forecast, so holding an answer for it is
  worth nothing to the score, and the score is the goldfish win turn (the win% objective belongs to the winprob agent).
* The leaf / forecast not pricing the exiled permanent: exiling Sprawl is priced only through EE's own goldfish clock
  (it found T6 anyway), so this is the same cause as the first point.
Next step (not done): replay round 3 with MTG_FD_TRACE / the duel forecast trace to confirm which consumer reads the
Cyclone forecast at that root, and hand the forecast gap to the forecast owner. The lever stays a stopgap.

What the self-exile does, for the USER question: an Oblivion Ring whose only legal targets are our own blink-inert
permanents (Utopia Sprawl, Wild Growth, Enchantress's Presence, Exploration) buys a Presence draw and an enchantment
on the battlefield (a 3/3 under Opalescence), and costs the exiled permanent (until the O-Ring leaves) plus the O-Ring as
removal. It is NOT the Wave / Opalescence reset line: that line needs our own Parallax Wave or Oblivion Ring as a
target (or the Wave exiling the O-Ring later), and the lever's predicate allows the cast whenever any such target, or
any opposing nonland permanent, exists. MTG_EE_ORING_HOLD (commit cdb9f6e51, DEFAULT OFF) refuses only the
own-inert-only cast (`EnchantedEveningDuel::CollectedActionAllowed`). Adoption needs a held-out A/B, a large-budget
check, and the USER's agreement.

## Re-runs on the fixed binary

(16 set6 EE games, lane, `build/scratch/eeplay/ee16_new/`; compared to the probe traces in
`build/scratch/ctl-integrated/probe_ctlint5/trace/`, which the int9 base binary reproduces byte for byte (checked on
CEN__Cyclone__EE__00 and CEN__EE__Merfolk__00).)

| game | probe | new | verdict |
|---|---|---|---|
| CEN__Stompy__EE__00 | Stompy T4 | identical digest | neutral |
| CEN__Stompy__EE__01 | Stompy T5 | identical digest | neutral |
| CEN__Cyclone__EE__00 | EE won r7 | Cyclone won r5 | changed decision = the computed BOTTOM (seq 2): Utopia Sprawl bottomed over Wild Growth. Slightly WORSE (Sprawl makes any colour, Wild Growth only G; EE is short of white) -- playout noise in the no-keep-table bottom (the duel keep-policy agent's area). The loss itself is the C2 O-Ring misplay (round 3), which the base game also made; the order cannot fix a strictly better score (above) |
| CEN__EE__Cyclone__01 | EE won r7 | EE won r6 | first divergence seq 10 is CYCLONE's executor: same FD plan (Tarn: Seething Song + Street Wraith), Street Wraith cycled before Brainstorm instead of after. Neutral (cycling first gives Brainstorm one more card to see); the faster EE win is downstream |
| CEN__Cyclone__EE__01 | Cyclone won r4 | EE won r6 | first divergence seq 30 is CYCLONE's executor: same FD plan (Tarn shock-tapped: Seething Song + Brainstorm), executed with one extra re-solve step. Neutral decision; the outcome flip is downstream |
| CEN__EE__Stompy__00 | Stompy won r5 | Stompy won r5 (new digest) | first divergence seq 42 is STOMPY's executor: same FD plan (Worldly Tutor + Priest of Titania), Priest cast before the Tutor. Neutral (no draw between them) |
| CEN__EE__Stompy__01 | -- | identical digest | neutral |
| CEN__EE__Merfolk__00 | -- | identical digest | neutral |
| CEN__EE__Merfolk__01 | -- | identical digest | neutral |

The three opponent-side divergences all keep the chosen FD plan and change only its execution order. The likely source
is change C1b: `DuelBase::TrustProjectedLethal` is false for EVERY duel side, so the executor's mid-turn
`SolveWithLookahead` re-solve now takes the scored loop instead of returning the first projected-lethal candidate. Not
confirmed per game. Still running at handoff: 7 games (EE__Cyclone__00, Merfolk__EE__00/01, MBurn x4). Merfolk__EE__00 is the C3 game.

## Re-run verdicts, remaining 7 (parent, 2026-12-27 ~10:30 UTC; eeplay1 new_bin vs int9 probe_ctlint5)
- Byte-identical to base: EE__MBurn__00, EE__MBurn__01, MBurn__EE__00, MBurn__EE__01, Merfolk__EE__01.
- EE__Cyclone__00: EE wins r7 in both. First divergence seq 112 (the kill turn): EE attacks with all three Enchantress's Presence instead of two (C1: no longer exiles its own Presence). Overkill (-3 vs 0). Verdict: neutral/better.
- Merfolk__EE__00 (the C3 check): Merfolk now wins at r4 instead of r5. First divergence is Merfolk's turn 3, seq 29: it plays Island before Silvergill Adept instead of after (same plan, different order; likely the duel-wide TrustProjectedLethal change). At r4 EE casts Opalescence #2 tapped out; Merfolk responds with Vodalian Hexcatcher (sacrifice Tide Shaper: counter a noncreature spell unless its controller pays {1}), so Opalescence #2 is countered. EE then has one, unanimated Opalescence and no blockers, and Lord of Atlantis + Phantasmal Image (as Lord) swing for 15 at 14. In base, #2 resolved, Opalescence attacked into the double block (the C3 misplay), and EE died at r5. EE could not play around the counter: no land drop, and 5 mana total for Sprawl + Opalescence. Verdict: an opponent improvement (correct Hexcatcher use); EE neutral (it loses either way). C3 itself is not exercised because #2 never resolves; the unit tests cover it. Minor log note: the SYNC line reads "sacrifice #47 (no effect)" for the Tide Shaper sacrifice (cosmetic).
- 16/16 judged. No regressions attributable to C1/C2/C3.
