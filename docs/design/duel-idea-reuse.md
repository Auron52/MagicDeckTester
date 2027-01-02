# Duel idea: lossless reuse across forecasts and counterfactual games (idea agent "reuse", 2027-01-02)

Branch `wip/idea-reuse` (base `wip/ctl-int13ke` 9e201dfc89), worktree `.claude/worktrees/idea-reuse`. Inference only: no build,
no game run. Code is syntax-checked through the small-job lane (section 6). The parent's integration build runs the unit tests.

USER rulings this rests on (verbatim, 2027-01-02):
* "We can enable any reuse that is truly lossless and not redoing playouts we have already done is one of those."
* On MTG_DUEL_FC_R_CARRY / MTG_FIT_CAL_ZERO / MTG_FIT_CAL_REUSE: "If these give us the same decisions with less time then sure."
* "I would rather not cut the counterfactuals in any significant manner." (CF_ALLOW stays OFF; nothing here plays fewer or
  shorter forecast games: every set still gets the answer its own game would give.)

Already done or in flight, NOT repeated here: MTG_FCAST_LAZY, MTG_DUEL_FC_ADD_TRUNC, MTG_DUEL_CF_ZONE_FOLD, MTG_DUEL_CF_PREFETCH,
MTG_DUEL_FC_ADD_RESUME + MTG_DUEL_FC_CARRY_LEARNED (int13kd), MTG_DUEL_FC_R_CARRY (wip/s12fix-fitr), MTG_FIT_CAL_ZERO /
MTG_FIT_CAL_REUSE (wip/s12fix-calzero), the full-identity FcSnap resume (wip/s12fix-fullresume c1598cc9ce: the snapshot carries
the whole per-game state; MTG_DUEL_CTR_RESUME default ON with it), and the read-set memo, which duel-cfcost section 2 showed
cannot be sound in this engine (whole-state TT hashing, index shifts, budgeted search) -- so the only sound reuse of a set game
is a set whose INPUTS equal another's.

## 1. Where the CPU is now (set 11, int13j, 235 finished games, 396 CPU-h; `build/scratch/idea-reuse/la.py`)

Split of each side's CPU from `[duel-turn]` / `[duel-dev]` (own search = cpu - dev; main forecast = `[duel-dev] cpu_ms`;
counterfactual = dev - main; windows = the other side's `opp_cpu_ms`):

| payer | own | main fc | cf | windows | share of set 11 |
|---|---|---|---|---|---|
| EE | 29.3 h | 4.2 h | **170.1 h** | 0.5 h | 51.5% |
| Cyclone | 49.9 h | 1.7 h | 24.1 h | 4.7 h | 20.3% |
| Merfolk | 19.6 h | 3.3 h | 19.4 h | 6.9 h | 12.4% |
| Stompy | 8.8 h | 12.8 h | 18.9 h | 5.5 h | 11.6% |
| MBurn | 6.3 h | 3.4 h | 5.3 h | 1.4 h | 4.1% |

Counterfactual games are **60% of set 11** (238 of 396 CPU-h; set 9 was 24%). By payer -> subject: **EE -> Cyclone 117.4 h (30%
of the whole set)**, EE -> Stompy 31.9 h, Cyclone -> EE 19.4 h, EE -> Merfolk 16.8 h, Merfolk -> EE 10.5 h, Stompy -> Cyclone 9.8 h.
That is FIX-QUEUE #26: Enchanted Evening adds an enchantment in nearly every line, and each addition set replays Cyclone's
expensive forecast game (FIT calibration, 150-220K units a game).

What the in-flight work removes from it: with the full resume, an addition entering at round a >= 2 replays only rounds a..3
(ADD_RESUME) and a set with max entry round a < 3 plays only a rounds (ADD_TRUNC). In the EE-vs-Cyclone trace with first-read
rounds (`duel-memspike/r2`, EE round 2: 453 set games, 65 M units; `build/scratch/idea-reuse/cfk.py`): 323 sets are first read at
crossing 3 (300 of them with an addition entering at round 3), 106 at crossing 2 (all entering at round 2), 24 at crossing 1. So
after the resume almost every set costs ONE round, and what remains is the number of distinct sets. Reuse from here on means
fewer distinct games for equal inputs, which is what R1 does.

## 2. The ideas, ranked by value for the current 5 decks

| # | idea | class | expected effect | status |
|---|---|---|---|---|
| **R1** | **Copy fold**: addition sets equal up to a renaming of interchangeable copies of our cards share one game | symmetry fold; default OFF + verify (not provably byte-identical, section 3.4) | **12-13% of EE's set-game units vs Cyclone** (3 traces), ~1% vs Stompy; set 11 scale ~15-20 CPU-h before the resume | **CODE** (`MTG_DUEL_CF_COPY_FOLD`, `_VERIFY`, unit tests) |
| R2 | Block-search memo in the lookahead's notional combat, exact-equality key, with the P1 price replayed on a hit | identity (complete key by defaulted `operator==`) + verify | unknown hit rate; the block search is up to ~80% of Merfolk's own search (ledger 2d); set 11 scored 2.2 G declarations (Merfolk 1.03 G, 15.7 per call) | design; **census CODE** (`MTG_DUEL_BLOCK_MEMO_CENSUS`, log only) |
| R3 | Lazy rounds: a set game plays only the rounds read so far and extends from its own full-resume snapshot when a deeper crossing reads it | identity (rests on the full-resume proof) | small for EE-Cyclone (only sets with max entry round <= 1 play 3 rounds: 47 of 453 in the trace; saves their unread round 3) | design (section 5) |
| R4 | Hold-back memo (ledger P8) on the same key family as R2 | identity | >= 1.6% of EE's early samples, more on wide boards | design, fold into R2's key |
| - | Cross-world transpositions of forecast games | - | ~0: every world deals its own hidden hand and library; two worlds give equal inputs only when hand, draws AND the whole library order agree (the forecast side's searches read deep into the library) | rejected (section 5) |
| - | Set games whose prefix equals the main forecast | - | covered: removals and hand edits apply at round 1 (no common prefix); additions at a >= 2 are resumed (ADD_RESUME) and truncated (ADD_TRUNC) | nothing left |
| - | Renaming of the forecast side's OWN interchangeable permanents (two untapped Forests removed) | lossy-class | not measured | rejected as a reuse: removing a different twin leaves the survivors at other battlefield indices, so it is not a pure renaming (cfcost reason 3) |

## 3. R1: the copy fold (CODE)

### 3.1 The waste

`RemovalCounterfactual` keys an addition by our card's NUMBER (`ForecastRemoval{num, 8, at << 24 | FcAddKey}`). Lines that add
different physical copies of the same card in the same state read two keys and play two forecast games whose inputs differ only
in that number. It is structural for Enchanted Evening: its draw engines (Enchantress's Presence, Sterling Grove's tutor) make
different lines draw, and so cast, different copies. Measured in every trace that carries the forecast object (`fc=`) with the
set key (`build/scratch/idea-reuse/ren.py`, `ren2.py`, `ren3.py`):

| trace | vote | set games | extra games that equal another up to renaming | their units |
|---|---|---|---|---|
| s12fix-cf r1 (S10r__Cyclone__EE__00, EE r1) | EE vs Cyclone | 83 | 10 | 1.4 M of 10.6 M (12.9%) |
| s12fix-cf r1s | EE vs Cyclone | 81 | 10 | 1.7 M of 13.4 M (12.6%) |
| duel-prunes off | EE vs Cyclone | 216 | 17 | 1.5 M of 12.1 M (12.2%) |
| duel-cfcost pf_on (EE T1 + the 788-game EE T2) | EE vs Stompy | 943 | 13 | 0.1 M of 8.6 M (1.0%) |

In all 24 pairs where the trace has the output signature, the renamed game's output equals the other's **up to the renaming**, with
**equal units** (example: Enchantress's Presence #11, #8 and #10 entering at round 3 -> one signature, 37,699 units each; the one
signature mismatch was a pair whose forecast hit the added card itself, #9 vs #11, same units -- identical after renaming).

### 3.2 The mechanism (`MTG_DUEL_CF_COPY_FOLD`, DuelChannel.h / DuelLandForecast.cpp)

* `CfCopyCanonicalize`: before the set is keyed, the additions of each card name are renumbered to a CANONICAL choice of copies.
  Sorted by (entry round, projection key, number), they take that name's lowest copy numbers (`CfCopyPool`: every nontoken card
  of ours with that name in the line's state, all zones) that the forecast's frozen state does not hold
  (`ForecastRemovalAlt::ours_present`, recorded by MakeForecast from every zone of the frozen state). So a canonical number never
  collides with a card the forecast game holds, and renamed sets share one key, one cache entry and one game. A group the fold
  cannot pool (a copy effect, a token, a copy the frozen state already holds) is left as it is.
* The read: a renamed set gets the canonical game's output with our numbers renamed back (`CfRemapTurns`: every hit's number,
  and the forecast side's permanents' links -- aura_attached_to, equipped_to, islandize_target -- that name a canonical number),
  made once per (game, renaming) and kept with the entry (`Entry::renamed`). Its `CfRead` id is that renamed copy, so R1 /
  ADD_CF_CHARGE charge once per decision and LINE set, as with the lever off.
* Consistency with the other reuse: the canonical numbering of a child set restricted to its earlier rounds IS its parent's
  canonical numbering (the assignment goes in round order), so the ADD_RESUME registry finds the parent a line read (unit test).
  The prefetch twin posts the canonical set (so the real read's `Claim` matches it) and reads nothing of a renamed set (a
  twin's reads are discarded). The admissions that drop additions (AFFORD, ADD_CF_AFFORD, CF_ALLOW; all OFF) clear the renaming.
* `[cf-copyfold] reads= renamed= verified= same= same_out= verify=` at exit (printed when any read was renamed).

### 3.3 Verify mode (`MTG_DUEL_CF_COPY_FOLD_VERIFY`, diagnostic)

Each new renamed read ALSO plays the line's own set game (the maker, a pure function of `removed`), compares it with the renamed
canonical output (`CfOutputSig`, every field the lookahead reads, plus units) and KEEPS THE LINE'S OWN GAME, so a verify run
makes the decisions of the lever-off run. One line per comparison: `[cf-copyfold] verify same= same_out= units=canon/own ren=c>l,`.

### 3.4 Soundness class: why default OFF

The canonical game is a game a line could have read, and the two games' states differ only in the number of our added
projection. But the forecast side's engine is not number-blind: `BuildSimKeyBase` folds every permanent's card number on a board
with an attachment (Enchanted Evening always has land Auras) or a fade source, identity hints key on numbers, and the TT's slot
placement follows the keys. Under a finite budget that can, in principle, move the forecast side's choice. So it is a symmetry
fold whose identity is measured, not proven: default OFF, and by the USER's ruling on the FIT levers ("If these give us the same
decisions with less time then sure") it goes ON when the verify mode shows `same == verified` on the repros.

### 3.5 Files and functions

* `src/duel/DuelChannel.h`: `CfCopyFoldOn`, `CfCopyFoldVerifyOn`, `CfRename`, `CfCopyPool`, `CfCopyCanonicalize`, `CfRemapTurns`;
  `ForecastRemovalAlt::Entry::Renamed` + `renamed`; `ForecastRemovalAlt::ours_present` / `ours_present_set`.
* `src/duel/DuelLandForecast.cpp`: the helpers (after `FoldRemovalZones`); `RemovalCounterfactual`: canonicalize before the
  additions join `removed`, clear on a dropped addition, the dry-twin read, the renamed read + verify at the end.
* `src/duel/DuelRunner.cpp`: MakeForecast fills `ours_present`; test entry `DuelCopyFoldCheckForTest`.
* `test/unit/test_idea_reuse.cpp` (registered in CMakeLists.txt): default OFF; canonical keys (renamed sets equal, collision-free,
  round order, names apart, parent stays canonical); unpoolable groups untouched; the remap touches hits and links only; the
  fold's premise on s12fix-cf's EE fixture (two copies of Sterling Grove at rounds 1 and 3, 2 seeds: renamed output signature
  and units equal).

### 3.6 Validation plan (parent)

1. Build, unit tests (`test_idea_reuse.cpp`; note the fixture case is the premise on one board, not a proof).
2. Repro: `logs/duel/s12fix-fullresume/cyc_ee00_r1.json` (= s12fix-cf r1, S10r__Cyclone__EE__00 EE r1, where 10 of 83 set games
   are renamed duplicates). Three arms on one binary, `MTG_PGO=0`, lane 1 slot each:
   * A: defaults + `MTG_DUEL_CF_TRACE=1 MTG_DUEL_PRUNE_STATS=1`;
   * V: A + `MTG_DUEL_CF_COPY_FOLD_VERIFY=1` -> expect a digest identical to A, `[cf-copyfold] verified=~10 same=verified`;
   * F: A + `MTG_DUEL_CF_COPY_FOLD=1` -> expect A's `[duel]` digest and `[nc-k]` line, ~10 fewer `[duel-cf] made` lines, and
     `[duel-dcost]` fc_add CPU ~12% lower.
3. Second repro with more EE draws: S10r__Cyclone__EE__00 EE r2 (`logs/duel/s12fix-fitr/cyc_ee00_r2.json`) under V.
4. ON when every verify row is `same=1` and F matches A's decisions; otherwise the first `same=0` row names the renaming and the
   set for a root-cause (which number-sensitive path moved the forecast side).

### 3.7 Risks

* A number-sensitive path in the forecast side's play (TT placement, id hints): caught by verify; this is why it is OFF.
* A number field of the output the remap misses: `CfOutputSig` covers every field the lookahead reads, so verify catches it too.
* Memory: one renamed copy of a game's turns per renamed read (kilobytes); never more than the games it replaces.
* Interplay with the full resume (not yet integrated): both key on the canonical set; `FcAddIsParent` compares projections, which
  carry the canonical number on both sides. The fullresume branch changes `PlayForecast`'s signature only if it does; the test
  entry calls it exactly as `DuelAddResumeCheckForTest` does.

## 4. R2: the block-search memo (design; census first)

**Mechanism.** In `LookaheadOpponentCombatImpl` the plain searched branch calls `SearchBlocks(t, atk, 0, |atk|, cfg.unlimited,
nullptr, &bs, &cfg.prune)` on the mirror `t = LaCombatMirror(s)`. `t` is built from a FRESH `GameState` plus, from `s`, only:
`turn_number`, both players' life and poison, `active_player_index`, and the battlefield (every permanent, full content; our side
through `Snapshot`). Its other inputs are `atk`, `cfg.unlimited`, `cfg.prune` (trick-list pointers, defender provider, burns) and
the thread-locals `t_leaf_waves` (from our Waves), `t_leaf_mana` (a flag) and `t_leaf_burn` (set inside from `prune`). So a memo
keyed on EXACT EQUALITY of {the battlefield vector (Permanent has a defaulted `operator==`, complete by construction), lives,
poisons, turn, active index, atk, unlimited, prune fields, leaf waves} is complete for `SearchBlocks`' own reads. What is not
enumerated is anything `ResolveCombatDamage` / `DefenderLeaf` read from thread-local hooks (the defender-hand model
`g_defender_hand`, duel hooks); scope the memo per (thread, `TurnSolver::DecisionEpoch()`, `cfg.forecast`), which fixes those for
a decision, and keep a verify mode (on a hit, recompute; count mismatches).

**Identity on a hit.** Store the plan and the stats (`cands`, `pruned`, `chosen`, `rule_at`) plus `total` and `cands.size()`, and
replay every side effect a fresh call has: the `MTG_DUEL_BLOCK_PRICE` charge (`cands * units + total / 64`), the
`duelspeed::CombatWork` counts (priced under `MTG_DUEL_COMBAT_PRICED`), `duelcost::t_blk_*` and `bindlog::t_pool`. Then a hit is
byte-identical with the price on or off, and the P1 price keeps bounding CPU the way it would without the memo (the brief's
"budget charge for it": the memo must NOT make a hit free, or it becomes a re-price of its own; a cheaper hit charge would be a
class (b) re-price needing its own A/B).

**Expected effect.** Set 11 scored 2.2 G lookahead declarations (Merfolk 1.03 G at 15.7 per call, Cyclone 0.39 G, EE 0.34 G,
Stompy 0.27 G, MBurn 0.20 G). The ledger's regression put ~80% of Merfolk's own search on block scoring. The hit rate is unknown:
the TT of our turn already expands each end-of-turn state once and the rollout game cache (`rgc`) repeats whole rollouts from
equal states, so the memo only wins where DIFFERENT states meet the same combat (equal boards, different hands or libraries; the
restricted cells of one world re-searching the same boards; the 4x re-scores). Census first.

**Census (CODE on this branch, log only).** `MTG_DUEL_BLOCK_MEMO_CENSUS=1` (DuelChannel.cpp `blkcensus`, called after the plain
searched branch's `SearchBlocks`): per thread and decision epoch it keeps up to 512 keys -- the mirror's battlefield compared by
`Permanent::operator==` (exact), lives, poisons, turn, attackers, budget mode, and our Waves' numbers and counters (the cards a
Wave holds in exile are not compared, so it may over-count there) -- and counts calls, repeats and the declarations the repeats
scored: `[block-memo-census] calls= repeat= decl= repeat_decl= same_cands= full=` at exit. It changes nothing. One
Merfolk-vs-Stompy repro (ledger panel R13__Stompy__Merfolk__00 round 2) and one EE repro give the rate; build the memo only if
`repeat_decl / decl` is worth it (>= 20%). `same_cands` (the repeat scored as many declarations as the stored call) is a cheap
sanity check of the key: it should equal `repeat`.

**Memory.** A stored key is one battlefield (20-40 Permanents). Cap per thread (e.g. 512 entries or 32 MB, whichever first;
a full memo stores nothing more -- a miss computes normally, so the cap never changes a result), cleared at each decision epoch.

**Files.** `src/duel/DuelChannel.cpp` (`LookaheadOpponentCombatImpl`'s searched branch, and `SearchWaveBlocks`' inner calls if the
census shows the Wave path repeats too), a small memo struct next to `SearchBlocks`, the flag in `DuelSpeed.h` beside
`DuelBlockPriceOn`. Unit test: a fixture combat called twice returns the same plan and stats and charges the budget twice the
same; changing any one permanent field misses.

**Risks.** A hidden thread-local read (verify catches it); copying the key costs a battlefield copy per miss (cheap next to one
scored declaration, which is a full `GameState` copy + a combat + a leaf).

## 5. R3 lazy rounds, and what was ruled out

**R3 (design).** A set game is played for the whole horizon on its first read. Readers at crossing k read rounds k and k-1 only.
With the full resume's snapshots a set game could play to the crossing that first reads it, record its loop-top snapshot, and
EXTEND on a later deeper read (resume from its own snapshot). It is an identity if the full-resume proof holds and the game is
causal (ADD_TRUNC's argument: nothing in a round reads how many rounds follow). Two implementation constraints: a reader holds a
`const std::vector<ForecastTurn>*` while other threads may extend the same entry, so an extension must publish a NEW vector
(versions kept with the entry; at most `horizon` per entry), never `push_back` into the one being read; and a game that ended
early needs a `complete` mark. Value: after ADD_TRUNC only sets whose latest entry round is <= 1 play all 3 rounds (in the
EE-Cyclone trace, 47 of 453 sets), and their round 3 is saved only when no line reads them at crossing 3; a few percent of CF CPU
at most. Worth doing only after the full resume lands, and only if a CF_TRACE run with the maximum read round per set (add it to
the `[duel-cf]` line) shows many unread round-3s.

**Ruled out.**
* Cross-world transpositions: each world's forecast deals its own hidden hand and library (common random numbers only across a
  world's own counterfactuals), and the forecast side's searches draw and roll out deep into its library. Equal inputs need the
  same hand, draws and library order: effectively never for 7-card hands from 53.
* Prefix sharing beyond the resume: removals and hand edits apply at round 1 (the stated approximation), so they share no prefix
  with the main game; additions at a >= 2 are already resumed and truncated.
* A per-addition blind fold for Cyclone's list: Ulamog's cast trigger can exile any permanent, so every addition is visible to it;
  the list-level blind fold (ADD_BLIND) is already the sound version.
* Reuse across the two sides' forecasts or across turns: different frozen states.

## 6. Syntax check (PENDING at hand-back)

Two lane jobs (1 slot, cap 4 GB) were queued at 08:41-08:44Z behind ~8 other lane jobs; this agent did not idle on them (the
250K / cost rule). The parent reads the result or re-runs:
* `build/scratch/idea-reuse/syntax_run.sh` (lane PID 1628134): DuelLandForecast.cpp, test_idea_reuse.cpp, DuelRunner.cpp ->
  `build/scratch/idea-reuse/syntax1.log` (one OK / ERR line per file), marker `syntax1.DONE` (`rc=N`), per-file compiler logs in
  `build/scratch/idea-reuse/logs/`.
* `build/scratch/idea-reuse/syntax_run2.sh` (lane PID 1631786): DuelChannel.cpp (the census) -> `syntax2.log`, `syntax2.DONE`,
  `logs2/`.
The checker is `build/scratch/idea-reuse/syntax.py` (int13ke's, NEW = this worktree; compile db
`build/wt/ctl-int13k/compile_commands.json`). Hand-reviewed for the usual failures: every new function is at `namespace duel`
level (the two anonymous namespaces in DuelLandForecast.cpp and the one near the test entry in DuelRunner.cpp are closed
before them); `duel::blkcensus` is a named namespace; the test declares `duel::DuelCopyFoldCheckForTest` with the definition's
exact signature.

## 7. Questions for the USER

None that block. R1's default follows the 2027-01-02 ruling on identity-measured levers: ON when its verify mode shows the same
outputs on the repros (section 3.6). If the USER instead wants a symmetry fold of interchangeable copies treated as a sound fold
(default ON without a verify gate, validated as a play change), that is the one call to make; the recommended default is the
verify gate.
