# v2 Enchanted Evening control-scoring re-run: what is ready, how to launch, estimates

2026-12-02, branch `feature/control-mode` at `e1873680c` (src tree `0324651d384b`). Prepared by the v2-prep agent.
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
| with bodies (`schedule --bodies`) | `logs/control-mode/schedule/v2/Enchanted_Evening.bodies.json` | 935 | **4.67** | 695 | 0 / 200 |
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
C="--schedule $SB --baseline-dir logs/control-mode/baseline40-v2 --mapping-dir logs/control-mode/mapping-v2 --cap none"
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
