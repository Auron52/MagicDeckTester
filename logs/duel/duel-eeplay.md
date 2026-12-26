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

## Re-runs on the fixed binary

(filled in below once the build lands)
