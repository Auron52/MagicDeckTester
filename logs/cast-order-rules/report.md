# Cast-order rules (a)(b)(c)(e) + AA Wild Growth first + (d) diagnosis -- report (2026-12-28)

Branch `wip/cast-order-rules-20261228` (worktree `.claude/worktrees/cast-order-rules`), base origin/phase-1-2-deck-analyzer
1c03cf1c4. Scratch: `/workspaces/MagicDeckTester/build/scratch/cast-order-rules/`. Engine binary for every measurement:
`mtg.ab` = the branch Release build of e4fcc281e (`MTG_PGO=0`).

Commits: e4fcc281e (rules (a)(b)(c)(e) + AA Wild Growth first + diagnostics, rules ENFORCED on every order),
7c33dcc11 (the CastOrderPin is honoured; `MTG_CAST_ORDER_RULES_ONLY_SHORT`, DEFAULT ON pending the USER: the rules' order
is used only when the given order does not pay sequentially; rule (e) removed), 6899a51f0 (draft report, (d) diagnosis).
Binaries: `mtg.ab` = e4fcc281e (sections 2-4), `mtg.ab2` = 7c33dcc11 (sections 5-6, 8, 10), both Release, `MTG_PGO=0`.

## 1. What was implemented

* `TurnSolver::ApplyManaCastOrderRules` (src/ai/TurnSolver.cpp), one deterministic permutation of the plan's own casts,
  run first in `ApplyPayableCastOrder` (src/ai/ManaPayment.cpp), i.e. before the payable-order decider
  (`PayableCastOrderCoreImpl`). No search, no fallback of its own; the decider still runs after it exactly as before.
  Flag `MTG_CAST_ORDER_RULES` (heurarm `CAST_ORDER_RULES`, DEFAULT ON; =0 -> byte-identical to the base). Keyed on card
  data only:
  * (a) grow the count before tapping it: creature casts a count-scaled dork counts (`ScaledDorkCountsCard`) go to the
    front, cheapest first, when such a dork can tap this turn (board, untapped and able to tap; or cast with haste).
  * (c) a `land_tap_bonus` cast (Gauntlet of Power, Vernal Bloom, Mirari's Wake) goes to the front when an untapped land
    of ours matches the bonus.
  * (b) a same-turn reducer (`CountSameTurnReducers`: subtype / colour / chosen type / buyback / Anvil) goes just before
    the first earlier cast it discounts; it does not pass a ritual or a reducer that discounts it back.
  * (e) an X spell goes just after the last same-turn producer cast (`rock_mana`). **Removed in 7c33dcc11:** 0 moves in the 7,500-game ab1 A/B and in every census repro, so it bought nothing (USER ruling: drop orders that buy nothing).
* `AaWildGrowthFirst` (src/ai/DecisionProviders.cpp, top of `AccomplishedAlchemistProvider::ArrangeCastOrder`), flag
  `MTG_AA_WG_FIRST` (heurarm `AA_WG_FIRST`, DEFAULT ON). When the AA list puts Utopia Sprawl before a plain land Aura
  (Wild Growth): Wild Growth moves ahead of Sprawl when that order pays sequentially (`OrderPaysSequentially`, the chain
  "Wild Growth, then Sprawl on a still-untapped host"); if it does not pay and the Sprawl-first order does, Sprawl stays
  first (the USER's two-condition fallback: the Sprawl colour is needed AND the chain cannot be afforded); if neither
  pays, Wild Growth first. The USER's words are in the code comment.
* Diagnostics (default off, no play effect): `MTG_CAST_ORDER_RULES_STATS` (moves per rule, strict-rank conflicts per
  provider, the both-Auras census), `MTG_AA_WG_FIRST_STATS`, `MTG_ORDER_INVENTORY` (every order-moving stage, per provider,
  with before -> after), `MTG_PO_TRACE` (the decider's outcome per call).

## 2. Census cases (single-game repros, `MTG_MANA_ORACLE=3`, rules off vs on, same binary)

| case | rule that moves | APPLY-DROP-ORDER off -> on |
|---|---|---|
| Elves 7310004 gi3 T3 | (a) | 2 -> 0 |
| Elves 7310007 gi6 T3 | (a) | 5 -> 0 (the (e) board is no longer reached at this base; see (e)) |
| Elves 7310018 gi17 T3 | (a) | 8 -> 0 |
| Elves 7310023 gi22 T3 | (a) | 1 -> 0 |
| Elves 7310026 gi25 T3 | (a) | 1 -> 0 |
| Selesnya 7310009 gi8 T3 | (a) | 1 -> 0 |
| Selesnya 7310038 gi37 T3 | (a) | 2 -> 0 (the game diverges earlier with the rules on) |
| Walls 7310019 gi18 T3 | (a) | 14 -> 0 |
| Buyback 7310012 gi11 T4 | (b) Memory Crystal | 2 -> 0 |
| Beasts 7310032 gi31 T4 | (b) Urza's Incubator | 2 -> 0 |
| Shades 7310014 gi13 T5 | (c) Gauntlet of Power | 18 -> 0 |
| Cyclone 7310040 / 7310002 / 7310013 | none ((d), not implemented) | unchanged |

Outputs: `build/scratch/cast-order-rules/rep/<Deck>-<seed>-{off,on}.txt`.

**Under the shipping default ONLY-SHORT (`mtg.ab2`, 7c33dcc11), every (a)(b)(c) case still clears.** Line counts of
`APPLY-DROP-ORDER` (`grep -c`, so a case counts its summary line too), off / enforced / only-short: Beasts 7310032
3/0/0, Buyback 7310012 3/0/0, Elves 7310004 3/0/0, 7310007 6/0/0, 7310018 9/0/0, 7310023 2/0/0, 7310026 2/0/0,
Selesnya 7310009 2/0/0, 7310038 3/0/0, Shades 7310014 28/0/0, Walls 7310019 15/0/0; Elves 7310033 (the new light-census
APPLY-DROP below) 0 under only-short; Cyclone 7310013 2/2/2 and 7310040 8/8/8 ((d), untouched). So no census case
depends on enforcing the rules on an order that already pays by the walk: the walk and `OrderPaysSequentially` did not
disagree on any of them. Outputs `build/scratch/cast-order-rules/rep2/<Deck>-<seed>-short.txt`.

## 3. Census of the affected decks (`scripts/mana_oracle.py`, seed 7310001, rules off vs on)

* Light (elves, selesnya, beasts, cyclone, stompy, wellwisher; 40 games): APPLY-DROP-ORDER elves 17 -> 0, selesnya 3 -> 0,
  beasts 2 -> 0, cyclone 8 -> 8 ((d)). Reports `logs/mana_oracle/cor-light-{off,on}`.
  NEW: elves APPLY-DROP 0 -> 21, that is ONE decision, seed 7310033 gi32 T4, plan {Elvish Visionary x2, Priest of Titania, Llanowar Elves}. The same
Llanowar drop exists in the off arm (classified DROP-COVERED there, because the realised line equals another menu plan);
with the rules the realised line also pays a Visionary draw, so it no longer equals a menu plan and is re-classified
APPLY-DROP. Realised order Llanowar, Visionary, Visionary, Priest; the oracle pays Llanowar from a Forest and taps the
Archdruid after it -- a PAYER source choice (the count-scaled dork tapped before its grower resolves), not an order
defect, and not caused by the rules. Also selesnya PHANTOM 9 -> 13, elves ORACLE-GAP +1 (game drift).
* Heavy (buyback, shades, walls, hydras, accomplished_alchemist; 20 games): APPLY-DROP-ORDER 34 -> 0 (buyback 2, shades 18,
  walls 14), PHANTOM 129 -> 53 (shades 90 -> 15), no new class, no new APPLY-DROP. AA identical in every class.
  Reports `logs/mana_oracle/cor-heavy-{off,on}`.

### 3b. Census of the shipping default ONLY-SHORT (`mtg.ab2`, same decks / games / seed; `logs/mana_oracle/cor-{light,heavy}-short`)

MISS light 203 (off) / 196 (enforced) / **170 (only-short)**; heavy 176 / 143 / **142**. ORACLE-GAP unchanged (49 / 3).
Per deck, off -> only-short (enforced in brackets):

* APPLY-DROP-ORDER: elves 17 -> 0, selesnya 3 -> 0, beasts 2 -> 0, buyback 2 -> 0, shades 18 -> 0, walls 14 -> 0; cyclone 8 -> 8
  ((d)). The same clearing as enforced.
* APPLY-DROP: elves 0 -> **0** (enforced 21: the 7310033 re-classification above does not happen under only-short); beasts
  6 -> 6 in every arm. ENUM-GAP, ORACLE-GAP: identical per deck.
* PHANTOM: shades 90 -> 84 (enforced 15), others unchanged. Under only-short Shades' Gauntlet-first moves are mostly
  undone (the given order pays), so fewer of the enforced arm's PHANTOM clearings carry over.
* Informational classes only drift: elves CONTINUATION-DIFFERS 376 -> 394, DROP-COVERED 446 -> 347; DOMINATED-LAND elves
  +1, selesnya +1, walls +7; DOMINATED-CREATURE elves 33 -> 24.

**No new flag of any defect class (ENUM-GAP, APPLY-DROP, APPLY-DROP-ORDER, ORACLE-GAP, UNMODELED) under only-short.**

## 4. Play A/B (ONE pooled `mtg --batch`, 25 decks x 300 games per arm, seed 7340001, play settings, `MTG_PGO=0`)

`build/scratch/cast-order-rules/ab1.cmp.txt`. Arms: rules + AA-WG-first both off vs both on (per-job heurarm flags).

| deck | faster | slower | net turns | units | cpu | digest |
|---|---|---|---|---|---|---|
| elves | 4 | 0 | -4 | +2.37% | -0.06% | moved |
| selesnya_lifegain | 3 | 0 | -3 | -1.81% | -3.50% | moved |
| shades | 1 | 0 | -1 | -1.91% | -3.49% | moved |
| accomplished_alchemist | 0 | 0 | 0 | +0.06% | -0.56% | moved |
| beasts | 0 | 0 | 0 | -0.01% | -1.73% | moved |
| buyback | 0 | 0 | 0 | +0.18% | +1.48% | moved |
| dragonstorm | 0 | 0 | 0 | +0.03% | -0.22% | moved |
| panglacial_ramp | 0 | 0 | 0 | +0.01% | -3.22% | moved |
| stompy_surprise | 0 | 0 | 0 | +0.01% | -0.47% | moved |
| walls | 0 | 0 | 0 | +0.67% | -1.25% | moved |
| 15 other decks | 0 | 0 | 0 | 0.00% | (noise) | identical |
| **TOTAL** | **8** | **0** | **-8** | **+0.03%** | **-0.66%** | |

**Slower-game recovery:** there are NO slower games, so the d8 b0 replay set is empty (`d8.gen.txt`: 0 jobs).

## 5. Does the decider's fallback run less? (USER ruling 1) -- `MTG_PAYABLE_ORDER_STATS` + `MTG_ORDER_INVENTORY`

8 decks (elves, shades, walls, beasts, buyback, selesnya, wellwisher, hydras) x 30 games, seed 7360001, one process per arm
(`build/scratch/cast-order-rules/po2_{off,enf,short}.err`). Apply site of the payable-order decider, plus the
order-moving picks of every existing order search:

| arm | decider entered | default order pays | perm rescue | hoist rescue | unlock-order picks | all fallback picks | rule moves |
|---|---|---|---|---|---|---|---|
| rules off | 379,480 | 313,154 | 23,747 | 26 | 6,260 | 30,033 | 0 |
| rules ENFORCED (e4fcc281e) | 379,492 | 311,017 | 24,702 (+4%) | 1,083 (x42) | 382 | 26,167 | 43,068 |
| rules ONLY-SHORT (7c33dcc11 default) | 379,613 | 313,240 | 23,669 (-0.3%) | 26 | 382 | 24,077 (-20%) | 12,300 |

* The decider is ENTERED as often in every arm (its domain test reads the plan, not the order). What changes is how often
  its fallback has to move an order.
* ENFORCED: the unlock-order searches almost vanish (6,260 -> 382: rule (b) puts Beasts' reducers first, so
  `unlock:spell-reducer` 5,070 -> 0 and `unlock:devotion` 873 -> 130), but the decider's own rescues GROW. Rule (c) moved an
  amplifier ahead of the cast that pays for it, and the decider put it back: Shades "Dark Ritual, Gauntlet -> Gauntlet,
  Dark Ritual" x783, then the decider "Gauntlet, Dark Ritual -> Dark Ritual, Gauntlet" x653; "Sol Ring, Crypt Ghast"
  x301 then reverted x175; Hydras "Nature's Lore, Vernal Bloom -> Vernal Bloom, Nature's Lore" x482, then reverted
  (maker/reveal hoist) x482.
* ONLY-SHORT keeps the unlock-order saving and removes the churn: fallback picks -20% overall, decider rescues back at the
  off level. 30,768 of the 43,068 enforced moves were on an order that already paid (kept-given a=12,890 c=3,986
  b=13,565).

## 6. Three-arm play A/B on 7c33dcc11: off / ENFORCED / ONLY-SHORT

ONE pooled `mtg --batch` (`mtg.ab2`, 25 decks x 300 games x 3 arms = 22,500 games, seed 7340001, play settings, per-job
heurarm flags; `MTG_CAST_ORDER_RULES` + `MTG_AA_WG_FIRST` off / on, `MTG_CAST_ORDER_RULES_ONLY_SHORT` off / on). It ran
beside the odometer chain at 16 threads, at the coordinator's instruction. Files: `build/scratch/cast-order-rules/ab2.cmp-{enf,short,enf-short}.txt`.
Net = sum of per-game win-turn changes (a non-win counts 9); negative is faster.

| deck | off -> ENFORCED f/s/net, units | off -> ONLY-SHORT f/s/net, units | ENFORCED -> ONLY-SHORT f/s/net |
|---|---|---|---|
| elves | 4/0/**-4**, +2.37% | 3/0/**-3**, +2.94% | 0/1/+1 (gi98, 3 -> 4) |
| selesnya_lifegain | 3/0/**-3**, -1.81% | 3/0/**-3**, -1.63% | 0/0/0 |
| shades | 1/0/**-1**, -1.91% | 0/0/0, -0.31% | 0/1/+1 (gi227, 5 -> 6) |
| accomplished_alchemist | 0/0/0, +0.06% | 0/0/0, +0.06% | identical |
| beasts | 0/0/0, -0.01% | 0/0/0, -0.01% | moved, 0 |
| buyback | 0/0/0, +0.18% | 0/0/0, +0.14% | identical |
| dragonstorm | 0/0/0, +0.03% | 0/0/0, +0.03% | identical |
| walls | 0/0/0, +0.67% | 0/0/0, +0.69% | moved, 0 |
| panglacial_ramp | 0/0/0, +0.01% (moved) | identical to off | moved, 0 |
| stompy_surprise | 0/0/0, +0.01% (moved) | identical to off | moved, 0 |
| 15 other decks | identical | identical | identical |
| **TOTAL** | **8 faster, 0 slower, net -8; units +0.03%** | **6 faster, 0 slower, net -6; units +0.04%** | **0 faster, 2 slower, net +2** |

* Both arms are net-faster than the committed tree with **zero slower games**, so the d8 b0 replay set against the committed
  tree is EMPTY for both. ONLY-SHORT gives back 2 of ENFORCED's 8 (Elves gi98, Shades gi227); it leaves the USER lists
  (Stompy, Panglacial) byte-identical to off, where ENFORCED moved them for 0 turns.
* AA (rules + Wild Growth first): identical play in both arms vs off, as in ab1. `[aa-wg-first]` over the ENF + SHORT
  arms: Wild Growth first 92,076, Sprawl-first fallback 1,896, neither order pays 230,888 (Wild Growth first).
* Rule moves over both rule arms: a=254,058 c=633,453 b=359,986; under ONLY-SHORT the move was undone because the given
  order paid a=151,147 c=491,876 b=45,468 times (most of (c) is Panglacial's Mirari's Wake / Exploration, which the
  USER's list already orders and which pays as given).

**CPU.** The ab2 `cpu` column is not usable: it ran beside the odometer chain, and decks with byte-identical play moved
-7% .. +39% (Panglacial +38.6%, Angels +19.6%, Stompy +16.7%, all `same` digest). `units` (deterministic search work) is
the cost measure above: total +0.03% (enforced) / +0.04% (only-short). A paired probe (`cpu2`, the arms interleaved in one
2-thread lane batch, `build/scratch/cast-order-rules/cpu2.out`), CPU seconds off vs only-short:
Elves 35.9 / 43.6 vs 41.3 / 42.5 (two pairs; mean +5.5%, units +2.9%); Selesnya 75.8 / 79.3 vs 70.8 / 73.8 (mean -6.8%,
units -1.6%); **Panglacial 4,565 vs 5,395 (one pair, +18%, at IDENTICAL play and units +0.00%)**. That last one is real
overhead the unit count does not see: rule (c) moves Mirari's Wake ahead of Exploration in ~630,000 Panglacial orders, and
ONLY-SHORT then spends a sequential walk (`OrderPaysSequentially`) to confirm the given order pays and puts it back. So
ONLY-SHORT leaves the USER's Panglacial play untouched but not its cost. Cheap fix (proposal, not built): skip the rules
for a provider whose own strict rank already orders the pair (the conflict the stats already detect), which makes
Panglacial and Stompy exactly the off arm in play AND cost.


**Slower-game recovery (d8 b0).** Against the committed tree neither arm has a slower game, so the bar's replay set is
empty for both. For the only-short vs enforced choice the two games ONLY-SHORT gives back were replayed at `--depth 8
--budget-ms 0` (`ignore_play_profile`, `MTG_PGO=0`, one lane batch, `build/scratch/cast-order-rules/d8b.out`):
Elves gi98 off 4 / enforced 3 / only-short 4; Shades gi227 off 6 / enforced 5 / only-short 6. Depth does not recover them,
because what differs is how a plan's casts are ORDERED (realised in play and in every rollout), not a branch the search
can take. Neither is clairvoyance (both arms see the same cards), so no `MTG_NC_SEARCH` check applies.

**Why ENFORCED wins those two games (single-game repros, `MTG_CAST_ORDER_RULES_STATS=1 MTG_ORDER_INVENTORY=1`, logs in
`build/scratch/cast-order-rules/rc/`):**
* **Elves gi98 (3 vs 4).** The games split at T1: enforced casts Elvish Mystic, only-short Allosaurus Shepherd. That is
  a search choice, so the cause is in how later turns are valued. The only orders the rules moved in this game are rule
  (a)'s, putting Leaf-Crowned Visionary ({G}{G}) before Galadhrim Brigade (both Elves a Priest of Titania counts;
  cheapest first). Only-short keeps the given order Brigade -> Visionary because it also pays. Visionary first matters
  for its cast trigger, not for mana: "whenever you cast an Elf spell, you may pay {G}: draw" fires on the Brigade (and
  both lords' +1/+1 are on board for the attack). Enforced plays T3 Visionary -> Brigade + squad copy and attacks for 19
  (lethal); only-short reaches a T3 board without that line and wins T4. **No mana-based trigger covers this:** it is a
  lord / cast-trigger order, a deck cast-order item ("Leaf-Crowned Visionary before the other Elf spells when its draw
  can be paid"), which is the USER's to approve for Elves.
* **Shades gi227 (5 vs 6).** The games split at T4 (board 5 Swamps + Crypt Ghast). Enforced casts Gauntlet of Power,
  then Increasing Ambition (fetching Exsanguinate), then on T5 Exsanguinate for X=13 (5 Swamps x 3). Only-short casts
  Ambition + Phyrexian Arena on T4 and Exsanguinate for X=7 on T5, winning T6. Every rule move in the game is (c),
  Gauntlet first. At T4 itself both orders of {Ambition, Gauntlet} pay (Gauntlet first just leaves 2 more mana unused).
  The difference is in the rollouts' later turns, where plans such as {Ambition, Gauntlet, Exsanguinate} are realised:
  with Gauntlet first every later Swamp taps for 3 and Exsanguinate's X (taken from what is left) grows. Only-short
  keeps the given Gauntlet-last order because it also pays, so the search values the Gauntlet-now line less.
  **A narrower trigger does cover this one:** keep the amplifier-first order when the plan also casts an X spell.

**The narrower-trigger prototype, measured and DROPPED.** `MTG_CAST_ORDER_RULES_SHORT_XKEEP` (under only-short, keep the
(c) order when the plan also casts an X spell; diff kept in `xkeep-prototype.diff`, source reverted). ONE pooled batch
(`mtg.ab3`, elves / shades / stompy / panglacial / selesnya / walls x 300, seed 7340001, 16 threads beside the odometer
chain, plus two identity controls that reproduced ab2's only-short digests byte for byte; `build/scratch/cast-order-rules/xk.out`):
**0 games changed on any deck vs only-short.** Shades gi227 stays 6; Panglacial's digest moved for 0 turns and +0.00% units;
the other four decks are byte-identical. It buys nothing, so per the USER's rule it is not proposed.

So the X-spell explanation of Shades gi227 is refuted. The surviving explanation is EXTORT (Crypt Ghast: "whenever you
cast a spell, you may pay {W/B}: drain 1"): on the T4 board, Gauntlet first pays Gauntlet (3 Swamps = 6, 1 floats),
one extort (the float), then Ambition (2 Swamps x 3 = 6); the enforced log shows exactly one drain at T4 (20 -> 19). In
the given order, Ambition first (3 Swamps, 1 floats), an extort paid from that float leaves 2 Swamps x 2 = 4 for
Gauntlet's {5}. So both orders pay the PLAN, and only the Gauntlet-first order also pays the extort the apply takes.
**Checked** (`MTG_MANA_ORACLE=3` at T4 of the only-short game, `build/scratch/cast-order-rules/rc/shades227-short-oracle-t4.txt`):
the menu holds {Ambition, Gauntlet}; realised in the given order it pays Ambition from 3 Swamps (float {B}) and Gauntlet
from the last 2 Swamps plus that float, ending at our life 20 (no extort), while {Ambition, Phyrexian Arena} ends at 22
(two extorts). The search took the Arena line. Enforced, Gauntlet first, the same plan pays one extort as well (the
enforced game log shows a drain at T4), and the search took it and won a turn earlier.
**Answer to the narrower-trigger question:** none was found that keeps both games and leaves the USER lists alone.
Elves gi98 is a cast-trigger / lord order (not mana: no mana trigger reaches it); Shades gi227 is about the line's
OPTIONAL payments (extort), which `OrderPaysSequentially` does not price. The fitting fix for the second is a
modelling one, not an order: make only-short's "does the given order pay" walk price the optional per-cast payments
the apply will make. That needs no new order and would leave Panglacial and Stompy alone (proposal, not built).

## 7. Conflicts with a deck's own (hand-written) order -- every deck/card pair the ENFORCED rules placed against it

From `MTG_CAST_ORDER_RULES_STATS` over the ab1 A/B (counts are realised orders, 300 games per deck):

| deck (provider) | pair the rules placed first | x | whose order it overrides |
|---|---|---|---|
| Stompy Surprise | Priest of Titania before Sol Ring | 2895 | **USER list** (`MTG_STOMPY_ORDER`, 2026-10-14: [1] 1-drop elves, [2] Sol Ring, [3-4] scaling elves) -- rule (a) |
| Stompy Surprise | Elvish Archdruid before Sol Ring | 2454 | **USER list**, as above -- rule (a) |
| Panglacial Ramp | Mirari's Wake before Exploration | 562730 | **USER-approved list** (2026-12-26: "Technically Mirari's Wake before Exploration might make sense in some rare cases ... Usually you want the other order for cost reasons.") -- rule (c) |
| Beasts | Krosan Warchief before Kaheera (Packleader out) | 640 | Beasts provider rank 7 (agent fix 8e0f4e1f4, 2026-11-22: Kaheera first so a later Warchief enters 3/3 and Packleader draws) -- rule (b) |
| Beasts | Urza's Incubator before 13 Beasts (Krosan Warchief x68636, Questing Beast x7538, Herald of Ilharg x7329, ...) | -- | generic tier (creatures before artifacts) -- rule (b) |
| Shades | Gauntlet of Power before Dark Ritual / Sol Ring; Crypt Ghast / Nirkana Revenant before Sol Ring | 14438 / 2432 / 6640 / 2976 | generic tier (no Shades list) -- rules (c), (b) |
| Wellwisher Elves | the Elves ladder (`MTG_ELVES_CAST_ORDER`, ON for this deck, USER list) | -- | rule (a) reordered the ladder's own pay trials (3 unit tests); fixed by the CastOrderPin, see section 8 |

The Stompy, Panglacial and Beasts decks moved with net 0 turns in the A/B: the override bought them nothing.

## 8. Unit tests and the CastOrderPin

* e4fcc281e (ENFORCED) failed 4 unit tests, all passing with `MTG_CAST_ORDER_RULES=0`: Beasts "Kaheera companion: hand
  entry ... site-9" (rule (b) moved Krosan Warchief ahead of Kaheera, so no Packleader draw) and 3 Elves ladder tests
  (rule (a) reordered the ladder's own pinned pay trial).
* 7c33dcc11: `ApplyManaCastOrderRules` returns under `castorderpin::Pinned()` (a provider's order trial judges ITS forced
  order), and ONLY-SHORT keeps a paying given order, which leaves Beasts' Kaheera-first rank alone. Full `mtg-test`
  (built with `./build.sh release -- --target mtg-test`): **5567/5567 pass** (`build/scratch/cast-order-rules/unittest2.log`).
* No unit test yet pins a rule's own behaviour (a)(b)(c) or the AA Wild Growth fallback; they are prototypes awaiting the
  USER's approval, and tests come with adoption.

## 9. (d) "Seething Song before Curator / Brainstorm" -- diagnosis only (full text: `report-d.md`)

* **7310040 gi39 T4 -- a real ordering defect on an EVALUATED, unplayed plan; zero play impact.** (i) Not played: the
  game played Bluffs, Song, Ponder, Cyclone, cycle Street Wraith x2 and won T4. (ii) In the evaluated {Song, Curator,
  cycle} plan the generic rank puts Curator (tier 10) before Song (tier 15); the decider's walk pools Cascade Bluffs as one
  wild unit and cannot model the filter CONVERTING floating ritual red into {U}{U}, so both orders read unpayable, the
  given order is kept and Song is dropped. The plan is UNDER-valued (never over-valued). Song -> Cyclone -> cycle Curator
  is moot here: Song -> Ponder -> Cyclone -> cycle Wraith x2 was found and played and beats it.
  **Proposed (USER decision, not adopted):** the decider's walk credits a filter land converting one floating unit into
  two of its colours (a modelling fix, no new order or search). Alternative: turn the drafted Cyclone order
  (`MTG_CYCLONE_CAST_ORDER`, Song 60 before Curator 84, written and default OFF) ON -- a USER cast-order call.
  Oracle note: the 2-cast {Song, Curator} plan is flagged PHANTOM in the same run although Song-first pays it.
* **7310002 gi1 T4 -- benign.** The dropped Song's net mana is unspent by the plan; the realised board equals the smaller
  plan {Curator, cycle Wraith}, which is on the menu. Proposal (USER): generalise `MTG_SL_RITUAL_SPEND_PRUNE` into a sound
  dominance fold (refuse a plan holding a ritual whose float none of its casts spends).
* **7310013 gi12 T4 -- oracle false positive.** The plan declares no land drop and is unpayable in every order; the
  oracle's "payable order" uses Island#20 from hand (the drop of a different plan), most likely via a post-Brainstorm
  continuation (mechanism B). A PHANTOM, for the oracle owner.

## 10. Inventory of the existing order searches (USER ruling 4: report only, nothing changed)

**What fires.** `MTG_ORDER_INVENTORY=1` over the whole deck pool at play settings (`mtg.ab2`, 88 decks x 20 games, seed
7350001, Triple Triad's crashing game 12 excluded; `build/scratch/cast-order-rules/inv2.err`, summary `inv2.sum.txt`).
20.3M apply calls; an order MOVED (non-default pick) by family, with the decks it moves on:

| family (flag that turns it off) | non-default picks | where (picks) |
|---|---|---|
| unlock-order domains (`MTG_PO_UNLOCK_ORDER`, all 13 domains; no per-domain flag) | 140,328 (+928 trailing) | untap-sorcery: Cipher 132,072; haste-unlock: Five Colour 5,558, Bruna 731, Jumbo Cactuar 377, Elves 149, Green Stompy 96, Boars 14; sac-ritual (incl. trailing): Zombies 966; ritual-reducer: Dragonstorm 191; devotion: Beasts 95; plan-haste: Elves 15 |
| decider, credited-producer domain (`MTG_PAYABLE_ORDER_RITUALS`) | 63,063 | Zombies 17,286, Worldfire 15,096, Cantrips 14,320, Cyclone 6,758, Storage Lands 4,305, Shades 2,472, Shadowborn 1,197, Sea Creatures 682, Fungus 503, NivMizzet 252, Five Colour 65, Bruna 58, Elves 41, Extra Turns 16, Giants 12 |
| decider, land-Aura domain = Sea's land-Aura order search (`MTG_PO_LAND_AURA_DOMAIN`) | 41,897 | Buyback 24,741, Enchanted Evening 8,131, Sea Creatures 3,365, Cipher 3,173, Triple Triad 1,960, Jumbo Cactuar 268, Eldrazi Flicker 122, Beasts 107, AA 19, Fungus 11 |
| the cast-order rules (this work, only-short) | 13,565 | Beasts 6,619, Panglacial 2,589, Walls 1,928, Buyback 1,475, Shades 377, Stompy 288, Elves 214, Selesnya 75 |
| decider, maker/reveal domain = the n<=7 permutation decider's base (`MTG_PAYABLE_ORDER`, the whole decider) | 6,221 | Keep Mana 4,938, Landfall 945, Red Elementals 133, Kithkin 114, Pirates 62, Hydras 29 |
| decider, domain-widen (`MTG_DOMAIN_WIDEN_ORDER`) | 5,182 | Five Colour |
| decider, sac-fodder (`MTG_SAC_FODDER_MENU`; the flag also shapes the menu) | 4,261 | Goblins 3,997, Fungus 264 |
| scaled-grower (`MTG_SCALED_GROWER_DECIDER`) | 58 | Merfolk Turns |
| structural dependency passes (attach / convoke / graveyard; not a search, no flag) | 12,246 | Vampires 5,575, Zombies 4,327, Donate 1,229, Shadowborn 1,115 |
| damage-order (`MTG_PO_DAMAGE_ORDER`) | 0 | default OFF |

Decider totals at the apply site: entered 5.41M, default order pays 4.66M, permutation rescue 117,756, hoist rescue 5,211,
none pays 454,750.

**What each buys: ONE pooled play A/B** (`mtg.ab2`, 300 games per deck, seed 7340001, play settings, 16 threads beside
the odometer chain; each family OFF on exactly the decks where it fired, vs the shipping default: ab2's only-short arm,
or a fresh default job for decks not in ab2; 64 jobs, 19,200 games; Triple Triad left out because another agent owns its crash; `build/scratch/cast-order-rules/fam.cmp.txt`).
Net = turns LOST with the family off (positive = the family buys turns):

| family OFF | faster | slower | net | units | per deck (net) |
|---|---|---|---|---|---|
| `MTG_PAYABLE_ORDER_RITUALS` (credited-producer) | 32 | 183 | **+180** | -17.1% | Shades +89, Zombies +85, Storage Lands +27, **Cantrips -19 (27 faster / 14 slower, units -24%)**, Worldfire -1, Cyclone -1, Extra Turns -1, Sea Creatures +1, 7 decks 0 |
| `MTG_PO_UNLOCK_ORDER` (13 unlock domains) | 6 | 65 | **+65** | +1.5% | Cipher +60, Elves +3, Green Stompy +2, Beasts +1, Dragonstorm -1, 5 decks 0 |
| `MTG_PO_LAND_AURA_DOMAIN` | 1 | 16 | **+15** | -0.4% | Sea Creatures +14, Buyback +1, 7 decks 0 |
| `MTG_PAYABLE_ORDER` (the whole decider) | 0 | 5 | **+5** | +0.1% | Kithkin +4, Pirates +1; Keep Mana and Landfall byte-identical, Red Elementals and Hydras 0 |
| `MTG_SAC_FODDER_MENU` | 0 | 0 | 0 | -7.3% | Goblins (units -8%), Fungus |
| `MTG_DOMAIN_WIDEN_ORDER` | 0 | 0 | 0 | +0.2% | Five Colour |
| `MTG_SCALED_GROWER_DECIDER` | 0 | 0 | 0 | +0.2% | Merfolk Turns |

* Turning the decider's call count down was the first ask of ruling 1: under ONLY-SHORT the decider is entered as often
  as before (section 5) and its rescues stay at the off level; the rules reduced the unlock-order fallback's picks (6,260
  -> 382 in po2), which is where their saving shows.
* Families that bought nothing at 300 games: `MTG_DOMAIN_WIDEN_ORDER` (Five Colour, 5,182 picks), `MTG_SCALED_GROWER_DECIDER`
  (58 picks) and `MTG_SAC_FODDER_MENU` (where it fired; it also costs Goblins 8% units). Keep Mana's and Landfall's
  decider picks (5,883) change no game. These are information for the USER, not proposals to remove anything: each was
  adopted against a specific census or ENUM-GAP defect that a 300-game play A/B may not reach.
* One family costs turns on one deck: the credited-producer domain on **Cantrips** (off = 19 turns faster and 24% fewer
  units). Worth a look by whoever owns Cantrips; not touched here.
* Not run: a census per family-off arm (heavy; the play A/B above is the ruling's minimum).

## 11. APPROVAL ITEMS (USER ruling 5: every cast-order change needs the USER's consent; nothing below is adopted)

**Historical prototype verdicts.** The USER clarified on 2026-12-29 that the
integration target is a reviewed complete order per affected deck, not this
generic rule pass. Section 14 supersedes the adoption recommendations below.

The branch ships each item DEFAULT ON only so it could be measured as the default; none lands on the shared branch
without the USER. Measurements: census sections 2-3b, play section 6 (25 decks x 300, seed 7340001), slower-game recovery
section 6. Where the USER's verdict is "no", the item is deleted, not left as a default-off lever.

| # | cast-order change | what it buys (census / play) | CPU | slower games / d8 b0 | recommendation |
|---|---|---|---|---|---|
| 1 | **(a) grow the count first**: creature casts a count-scaled mana dork counts go first, cheapest first, when such a dork can tap this turn | census: APPLY-DROP-ORDER elves 17 -> 0, selesnya 3 -> 0, walls 14 -> 0; play: Elves -3, Selesnya -3 turns (only-short) | units Elves +2.9%, Selesnya -1.6%; CPU tracks units (paired probe) | none vs the committed tree | APPROVE (under only-short) |
| 2 | **(b) cost reducer before what it discounts** (not past a ritual, not past a reducer that discounts it back) | census: buyback 2 -> 0, beasts 2 -> 0; the unlock-order fallback's spell-reducer picks 5,070 -> 0; play: 0 turns (Beasts, Buyback moved) | units ~0 | none | APPROVE (under only-short): it removes census defects and fallback work at no play cost |
| 3 | **(c) land-tap amplifier first** (Gauntlet of Power, Vernal Bloom, Mirari's Wake) when an untapped land of ours matches | census: shades APPLY-DROP-ORDER 18 -> 0; PHANTOM 90 -> 84 (enforced 15); play: Shades 0 under only-short (-1 enforced) | **Panglacial +18% CPU at identical play** (only-short's walk confirms the USER's Exploration-first order on every Wake move); provider-rank skip did not save CPU in the paired probe | none | HOLD until the Panglacial cost is reduced or the USER accepts it |
| 4 | **ONLY-SHORT** (`MTG_CAST_ORDER_RULES_ONLY_SHORT`): the rules' order is used only when the given order does not pay | vs ENFORCED: keeps the USER lists (Stompy, Panglacial), Beasts' Kaheera rank and the Elves ladder byte-identical to off; decider churn back at the off level (rescues 23,669 vs 24,702; hoists 26 vs 1,083); census identical (APPLY-DROP 0 vs 21) | fewer fallback picks (-20%) | gives back 2 games vs ENFORCED (net -6 vs -8); neither recovers at d8 b0 in either direction | APPROVE ONLY-SHORT over ENFORCED |
| 5 | **XKEEP prototype** (`MTG_CAST_ORDER_RULES_SHORT_XKEEP`, default OFF): under only-short, an amplifier moved by (c) keeps its place when the plan also casts an X spell | 0 games changed on 6 decks x 300 (Shades gi227 not recovered); Panglacial moved for 0 | +0.00% units | -- | DROPPED: buys nothing (not proposed) |
| 6 | **AA: Wild Growth before Utopia Sprawl** (`MTG_AA_WG_FIRST`), Sprawl first only when the Sprawl colour is needed AND the chain cannot be afforded | ab1 and ab2: 0 faster, 0 slower (AA play identical to off); census identical; fired 92,076 (WG first) / 1,896 (Sprawl fallback) / 230,888 (neither pays) | units +0.06% | none | **USER call**: it is the order the USER asked for and it is free, but ruling 5 says drop what buys nothing. I would keep it as the documented default because it is the USER's stated order and costs nothing, and say plainly it buys nothing measurable |
| 7 | **rule (e)** X spell after the producers | never moved an order (0 / 7,500 games, every repro) | -- | -- | already DROPPED (7c33dcc11) |
| 8 | **(d) 7310040 Song before Curator** -- two fixes, pick one | the plan is UNDER-valued, never played; zero play impact in any measurement | -- | -- | prefer the MODELLING fix (the decider's walk credits a filter land converting one floating unit into two of its colours; no new order). Alternative: turn the drafted Cyclone order `MTG_CYCLONE_CAST_ORDER` on (a USER cast-order list) |
| 9 | **(d) 7310002 ritual-spend dominance**: generalise `MTG_SL_RITUAL_SPEND_PRUNE` into a sound fold (refuse a plan holding a ritual whose float none of its casts spends) | benign today (the realised board equals a smaller menu plan) | removes work | -- | APPROVE as a sound dominance fold (collapse rule), to be built and measured |
| 10 | **Elves: Leaf-Crowned Visionary before the other Elf spells** when its draw can be paid (NEW, from the gi98 root cause; not prototyped) | the enforced arm's Elves gi98 gain (T3 vs T4) comes from this order, not from mana | -- | -- | a deck cast-order item for the USER; prototype only on request |
| 11 | **Skip the rules for a provider whose strict rank orders the pair** (default-off prototype) | 25 decks x 300: no faster/slower games, all digests identical; 518,154 rule skips | paired Panglacial ABBA: no CPU saving | -- | DROP as a CPU remedy; review the only-short payment walk itself |

## 12. Open questions for the USER (the work is not blocked on any of them; the branch's defaults are in brackets)

1. **ONLY-SHORT vs ENFORCED** [only-short ON]. Only-short keeps every census clearing, leaves the USER lists and the
   Beasts / Elves arrangements alone, and halves the decider's churn; it gives back 2 of enforced's 8 faster games
   (Elves gi98, Shades gi227; root causes in section 6). Recommend only-short. The narrower trigger tried for those two games (XKEEP) bought nothing and is dropped; Elves gi98 is a deck cast-order item (approval item 10), and Shades gi227 points at a modelling fix (only-short's walk does not price extort).
2. **AA Wild Growth first** [ON]: your order, zero measured effect in 15,000 AA games and the census. Keep it as the
   documented default, or drop it under "do not add orders that buy nothing"?
3. **(d) 7310040**: the decider's filter-conversion modelling fix (recommended), or the drafted Cyclone order ON?
4. **(d) 7310002**: build the ritual-spend dominance fold (a sound collapse)?
5. **(a), (b)** approved as above (items 1-2)? **(c)** clears a census gap but costs Panglacial CPU; hold it pending
   a cheaper only-short check, or accept the cost? **Item 10** (Elves Visionary-first) worth prototyping?

## 13. Follow-up prototypes after the approval request (2026-12-28, pending CPU verdict)

The committed follow-up source (`94ba15bf3`) contains three **default-off prototypes**: provider-rank skip
(`MTG_CAST_ORDER_RULES_LIST_SKIP`), an extort-aware only-short walk (`MTG_CAST_ORDER_RULES_SHORT_EXTORT`), and a
Cantrips payoff keep (`MTG_PO_PRODUCER_PAYOFF_KEEP`). None is approved or adopted. `mtg.ab4` built these edits and the
pooled `ab4` batch completed (`build/scratch/cast-order-rules/ab4.DONE`, rc 0).

The provider-rank skip arm versus the original only-short arm played 25 decks x 300, seed 7340001: **0 faster, 0
slower; all 25 aggregate digests identical; units essentially identical**. Its stats report 518,154 whole rule
skips, but these were already reverted by the only-short payment walk, so no play gain was expected. The pooled CPU
comparison is load-confounded (+22.7% overall, +14.1% Panglacial). The paired Panglacial ABBA probe (`cpu3.DONE`,
rc 0, 100 games per arm and repeat) found **no CPU saving**. Both repeats have identical digest and win turns;
the work units differ by just 16 of 24,148,582. The first short/skip arm was 3,403/2,321 CPU seconds and is
strongly warm-cache/load-confounded; the reverse repeat was 1,070/1,055 CPU seconds (skip 1.4% slower). The
provider-rank skip therefore does not justify item 3's Panglacial overhead. It avoids the only-short payment walk
for wholly skipped moves, but no net CPU saving appears in this sample; the cause of that cost balance is not yet
isolated.

The extort-aware arm on Shades x 300 gains exactly **gi227 T6 -> T5** versus only-short, with 0 slower games; this is
the earlier enforced-order gain. Shades' digest changes, work units 4,147,271 -> 4,081,665 (-1.58%). Its modeled
trigger-payment walk is therefore useful in this sample; its generality and CPU cost still need review. There is no
new cast-order rule in this prototype: it chooses between the already proposed rules order and the given order using
the modeled extort payment. The `ctrl` jobs (Elves, Selesnya, Stompy, Beasts, Shades) matched the corresponding
skip-arm digests, so the extort flag did not leak into those controls.

The Cantrips payoff keep remains default off. The pooled play A/B (`po-keep.json`, 300 games per arm,
seed 7340001, `build/scratch/cast-order-rules/po-keep.out`) completed on Cantrips, Storage Lands, Shades and
Zombies. Cantrips improves 5.2200→5.1400 turns with 22 faster and 2 slower games (gi23 and gi125, both
T5→T6). Work units fall 222,788,319→162,568,854 (−27.0%); CPU falls 5,130,813→3,647,809 ms
(−28.9% in the pooled run). The other three decks have identical average, digest and work units in both arms.
Their CPU readings are load sensitive and do not establish a speed change. The two slower Cantrips games are
queued for paired d8/b0 replay. An initial replay manifest used the pooled job's
starting seed with the changed game index; it played different physical games
and was stopped after the seed error was found. The corrected manifest
(`build/scratch/cast-order-rules/po-keep-replay2.json`, seeds 7340024 and
7340126 for gi23 and gi125) ran for 1 h 31 m with both lane workers still on
the first pair. It was stopped to free the two-core lane for PHANTOM landing
unit failures; `po-keep-replay2.err` and its partial output are retained. There
is no corrected-seed depth-8 verdict yet. The oracle census is also still
required before an adoption recommendation.

An attempted Cantrips 40-game oracle census on `mtg.ab4` at seed 7310001
(`cast-order-po-keep-{off,on}`, 2026-12-29) is **invalid**: both arms aborted
on the first game with `native main continuation has no current search horizon`
before producing a complete report. The binary predates batch 11's native
continuation fix. Rebase and rebuild this prototype on the landed engine before
repeating the census; the generated zero-flag headers are not verdicts.

## 14. Review boundary for cast-order integration (USER clarification, 2026-12-29)

The USER's requirement is to have a **reviewed order**. The `(a)`/`(b)`/`(c)`
pass is a measurement prototype, not the order to adopt. `ONLY-SHORT` protects
the given order only when its sequential walk says it pays. If that walk fails,
the generic pass can still move cards against a deck's own list (the Stompy,
Panglacial and Beasts conflicts in section 7). A CastOrderPin protects a
provider's trial, not every use of its ranked order. Thus neither guard by
itself meets the review requirement.

Before any cast-order adoption, start from each affected deck's existing
reviewed order, then draft the *actual* amended order and fallback in its
provider: every card governed by the order on its own line with a distinct
rank, including cards that the current generic pass leaves unlisted. Show the
proposed conditional moves and the exact condition for trying a fallback when
the preferred order cannot pay. Put `(a)`/`(b)`/`(c)` only into decks whose
complete order and fallback the USER approves. Preserve the existing USER
orders until their proposed amendments have that approval.
Then measure the provider implementation against both the current tree and the
prototype, including per-game changes, oracle flags and CPU, and add tests for
the reviewed order and fallback. Do not land `MTG_CAST_ORDER_RULES` as a
generic apply-site reordering pass on the basis of section 11's aggregate
results.

The inventory in section 10 also shows older payable-order fallback families.
It is a map for subsequent review of their priority and cost, not implicit
approval of those families or permission to replace a deck's reviewed order.

**Elves already has the reviewed cheapest-first order, but it is OFF for that
deck.** `ElvesBaseProvider::ElvesExplicitOrder` puts Elvish Clancaller (rank
80) before Immaculate Magistrate (rank 160), as the USER requested. It is ON
for Wellwisher Elves and default OFF for decks/Elves after the 2026-12-06
analysis found 20 unrecovered depth-8 slowdowns with the then-current list
(seven after two measured amendments; `docs/design/analysis-Elves.md` §Elves
cast order). Thus Elves 7310004 T3 uses the generic comparator and its
Magistrate-before-Clancaller order. The `(a)` generic pass partially restores
the user's list in that case. The integration task is to root-cause and amend
the existing Elves list and bring its default to the USER for a decision, not
approve a new generic `(a)` overlay as a substitute. The source list also has
some shared ranks from before the 2026-12-26 distinct-rank rule; an amendment
must give every governed card its own rank.

**Separate cast order from tap choice.** In Elves 7310004 T3, Clancaller adds
to the Archdruid already on the board, whose later tap can then pay for the
Magistrate. The reverse spell order cannot pay both; delaying the tap alone
cannot supply mana to a creature cast later. In contrast, Elves 7310033 T4
has a suitable cast order but the payer taps Archdruid before Llanowar Elves
grows it (section 3). That is a payment-source choice to fix in the payer,
without changing the reviewed cast order. Classify every `(a)` census case by
this distinction before changing a deck's order.

## 15. Priority after the USER's 2026-12-29 direction

The USER prefers completing reviewed orders that are not active, then drafting
complete orders for affected decks with none. Do not spend further sweeps on
small generic `(a)`/`(b)`/`(c)` tweaks for decks that lack an order. The old
approval items in section 11 remain historical prototype evidence.

| affected deck | current order status | next order work |
|---|---|---|
| Elves | USER-reviewed cheapest-first list exists, default OFF; Wellwisher uses the shared list ON | Root-cause the remaining unrecovered Elves games in `analysis-Elves.md`, amend the existing complete list and its payable ladder, measure, then present the amended list and default decision to the USER. |
| Stompy Surprise, Panglacial Ramp | USER-approved orders already ON | Retain them; the prototype's conflicting moves buy no turns in either deck. |
| Accomplished Alchemist | complete V2 order was USER-adopted 2026-11-19 and is default ON (`MTG_AA_CAST_ORDER_V2`); the older `MTG_AA_CAST_ORDER` proposal remains OFF | Count V2 among the reviewed orders. Treat the separate Wild Growth-first toggle as a possible amendment to V2, not as the missing order. |
| Unpredictable Cyclone | the earlier drafted order was reviewed, then superseded by the USER after its draw-turn result | Redraft the whole order if this deck is revisited; do not turn the old draft on for one Song/Curator case. |
| Selesnya Lifegain | complete agent draft exists, never reviewed or adopted | Refresh that draft to one distinct rank per card and submit it for review. |
| Walls, Buyback, Shades | no reviewed complete cast order identified in this stream | Draft complete per-deck orders; use the oracle cases to explain priorities and fallbacks. |
| Beasts | a provider rank protects Kaheera before Warchief on Packleader boards, but no complete reviewed order in this stream | Draft the full order around that established interaction rather than layering a reducer-first rule over it. |
| Soldiers | complete order is USER-approved and default ON (`MTG_SOLDIERS_ORDER`); the older `cast-order-rankings.md` adoption question is stale | Count the live order, then verify it against the all-deck completion standard. |
| Bruna, Vampires | agent cast-order drafts exist and are default OFF (`MTG_BRUNA_ORDER`, `MTG_VAMPIRES_ORDER`); neither has USER review recorded in its source | Refresh each complete draft, validate, then submit for review when the deck is not under active work elsewhere. |
| Donate | cast-order draft is default OFF; deck work is USER-paused | Defer until that work resumes. |

This table lists the decks implicated by the generic-rule prototypes; it is
not the coverage goal. The USER's goal is a complete, USER-reviewed and
validated order for **every deck**. The live suite has 84 deck keys
(`test/regression_cases.sh`); use the `--cast-order-report` inventory at
`build/scratch/cast-order-rules/inventory-20261229/` as a triage input, then
check the provider implementation, review record, validation and actual
default for each. The durable tracker is
`logs/cast-order-rules/order-coverage-2026-12-29.tsv`: it has 84 live
goldfish keys plus one provisional Wild Pair row absent from this tree.
The live-key stages are thirteen reviewed and validated, 25 reviewed and
awaiting validation, one reviewed but disabled (Elves), sixteen
unreviewed drafts, twenty needing a complete draft, eight needing a
provenance audit, and one USER-paused (Donate). These are **triage
statuses, not completion counts**; four of the live keys are deferred
while other agents work on those decks.
The tracker also records whether that provider directly overrides
`CastOrderRank` or `ArrangeCastOrder`, its direct base class, and the nearest
deck-specific source for each inherited hook. A missing deck-scoped hook identifies a
draft target, but does not rule out a recorded USER preference in a design
document. Rank uniqueness alone cannot certify a full order:
`ArrangeCastOrder` can implement one behind a tied rank report, and a unique
rank report can describe an unapproved proposal. The older
`docs/design/cast-order-rankings.md` also contains stale default statements
(AA V2 and Soldiers are examples), so source and dated rulings take precedence.

Defer decks undergoing substantial concurrent work: those agents may produce
their own reviewed orders. On 2026-12-29 the USER identified Shrines,
Panglacial Ramp, Cipher, Recursion, Last Stand, Flicker, Grozoth,
Triple Triad, Planeswalkers, Curses and Coin Flip as active. The tracker marks
the four matching suite keys (Panglacial Ramp, Cipher, Eldrazi Displacer
Flicker and Coin Flip) `deferred_active`; the other named decks are outside
this 84-key suite and stay out of this pass. Donate is USER-paused.

The USER also says the new decks in the 1v1 branch should be left alone until
goldfish deck orders are finished. Their order integration is lower priority
and does not block merging or rebasing the 1v1 branch. The live 84-key
part of the tracker is a snapshot of the current goldfish suite, not a
promise that the 1v1 branch has been inventoried. Add those decks only
after the goldfish pass and branch integration.

Start with the disabled reviewed Elves order, then the unreviewed complete
drafts and decks without an order that are free of concurrent work. Investigate
deeper residual payment problems after a deck's order has cleared review and
validation. The other drafts are review work, not a reason to hold PHANTOM's
independent validation or to keep the generic rule pass alive.

## 16. Elves: recheck the historical seven on the current engine (2026-12-29)

The seven `listVX` depth-8 losses in `docs/design/analysis-Elves.md` were
measured on the 2026-12-06 engine. A small paired recheck used the guarded
PHANTOM binary `build/scratch/phantom/mtg.ph4` (source `1d37e0e50`), the
same seed and game index for both arms, Elves' shipped d6/b20 profile and
the correct 2HG life/head settings. The reproducible 14-job manifest is
`build/scratch/cast-order-rules/elves-old-slow-ph4.json`. No generic cast
rule prototype was enabled.

| historical game | current generic | current listX | current listVX | play-setting verdict |
|---|---:|---:|---:|---|
| 2HG 9442001+679 | 4 | 4 | 4 | equal |
| 2HG 9442001+948 | 4 | 4 | 4 | equal |
| 2HG 9462001+520 | 4 | 4 | 4 | equal |
| 2HG 9462001+788 | 3 | 3 | 3 | equal |
| 2HG 9462001+191 | 4 | 4 | 5 | listVX slower |
| standard 9431001+1659 | 5 | 5 | 5 | equal |
| standard 9461001+1270 | 3 | 3 | 3 | equal |

The same seven were then rerun as 14 exact-seed `--depth 8 --budget-ms 0`
jobs (`build/scratch/cast-order-rules/elves-old-slow-listX-d8-ph4.json`,
output `.out`). **Every `listX` win turn equals the current generic win turn
at d8/b0 too:** 4/4, 4/4, 4/4, 3/3, 4/4, 5/5, 3/3 in table order. This is a
**targeted historical-case recheck**, not a new held-out A/B or approval to
enable the order. The engine has changed
substantially since the older measurement. The unconditional `listVX`
proposal still has one known play-setting loss; `listX` has none in this
targeted set. A full current-engine held-out sample and depth-8 checks on
any new slower games remain before the USER's default decision.

For 2HG `9462001+191`, direct logs at
`build/scratch/cast-order-rules/elves191/` show the earliest difference in
the *search's T2 choice*: generic and `listX` cast Priest of Titania on T2,
then Joraga Warcaller, Leaf-Crowned Visionary, Joraga Warcaller on T3 and win
T4. `listVX` instead casts a second Joraga Warcaller on T2, then Ezuri on
T3, and wins T5. `listX` (Crossroads-late, without Visionary-first) wins T4
on the current engine. At d8/b0 the generic and `listVX` arms still win T4
and T5 respectively, so this is an unrecovered loss. Thus the
**unconditional Visionary-first proposal** creates the loss by changing an
earlier searched choice; the order on T2 does not itself contain Visionary.
The next step is a full current-engine A/B of the USER-reviewed list with
Crossroads-late (`listX`). A conditional Visionary priority is worth testing
only if that A/B exposes losses that require it. Do not mistake this case for
a tap-order defect or turn the unconditional proposal on.

## 17. Fungus v3: replace the stale order draft

`docs/design/cast-order-drafts-2026-10-14/Fungus.md` describes the retired
Fungus v1 list, including Mycoloth and a Simic Growth Chamber. The shipped
v3 deck has neither and adds Brightcap Badger, Saproling Burst, Saproling
Migration and Shroofus Sproutsire. It has no deck-scoped cast-order hook.
The current full-list review proposal is
`docs/design/fungus-order-review-2026-12-29.md`: distinct positions for
every nonland main-deck card, Badger's adventure and Migration's kicked
variant, the non-mana token activations, and an explicit payable fallback.
It preserves the USER's earlier Season-before-token/counter direction.
It is **unreviewed, unimplemented and unvalidated**; the tracker remains
`draft_unreviewed`. Next: implement behind a default-OFF Fungus arm, run
focused ordering cases and held-out standard/2HG A/B, then submit the
measured full list for USER review.

## 18. Selesnya Lifegain: refresh for the current list

The 2026-10-14 Selesnya agent draft likewise describes an old list: its
Avatar, Accomplished Alchemist, Wellwisher, Blossoming Sands and Selesnya
Sanctuary are absent from the current deck. The refreshed full-list
proposal at `docs/design/selesnya-lifegain-order-review-2026-12-29.md`
orders the three one-mana Elves distinctly before scaled mana, then the
current lifegain payoffs, Wave, Feed/Heroes and Craterhoof, with the
non-mana life and draw activations named. The remaining oracle life
flags will be classified as cast-sequence or payer-tap issues during
validation. This is a **draft**, not a USER-reviewed or enabled order.

## 19. Elves held-out listX A/B and depth-8 bar (2026-12-29)

The first full current-engine sample used guarded PHANTOM binary `mtg.ph4`,
the shipped Elves profile, and `listX` (the existing reviewed list with
Crossroads-late) against the current generic order. Manifest
`build/scratch/cast-order-rules/elves-full-listX-20261229.json` has 2,000
standard and 1,000 2HG **paired games per arm**, in 50-game chunks.
The logged rerun (`elves-full-listX-20261229-logged.out` and its `-games/`
per-game wins) is byte-identical in aggregate to the first run.

| format | faster | slower | net turn change | same-score play changes | work-unit change | CPU change |
|---|---:|---:|---:|---:|---:|---:|
| standard (2,000 pairs) | 24 | 2 | −22 | 1,299 | −1.7% | +20.3% |
| 2HG (1,000 pairs) | 19 | 8 | −11 | 669 | −3.8% | +5.0% |

This sample's standard seed block overlaps its 2HG block by 1,000 seeds;
they are separate format comparisons, but not independent evidence across
formats. Use disjoint blocks in the next full A/B. CPU is user time summed
over paired jobs; the rising CPU despite fewer priced work units is the
order ladder's unpriced trial work and/or same-run noise, to investigate.

All ten slower games were rerun on the same binary at **depth 8, budget 0**
(`elves-slow-d8-20261229.{json,out}`). Only 2HG gi656 recovers T4/T4;
the other **nine remain T4→T5**. Running the exact ten with the Crossroads
amendment OFF (`elves-slow-list-d8-20261229.out`) gives the same win turn
and digest in every case, so the losses come from the underlying reviewed
list or ladder, not Crossroads-late. Disabling the ladder's engine payment
trial (`MTG_ELVES_ENGINE_PAY=0`) recovers 2HG gi11; the other nine cases
still have the same result (including the one already recovered). Thus
the trial contributes one loss; the priority/plan interaction contributes
at least eight.

Exact traces (`elves-slow-all-trace/`) show several losses begin with an
earlier searched choice, not a dropped cast in the current main. Standard
gi1413 and 2HG gi413 choose Visionary on T2 with the list, where generic
chooses Priest, then generic uses the Priest to cast three spells on T3
and wins T4. Standard gi1511 and 2HG gi511 choose Warcaller in place of a
second one-mana Elf on T2; 2HG gi669 chooses Archdruid instead of Priest
plus Llanowar. Other first divergences include 2HG gi849's Brigade on T2
and gi965/968's T3 cast sets. A prototype on the isolated Elves branch
puts Priest before Visionary at equal mana value (rank 70 before 75),
with Elves' shipped default still OFF. Measure it before considering any
amendment. `listX` **fails the USER's no-unrecovered-slower-game bar**;
its favorable aggregate is not an adoption verdict.

A full 3,000-game hand-walk arm (`MTG_ELVES_ENGINE_PAY=0`, same seeds and
`listX`) reduced the standard result from 24 faster / 2 slower to 21 / 2
(net −19 instead of −22) and 2HG from 19 / 8 to 14 / 7 (net −7 instead of
−11). It also introduced a shipped-setting slowdown at 2HG gi656 that
the engine trial avoided; that one recovers at depth 8. The engine trial
therefore helps the aggregate and cannot simply be disabled to fix gi11.
The hand-walk run took place beside an active compile, so its CPU column
is not suitable for a performance comparison.

The older unconditional Visionary-first variant (`MTG_ELVES_ORDER_VIS_FIRST=1`,
rank 15 ahead of the one-mana Elves) recovers seven of the nine unrecovered
new games at d8/b0: standard gi1413/1511 and 2HG gi11/413/511/849/968.
It leaves 2HG gi669 and gi965 at T5, while historical 2HG 9462001+191
is a known **new** unrecovered T4→T5 loss under this variant. This is a
diagnostic for a narrower Visionary placement, not approval to enable it.

The full `listVX` arm on the same 3,000 held-out seeds has 21 faster / 0
slower standard games (net −21 turns; 1,255 same-score play changes) and
19 faster / 3 slower 2HG games (net −16; 643 same-score play changes)
against generic. The three 2HG slow games are gi656, 669 and 965. The
historical exact-depth loss remains outside this sample, so this is not
an adoption verdict. A narrower prototype put Priest rank 70 before
Visionary rank 75. Exact depth-8 replay of all ten `listX` slow games
left the nine unrecovered T4→T5 losses unchanged. That prototype has
been reverted on its isolated branch. Elves remains default OFF; prioritize
complete orders on other available decks over further Elves tuning now.

## 20. Treasure Hunt: complete current-list draft and default-OFF trial

The old October draft named all three distinct nonland cards, but its
separate depth-zero land-drop repair and provider hook have since shipped.
`docs/design/treasure-hunt-order-review-2026-12-29.md` refreshes the full
current order: Land's Edge, Treasure Hunt, hand-cast Throes, followed by
the engine's retrace, dig and outlet actions. The land drop remains under
the existing USER rule and search decision. This is a draft, not a
USER-reviewed order.

`MTG_TH_CAST_ORDER` implements the cast positions and opts opaque casts
into provider ranking behind a default-OFF HeuristicArm. The old draft's
claimed weak dominance is not assumed: its own probe had a clairvoyant
Throes-first win that this blind order can lose. A paired standard/2HG
pilot (`build/scratch/cast-order-rules/th-order-pilot-20261229.json`)
pins the generic cast-order rules prototype OFF in both arms, isolating
this per-deck order. Measurement, exact slower-game replay and USER review
remain before enabling it.

The 200-pair standard and 200-pair 2HG pilot has **zero faster and zero
slower games** in either format; 20 same-turn digests change in each.
Work units fell 0.16% standard and 0.37% 2HG, CPU 0.72% and 0.80%.
This is too small to settle the order. The independent held-out manifest
`th-order-heldout-20261229.json` completed 1,000 standard and 500
2HG pairs at the shipped depth 5 / 40 ms with the value-play profile:

| Format | Faster | Slower | Same-turn digest changes | Work-unit change | CPU change |
|---|---:|---:|---:|---:|---:|
| Standard (1,000 pairs) | 0 | 0 | 81 | −0.41% | −0.16% |
| 2HG (500 pairs) | 1 (gi359, T7→T6) | 1 (gi85, T5→T6) | 48 | −0.04% | +0.16% |

The sole slower game, 2HG gi85, recovers T5/T5 at exact depth 8 and
unlimited budget (`th-order-slow85-d8-20261229.out`). The faster game,
gi359, also ties T6/T6 at exact depth 8. Paired traces show both
shipped-setting differences start with an earlier searched land/plan
choice; the exact gi359 traces are identical. The change is roughly
CPU-neutral, with no measured net turn gain. This cast-order branch
predates the landed batch-11 native-continuation repair; its old oracle
census fails on that unrelated continuation guard. Rebase the isolated
Treasure Hunt arm onto the current engine before the final census and
validation. Keep the draft OFF pending that, focused ordering/fallback
checks and USER review.

## 21. Galadriel: complete current-list draft

`docs/design/galadriel-order-review-2026-12-29.md` names every distinct
nonland card and the land spot: Sol Ring, Galadriel, land, Crackle.
The USER explicitly reviewed Galadriel-before-land and Crackle-after on
2026-10-17; `MTG_GALADRIEL_SPOTS` already implements that preference
inside searched turns. Sol Ring's first position follows the generic
mana-rock rank and awaits explicit review as part of the complete table.
The analysis ledger records that the depth-zero/beyond-horizon runner
still plays the land first. Keep the draft unreviewed until that gap and
the full current behavior are validated; do not mix it into this trial.

## 22. Burn: cross-main Eidolon approved; compare Light Up readings cleanly

The current nine-name Burn list matches the fully ordered list in
`docs/design/burn-cast-order-2026-10-15.md`. The USER accepted its main
order on 2026-10-14, and the provider ships it default ON with a scoped
arm, total name tie-break, opaque-cast sorting and Shard Volley in-order.
On 2026-12-29 the USER approved implementing and measuring Eidolon last
across *both* mains. The USER asked whether unconditional Blood-first
works: the old `o123b` arm failed the net-turn bar in 2HG at shipped
settings (4 faster, 7 slower, net +3 turns), while conditional Blood-first
met it. The conditional amendment remains under review. The USER also
asked why the exiled-cards-only Light Up rule measured worse. Audit found
the old `o123n` arm used literal Blaze-first and lacked the later
kill-trigger projection fix, whereas the shipped broad arm `o123ck` had
both. This is a confounded comparison. Run matched broad and narrow arms
with conditional Blood-first and kill-trigger credit both ON; inspect
slower games before deciding the rule. Do not mark Burn fully reviewed yet.

## 23. Slivers: full USER order applied; isolate final validation

The USER approved a strict 13-row order on 2026-11-03, recorded in
`docs/design/cast-order-drafts-2026-10-14/slivers_vial.md`. The current
`Slivers.txt` still contains those 13 distinct nonland names, and the
current release binary's `--cast-order-report` prints ranks 1–13 in that
exact order. `test/unit/test_slivers_replicate_searched.cpp` checks every
rank and the OFF arm. The prior 5,000-game oracle slice and 5,000-pair
standard/2HG A/B in `docs/design/mana-completeness-oracle.md` validated
the USER order together with the replicate top-count change; the combined
run had slower games, and a later manland reserve removed four of six.
The remaining exact 2HG gi191 loss was attributed to deletion of the
unpinned replicate variant, not the order. A current-engine B6-only
check now separates the effects: 5,000 standard pairs and 5,000 2HG
pairs each found five order-ON faster games, zero slower games and
slightly lower work. Matching 5,000-game mana-oracle censuses with the
order OFF and ON both found zero MISS, ORACLE-GAP, UNMODELED and CAPPED;
oracle on/off play was identical within each arm. Only DOMINATED-LAND
appeared, 552 OFF versus 550 ON. See
`docs/design/slivers-cast-order-validation-2026-12-29.md`. The complete
reviewed order is now marked validated; no amendment is proposed.

## 24. Knights: partial approved order, complete unique-position draft

The 2026-08-19 USER order ships default ON, but eight distinct Knights
still share generic rank 10 in the current report. The USER's later
direction is to have a full reviewed order, with every item distinct.
`docs/design/knights-full-order-review-2026-12-29.md` preserves the
adopted Worthy Knight / conditional Contender / Aether Vial boundaries
and assigns distinct positions to every previously tied current-list
creature. It is unreviewed, unimplemented and unvalidated; the tracker
now counts Knights with the full-order drafts, while the partial
USER-reviewed rule stays enabled. Next: a default-OFF per-deck arm,
focused payable/Contender cases and paired current-engine A/B, then
present the measured complete table for USER review.

## 25. Minotaur: complete current main-deck draft

The current main deck has 12 distinct nonland cards; Boros
Strike-Captain is sideboard only and therefore does not affect its
goldfish order. The October draft correctly identified the three
important cast dependencies (Ragemonger, Sethron, Fanatic) but left the
remaining bodies tied. `docs/design/minotaur-order-review-2026-12-29.md`
now proposes a distinct position for every current main-deck card,
Gnarled Scarhide's bestow mode and the non-mana combat activations. It
retains cheap-first among the otherwise tied bodies and puts Fanatic
after every red devotion source. This is an unreviewed, unimplemented,
unvalidated proposal; measure a default-OFF arm before USER review.

## 26. Kithkin: complete current main-deck draft

`docs/design/kithkin-order-review-2026-12-29.md` covers all eleven
distinct nonland main-deck cards, Vial puts, Figure form activations and
Mutavault animation. The isolated `wip/kithkin-order-20261229` branch
implements it default OFF and builds. A 200-standard/100-2HG pilot was
mixed. The independent 2,000-standard/1,000-2HG held-out check is worse:
standard 8 faster/12 slower, 2HG 4 faster/9 slower. Depth-8/unlimited
replay tied 32 of the 33 changed-turn cases; standard gi350 persists at
T4->T5. Its OFF trace casts a turn-one Vial and Vial-puts two creatures;
the ON trace casts Stalwart turn one and delays Vial to turn three despite
Vial's top cast rank. Reject this version for adoption. A revised full
proposal can be considered after other unordered decks are drafted.

## 27. Modern Auras: complete current main-deck draft

`docs/design/modern-auras-order-review-2026-12-29.md` gives each of the
13 current nonland main-deck cards a distinct position. Hosts precede
the Auras, unrestricted Auras enable Daybreak Coronet, and Keen Sense
is attached before combat so its damage draw can open main 2. A
searched self-Path needs an early exception to avoid enchanting a
creature about to be exiled. Existing fetch hold and Horizon Canopy dig
remain separate decisions. The similarly named Auras deck has a
USER-approved order, but its Light-Paws/Kor watcher dependencies do not
transfer to this list. The proposal is unreviewed, unimplemented and
unvalidated; its complete default-OFF arm and A/B are next.

## 28. 1 Drop Burn: reviewed full order validated

The USER approved the one-card-per-rank order and activations on
2026-11-18, then the held-card main-2 and conditional Fireblast changes
on 2026-11-19. The current main deck still has twelve distinct nonland
names; the current report prints twelve distinct approved ranks.
`docs/design/one-drop-burn-order-validation-2026-12-29.md` records a
fresh guarded-source 1,000-standard/500-2HG paired check with only
`MTG_ONEDROPBURN_ORDER` varied. Standard: 13 faster/5 slower, -39.644%
units. 2HG: 12 faster/4 slower, -21.429% units. Every slower shipped
game tied at depth 8/unlimited budget. This order is fully reviewed,
enabled and validated; no change is proposed.

## 29. Auras: reviewed full order validated on current source

`docs/design/auras-order-current-validation-2026-12-29.md` records a
fresh guarded-source check of the USER's complete 18-position order.
The order alone changed no win turn in 1,000 standard and 500 2HG
paired games, with 249 and 127 changed play digests and essentially
unchanged search work. The two historical 2HG slower seeds were rerun:
the d3/b10 loss is gone, and the d0 T4-to-T5 loss now recovers to T4
at depth 8/unlimited budget. Thus the historical October non-recovery
verdict does not carry over to the current source. The reviewed order
stays default ON and is marked validated. The optional MV-aware
Light-Paws fetch rule remains default OFF; its policy is separate.

## 30. Soldiers and Breaching Dragonstorm: reviewed orders validated

Both USER-approved orders have complete unique positions and ship ON.
The October 2026 joint A/B found no slower Soldiers game in 59,000
paired games, and no changed Breaching win turn in 45,000. A fresh
guarded-source A/B varied only each order flag:
`docs/design/soldiers-breaching-order-current-validation-2026-12-29.md`.
Soldiers had 9 faster/0 slower standard games in 1,000 pairs and 8
faster/0 slower 2HG games in 500 pairs, with lower search work.
Breaching's 1,000 standard and 500 2HG shipped-play pairs were
byte-identical; its order unit and scenario still exercise the later
multi-cast case. Both orders are marked reviewed, enabled and validated.

## 31. Colossus Hammer: reviewed cast-and-equip order validated

The full 2026-10-18 USER-approved order remains default ON. The current
report has a distinct rank for each of its fifteen nonland names
(Path to Exile is never cast), and the equip actions have their reviewed
trailing positions. `docs/design/colossus-order-current-validation-2026-12-29.md`
records a guarded-source A/B with only `MTG_COLOSSUS_ORDER` varied:
62 faster/0 slower in 1,000 standard pairs and 30 faster/0 slower in
500 2HG pairs. Search work fell to 0.97053x and 0.87164x. The order
is marked reviewed, enabled and validated; no change is proposed.

## 32. Pirates: reviewed conditional order validated

The 2026-09-27 USER-reviewed Pirates order still has one distinct rank
per current nonland name, with Daring Buccaneer's reviewed reveal
condition. A fresh current-source A/B kept the payable-order fallback
ON in both arms and varied only `MTG_PIRATES_CAST_ORDER`:
`docs/design/pirates-order-current-validation-2026-12-29.md`. It found
10 faster/0 slower standard wins in 1,000 pairs and 4 faster/0 slower
2HG wins in 500 pairs, at lower search work. This reviewed order is
marked enabled and validated; no amendment is proposed.

## 33. Spirits: reviewed full order validated

The USER approved the complete fourteen-position Spirits order on
2026-11-14, including distinct ranks for the six- and seven-mana cards.
`docs/design/spirits-order-current-validation-2026-12-29.md` records a
fresh guarded-source A/B with only `MTG_SPIRITS_CAST_ORDER` varied. In
1,000 standard pairs the order won two games one turn earlier and none
later. In 500 2HG pairs it also won two games one turn earlier and none
later. Search CPU was slightly lower in both formats. The complete
reviewed order remains enabled and is marked validated.

## 34. Fluctuator: reviewed full order validated

`docs/design/fluctuator-cast-order-2026-10-14.md` records the USER's
approval of the complete Fluctuator order, including cycling last. The
current report shows every main-deck nonland name in a distinct position,
with a second Fluctuator moving later when a copy is already out. Its
funded-set amendment remained ON in both arms. A fresh guarded-source
check of only `MTG_FLUCT_ORDER` changed no win turn in 1,000 standard or
500 2HG pairs; 67 and 37 play digests differed. The reviewed default-ON
order is marked validated:
`docs/design/fluctuator-order-current-validation-2026-12-29.md`.

## 35. Mill: complete revised action order approved

The October Mill draft assumed its cards and opponent land model were
unimplemented; those assumptions are now stale. The new
`docs/design/mill-order-review-2026-12-29.md` covers all eleven current
nonland names, Crab-before-land when payable, one late Visions slot,
opponent-turn free Archive Trap, and the fetch, Oboro and Fractured
Sanity cycling actions. The USER approved the full action table on
2026-12-29 with cycling before Visions. Implementation and validation
remain.

## 36. Red Elementals: complete current main-deck draft

`docs/design/red-elementals-order-review-2026-12-29.md` covers all twelve
current nonland names and the live Soulstoke put, Legion trick, Hellspark
unearth, Firecat morph, Thunderkin attack and Nova champion decisions.
It preserves the existing hardcast-Nova main-2 rule and the fixed
Soulstoke-put-before-Legion reference line. The full order is unreviewed,
unimplemented and unvalidated; the current generic order-opaque safeguard
stays ON until a complete default-OFF arm passes its paired check.

## 37. Clerics: complete current main-deck draft

`docs/design/analysis-Clerics.md` explicitly calls its shipped watcher
order provisional and USER-owned. The new
`docs/design/clerics-order-review-2026-12-29.md` covers all fifteen
current nonland names, the watcher/Well/Heliod/Voice/Speaker chain,
Glowrider's tax, and Ancestor's Prophet's five-Cleric action. The
watcher fix stays ON in both arms; the complete draft is unreviewed,
unimplemented and unvalidated.

## 38. Giants: complete current main-deck draft

The October Giants draft had the reducer, watcher and lord dependencies
but retained several ties. `docs/design/giants-order-review-2026-12-29.md`
now assigns distinct positions to all thirteen current nonland names,
with cheapest-first among the independent mid-cost Giants. It preserves
the searched tutor, attack, equip and firebreathing decisions. The
full-order proposal is unreviewed, unimplemented and unvalidated.

## 39. Dragons: full reviewed order, current validation pending

The 2026-09-04 USER rulings fixed the order's skeleton: land, rocks,
Dragon Tempest, reducers, Lathliss, Scourge, and distinct positions.
The current report has fourteen unique ranks, default ON. The newer
tracker initially missed the archived USER answers in
`docs/design/cast-order-review-2026-10-14.md`: Q92 approves all five
agent-filled positions, Q93 keeps Fire Diamond with the rocks, Q94
confirms single-main, and Q95 approves writing the complete order into
the rankings. Dragons is therefore reviewed-enabled-check-validation;
run a current-source paired check before marking it validated.

## 40. Shadowborn Apostle: full order reviewed, validation pending

The current report shows twelve distinct ranks under the default-ON
`MTG_SB_CAST_ORDER`. The USER ruled on land, Dark Ritual, Culling,
Thrumming Stone, Apostles, the Demon order and the activation timing.
The USER approved the final tutor/suspend tail on 2026-12-29:
Demonic Tutor before Diabolic Intent, both after the bodies, then
Profane Tutor and Lotus Bloom. The complete enabled order now awaits
current-source validation. The main-phase proposal is a separate axis.

## 41. Stuffy Doll: reviewed full order validated

`docs/design/damage-reflection-pipeline.md` step 11 records the USER's
complete twelve-position order and main-phase split. The fresh
guarded-source A/B kept `MTG_STUFFY_MAIN_SPLIT` ON and varied only the
order flag: 1,000 standard pairs had two faster and no slower wins;
500 2HG pairs had no moved win turn. Search units fell in both formats.
`docs/design/stuffy-order-current-validation-2026-12-29.md` records the
results. The complete reviewed order remains enabled and is marked
validated.

## 42. Angels: reviewed full order validated

`docs/design/angels-cast-order-2026-10-14.md` records the USER-approved
fourteen-position order and its two conditional placements. A fresh
guarded-source A/B varied only `MTG_ANGELS_ORDER`:
`docs/design/angels-order-current-validation-2026-12-29.md`. In 1,000
standard pairs the order won sixteen games earlier and none later; in
500 2HG pairs it won seven earlier and none later. Search units fell in
both formats. The October record also has three depth-3 Giada-counter
slower games that persisted at depth 8. Exact current-source replays of
all three tie in win turn at both the original and depth-8 settings.
The complete reviewed order is validated and stays default ON.

## 43. Jumbo Cactuar: reviewed full order confirmed, validation pending

`docs/design/analysis-Jumbo Cactuar.md` records the USER's review of
the complete thirteen-position table on 2026-11-11 and subsequent
rulings for tutor-target placement, one-mana Auras, Chariot, Surrak,
equip timing and the narrow Overgrowth breakpoint. The current report
has thirteen distinct ranks, with Wild Growth before Utopia Sprawl and
both before Overgrowth by default. Move Jumbo from audit-needed to
reviewed-enabled-check-validation. An isolated `MTG_JUMBO_CAST_ORDER`
switch now makes a generic-rank OFF arm possible while keeping the
reviewed order default ON. Rebuild after the source branch is current,
then run the paired check before validation.

## 44. Anti-Lifegain: archived approval delivered, validation pending

The October review records USER yes on Q85-Q87: Enlightened Tutor after
Idyllic Tutor at rank 22, a declared land-first slot, and the enforced
main split as the deck's main-1-first rule. The first two positions were
absent from the current provider. An isolated default-ON
`MTG_AL_TUTOR_LAND_ORDER` now adds them only for Anti-Lifegain;
Modern RW Burn inherits the provider but remains outside this change.
Build and paired validation remain pending, so the tracker stays at
reviewed-enabled-check-validation.

## 45. Wild Pair is outside the current goldfish tree

The inventory carried a Wild Pair row, but its deck path and provider
are absent from this checkout's current tree. Related WIP branches
exist. It is deferred until it joins the goldfish set; no order work
on that branch is part of this batch.

## 46. Black Drain: held-out slow game recovered

`docs/design/blackdrain-order-current-validation-2026-12-29.md` has the
guarded-source pilot and independent holdout. The pilot's one slower
standard game recovered at more search. The holdout had two faster and
zero slower standard games, and two faster and one slower 2HG games.
The 2HG slow seed 9890373 ties T5/T5 at depth 5 / 100 ms and depth 8 /
unlimited. The complete USER-reviewed order passes validation and
remains default ON.

## 47. Boars: reviewed order validated, one strategy case retained

`docs/design/boars-order-current-validation-2026-12-29.md` records a
guarded-source check of the USER-approved default-ON order. It wins
three standard games earlier and one later in 1,000 pairs, and wins six
2HG games earlier and none later in 500 pairs. Standard index 629 stays
T4 generic versus T5 reviewed even at depth 8 / unlimited. The exact
trace shows the reviewed arm using Greaves to haste a Druid that funds
Herald, so the Druid enters before Herald and supplies no counters.
The generic arm leaves Greaves in hand, casts Herald before Druid and
hits a turn-4 End-Raze kill. This is a legal, draw-sensitive choice of
cast set, consistent with the approved Greaves exception. The order
passes validation; retain the seed for later deck strategy tuning.

## 48. Mirrorwing: approved Gold Rush placement still owed

The October USER answer Q113 approves Gold Rush preferably after Fists,
with the existing funding ladder walking it earlier only when needed,
under its own lever and paired check before adoption. The current
provider still prefers rank 15, before Fists at 16. This is a reviewed
order position that is not yet applied; the tracker retains
check-validation until it is implemented and measured. Q112 separately
approves Ancestral Anger before Oracle's Restoration; an isolated
default-OFF `MTG_MW_ANGER_FIRST` arm now implements that placement.
Q113's preferred Gold Rush slot and payable fallback ladder are staged
under a separate default-OFF `MTG_MW_GOLD_AFTER_FISTS` arm. Build and
independent/combined paired measurement are pending.

## 49. Creature Giving: Crop's reviewed slot is still bypassed

The October USER answers Q88-Q90 approve delivering Crop Rotation at
its ranked slot, letting it wait until after watchers when the line
pays either way, and putting Sylvan Scrying before Crop. The provider
currently ranks Crop at 5 and Scrying at 6, while the shared sac-land
pass places Crop after all other casts. The Burn per-deck
`SacLandCastsInOrder` route supplies a lockstep entry point for the
first part, but the producer-funded continuation and payable late
fallback still need implementation and measurement. The tracker keeps
this reviewed order at check-validation.

The Q88–Q90 amendment is now staged in an isolated default-OFF trial
(`docs/design/creature-giving-crop-order-trial-2026-12-29.md`): Scrying
rank 5, watcher rank 8, Crop rank 9, Crop in the ordered sac-land path.
The existing site-10 put-permanent breakpoint is the proposed
producer-funded continuation. Build, line scenarios and paired
validation remain pending; the shipped default is unchanged.

## 50. White Knights: complete review found, implementation incomplete

The October USER answers Q121-Q125 approve a complete White Knights
order: the inherited Knights positions, a conditional Silverblade slot,
both searched pairing choices, a ready-creature tie preference, and
single-main play. The current `WhiteKnightsProvider` inherits the
default-ON Knights order. The Silverblade condition and ready-partner
tie are staged behind a default-OFF arm. Its first paired pilot tied
every win turn in 300 standard and 150 2HG games
(`build/scratch/whiteknights-order-current/pilot.*`), and the focused
current-source tests passed 2 cases / 16 assertions. The searched
pairing twin remains undelivered, so this is not yet a validated full
order.

## 51. Goldfish order scope and 1v1 branch priority

The USER's endpoint is a fully reviewed and validated order for each
current goldfish deck. Decks with agents actively changing them are
deferred until that work settles. New decks on the 1v1 branch are outside
this pass and will be integrated after the goldfish decks are finished;
their order integration is lower priority and does not block the 1v1
branch merge or rebase. Do not spend this pass on small tweaks for decks
without an order: draft a complete order for review instead.

## 52. Dragons: complete order reviewed and validated

The PHANTOM guarded-source paired check of the implemented 14-position
Dragons order had 37 earlier and zero later wins in 1,000 standard
games, plus 15 earlier and zero later in 500 2HG games. Search units
fell in both modes and CPU was flat or lower. The USER approved the
complete displayed order on 2026-12-29, including Lathliss before
Scourge. The order remains default ON; details are in
`docs/design/dragons-order-current-validation-2026-12-29.md`.

## 53. CMC Burn: complete reviewed order staged for validation

`docs/design/cmc-burn-order-review-2026-12-29.md` proposes a distinct
position for each of the nine nonland names, with Kaboom! before its
Shadow payoff and Draco before Earthquake Dragon. It explicitly keeps
Blast of Genius and Throes of Chaos in their positions despite their
order-opaque casts. The USER approved the nine positions and kept the
goldfish land-first slot on 2026-12-29, provided the search can decline
the land drop. `MTG_CMC_BURN_ORDER` now stages all nine positions behind a
default-OFF arm, with `OrderOpaqueCastsByRank` delivering the Throes and
Blast positions. Build, report, and paired validation are still pending.

## 54. Kitty Equipment: current list validated

The USER-approved `MTG_KE_ORDER` on the current Kitty Equipment list
won six standard and three 2HG games earlier, none later, in 1,000 and
500 paired games respectively. Search work fell slightly. The order
remains default ON; this verdict applies to the current list, not its
older v1/v2 variants. See
`docs/design/kitty-equipment-order-current-validation-2026-12-29.md`.

## 55. Anti-Lifegain: approved completion pilot neutral

The isolated branch's `MTG_AL_TUTOR_LAND_ORDER` (Q85-Q87) pilot compared
500 standard and 250 2HG paired games, with the experimental generic
cast-order prototype held OFF in both arms. All 750 win turns tied.
Search-unit ratios were 0.99999 and 1.00012, so the two newly approved
positions are play-neutral in this sample. Logs and per-game outcomes
are in `build/scratch/antilife-order-current/`. Current-source paired
validation remains owed before the tracker can move to validated.

## 56. Mirrorwing: separate approved positions piloted

The isolated 2×2 pilot used 300 standard and 150 2HG paired seeds with
the experimental generic cast-order prototype OFF. Anger-before-Oracle
(Q112) moved no win turn against the existing order. Gold Rush after
Fists (Q113) moved standard game index 80 from T4 to T5, both alone and
combined with the Anger change; 2HG had no moved turn. Gold Rush's
switch remains default OFF. Exact-seed replays at depth 5/budget 100 and
depth 8/unlimited retained that T4-to-T5 loss. The Q113 placement fails
the every-slower-game adoption gate; inspect this line before changing
its default. The Anger amendment still needs a larger current-source
check.
Artifacts: `build/scratch/mirrorwing-order-current/`.

## 57. Jumbo Cactuar: approved full order pilot

The isolated full-order switch, with the generic prototype OFF in both
arms, had no moved win turn in 500 standard pairs and one T4-to-T3
improvement with no later win in 250 2HG pairs. Search work rose 2.1%
and 1.1% respectively. This supports keeping the reviewed default-ON
order while a current-source larger check remains owed. Artifacts:
`build/scratch/jumbo-order-current/`.

## 58. Five Colour: approved scaling-dork ladder staged for validation

The October review Q99-Q100 approved the earlier August rule: with
Greaves live, prefer a scaling mana creature after the casts that
complete its domain, then move it to rank 9 if that order cannot pay.
`FiveColourProvider::CastOrderFallbackRanks` returns those two rungs,
and the shared ladder now has a funding-only provider opt-in. The
default-ON `MTG_5C_SCALING_LADDER` arm enables it without rank-sorting
Garth's order-opaque activations or enabling other ideal/cost-efficient
ranges. The first build and separate 1,000-standard / 500-2HG paired
comparison of the ladder tied every win turn. The frozen-source
baseline `MTG_5C_ORDER` comparison finished: 1,000 standard pairs were
16 faster, 2 slower, net -14 turns; 500 2HG pairs were 8 faster, 0
slower, net -8. Search units were 0.994 (standard) and 0.935 (2HG)
of generic. At depth 8/unlimited, standard gi896 tied at turn 4, but
gi724 remained slower (turn 5 versus turn 4). The baseline order therefore
fails the every-slower-game gate. The focused scaling-dork scenario also
won turn 4 with either ladder setting, so it is not a discriminating
regression for the funding fallback.

## 59. Prevent Damage: approved refinements still unapplied

The October review Q11-Q13 approved putting Green Sun's Zenith
strictly after Tamanoa (with a target-dependent rank), searching both
Vito/Dina cast orders, and measuring the all-main-2 pain sweep before
adoption. The current provider still puts Tamanoa and Zenith in the
same rank-10 hand-order tie, and Vito/Dina in the same rank-12 tie. Its
`ArrangeCastOrder` addresses a low-life Rolling Earthquake payment case,
not those approved ties. Treat this as implementation work before
full-order validation; a generic-vs-current A/B alone cannot settle it.
The existing provider hooks can deliver the two cast-order amendments:
`CastOrderActionRank` reads Zenith's selected `tutor_target`, and a
targeted `CastOrderingCandidates` supplies just the two Vito/Dina
permutations when both are in a plan. Keep the main-2 sweep measurement
separate from these order changes.

## 60. Scope of the order pass

The completion target is a USER-reviewed, validated order for every deck in
the current goldfish matrix. Implement already-reviewed orders first and
prepare complete drafts for decks without one. Defer Shrines, Panglacial Ramp,
Cipher, Recursion, Last Stand, Flicker, Grozoth, Triple Triad, Planeswalkers,
Curses, Coin Flip, and Donate while their other work is active or paused. New
decks on the 1v1 branch are outside this pass. Their order integration can
happen after the current goldfish decks and does not block the 1v1 merge or
rebase.

## 61. Maze's End: complete action order directed for a trial

`docs/design/mazes-end-order-review-2026-12-29.md` now places the land
drop in the displayed order. The USER directed a payable Guild Summit →
land drop → Exploration line, an earlier funding fallback, and Burgeoning
later near Manabond. All eight nonland names have distinct preferred
positions. Implement and measure the full trial before adoption.

## 62. Niv-Mizzet: current enabled order fails paired validation

The current-source `MTG_NIV_CAST_ORDER` comparison at shipped settings
finished (`build/scratch/niv-order-current/paired.*`, frozen `mtg.ph4`).
In 1,000 standard paired games, order ON was 10 faster and 16 slower,
net +6 turns. In 500 2HG pairs it was 3 faster and 14 slower, net +15.
The order is enabled but not validated. Replay slower seeds at exact
depth/unlimited budget and investigate the first structural losses before
claiming the reviewed order is implemented successfully.

## 63. Burn narrower main-2 rule: clean comparison

The old narrow arm was confounded by a different Searing Blood order and
missing kill-trigger credit. A new matched A/B varied only
`MTG_BURN_M2_NARROW`, with the other five shipped Burn flags ON. On 1,000
standard games, narrow had 0 faster and 1 slower; on 500 2HG games,
0 faster and 1 slower. The exact traces show the shared cause: a main-2
Light Up reveals a Mountain that pays for an already-held Skullcrack
(standard gi 504) or Lightning Bolt (2HG gi 153). Narrow forbids those
hand casts after Light Up. Exact depth-8/unlimited replays kept both
one-turn losses, so the narrower rule fails the no-unrecovered-slowdown
bar. Keep the broad rule enabled.

## 64. Buyback: complete order drafted for review

`docs/design/buyback-order-review-2026-12-29.md` covers all ten current
nonland names and the land, fetch, bounce, imprint, convoke, buyback and
draw windows. It is a proposal awaiting USER review; no Buyback order has
been enabled from this draft.

## 65. Shadowborn Apostle: current-source order validation

The USER has reviewed the complete rank list, including the tutor and
suspend tail. A frozen `mtg.ph4` paired batch varied only
`MTG_SB_CAST_ORDER` (`build/scratch/shadowborn-order-current/paired.*`).
Order ON was 58 faster and 5 slower in 1,000 standard games, net 58 turns
faster, and 43 faster and 5 slower in 500 2HG games, net 45 turns faster.
Work units fell about 1% in both formats; CPU rose 3.7% standard and 1.9%
2HG. The ten slower games completed exact depth-8/unlimited replays. Eight
recover to ties; standard gi655 and 2HG gi447 remain one turn slower.
Their traces have the same dependency: Thrumming Stone is already payable,
then Culling the Weak funds a subsequent Apostle. The fixed Culling-before-Stone
order blocks that sequence. The OFF lines cast Stone, Culling, Apostle in that
order, ripple into the Apostle army on turn 3, and win on turn 4. The ON lines
win on turn 5. A funding exception is awaiting USER review; the current
implementation fails the every-slower-game adoption gate.

## 66. CMC Burn: reviewed order built and pilot tied

The built cast-order report places all nine USER-approved names at
ranks 1–9. The default-OFF arm's first current-source paired pilot
(`build/scratch/cast-order-rules/cmc-pilot/paired.*`) tied win turns in
300 standard and 150 2HG games with identical work units. A full
held-out 1,000-standard / 500-2HG paired run also tied every win turn;
only 9/1 play digests changed, with work units -3/-27. The
USER-approved order is now default ON in the isolated branch. The
current-source opaque-plan unit passed 1 case / 24 assertions, including
all nine ranks and a reversed cast set containing draw/cascade spells.
The complete CMC Burn order is validated.

## 67. Burn cross-main Eidolon trial: planning loss

The default-OFF `MTG_BURN_EIDOLON_M2` trial forbids an autonomous
main-1 Eidolon so its cast can fall after the other actions in main 2.
It tied 300 standard games; in 150 2HG games it had 0 faster and 1
slower (gi 25, T7 to T8). The exact depth-8/unlimited replay tied at
T7. At shipped depth the trial casts Bolt on T2 and delays Eidolon until
T4 main 2; depth 8 chooses Eidolon T2 main 2. Main-2 planning and
post-Light-Up continuation order need repair before adopting the
USER-requested cross-main placement.

## 68. Burn cross-main Eidolon: revised trial

The first prototype forbade every main-1 Eidolon, including a T2 cast
that would already finish that turn's spells. Its single 2HG slowdown
was a finite-budget planning miss. The revised `MTG_BURN_EIDOLON_LAST`
permits that main-1 cast, then filters all later hand casts in either
main once Eidolon has resolved. Its same-plan rank remains last. The
frozen `mtg.eidlast1` pilot tied all 300 standard and 150 2HG games.
The held-out batch tied all 1,000 standard games and had one faster,
zero slower in 500 2HG games. CPU fell 1.7% / 3.6% and work units fell
1.7% / 2.8% respectively. The arm is default ON in the isolated branch.
The focused current-source cross-main test passed 1 case / 44
assertions. This amendment is validated; the separate Blood/Blaze
condition and narrow Light Up reading keep the Burn deck's overall
review open.

## 69. Five Colour funding ladder: first pilot

The USER-approved rank-9 funding fallback is now wired through
`CastOrderFundingLadderEnabled` behind default-ON
`MTG_5C_SCALING_LADDER`. Its first frozen-binary paired pilot tied every
win turn in 300 standard and 150 2HG games, with less than 0.1% work-unit
change. A full held-out 1,000-standard / 500-2HG comparison likewise tied
every win turn, with only 1/2 play digests changed and 0.02% extra work
units. The known T4 funding probe won turn 4 in both arms; it does not
isolate the ladder effect. This neutral verdict is distinct from the
existing Five Colour order's baseline A/B, which has a persistent
depth-8 slowdown.

## 70. Wellwisher Elves: reviewed order validated

The current-source paired batch for the reviewed, default-ON
`MTG_ELVES_CAST_ORDER` had 21 faster and no slower games in 1,000 standard
games, and 11 faster and one slower in 500 2HG games. The one slower 2HG
game, gi490, tied at turn 4 in both arms at depth 5/budget 100 and at
depth 8/unlimited. This meets the per-game recovery and aggregate adoption
checks for this deck.

## 71. Zombies: complete action order drafted

`docs/design/zombies-order-review-2026-12-29.md` proposes distinct
positions for all thirteen nonland names and includes the Swamp drop,
Culling victim, Gravecrawler graveyard cast, Lord/Reaper/Dread
activations, and the Fleshbag/Merchant dependency. It awaits USER
review; no order from this draft is enabled.

## 72. Partial orders moved to the complete-draft queue

The provider and current-list audit found no complete USER-reviewed order
for Midrange Burn, Modern RW Burn, Creature Burn, Creatureless Burn,
Merfolk, Extra Turns, Martyr Lifegain, or Green Stompy. Their existing
hooks cover only selected cards or inherited tiers; the tracker now
marks them `draft_needed` with the uncovered scope. Green Stompy's
existing Wild Growth-before-Utopia Sprawl preference remains part of its
future full draft.

## 73. Merfolk: complete action order drafted

`docs/design/merfolk-order-review-2026-12-29.md` covers all twelve
nonland names, the land and MDFC drop, Aether Vial's upkeep and put
choices, and Waterlogged Grove's draw. It preserves the already
implemented Silvergill-first and Image-last positions as a proposal for
the USER to review with the rest. No new Merfolk order is enabled.

## 74. Reviewed-order validation matrix prepared

`build/scratch/reviewed-order-matrix-20261229/pilot.json` holds a
paired 300-standard / 150-2HG pilot for eight available reviewed,
default-ON orders: Hinata, Dragonstorm, Stompy Surprise, Critter
Lifegain, Lifegain Heliod Combo, Hydras, Morph, and Accomplished
Alchemist. Each job varies only that deck's order flag. The matrix is
queued behind the focused current-source test build. Its queued script
first builds a fresh PGO binary in the frozen phantom worktree, then
runs the paired pilot under the same big-run lock. Per-game slower-case
replays will still be required before any deck moves to validated.

## 75. Green Stompy: complete action order drafted

`docs/design/green-stompy-order-review-2026-12-29.md` now lists all
eighteen nonland names, Forest and Mosswort Bridge drops, and the
relevant Elf, Greaves, Garruk, Ancient, and Bridge actions. It keeps
the already reviewed Stampede-last rule and the USER's Wild Growth
before Utopia Sprawl preference. The full proposal awaits USER review;
no new Green Stompy order is enabled.

## 76. Extra Turns: existing line table completed for review

`docs/design/cast-order-drafts-2026-11-09/Extra Turns.md` already has
distinct positions for the thirteen nonland names and both land types.
I added Myriad Landscape's activation and explicitly retained Lens's
imprint, Expropriate's vote, and Ulamog's target choices. The Horn/Lens
timing in that document is already adopted; USER review of the **full**
current-list sequence and actions is still outstanding. The tracker now
marks it `draft_unreviewed` rather than treating its older partial
provider hooks as a missing draft.

## 77. Modern RW Burn: complete action order drafted

`docs/design/modern-rw-burn-order-review-2026-12-29.md` proposes a
complete twelve-name mainboard sequence, with separate Rift Bolt
suspend and hardcast modes, land/fetch timing for Searing Blaze,
Sunbaked Canyon draw, and a cross-main Eidolon-last rule for USER
review. The existing spectacle and same-main Eidolon ranks remain the
only enabled portions. No new Modern RW Burn order is enabled.

## 78. Midrange Burn: complete action order drafted

`docs/design/midrange-burn-order-review-2026-12-29.md` proposes all
thirteen nonland names, with Rift Bolt suspend and hardcast modes,
Fiery Islet draw, Grim Lavamancer activation, Chandra's loyalty choices,
and the existing Fireblast/spectacle/Incinerator dependencies. It awaits
USER review; no new Midrange Burn order is enabled.

## 79. Landfall: reviewed order validated on disjoint 2HG holdout

The current-source reviewed order's first paired batch had one faster
and one slower standard game in 1,000 pairs, and two faster and three
slower 2HG games in 500 pairs (net one turn worse in 2HG). Standard
gi600 and 2HG gi268, gi322, and gi334 all tied their off-arm win turn
in exact depth-8/unlimited replays. The 2HG replay of gi268 took about
44 minutes across the two arms; the other four 2HG arm jobs were quick.
All replays used the same frozen `mtg.ph4` binary as the paired batch.
A disjoint 1,000-pair 2HG holdout in
`build/scratch/landfall-order-current/heldout2hg/` completed with four
faster and one slower game, net three turns saved. Its changed game
indices were 1158 (6→5), 1343 (5→6), 1411 (6→5), 1478 (6→5), and
1589 (7→6). The only slower game, gi1343, tied at T5 in an exact
depth-8/unlimited replay in both arms. The reviewed order meets the
same slower-game recovery criterion as the initial batch and is
marked validated; the off and on states still produce different
paths and digests in some tied games.

## 80. Creatureless Burn: complete action order drafted

`docs/design/creatureless-burn-order-review-2026-12-29.md` proposes a
complete fifteen-name mainboard sequence, with Rift Bolt's two modes,
Scepter imprint and copy activation, Ascension triggers, Browbeat's
opponent choice, Wheel refill, and Mountain timing. It awaits USER
review. The existing inherited Burn tiers and Scepter imprint hint
remain the only enabled order policy for this deck.

## 81. Five Colour persistent slower game traced

Exact depth-8/unlimited traces for standard gi724 confirmed the
`MTG_5C_ORDER` baseline loss: off wins T4, order ON wins T5. Off chooses
T1 Stomping Ground + Birds, T2 Blood Crypt + Bloom Tender + Deathrite,
then T3 Windswept Heath + Cosmic Spider-Man + Faeburrow Elder + Greaves,
equipping Elder in main 1 and Spider in main 2. On chooses a different
T1 land and dork, then T2 Elder, and does not cast Spider at all in its
T3 line. Its T4 casts another Elder and Nicol Bolas, winning by combat
on T5. The divergence begins at T1; the traces alone do not prove
which order constraint prevents the off line. A reconstructed T3 board
with the off-arm permanents and visible hand was run under both flags in
`build/scratch/fivecolour-order-current/gi724-t3-*-scenario.json`.
Both one-turn scenarios played only Windswept Heath and reported no win;
their Progenitus filler and one-turn horizon make this probe
non-discriminating. Keep the baseline marked failed
until the narrower cause is demonstrated and a repaired order passes a
fresh paired check.

## 82. Creature Burn: complete action order drafted

`docs/design/creature-burn-order-review-2026-12-29.md` proposes all
seventeen nonland names, two land-drop slots, Rift Bolt's suspend and
hardcast modes, Hellspark unearth, Figure level actions, the pingers,
and Browbeat's existing second-main choice. No deck-local order is
enabled; the proposal awaits USER review.

## 83. Martyr Lifegain: complete action order drafted

`docs/design/martyr-lifegain-order-review-2026-12-29.md` proposes all
sixteen nonland names, both land drops, Martyr reveal/sacrifice timing,
Enduring Innocence draw, Hawk/Ranger hand refill, Lurrus and Abiding
Grace recursion, Speaker's life gate, Jitte equip/gain, and Clue draw.
It keeps the current phase policy; the USER's broader main-2 split is a
separate trial. No complete Martyr order is enabled yet.

## 84. Snow: current default-ON order validated

The frozen current-source `MTG_SNOW_CAST_ORDER` paired batch finished
1,000 standard pairs with one earlier win (gi408 T7 to T6) and no
slower wins. All 500 2HG pairs finished with no earlier win and one
slower win, gi437 T6 to T7; the final 50 pairs tied. The slower game
was replayed under both flags at depth 8/unlimited
budget and both arms won T6. Search units were nearly flat (standard
60.50M vs 60.42M off; 2HG 49.09M vs 48.84M off). The existing
USER-reviewed order passes and remains default ON; the older draft's
Slumber-before-Astrolabe amendment is separate and unapproved. See
`docs/design/snow-order-current-validation-2026-12-29.md`.

## 85. Firebreathing: complete action order drafted

`docs/design/firebreathing-order-review-2026-12-29.md` covers the twelve
current nonland names, two land names, and the Braid upkeep, Bauble and
Landscape search, Lens imprint, Akroma morph, Stalker haste, and combat
firebreathing actions. The draft leaves the separate searched decisions
intact. It awaits USER review, implementation, and paired validation.

## 86. Goblins: tied historical proposal made complete

`docs/design/goblins-order-review-2026-12-29.md` covers all eighteen
current main-deck nonland names with distinct positions, the three land
names, and Vial, Skirk, Krenko, Siege-Gang, Twinshot, Matron, and Muxus
actions. It retains the USER's Piledriver-before-lords instruction and
leaves the both-main search policy in place. The late-Matron preference
and the rest of the full order await USER review; no order is enabled.

## 87. Keep Mana: complete action order drafted

`docs/design/keep-mana-order-review-2026-12-29.md` covers all eleven
current nonland names, seven land names, Search for Tomorrow's two modes,
Eye and Landscape activations, and the retained-mana and Omnath/main-2
timing. It uses the USER's existing threat preference as a proposed
Eldrazi cast order, explicitly surfacing Kozilek's draw as a review
question. The complete order is unreviewed and unimplemented.

## 88. Landfall Elementals: complete action order drafted

`docs/design/landfall-elementals-order-review-2026-12-29.md` covers all
twelve nonland names, ten land names, and the fetch, Landscape, Vial,
Soulstoke, Harbinger, and Reef windows. It preserves the USER's current
fetch-colour and Harbinger-target policies. The full order awaits USER
review, implementation, and paired validation.

## 89. Cantrips: complete action order drafted

`docs/design/cantrips-order-review-2026-12-29.md` covers all twelve
nonland names, five land names, and the opaque draw, top/put-back, mana
choice, and delayed Portent windows. It preserves the USER-approved
Probe-life, Portent target, and goldfish priority prunes. The full
payoff-then-cantrip order is a proposal and awaits USER review,
implementation, and paired validation.

## 90. Treefolk: complete action order drafted

`docs/design/treefolk-order-review-2026-12-29.md` covers all twelve
nonland names, Forest, Harbinger's full tutor menu, Leaf-Crowned Elder
kinship, Generous Ent cycling, Scurry Oak evolve, and Guardian's
pre-combat buff. It awaits USER review, implementation, and paired
validation.

## 91. Walls: complete action order drafted

`docs/design/walls-order-review-2026-12-29.md` covers all twelve
nonland names, ten land names, and the Zenith put, Arcades/Wall draw,
Formation grant and pump, Battlement mana, and Jaddi landfall windows.
It preserves the USER's existing Zenith target rules and attack policy.
The full order awaits USER review, implementation, and paired
validation.

## 92. Merfolk Turns: complete action order drafted

`docs/design/merfolk-turns-order-review-2026-12-29.md` covers all
thirteen nonland names, four land names, Vial and Seahunter puts,
Greaves/Sovereign evasion, City growth, Pilgrimage taps, and Prophets
extra turns. It preserves the USER-approved conditional main-2 and
Seahunter/Prophets policies and leaves the generic payable-order
decider in place. The complete cast order awaits USER review,
implementation, and paired validation.

## 93. Storage Lands: complete action order drafted

`docs/design/storage-lands-order-review-2026-12-29.md` covers all nine
nonland names, eleven land names, storage/depletion mana choices,
Lotus Bloom suspend and sacrifice, surge, and the one-spell Feat closer.
It preserves the USER's Drop, ritual, and X-burn policies. The full
action order awaits USER review, implementation, and paired validation.

## 94. Worldfire: complete action order drafted

`docs/design/worldfire-order-review-2026-12-29.md` covers all thirteen
nonland names, nine land names, Bloom and Halberdier suspend, the
USER-held Rift Bolt suspend, the two top tutors and four draw spells,
storage mana, Song→Feat, and the Worldfire closer. It preserves the
USER's missing-piece tutor and Rift hold restrictions. The full order
awaits USER review, implementation, and paired validation.

## 95. Sea Creatures: complete action order drafted

`docs/design/sea-creatures-order-review-2026-12-29.md` covers all
sixteen nonland names, eight land names, the USER's conditional
Spawning-Kraken main 1 and full searched main 2, payback mana,
Saga/Leviathan draw, Sin harvest, Gorger exile, and inert Whelming
Wave. The full preferred cast order awaits USER review, implementation,
and paired validation.

## 96. Shades: complete action order drafted

`docs/design/shades-order-review-2026-12-29.md` covers all fourteen
nonland names, Swamp and Myriad Landscape, Bauble and Myriad search,
Liliana loyalty, Arena draw, Ghast extort, Nirkana pump, tutors and
flashback, and max-X Exsanguinate. It preserves the USER's current
restriction and target policies. The full cast order awaits USER
review, implementation, and paired validation.

## 97. Beasts: complete action order drafted

`docs/design/beasts-order-review-2026-12-29.md` covers all seventeen
nonland names and nine land names. It preserves the existing
Packleader→Kaheera→Warchief draw exception and Warchief-first payable
rescue, with Growth before Sprawl, reducer and Packleader setup,
Bellower puts, walker loyalty, and Craterhoof finish. The full order
awaits USER review, implementation, and paired validation.

## 98. Melira Pod: complete action order drafted

`docs/design/melira-pod-order-review-2026-12-29.md` refreshes the
October tiered draft into twenty distinct nonland slots and eight land
names. It retains both-main search, Celes before Recruiter/Reveillark,
fresh-body convoke before Chord, and Chord before Pod with payable
rescue. The October same-main persist-body engine gap remains separate.
The complete order awaits USER review, implementation, and paired
validation.

## 99. Gods: complete action order drafted

`docs/design/gods-order-review-2026-12-29.md` covers all twenty-three
nonland names and seven land names. It places loot/dredge setup before
Replenish and specifies a future/human God hardcast priority while
retaining the USER-approved autonomous hardcast prune through turn
eight. The complete action order and dormant hardcast slots await USER
review; no current goldfish cast is enabled by the draft.

## 100. Draft name inventory audited

All 39 `draft_unreviewed` tracker rows now point to an existing review
document and mention every current main-deck card name, including land
names. Thirteen drafts gained current-list land inventories; the
historical Bruna draft also gained the full printed Bruna name. The
Vampires and Green Stompy tracker document pointers were repaired.
This is a coverage audit, not USER review or validation. The active
Coin Flip agent remains deferred, and Wildpair is not in this tree.

## 101. Superseded Cyclone and Bruna drafts refreshed

`docs/design/unpredictable-cyclone-order-review-2026-12-29.md` replaces
the stale October Cyclone pointer. It gives the current thirteen
nonland names and nine lands an action order with searched cantrip
shuffle alternatives, the USER's cycle preference, and a proposed
Curator-before-Song position. It does not enable the old order or its
draw-turn restriction. `docs/design/bruna-order-review-2026-12-29.md`
replaces the old Greaves-last proposal with fifteen nonland slots,
eight lands, cast-Greaves-before-dorks, separate equip, and main-2
Colossification casts. Both await USER review and paired validation.

## 102. Vampires draft refreshed for the current list

`docs/design/vampires-order-review-2026-12-29.md` removes the old
Mavren Fein row, repairs the old singular deck path, and covers all
fourteen current nonland names and five land names. It retains the
provisional default-OFF watcher/lord/body→Baron→Vial sequence,
Vial puts, madness and Blood outlets, Bloodghast landfall, and both
main phases. The cast/action order awaits USER review and paired
validation; the separate cleanup-discard bucket proposal is not
adopted by this draft.

## 103. USER review index

`docs/design/mana-cast-order-review-index-2026-12-29.md` links the 39
current complete drafts that still need explicit USER review. The TSV
remains the implementation and paired-validation tracker. The index
helps review the full action tables deck by deck without treating an
agent's written draft as approval.

## 104. Prevent Damage and Mill approved orders staged in isolated trials

Prevent Damage's approved Q11-Q12 amendments are staged at `0bc36f8eb`
on `wip/pd-reviewed-order-20261229`: Zenith follows Tamanoa when fetching
it, joins the drains when fetching Dina, and moves to the noncreature tail
when failing to find. A targeted candidate generator tries both Vito/Dina
orders while preserving the other cast slots. `MTG_PD_REVIEWED_ORDER` is
default OFF. The focused build is running; Q13's matched end-of-main-2
pain sweep and paired validation are still owed.

Mill's approved action order is staged at `fb5960d96` on
`wip/mill-reviewed-order-20261229`, default OFF under
`MTG_MILL_REVIEWED_ORDER`. The trial binds all eleven cast names, prefers
the latest payable land entry after the Crabs, retains the held-fetch
activation position search, offers Oboro self-bounce with a held land,
and searches a Fractured Sanity cycle as a standalone breakpoint before
Visions. Its same-plan cycle seed remains after casts, so that specific
interleave needs a scenario check. The build, paired games, and slower-game
replays are pending. Neither isolated source branch is in this CAST branch.

## 105. Prevent Damage main-2 sweep staged

`e090ef81f` on `wip/pd-m2-sweep-20261229` stages the USER-approved Q13
repair, building on the Q11-Q12 trial. With `MTG_PD_ALL_M2=1`, the real
executor and rollout sweep pain lands after main 2, payment deferral can
reserve a source for that sweep, and the sweep no longer holds a land for a
further main. The existing flag remains default OFF. Focused scenario tests
were added; compilation, paired play, and slower-game replays are pending.

## 106. Eight reviewed orders: current-source paired pilot

The frozen `wip/phantom-plans` PGO binary completed a paired 300-standard
and 150-2HG pilot per deck in
`build/scratch/reviewed-order-matrix-20261229/`. Only the named deck's
order flag changed within each pair. Results are faster/slower game
counts (ON versus OFF), then ON/OFF recorded CPU ratio:

| Deck | Standard | 2HG | CPU std / 2HG |
|---|---:|---:|---:|
| Accomplished Alchemist | 5/0 | 3/0 | 0.985 / 0.935 |
| Dragonstorm | 3/0 | 1/0 | 0.537 / 0.750 |
| Morph | 5/0 | 1/0 | 0.939 / 0.948 |
| Critter Lifegain | 0/0 | 0/0 | 1.050 / 1.029 |
| Lifegain Heliod Combo | 0/0 | 0/0 | 0.957 / 1.007 |
| Stompy Surprise | 1/0 | 3/1 | 1.375 / 1.309 |
| Hydras | 1/0 | 0/2 | 0.820 / 0.875 |
| Hinata | 3/5 | 0/1 | 1.172 / 1.032 |

The slower-game replays are queued at exact depth 8, unlimited budget:
Hydras 2HG gi36/72; Hinata standard
gi9/111/181/219/279 and 2HG gi87. This pilot supports a larger held-out
check for Alchemist, Dragonstorm, and Morph. That disjoint 1,000-standard
and 500-2HG check per deck is queued at
`build/scratch/reviewed-order-heldout-20261229/` with a frozen copy of
the same PGO binary. Critter and Heliod changed
no win turn in the pilot, while Stompy's CPU cost is substantial for its
small turn gain. Its sole pilot slowdown, 2HG gi18, tied at T4 with the
same play digest in both arms at exact depth 8, unlimited budget.
Hydras and Hinata cannot be called validated until the
slower replays recover or their orders are amended.

## 107. Burn straight Blood-first: current-source isolation queued

The USER asked whether Searing Blood can simply precede Searing Blaze
in every board, instead of using the conditional ordering. The older
unconditional `o123b` arm failed the 2HG net-turn bar, but it did not
hold the later kill-trigger and Eidolon fixes fixed. The default-OFF
`MTG_BURN_BLOOD_STRAIGHT` trial at `88107341a` changes only the Blood
rank, including when Blood alone kills its target. A matched 1,000
standard / 500 2HG comparison against current conditional Blood-first
is queued in `build/scratch/burn-blood-straight-20261229/`. Both arms pin
the same reviewed Burn order, Eidolon-last rule, broad Light Up rule,
and generic cast-order prototype OFF. Its result and any slower-game
replays are pending; the conditional amendment remains under review.

## 108. White Knights' approved pairing alternative staged

The Q121/Q123 Silverblade rank and ready-partner tie had a neutral
300-standard / 150-2HG pilot, but Q122's pair-with-new-strong-creature
choice was still missing. The isolated `bb59bd8f4` trial adds a searched
cast-order candidate: when Silverblade has a ready partner, the search
also tries casting the strongest later hand creature immediately before
Silverblade. The existing partner choice then sees that new creature.
`MTG_WK_PAIR_ORDER` is default OFF and requires the existing default-OFF
`MTG_WK_SILVERBLADE_ORDER` rank arm. A focused order test and a matched
baseline / rank-only / rank-plus-pair pilot are queued at
`build/scratch/whiteknights-pair-order-20261229/`. Build, paired verdict,
and slower-game replays remain pending.

## 109. Treasure Hunt complete order: current-source cast check tied

The complete three-cast Treasure Hunt draft, including retrace, cycling,
outlet activation and the already reviewed held land drop, is awaiting
the USER's review. Its default-OFF `MTG_TH_CAST_ORDER` arm completed a
disjoint 1,000-standard / 500-2HG paired check at
`build/scratch/treasure-hunt-order-current-20261229/` using the CAST
Release build. All 1,500 win turns tied. The order arm used 0.997 / 0.994
times the standard / 2HG work units and 0.993 / 0.967 times the CPU;
play digests changed. The generic cast-order prototype was OFF in both
arms. This replaces the older pre-batch-11 evidence; focused
payable-fallback checks and the mana oracle census remain before
adoption. No slower game needs a depth-8 replay. The static `--cast-order-report` prints a
generic land-first line despite the payable Treasure Hunt hold hook, and
the depth-zero hook does not yet hold for a Throes-only hand. The latter
is an implementation gap in the complete action order, separate from
this cast-arm paired comparison.

## 110. Critter and Heliod: neutral-pilot orders enter held-out check

The 300-standard / 150-2HG current-source pilot changed no win turn for
either fully reviewed, default-ON order. A disjoint 1,000-standard /
500-2HG paired check for each is queued at
`build/scratch/reviewed-order-neutral-heldout-20261229/`, using the same
frozen PH PGO binary as the pilot. Only each deck's own order flag varies
within its pair; the generic cast-order prototype is OFF in both arms.
Both tracker rows stay `reviewed_enabled_check_validation` until this
check and any slower-game replays finish.

## 111. Stompy Surprise slower replay and held-out queue

The pilot's sole slower game, 2HG gi18, changed T4→T5 at shipped
settings. At exact depth 8 with unlimited budget the OFF and ON arms
both won on T4 with the same play digest. A disjoint 1,000-standard /
500-2HG paired check is queued at
`build/scratch/stompy-order-heldout-20261229/` on the frozen PH PGO
binary. The pilot's 31–38% CPU increase remains material, so the
held-out result must weigh both turns and CPU before this default-ON
reviewed order is called validated.

## 112. Alchemist, Dragonstorm and Morph: disjoint held-out results

The frozen PH PGO binary completed all 180 paired jobs (1,000 standard
and 500 2HG games per deck) in
`build/scratch/reviewed-order-heldout-20261229/`. Each pair changes only
its deck's reviewed order flag; the generic prototype is OFF in both arms.

| Deck | Standard faster/slower | 2HG faster/slower | Net turns saved, standard / 2HG | CPU ratio, standard / 2HG |
|---|---:|---:|---:|---:|
| Accomplished Alchemist | 10/0 | 7/1 | 10 / 7 | 1.017 / 0.997 |
| Dragonstorm | 3/1 | 2/1 | 2 / 1 | 0.636 / 0.615 |
| Morph | 5/0 | 6/1 | 6 / 5 | 0.953 / 0.947 |

Four slower games remain: Alchemist 2HG gi348, Dragonstorm standard
gi607 and 2HG gi118, and Morph 2HG gi259. Their eight exact-seed
depth-8/unlimited jobs are queued in `d8.json` beside the paired
manifest. The three orders remain `reviewed_enabled_check_validation`
until all four slower cases recover or the affected orders are amended.

## 113. Creature Giving reviewed Crop order: focused test and pilot

The focused Crop ordering scenario passed 1 case / 14 assertions. The
300-standard / 150-2HG paired pilot at
`build/scratch/creature-giving-crop-order/` found 1 faster / 1 slower in
standard (net zero turns) and 2 faster / 0 slower in 2HG (two turns
saved). CPU ratios were 0.974 / 0.982 and work-unit ratios were 0.986 /
1.001. The standard slower game, gi160 T4→T5, has two exact-seed
depth-8/unlimited replay jobs queued in `d8.json`. The default-OFF
reviewed order remains a trial until that replay and a disjoint held-out
check establish the validation verdict.

## 114. Mill reviewed action order: pilot improves turns but costs CPU

The revised cycle-to-Visions breakpoint test passed with the full
focused suite (2 cases / 48 assertions). The 300-standard / 150-2HG
paired pilot at `build/scratch/mill-reviewed-order/` found 29 faster /
9 slower in standard (20 net turns saved, plus one additional win) and
10 faster / 3 slower in 2HG (7 net turns saved). Work-unit ratios were
1.536 / 1.386 and CPU ratios were 1.618 / 1.369. The `d8.json`
manifest contains 24 exact-depth jobs for all 12 slower games. The
reviewed order remains default OFF: those replays and a reduction in the
large CPU cost are needed before a held-out adoption check.

## 115. Maze's End reviewed order: funding revision pilot

The three focused scenarios passed 60 assertions, including Summit,
first Gate, Exploration, second Gate and both Summit draws. The
300-standard / 150-2HG paired pilot at
`build/scratch/maze-reviewed-order/` found 13 faster / 12 slower in
standard (one net turn saved) and 4 faster / 4 slower in 2HG (net zero).
Work-unit ratios were 1.185 / 1.182 and CPU ratios were 1.399 / 1.312.
The `d8.json` manifest holds 32 exact-depth jobs for the 16 slower
games. The USER-directed order remains default OFF; the CPU increase
and slower cases require repair or recovery before a held-out check.

## 116. Critter, Lifegain Heliod and Stompy: disjoint held-out checks

The frozen PH PGO binary completed 1,000-standard and 500-2HG pairs per
deck in `build/scratch/reviewed-order-neutral-heldout-20261229/` and
`build/scratch/stompy-order-heldout-20261229/`. The manifests omit the
generic prototype flag, which the PH binary does not contain.

| Deck | Standard faster/slower | 2HG faster/slower | CPU ratio, standard / 2HG | Verdict |
|---|---:|---:|---:|---|
| Critter Lifegain | 1/0 | 0/1 | 1.025 / 1.023 | 2HG gi412 T4→T5 exact replay queued |
| Lifegain Heliod Combo | 1/0 | 1/0 | 0.975 / 0.953 | reviewed default-ON order validated |
| Stompy Surprise | 3/1 | 5/2 | 1.467 / 1.242 | three slower exact replays queued; CPU cost too high |

Stompy's earlier 2HG pilot slow gi18 tied at exact depth eight, but the
three new held-out slower games need their own replays. Critter and
Stompy remain `reviewed_enabled_check_validation`; Heliod moves to
`reviewed_enabled_validated` because neither pilot nor held-out check
found a slower game and CPU fell in both held-out formats.

## 117. Anti-Lifegain and Jumbo Cactuar: reviewed orders validated

The current CAST Release binary completed 1,000-standard and 500-2HG
pairs per deck in `build/scratch/reviewed-order-followups-20261229/`.
Anti-Lifegain's USER-approved tutor/land completion tied every win turn;
work was flat and CPU ratios were 0.989 / 0.973. Jumbo Cactuar's
USER-reviewed full order was 10 faster / 0 slower in standard and
2 faster / 0 slower in 2HG, with work ratios 0.990 / 0.990 and CPU
ratios 0.992 / 1.004. Neither has a slower game to replay. Both move to
`reviewed_enabled_validated` for their current lists.

## 118. White Knights: pair-search pilot neutral, CPU cost open

The three-arm pilot at `build/scratch/whiteknights-pair-order-20261229/`
compared the inherited order, the USER-approved Silverblade rank, and
the searched pair-now alternative on 300 standard and 150 2HG seeds.
Every win turn tied. Relative to the inherited order, the rank arm's
CPU ratios were 1.080 / 0.959 and the pair arm's were 1.255 / 1.091;
work changed by at most 0.8%. The focused pair-order scenario passed
27 assertions.

The disjoint 1,000-standard / 500-2HG three-arm check then found no
slower game. The rank arm tied all standard turns and was one turn
faster in 2HG, with CPU ratios 0.988 / 0.990. The pair arm had exactly
the same win turns as the rank arm, but CPU ratios 1.130 / 1.171 versus
the inherited base. The rank amendment clears the paired validation
bar and is default ON in the isolated White Knights branch. The
searched pair alternative remains OFF pending the USER's CPU tradeoff
decision.

## 119. Burn: straight Blood-first retested against the condition

On the current CAST source, `MTG_BURN_BLOOD_STRAIGHT` was compared with
the enabled conditional Blood-before-Blaze rule while cross-main
Eidolon-last stayed ON and narrow Light Up stayed OFF. Two disjoint
1,000-standard / 500-2HG paired sets each tied every win turn: 2,000
standard and 1,000 2HG pairs total. Work was flat, and CPU ratios were
1.002 / 1.000 in the first set and 0.988 / 0.998 in the holdout.
The historical 2HG 1/1 seed 11671355 gi1354, which once lost a turn
under unconditional Blood-first, now tied T6 in both arms. The 3/3
seed 11670487 gi486 tied T5. The straight rule remains a default-OFF
trial until the USER reviews this replacement of the condition.

## 120. Maze's End: payable-Summit guard retest

The revised isolated Maze arm skips funding-order alternatives when
Guild Summit is already payable before a land drop and the plan has no
Amulet. The focused suite passed 3 cases / 69 assertions. The matched
300-standard / 150-2HG pilot at
`build/scratch/maze-reviewed-order/payable-guard-games/` found 13
faster / 12 slower standard and 4 faster / 3 slower 2HG games. The
off-arm wins files are byte-identical to the earlier pilot. Work ratios
fell from 1.185 / 1.182 to 1.153 / 1.158, and CPU ratios from 1.399 /
1.312 to 1.268 / 1.204. One 2HG slower game recovered; 15 slower
games remain. The trial remains default OFF pending exact-depth replay
and a CPU verdict.

## 121. Prevent Damage: reviewed order and main-2 sweep pilot

The isolated Q13 main-2 sweep built and its focused test passed 2 cases
/ 30 assertions. The four-arm pilot at
`build/scratch/pd-reviewed-order/` ran 300 standard and 150 2HG seeds
per arm. Relative to the inherited order/phase baseline, the reviewed
Zenith and Vito/Dina order alone tied every win turn, with work ratios
1.002 / 1.006 and CPU ratios 1.026 / 1.033. The repaired ALL_M2 phase
alone was 1 faster / 3 slower in standard (two net turns lost) and tied
all 2HG turns; work ratios were 0.871 / 0.925 and CPU ratios 0.911 /
0.918. The combined arm had exactly the same win turns as ALL_M2, with
CPU ratios 0.947 / 0.932. Standard gi42, gi113 and gi210 each lost one
turn under the combined arm; the six exact-depth/unlimited jobs in
`d8.json` completed, with gi210 still one turn slower (§122). The
reviewed order remains a default-OFF trial pending a held-out check,
and the main-2 amendment needs repair before adoption.

## 122. Exact-depth outcomes for the queued reviewed orders

The short queued depth-8/unlimited paired replays completed:

| Deck | Shipped-setting slower case(s) | Exact-depth result |
|---|---|---|
| Accomplished Alchemist | 2HG gi348 | both T5 |
| Dragonstorm | standard gi607; 2HG gi118 | both T5; both T7 |
| Morph | 2HG gi259 | still T4→T5 |
| Creature Giving | standard gi160 | both T4 |
| Critter Lifegain | 2HG gi412 | still T4→T5 |
| Stompy Surprise | standard gi792; 2HG gi188, gi414 | both T4; both T3; both T4 |
| Hydras | 2HG gi36, gi72 | gi36 both T6; gi72 still T5→T6 |
| Prevent Damage combined ALL_M2 | standard gi42, gi113, gi210 | first two both T6; gi210 still T7→T8 |

Alchemist and Dragonstorm now meet the reviewed-order validation bar
on the pilot plus disjoint held-out check: their only slower cases
recover at exact depth. Stompy's sampled slower cases also recover,
but its held-out CPU rise (1.467 standard, 1.242 2HG) still needs a
cost verdict. Creature Giving needs a disjoint held-out check. The
persistent Critter, Morph and Hydras cases remain validation failures
to diagnose; the Prevent Damage main-2 amendment stays OFF. Frozen PH
PGO source was used for Alchemist, Dragonstorm, Morph, Critter, Stompy
and Hydras; the CAST binary for Creature Giving; and the isolated PD
binary for Prevent Damage.

## 123. Treasure Hunt payable-Throes and cast-order pilot

The depth-zero payable-Throes held-drop scenario passed 1 case / 39
assertions. The four-arm pilot at
`build/scratch/th-land-hold-complete-20261229/` ran 300 standard and
150 2HG seeds each for inherited, held-drop, cast-order and both.
Every paired win turn tied. The held-drop arm's wins files were
byte-identical to inherited in all nine blocks, so this sample did not
exercise a play change from that hook. The cast-order arm changed play
digests but tied wins; work ratios were 0.999 / 1.000 and CPU ratios
1.013 / 0.976. The combined arm likewise tied wins, with work ratios
0.999 / 1.000 and CPU ratios 1.026 / 0.940. Both levers stay default
OFF while the full action order awaits USER review.

## 124. Persistent slower replay traces

The exact-depth traces at
`build/scratch/persistent-reviewed-order-traces-20261229/traces/`
confirm the three frozen-PH failures are real choices, not missing
win-file output:

- Critter 2HG gi412: inherited starts with Remote Farm, then casts
  Soul's Attendant and Voice of the Blessed on turn 2, winning turn 4.
  Reviewed order starts with Plains and Attendant on turn 1, delays
  Voice, and wins turn 5. The earliest divergence is the land-and-cast
  choice, not a relative ordering of two selected casts.
- Hydras 2HG gi72: inherited casts Vernal Bloom on turn 3 after the
  suspended Search for Tomorrow has supplied the fourth Forest, then
  two Neverwinter Hydras on turn 4, winning turn 5. Reviewed order
  spends turn 3 on one Hydra and delays Bloom to turn 5, winning turn
  6. The approved Bloom-before-Hydra rank applies inside a selected
  plan; the search chose a different cast set.
- Morph 2HG gi259: inherited holds Might of Old Krosa until the turn-4
  Wild Defiance / double-strike line and wins turn 4. Reviewed order
  spends Might on turn 2, delays Legion Leadership, and wins turn 5.
  The cast-order tier does not itself require an early-turn Might;
  the turn-plan choice diverges.

Prevent Damage standard gi210 also diverges before the winning turn:
the inherited phase casts Rhox Faithmender on turn 3, while ALL_M2
casts Vito in main 2 and waits until turn 5 for Rhox, losing turn 7
lethal. Those phase/cast-set choices need targeted repairs and new
paired checks; changing rank alone is not yet justified by these
traces.

## 125. Prevent Damage order-only held-out check

The isolated `MTG_PD_REVIEWED_ORDER=1`, `MTG_PD_ALL_M2=0` arm was
compared with both off on disjoint seeds at
`build/scratch/pd-reviewed-order/heldout-games/`. All 1,000 standard
and 500 2HG win turns tied. Work ratios were 1.003 / 1.004 and CPU
ratios 1.038 / 1.013. The approved Zenith/Vito-Dina order now defaults
ON on its isolated branch. The phase amendment remains OFF: standard
gi210 still loses a turn at exact depth (§122–124). This validates the
cast-order amendment separately, while the full phase/action policy
still needs the main-2 repair.

## 126. Creature Giving disjoint held-out check

The USER-approved Crop order remained default OFF for a disjoint
1,000-standard / 500-2HG paired check at
`build/scratch/creature-giving-crop-order/heldout-games/`. Standard was
5 faster / 5 slower, one net turn lost; 2HG was 4 faster / 5 slower,
also one net turn lost. Work ratios were 0.991 / 0.987 and CPU ratios
0.995 / 0.970. The pilot's sole slower game recovered at exact depth,
but the held-out run adds ten slower seeds. The first ten exact-depth
jobs cover all five slower standard seeds. Three recover (gi231, gi253,
gi795), while gi300 and gi598 still lose a turn at depth 8 with
unlimited budget. All five slower 2HG seeds recover at exact depth.
Thus eight of ten slower games recover, but the two persistent standard
losses fail the adoption bar. The Crop trial remains default OFF. A
full trace of gi300 shows the first divergence on turn 2. With the
trial off, the executor casts Enlightened Tutor for Tree of Tales,
then Crop Rotation shuffles that target away; the seeded next draw
is another Crop, which fetches a second Forbidden Orchard on turn 3
and gives Defense of the Heart enough opposing creatures to win on
turn 4. With the approved order on, Crop precedes Enlightened Tutor;
the tutor's Defense survives to the turn-3 draw, but the board has
one fewer opposing Spirit and wins on turn 5. This looks like the
old order exploiting a known post-shuffle draw. The required
`MTG_NC_SEARCH=1` exact replay for gi300 and gi598 is queued before
classifying either as a clairvoyance exception.

## 127. Mill approved order: cost attributed to searched cycling

The isolated Mill branch added a measurement-only
`MTG_MILL_REVIEWED_PARTS` mask (default 7, retaining the full trial):
1 = cast ranks, 2 = Crab/land and Oboro timing, 4 = searched Fractured
Sanity cycling. On the first 50 standard and 50 2HG pilot games, mask 0
with the order flag on matched the inherited off arm exactly in both
digests and work units. Mask 7 reproduced the original full-trial
digests and work units. Relative to mask 0, ranks alone used 0.996x /
0.966x work, land/Oboro alone 1.032x / 1.056x, and cycling alone
1.537x / 1.661x. The full arm used 1.628x / 1.499x. Component
interactions prevent adding these ratios, but searched cycling is the
clear CPU driver. The mask-4 traces initially suggested an order
inversion in 2HG gi39, but Visions drew the Fractured Sanity that was
then cycled: it could not have gone first. A trial filter now removes
same-plan Visions-plus-cycle shapes when both are already available.
Its first 50/50 check moved no win turn and reduced work by 4.4% /
3.8%, but changed three standard play digests; the larger paired pilot
was then checked on all 300 standard / 150 2HG pilot seeds: four
standard and two 2HG play digests changed versus the unfiltered full
order, with every win turn tied. Work fell 4.2% / 4.2%, but the
filtered full arm still used 1.472x / 1.327x the inherited work and
still had 29 faster / 9 slower standard and 10 faster / 3 slower 2HG
games. The old exact batch was stopped after five jobs when this trial
started. The full order remains default OFF pending cycling CPU repair
and exact-depth replays of the retained arm.

## 128. Creature Giving non-clairvoyant exact verdict

The two residual slower standard seeds from §126 were replayed with
`MTG_NC_SEARCH=1`, depth 8 and unlimited budget on the same isolated
Crop-order binary. Both losses disappeared: gi300 was turn 6 in both
arms, and gi598 was turn 5 in both arms. The inherited gi300 turn-4
line in the clairvoyant run depended on shuffling away an Enlightened
Tutor target and receiving a known Crop Rotation draw; the NC result
supports the post-shuffle clairvoyance classification. The isolated
Crop switch now defaults ON on `wip/cg-order-20261229`.
It still needs current shared-source integration and the smoke gate
before landing. The separate Orchard land-timing item remains open.
