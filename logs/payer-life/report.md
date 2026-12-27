# Payer life-cost ranking (DOMINATED-LIFE), 2026-12-27

Branch `wip/payer-life-20261227` (base `2c4e0f781`, `HEAD:src` 66510f31 = the census1227 binary's source).
Lever: `MTG_LINE_PAYER_LIFE` (default ON, per-job heurarm slot `LINE_PAYER_LIFE`); beyond-horizon rollouts
`MTG_LINE_PAYER_LIFE_ROLLOUT` (default OFF, mirroring the attack release's 2026-12-26 ruling). Diagnostics:
`MTG_LINE_PAYER_LIFE_STATS=1`, `MTG_LINE_PAYER_LIFE_TRACE=1`, `MTG_LINE_PAYER_LIFE_ALWAYS=1`.

## 1. Classification of the 12-27 census DOMINATED-LIFE flags

10,492 flags, 67 distinct decisions (seed x gi x turn x phase x plan).

| deck | decisions | flags | mechanism | side |
|---|---:|---:|---|---|
| Melira Pod | 17 | 10,064 | Caves of Koilos / Llanowar Wastes coloured mode taken over a painless mana creature (Birds / Hierarch) or the land's own painless {C}; per-cast and cross-cast. One (gi2 T3) is a sac-victim case: Hierarch sacrificed to Carrion Feeder untapped | payer |
| Eldrazi Displacer Flicker | 18 | 241 | Brushland / Adarkar Wastes / Yavimaya Coast coloured mode while the {C} mode plus the land Aura's mana (Wild Growth, Fertile Ground, Trace of Abundance, Utopia Sprawl/Overgrowth) pays; some Aether Hub energy | payer |
| Selesnya Lifegain | 16 | 50 | Brushland / Horizon Canopy over elf dorks; multi-cast lines paid by the joint prepay (see 2.3) | payer |
| Landfall Elementals | 2 | 56 | Fiery Islet over Smokebraider | payer |
| Maze's End | 2 | 14 | Thran Portal | payer |
| Gods | 1 | 3 | City of Brass | payer |
| Coin Flip | 1 | 1 | Shivan Reef | payer |
| Treasure Hunt | 1 | 3 | Fiery Islet | payer |
| Creature Giving | 5 | 30 | NOT pain: Forbidden Orchard tapped after Soul/Essence Warden is out gains life from the opponent's Spirit token; the "more life" line taps the Orchard before the Warden. Payment ORDER vs a lifegain trigger, not a life cost | payer (not addressed: the release triggers on pain) |
| Blood Sun | 3 | 24 | Blood Sun removes City of Brass's ping; the life difference comes from Grim Tutor (3 life) / Fastbond land-play pings, i.e. from land plays, not payment | oracle-side attribution (suspected) |
| Keep Mana | 1 | 6 | No painful source in the deck; the +2 is a Breeding Pool shock replay via Simic Growth Chamber bounce | oracle-side (non-payment life) |

Payer-side, pain: 58 decisions / 10,432 flags. Payer-side, lifegain order: 5 / 30. Oracle-side: 4 / 30.

## 2. The fix (one place: the life release around the line payer)

### 2.1 Shape

`ApplyPlanDirectLifePay` (TurnSolver.cpp, "THE LIFE RELEASE") wraps the line payer's restart loop
(`ApplyPlanDirectLinePay`) the way the attack release does, and ApplyPlanDirect calls it for the payer's own line
and for the attack release's held re-apply alike. After the payer's own line:

1. If no life was paid for mana (`lifepay::t_pain` did not move), or no pick had a cheaper alternative
   (`lifepay::t_alt` did not move), it is done. Otherwise, unless a hidden event happened during the apply
   (`linepay::NcRechoiceAllowed`: *"make the tricky payment decision before we reveal the new cards"*) or the line
   stopped at a breakpoint, it re-applies the SAME plan from entry under `lifepay`'s hold.
2. Under the hold, payment ranks life first among the candidates it already has; nothing else changes:
   * the per-pip greedy (`TapForCostDirect`, ManaPayment.cpp) compares the candidate's life cost before its rank
     (Ancient Tomb on a generic pip, a painland's coloured mode, a filter fed by a painful source);
   * the joint solve (`TapForCostBacktrack`, SpellEffects.cpp), which pays a multi-cast line's prepay, widens its
     existing painless-first pass into a MINIMUM-PAIN solve: when the painless pass fails, the painful sources are
     allowed back in allow-sets of ascending total pain (at most 8 sources, 255 sets), so the first payable set is
     the least life any assignment pays; colourless-only pain (the Tomb) is withheld too under the hold;
   * a second held pass, only when the first bought no life and the plan pays two or more casts, declines the joint
     prepay so the casts pay one at a time in the plan's order (a mana creature the line casts, or a scaled dork it
     grows, then pays a later cast). Same plan, same order: no cast-order enumeration.
3. The held line replaces the payer's own only when it realises the plan IDENTICALLY (everything equal except our
   tapped/flex state, a vanishing float and our life) at STRICTLY more life, and either
   * it leaves untapped everything the payer's line left untapped (dominance), or
   * goldfish only (never under `triad_rules_observable`: in 1v1 an untapped source is an instant-speed option the
     goldfish model cannot price), the trade costs nothing the rest of the turn uses: pre-combat, combat
     (`SimulateCombat` on both boards: same damage, same won state), the end-step ping sweep, and main 2 (an
     untapped superset after combat, or no land drop open with a land in hand and the main-2 plan menu a superset).
   Otherwise the payer's own line is restored (output channels included).

Rules kept: life is a tie-break after feasibility (the payer's own line is computed first and a held line that drops
or changes anything is refused, so no cast is ever lost for life); the mana system adds no search branch (the hold
re-pays one plan the search already chose); no cast-order enumeration; nothing runs inside the search window except
the payer's own deterministic payment; armed boards (Prevent Damage's `dmgev` policy) and the mana oracle's own
applies are untouched; beyond-horizon rollouts are OFF by default (`MTG_LINE_PAYER_LIFE_ROLLOUT`).

Byte identity: with `MTG_LINE_PAYER_LIFE=0` the new binary's digests equal the base binary's (5 decks, 28 games,
seed 9790001: Fungus, Selesnya, Melira Pod, CMC Burn, Vampires, all identical). Every new path is under the hold,
and the counters it reads are never read by a payment.

### 2.2 Unit tests (`test/unit/test_line_payer_life.cpp`, 7 cases)

* Fungus 1065 T4: Saproling Migration paid with Forests, the Tomb stays up (life 20); off arm: Tomb pays (18).
* Fungus 1035 T4: Beastmaster Ascension paid with three Forests.
* The Tomb MUST pay: Tomb + 2 Forests, {Migration, Llanowar Elves}: both arms tap everything at life 18 (the later
  green pip needs the Forest; nothing is dropped).
* Melira Pod 7310003 gi2 T2: Carrion Feeder's {B} from Birds of Paradise instead of Llanowar Wastes (life 19, a
  trade the turn does not miss); with Ignoble Hierarch the trade costs exalted damage and the payer's line stands.
* Melira Pod: Feeder + Melira in one plan pay painlessly in both arms.
* A lone painful source still pays.
* A two-cast joint solve (Tomb first in battlefield order, three Forests) pays with Forests and leaves the Tomb up.

### 2.3 Bugs found on the way

* The joint prepay ignored the greedy hold entirely (multi-cast lines never improved): fixed by the minimum-pain
  solve and the no-batch pass above.
* The identity test compared the float's prepay booking record (`prepay_wild_true`) even when the float vanishes:
  a line that over-produced (the Tomb's second {C}) never matched the held line. Masked with the float.

RESULTS-PLACEHOLDER
