# v2 body screens: cutting the bodies arms' cells (2026-12-02, v2 screen agent; nothing launched)

Branch `feature/control-mode`. Driver: `scripts/control_replay.py` (`--body-copy`, `--body-fold`; section "BODY
SCREENS"). Tests: `test/control_replay_test.py` `test_body_screens`. Scratch: `build/scratch/control-mode/v2screen/`.
Validation output: `logs/control-mode/v2-screen/validation.txt`; deck classes: `logs/control-mode/v2-screen/deck-classes.json`.

USER, on the v2 cost: *"Why is blocking so expensive? We should be able to help it with heuristics I assume."*

## 0. Numbers first

Arm (a) (blocking rule + hold-back), 200 games x 20 seeds, full + without, cap none, MEASURED model from v1's passes
(plan outputs `build/scratch/control-mode/v2screen/plans/`):

| screen | status | decks | cells (a) | core-hours (a) | measured error |
|---|---|---|---|---|---|
| none (v2-prep 5.5) | - | - | 710,729 | 525.4 | - |
| **copy, exact class** (no attacking creature possible) | **ON** | th, mazesend | 695,627 (-15,102) | 506.7 (-18.6, -3.5%) | **0**: th 240 / 240 body cells kill AND digest identical to the body-free cell; mazesend 383 / 383 kill identical (digest 338 / 383, see 2); 0 / 180 pair E changed |
| **copy, evasion class** (every creature flies) | **ON** (measured) | + dragonstorm | 688,675 (-22,054) | 505.9 (-19.5, -3.7%) | **0**: 253 / 253 kill and digest identical; 0 / 180 pair E changed |
| body after the previous prefix's kill | already in the driver (`implied`, via `--defer`), exact | all | up to -443,278 (the plan's parents-first bound) | realised only by `--defer`; v1 ran 0.83 of its planned cells | 0 by construction (3(ii)) |
| fold: no body-only levels (approximation) | **OFF** (too lossy) | all | 651,784 with copy (-36,891 more) | 479.1 (-26.8 more, -5%) | chain-form E **+0.085** on the 200-game headline (0.85 se), per pair up to +2 rounds; prefix form +0.026; the -blocker delta shrinks by the same amount |
| (tried, rejected) copy on decks whose sampled bodies never moved the kill: gods, galadriel, cyclone, mill | not built (lever deleted) | | 656,760 | 448.5 (-57.4) | held-out: gods 17 / 197 kills differ, galadriel 17 / 140, cyclone 7 / 168 (mill 0 / 184, but no rule reason) |

Recommended package (v2-prep 5.5) with the ON screens: **784.8 core-hours (32.7 h)**, was 807.5 (-2.8%): (a) 505.9, (b)
66.6, (c) 66.6, (d) 145.7 (no bodies, unchanged); 1,070,815 cells (was 1,096,487).

**Answer to the USER's question.** Blocking itself is cheap; the cost is that every body arrival is a prefix level
(2.21 levels per game, 166 of 441 body-only), each replayed against every gauntlet deck, and bodies matter: alone, as
the first level, they delay the gauntlet's kill in **1,338 of 3,573 cells (37%)**, up to 100% for colossus and 87% for
elementals (section 5.4). So for 62 of 65 decks a body level is a real measurement, and no screen can skip it
without losing that. The exact screens cover the three decks where a body can never be read; the fold (the one
heuristic with reach) costs 0.85 se of headline for 5% of the run. The cheaper levers are elsewhere: `--defer`
(already planned), the 20-seed design, and the two engine defects below, which can make the real run cost far more
than any plan says.

**Two engine defects found by the validation (both block the v2 launch; neither is a screen question):**
1. **SEGFAULT with blocking on** (frozen v2 binary, `ApplyFirebreathing`). Deterministic single-game repro:
   `logs/control-mode/v2-screen/crash-repro-angels-gi6.manifest.json` (angels, seed 8100007 / gi 6, `ctrl_block rule`,
   `ctrl_attack hold`, spec `exile_until:2:nonland:big:ret=99;body:3-15:3/3:name=Oblivion Ring;exile:4-15:creature:loop:at=start+combat;body:4-15:4/4:name=Parallax Wave`):
   exit 139 at round 12. The same game without `ctrl_block` plays to the end (exit 0). Angels has Resplendent Angel
   (a firebreathing-style pump); a blocked or killed creature probably leaves a stale index in the pump's list. One
   such game kills a whole pooled pass (here: 229 jobs lost, re-run after excluding the game). Not yet checked against the evasion change on origin (`3997c6fb2`).
2. **A blocking blow-up in creature_giving**: one game (job `creature_giving__c9dc16ff9f__c15`, gi 4, spec
   `body:4-15:1/1:hexproof:name=Exploration;body:4-15:2/2:name=Sterling Grove`) ran about 18 minutes, still in round 5-6 of 15, and was killed;
   others in that deck took 150-200 s. Its `[ctrl-inject]` block lines read `"count":64,"total":1000000`: with the
   deck's gifted tokens (and our bodies) as potential blockers, the declaration enumeration hits its 1,000,000 cap,
   and the search's lookahead pays it per projected combat. In a 500-core-hour pass that is a tail of hours.


## 1. Why the bodies arms cost what they do

The blocking DECISION is not the cost: the defender's declaration is a small greedy rule run once per combat. The
cost is CELLS. Every body that arrives is a schedule effect, so a prefix level, so one replayed gauntlet game per
(level, gauntlet deck, seed); and the "-blocker" row adds a key set of its own. After the same-round merge (v2-prep
5) EE's games have 2.21 levels each (no-bodies schedule: 1.47); 166 of the 441 levels are body-only (a body arriving
in a round with no other effect: Presence, Exploration, a second Opalescence's bodies, an O-Ring under Opalescence).
Each level costs ~65 decks x 20 seeds of gauntlet games, whatever the gauntlet deck: a burn deck that can never
attack into a blocker replays every body level as a full game. The screens below remove the levels or cells whose
answer is already known.

## 2. EXACT screen: decks that can never have an attacking creature (`--body-copy exact`; ON, the default `evasion` includes it)

**Rule.** For a gauntlet deck in the class, the cell of any key holding `body:` parts IS the cell of the same key
with those parts removed (the "-blocker" row's key; when nothing else is left, the undisrupted game, i.e. the baseline
kill, rule 1's identity). Resolved by copy (`classify_cell` status `copied`); the body-free key is measured once. For
a full-only plan the body-free keys are added as VIRTUAL keys, enumerated only for the class decks.

**The class** (`deck_attack_class`, from the decklist main AND side board + the frozen cards.json): no Creature or
Vehicle card, and no card whose oracle text or parameters can make, animate, steal or reanimate a creature
(`CREATURE_SOURCE_RE` / `CREATURE_SOURCE_PARAM_RE`, conservative: a flagged card disqualifies the deck unless it is in
`SOURCE_REVIEWED` with a reason; a card missing from cards.json disqualifies it). On the 65 gauntlet decks:

| deck | class | why |
|---|---|---|
| th (Treasure Hunt) | no_attacker | lands, Treasure Hunt, Land's Edge (targets a player or planeswalker only), Throes of Chaos. No card mentions a creature |
| mazesend (Maze's End) | no_attacker | no creature card. Reviewed: Archdruid's Charm (mode 1 puts a LAND onto the battlefield; a creature card would go to hand and the list has none; mode 2 needs a creature we control). Not flagged as sources, and inert toward a body by their own card notes: Gates Ablaze ("the deck provider never offers the cast autonomously"), Basilisk Gate (an opponent's creature "is legal but never offered autonomously"), Talon Gates (phasing not modelled, "never offered as a choice"), The Black Gate (needs a creature of ours). Heap Gate's token is a Treasure |
| dragonstorm | evasive (section 3) | every creature flies, and every token or tutored card is a flying Dragon |
| the other 62 | ground | at least one creature without evasion (or an unreviewed creature source); the full list with the first reason is in deck-classes.json |

**Why it is exact.** A body is a synthetic vanilla creature put on the passive side (`ControlInject.cpp`
`BodyEnter`: a fresh name, the Creature type, P/T, optional hexproof, no card definition). In the replay it can act
only as a blocker:
* the defender declares blocks only against declared attackers (`Combat.cpp`: `InitBlocks` runs inside the
  combat-damage resolution for the attackers `atk_idx`; with no attacker there is no combat);
* the attacker hold-back rule is asked per attacker (`DecisionProviders.cpp` -> `ctrlblock::HoldBackAttacker`);
* the search's lookahead (which sees our blockers: `ctrl_block` is constant for the whole game, rollouts included)
  reaches blocks only through those same two sites, and a deck that can never have a creature never reaches either;
* the deck's own cards cannot touch it (the reviews above: no spell of these lists is offered against an
  opponent's creature, Land's Edge targets players only), it has no creature-enter watchers, and nothing counts
  the opponent's creatures.
What the body can still change is bookkeeping: it takes a spawn number (`next_opp_spawn_number`), sits in the board
and its hash, and while it is due to leave it keeps an unwon game running past a proven no-win
(`GameEngine.cpp`: `BenefitPending` suspends `proven_no_win`). None of these can change the kill round: the first
two change no rule outcome, and the third only lets a game that the search proved unwinnable play on. The measurement
below checks the kill round AND the digest of every body cell against its body-free cell.

**Cells removed / measured error:** section 0 and 5.1.

## 3. NEAR-EXACT screens

### 3(i) Decks whose every creature our bodies can never block (`--body-copy evasion`; measured exact, now the DEFAULT)

**Our bodies have no flying and no reach** (`body_effects` writes only `P/T`, `:hexproof` under Sterling Grove and the
name; checked on the v2 schedule: every body spec is `body:a-b:P/T[:hexproof]:name=...`). `Blocking.cpp CanBlock`
refuses a flying attacker to a blocker without flying or reach, and `HoldBackAttacker` only holds an attacker some
potential blocker CAN block. So against an all-flying deck no block is legal and no attacker is held.

**The class:** every Creature card has Flying (or protection from everything), and every creature source is reviewed
to make only such creatures. Flying only: the v2 binary's `CanBlock` does not model shadow, fear, intimidate or
horsemanship, so a body may block those. On the 65 decks: ONLY
**dragonstorm** (Scourge of Valkas, Dragonlord Kolaghan, Karrthus, Utvara Hellkite, Lathliss: all flying; Utvara's and
Lathliss's tokens are flying Dragons; Dragonstorm tutors a Dragon, all of which fly; Karrthus' "gain control of all
Dragons" cannot take a body, which has no creature type). Near misses: dragons (Dragonspeaker Shaman is a 2/2 ground
creature), hinata (Forbidden Orchard gives the OPPONENT spirits; Magma Opus makes a 4/4 ground Elemental), extraturns
and cyclone (Ulamog), mirrorwing (Zada), snow (Boreal Druid).

**Where it can fail:** the same bookkeeping channels as section 2, plus anything that reads the opponent's
creatures without blocking: Scourge of Valkas' "any target" ping (modelled as face damage only, per its card note),
and the search's combat projection (it uses the same `CanBlock`). After the evasion agent's change (wiring missing
evasion card data, `wip/ctrl-evasion`) more decks may qualify; the class is re-derived from the frozen cards.json on
every plan / make / assemble, so a re-freeze picks it up, and a list change takes a deck out until its new cards are
reviewed.

**Cells removed / measured error:** see section 0.

### 3(ii) A body arriving after the previous prefix's kill round: ALREADY SCREENED (not by V6)

This is the driver's `implied` rule (`classify_cell`: the parent prefix's cell is cached or implied and killed on a
round strictly before this key's last injection turn -> the cell is the parent's), realised by `make --defer`
(parents first: pass k measures level k, and pass k+1 drops every child its measured parent implies). It is exact
for every effect kind, bodies included: the harness never acts inside the search or its rollouts (every
`ctrlinject` hook is gated `!m_ai.InRolloutForCtrlInject()`), so until the injection turn the child's game is the
parent's move for move, and the parent ended before it. A kill ON the injection round is replayed (a body enters at
the start of that round, before the gauntlet's turn, and can block in it). V6 is a different check: it validates
screening rule 1 (the undisrupted game killed before the FIRST effect; 390 / 390 identical in v1).

The plan's core-hours count every such cell as needed (the cache is empty); the bound is the plan's "a parents-first
pass could save at most N" line (arm (a) 200 x 20: 443,278 of 710,729 cells are late enough to be implied by a parent
that kills first). v1 ran 0.83 of its planned cells this way. So the realised cost of a `--defer` run is below every
projection here, by an amount only pass 1's kills can tell.

## 4. APPROXIMATION: no body-only prefix levels (`--body-fold`, default OFF; measured too lossy, section 5.3)

**Rule** (`fold_body_levels`, applied to the loaded schedule): an effect whose parts are all bodies is not a level of
its own. Its parts join the next effect that has a non-body part; the merged effect is credited at THAT effect's round
T_next and injected at the body's own turn (the body still enters in the gauntlet game exactly when it did). Trailing
body-only effects (no non-body effect after them) become ONE last level at the last one's round. Keys are the
cumulative spec, so every kept level's key is unchanged: no new cell, the dropped levels' cells are simply not needed.
"Without kind X" rows are `drop_kind` of the folded schedule (a folded effect keeps its credited round; its injection
turn becomes its kept parts' earliest).

**What changes in E** (notation of control_score.py; level m is a dropped body-only level, n the next level):
* prefix form: the term max(T_m, W - D_m) leaves the min, and level n's term is unchanged (same cell, same T_n). So
  E_fold >= E per pair, equal unless the bodies-alone term was the minimum, i.e. unless the bodies by themselves
  (with what came before) were what held the gauntlet off longest relative to their round;
* chain form: the dropped term goes too, and the survival bar of every later level changes from T_n - D_m to
  T_n - D_{m-1}: we must now survive to T_n WITHOUT the bodies' delay. Bodies delay (D_m >= D_{m-1}) in the usual
  case, so the bar rises and E_fold >= E; a body level that sped the gauntlet up (non-monotone search) moves it the
  other way;
* trailing levels: several body-only levels at the end become one at the last round, i.e. the earlier bodies are
  credited late (their own term at T_m is lost);
* attribution: the bodies' credit moves from their own arrival round to the next effect's round. The -blocker row
  has no bodies, so it is unchanged; its delta (E_-blocker - E) therefore SHRINKS by exactly the rise in E. The rows
  that keep bodies (-removal, -lock_piece, -land_destruction, -sweeper) are folded too: a body that was followed by
  the removed kind is credited at that (removed) effect's round, so those rows rise as well, by different amounts.

**Cells removed / measured error:** see section 0.

## 5. Validation (one pooled batch, frozen v2 binary)

One pooled batch (`build/scratch/control-mode/v2screen/val/`, frozen v2 binary `0324651d384b` through
`launch_pass_v2.sh`, under the box lock, 24 threads, heartbeat 24 / 24) on the 12 games of
`logs/control-mode/subsets/ee12fold.json` (a seeded random 6 play + 6 draw among the 96 games the fold changes) x 10
gauntlet seeds, arm (a), every cell measured (`--body-copy off`) into a SCRATCH mapping dir
(`build/scratch/control-mode/v2screen/mapping/`, the v2 freeze copied): th, mazesend, dragonstorm full + without, the
other 62 decks full only; 8,348 cells. It segfaulted after 1,675 / 1,904 jobs (defect 1 above); the remaining 229 jobs
re-ran pooled (`val2/`) without the crashing game, and the one blow-up job (defect 2) was killed. A held-out batch
(`held/`, 2,181 cells) then ran the copy classes plus the candidate "observed" decks on 12 games NOT in that set
(`logs/control-mode/subsets/ee12held.json`), full + without. In all about 7.5 core-hours. Report:
`logs/control-mode/v2-screen/validation.txt` (script `logs/control-mode/v2-screen/validate.py`; creature_giving and
angels gi 6 are left out of the E comparisons for the two defects).

### 5.1 Copy, per cell (body key against its body-free key, or the baseline game when nothing else is left)

| deck | class | body cells | kill identical | digest identical | of them held-out keys (kill identical) |
|---|---|---|---|---|---|
| th | no_attacker | 240 | **240** | 240 | 129 (129) |
| mazesend | no_attacker | 383 | **383** | 338 | 197 (197) |
| dragonstorm | evasive | 253 | **253** | 253 | 120 (120) |
| gods | (observed, rejected) | 296 | 276 | 245 | 197 (180) |
| galadriel | (observed, rejected) | 222 | 202 | 173 | 140 (123) |
| cyclone | (observed, rejected) | 254 | 247 | 185 | 168 (161) |
| mill | (observed, rejected) | 280 | 280 | 273 | 184 (184) |

**Mazesend's 45 digest differences** (kill round the same in every one): one traced (gi 2, the O-Ring body on round
3): the two games are move-for-move identical until round 7, where the search, with the same budget, takes a
different but equally fast line (31,156 vs 73,457 work units; both win on 7). No card of the list touches the body;
the extra permanent changes the budgeted search's path (board size and hash), not any rule outcome. th and dragonstorm
show none. So the copy is exact on what the score reads; for mazesend the copied value is, if anything, the more
faithful one (the body's only effect there is search noise).

### 5.2 Copy, per pair (copy-class decks, full schedule)

180 pairs per form: **0 changed** under `exact` or `evasion` (chain 5.8833, prefix 5.9056 over these three decks, both
ways). The "without" rows were not compared: a row's body-free key can be a key no row has (for example -removal then
-blocker), which this batch did not measure; the per-cell result above covers them.

### 5.3 Fold (every deck but creature_giving, full schedule, 3,834 pairs)

| form | pairs up / down | max | 12-game E | 200-game headline shift (x 96 / 200 affected) |
|---|---|---|---|---|
| chain (leads) | 657 / 1 | +2.0 / -1.0 | 5.1230 -> 5.2995 (+0.1766) | **+0.085** |
| prefix | 190 / 0 | +2.0 | 5.3475 -> 5.4025 (+0.0550) | +0.026 |

Every one of the 12 games rises (chain +0.03 to +0.29). Largest per-deck rises: elementals, kithkin, jumbo,
merfolkturns +0.43 to +0.47 (chain). The mechanism is section 4's chain-form survival bar: bodies are among the
strongest delays (5.4), so crediting them only at the next effect's round removes much of what lets EE survive to
it. The fold stays OFF.

### 5.4 Bodies alone (every deck, first-level body-only cells against the undisrupted baseline game)

3,573 cells: kill the same 2,219, **later 1,338**, earlier 16; digest identical 1,150. Per deck, from colossus
(20 / 20 later), elementals (45 / 52), auras, pirates, merfolk, soldiers, vampires (about 3 / 4 later) down to the
decks that never moved: th, mazesend, dragonstorm, mill, gods, galadriel, cyclone (and worldfire 1 / 54). The last
four were the "observed" candidates; deeper in the schedule (after a removal or lock has stopped their main plan)
their creatures do attack, and the held-out cells differ (5.1), so they are not screened.


## 6. Re-planned package

Plan outputs: `build/scratch/control-mode/v2screen/plans/` (`a20_*`, `b50_*`, `c50_*`). Defaults now: `--body-copy
evasion` (th, mazesend, dragonstorm), no fold. MEASURED model (v1's five passes), cap none.

| arm | design | cells | core-hours (wall at 24) | was (v2-prep 5.5) |
|---|---|---|---|---|
| (a) rule + hold-back, full + without | 200 x 20 | 688,675 | **505.9 (21.1 h)** | 525.4 |
| (b) attack-all, full | ee50 x 20 | 92,575 | **66.6 (2.8 h)** | 68.2 |
| (c) no-block control, full | ee50 x 20 | 92,575 | **66.6 (2.8 h)** | 68.2 |
| (d) no bodies, full | 200 x 20 | 196,990 | **145.7 (6.1 h)** | 145.7 |
| **total** | | **1,070,815** | **784.8 (32.7 h)** | 807.5 |

For reference: arm (a) pass 1 of `--defer` 229.9 core-hours (was 241.3); arm (a) at 40 seeds scales about 2x. With the
fold also on, (a) would be 479.1 and the package 740 (-8%) at the measured +0.085 headline error.

These projections inherit v2-prep's caveats (v1 kill rounds; blocking games run longer per cell), and now two more:
the creature_giving blow-up (defect 2) is not in any cost model, and the segfault (defect 1) must be fixed before any
pass. Both are engine work for the re-frozen binary. Re-plan with `--cost-from` arm (a)'s pass 1.

## 7. Driver changes (this note's commits)

* `control_replay.py`: `--body-copy off|exact|evasion` (default `evasion`), `--body-fold` (default off) on plan /
  make / assemble / cache-stats; `deck_attack_class` (classes from the decklist main + side board and the FROZEN
  cards.json, re-derived on every command, so a re-freeze or a list change re-classifies); `classify_cell` statuses
  `copied` / `copy_wait`; virtual body-free keys (only the copy decks enumerate them); `fold_body_levels`;
  `drop_kind` keeps a folded effect's credited round. `make` records `body_screen` in meta.json, `assemble` in the
  census. Classes on origin's post-evasion cards.json (`3997c6fb2`): the same three decks.
* Evasion is FLYING ONLY (plus protection from everything): that is what `CanBlock` refuses to a vanilla body in the
  v2 binary. Shadow, fear, intimidate and horsemanship are not modelled there; a deck relying on them is `ground`
  (tested). Extend `EVASION_KWS` only together with a binary that models the keyword, and re-measure.
* Tests: `test/control_replay_test.py` `test_body_screens` (classes, keys, copy statuses, virtual keys, fold keys /
  rounds / rows, prefix-form monotonicity).

