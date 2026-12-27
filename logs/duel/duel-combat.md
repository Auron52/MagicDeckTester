# set6 review row D: duel attack/block and casting misplays (fix agent D, wip/duel-combat)

Base `origin/wip/ctl-int9` 5ee326efe. Traces: `build/scratch/ctl-integrated/probe_ctlint5/trace/` (engine f2e19ae78).
Scratch (binaries, re-runs): `build/scratch/duel-combat/`.

## Triage (all ten items)

| # | Item | Root cause (code + trace) | Owner / action |
|---|---|---|---|
| 1 | Stompy attacks dorks / Archdruid into untapped blockers and open flash mana | In int9 a duel side's attacks are the provider's standing `AttackWith` policy: `MTG_DUEL_ATTACK_HOLD` is DEFAULT OFF here (`DuelDefenderModel.cpp` AttackHoldFanOn), so "keep it home" is never a searched option. The trace has no why record for any of these attacks (Stompy__Merfolk__01 seq 32/45/66, Merfolk__Stompy__00 seq 17, Merfolk__Stompy__01 seq 58). | D-6 (USER: "a search for this pretty much regardless ... then how much we prune"): the fan is DEFAULT ON on `wip/duel-ahprune` 61dc2f1a3, not yet in int9. Not changed here; probe below. |
| 2 | Blocks ignore the attacker's burn reach | `DefenderLeaf` (DuelChannel.cpp) ranks tier, clock, clock2, board, life; the clocks (`ChumpAwareTurns`) count creature damage only. Stompy__MBurn__00 seq 38: chump and no-block both "dead on turn 4" in the race, the board keeps the elf. | FIXED as a lever, DEFAULT OFF (a valuation, USER-owned): `MTG_DUEL_LEAF_BURN`. USER question below. |
| 3 | Missed Lord-of-Atlantis double block | NOT the menu: `[duel-block] cands=4 total=4` = none, Mystic, Archdruid, Mystic+Archdruid (Fyndhorn was tapped). The leaf scored the double block as "dead next turn" too, because `ChumpAwareTurns` lets the defender block ONE attacker per turn (one chump a turn), and it modelled islandwalkers as blockable. Both lines tied at clock 1; clock2 (our own clock, three elves faster than two) kept the no-block. | FIXED: `MTG_DUEL_LEAF_MULTIBLOCK` DEFAULT ON (each blocker blocks once per turn; an attacker no opposing creature can block is never blocked). |
| 4 | Searing Blaze aimed at Burn itself and its own Incinerator (Stompy__MBurn__01 seq 35) | `FixedBurnCandidates` (core/SpellEffects.h) keeps the caster-side Multi pairs always (they exist for the no-opposing-creature prowess line); the main-2 search tied them at "win T4" and executed the self pair. | FIXED (sound dominance under the deck's own-target prune): caster-side pairs are folded whenever an opposing creature pair exists. |
| 5 | Worldly Tutor fetched Archdruid over a T4 lethal Craterhoof (Stompy__Merfolk__01 seq 30) | The T4 Hoof needs 8 mana = 4 lands + 3 dorks + Archdruid's elf mana; without Archdruid it is 7. The standing attack policy sends Archdruid into the untapped Mistbinder at seq 32, and the search's rollout loses it there, so no Hoof line exists for the search; "win T5" in every world. Same root as item 1. | Depends on the D-6 attack-hold fan; probe below. |
| 6 | Haste Swiftspear cast in main 2 (MBurn__Cyclone__00 seq 11) | NC-K re-pick (`agree0=5 cands=9 pick=1 changed=1`) chose "Fiery Islet, no main-1 cast"; the main-2 search then cast Swiftspear. Both lines tie on win turn; one d3 pass even scored "no cast" win T3 and the main-1 Swiftspear "no win" (budget noise). Nothing in int9 implements X-1. | X-1 is the `wip/duel-m2-alap` work (DUEL_SECOND_MAIN + the ALAP main-1 rule, which keeps a haste attacker in main 1: `kAlapHaste` / HasteAccessFor). The tie itself is the winprob agent's scoring. Not changed here. |
| 7 | Chandra, Torch of Defiance never activated | Not a defect. Loyalty activations are enumerated (TurnSolver.cpp "Planeswalker loyalty activations"; `exile_top_cast_or_damage` variants) and unit-tested in duel (test_duel_midburn.cpp). Chandra was cast only twice in the 40 games (Stompy__MBurn__01 seq 50, MBurn__Stompy__01 seq 39), both on the turn Burn won; the activation could not matter. | None. (Casting her for no effect on a lethal turn cost 1 Islet life once; harmless.) |
| 8 | Burn defers its T1 land and is never offered it again (MBurn__Merfolk__01 seq 7) | (a) NC-K with `nowin=8` (every world no-win) picked `land=(defer): <nothing>` on rollout noise: the no-win plateau (winprob agent). (b) The main-2 search scored ONE option (`<pass>`), although `Main2DropEnabled()` is true and the drop was open; to be confirmed on the int9 re-run (below). | (a) winprob agent. (b) see re-run section. |
| 9 | Merfolk never prices Waterlogged Grove's life (Stompy-Merfolk g1/g3) | Land-choice ties: win turn does not price the 1 life per Grove tap, so Grove vs Island falls to option order. | Same mechanism agent A (wip/duel-landchoice) is changing (land-drop preference, basics vs Price of Progress); a painless-first tie order belongs in that rule. Handed over, not changed here. |
| 10 | Zero main-2 casts in Stompy-Merfolk | int9 searches no post-combat main for a deck `DeckUsesSecondMain` leaves single-main: across all 40 traces only Midrange Burn has a MAIN_2 step (8); Stompy, Merfolk, EE, Cyclone have none. | `wip/duel-m2-alap` (DUEL_SECOND_MAIN, default ON there: every duel side searches main 2). Not changed here. |

## Fixes (commit 5d56e832d)

### A. Race leaf: multi-block and unblockable attackers (`MTG_DUEL_LEAF_MULTIBLOCK`, heurarm DUEL_LEAF_MULTIBLOCK, DEFAULT ON)
`ChumpAwareTurns` (DuelChannel.cpp): every turn each blocker may block one attacker, biggest attackers first (a survivor
stays, a chump is used up), instead of one blocker per turn; `RaceAtk::unblk` (computed in DefenderLeaf with
`ctrlblock::CanBlock` against every opposing creature) is never blocked. `=0` is byte-identical to the old leaf.
DefenderLeaf feeds the block search, the Wave searches, the response searches (fetch timing, pitch, gifts, Devil
choice), so this moves duel play broadly: it needs the held-out duel A/B below. Goldfish never calls it.

### B. Burn reach in the race (`MTG_DUEL_LEAF_BURN`, heurarm DUEL_LEAF_BURN, DEFAULT OFF)
`duel::BurnPerCard(decklist)` = face damage of the list's instant/sorcery direct damage that can hit a player
(max(damage, landfall_damage)) / list size, in hundredths (Midrange Burn 72/60 = 120; the other four small-set decks 0).
SearchBlocks sets `t_leaf_burn` from `BlockPrune::{atk,def}_burn` (DuelRunner fills them for the real block search);
the race then deals hand-count x reach before the first attack and the reach once more every turn. Public information
only (hand count, open list). Real block decisions only (not the attacker's lookahead forecast).

### C. Searing Blaze caster-side pairs (`FixedBurnCandidates`, core/SpellEffects.h)
Under the provider's `PrunesOwnFixedBurnTargets` (Midrange Burn default ON), when any opposing-creature pair exists the
caster-side pairs (our face / walker + our creature) are dropped: the same cast with the damage moved off our face and
creature onto theirs (and Incinerator's trigger) dominates them. Human / unpruned menus and the cast-time list keep all.
Goldfish: only a tie between a self pair and an opposing pair could move (the passive-spawn prune already removed most).

### Tests (test/unit/test_duel_combat_d.cpp, test_midrange_burn_spells.cpp)
Multi-block clock (3x 3/3 into two 1/1s at 5 life: clock 1 -> 2); islandwalker vs an Island walled by a 0/5 (never ->
2 turns); the Stompy__MBurn__00 shape (3/4 attacker, three 1/1s, 6 life, 1 card at 1.2 burn/card: no block without the
lever, chump with it); BurnPerCard on Midrange Burn (120) and Merfolk (0); Blaze caster-side pairs only with no opposing
creature, all pairs on the cast-time list.

## Successor refinements (commit d5ee2ac4a, MULTIBLOCK path only)
Two defects in fix A, found in review before any re-run:
1. `RaceAtk::unblk` asked `ctrlblock::CanBlock`, which requires an UNTAPPED blocker. At a block leaf the attacker's
   creatures have just attacked (tapped), so every creature of the defender read as "unblockable" in its own race (the
   race assumes both sides untap). Now asked of an untapped copy. Test: a tapped 3/3 and 0/4 still wall a 2/2.
2. The multi-block race chumped EVERY attacker every turn (eager). A chump on a small attacker throws away a blocker
   that would stop the biggest attacker next turn, so it could die SOONER than the one-block race (5/5 + 1/1 into two
   0/1s at 11: eager turn 3, one-block turn 4). Now: survivors block for free (each the biggest attacker it survives),
   one chump a turn on the biggest unblocked attacker, more chumps only while the turn would otherwise be lethal (never
   sooner than the one-block race). Test added; the predecessor's tests still hold by hand-trace (3x 3/3 vs two 1/1 at
   5 -> 2; islandwalker -> 2; burn chump shape unchanged).

## Base re-runs (int9 binary 5ee326efe, `build/scratch/duel-combat/base1`)
All ten games are byte-identical to the probe_ctlint5 traces (first divergence = end of game in every job), so the
probe traces are the int9 base for every set6 game.

### Item 8 (Burn defers its T1 land, CEN__MBurn__Merfolk__01 seq 7): REPRODUCES on int9 (identical game).
(b) is explained and is not a separate defect: `HeldLandBarredFromMain2` (TurnSolver.cpp ~3504) drops a land held
since main 1 from the main-2 drop menu (EnumeratePlansWithLand, ~120991/121017). That is a fold whose premise is that
main 1's own "play the land" plans cover it, so once main 1 has picked "defer", main 2 can only `<pass>` ("1 scored").
The whole defect is therefore (a): the NC-K main-1 pick on the all-no-win plateau (`nowin=8`), the winprob agent's.

## Attack-hold probe (int9 binary + MTG_DUEL_ATTACK_HOLD=1 on both sides, `build/scratch/duel-combat/base_ah`)
The hold fan changes both sides' search from turn 1, so both games diverge at once (seq 9 / seq 11: Merfolk casts
Tide Shaper instead of Kumena's Speaker; plays Island instead of Botanical Sanctum). Positions are analogues only.
- **Item 1 (dork attacks):** Stompy__Merfolk__01: Stompy declares NO attack all game (base: Fyndhorn + Archdruid into
  Mistbinder at seq 32, three dorks into three blockers at seq 45, Fyndhorn + Archdruid at seq 66). Merfolk__Stompy__00:
  the T2 Fyndhorn attack still happens but into an empty board (Merfolk had no 1-drop in this branch: harmless); the T5
  lone Archdruid attack into four untapped Merfolk (seq 61) remains (unblocked; also present in base seq 60).
  Verdict: the fan removes the reckless dork attacks in the game where they cost material; one lone-lord attack remains.
- **Item 5 (Tutor Archdruid over lethal Hoof):** NOT testable from this probe: in the AH branch Archdruid died on T2
  (blocked a Mistbinder-pumped Tide Shaper) and T3 Tutor took Vaultborn Tyrant; no T4 Hoof position arises.
- **Seen in the AH run (Stompy__Merfolk__01 seq 26-28), NOT an executor defect:** the full-line search chose
  `land=Turntimber Symbiosis/back: Worldly Tutor + Elvish Mystic` (win T8), but Stompy then cast only Worldly Tutor and
  ended the turn with no land drop (duel-cost `lands=1,2,4,5`). The MTG_BP_TRACE repro (`base_ah_bp/batch.err`, same
  digests) shows why: `[nc-k] seed=9500042 T3 K=8 agree0=3 cands=24 pick=9 changed=1 nowin=78`. The NC-K vote replaced
  the search's plan with candidate 9 (Tutor, land deferred) on an almost all-no-win plateau, and
  `HeldLandBarredFromMain2` then kept main 2 from playing the land. This is item 8's mechanism again (owner: winprob).
  Second instance for the winprob agent: a do-less pick on the no-win plateau that skips a land drop and a mana elf.

## Re-runs on the fix build and verdicts
Binary `build/scratch/duel-combat/mtg.fix1` = burst combat1 of d5ee2ac4a (multi-block + tapped/lazy-chump
refinements + Blaze fold; LEAF_BURN off). Out: `build/scratch/duel-combat/fix1/`. Compared with base1 (= probe). The
Wave fix 59d586571 came later, but none of these ten games has a Parallax Wave, so it cannot change them.
**Winner and round unchanged in all 10. Byte-identical: Stompy__MBurn__00, MBurn__Stompy__00, MBurn__Stompy__01,
MBurn__Cyclone__00.** Every changed decision in the other six:

| Game | Seq | Base -> Fix | Verdict |
|---|---|---|---|
| Stompy__Merfolk__00 | 48 | Merfolk T4: all three (Tide Shaper, Mistbinder, Lord) attack (10) -> Lord stays home, the two islandwalkers attack (7) | BETTER for Merfolk: its forecast of Stompy's blocks now has the Mystic + Archdruid double block that kills the Lord (the item-3 block), so it does not offer it; islandwalk stays on (static). 3 less damage. |
| Stompy__Merfolk__00 | 48 | Merfolk T4 main 1 after Spreading Seas: Silvergill Adept cast -> not cast (`[search] <pass> win T5` vs `Silvergill win T6`) | WORSE-looking: a 2-mana body + card left in hand with no instant to hold mana for. The search's win-turn preference (winprob's objective / Merfolk has no main 2 here, item 10), moved by the new leaf. Cast on T5 anyway; same win round. |
| Merfolk__Stompy__00 | 61 | Archdruid attack unblocked -> Silvergill Adept (4/3) blocks Elvish Archdruid (3/3): a trade | BETTER for Merfolk: a 2-drop for Stompy's lord + mana engine while Stompy holds Craterhoof + Ghalta. Merfolk wins r6 either way, 13 life vs 10. |
| Stompy__Merfolk__01 | 3 | Stompy T1 Turntimber Symbiosis (3 life) -> Forest | BETTER: same mana, no life, Symbiosis keeps its spell face. (A tie the leaf perturbed; the game diverges from here.) |
| Stompy__Merfolk__01 | all | Stompy attacks dorks/Archdruid into untapped blockers (seq 32/45/66) -> Stompy never attacks | BETTER (item 1 analogue). |
| Stompy__Merfolk__01 | 47, 64 | -- -> Mystic + two Priests triple-block Mistbinder; Fyndhorn + Priest double-block Master of the Pearl Trident | BETTER: the multi-block race finds the lord-killing gang blocks. |
| Stompy__Merfolk__01 | 21 | -- -> Elvish Archdruid blocks a Mistbinder-pumped Tide Shaper (2/2): Archdruid traded for a 1-drop (`rule=1 tier=2 clock=-10`) | QUESTIONABLE, NOT this change: the same block is chosen by the int9 binary in the AH probe (base_ah). The block valuation does not price a 3-mana lord + mana engine above a 1-drop. For the block-valuation owner. |
| Merfolk__Stompy__01 | 8 | Stompy T1 Forest -> Turntimber Symbiosis untapped (3 life), and Symbiosis again T2 (3 more) | WORSE: 6 life paid vs 3 (Stompy ends T4 at 1 vs 5). Land-choice tie (win turn does not price the life): agent A's land-choice rule (wip/duel-landchoice), perturbed by the new leaf. |
| Merfolk__Stompy__01 | 58 | Stompy T4: Mystic + Fyndhorn attack into Cosi's Trickster (Fyndhorn blocked) -> no attack | BETTER (item 1 analogue). |
| Stompy__MBurn__01 | 35 | Searing Blaze at Burn itself + its own Incinerator -> at Stompy + Priest of Titania (landfall 3+3); Incinerator's trigger kills Elvish Archdruid | BETTER (item 4): two mana creatures and 3 face for one card; Stompy can no longer cast World War Hulk on T4. |
| MBurn__Merfolk__01 | 7 | Burn T1: no land, nothing -> Mountain, Swiftspear, attack | BETTER (item 8 is gone in this game, by perturbation only: the NC-K now sees one candidate). The later do-nothing turns (T2/T3 with Rift Bolt castable) are the winprob plateau, unchanged. |

Summary: 9 better, 2 worse-looking (one Silvergill held, one land-choice life tie, both owned elsewhere and
perturbed rather than caused), 1 questionable but pre-existing. Expected item-3 double block: the game no longer
offers it, because Merfolk now anticipates it (seq 48); the same mechanism produces the gang blocks in Stompy__Merfolk__01.

## LEAF_BURN re-run (combat1 binary + MTG_DUEL_LEAF_BURN=1 on both sides, `build/scratch/duel-combat/fix1_burn`)
Seven games. Five are compared with fix1 (same binary, BURN off); Merfolk__MBurn__00/01 are compared with the probe base
(int9), because they were not in fix1.
**Six of seven are byte-identical:** Stompy__MBurn__01, MBurn__Stompy__00/01 and MBurn__Merfolk__01 match fix1, and
Merfolk__MBurn__00/01 match base. So MULTIBLOCK does not move those two either.

| Game | Seq | Off -> BURN | Verdict |
|---|---|---|---|
| Stompy__MBurn__00 | 38 | Stompy at 6 life, Burn T3 (Chain Lightning + Skewer the Critics, so Monastery Swiftspear has two prowess triggers and is 3/4) attacks. Fix1: no block, Stompy to 3, then main-2 Lightning Bolt kills; **Burn wins r3**. BURN: Fyndhorn Elves chumps (`[duel-block] chosen=1 rule=0 tier=1 clock=3`, versus `chosen=0 clock=4` off). Stompy stays at 6; Burn holds Bolt and on T4 Bolt + Magma Jet leave Stompy at 1. Stompy T3 Llanowar + Natural Order, then T4 swings 35; **Stompy wins r4** | BETTER, and the expected item-2 block (the unit-test shape). At 3 life against a burn deck that still holds cards, a 3-damage burn spell is the most likely card in its hand. The BURN leaf prices that per card in hand; off, the leaf counts only on-board damage and reads 3 life as safe. The decision is non-clairvoyant: it uses Burn's hand SIZE and its deck's burn rate, not the Bolt itself. The Elf costs one mana source on a turn when Stompy already had the Natural Order mana (3 lands + Mystic + Llanowar). Burn's later play (holding Bolt at 6, then Bolt + Jet face for no win) is neutral: Bolt now or later reaches 1 either way. |

Summary: 1 changed game of 7, and it flips a loss into a win for the side whose leaf now prices burn. No changed decision
looks worse. This is qualitative support for the LEAF_BURN USER question; the numbers come from bigq job 42. The default
stays OFF (parent ruling: a valuation).

## Owed (not fixed here): block valuation trades a lord / mana engine for a 1-drop
Stompy__Merfolk__01 seq 21 (fix1 and base_ah, i.e. the int9 binary too): Merfolk T2 attacks with Tide Shaper (1/1, 2/2
under Mistbinder). Stompy is at 17 life with no pressure, and blocks with Elvish Archdruid (2/2 lord plus a mana engine,
`{T}: add {G} per Elf`, 3 mana). That trades its best ramp piece for a 1-drop:
`[duel-block] cands=2 chosen=1 rule=1 tier=2 clock=-10 plan=Elvish Archdruid (opp)>Tide Shaper`.
Present on int9 (base_ah makes the identical block), so this is not a duel-combat change. Mechanism to investigate: the
rule-1 / tier-2 block valuation counts material as P+T (race leaf `my_mat += pw + tg`), so a 2/2 lord and a 2/2 pumped
1-drop look equal. Neither the lord's static pump nor mana production is priced. Owner: block valuation / review loop.

## EE games on combat1 (`build/scratch/duel-combat/fix1_ee`)
CEN__EE__Stompy__00 and CEN__Stompy__EE__00, both games with Parallax Wave in play (66/67 mentions in the probe
traces): **byte-identical to base** (digests c95d5766080e96fa, d6052680ffa886e0). The multi-block / tapped / lazy-chump
leaf does not move them. A combat2 run of the same two isolates the Wave fix 59d586571 (below, once built).

## combat2 (59d586571) build + A/B refresh
`burst_combat2`: build=0 test=0, **5887/5887 test cases pass** (test_duel.cpp:829 "Wave exiles an unblockable lethal-ish
attacker" now passes). Binary `build/wt/duel-combat/Release/mtg`, copy `build/scratch/duel-combat/mtg.combat2`.
The A/B arms `build/scratch/bigq/combat_ab_{fix,burn}/mtg.kab` were replaced by the combat2 binary and BIN.txt was
rewritten. `dry_check.py`: **DRY CHECK OK (280 deal keys, 640 jobs)**. Jobs 40-43 are READY; they stay HELD by their
rc=HOLD .DONE files until the parent releases them.
**Wave fix on the re-run games:** none of the 17 re-run games (fix1 10, fix1_burn 7) has a Parallax Wave, so
59d586571 cannot change them. As a supplementary check, a combat2 run of CEN__EE__Stompy__00 / CEN__Stompy__EE__00 was
queued at 07:22Z (`build/scratch/duel-combat/c2_ee/`, marker `c2_ee/DONE`). At 11:00Z it was still waiting for lane
slots behind other sessions' multi-hour jobs. Compare it with `fix1_ee` (= base) using `dd.py first`. Bigq job 41
covers the Wave games at scale (the EE pairings x 10 deals, base vs combat2).
