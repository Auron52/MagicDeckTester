# Set7 fixes, group `burn` (Midrange Burn's play)

Branch `wip/s7fix-burn`, off `origin/wip/duel-fetchfix` 4ed09bb76 (int12a). Reviews: `logs/duel/set7-review/`
MBurn-Merfolk.md, MBurn-Stompy.md, Cyclone-MBurn.md. Inference only: syntax-checked with `g++ -fsyntax-only`; no build,
no engine run, no unit-test run. The parent's combined build runs `test/unit/test_s7fix_burn.cpp` and the repros below.

## Item 1. The defender's combat windows: Burn had nothing to do in them

**Mechanism.** The windows are open. `opresp::Windows` (OpponentResponses.cpp) names after-attackers, after-blockers and
the end step for an untapped Grim Lavamancer with two graveyard cards, and for instant burn in hand. The `[duel-gw]` line
counts only windows whose MENU was non-empty, so `windows=1` means the after-attackers menu was empty, not that the
window never opened. It was empty because of `CreatureTargets` (OpponentResponses.cpp). In combat it kept only
attackers ("a non-attacker can wait for the end step"), and only those the damage kills now. In S7__MBurn__Merfolk__01
r4 (seq 52-56) the attackers were two 3/3 Speakers, which 2 damage cannot kill. The killable creature was Master of the
Pearl Trident, a 2/2 at home whose static gives the Speakers +1/+1 and islandwalk. The prune's premise does not hold for
a lord: killing it before blocks or damage changes this combat. The menu therefore listed nothing, and the end step was
Burn's first chance to act.

**Fix (sound: a completeness fix to a provider prune).** In combat a non-attacker is now offered when it pumps an
attacker (`PumpsAnAttacker`: a lord or anthem whose scope reaches an attacking creature of its controller). Separately,
"killed now" now also counts a Phantasmal Image copy (`DiesWhenTargeted`), because targeting it sacrifices it whatever
the damage. The window still searches `{pass} + menu`, so "do nothing" stays. No flag, default ON.

**Not fixed (reported).** "Burn never casts an instant on the opponent's turn" has a second cause, which is not a
window defect. Burn's OWN-turn search fires Bolt, Jet and Blaze proactively. Its lookahead does not model our own
end-step or combat responses on the opponent's turn, so holding an instant scores as 0 damage inside the horizon, and
casting it now scores as 3. Pricing "hold for their turn" needs the own-turn search to model the responder's later
window use, which is a design change beyond this group. The end-step face shot already exists. The gap is that the
own-turn search never chooses to hold for it.

**Should change:** S7__MBurn__Merfolk__01 seq 52-56. At Merfolk's after-attackers, Burn's menu now holds
`Grim Lavamancer -> Master of the Pearl Trident`. If the search takes it, the Speakers attack as 2/2s and Burn takes 4,
not 6. It can also change MBurn__Merfolk__01 seq 62-66, where the Image copy is now a target in every combat window.

**Repro:** the `S7__MBurn__Merfolk__01` entry of `build/scratch/duel/set7/manifest.json` (seed 10210082, gi 9781, duel seed 10200082), as a one-entry batch. In r4 (Merfolk's turn), Burn's
after-attackers window must be searched (the `[duel-gw]` line counts windows >= 2) and its menu must include
`Grim Lavamancer -> Master of the Pearl Trident` beside pass.

## Item 2. Searing Blaze aimed at Burn itself and its own Swiftspear

**Mechanism.** The target menu is by design. `FixedBurnCandidates` (SpellEffects.h, `Targeting::Multi`) keeps the
caster-side pair `{you, your creature}` when the opponent controls no creature. That pair is for the goldfish prowess
cast, and the deck's own-target prune removes caster-side pairs only when an opposing pair exists. The SCORE was the
defect. At S7__Cyclone__MBurn__02 seq 40 (main 2, after combat) every candidate read `win T5`: Burn's lookahead
forecast a T5 kill whatever it did, including losing 3 life and its creature. The pass loop's last key is `plan.value`,
the sum of each cast's `eval`. `EvalCard` gives a burn spell its damage x 100 whatever the target, so
`Searing Blaze>@burn/-1/25/0` + LUtS scored 300 against 200 for LUtS alone and won the tie.

**Fix (play change; an honest tie-break term, no flag).** In the target fan (TurnSolver.cpp, CollectActions' burn
pins), a pin aimed at our own side gets `eval = -1`. Our own side means the caster (`-1`), a caster-side Multi pair, or a
permanent we control or are about to cast. It now loses an exact equal-win-turn tie to not casting, and the search still
plays it wherever it changes the win turn, such as the goldfish prowess cast. Nothing is removed at any budget. A side
effect: the beyond-horizon greedy playout (Solve's max-`total_eval` subset) no longer self-Blazes. It used to, in
goldfish too, landfall included. **Goldfish play can move** for decks that hold Searing Blaze (Midrange Burn), so the
combined build's smoke/regression may show GT movement on those rows.

**Should change:** S7__Cyclone__MBurn__02 seq 40. Burn should cast LUtS alone (v=200), or Blaze with an opposing
target if one appears.

**Repro:** the `S7__Cyclone__MBurn__02` manifest entry (seed 10200093, gi 9792), r3 main 2: the `[search] B T3 main2` record should choose
`spells[Light Up the Stage]`.

## Item 3. Burn's target ties fall to the first-listed target (face)

**Root cause: the target IS searched. These are no-win plateau ties, not a pick (theme 1).** Every fixed-burn target is
its own candidate. CollectActions fans each pin into a separate Action with its own `@burn/` key, and the NC-K vote
scores each one per world. In S7__MBurn__Stompy__02 seq 10-11, all 8 worlds list
`Lightning Bolt>@burn/0/-2/-1` (face) and `Lightning Bolt>@burn/700034/-2/-1` (Llanowar) at `no win v=300`, with no
graded leaf. Equal win turn, no `tb`, and equal `plan.value` leave enumeration order to decide, and the face pin is
listed first (FixedBurnCandidates emits `{0}` before creatures). MBurn__Merfolk__02 seq 55-56 is the same kind of case.
In main 1 the vote preferred face (`win T7`) over the Image copy (`win T8`): the win-turn objective prefers 2 face damage
to removing a lord. Main 2 then tied all 33 options at `no win v=300`. No code change: this is the win-probability
objective being A/B'd (`MTG_DUEL_WINPROB`, default OFF, USER 12-26). Note for that A/B: under its survival key
(`kWpSurviveTop - 1024*our life + their life`) face damage still lowers "their life", so a plain survive-tie may still
prefer face over a mana elf. Only the rollout's later damage taken separates them.

## Item 4. Heuristic attacks ignore an untapped Aether Vial

**Mechanism.** These attacks come from the standing attack exemption. `DecisionProvider::AttackWith` uses Midrange
Burn's provider default, which attacks with everything. On a duel side `ctrl_block` is set, and the only hold is
`ctrlblock::HoldBackAttacker` (Blocking.cpp), whose threat test (`MayDieToABlock`, `TeamHeld` -> `RuleKills`) reads only
the defender's battlefield creatures. That is why the attacks have no search record. A Vial put is modelled nowhere on
the attacker's side: not in that threat test, and not in the lookahead's `SimulateCombat`. `dueldef` models only the
Parallax Wave. The projection did not even carry the Vial's charge counters, because `duel::Snapshot` built a fresh
Permanent without them. The defender's real after-attackers window does make the put (opresp `PutOptions`), and that
put is what killed Lavamancer (MBurn__Merfolk__01 seq 62) and two Swiftspears (Merfolk__MBurn__01 seq 38).

**Fix (lossy attack-policy model, DEFAULT OFF: `MTG_DUEL_VIAL_AMBUSH`; the USER's call after an A/B).**
- `dueldef::AddVialAmbushBlockers` (DuelDefenderModel.cpp): each untapped defender Aether Vial on k counters adds ONE
  phantom untapped blocker. The phantom is the defender's best creature of mana value k from its decklist
  (`OpponentProfile::decklist`; most power, then toughness), at printed P/T plus the defender's projected lords' pumps.
- `HoldBackAttacker` runs its threat test on that augmented board.
- `duel::Snapshot` carries `charge_counters` on the projection, which is public information, only while the lever is on.
  With the lever off, the projection, the hold-back and therefore play are byte-identical.

The defender's hand SIZE is not on the attacker's state, so the model assumes the hand holds such a creature. That
over-approximation can only hold attackers back, and the clock projection still sends any attack that pays.

**Should change (lever on):** MBurn__Merfolk__01 seq 62 (Lavamancer stays home against the Lord of Atlantis phantom)
and Merfolk__MBurn__01 seq 38 (the Swiftspears meet a 2-drop phantom plus the Speaker).

**Repro:** the `S7__MBurn__Merfolk__01` and `S7__Merfolk__MBurn__01` (seed 10200082, gi 9781) manifest entries with `MTG_DUEL_VIAL_AMBUSH=1` (and `MTG_CTRL_HOLD_TRACE=1` for the `[ctrl-hold]`
line). r5: no `DECLARE_ATTACK` with Grim Lavamancer.

## Item 5. Trace gaps (log only; the play digest is unchanged)

Every addition is gated on `GameLogger::ReplayDetail()`, the duel replay recorder's flag. Goldfish logs, untraced duels
and every digest are unchanged.
- **Burn cast targets.** A fixed burn's target rides the `@burn/` pin, never `entry.targets`. AIEngine's cast log now
  decodes the pin and appends it to the record through `LogCastSpell`'s new `log_targets` parameter, which is not
  folded into the digest.
- **Fireblast's alternative cost** is shown as `manaPaid: "sacrifice two Mountains"` through the new `display_paid`
  parameter. The digest still folds the old string.
- **Grim Lavamancer's own-turn activation** is now an `ABILITY` step:
  `{R}, {T}, exile <two cards>: 2 damage to <target>`. It is recorded through `LogAbility(..., fold_digest=false)`
  after `ApplyGraveyardDamageAbility` succeeds. Window activations already showed as `RESPONSE` steps.
- **Light Up the Stage** now records a `REVEAL` step ("<card> (exiled, playable until the end of your next turn)")
  naming the staged cards (EffectHandler.cpp, inside a `LogOnly` scope).

**Should change:** in the trace JSON only. For example, S7__MBurn__Stompy__02 seq 11's CAST_SPELL gains
`targets:[{player, opponent}]`. S7__MBurn__Stompy__00 seq 34's Fireblast shows the Mountains. Lavamancer steps appear
in MBurn__Merfolk__00 seq 35 / 52 / 67. S7__Stompy__MBurn__02 seq 54 gains a REVEAL.

## Unit tests

`test/unit/test_s7fix_burn.cpp` (registered in CMakeLists.txt after test_duel_wp10c.cpp) covers:
- the after-attackers lord kill and the non-lord bystander;
- the Image-copy kill;
- the own-side pin eval;
- the Vial phantom (its card, P/T, RuleKills, and that a tapped Vial, the wrong level, and a non-duel state add none);
- that the log-only targets and display text leave the digest unchanged.
