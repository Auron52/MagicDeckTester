# duel-prunes: sound folds for 1v1 search, and the budget-bind record (2026-12-31)

Branch `wip/duel-prunes`, based on `origin/wip/ctl-int13i` (240fc0995b). Every fold here is an identity of what the search
reads (sound), DEFAULT ON, with an `EnvOn("MTG_X", true)` escape lever (`=0` is the identity check's control arm).

USER rulings this work answers (verbatim, 2026-12-31): "The duel running needs to be fast enough for a Human to play
against at minimum. That means it cannot take several hours to play 1 game." / "It does need to maintain determinism." /
"Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree that we don't want
it taking longer than a minute to make its plays." / "I strongly suspect we'll need prunes rather than just budget
limitations. [...] If we do set a budget it should be relatively permissive to ensure we only sacrifice on quality in
cases that are really difficult. (and maybe flag those as potential cases to prune) I don't think cutting the forecast
games or turns is a particularly good idea because it misses too much."

| item | lever (default ON) | what it removes | sound because |
|---|---|---|---|
| 1 | `MTG_DUEL_FC_ADD_TRUNC` | the unread rounds of an addition counterfactual game whose addition entered at round a >= 2 | that set is built and read only at crossing k = a, and only rounds k and k - 1 are read |
| 2 | `MTG_DUEL_WAVE_TWIN_FOLD` | Parallax Wave exile subsets that only swap interchangeable attackers | the block enumerator's own attacker fold; the kept subset is the one the full loop keeps on a tie |
| 3 | `MTG_DUEL_BLOCK_ONE_FOLD` | scoring a block search's only declaration (no legal block: unblockable attackers) | the loop can only pick index 0 |
| 4 | - | (not built) | see section 4 |
| 5 | `MTG_DUEL_BIND_LOG` (log only) | nothing: a `[budget-bind]` stderr record per bound duel decision | prints only |

## Commits

| commit | item |
|---|---|
| 3d1cc099ae | 5: `[budget-bind]` record + `scripts/budget_bind.py`; CF trace fields; `duel/DuelPruneStats.h` counters |
| e17fd24a0a | 3: one-declaration block fold |
| 6e0bd3855e | 1: addition-set games play only to their read round |
| 248971a5d7 | 2: interchangeable-attacker fold of the Wave exile search |

Unit tests: `test/unit/test_duel_prunes.cpp` (one case per item). Build note: the record's thread-locals live in the new
`src/ai/BudgetBindLog.h`, and `ctrlblock::AttackerClasses` is declared in `duel/DuelChannel.cpp`, not `Blocking.h`, so
that no widely included header changes on this branch (move the declaration into `Blocking.h` when integrating).

## 1. The addition counterfactual (`MTG_DUEL_FC_ADD_CF`): what the forecast reads, and the one sound fold found

**What a line reads of an addition game.** `RemovalCounterfactual` (`src/duel/DuelLandForecast.cpp`) has one caller, the
lookahead hook in `src/duel/DuelChannel.cpp` (~4648). The hook reads exactly `(*src)[k - 1]` (the forecast round of
the crossing) and `(*src)[k - 2]` (the previous round's end board), with k = the line's turn - the forecast's base turn
+ 1 (the FCOST S1 comment says the same). An addition is keyed `{num, 8, at << 24 | FcAddKey(projection)}`, where `at`
= k when the permanent entered in the turn just played, else 1.

**The fold (`MTG_DUEL_FC_ADD_TRUNC`, item 1).** A set holding an addition with at = a >= 2 can only be built at crossing
k = a. At any other crossing that permanent gets at = 1 (or a different k), so the key differs. So rounds a + 1 ..
horizon of that game are never read. The game is causal: `PlayForecast`'s loop bound is its only use of `turns`, and
round r is played from the state rounds 1 .. r - 1 left. So the maker plays a rounds (`DuelRunner.cpp` FillForecast's
`make_u`) and returns the read rounds byte for byte. What differs: the entry's units (read only by the default-off
charges `MTG_FCAST_CF_CHARGE`, `MTG_DUEL_FC_ADD_CF_CHARGE` and `_AFFORD`, which then pay for the game actually played),
the lazy CPU booked, and the `[duel-cf]` / `[fc-trace]` diagnostics. The unit test checks the premise directly: a
2-round forecast equals the first 2 rounds of the 3-round one.

**Why nothing larger is sound.** The blind fold (`MTG_DUEL_FC_ADD_BLIND`, addcf-bound) already drops additions that a
forecast side provably cannot see. It covers Midrange Burn and Merfolk Turns. Every other small-set list holds a
reader: EE (Force of Vigor, Oblivion Ring, Calming Verse, Opalescence), Stompy (Terastodon, reachable through 4
Natural Order, 4 Worldly Tutor, 4 Turntimber Symbiosis and 2 Call of the Wild), and Cyclone (Ulamog, Emrakul, Toxic
Deluge). A per-world version of the premise ("no reader reachable in this world's determinised hand and library within
the forecast plus search horizon") almost never holds for Stompy: with 16 cards that can reach Terastodon or fetch it,
a 7-card hand plus ~9 draws misses all of them about 7% of the time. The measured repeats (below) are games where the
forecast side could see the addition and simply did not act on it. No static premise proves that, so those games stay.

PLACEHOLDER-ITEM1-DATA

## 2. Interchangeable creatures in combat (item 2)

**What already exists.** Block declarations are folded by `SameCombatFacts` (`src/ai/Blocking.cpp`: interchangeable
blockers by count per attacker, interchangeable attackers by sorted blocker vectors). The attack-hold fan
(`TurnSolver.cpp`, `MTG_DUEL_ATTACK_HOLD`) folds attackers by count. The duel attack itself is the standing exemption
(every would-attack creature attacks), with the hold fan as the only branching.

**The gap, now folded.** `SearchWaveBlocks` (`src/duel/DuelChannel.cpp`), EE's Parallax Wave response, enumerated
every subset of targetable attackers, and ran a full `SearchBlocks` for each. Against Stompy's three Elvish Mystic or
Hornet Queen's insects, that scored C(n, k) permuted duplicates. Now it scores only the canonical subset of each multiset
over `ctrlblock::AttackerClasses` (exactly `BuildFolds`' attacker classes). **Sound:** exiling either of two
interchangeable attackers leaves the same attack, the same blocks to search and the same Wave return (up to which of
two identical objects remains). The canonical subset is the lexicographically earliest duplicate, and the unfolded loop
keeps the earliest subset on a tie (strict `<`), so the choice is the same whenever duplicates score alike. Every
multiset is still scored, and an unlimited budget still reaches each one. Under a finite budget the staged pool
(`kWaveSubsetStagePool`) now fills with distinct subsets. That is an admission change, and it applies only where that
pool binds.

**Not built: cross-name functional twins** (Llanowar Elves = Fyndhorn Elves = Elvish Mystic: identical `cards.json`
definitions, and none of the three names appears in `src/`). `SameCombatFacts` requires the same name. Dropping that
requirement is not an identity of the current engine. The Stompy profile's `card_scores` give the three different
values (Mystic [0.117, 0.269], Llanowar [0.234, -0.054], Fyndhorn [0.185, -0.013]), which the mulligan hand score
reads, and a different name is a different hash key everywhere. See USER question Q2.

## 3. One legal declaration (item 3)

`SearchBlocks` scored every candidate, including a lone "no block" when no legal block exists: islandwalk into
Islands, flyers into a ground team, or no untapped creature. Each probe is a GameState copy, a combat resolution and a
`DefenderLeaf`, at ~107 us per scored declaration on Merfolk boards (cost ledger). With one candidate the loop can only
choose index 0. The probe writes nothing outside its copy (the reveal log is paused, `ForcePlan` is cleared,
`DefenderLeaf` only reads) and charges no budget. So it is skipped when no caller reads the score (`score_out`) or the
info line. The stats are the loop's (cands 1, chosen 0), so `cfg.cands` and every count downstream are unchanged.

## 4. Hoof-lethal alpha (item 4): already the behaviour, and the stronger form is not provable

The duel attack is the standing exemption: every would-attack creature attacks. The only attack branching is the
attack-hold fan, and it already skips any plan with `wins_this_turn` (`TurnSolver.cpp`: `if (p.wins_this_turn ||
HasCombatPins(...)) continue;`). So once a kill is verified, "attack with all" is already the only line searched. That
verification is the plan's trial apply, against the defender's RULE blocks (`ctrl_block = Rule` on duel sides), not
against every legal block. Making the skip conditional on "lethal through every legal block, and no instant-speed
answer in the opponent's possible hand" cannot be proved non-clairvoyantly for the small set. EE keeps Parallax Wave
on board and holds Force of Vigor. Burn holds Lightning Bolt and Searing Blaze, which can kill an attacker. Merfolk
holds flash and Vial creatures. Cyclone holds Remand only, but Remand does not stop an attack. So nothing new was
built. The existing skip is the pre-existing heuristic, and it is not part of this work.

## 5. The budget-bind record (item 5)

One line per bound duel decision root (`TurnSolver.cpp` `BindLogScope`, beside the two decision roots'
`DecisionBudgetScope`, same predicate, duel sides only):
`[budget-bind] job=<job> side=<A|B> fc=<0 own search|1 inside a forecast game> root=<la|fs> turn= active= life=a/b
used= limit= binds=<budget tests that bound> exh=<unit budget spent> ovr=<overrun ceiling reached> wx= px=<work /
priced ceiling tripped> pool=<block-search pools cut>`. Log only. `MTG_DUEL_BIND_LOG=0` silences it.
`python3 scripts/budget_bind.py <batch.err> [--own] [--top N]` tabulates by job, side and turn.

PLACEHOLDER-ITEM5-DATA

## Identity and CPU (3 repros, cut early; on = defaults, off = `MTG_DUEL_FC_ADD_TRUNC=0 MTG_DUEL_BLOCK_ONE_FOLD=0
MTG_DUEL_WAVE_TWIN_FOLD=0`; same binary, 1 thread each, one lane slot each)

PLACEHOLDER-IDENTITY

## USER questions

PLACEHOLDER-QUESTIONS
