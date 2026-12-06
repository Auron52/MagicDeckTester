# WP14a handoff (EE Wave-spend valuation + A5 tutor arms + A6 cast-order draft), 2026-12-06

Branch `wip/duel-wp14a` (worktree `.claude/worktrees/duel-wp14a`, base origin/wip/duel-wp3 13089742e). Code commit
985406f87, docs commit on top of it (see `git log`). Scratch: `build/scratch/duel/wp14a/` (bin/mtg frozen, old/ new/
ident/ rep/, setup.py, ab_loop.sh, analyze.py).

## Done
- **Wave returns (VERIFY8 SEARCH-QUALITY).** `DuelChannel.h/.cpp`: `t_leaf_wave_left` (permanent counter price) is
  deleted and replaced by `t_leaf_waves` (`LeafWave{left, held}`). `DefenderLeaf` races each Wave's held creatures back
  at attacker turn c+1 (c = counters left; 0 = fading sacrifice at the next upkeep, CR 702.32a / 607.2a). It scores the
  better of two future policies: HOLD (no more spends), or SPEND (c-1 at the next combat, after which the Wave dies, so
  everything is back at turn 2). `ChumpAwareTurns` takes a per-attacker `from` turn.
  Functions touched: `ChumpAwareTurns`, `DefenderLeaf`, `SearchWaveBlocks` (new optional `waves` arg; W is paid by the
  first Waves first), `LookaheadOpponentCombat` (passes the Waves; Wave exiles are PARKED linked to the paying Wave
  through `ParkLinked`, no longer erased, so EE's rollout returns them at the fading sacrifice), new `LeafWavesOf` and
  `ReturnStatsOf`. In `DuelRunner.cpp`: `RespCtx::wave_all` (spent Waves included), `ReadResources`, new
  `RespLeafWaves`, `CombatResponse`, and `BlockHook` (the plain block search also sees spent Waves' returns).
  WP4's exile-link code (`Given::linked`, Diff ~:363) is untouched.
- **A5 arms:** `duelhook::t_ee_tutor` (manifest `ee_tutor` off|after|ahead, default off). EE `TutorCandidates` adds
  Oblivion Ring plus a second Parallax Wave. They are appended (after), or placed ahead of the goldfish list when the
  opposing creature power is >= 3 (ahead).
- **A6 draft:** `duelhook::t_ee_cast_draft` (manifest `ee_cast` generic|draft, default generic). The draft is
  `EnchantedEveningProvider::CastOrderRank`: mana Auras (Wild Growth, Utopia Sprawl) rank 1, then Exploration rank 3,
  then the generic order for everything else.
- Tests: units 4493/4493 (3 new or rewritten Wave tests in test_duel.cpp; the lookahead test checks the parking).
  Goldfish and control identity vs WP3: 20 jobs (wp1/ident/gf.json) byte-identical.

## A/B (EE = side A; opponents have keep tables, EE has none -- state this beside every anchor comparison)
W = WP14a binary vs OLD = WP3 binary. Paired on identical jobs; the 10-deck x 90 OLD games come from wp3/ab, and the
4 extra decks x 60 were run fresh in wp14a/old.
| deck | n | OLD | W | d | se | +/- |
|---|---|---|---|---|---|---|
| critter | 90 | .244 | .356 | **+.111** | .043 | 13/3 |
| elementals | 90 | .311 | .444 | **+.133** | .036 | 12/0 |
| giants | 60 | .650 | .717 | **+.067** | .032 | 4/0 |
| stompy | 60 | .200 | .233 | +.033 | .047 | 5/3 |
| dragons | 60 | .550 | .567 | +.017 | .044 | 4/3 |
| antilife | 90 | .178 | .189 | +.011 | .011 | 1/0 |
| pd | 90 | .533 | .544 | +.011 | .025 | 3/2 |
| burn, cyclone, modernrwburn, onedropburn | 90 each | | | 0 | | |
| merfolk | 90 | .311 | .300 | -.011 | .040 | 6/7 |
| creature_giving | 60 | .700 | .683 | -.017 | .038 | 2/3 |
| spirits | 90 | .411 | .389 | -.022 | .035 | 4/6 |
| **ALL** | 1140 | .325 | .348 | **+.024** | .008 | |
CPU (job `cpu=` field; OLD and W ran in different batches, so indicative only): W/OLD = 0.89x.

Arms vs W (same batch, 9 decks x 60 = 540 each):
- TA (O-Ring + 2nd Wave appended): ALL -0.002 (se .009). critter +.050 (.028), creature_giving +.033 (.023),
  cyclone -.050 (.028), dragons -.033 (.033). 127/540 games moved. CPU 1.01x.
- TH (ahead under a visible threat): ALL -0.006 (se .011). critter +.050 (.037), creature_giving +.050 (.037),
  cyclone -.050 (.028), dragons -.067 (.040). 192/540 games moved. CPU 1.11x.
- CO (A6 draft): ALL 0.000. 20/540 games moved (digest), 0 winner flips. CPU 0.96x.

## Replays (build/scratch/duel/wp14a/rep, log on, both binaries; all reproduce the A/B winners)
- critter e002_g04n (+): OLD drains the Wave at round 5 (exiles Heliod and Daxos, 0 counters left). The Wave is
  sacrificed, everything returns, and EE dies at round 6. W keeps 3 counters at round 4 and wins at round 7. This is
  the VERIFY8 mechanism.
- elementals e000_g15 (+): OLD never spends and dies at round 4. The permanent price valued 5 held counters as 5
  biggest attackers gone forever, so it HELD. W exiles 2 at round 4 (3 left) and wins at round 8. The old price also
  erred in the other direction (over-holding).
- merfolk e005_g16 (-): OLD exiles 3 lords at Merfolk's round 4 (2 counters left) and wins at round 9. W shows NO
  response there: BlockHook ran its own search (the `[duel-block]` line, `tier=0`), which happens only when
  CombatResponse returned early, so `r->wave_left` was 0 at that combat. Either W's EE spent or lost the Wave's
  counters earlier (its own turn or end step: a main-phase or sweep choice the new leaf/lookahead changed), or the Wave
  was missing. Lethal 13. NOT YET ROOT-CAUSED. **Next step:** replay it on the new binary with the game log, and diff
  EE's round-3/4 actions and the Wave's counters against OLD.

## Remaining, in order
1. Root-cause merfolk e005_g16 (above). If it is a defect, fix it, re-run the W arm on merfolk/spirits/creature_giving.
2. Integrate into base9 (feature/control-mode line) with WP4. Conflicts expected only in DuelChannel.cpp/DuelRunner.cpp
   near the Wave code.
3. USER decisions (A5 arms, A6 draft): numbers above; nothing is adopted. Defaults stay off.

## USER rulings (verbatim)
- A5: "If there are no significant threats out I might not do it, but we can try both options. It is possible that
  sometimes preparing for a threat is the right move"
- A6: "We should make a better cast order for EE when we can, but otherwise that seems reasonable. I don't think we
  need much of a fancy order for EE, but the land enchantments do need to be first."

## Running jobs
None. The A/B chain is finished (wp14a/ALL.DONE), and the replays are finished.
