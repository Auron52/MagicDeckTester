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

**Measured (identity runs below, on arm vs off arm).** 216 addition games were played in the 3 repros: by max `at`,
at = 1: 35 games / 1,455,466 units, at = 2: 33 / 1,336,273, at = 3: 148 / 9,312,345 (horizon 3, so at = 3 is never
truncated). The fold cut the 33 at = 2 games from 3 rounds to 2 (`add_trunc_rounds=33`), 1,336,273 -> 1,069,389 units:
-266,884 units, 2.2% of all addition-game units (12,104,084 -> 11,837,200). The removed rounds were not cheap per
decision: 7 bound forecast decisions (`[budget-bind] fc=1`, turn 3/4, e.g. `used=91958 limit=18000 binds=185`) exist only
in the off arm, i.e. in rounds nothing reads. The own-search records (`fc=0`, 91 lines) are byte-identical across arms.
The output signatures (`sig=`) of the truncated games differ (fewer rounds hashed), as expected; every read result is
unchanged (identity section).

**The repeats, re-measured.** `ana_cf.py` mis-parsed these runs (`adds=(\S*)` stops at the space in "Sterling Grove
(opp)", so it saw only 12 games); with a corrected parse of the off arm, 167 of 216 addition games (9.78M of 12.10M units,
81%) return an output signature equal to an earlier addition game of the same forecast object (`fc=` pointer). That is an
UPPER BOUND: `fc=` is an address, which can be reused after a forecast is freed. It is the size of the prize Q1 (and any
later "forecast side cannot react" premise) is after, and no static premise proves it today (above).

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

**Measured.** The on arm (defaults) printed 325 records: 91 own-search (`fc=0`), 234 inside forecast games (`fc=1`).
Own search, by job/side/turn (`budget_bind.py on/batch.err --own`): Cyclone-EE side A turn 1: 28 records, 2,248 binds,
all exhausted (`exh`); EE-Stompy side A turn 1: 3 records, 1,927 binds, 1,953 block pools cut; side B turn 1: 5 records,
951 binds; Stompy-Merfolk: 55 records, 0 binds, all from block-search pools cut (A turn 1 2,506, A turn 2 7,629, B turn
1 19,701 pools). So in these repros the binding is (a) the unit budget on the first turns of EE/Cyclone decisions and
(b) the block search's staged admission on Stompy-Merfolk, never the overrun or work ceilings. Top records: EE side A
turn 1 `used=134116 limit=90000 binds=1247 exh=1` and `used=112084 ... binds=680`; Stompy-Merfolk side B turn 1
`used=65613 limit=90000 binds=0 pool=13802` (the pool binds while the unit budget does not).

## Identity and CPU (3 repros, cut early; on = defaults, off = `MTG_DUEL_FC_ADD_TRUNC=0 MTG_DUEL_BLOCK_ONE_FOLD=0
MTG_DUEL_WAVE_TWIN_FOLD=0`; same binary, 1 thread each, one lane slot each)

Binary `mtg.dp1` (wip/duel-prunes 96966a4b32 src), manifest `ident.json` (S10__Cyclone__EE__00 cut after round 1,
S10__EE__Stompy__01 round 1, S10__Stompy__Merfolk__00 round 2; K = 8, 20 ms, 100 ms turn budget). Scratch:
`build/scratch/duel-prunes/{on,off,bindoff}/`.

| job | on digest | off digest | trace files (6 per game) | on CPU s | off CPU s |
|---|---|---|---|---|---|
| S10__Cyclone__EE__00 | cc7b9692144f2c32 | cc7b9692144f2c32 | identical; `_duel.json` differs only in `cpu_ms=` | 1712.3 | 1552.4 |
| S10__EE__Stompy__01 | 6fbbe99a10d2de39 | 6fbbe99a10d2de39 | identical; `_duel.json` differs only in `cpu_ms=` | 334.0 | 384.7 |
| S10__Stompy__Merfolk__00 | be5a9992fc7d5edc | be5a9992fc7d5edc | identical; `_duel.json` differs only in `cpu_ms=` | 359.0 | 364.2 |

The `.wins` logs and every per-side game trace (`_A/_B .json/.txt`, the game `.json`) are byte-identical; the only
difference in `_duel.json` is the `cpu_ms=` field of the `[duel-dev]` lines (7 lines). The folds fired: on-arm
`[duel-prune-stats] block_one=360034 wave_twin=3347 add_trunc_rounds=33` (all 3347 Wave-twin skips are in EE-Stompy).
stderr differs only in timings, the forecast object addresses, the truncated games' `units=`/`sig=` and the 7 bound
forecast decisions of the unread rounds (section 1).

**Bind log (print-only check):** a third arm, S10__EE__Stompy__01 with `MTG_DUEL_BIND_LOG=0` (folds at their defaults):
digest 6fbbe99a10d2de39, every trace file identical to the on arm (`_duel.json` equal modulo `cpu_ms=`), 0
`[budget-bind]` lines. The code agrees: `BindLogScope` reads only (`ExhaustedQuiet`, `Used`, `Limit`,
`decisionwork::Exceeded`, `PricedExceededQuiet` are const / pure reads) and the `bindlog::` thread-locals are written
only for the record.

**Verdict: all three folds are byte-identical on every game, so all stay DEFAULT ON** (sound identity folds); the bind
log is print-only and stays on. CPU: the arms ran concurrently in the lane beside other lane jobs, so the per-job CPU is
noise-dominated (+10% / -13% / -1%); the reliable measure is the work removed (section 1 units; 360,034 block probes;
3,347 Wave subsets).

Caveats, stated rather than hidden:
- `MTG_DUEL_WAVE_TWIN_FOLD` is an identity of the CHOICE at an unlimited budget by construction. At a finite budget the
  staged pool (`kWaveSubsetStagePool`) admits distinct subsets in place of duplicates, so where that pool binds it can
  admit a subset the unfolded code never scored (never fewer distinct multisets). That is a re-price of the pool, not a
  loss; it did not occur in a way that moved any of these 3 games.
- `MTG_DUEL_FC_ADD_TRUNC` changes an addition entry's `units`. Today nothing reads them in play (the charges
  `MTG_FCAST_CF_CHARGE` / `MTG_DUEL_FC_ADD_CF_CHARGE` are default OFF; `_AFFORD` reads the forecast's own `base_units`).
  If either charge is ever turned on, the truncated games pay for the 2 rounds actually played, which is the correct
  price, but it is then a play change under that charge.
- Not about play: commits 3d1cc099ae and e17fd24a0a do not compile on their own (item 5's split carried
  `play_turns`, defined in item 1, 6e0bd3855e); the tip compiles. Squash or reorder when integrating if bisectability
  matters.

**Unit tests:** 139/140 at first (`test_s8fix_wave.cpp:207 CHECK(u.subsets == 63)` got 47: the unlimited Wave search now
scores one subset per multiset; the two Fyndhorn Elves are interchangeable, 3 * 2^4 - 1 = 47). Fixed the expectation
(47 under the default fold, 63 with `=0`); re-run 140/140 passed (12-file duel filter).

## USER questions

None of the three folds needs a USER decision: each is byte-identical and defaults ON by the standing sound-fold rule.
Carried open questions (data in this record and the handoff):

- **Q1. Snapshot resume for addition sets with at >= 2 (`MTG_DUEL_CTR_RESUME`).** In these runs 148 of 216 addition games
  (9.31M of 12.10M units, 77%) are at = 3 sets; their rounds 1..2 replay the forecast's main game exactly (the addition
  enters at round 3). Resuming them from the main game's round-2 snapshot would remove ~2/3 of their rounds. It is an
  identity only under CTR_RESUME's per-turn cache scope, which is itself a play change, DEFAULT OFF and the USER's call.
  Default taken: not built; extending it is proposed for when CTR_RESUME is ruled on.
- **Q2. Functional twins with different names** (Llanowar Elves / Fyndhorn Elves / Elvish Mystic: identical card data).
  Folding them in the Wave search, the block fold or a land/creature fold would remove more duplicates, but it is not an
  identity today: the Stompy profile's `card_scores` differ (Mystic [0.117, 0.269], Llanowar [0.234, -0.054], Fyndhorn
  [0.185, -0.013]) and names key hashes everywhere. Fold them only if you agree to unify their `card_scores` (a play
  change, then measured); default taken: not folded.
- **Information, not a question:** up to 81% of addition-game units (167 of 216 games) return an output identical to an
  earlier addition game of the same forecast (upper bound; see section 1). That is where the remaining addition cost
  sits; no static premise proves those games redundant, so a prune there would be lossy and would come to you with an
  A/B first.
