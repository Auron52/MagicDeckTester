# v2 Enchanted Evening control-scoring re-run: what is ready, how to launch, estimates

2026-12-02, branch `feature/control-mode` at `e1873680c` (src tree `0324651d384b`). Prepared by the v2-prep agent.
**Update 2026-12-02 (merge agent): section 5** builds the same-round body merges (kind-aware), the games-subset and
gauntlet-seed subsample options and `se-cost`, and re-plans every arm: the headline arm (a) full + without is now
1,046.7 core-hours at 40 seeds (was 2,091.5), 525.4 at 20 seeds; a recommended four-arm package is 807.5 core-hours
(33.6 h wall). One open question in 5.3 (what "-lock_piece" means after the merge).
**Update 2026-12-02 (screen agent): `logs/control-mode/v2-screen.md`.** Body copy for gauntlet decks where a body can never
be read (th, mazesend: no attacker possible; dragonstorm: every creature flies) is ON by default (measured: 876 / 876
body cells kill-identical); the package is now 784.8 core-hours (was 807.5). The fold (no body-only levels) is OFF:
+0.085 on the chain headline. **Two engine defects block the launch:** a segfault with blocking on
(`ApplyFirebreathing`, repro `logs/control-mode/v2-screen/crash-repro-angels-gi6.manifest.json`) and a creature_giving block-enumeration
blow-up (one game > 18 min).
**The replay passes are NOT launched.** The full v2 replay waits on the open USER question about evasion card data
(below). Everything else is in place.

## Open USER question (the v2 replay waits on it)

Should the missing evasion be modelled in `src/cards/data/cards.json`? Examples: Rancor trample, the Sliver flying
lords, Merfolk Sovereign unblockable, Lord of the Accursed menace. The census has 51 distinct cards: HIGH 6 decks,
MED 16. The facts are in `logs/control-mode/v2-evasion-hash-facts.md`. In short:
* nothing in the repo is gated on the raw card-data hash;
* keep tables, GT and value leaves are keyed on play digests;
* about 6 fail-toward-reader param whitelists could move budgeted play, which smoke and regression will show;
* **the control cache is the one thing that cares**: the v2 freeze below pins cards.json, so a change after the v2
  replay starts means a full v3 refresh.

Recommendation, nothing decided:
1. Wire the six existing unread params now. This is src only and covers Merfolk Turns (HIGH), parts of Boars, Bruna
   and Shadowborn, and gates the Merfolk Turns "never blocks" prunes on `ctrl_block`.
2. Put the remaining 46 cards in cards.json before the replay starts, validated by smoke and regression.

**Either way the v2 binary must be rebuilt and re-frozen before the replay** if any src change (step 1 or 2) lands
first. The re-freeze costs about 10 min wall: the baseline and the 200 EE games, which are already pooled in one
manifest. See "If src changes" below.

## What is ready

### 1. The v2 binary and freeze

| item | value |
|---|---|
| src tree | `0324651d384b17d1aa3b5253a0db06d777cdefd2` (feature/control-mode `e1873680c`, clean) |
| binary | `build/frozen/control-mode/0324651d384b/mtg`: PGO+LTO from `./build.sh pgo` (stamp matches), byte-copy of `build/PGO/mtg`, sha256 `6f82ac116e4e...` |
| cards.json copy | `.../0324651d384b/cards.json`, sha `c395111e420f`: **the same bytes as v1's freeze** (cards.json has not changed since `fc188e216e2a`) |
| heuristic_defaults.env copy | `.../0324651d384b/src/ai/data/heuristic_defaults.env`, sha `3892412d1722` (same as v1's, and the same as the primary checkout's today) |
| freeze file | `logs/control-mode/mapping-v2/freeze.json` (version `v2`). **NOT made current:** there is no `logs/control-mode/mapping.current`, so tools still default to v1's `logs/control-mode/mapping/`. Every v2 command passes `--mapping-dir logs/control-mode/mapping-v2`; at launch, `echo logs/control-mode/mapping-v2 > logs/control-mode/mapping.current` makes it the default |
| launcher | `build/scratch/control-mode/ee_replay/launch_pass_v2.sh <run dir>` (committed copy: `logs/control-mode/launch_pass_v2.sh`). It is v1's launcher plus four things: the v2 frozen binary; a check of its sha against `mapping-v2/freeze.json`; the run under `flock BOX.lock`; and `MTG_HEURISTIC_DEFAULTS_FILE` exported |

**Heuristic-defaults path (`6529abb4a`): NOT on feature/control-mode.** The shared branch has it; this branch does
not (it was not merged in, per the brief). What that means for this freeze:
* the v2 binary resolves `heuristic_defaults.env` the OLD way, walking up from its own directory, so it finds the
  frozen copy beside it, exactly like v1;
* it does not know `MTG_HEURISTIC_DEFAULTS_FILE`. The launcher exports it anyway (future-proof); the binary prints one
  harmless `[flags] WARNING ... not a flag this binary reads` line and ignores it (checked with
  `mtg --print-heuristic-defaults-path`, which this binary also does not know);
* once `6529abb4a` reaches this branch, a binary built after it reads its BUILD tree's live file unless the variable
  is set. The launcher already sets it, so a v3 freeze needs no launcher change beyond the path.

Side effect, worth knowing: the worktree's own `build/Release/mtg` (via `build/wt/control-mode/`) walks up into the
PRIMARY checkout and reads ITS `heuristic_defaults.env`. That is the bug `6529abb4a` fixes. Today the two files are
byte-identical, so nothing recorded here is affected.

### 2. The re-recorded 200 EE control games and the v2 baseline (ONE pooled batch, frozen v2 binary)

* Run: `build/scratch/control-mode/v2prep/baseline40/`: 66 jobs, 2,800 games (EE ctrl job weight 2,240,000 first,
  plus 65 gauntlet decks x 40 seeds). Same seeds and settings as v1 (seed base 8,200,001 for the EE games, 8,100,001
  for the baseline; max_turns 15; EE's play profile, no budget override; shipped gauntlet settings).
* Run under the box lock at 24 threads, 07:45:39 to 07:55:13 UTC: **9.6 min wall**, DONE = 0. The batch finished before
  the first 10-minute heartbeat, so the only heartbeat line is the end-of-run one (0/24, slowest EE gi 92 at 0.14 h).
  The SLOW-GAME lines are the EE games, as in v1.
* **EE control games:** 200 played, W mean **6.610** (v1 6.725), 7,852 core-s = **2.18 core-hours** (PGO; v1 3.9).
  Against v1 per game: 99 / 200 digests identical, W the same in 179, earlier in 21, later in 0. The source tree
  differs from v1 by the EE own-target prunes (`3bddeb1c1` Force of Vigor never targets our own permanents; the
  Calming Verse SWEEP-SELF rule, `93576bb61` / `7cc3f375b` / `1724ae2f5`). Sweeper effects fell from 25 to 6. The
  blocking and Wave changes do not touch goldfish play (V10 below).
* **Baseline ingest + V10:** `logs/control-mode/baseline40-v2/` (stamp `0324651d384b`). **V10: 2600 / 2600 per-game
  digests identical to v1's `logs/control-mode/baseline40` (65 decks): PASS.** The gauntlet's goldfish play is
  unchanged by re-ranking and blocking steps 1-5, as smoke said.

### 3. The v2 schedules

| schedule | file | effects | per game | prefix keys | empty |
|---|---|---|---|---|---|
| with bodies, unmerged (`schedule --bodies --body-merge none`) | `logs/control-mode/schedule/v2/Enchanted_Evening.bodies-unmerged.json` | 935 | **4.67** | 695 | 0 / 200 |
| with bodies, merged (`schedule --bodies`, default `--body-merge animating`; section 5) | `logs/control-mode/schedule/v2/Enchanted_Evening.bodies.json` | 441 (935 parts) | 2.21 | 310 | 0 / 200 |
| with bodies, same-round bodies only (`--body-merge bodies`) | `logs/control-mode/schedule/v2/Enchanted_Evening.bodies-merge-bodies.json` | 616 | 3.08 | 422 | 0 / 200 |
| without bodies (v1-comparable) | `logs/control-mode/schedule/v2/Enchanted_Evening.json` | 293 | 1.47 | 127 | 39 / 200 |

(v1: 302 effects, 1.51 per game, 144 keys.) The v1 schedule `logs/control-mode/schedule/Enchanted_Evening.json` is
untouched.

**The body rule as built** (`control_replay.body_card` / `body_effects`):
* Under an Opalescence of ours, every OTHER enchantment of ours that is not an Aura and has mana value 1 or more is an
  MV/MV body, for each run of rounds in which it and another Opalescence are out. Sterling Grove's shroud on the others
  is written `hexproof`.
* In EE's list this counts **Opalescence (4/4, as a body only beside a second Opalescence), Parallax Wave 4/4,
  Enchanted Evening 5/5, Enchantress's Presence 3/3, Oblivion Ring 3/3, Sterling Grove 2/2, Exploration 1/1**.
* It does **not** count Utopia Sprawl or Wild Growth: they are Auras (enchant land), and Opalescence excludes Auras.
* It does **not** count Calming Verse (a sorcery), Force of Vigor or Idyllic Tutor (not permanents), or the lands.
  Under Enchanted Evening our lands are enchantments too, but mana value 0, so 0/0: they die rather than block, and the
  rule skips MV 0.
* `log_cards` now marks every non-Aura enchantment as `blocker`, so Presence and Exploration are logged.

Body census (`logs/control-mode/v2-body-census.txt`):
* 642 body effects, **3.21 per game**; 197 / 200 games have at least one body.
* By card: Presence 153, Opalescence 114, Enchanted Evening 99, Wave 97, Sterling Grove 88, Exploration 55, O-Ring 36.
* So Presence and Exploration, missing from v1's log, are **208 of the 642** (32%).

Bodies out per gauntlet injection round (mean over 200 games / games with >= 1 / max / mean total toughness):

| round | 3 | 4 | 5 | 6 | 7 | 8 | 9-15 |
|---|---|---|---|---|---|---|---|
| mean bodies | 0.09 | 0.53 | 1.39 | 2.33 | 2.50 | 2.46 | 2.50-2.52 |
| games with >= 1 | 17 | 59 | 116 | 161 | 164 | 161 | 165-166 |
| max | 1 | 4 | 6 | 5 | 7 | 6 | 6 |
| total toughness | 0.22 | 1.50 | 4.43 | 7.70 | 8.34 | 8.22 | 8.4 |

First body round: mean 5.23 (r3 17, r4 42, r5 59, r6 52, r7 20, later 7).

### 4. The v2 plans (cost)

`plan` against the v2 baseline and the empty v2 cache, `--cost-from` v1's five finished passes (MEASURED model: per
gauntlet deck, cpu = a * games + b * rounds, with v1's kill-round sample; 207.6 core-hours fitted). Plan outputs:
`build/scratch/control-mode/v2prep/plans2/`. Core-hours, with wall at 24 threads in brackets.

| arm | schedule / flags | keys (full + without) | cells (full + without) | cap none | cap chain | none / chain | pass 1 of `--defer` (none / chain) | full only, no "without" (none / chain) |
|---|---|---|---|---|---|---|---|---|
| (a) HEADLINE: blocking rule + attacker hold-back, Wave reserve2 | bodies, `--ctrl-block rule --ctrl-attack hold` | 3,296 | 2,837,404 | **2,091.5 (87.1 h)** | 1,418.6 (59.1 h) | 1.47 | 883.0 / 612.6 | 1,050.4 / 711.7 (1,435,405 cells) |
| (b) upper bound: attack-all | bodies, `--ctrl-block rule --ctrl-attack all` | 3,296 | 2,837,404 | 2,091.5 (87.1 h) | 1,418.6 (59.1 h) | 1.47 | 883.0 / 612.6 | 1,050.4 / 711.7 |
| (c) no-blocking control (bodies out, never block) | bodies, `--ctrl-block none` | 3,296 | 2,837,404 | 2,091.5 (87.1 h) | 1,418.6 (59.1 h) | 1.47 | 883.0 / 612.6 | 1,050.4 / 711.7 |
| (d) v1-comparable (re-ranking + coupled loop, no bodies) | no bodies, no `--ctrl-block` | 653 | 539,712 | 402.2 (16.8 h) | 286.8 (11.9 h) | 1.40 | 153.4 / 110.1 | 290.3 / 204.6 (394,869 cells) |
| all four | | | 9.05 M | **6,676 (278 h = 11.6 days)** | 4,543 | | | |

How to read these numbers:
* (a)-(c) have the same cells; only the stamp differs (`ctrl_block` / `ctrl_attack`), so each is a separate cell set.
* **These are upper bounds AND under-estimates at once.** The model counts every needed cell. In v1, 401,916 of the
  486,262 planned cells were run (0.83), and the measured model over-projected passes 2-5 by 1.3x. But the model uses
  v1's kill rounds, and blocking delays kills: the sanity read in design 5.6.1 has the rule arm at +2.05 rounds on
  creature decks. So per-cell cost for (a) and (b) will be higher.
* For comparison, v1 spent 207.5 core-hours in all.
* **The cost rule (cap none unless it is more than 2x chain) picks `--cap none` for every arm** (1.47x, 1.40x). But
  arm (a) alone at either cap is 6-10x v1, so the scope below is a USER call.

**Why the bodies arms are about 5x the no-bodies arm.**
* Each body is its own schedule effect, so its own prefix level: 642 bodies on top of 293 other effects, 4.67 effects
  per game against 1.47.
* "without blocker" adds a key set of its own.
* Bodies that enter together are separate prefixes. Opalescence resolving animates every other enchantment at once,
  so most bodies share a round with each other and with the loop / land-lock effect.

**Superseded by section 5 (the merges are built; the numbers there replace this table for the bodies arms).**

Two probes of the obvious collapse, arm (a), cap none, full + without (scratch schedules, driver unchanged; plan
outputs in `build/scratch/control-mode/v2prep/merge/`):
* merge bodies that enter in the same round into ONE effect: 616 effects (3.08 per game), 1,907 keys, 1,703,846
  cells, **1,248.0 core-hours** (pass 1 530.9);
* also merge them into the same-round non-body effect (the Opalescence event that animates them): 459 effects (2.30
  per game), 1,170 keys, 993,758 cells, **736.1 core-hours** (pass 1 336.8). This one changes what "without blocker"
  removes, since a merged effect carries the first effect's kind, so it would need a kind-aware merge.

Simultaneous bodies as separate prefixes are states the game never had, so the first merge is a sound collapse of
fake intermediate prefixes. It is not built: it is a driver change to `body_effects`, and it changes the keys. Scope
options for the USER, each with what it buys:
1. (a) full + without, cap none, with the same-round merge: ~1,250 core-hours (~52 h wall).
2. (b) and (c) full only (`--no-without`) with the merge: about half each.
3. (d) as a cheap v1 bridge: 402 core-hours.
4. Chain cap anywhere: x0.68.

**Default if nobody answers: none taken.** The replay is not launched, and it waits on the evasion question anyway.

## 5. Body merges and subsamples (built 2026-12-02, merge agent; nothing launched)

### 5.1 What is built (`scripts/control_replay.py`)

* `schedule --bodies --body-merge none|bodies|animating` (default **animating**). `bodies`: every body that starts in
  the same credited round is ONE effect. `animating`: those bodies also go into the same effect as that round's
  Opalescence deck-rule effects (the Wave + Opalescence loop, `deck:wave_loop`, and the Enchanted Evening + Opalescence
  land lock, `deck:ee_opal_lands`). Event effects (a Wave alone, an O-Ring exile, Force of Vigor, Calming Verse) never
  merge. A schedule without bodies is unchanged by every mode (the no-bodies v2 schedule is byte-identical).
* A merged effect's spec is its parts' specs joined in their original order, and it keeps `kinds` and `parts`
  (`kind`, `card`, `spec`, `source` each). **Kind-aware "without":** `drop_kind` removes exactly the PARTS of kind X;
  a merged effect keeps its other parts as one effect, and one left with a single part is the unmerged effect again
  (same fields, same key). `control_score.score_game` keeps a merged effect's round in a "without X" row while any
  part of another kind is left, the same rule.
* Also part-aware: the Wave / Force of Vigor arm specs (per part), the report census by kind (counts parts), and V12's
  "first Parallax Wave effect", which now ignores the Wave's BODY (under Opalescence the Wave is also a 4/4 blocker;
  the unmerged bodies schedule would have matched it too). On v1's results every report number is unchanged.
* Checked: `--body-merge none` reproduces the committed-plan bodies schedule exactly (all 200 games' effects equal).
* Tests (`test/control_replay_test.py`, `test_body_merge`, `test_subsamples`; 152 checks in all, all pass): a synthetic EE
  game where round 4 has the loop, the land lock and four bodies and round 6 has two bodies plus an O-Ring. Per merge:
  every part kept in order; the merged keys of every row are a subset of the unmerged row's keys and end on the same
  key; every "without kind X" row removes exactly the parts it removed unmerged; with cells monotone inside a round,
  E is identical in both forms and every row; with a non-monotone intermediate cell, prefix E rises by exactly the
  fictional term; and an ingest -> assemble -> score round trip of the merged schedule equals the unmerged one.

### 5.2 Why the full-schedule E is unchanged (and exactly what changes)

Notation as `control_score.py`: one control game's effects 1..n at credited rounds T_1 <= .. <= T_n; D_k = the
measured delay of a gauntlet pair with effects 1..k applied. Prefix form E = min_k max(T_k, W - D_k) (k = 0 is W).
Chain form E = min_k max(A_k, W - D_k), A_k = max_{j<=k} (T_j - D_{j-1}).

1. **No new cells; the kept cells are the same measurements.** A merge replaces a contiguous same-round run i..j by
   one effect whose spec is s_i;..;s_j. Its prefix key is therefore character for character the unmerged key of level
   j, and every level outside i..j-1 keeps its key. So the merged schedule's keys are a SUBSET of the unmerged keys;
   no cell is new and none is measured differently. The same holds for every "without kind X" row (drop_kind removes
   the same parts in the same order). The implied-by-parent rule gives the same values too: all parts of a run share
   one injection turn, so a parent that killed before it implies the run's last level exactly as it implied each
   intermediate level.
2. **What is dropped: the intermediate levels i..j-1.** Effects of one credited round are injected at the same gauntlet
   turn at the same harness points, so for the gauntlet they arrive at once. Level m in i..j-1 is a gauntlet game that
   saw only part of our round-T play: a state neither our game (which had all of it) nor the replay of our game ever
   had. Simultaneous bodies as separate prefixes are exactly such states: Opalescence animates every other enchantment
   at the same moment.
3. **Prefix form.** The merged min runs over a subset of the same terms, so E_merged >= E_unmerged per pair. They are
   EQUAL unless an intermediate term is the strict minimum, which (T being equal) needs D_m > D_j for some m in
   i..j-1: the gauntlet killed LATER with only part of our round than with all of it. So: **unchanged whenever the
   cells are monotone within the round**; otherwise E rises by exactly the credit for a state that never happened.
4. **Chain form.** The intermediate terms go, as above. The survival part also changes: unmerged, the levels from j on
   carry T - D_m for every intermediate m (survive to round T under a partial round-T state); merged, they carry
   T - D_{i-1} (survive to round T under what was applied BEFORE round T), which is the condition the chain form is
   meant to state. A_merged <= A_unmerged, equal unless some D_m < D_{i-1}. So: **unchanged when D_{i-1} <= D_m <= D_j
   for every intermediate m**; otherwise it can move either way (down when a partial state delayed less than nothing
   at all and set the survival bar; up when a partial state was the minimum).
5. **"Without kind X" rows** are merged versions of the same unmerged rows, so 1-4 apply to each row on its own.
6. **Other readings.** "E from the first effect alone" (V12) now means the first ROUND's merged effect (loop + land
   lock + the bodies it animates, when they start together). The arm readings and the cap are unaffected (`--cap none`
   does not read W; the chain cap reads t_first, which is unchanged).

**Measured on v1 (the only finished run; `logs/control-mode/v2-merge-proxy.py`).** v1 had no bodies but did have 28
same-round runs of >= 2 effects (36,400 run x gauntlet-pair instances). Re-scoring v1 with every same-round run cut to
its last level (what the merge does) moves the headline and every "without" row by **less than 0.0001 in both forms**
(chain 5.9925 -> 5.9925, prefix 6.1260 -> 6.1260). Non-monotone instances: 16 with an intermediate level delaying more
than the run's last, 5 with one delaying less than the level before the run (0.06% of the instances). Blocking may make
non-monotone cells commoner (a body can change what the gauntlet's search does), and the v2 run will show it: the
merged schedule simply cannot be credited for them, which is the intent.

**The same argument covers ANY same-round effects, not only bodies** (e.g. an O-Ring and Force of Vigor resolving on
the same turn). That is not built: the brief scoped the merge to bodies, and on v1 there are only 28 such runs, so the
no-bodies arm (d) would gain little. Information, not a question.

### 5.3 What "without kind X" means after the `animating` merge (OPEN QUESTION, default taken)

Built (default): **exactly per part**, so every row removes what it removed before the merge: -lock_piece removes the
Wave + Opalescence loop and KEEPS the bodies and the land lock; -land_destruction removes the land lock (and Force of
Vigor under EE) and keeps the bodies and the loop; -blocker removes the bodies and keeps the loop and the land lock.

The brief's example read differently: "without lock_piece / without Opalescence removes the bodies it animates too,
since no Opalescence means no bodies; without the blocker/body kind removes the bodies but keeps Opalescence". That
conflicts with "remove exactly what it removed before": unmerged (and in the plans above), -lock_piece kept the bodies.
Taking it would make -lock_piece measure "loop + blocking" instead of "the loop", which mixes the blocking attribution
into the lock row (and, for a merged effect holding the land lock too, would remove the land lock as well). A
"without Opalescence" row (loop + land lock + every body) would be a NEW row, not a re-reading of -lock_piece.

Cost of the two, arm (a), full + without, cap none, 200 games x 40 seeds (`logs/control-mode/v2-plan-brief-semantics.py` patches
`drop_kind` for the figure only; it is not a driver option):

| without semantics | keys | cells | core-hours (wall at 24) | chain cap |
|---|---|---|---|---|
| per part (BUILT, default) | 1,607 | 1,426,828 | **1,046.7 (43.6 h)** | 715.6 (29.8 h) |
| the brief's example (-lock_piece / -land_destruction drop a merged Opalescence effect whole) | 1,187 | 1,025,087 | 755.6 (31.5 h) | 519.3 (21.6 h) |
| the earlier probe (a merged effect carried its FIRST part's kind; -blocker removed almost nothing) | 1,170 | 993,758 | 736.1 (30.7 h) | - |

The probe's 736 core-hours is not reachable with a correct -blocker row: it was cheap because the -blocker row left
the merged bodies in. Keys per row (full 687): -blocker 249 new, -lock_piece 371, -land_destruction 162, -removal 117,
-sweeper 30 (per part); the brief's semantics cuts -lock_piece to 107 and -land_destruction to 15.

### 5.4 Subsamples (`--games-subset`, `--gauntlet-seeds`; plan / make / assemble / cache-stats) and their se cost

* `--games-subset <file|list>`: a FIXED subset of the control games by game index. `games-subset --schedule f --n 50`
  writes one: a seeded random sample (seed 20261202), stratified by parity in proportion, so it is self-weighting and
  the plain mean over it is unbiased for the all-games mean. **`logs/control-mode/subsets/ee50.json`** (committed):
  50 games, 25 on the play, 25 on the draw.
* `--gauntlet-seeds N` (even, 2..40, default 40): every gauntlet deck uses its first N game indices (N/2 per parity).
  Every deck keeps the same count, so the equal weight per deck is unchanged, and the seeds 8100001 + gi are random
  draws, so each deck's mean stays unbiased.
* Cells are keyed (stamp, key, gi) exactly as in a full run: a later full run reuses every subsample cell, and a
  20-seed run extends to 40 by running only gi 20..39. `make` records `games_subset` / `gauntlet_seeds` in meta.json,
  `assemble` in the results census.
* `se-cost <results.json> [--games-subset f] [--gauntlet-seeds N ..]`: the price, from a finished run's per-pair
  values. On v1 (`logs/control-mode/v2-se-cost.txt`, chain form, headline reading):

| design | E | se (report convention: seeds fixed) | se (games AND seeds resampled) | median per-deck E_d se |
|---|---|---|---|---|
| 200 games x 40 seeds (v1 as run) | 5.992 | 0.0996 | 0.0964 | 0.113 |
| 200 x 20 | 5.998 | 0.0993 (1.00x) | 0.1018 (1.06x) | 0.124 (1.10x) |
| 200 x 10 | 5.996 | 0.0994 (1.00x) | 0.1029 (1.07x) | 0.128 (1.13x) |
| 50 (ee50) x 40 | 5.879 | 0.1894 (1.90x) | 0.1946 (2.02x) | 0.220 (1.95x) |
| 50 x 20 | 5.886 | 0.1888 (1.89x) | 0.1801 (1.87x) | 0.206 (1.83x) |

  * **The noise is almost all between control games** (W varies by game; each E(g) already averages 65 decks x 20
    seeds). Halving the gauntlet seeds halves the cells for about 6% more se on E and 10% on a deck's E_d; a quarter
    of the seeds costs 7% / 13%. The 200-game se in the crossed column is a bootstrap of 200 replicates (about +-5%).
  * The 50-game subset doubles the se (0.19), and its realised E sits 0.11 below the 200-game E on v1 (0.6 se): fine
    for a paired comparison on the same 50 games, not for a standalone headline.
  * Paired "without" deltas (the closest v1 analog of an arm-vs-arm contrast on the same games): se 0.019-0.047 on 200
    games, 0.049-0.094 on ee50; again unchanged by 20 or 10 seeds.
  * Caveat: this is v1's per-pair variance. Blocking adds pair-level spread (locks on creature decks), which mostly
    lands in the pair residual (divided by games x seeds) but some will be a per-seed effect that fewer seeds expose.
    Re-run `se-cost` on arm (a)'s results once they exist.

### 5.5 Re-planned cost (merged `animating` schedule, per-part "without"; MEASURED model from v1's five passes)

Plan outputs: `build/scratch/control-mode/v2merge/plans/`. Core-hours (wall at 24 threads). `none / chain` < 2 for
every arm, so the cost rule picks **cap none** throughout.

| arm | design | cells | cap none | cap chain |
|---|---|---|---|---|
| (a) blocking rule + hold-back, full + without (HEADLINE) | 200 games x 40 seeds | 1,426,828 | **1,046.7 (43.6 h)** | 715.6 (29.8 h) |
| (a) same | 200 x 20 | 710,729 | **525.4 (21.9 h)** | 359.8 (15.0 h) |
| (a) same | 200 x 10 | 356,265 | 267.2 (11.1 h) | 183.4 (7.6 h) |
| (a) full only | 200 x 40 | 624,053 | 456.3 (19.0 h) | 311.8 (13.0 h) |
| (a) for comparison: `--body-merge bodies` (same-round bodies only), full + without | 200 x 40 | 1,703,846 | 1,248.0 (52.0 h) | 856.2 (35.7 h) |
| (a) for comparison: unmerged (section 4) | 200 x 40 | 2,837,404 | 2,091.5 (87.1 h) | 1,418.6 (59.1 h) |
| (b) attack-all upper bound, full only | ee50 x 40 | 189,944 | 136.0 (5.7 h) | 89.9 (3.7 h) |
| (b) same | ee50 x 20 | 94,384 | **68.2 (2.8 h)** | 45.2 (1.9 h) |
| (c) no-blocking control (bodies out, never block), full only | ee50 x 40 | 189,944 | 136.0 (5.7 h) | 89.9 (3.7 h) |
| (c) same | ee50 x 20 | 94,384 | **68.2 (2.8 h)** | 45.2 (1.9 h) |
| (d) v1-comparable, no bodies, full + without | 200 x 40 | 539,712 | 402.2 (16.8 h) | 286.8 (11.9 h) |
| (d) full only | 200 x 40 | 394,869 | 290.3 (12.1 h) | 204.6 (8.5 h) |
| (d) full only | 200 x 20 | 196,990 | **145.7 (6.1 h)** | 102.9 (4.3 h) |
| (d) full + without | 200 x 20 | 269,341 | 202.0 (8.4 h) | 144.3 (6.0 h) |

Pass 1 of `--defer` for (a) 200 x 20 full + without: 241.3 core-hours (10.1 h).

The same caveats as section 4: the model counts every needed cell (v1 ran 0.83 of them, and over-projected passes 2-5
by 1.3x), but it uses v1's kill rounds, and blocking delays kills (+2.05 rounds on creature decks in the sanity read),
so per-cell cost in the blocking arms will be higher. Re-plan with `--cost-from` arm (a)'s pass 1.

**Superseded by `v2-screen.md` section 6 (body copy ON): 784.8 core-hours, 32.7 h.**

**Recommended package (pooled into one batch per pass; cap none), 33.6 h wall:**

| arm | design | core-hours | what it buys |
|---|---|---|---|
| (a) | 200 x 20, full + without | 525.4 | the v2 headline E with blocking (rule + hold-back) and its attribution rows; -blocker is "v2 without bodies" under the blocking stamp (only the gauntlet's gifted creatures can block), i.e. what blocking adds, on all 200 games |
| (b) | ee50 x 20, full | 68.2 | (b) - (a) on the same 50 games: how much the attacker hold-back heuristic matters (Q10); attack-all is the upper bound |
| (c) | ee50 x 20, full | 68.2 | (a) - (c): blocking proper with the bodies present in BOTH arms (the -blocker row removes them, so it also drops the bodies' non-blocking effects, e.g. being removal or Hinata targets). The most redundant arm: cut it first if the budget is tight |
| (d) | 200 x 20, full | 145.7 | the clean v1 bridge: re-ranking + the coupled loop + v2's own games against v1, no blocking stamp. Compare with v1 cut to 20 seeds (5.998 chain, `se-cost`), not 5.992 |
| **total** | | **807.5 (33.6 h)** | 1,096,487 cells |

Variants: the brief's scope at 40 seeds, (a) full + without + (b) + (c) + (d) full + without = 1,720.9 core-hours
(71.7 h); with (a) and (d) at 10 seeds and (b), (c) at 20, about 476 core-hours (19.9 h; (d) at 10 seeds estimated as
half its 20-seed figure). The 20-seed choice costs 6% se on E and 10% on
E_d (5.4) and halves the run; the cells extend to 40 later without waste. `make` builds one arm per call, so pooling
the four arms into one pass is a manifest concatenation by hand (as before).

## Launch commands (once the evasion question is answered)

All from the worktree. One big process at a time; each pass is ONE pooled `mtg --batch` at `$(nproc)` threads through
`launch_pass_v2.sh` (which takes the box lock). Check the heartbeat in the first 10 minutes. Wait on `<pass>/DONE`
with a `run_in_background` PID waiter (`kill -0 $(cat <pass>/batch.pid)`), never `pgrep -f`. Long runs whose span
touches 12:30-20:00 UTC also get the 2-hourly session-only `CronCreate` status timer (CLAUDE.md).

**If src changes first** (the evasion wiring or cards.json): rebuild and re-freeze as v2 (or v3), then re-record:
```
./build.sh && ./build.sh pgo                                          # under flock build/scratch/control-mode/BOX.lock
T=$(git rev-parse HEAD:src); F=/workspaces/MagicDeckTester/build/frozen/control-mode/${T:0:12}
mkdir -p $F && cp -p build/PGO/mtg build/PGO/SRC_TREE $F/
python3 scripts/control_replay.py refresh --version v3 --binary $F/mtg --src-tree $T   # new dir + makes it current
#   (v2's mapping-v2/ holds only freeze.json, no cells; refresh to v3 rather than editing it)
# edit FROZEN= and FREEZE= in launch_pass_v2.sh (a launch_pass_v3.sh copy; never edit a running script in place)
python3 scripts/control_replay.py games make build/scratch/control-mode/v3prep/ee_games --deck "decks/Enchanted Evening" --games 200
python3 scripts/control_replay.py baseline make build/scratch/control-mode/v3prep/baseline40 --games 40
#   merge the ee_games job into baseline40/manifest.json (weight 2240000, first) and symlink batch.err/.out/.wins
#   into ee_games/, as done for v2
build/scratch/control-mode/ee_replay/launch_pass_v3.sh build/scratch/control-mode/v3prep/baseline40   # ~10 min
python3 scripts/control_replay.py baseline ingest build/scratch/control-mode/v3prep/baseline40 --out logs/control-mode/baseline40-v3 --compare logs/control-mode/baseline40-v2
python3 scripts/control_replay.py schedule build/scratch/control-mode/v3prep/ee_games --bodies --out logs/control-mode/schedule/v3/Enchanted_Evening.bodies.json
```

**If nothing in src changes** (use v2 as frozen):
```
echo logs/control-mode/mapping-v2 > logs/control-mode/mapping.current
SB=logs/control-mode/schedule/v2/Enchanted_Evening.bodies.json
#   (SB is the MERGED bodies schedule, `--body-merge animating`, section 5; the unmerged one is .bodies-unmerged.json)
C="--schedule $SB --baseline-dir logs/control-mode/baseline40-v2 --mapping-dir logs/control-mode/mapping-v2 --cap none"
#   the recommended package (5.5) adds  --gauntlet-seeds 20  to every arm, and  --games-subset
#   logs/control-mode/subsets/ee50.json --no-without  to (b) and (c); (d) uses the no-bodies schedule with --no-without
R=build/scratch/control-mode/ee_replay_v2
# arm (a) headline: blocking rule + attacker hold-back (Wave reserve2 is the report's headline arm)
python3 scripts/control_replay.py make $R/a_pass1 $C --ctrl-block rule --ctrl-attack hold --defer
build/scratch/control-mode/ee_replay/launch_pass_v2.sh $R/a_pass1
python3 scripts/control_replay.py ingest $R/a_pass1 --mapping-dir logs/control-mode/mapping-v2 --consumers "Enchanted Evening"
#   repeat make --defer / launch / ingest (a_pass2, a_pass3, ...) until make reports 0 cells
python3 scripts/control_replay.py assemble $C --ctrl-block rule --ctrl-attack hold --out logs/control-mode/ee-v2-a-results.json
python3 scripts/control_replay.py report logs/control-mode/ee-v2-a-results.json --out logs/control-mode/ee-v2-a-report.txt --json logs/control-mode/ee-v2-a-report.json
# arm (b) upper bound: --ctrl-block rule --ctrl-attack all   (same loop, dirs b_pass*)
# control: --ctrl-block none on the SAME bodies schedule (bodies out, never block: isolates blocking)
# v1-comparable: the no-bodies schedule with no --ctrl-block (isolates re-ranking + the coupled loop against v1's 5.992)
```
* **Cost rule (as in v1):** take `--cap none` unless its MEASURED projection exceeds 2x `--cap chain`. Then chain for
  every pass of that arm, never mixed. After pass 1, re-plan with `--cost-from $R/a_pass1` (blocking games run longer
  than v1's, so v1's per-round fit is only a first guess).
* Arms are separate cell sets (the stamp carries `ctrl_block` / `ctrl_attack`), so they can be pooled into ONE batch
  per pass by concatenating manifests. That is preferred over running arms one after another (one tail, not one per
  arm), but `make` builds one arm per call, so the merge is by hand.
* Section 14's checks again: V6 (screened cells), V7 (a capped sample at 15 if chain is used), V12, and the per-deck
  E_d table, now with blocking.

## Script change made here

`scripts/control_replay.py` `measured_cell_ms` re-summed the deck's whole pooled kill-round sample (about 6,000
entries) for every CELL. With bodies, a `plan --cost-from` asks millions of times, so the v2 plans ran 45+ minutes
without finishing. It is now memoised per (deck, cap): same value, computed once. Each plan above now takes under a
minute. The no-bodies plans are byte-identical before and after the change, and `python3 test/control_replay_test.py`
passes.
