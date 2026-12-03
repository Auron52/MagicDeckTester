# Control mode v2 follow-on (2026-12-03): Hinata's cost in arm (a), and arm (a3) (clock swings 3)

Branch `wip/ctrl-followon` (off `origin/feature/control-mode` 3ecd4fb5d). Data only. The running v4 chain (arms
a/b/c, `build/scratch/control-mode/ee_replay_v4`, owned by agent a96ed470) was not touched.

## 1. Why Hinata costs ~4.4x its planned weight in arm (a)

Snapshot: v4 pass1 `batch.out` at 12:59 UTC (10,429 of 75,294 pooled jobs done). Tools in
`logs/control-mode/ctrl-followon-tools/` (`cost_by_deck.py`, `pair_arms.py`, `slow_by_gi.py`, `slow_share.py`).

| arm (src) | Hinata games | cpu core-h | cpu / manifest weight | s / game | s / round | mean rounds | units / game |
|---|---|---|---|---|---|---|---|
| v1 passes 1-5 (fc188e216e2a, cap chain, the plan's cost model) | 9,418 | 16.6 | 0.47 | 6.3 | 0.73 | 8.6 | 100K |
| (d) (v3 a732552e3641, no bodies, no blocking, cap none) | 3,980 | 48.2 | **4.35** | 43.6 | 3.68 | 11.8 | 228K |
| (a) pass1 so far (v4, bodies, rule + hold) | 7,435 | 85.6 | **4.42** | 41.4 | 4.12 | 10.1 | 228K |
| (b) pass1 so far (rule + attack all) | 1,339 | 12.3 | 3.52 | 32.9 | 3.54 | 9.3 | 231K |
| (c) pass1 so far (never block) | 1,339 | 11.9 | 3.42 | 32.1 | 3.45 | 9.3 | 231K |

**It is not blocking and not the hold-back clock.** On the 1,339 Hinata cells that (a), (b) and (c) all played in
pass1, every digest is identical across the three arms (100.0%), and the same jobs cost 1.03x / 1.00x (timing noise).
Blocking never engages in a Hinata game. Arm (d), with no bodies and no blocking at all, already ran Hinata at 4.35x
its weight. The (a) / (c) per-game gap above (41 vs 32 s) is a different cell MIX: (a) also plays the other 150 EE
games and the without cells.

**It is not more search per decision in general either; it is a few long games.** 99% of Hinata's (a) cpu is in
games over 30 s; five gauntlet seeds (gi 13, 10, 17, 16, 19) hold 76 of 85.5 core-h (89%); 80% is in games that end at
round 11+ or unwon. Arm (d): same seeds (13, 10, 16 hold 72%), 84% late/unwon. One seed is replayed under every EE
key, so a seed whose disrupted game is pathological is paid once per key (gi 13: 120 games over 30 s in (a), mean
645 s, max 1,664 s).

**The plan's model was wrong for Hinata, because its source was capped.** The plan's measured model (`--cost-from`
v1's passes 1-5: cpu = a + b x rounds, per deck) was fitted on v1, which ran `--cap chain`: Hinata's cells were stopped
at max_turns 7-12 (mostly 8-9). Seed gi 13 in v1: 153 of 197 cells ended "unkilled at the cap"; in (d) at cap none
the same seed runs on, 38 unwon and 123 killed at rounds 12-14. v1 therefore never measured rounds 10-15, and its
per-round rate (0.73 s) was extrapolated linearly into them. Measured at cap none, Hinata's rate is 3.7-4.1 s/round
(5.0x v1's), because the late rounds are far more expensive than the early ones (below). The v1-to-(d) per-round
ratio is 1.5x for the whole gauntlet, so Hinata is the extreme of a general effect.

**The mechanism (single-game repro, frozen v4 binary, 1 thread, `MTG_TURN_CENSUS`, small lane).**
Cell `XA__hinata__bd59a9110c__c15` gi 10 (EE: exile until / Wave / creature-exile loop; unwon): decisions on turns
1-11 cost 0-13K units and <= 1.1 s each; turns 12, 13 and 14 cost **287K, 287K and 281K units, 76, 62 and 62 s**
each, against a budget of 27,000 units (10.6x over; the per-decision work ceiling `MTG_DECISION_WORK_X` is off by
default). The board: Hinata has no creature (the loop exiles it), the opponent is at 20, the hand is Crackle with
Power, Memory Lapse, Reality Spasm x3-4, Soulfire Eruption and a land, with 6-7 lands in play. The census puts the
work in the X-spell / payment enumeration (`space_odo` 6.3e8, `w_pay` 1.6M, `pay_calls` 1.26M in the turn-12
decision). The two turn-15 decisions bill only 94K and 54K units but take 439 s and 280 s (wall, contended): work
the unit does not charge (~5 ms per unit, against ~0.1-0.25 normally). The same cell at max_turns 9 (v1's typical
chain cap): **2.4 s cpu, 41K units**, against **610 s cpu, 1,045,768 units** at max_turns 15 (units identical to the
big run's game, so the repro is faithful); turns 1-9 cost the same in both (41K vs 43K units). That is exactly what
v1's capped measurement could not see. A goldfish Hinata game ends by round ~5.5 (baseline 40 games, 3.75 s/game) and never reaches this board;
the control replay creates it (Hinata stalls with a hand full of X spells and keeps drawing lands). Cell `XA__hinata__0ca4073319__c15` gi 13 (kill at
14): **873 s cpu, 2,350,679 units at max_turns 15 vs 0.5 s, 8,895 units at max_turns 9**. Here the cap changes the
search itself, not only the rounds played: the SAME turn-5 decision bills 47,845 units at cap 15 and 726 at cap 9 (the
search plays toward max_turns), and turns 7 and 8 bill 512K and 508K units (489 s and 530 s; 19x the budget) on a
4-land board with Cascade Bluffs, Crackle with Power, Reality Spasm x2 and Remand in hand (`space_odo` 4.8e9 in turn 7).
So a capped measurement under-reads both the late rounds AND every round's cost; no rounds-only model fitted on capped
cells can project cap none.

**Other decks: the same mechanism, smaller.** Share of each deck's (d) cpu in late (round 11+) or unwon games over
30 s: Snow 52%, Beasts 63%, Accomplished Alchemist 50%, EDF 59%, Hydras 58%, Extra Turns 41% (Hinata 84%). Top-3
seeds: Snow 38%, Beasts 53%, EDF 57%, Hydras 58%. v1-to-(d) per-round cost ratio: Alchemist 3.3x, Hydras 2.4x, Snow
1.8x, Galadriel 1.8x, Beasts 1.5x (Hinata 5.0x). Blocking adds a separate, smaller cost on creature decks: on the
same 12,225 ee50 cells, (a) / (c) cpu = 1.07x overall; Beasts 1.31x (284 cells kill later with blocking), Five Colour
1.30x, Stuffy Doll 1.28x, Prevent Damage 1.17x.

**Run projection** (pass1 done jobs at measured per-deck cpu / weight, the rest at that ratio or arm (d)'s; pass1
taken as 52% of an arm's cpu, as in (d)): (a) ~657 core-h, (b) ~106, (c) ~102: **~865 core-h, ~36 h at 24 threads**
from 00:02 UTC, i.e. ALL_DONE around 12:00 UTC 2026-12-04 (rough). Inside the status doc's 639-1,377 range; (a) is
~1.3x its plan of 506.

## 2. Arm (a3): MTG_CTRL_CLOCK_SWINGS=3

A MEASUREMENT for the USER's open question ("clock swings 2 vs 3"). The USER has not decided; the default stays 2.

* **Scope** = arms (b)/(c): ee50 x 20 gauntlet seeds, full only (`--no-without`), cap none, bodies schedule
  (`schedule/v4/Enchanted_Evening.bodies.json`), body copy evasion, fold off, `--defer` passes; policy = (a)'s
  (`--ctrl-block rule --ctrl-attack hold`) with swings 3. A dry `make` of pass 1: 9,142 jobs / 52,520 cells, the
  SAME cell set as (b)'s pass 1 and a subset of (a)'s pass 1 (all 52,520 present). In pass1 every one of (c)'s 12,225
  played cells has an (a) counterpart, so (a)'s 200 EE games include ee50 and (a3) pairs cell-for-cell with (a).
* **Cache key.** `MTG_CTRL_CLOCK_SWINGS` is an ENV lever (`ai/Blocking.cpp`, `static const int s_swings =
  EnvInt("MTG_CTRL_CLOCK_SWINGS", 2)` at src tree 1097c7d98be3, confirmed with `git show`), read once per process, not a
  job field, so the stamp did not see it. `scripts/control_replay.py` (this branch) gains `--ctrl-clock-swings N`:
  N != 2 adds `"ctrl_clock_swings": N` to every cell STAMP (never to a job), `make` records `"env":
  {"MTG_CTRL_CLOCK_SWINGS": "N"}` in meta.json; default (flag absent or 2) changes nothing, so every existing stamp id
  is unchanged (`test/control_replay_test.py` passes). AND (a3) writes to its OWN cache dir
  `logs/control-mode/mapping-v4-a3/` (this worktree; freeze.json copied from mapping-v4), so it never writes the
  shared mapping-v4. The launcher `launch_pass_a3.sh` refuses unless meta.json's env and every job stamp agree, and
  exports the value to the batch (`launch.txt` records it).
* **The lever works on the frozen v4 binary** (small lane, 1 thread per arm, `build/scratch/ctrl-followon/
  swings_verify`): the four cells the attack sweep showed moving all move by one round at swings 3: Boars gi 9 (c165)
  6 -> 5, Boars gi 33 (c170) 6 -> 5, Vampires gi 2 (c152) 7 -> 6, Merfolk Turns gi 18 (c215) 7 -> 6. Boars gi 9 round 5:
  swings 2 holds Flinthoof Boar and Zhur-Taa Druid (`rule_mask` 3) and attacks with Ilharg alone; swings 3 attacks with
  all three (`rule_mask` 0) and kills that turn. The binary raises no `[flags]` warning for the variable.
* **Cost estimate:** (a3) = (b)'s scope, and per job (a) / (b) = 1.03x in pass1, so ~(b)'s cost: **~106 core-h
  (~80-150), ~4.5 h at 24 threads** (v1-model plan for (b) was 66.6).
* **Driver** `build/scratch/control-mode/ee_replay_a3/` (copies in `logs/control-mode/ee-v2-a3/`): `chain.sh` (one arm,
  pattern of the v4 chain: make --defer -> launch -> wait on the batch pid then DONE -> ingest -> next pass; ALL_DONE
  when make reports 0 cells; STOPPED on a failed make / launch / pass / ingest; HOLD pauses between passes),
  `launch_pass_a3.sh` (BOX.lock, threads = nproc, MTG_RSS_CAP_GB 36), `waiter.sh`, `readout.sh`.
* **Waiter:** starts the chain ONLY when `ee_replay_v4/ALL_DONE` exists (not on BOX.lock freeing). If
  `ee_replay_v4/STOPPED` appears first it writes `ee_replay_a3/WAITER_EXIT` and exits without launching. If
  `ee_replay_a3/HOLD` exists when ALL_DONE is seen it waits, re-checking every 5 min (coordinator: a double-block rerun of
  (a)/(b) may go first). Stop conditions tested with fake dirs (`ctrl-followon-tools/test_waiter.sh`: STOPPED -> note,
  no launch; ALL_DONE + HOLD -> waits, launches when HOLD goes; nothing yet -> waits; ALL_DONE -> launches); the chain +
  launcher tested end to end on a 2-deck mini scope in the small lane (`build/scratch/ctrl-followon/chaintest`: Boars + Vampires x 4 EE games, 2 threads, scratch lock and cache: pass1
299 cells -> pass2 113 -> pass3 32 -> pass4 make 0 cells -> ALL_DONE, every ingest complete, every stored stamp
carries `ctrl_clock_swings: 3`, `launch.txt` records `MTG_CTRL_CLOCK_SWINGS=3`. The first attempt hit a non-executable
launcher and the chain STOPPED as designed; fixed by `bash $L`. `assemble --ctrl-clock-swings 3` over that cache
assembles 4/4 games; the same assemble WITHOUT the flag refuses ("cell not measured"): a swings-3 cell can never stand
for a swings-2 one).
* **Readout** (`ee_replay_a3/readout.sh`, after both ALL_DONE): assembles (a3) and (a) on ee50 full-only, reports each,
  then `logs/control-mode/ee-v2-a3-compare.py`: E (chain and prefix forms) paired per control game, per gauntlet deck
  E_d paired with se and the decks over 2 se, cell-level kill-round changes, and cpu of (a3) beside (b) and (c).
  Outputs `logs/control-mode/ee-v2-a3-*` in this worktree.

## 3. State (2026-12-03 ~13:40 UTC)

* Waiter **pid 486025** (`setsid`, started 13:24 UTC with MTG_RSS_CAP_GB / MTG_LANE_SLOTS / MTG_CTRL_CLOCK_SWINGS unset,
  so the launcher uses 36 GB), `build/scratch/control-mode/ee_replay_a3/{waiter.pid,waiter.log}`. Markers in
  `ee_replay_a3/`: `WAITER_LAUNCHED` (chain started; `chain.pid`, `chain.log`), `WAITER_EXIT` (v4 STOPPED, nothing
  launched), `HOLD` (touch to keep (a3) from starting / pause between passes), `ALL_DONE`, `STOPPED`, `LAST_PASS`.
  A detached waiter wakes no agent: whoever is active checks these markers.
* After `ee_replay_a3/ALL_DONE` (and v4's): `bash build/scratch/control-mode/ee_replay_a3/readout.sh`.
* If the v4 chain STOPs and is later resumed to ALL_DONE: restart `waiter.sh` (setsid nohup) or run `chain.sh 1`.
