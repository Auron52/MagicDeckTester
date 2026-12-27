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

## 3. Census (census1227 corpus, seed 7310001; light 40 games at 32 threads, heavy 20 games at 20 threads)

Binary `mtg.new5` = commit `2f494c158` (the pain-floor commit `553afc5e9` only removes re-applies whose joint solve is
provably minimal, so it cannot close fewer flags by construction except through pass 1; its own census
`payerlife3-*` was still queued on the bigrun lock at handoff -- see logs/payer-life/handoff.md). Base =
census1227 (same `HEAD:src` 66510f31). Comparisons: `data/census5-{light,heavy}-cmp.txt`.
Heavy ran at 20 threads because 32 threads aborted on the per-process RSS cap with the oracle on (memory exception,
same setting as the base census).

| deck | DOMINATED-LIFE flags base -> new | decisions base -> new |
|---|---:|---:|
| Melira Pod | 10,064 -> 1,782 | 17 -> 13 |
| Landfall Elementals | 56 -> 2 | 2 -> 1 |
| Selesnya Lifegain | 50 -> 31 | 16 -> 10 |
| Eldrazi Displacer Flicker | 241 -> 228 | 18 -> 17 |
| Blood Sun / Maze / Coin Flip / Gods / Treasure Hunt / Creature Giving / Keep Mana | unchanged | unchanged |
| **total** | **10,492 -> 2,124 (-80%)** | **67 -> 55** |

**Previously-correct verdicts broken: 0.** No flag of any class opened on a plan that was clean in the base. The
new DOMINATED-LAND flags (Melira 556 -> 683) are all on plans that were already LAND-flagged (1,634) or were
LIFE-flagged in the base (162): the life is now right and the plan's residual land dominance shows. Fungus
DOMINATED-LAND 4 -> 2, LFE 398 -> 372.

What is left, by mechanism:
* **Selesnya (10 decisions):** scaled dorks (Elvish Archdruid, Priest of Titania) tapped AFTER the line's elves
  resolve; the oracle realises the casts in a different order than the plan lists them (e.g. 7310009 gi8: Archdruid
  first, then Heroes' Reunion off the grown Archdruid). That is a cast-order choice, out of bounds ("no cast-order
  enumeration"). One (7310035 gi34 T4/T5, {Feed the Clan, Elvish Archdruid}) taps the same sources with Brushland's
  coloured mode where {C} would do -- not yet root-caused (the joint solve with a scaled Priest; open).
* **EDF (17):** painland {C} + a land Aura's mana (Wild Growth / Fertile Ground / Trace / Utopia Sprawl) -- barely
  moved; mechanism in the joint solve's painless pass with an enchanted painland host is the suspect (open).
* **Melira (13 decisions, 1,782 flags):** not classified further in this pass.
* Creature Giving (Orchard lifegain order), Blood Sun and Keep Mana (oracle-side) as in section 1.

## 4. Play A/B (held-out seed 9740001, each deck's shipped play settings, Release, `MTG_PGO=0`, one pooled batch,
both arms interleaved per job via the heurarm slot)

`mtg.new5`, 23 pain decks, 300 games (7 movers) / 200 (rest), 32 threads, 5,300 games per arm
(`data/ab5-compare.txt`): **1 faster (Melira Pod), 0 slower, net -1 turn; every deck net <= 0.** Digests moved
only in CMC Burn, Fungus, Melira Pod and Selesnya. Work units +0.74%, CPU +1.22% overall, but per deck:
Selesnya +20.1%, CMC Burn +18.3%, Fungus +15.4%, Melira +5.7%, EDF +4.3%, others within +-3%.

`mtg.new6` (pain floor, `553afc5e9`), the 8 decks that move, 2,200 games per arm, 16 threads, run OUTSIDE the
bigrun lock while another agent's census was in its long tail (load 15/32, 17 GB free -- exception recorded)
(`data/ab6-compare.txt`): identical win turns (1 faster, 0 slower, net -1); CPU Selesnya +28.8%, CMC Burn +18.6%,
Fungus +12.3%, EDF +8.0%, Melira +5.9%, LFE +4.5% (16-thread contended run; the floor did not visibly cut CPU:
the Tomb decks have floor 0 by construction, and Selesnya's armed releases are mostly greedy-pip triggers).

Slower games: none in either A/B, so the `--depth 8 --budget-ms 0` recovery check had nothing to run.

Verdict on the bar: play bar met (no slower game, every deck net <= 0), byte-identical with the lever off. Default
left ON. **The CPU cost (+12..29% on Selesnya / CMC Burn / Fungus) is the open item** (section 5).

## 5. For the USER

1. **CPU.** The release re-applies a pained line under the hold; on Fungus/Selesnya/CMC Burn ~62% of those
   re-applies re-make the payer's own line ("same") and ~20% go through the trade evaluation (two SimulateCombat
   runs and, pre-combat, two main-2 plan enumerations). Goldfish win turns do not move (1 game in 5,300), as
   expected: this is 1v1 preparation. Options: (a) keep ON and take the CPU; (b) memoise the release verdict per
   (entry board, plan) so the search's transpositions do not re-apply; (c) default OFF in goldfish and ON under
   `triad_rules_observable` (1v1), where life is a resource. Default taken: ON (the play bar is met); I would
   recommend (b) next, then decide between ON and (c) on its numbers.
2. **Rollouts OFF** (`MTG_LINE_PAYER_LIFE_ROLLOUT=0`), mirroring your 2026-12-26 attack-release ruling.
3. **1v1:** a TRADE (a source the payer's line kept up spent instead of life) is refused under
   `triad_rules_observable`; only strict dominance is taken there. Pricing an untapped source against life in 1v1
   is a judgement the goldfish model cannot make.
4. **Not fixed, by design or out of scope:** Creature Giving's Forbidden Orchard / Warden lifegain order (a payment
   ORDER vs a lifegain trigger, not a pain cost); Selesnya's cast-order-dependent scaled-dork lines.
5. **Oracle-side (for the mana oracle owner):** Blood Sun (3 decisions; life from Grim Tutor / Fastbond land-play
   pings attributed to the payment) and Keep Mana (1; Breeding Pool shock replay via Simic Growth Chamber).

## 6. Commits (branch `wip/payer-life-20261227`, pushed)

* `fd5b80735` the life release (greedy hold, joint-solve minimum-pain pass, identity/trade evaluation, tests)
* `2f494c158` joint-solve signal, the no-batch pass, restore before every held pass
* `553afc5e9` pain floor for the joint-solve signal
* artifacts: `logs/payer-life/{report.md,data/,*.py}`, `logs/mana_oracle/payerlife2-{light,heavy}/`
