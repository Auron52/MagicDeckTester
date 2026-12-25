# Free-turn gate per state: the kill-only identity on lock-trait turns (`MTG_FREE_TURN_PERSTATE`)

Branch `wip/pw-freeturn-perstate-20261225-claude` (from `3270c16ca`). Status: **implemented, syntax-checked, NOT built or
run** (the USER's inference-only phase, 2026-12-25). The CPU-phase steps are at the end.

## 1. Why

Planeswalkers ledger, "Search cost 5f" (`docs/design/analysis-Planeswalkers.md`, commit `3270c16ca`): over 10 games at
d5 b20, `[rollout-stats] slack0_turns off: extra-turn deck: n=4937 units=27,165,320 share=0.34`. A third of all search
units are spent on rollout turns that end exactly at the rollout's cutoff (slack 0), where the kill-only leaf identity
(`MTG_LEAF_KILL_ONLY`) would skip every non-killing candidate's next-turn rollout, but cannot arm.

The label says "extra-turn deck", but the extra-turn half is NOT what blocks it. Kill-only already handles extra turns per
candidate (`MTG_LEAF_KILL_ONLY_EXTRA`: a candidate that leaves `pending_extra_turns > 0` is scored, every other is
skipped). The diagnostic labels the bucket by `deck_has_extra_turn` first, and Ral Zarek's -7 sets that. The real blocker is
the free-turn term at the arming site:

```cpp
&& !(state.deck_has_free_turn && freeturn::FreeTurnMayFollow(state))
```

`FreeTurnMayFollow` is the reachable-lock certificate (`MTG_FREE_TURN_REACH`). It certifies only decks whose cards cannot
touch the opponent's hand (`deck_free_turn_hand_intact`), and Planeswalkers has four that can (Karn Liberated +4, Liliana
of the Veil +1, Nicol Bolas +1, Jace TMS -12). So the term is true at every node of every Planeswalkers game. The same
term also stands down on hand-intact trait decks whenever the opponent's hand holds no "sure land", which is common in
mid-game once its lands have been played.

## 2. Every consumer of the deck-level traits

There are three traits: `deck_has_free_turn` (the lock trait, `GoldFishRunner::DeckMayLockOpponent`),
`deck_free_turn_hand_intact` (the certificate's precondition, `DeckLockNeedsLandStrip`) and `deck_has_extra_turn`.

### 2a. Game-rule consumers (NOT search gates; unchanged by this work)

| site | what it does |
|---|---|
| `freeturn::RuleArmed` → `NoteOpponentTurnEnd` (GameEngine.cpp:440 executor, TurnSolver.cpp `SimulateEndAndStartNextTurn` rollout; lockstep) | the lock check itself: raises `pending_free_turn` |
| `ApplyOpeningHurdles`, `SpawnNeedsLand`, `NoteSireBeforeDiscard` (FreeTurns.h) | the hurdles, the spawn land requirement, the Sire veto |
| `OpponentDeck.h:460`, `SpellEffects.h:71193/71212` | the opponent's cleanup shed by kind |
| `SpellEffects.h:32780/32882` | the annihilator fairness veto |
| `BatchRunner.cpp:2680` | report column |
| `GoldFishRunner.cpp:1640-1660, 2859-2861` | the stamps (and scenario `rules` overrides) |
| `Dominance.h` | `deck_has_extra_turn` is a deck constant, never folded; `pending_extra_turns` / `extra_turns_taken` fold value-gated |

These define what the game IS (the USER's rule: *"if we do it right, there won't be any change to any of our existing
decks since none lock the board like this"*, FreeTurns.h). This work changes none of them.

### 2b. Search consumers: the turn-edge prunes (node-level; `freeturn::NextTurnMayShareRound` = `deck_has_extra_turn || (deck_has_free_turn && FreeTurnMayFollow)`)

| site (TurnSolver.cpp) | prune | premise it needs to be exact |
|---|---|---|
| `HorizonM2NoReachHere` (~9277) | horizon-turn m2 skipped (deck vouches grade-inert) | no turn of the horizon round after this one |
| `HorizonM1NoReachHere` (~9296) | horizon-turn m1 idle in rollouts | same |
| `EchoEdgeFoldHere` (~97931) | echo boundary not branched at a constant-leaf edge | the next turn is a constant leaf (round + 1) |
| `FslEdgeNoReachHere` (~134117) | full-line edge node's m2 not branched (deck vouches no post-combat kill) | every m2 plan hands to turn + 1 > cutoff |
| `WinlessCertificateActive` (~138155) | winless certificate at the horizon edge | no win inside this round after this turn |
| `LastPlyFoldHere` (~145182) | last-ply no-win fold under a constant leaf | the next turn is the constant leaf |
| go-off dominance (~146162, label search) | residual edge node concedes the no-win | same |
| edge-tail elision (~146798, label search) | the tail's end-of-turn simulation is elided | the tail is round + 1 |

Each one decides at a NODE (some of them mid-turn) and exists precisely to avoid paying for each plan's continuation. A
per-node predicate has to bound everything the REST of our turn could do, and a per-plan check would bring back the work
the prune removes. **Unchanged here; see §5.**

### 2c. Search consumers: the kill-only identity (per rollout turn, then per candidate)

| site | role | premise |
|---|---|---|
| arming, `SimulateToEndImpl` (~135530) | arms `t_ko_turn` on a slack-0 turn | (old) no extra turn: `!deck_has_extra_turn \|\| LeafKillOnlyExtraOn()`; no free turn: the term above |
| `KillOnlySkippable(copy)` (~134064) | per candidate: an extra turn pending → score it | extra turns granted inside our turn |
| `KillOnlyBoundaryEndsGame(copy, cl_only)` (~155499) at the three skip sites (main loop ~157957, breakpoint waves ~158294, group-wave tranches ~158390) | per candidate: the boundary ends the game this turn → score it | game ends credited to this turn |
| pass-0 break `if (ko && sub_depth > 0 && !ko_rolled) break;` | no deeper pass unless a candidate was scored | a skipped candidate's rollout reads no sub_depth |
| `first_pass = ko ? 0 : prep_first_pass` (~156125) | a kill-only solve starts at pass 0 (MTG_PREP_PLY can start the full solve deeper) | the deepest pass is the same; a kept candidate is scored from pass 0 |
| `KoM2NoReach` in `SolveSecondMainInSearch` (~9319) | ko turn's m2 returns the empty plan (deck vouches no post-combat kill) | m2 exists ONLY to find a this-turn kill |
| m2 / m1 plan memos (~160139, ~160358) | ko plans live in their own key namespace; a normal entry answers a ko query | the ko answer is a function of the state |
| `MTG_LEAF_KILL_ONLY_VERIFY` (`kov`) | forked full-solve reference at each arm, mismatch count | (the audit) |
| slack-0 diagnostic `_s0.r` | bucket label | (none; labels only) |

## 3. The per-state predicate

### 3a. What is per-state now: the kill-only skip, per CANDIDATE, by a round test

The identity rests on one premise: *a candidate that has not killed by the end of its turn hands the rollout to the next
round, past the cutoff.* The old gate assumed the premise per deck and stood the whole turn down whenever a free turn could
not be ruled out. Under `MTG_FREE_TURN_PERSTATE` (default ON) the premise is **checked per candidate**:

1. **Arming** (`SimulateToEndImpl`): the free-turn term becomes
   `!(deck_has_free_turn && FreeTurnMayFollow(state) && !PerStateKillOnlyHere(state))`, where
   `freeturn::PerStateKillOnlyHere(s) = RuleArmed(s) && FreeTurnMayFollow(s) && FreeTurnPerStateOn()`. In other words:
   wherever the old gate stood down, the per-candidate test takes over and the identity arms.
2. **Skip sites**: `KillOnlyBoundaryEndsGame` is replaced by `KillOnlyBoundaryKeepsRound(copy, cl_only)`:
   * off the per-state path (`!PerStateKillOnlyHere(copy)`), it IS `KillOnlyBoundaryEndsGame`, byte for byte;
   * on it, the candidate is **kept** (scored as the full solve scores it) if ANY branch of the host's boundary fan leaves
     `turn_number == t` after the crossing, and **skipped** only if every branch moved the counter. The fan is the one the
     site's own chooser walks: `BoundaryFan(after_turn, with_echo = !cl_only, ..., cl_only)`, i.e. `BoundaryChooseByRollout`'s
     fan at the main-loop and breakpoint-wave sites and `BoundaryChooseCrossingLandsByRollout`'s at the group-wave site. When
     the fan has no copies there is one unfanned crossing, `CrossKeepsRound`, which also uses `MTG_KO_CROSS_ROUND_STOP`'s
     early stop. On this path the crossing ignores `MTG_KO_BOUNDARY_SIM`, because it is the premise check and not an
     optional refinement.
3. **`KoM2NoReach`** additionally requires `!(deck_has_free_turn && FreeTurnMayFollow(state))` at its m2 node, which is
   the deck-level gate the arming site used to supply.

The predicate, stated plainly: **a candidate's next-turn rollout may be skipped on the cutoff turn iff, on every boundary
branch its host can take, the rollout's own crossing advances the round.** A free turn, an extra turn granted in the
boundary, a game end credited to this turn, and a crossing that stopped before deciding all leave `turn_number == t`, so
each of them keeps the candidate.

This is the most exact per-state test available. It does not reason about lands, hands, creatures, Ral's loyalty or
Doubling Season at all. It runs the opponent's coming turn and its lock check on the exact state, through the same code
the rollout will run. Where the host's fan has no copies it costs nothing new: the skip sites already performed one such
crossing per candidate (`MTG_KO_BOUNDARY_SIM`, default ON since 2026-11-26), and the per-state path replaces that crossing
rather than adding one. Where the fan is live, every branch is crossed, and each one stops right after a counter move
(`MTG_KO_CROSS_ROUND_STOP`, keyed on that branch's copy). Digits decided after the advance (tutor, Defense of the Heart,
dredge, our upkeep responses) are therefore never learned. Fixed-list digits known before any crossing (echo pins, the
miracle cast/decline) still multiply the walk, although each branch only runs the pre-advance part. **Trait decks with a
live fan:** CMC Burn (echo), Extra Turns (Temporal Mastery: miracle, live whenever it is in the library), Worldfire
(Mystical / Personal Tutor), Triple Triad (Enlightened / Worldly Tutor, Congregation at Dawn, plus the Triad response
axis). On those decks the probe costs more than the old single crossing, and the probe walk is not charged to the budget
(nor was `CrossEndsThisTurn`).

### 3b. What stays per-deck: the node-level turn-edge prunes (§2b)

No per-node predicate is implemented. Here is why, for the deck that motivated this work: a sound "no free turn can
follow THIS turn from THIS node" has to bound what the rest of our turn can strip, and on Planeswalkers that bound is
almost never small:

* **Mass strips reachable on the turn of the cast.** With Doubling Season out (four in the list), Liliana of the Veil
  enters at 6 loyalty, so -6 (separate piles: the opponent sacrifices about half its permanents, lands included) is
  available the turn she is cast. Ajani's -7 (all lands of the target player) needs 7, i.e. an Ajani already in play.
* **Draws reach new walkers.** Bolas +1, Jace 0, Sorin +1, Garruk -3, Teferi -3 and Narset -2 all put cards into hand
  mid-turn, and every walker drawn and cast adds one more activation. A sound bound therefore needs a mana bound for the
  turn, which is only sound for a deck with no mana engine beyond lands and dorks, and a draw bound.
* **Bolas lends every other walker's abilities** (one activation per walker per turn, but Bolas can be the one that
  uses Ral's -7 or Liliana's -6).
* **The extra-turn half has the same problem.** With Doubling Season, Ral enters at 8, so -7 is available on the turn he
  is cast. Ral in the library is reachable by the draws above.

Hence a K-bound certificate ("each head keeps >= K+1 lands-or-sure-lands and >= K+1 plain nonlands, K = the opponent cards
the rest of the turn can remove") would almost never certify a Planeswalkers node. The kill-only skip is where the
measured 34% sits, and it needs no node bound because its question is asked after the candidate's whole turn. The §2b
prunes mostly apply in label search, constant-leaf full-line search, or decks that vouch PostCombatCannotKill or
HorizonGrade (Beasts, Vampires, Buyback; none of them a trait deck). **Deferred**: build the K-bound only if a census
shows a §2b prune standing down on a trait deck for a large share of units.

## 4. Soundness

Notation: `t` = the candidate's round (`turn_number`) at the skip site, which equals the enclosing rollout's `cutoff_turn`.
`after_turn` = the skip site's `copy`: the candidate's state after main 1, combat and the searched main 2.

**L1 (the counter).** `GameState::AdvanceTurnCounter` increments `turn_number` unless a pending extra or free turn is
consumed. Nothing in `SimulateEndAndStartNextTurn` decreases it, and every return before the advance (a game end, a
deck-out, a failure) leaves it at `t`. So after any crossing, `turn_number == t` iff the counter did not move, and
`turn_number > t` iff the next turn our rollout plays is in round `t + 1`.

**L2 (identity of the crossing).** The test crosses a copy of the exact state the host is about to cross
(`BoundaryChooseByRollout(copy, ...)`, then `SimulateEndAndStartNextTurn(copy)`), with the same function, on the same
thread, under the same thread-local context (`t_rollout_narrow`, `g_bp_enum_depth`, human play, the provider). Over the
fan it uses the same `BoundaryFan` constructor arguments as the host's chooser, so it walks the same branches with the
same stamps. The crossing is deterministic: the coin tape, the opponent's library order and every pin live in
`GameState`. `MTG_KO_BOUNDARY_SIM` rests on this same property, and VERIFY measured 0 mismatches across the fleet (77,826
forks) after that fix. Consequence: for each branch the host can adopt, the round outcome the test observes is the round
outcome the host's crossing produces.

**L3 (the cutoff).** A rollout whose next turn is in round `t + 1 > cutoff_turn` cannot return a win `<= cutoff_turn`
(SimulateToEnd aborts after its cutoff; the original identity's argument).

**Theorem (skip sites): a skipped candidate cannot score inside the round.** If every branch moved the counter, every
continuation the full solve would score for this candidate starts in round `t + 1`, so its score is `> t` (L1, L2, L3). A
kept candidate is scored as the full solve scores it (from pass 0, see §2c). In the free turn the rollout's loop head
finds `turn_number == cutoff_turn` again and re-arms a fresh scope, keyed by `TurnSeq`, which counts free turns, so the
same rule applies one turn later. `ko_rolled` is set by a kept candidate, so the pass-0 break holds only when pass 0
scored none.

**Corollary (the leaf's answer): never later than the full solve's, and equal except in one benign case.** The kill-only
solve returns the first killer, else the best of the scored candidates. There are three cases:
* (a) some candidate scores `t`: both solves pick a `t`-scorer, and the answer is `t`;
* (b) the full solve's pick keeps the round: it is in the kill-only subset and is that subset's best, so the pick is
  identical;
* (c) the full solve's pick is a round-advancing no-win `Q`: its replay returns no-win. The kill-only pick `P` is a kept
  candidate whose scoring (at `sub_depth`) found no round win, but the enclosing rollout replays `P` into the free turn
  at its OWN depth (a free turn costs no ply), and that deeper turn can find a real round-`t` win. The kill-only answer
  is then EARLIER. (An m2 solve under a candidate behaves the same way, and so does a host whose chooser comes back
  incomplete: the full solve breaks the pass there, while the kill-only solve skips that candidate before its chooser
  and keeps scoring.)

So the change never makes a line unfindable and never reports a win that is not a real playout, but it is not a strict
identity. The `MTG_LEAF_KILL_ONLY_EXTRA` refinement has had the same property since it shipped; free turns on
Planeswalkers make case (c) more frequent. (Found by the adversarial review, 2026-12-25.) VERIFY now counts the direction
(`kill_only_LATER=` in the `[leaf-kill-only]` line, `KillOnlyTally::later`). **LATER must be 0.** EARLIER mismatches are
case (c) and are expected.

**KoM2NoReach.** On a turn armed through the per-state path, a post-combat plan can create the lock that keeps the round
(e.g. a main-2 Karn +4 that empties the hand). The fold's premise ("this m2 exists only to find a this-turn kill") is then
false, so it keeps the deck-level gate. On a turn armed the old way the added term is false, so this is byte-identical
with the flag off. (Pre-existing, not changed: the fold does not consult `deck_has_extra_turn`; none of the three
vouching decks has an extra-turn card.)

**Memos.** A ko-namespace plan is a deterministic function of the state and the process flags. The round test adds no
input that the full solve does not already read, because the full solve crosses the same state.

**Both worlds.** The executor never runs a kill-only scope (`ko = !enforce_budget && ...`: never at a decision root). The
lock check is the unchanged lockstep pair (`GameEngine::RunTurnFrom` / `SimulateEndAndStartNextTurn`). This change alters
no game rule in either world; it changes which rollout leaves are skipped, and only where the leaf's answer is provably
the same.

**Budget.** At an unlimited budget every leaf returns what the full solve returns or an earlier real win (case (c)), so
nothing is made unfindable. Under a
finite budget the skipped rollouts' units are re-spent: a play change, tested as one (held-out A/B). This is not an
unbudgeted-only change: it applies at every budget. The idle pass is untouched, because the candidate set is unchanged
and only rollouts are skipped.

**Scope / byte-identity.** For a deck without the lock trait, `PerStateKillOnlyHere` is false, so the arming term and the
skip test are the old ones: **byte-identical**. For a trait deck on a turn the certificate cleared, the same holds: the
old arming and the old skip test. Only turns the old gate stood down change, and there only by arming and skipping.

**Residuals (named, none unsound):**
* the fan path walks the host's fan (each branch stopped at the advance) for a trait deck with live boundary axes
  (CMC Burn, Extra Turns, Worldfire, Triple Triad; §3a). It is more exact than the old unfanned game-end crossing, and
  more costly, uncharged work on those decks;
* a crossing that stops before the advance (e.g. a Triad cleanup response needing a choice) keeps the candidate. That is
  conservative, and it matches what the full solve does there (its chooser breaks the pass);
* `MTG_KO_BOUNDARY_SIM=0` does not turn the per-state crossing off (it is the premise check);
* off the per-state path, an extra turn granted INSIDE the boundary is still invisible to the old test (pre-existing; no
  current card does it: Emrakul, Time Warp, Wanderwine Prophets and Ral all grant inside the turn).

## 5. Decks it affects

Scanned from `decks/*/<Deck>.cod|txt` against `cards.json` (2026-12-25):

| deck | lock trait from | extra-turn source | hand-touching (certificate never applies) |
|---|---|---|---|
| Planeswalkers | Ajani -7, Karn +4/-3, Liliana +1/-6, Jace -12, Bolas +1 | Ral -7 | yes (Karn, Liliana, Jace, Bolas) |
| Shadowborn Apostle | Sire of Insanity | - | yes (Sire) |
| Worldfire | Worldfire | - | yes |
| Storage Lands | Emrakul (main), Worldfire (side) | Emrakul | if the side is wishable |
| Unpredictable Cyclone | Emrakul, Ulamog Infinite Gyre | Emrakul | no |
| Keep Mana | Emrakul, Kozilek | Emrakul | no |
| Triple Triad | Emrakul, Kozilek | Emrakul | no |
| Blood Sun | Emrakul | Emrakul, Time Warp | no |
| CMC Burn | Emrakul | Emrakul | no |
| Extra Turns | Emrakul | Emrakul + 6 extra-turn spells | no |
| Landfall Elementals | Fulminator Mage | - | no |
| Sea Creatures | Kiora Bests the Sea God | - | no |
| Prevent Damage | Acidic Slime (wishable side) | - | no |

Not affected (byte-identical): every other deck; Coin Flip (Stitch in Time) and Merfolk Turns (Wanderwine Prophets) are
extra-turn decks WITHOUT the lock trait; Vampires (Worldfire only in a wishless sideboard). **Curses** (Jokulhaups,
Wildfire) is being built in another tree. When those cards land in `cards.json` with a trait parameter it joins the
trait, and this gate covers it with no further work. Expected movement: largest on the hand-touching decks, where the old
gate stood down at every node (Planeswalkers 34% of units; Shadowborn and Worldfire unmeasured). On the hand-intact decks
it shows up on turns where the opponent held no sure land.

## 6. Measurement plan (the CPU phase; in order)

1. **Rebuild** after `build/scratch/claude-planeswalkers/stage4.done` exists: `./build.sh release -- --target mtg-test`
   (plus `./build.sh` for `mtg`). Use `MTG_PGO=0` on both arms of anything timed.
2. **Unit tests**: `test_freeturn_perstate.cpp` (new), then `test_leaf_kill_only.cpp`, `test_free_turns.cpp` and the
   Planeswalkers TUs, then the full `mtg-test` once (the known base failures are Moltensteel Firebreathing and Leaf game
   over).
3. **Soundness audit (VERIFY)**: `MTG_LEAF_KILL_ONLY_VERIFY=1`, budget 0 (and d5 b20) over ~20 games per affected deck,
   in ONE pooled batch: `kill_only_LATER` must be 0. Earlier mismatches are §4 case (c): count them per deck, and inspect
   a few to confirm they are a replayed free turn finding a real win. Also run `MTG_FREE_TURN_REACH_AUDIT=1` (UNSOUND must stay 0; it is
   untouched, but cheap to keep honest).
4. **Census**: `MTG_ROLLOUT_STATS=1` on the Planeswalkers 10-game set from 5f (seed 2512250+gi, d5 b20, max_turns 8):
   the `slack0_turns off: extra-turn deck` share should fall from 0.34 toward 0, and the total units should drop.
5. **Held-out A/B per affected deck**, ONE pooled `--batch` with per-job arms innermost (`MTG_FREE_TURN_PERSTATE` = 1 vs
   0, the heurarm slot), in the box lane (≤ 2 slots) while a big process holds the box, else full cores. Sample: each
   deck's overnight held-out seeds, sized to the effect, at the deck's play settings, Standard and 2HG.
6. **Recovery**: every game slower under ON is re-run at `--depth 8 --budget-ms 0` (the standing bar). The change is not a
   strict identity (§4 case (c) can steer a root differently even at an unlimited budget), so an unrecovered game is
   investigated for its mechanism: a LATER leaf would be a soundness bug, while case (c) steering is reported to the USER
   with the game.
7. **Bar**: every deck's aggregate net <= 0 vs OFF on the held-out sample (*"+1 is not neutral. 0 is neutral."*). Then
   smoke/regression GT accept through the normal flow, scoped to the decks that move
   (`scripts/landing_scope.py`).

## 7. USER rulings this work operates under (verbatim)

* *"Only heuristics in the provider are allowed to interfere with the search and there just to prune options."*
* *"I do indeed want to collapse unnecessary search as much as possible even if it causes us to search further. Wasted
  work is wasted work regardless of the situation."* (a sound collapse is default ON)
* *"A budget may re-price work, it may not make a line unfindable."*
* Free turns, USER 2026-11-22: *"if we do it right, there won't be any change to any of our existing decks since none
  lock the board like this"*.
