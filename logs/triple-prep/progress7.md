# Triple Triad -- progress 7 (Claude agent #7, 2026-12-14)

S = `/workspaces/MagicDeckTester/build/scratch/claude-triple-fold`; this agent's files are in `S/rb/`.

## CI (done)

- Windows run 49158860520 (23d444515) failed 1 case: "Aura cast legality: a land Aura's named host must still be a
  legal target". Root cause: the TEST put name-only stub Cards (PhAp) on the battlefield; `Card::IsLand()` reads the
  Card's own `m_type_mask`, which a stub leaves 0, so LegalEnchantTargets' land arm saw no land. Not
  platform-specific: the Linux 5186/5186 run predated the test (the 18:29 mtg-test binary holds 5186 cases and none
  matches the filter).
- Fix 6c7cfe1ff (test-only, follow-up commit; squash into 651a6de4d when C2 lands alone): the battlefield holds the
  database Card, as Make1475 does. Linux: the file 3/3 cases, 64/64 assertions; full units 5189/5189 PASS
  (`S/rb/unit7.log`, `S/mtg-test-6`). Windows CI run 49166361443: success.

## chain6 verdicts (done 00:53 UTC)

- Identity (T' = S/mtg-Tp1): 30 non-Triple FAIL keys, all edf / extraturns / merfolkturns / dragonstorm.
- SUBSET with GEN5 (origin + C1..C5): keys=30, differing=5 -- all searched merfolkturns rows
  (smoke d3/d5 s1001, regression d3 s2002, d5 s2002, d5 s3003). Target was 0. Determinism control (same 5 keys
  rerun with S/mtg-Tp1): `S/rb/ctl7.sh` -> `S/rb/subTp1ctl/cmp.txt` (vsTp1run = self-consistency, vsGEN5).
- G' (S/mtg-Gp, tip src = 724a37eaf:src, the general budget-scope fix) vs T': 797 jobs, 0 digest diffs; units
  990,826,367 -> 990,850,980 (+0.002%); cpu +0.8% (contended box). Outcome-neutral on the whole suite.
- UNIT at the tip: 5189/5189 PASS.

## merfolkturns C3 d0 slower games (done)

Six slower d0 games: smoke gi121 6->7, gi146 5->6, gi402 5->6; regression gi228 5->6, gi462 6->7, gi739 5->6.
- Repro form `seed=base+gi, game_index=gi, games=1` reproduces every d0 turn on both binaries (`S/rb/mf8/`).
- d8 b0: O and G' play the IDENTICAL game (same digest) in all six: 5,5,5,5,6,4. All recover.
- Mechanism (logs `S/rb/mf8/logs/{O,Gp}-<gi>`, `div.py`): every divergence comes right after Emperor Mihail II
  resolves (it makes Merfolk castable from the library top, so C3's TopSpellNewlyPlayable re-decision fires in
  main 1). At d0 that re-decision is the depth-0 runner (the permitted D0Runner greedy), and its second main-1 pass
  does more pre-combat: it moves Lightning Greaves from Mihail to Dockhand before combat (Mihail loses haste,
  damage 4->1: gi402, gi228, gi739), activates an X=0 tap ability on an attacker (gi146 Tidal Warrior 2->1,
  gi121 Merfolk Sovereign 6->4), or casts the top Dockhand pre-combat with the mana origin spent on Wanderwine
  Prophets in main 2 (gi462). All beyond-horizon greedy; none reaches a searched game.

## 8-game check (done)

G', d5 b20, --threads 2, seed 1: 8 games, 6 won, 2 unwon (gi1 seed 2, gi5 seed 6), avg 7.375 (unwon = max+1),
4:12 wall, 3.11 GB peak RSS. SLOW-GAME: gi0 145 s 3,994,752 units (same unit count as the s1 gi3 repro); gi7 120 s
9,137,549 units; gi1 62 s 527,063 units (unwon).

## Running / queued (at 01:32 UTC)

- `S/rb/ctl7.sh` (box lock): determinism control; marker CTL7_DONE in bisect.log.
- `S/rb/vlazy7.sh` (box lock): MTG_PB_LAZY_CANDS_VERIFY=1 on s1 gi3 d5 b20, cap 18; out `S/vlazy7.{out,err}`.
- `S/rb/cost7/run.sh` (box lock): ONE pooled batch, Triple (d3 b10 30 g s2002; d5 b20 30 g s2002 + 30 g s3003, no
  profile) + Hinata's exact regression rows (d3 b10 75; d5 b30 150 s2002 + 150 s3003), G' binary, MTG_PGO=0,
  cap 20, 12 threads. Gate: ms/game per (depth,budget), largest per deck, <= 3x Hinata (cache: 5748 ms/game ->
  17,245). Marker COST7_DONE.
- `S/rb/cen7/run.sh` (lane, 1 slot): MTG_TURN_CENSUS on the four costly games (s8 g7, s1 g0, s2 g1, s6 g5);
  status `S/rb/cen7/status` (CEN7_DONE). Analyse with scripts/turn_census.py rank/explain.
- Release rebuild of mtg + mtg-analyze in the worktree (lane): `S/rb/build7.log` -- for analyze_deck.
