# Wellwisher Elves -- Stage 5 handoff (2026-12-06)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/wellwisher-elves`, branch `wip/wellwisher-elves`.
Ledger with every number: `docs/design/analysis-Wellwisher Elves.md`, section "Stage 5 -- verification".
No jobs running. Scratch: `/workspaces/MagicDeckTester/build/scratch/wwelves/s5/` (A/D/U/O .out/.err/.done; frozen
binaries mtg.A/D/U/O, all from src at b9ebc2c44). Helpers: `logs/wwelves/s5/` (gen_manifest_a.py, gen_manifest_d.py,
run_batch.sh <tag> <manifest> [ENV=..], pairdiff.py <err> <armA> <armB> <block>, gamesum.py <game.json>).
Held-out seeds: std 9401001 + gi, 2HG 9402001 + gi (life 30, opponent_heads 2). Batch job seed for a single game:
`"seed": base+gi, "game_index": gi, "games": 1`. CLI note: `--starting-life/--opponent-heads` are NOT CLI flags
(a CLI repro silently plays std) -- use a one-job batch manifest for 2HG repros.

## Done (commits)
* b9ebc2c44 -- Wellwisher life-tap SOUND fold (WellwisherElvesProvider::RestrictsCollectedActions /
  CollectedActionAllowed; MTG_WWELVES_WELLWISHER_FOLD default ON; human play keeps it) + A/B lever
  MTG_WWELVES_DISCARD_DRAFT (default ON = the draft; =0 = decks/Elves' reading) as heurarm slots appended last;
  unit test added. Full unit suite 4681/4681.
* 8ff025d1d, f37dc8958 -- ledger: 5b, 5c, 5c2, 5i, lever A/Bs, fold, 5f census, 5e oracle diff (in progress).
* decks/Elves byte-identity after the change: std play / 2HG play / d3 / d0 digests all equal the after-gap-fix values.

## Measurements (all paired, d5 b20 = play setting unless noted)
* 5b: std d0 5.1640 (2000) / d3 4.6575 (400) / d5 4.6070 (1000); 2HG d0 5.6010 (1000) / d3 4.9700 (300) / d5 5.0150 (600).
  Paired monotone: d0->d3 std 194 faster/0 slower, 2HG 152/0; d3->d5 std 1/0, 2HG 3/0.
* 5c: all 14 outliers (wt>=7; std 305,369,487; 2HG 137,181,227,267,345,400,401,444,467,569,573) identical at b200,
  b2000 and d8 b0 -> draw/mana-limited (std 487 read: 2-land keep, no third land until T7). No starvation.
* MTG_ELVES_SCALING_PRUNE OFF vs ON: std 1000 0 changed (4.6070 both), 2HG 600 0 changed (5.0150); units ON -1.0% std,
  -0.5% 2HG. Play-identical, slightly cheaper.
* MTG_ELVES_TAP_ORDER OFF vs ON: std 4.6070 -> 4.6230 (OFF 17 slower / 1 faster, t 3.8); 2HG 5.0150 -> 5.0383 (OFF 14
  slower / 0 faster, t 3.8); units ON -2.1% std, -3.5% 2HG. ON's one slower game (std gi 756, ON 5 / OFF 4) recovers
  at d8 b0 with ON (T4). Recommendation: keep both ON; default for this list is the USER's decision (not changed).
* Wellwisher fold ON vs OFF: std 4.6070 vs 4.6080 (OFF 1 slower/0 faster), 2HG 5.0150 vs 5.0217 (OFF 4 slower/0
  faster); units -27.8% std / -30.2% 2HG; cpu -34.7% / -33.9%. No game slower with it. Shipped ON (sound fold).
* 5i shed bound MTG_SHED_WORST vs default: d0 2000 digest-equal; d3 400 digest-equal; d5 std 500 +0.0020 (1 slower,
  gi 98 T4->T5); d5 2HG 300 0 changed. Classification draft vs Elves reading (Pelt rank 1 vs 0): std 1000 and 2HG 600
  DIGEST-IDENTICAL. Axis effectively inert; classification is the USER's call.
* 5c2 leaf_tiebreak_check --gate-cells: 24,000 paired, 1 changed (better), 0 worse -> NO SIGN (binding 0.004%);
  2HG companion 600 win turns identical. Default ON kept; no regressed game for gate 2.
* 5f census (20,480 games, 105,409 decisions): ~13.3k units/0.70 s per std game, ~34.7k/2.1 s per 2HG game; sites
  la_cand 38%, fs_pre 25%; memo holds on tail; 53% ladder warm-up. FINDING: silently dropped trailing activations
  21.9M vs 11.5M fired -- Wirewood Lodge ~97% (Lodge tapped for {C} by the casts, so its untap cannot fire) --
  dead duplicate variants; shared with decks/Elves, engine-level remedy, NOT built.
* 5e oracle: MTG_UNPRUNED std 4 faster/5 slower (2.7x units), 2HG 6/7 (2.2x); MTG_SEARCH_ORDER std 5/2 (net -3,
  1.7x), 2HG 6/2 (net -4, 1.5x). Same games faster under both: std 261,263,397,545 (+199 SO only); 2HG
  1,36,65,82,125,316 -> a cast-ORDER coverage gap.

## Remaining, in order
1. 5e: one pooled batch of the 11 oracle-faster games with the DEFAULT engine at d8 b0 (line deleted vs budget) and
   with MTG_FULL_DEPTH=1 MTG_FD_ORACLE=1 at d5 b20 (fd-diverge?); read their orderings (MTG_ORDER_TRACE=1, gamesum.py
   on a --log-dir run), derive the order rule, encode in the provider (WellwisherElvesProvider if list-specific; the
   base moves Elves too) behind a lever, held-out with/without A/B std + 2HG, d8 b0 of every slower game. Cast order
   is USER-owned: report, do not adopt silently.
2. 5g: `GAMES=300 SEEDS="2002 3003" scripts/mine_heuristics.sh "decks/Wellwisher Elves/Wellwisher Elves.cod"` (under
   flock, MTG_RSS_CAP_GB=16; gauge rate, then scale), read ORDER/INCLUSION rules against step 1.
3. Optional 5f: size the Wirewood Lodge dead-variant waste (engine-level; measure Elves too).
4. Final report to the coordinator. Push only wip/wellwisher-elves (never the shared branch / queue).

## USER rulings (VERBATIM)
* "There might be some logic in common with the other elf deck. I'll let you figure out how best to reuse that. Maybe it
  would be preferable to have some shared baseline code rather than just inheriting one from the other. That way it would
  be obvious if you are changing both. The shared baseline could either be a parent class they share or shared functions,
  whatever you find more useful."
* "The approximate idea of the discard heuristic is probably okay, but we will likely need to make some tweaks, at the
  minimum for new cards."
* (Name) "Wellwisher Elves"; the deck owner likes lifegain, so at least one or two lifegain cards are likely to stay.

## Open USER decisions
1. Provisional deferrals (Perfect end-step window; Perfect x Lodge second token; Dwynen reach; Pelt dies half).
2. Inherited policies as this list's default: scaling-sink rule (play-identical, -1% units) and tap order (better and
   cheaper) -- recommend both ON; discard buckets + draft classification (measured inert; draft vs Elves reading identical).
3. (FYI, not a decision) Wellwisher life-tap fold shipped ON as a sound fold; human play keeps the activation.
