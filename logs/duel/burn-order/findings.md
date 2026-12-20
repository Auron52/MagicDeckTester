# Burn order B1-B3 (USER answers 2026-12-20) -- findings (wip/duel-burn-order)

USER, verbatim:
* B1: "That could be fine, but a lot of the time you want to hit different targets with blood and blaze and kill them
  both. However, if there is one high-value or only target that has 5 or less toughness hitting with both, blood first
  makes sense."
* B2: "That makes sense to me."
* B3: "Yes, we should consider this option."

## How Blood / Blaze targets are chosen today (origin/feature/control-mode c40293560)
* Searing Blaze (Targeting::Multi) is on the fixed-burn pin axis: in the duel (BurnDuel SearchesFixedBurnTargets) every
  opposing creature is a searched pin (SpellEffects.h FixedBurnCandidates, Multi branch).
* Searing Blood (Targeting::Creature) is NOT searched (duel-audit-round2 R2-39 / WP12b, not done): one pick,
  FindBurnKillTarget -> provider BurnCreatureTargetCandidates; base = "killable first (EffectiveToughness <= 2), else
  battlefield order". EffectiveToughness ignores marked damage, so a Blood cast after a Blaze/Bolt on the same creature
  does not "see" that it now kills it.
* MTG_BURN_BLOOD_FIRST (default ON, the header comment in HeuristicArm.h saying "Default OFF" is stale): Blood rank 23
  (< Blaze 24) whenever Blood's pick is not killable alone.

## B1 analysis
The split the USER names (Blood on A, Blaze on B, both die) needs a creature Blood kills ALONE. Then Blood's pick is
killable, so MTG_BURN_BLOOD_FIRST already keeps Blaze first, and Blaze's pin is searched over every creature: the split
is offered under the old and the narrowed rule (unit test "the split ... is offered under both forms").
Blood-first only fires when NO creature dies to Blood alone, i.e. exactly when the split cannot kill both.
CONSEQUENCE (for the USER): the literal narrowing ("only or one high-value target") REMOVES a line in one board shape:
two equal non-high-value creatures that Blood cannot kill alone (e.g. two 3/3s, landfall on). Old rule: Blood A, Blaze
A -> A dies, +3 Blood trigger (+3 Blaze) -- or Blaze B. Narrow: Blaze first -> Blaze kills A, Blood can only bruise B;
the +3 trigger line is unreachable. Recommended alternative if the A/B shows it: "Blood first iff Blood cannot kill
its target alone AND Blood + Blaze can (remaining toughness <= 2 + Blaze damage)", i.e. the toughness cap only.
