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

## Session 2 results (2026-12-21/22)
* Compile fix 21fd67c62. Full unit suite (after 5c05854bf): 4812/4812 pass, incl. every B1-B3 test; B3's d3 b40 search
  finds Bolt-the-Ring.
* DEFECT FOUND AND FIXED (5c05854bf, a play change for Burn-family duels): the plan signatures did not key a Searing
  Blaze (Multi) pin, so Blaze plans differing only in WHICH opposing creature shared a signature and the dedup kept the
  higher static plan value -- an unsearched pick in the search window. On the split board (Grove 2/2 + Wave 3/3, Blaze +
  Blood, landfall) the menu held only Blaze@Grove (3 plans); after the fix 5 plans, incl. Blaze@Wave + Blood (both die,
  opp 20 -> 14). So the USER's split ("hit different targets with blood and blaze and kill them both") was UNREACHABLE
  in the duel before this fix, under either B1 form. Goldfish Burn digest unchanged (b24f545228a29efb); the 3 identity
  duel deals unchanged.
* 6ed04569a: side B's shared-mulligan key now includes b_flags (two arms would otherwise share one B mulligan).
* b_flags POWER: MTG_BURN_ORDER=false alone left all 3 deals identical; {ORDER, M2_RULE, BLOOD_FIRST}=false on deal 001
  changed it (EE r8 -> EE r7, digests differ) -> b_flags reaches side B; ORDER alone just did not move those 3 games.
  Goldfish ORDER=false moves the digest (b24f... -> 0bc01974aa531e4c).
* Lever-on (levers N/L/R/all): goldfish identical (none fires without opposing creatures / with no main-2 B2 board in
  24 games); duel 3 deals identical (no trigger in those games). The A/B's identical-deal count measures trigger rate.
* 68f58f8af: MTG_BURN_BLOOD_FIRST_CAP (B1 alternative, default OFF) -- the cap without the only/high-value clause;
  keeps the two-equal-3/3s +3 trigger line the literal narrowing drops. A/B arm K.
* A/B: 200 jobs (40 deals x C/N/L/R/K), build/scratch/duel/burn-order/ab/manifest.json; run_ab.sh; compare.py.
