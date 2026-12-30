# Sea Creatures: complete action-order draft

**Status (2026-12-30):** The USER approved this complete order. Paired
standard and 2HG held-out validation passed with no slower game; it is DEFAULT ON,
with `MTG_SEA_FULL_ORDER=0` restoring the prior order. The scoped
smoke and regression gate has been accepted. The current main deck has sixteen distinct nonland names
and eight land names. `SeaCreaturesProvider` already enforces the USER's
main-1 Kraken plan, full main 2, fetch, Sprawl-colour, bounce-decline,
Sin-harvest, Gorger-exile, and Whelming Wave rules. This draft retains
all of them and gives selected casts a total preferred order.

| Position | Action | Preferred phase and condition |
|---:|---|---|
| Land | Play the chosen land | Main 1 only with a Spawning Kraken plan; otherwise main 2 under the existing rule. Move before a cast it funds. The USER's fetch preference is Breeding Pool, then Island, then Forest, with the current fallback beyond them. The search may decline a drop where its phase rule allows. |
| 1 | Cast Wild Growth | Main 1 with Kraken when an untapped enchanted land can repay its cost; otherwise main 2. Keep the USER's Wild Growth-before-Utopia preference. |
| 2 | Cast Utopia Sprawl | Same payback timing, enchanting a legal Forest and using the USER-approved blue choice. The current green-need exception remains off. |
| 3 | Cast Sol Ring | Main 1 with Kraken when it pays back this turn; otherwise main 2. The two green Auras precede it because Ring's colourless mana cannot pay their green costs, while an enchanted land can pay for Ring. |
| 4 | Cast Overgrowth | Same payback timing on an untapped land; adds two green on later taps. |
| 5 | Cast Worn Powerstone | Main 2. It enters tapped and cannot pay back this turn, so it does not enter a main-1 Kraken plan. |
| 6 | Cast Spawning Kraken | Main 1 with the chosen land/payback-mana plan when available. It creates a 9/9 token when a controlled Sea creature deals player combat damage; the attack and token entry are separate. |
| 7 | Cast Kiora Bests the Sea God | Main 2. Chapter I makes an 8/8 Kraken; later tap and steal chapters remain on the Saga schedule and the USER's steal-target rule. |
| 8 | Cast Summon: Leviathan | Main 2. Later chapter II/III attack draws open post-combat continuations. Its chapter-I bounce resolves on entry. |
| 9 | Cast Koma, World-Eater | Main 2. Combat damage later creates Serpent tokens; a prior Spawning Kraken can also watch that hit. |
| 10 | Cast Serpent of Yawning Depths | Main 2. Its evasion grant is largely inert against passive blockers but the creature still attacks on later turns. |
| 11 | Cast Sin, Unending Cataclysm | Main 2 after the Sagas when counters are present. Preserve the USER's strip-Sagas-only autonomous harvest choice and searched human menu. |
| 12 | Cast Hullbreaker Horror | Main 2 by preference. Its flash timing remains legal; its cast-trigger bounce is declined autonomously under the USER's goldfish rule. |
| 13 | Cast Brinelin, the Moon Kraken | Main 2. Its ETB and later large-spell bounce triggers are likewise declined autonomously. |
| 14 | Cast Trench Gorger | Main 2. Its entry exiles all library lands when at least six remain, otherwise declines, under the USER's existing rule. |
| 15 | Cast Lorthos, the Tidemaker | Main 2. Its attack-time `{8}` tap choice remains separate; its body can attack on a later turn. |
| 16 | Cast Whelming Wave | Trailing completeness slot. `SeaCreaturesProvider::NeverCast` excludes it from autonomous goldfish plans under the USER's ruling. |

The land row covers Island, Breeding Pool, Misty Rainforest, Forest,
Windswept Heath, Flooded Grove, Hedge Maze, and Flooded Strand. Fetch
cracks, Aura hosts, Sprawl colour, Worn's tapped entry, Saga chapters,
Sin's counter subset, Gorger's land-exile count, and every combat or
attack action remain distinct choices. Spawning Kraken is the only
nonmana main-1 cast in the USER's current policy; payback Auras and Sol
Ring accompany it, and other casts go to the full searched main 2.
Cards drawn by Summon: Leviathan's attack trigger are reconsidered in
that post-combat main. The table does not force every payable creature
to be cast.

**Implementation points.** The approved positions put Kiora before Summon,
Koma before Serpent, Sin after both Sagas, and order the three eight-mana
creatures as shown. Stage a deck-only default-OFF total order and
validate paired standard and 2HG games, including Kraken-main-1,
Leviathan-draw-main-2, and Saga→Sin lines.

The USER proposed the Wild Growth → Utopia Sprawl → Sol Ring ordering on
2026-12-30. It also follows the earlier Bruna and Fungus land-Aura-before-
Ring reasoning recorded in this repository. The USER approved the revised
full Sea Creatures order on 2026-12-30; measurement remains.

## Paired pilot (2026-12-30)

With the full-order flag on versus off on identical seeds, 300 standard
and 150 2HG games had **zero changed win turns**. Work was 1.0025x
standard and 1.0045x 2HG; CPU was 0.9950x standard and 0.9858x 2HG.
The disjoint 1,000-standard/500-2HG held-out check tied **every win
turn** in both formats. Work was 0.9983x standard and 1.0019x 2HG;
CPU was 0.9635x standard and 0.9864x 2HG. The order costs essentially
no extra search work and had no slower game in that held-out set.

## Scoped gate and exact slow-game replay (2026-12-30)

The scoped smoke batch exposed one Sea Creatures 2HG game outside the
held-out seeds: seed 1001, game index 16 moved from turn 5 to turn 6 at
the shipped depth-5, 20 ms setting. At depth 8 with no budget limit, the
order-off and order-on replays both won on turn 5 with the same play
digest. The searched regression rows had no changed win turn; one
depth-zero standard regression game improved by a turn. This is budget
churn in a reachable turn-5 line, not a persistent loss. The approved
order remains DEFAULT ON.

The joint Green Stompy and Sea Creatures gate passed 860 scenario checks,
1163 strict viewer references with zero play drift or enumeration gap, and
both required-beat references. Smoke and regression ground truth were
accepted only for the four affected deck keys; `check_gt_logs.py` reported
1948 consistent logs, zero stale and zero missing.
