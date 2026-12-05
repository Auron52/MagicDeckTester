# Keep Mana m2 deferral + bucket amendment -- HANDOFF 3 (2026-12-05, ~22:50 UTC)

Worktree `.claude/worktrees/keepmana-m2`, LOCAL branch `keepmana-m2`. NEVER push (subagents never push).
Earlier: `logs/keepmana/m2-handoff.md`, `m2-handoff-2.md`, brief `m2-3-brief.md` (all binding). CPU: cores 0,4,5 only
(`taskset -c 0,4,5`, `--threads 3`, `MTG_BUILD_JOBS=2`, NO `nice` -- it starved build5 against the batch). Scratch
`$S=/workspaces/MagicDeckTester2/build/scratch/kmm2`. No jobs of mine are running.

## Commits (keepmana-m2, local)
- `aaa0df2c5`, `7a827ac9e`: m2 deferral WIP (handoffs 1-2).
- `6643fe5ca`: bucket amendment, heurarm `KEEPMANA_BUCKETS_AMEND` / `MTG_KEEPMANA_BUCKETS_AMEND`, DEFAULT OFF (USER
  owns the flip), 5 new unit test cases.
- `875f7e3a8`: docs -- `docs/design/keepmana-m2-defer.md` section 5 (A/B table, d8 b0 table, cache leak) and
  `docs/design/keepmana-provider.md` section 1a (bucket amendment + its A/B) + a pointer in section 2.

## Validation done (binary 6643fe5ca unless noted)
- `mtg-test -tc='*Keep Mana*'`: 38/38. Full `mtg-test`: 4589/4589 cases, 3,774,619 assertions.
- `test/scenarios.sh`: 698/698.
- Smoke (`THREADS=3 MTG_PGO=0 taskset -c 0,4,5 bash test/regression.sh --smoke` -- note `--smoke`, not `smoke`):
  rc=1, exactly the known pre-existing movers: gods d0/d3/d5, gods2hg d5, cyclone d5 s1001. Nothing else moved.
  Not accepted (not ours to accept).

## m2 deferral (part A)
- Pilot (24 g/shape, A vs base): units 1.009x / 1.030x / 0.998x -> no probe remedy needed.
- Five-arm A/B (`$S/ab/`, 150 g/shape; table in keepmana-m2-defer.md section 5). Units vs base:
  A+U 0.967x / 0.993x / 0.989x; B+U 0.965x / 0.964x / 0.995x (d3 / d5 / 2HG). Avg win turn vs base:
  A+U -0.040 / -0.027 / +0.007; B+U -0.040 / -0.020 / -0.013. Slower games A+U 10, B+U 8; play-moved 408 vs 269/450.
  A and B alone: flat or slightly worse -- the untappers carry the gain.
- Recommendation (units first, then win turn): B+U. BUT neither passes the d8 b0 bar yet.
- d8 b0 of every A+U / B+U slower game (`$S/bk/pool.out`, logs `$S/r8log/`): unrecovered
  B+U: d3 gi11, gi148 (DIFFERENT KEPT HAND -- the mulligan's bottom playouts run with the lever on), d3 gi14 (same
  hand, NO Omnath so no deferral turn; from identical state B+U cracks Myriad Landscape after combat T6, the shuffle
  changes draws, unwon), d5 gi100 (same hand; T4 base plays Breeding Pool + Awakening in main 1, B+U plays Myriad
  tapped + Awakening after combat -> a mana short, no T5 Emrakul; B alone not slower).
  A+U: d3 gi11, gi148, gi133 (unwon), d5 gi74, gi100. Not inspected: A+U gi133, d5 gi74.
- CROSS-JOB CACHE LEAK (a defect, owed): base on the new binary vs pre-change binary 88/90 identical; the 2 mismatches
  are identical in isolation. On one thread, a base game played right after the SAME seed under A+U spends 163,714
  units instead of 163,514 (same play); after a different seed, or a base game, it is exact. Some cross-game,
  state-keyed cache does not fold the m2 levers (per-job heurarm arm) into its key. Repro manifests:
  `$S/idchk/m2.json` (au g17 then base g17, `--threads 1`). Candidates not yet checked: whatever survives a job change
  on the worker (engine rebuilt per job; FSLineCache pool / plan cache / xturn cache). Fix = fold the arm (or these
  levers) into that key, or clear on job change.

## Bucket amendment (part B) -- rules encoded per the USER (all quotes below)
- A/B (`$S/bk/`, 200 g/shape, d3 s87001 / d5 s88001 / 2HG s89001): -0.005 / -0.005 / 0.000 avg win turn; faster 1/1/0,
  slower 0/0/0; play-moved 7/7/13; units 1.002x / 1.006x / 1.014x (not separated from the leak). No d8 b0 owed.
- Lever-off binary is base-identical (isolated gi14 replay matched).

## What remains, in order
1. Root-cause d5 gi100 (B+U): why the search prefers Myriad (tapped) + Awakening in the tail over Breeding Pool +
   Awakening at T4. Replay: `env MTG_KEEPMANA_M2_DEFER_OMNATH=1 MTG_KEEPMANA_M2_DEFER_UNTAP=1 $S/bin/mtg-new2
   "decks/Keep Mana/Keep Mana.cod" --profile "decks/Keep Mana/Keep Mana.profile.json" --depth 8 --budget-ms 0 --seed
   85101 --game-index 100 --games 1 --log-dir ...` (base: drop the env). Check whether the Pool line's tail is scored
   as played (bank / retained pool / Omnath power with Awakening deferred).
2. d3 gi14 (B+U): the T6 post-combat Myriad crack from a state identical to base. Seed 84015, gi 14, `--ignore-play-profile`.
3. A+U d3 gi133 and d5 gi74 (not inspected).
4. Kept-hand games (gi11, gi148): the bottom playouts see the lever; report to the USER as a mulligan interaction, not
   an in-game loss.
5. The cache leak above.
6. Then rerun the d8 b0 checks for the slower games and report A+U vs B+U to the USER.

## USER quotes (verbatim, all binding)
- 2026-12-04: *"We could try just putting the Eldrazi and Eldrazi search in main 2 all of the time or exactly when
  Omnath might need it, but I guess even that has some potential issue with Omnath + Simic Growth Chamber. Still
  potentially a solid way to handle this without any significant increase in the search cost."*
- 2026-12-05: *"I think we should be doing the main 2 thing I mentioned since Omnath likes to be able to attack with
  power."*
- 2026-12-05: *"Arguably we could even put the untappers in main 2."*
- 2026-12-05: *"Simic Growth Chamber is the only difficult one because the blue will be wasted. If we need the mana for
  later and don't have lethal we should keep it up. Otherwise we can tap."*
- 2026-12-05: *"So, to be clear reducing its cost by reducing the cost of search is a great thing, because it helps
  everywhere. What I don't want to do are changes that only impact the performance before the mulligan profile."*
- 2026-12-05: *"We just need to find a way to avoid heavy cost there, and in theory that should be possible if we are
  smart about it."*
- 2026-12-05: *"Since we are splitting items that go in one and the other phase."*
- 2026-12-05: *"2. Either are fine, but I think we should include the untappers and eldrazi there whenever we do main
  2."* (candidates A+U and B+U; base / A / B are controls)
- 2026-12-05 (buckets): *"I would keep a singletone Eye over quite a few things. It can even help with mana, so it
  should fill that bucket when we are doing okay on mana, but it probably should not be prioritized over a singleton
  Emrakul. We only need 2 untappers generally."*
- 2026-12-05: *"Also, I wouldn't deprioritize Myriad landscape unless we have a fair amount of mana out. When it is
  earlier the card is pretty strong."*
- 2026-12-05: *"For Eye of Ugin I would still try to have at least 5 non-eye lands, but I guess that means that our
  6th could be eye."* (coordinator's encoding: Eye fills a land slot only when non-Eye lands in play + non-Eye lands
  kept ahead of it >= 5; it does NOT rank first among lands)
- 2026-12-05: *"1. Awakening should actuallly be top priority and kept over Wilderness Reclamation, since it gives 2
  additional taps. The Myriad Landscape adjustment seems okay unless we are lacking in untappers. In that case I would
  keep it as-is to fetch more mana."* (encoding: Awakening > Reclamation, quota 2 net of play; Myriad early-first
  while in play + in hand untappers < 2, last only at 5+ lands with the quota filled)
