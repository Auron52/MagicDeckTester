# Analysis ledger -- Shades

Worktree: `.claude/worktrees/shades` (`wip/shades-analysis`), started 2026-12-14 from shared
`4d80121b3`. The deck file was copied from the primary checkout's untracked
`decks/Shades/Shades.cod` (the original is left in place).

Deck (60): 4 Nirkana Revenant, 4 Crypt Ghast, 3 Gauntlet of Power, 2 Liliana of the Dark Realms,
4 Dark Ritual, 4 Exsanguinate, 1 Diabolic Tutor, 2 Increasing Ambition, 1 Sol Ring, 2 Phyrexian Arena,
4 Wayfarer's Bauble, 2 In Garruk's Wake, 3 Myriad Landscape, 2 Thoughtseize, 1 Hymn to Tourach, 21 Swamp.

Plan of the deck: mono-black Swamp mana doubling (Crypt Ghast / Nirkana Revenant "whenever you tap a
Swamp for mana, add an additional {B}", Gauntlet of Power on black, Liliana's -6 emblem) into a large
Exsanguinate; Nirkana's {B}: +1/+1 is a second mana sink; extort drains per spell.

## Checkpoint (update after every milestone)

- 2026-12-20 ~13:00 UTC (coordinator): `_prgw` (rollout game cache widen-on-store) is now the DEFAULT, on
  wip/shades-prgw 99c9286de (header src/ai/RolloutGameCacheStore.h, test/unit/test_rgc_widen.cpp; `MTG_RGC_WIDEN=0` or
  arm key `_xrgw` restores first-store-stands for A/B) + d13884590 (sparse-heuristic-ladder.md section). Old-vs-new
  binary identity: 1400/1400 digests + units. Held-out A/B, 7 decks x 2000 paired games (seeds 31405000..31435000,
  profile+keep+sidecar; Shades forced sparse as E.8): 1 earlier / 0 later, net -1, units 0.9984x pooled, no deck > 1.0x
  units (Beasts, Maze's End, Merfolk Turns, Storage Lands, Treefolk, Walls all 0/0; Shades sparse 1/0, s31435000 gi49
  T7->T6). No slower game, so no d8 b0 replays needed. Full smoke: 310 pass, 1 moved key storagelands_smoke_d5_s1001
  (score 5.9250 unchanged; gi31 plays differently, still T7; attributed to the change by an `_xrgw` replay) -- accept at
  landing; regression may move Storage Lands keys. Pass-2 price: `_pbadd` (c1x6 + price) REJECTED (0 earlier / 7 later,
  1.0113x units; kept on backup/prgw-pbadd-rejected 74e624ab5). With `_pbc`, the start-gate overestimate is not where
  sparse Shades loses; mechanism A is two-way noise. NEXT: land play batch + `_prgw` in one push_queue batch, then the
  pooled Shades ladder comparison (live / sparse / sparse aspiration-off / emul / sparse at emul cost) for the USER.

- 2026-12-20 ~06:10 UTC (play-batch agent): PLAY BATCH DONE on wip/shades-analysis (Stage 5f part 11). Commits:
  6a58957ba fold re-applied, a241c27aa the USER's discard order, 04ca5ee9b fold fix (the A/B found the fold folding
  "Dark Ritual + Bauble" whose ritual pays the Bauble's crack; kept hands identical in all 10 losers), bddc44b32 smoke +
  regression GT. Held-out 600 (seed 23310000+i, gi 5000+i, d5 b20, keep table): new vs committed tree 3221 vs 3221 (net 0;
  3 slower / 3 faster, all 3 slower recover at d8 b0), units 0.972x; the discard order alone moves 1 game in 600 (+1).
  SOLVE_CHARGE_W at play settings vs live: W=16 +3 turns (t +1.73) at 0.956x CPU; W=4 +9 (t +2.73) at 0.834x CPU -- a
  TRADE, USER's call (rec.: leave uncharged). Tiers: 1 slower (smoke d3 gi13, recovers at d8 b0), net -1. Overnight GT left
  for the periodic run. Not pushed to the shared branch (parent lands).
- 2026-12-20 ~04:00 UTC (play-batch agent, wip/shades-analysis): 1+2 COMMITTED, A/B RUNNING. 6a58957ba re-applies the
  wasted-ritual fold (MTG_SHADES_RITUAL_WASTE_FOLD, default ON); a241c27aa is the USER's cleanup discard order
  (MTG_SHADES_DISCARD_KEEP, default ON; it REPLACES the generic highest-MV shed -- Shades had no discard rule; Stage 5f
  part 11 below). Both read through heurarm slots so the arms pool. Unit tests 85/85 (mini-link). Flags-off new binary
  vs the committed tree's binary: 32/32 digests identical. RUNNING: one pooled batch, 5 arms x 600 held-out games
  (seed 23310000+i, gi 5000+i; 400 std + 200 2HG; d5 b20, profile + keep table): base (both off), fold only, new,
  new + SOLVE_CHARGE W=16, new + W=4. Output build/scratch/shades/playbatch/ab5.{out,err}, DONE marker ab5.DONE;
  analysis logs/shades/playbatch/abstat.py. Next: slower games (kept hand fixed for the fold), smoke + regression
  --deck=shades,shades2hg, d8 b0 on every slower game, accept GT.
- 2026-12-20 21:10 UTC (coordinator): POOLED LADDER COMPARISON DONE (one `mtg --batch`, 112 jobs / 56,000 games, 12
  workers 12/12, Release binary of b4e368a4e = `_prgw` default; d5, profile + keep table, max_turns 8; E.8's seeds
  7705000.. x8 + FRESH 32005000.. x8, 500 games each; spec logs/shades/ladder/mk.py, report logs/shades/ladder/report.txt,
  scratch build/scratch/shades/ladder/). Paired vs live, net turns (earlier/later), units / live; pooled 8000 games:
  sparse -4 (7/3) 0.973x | sparse `_xrgw` 0 (7/7) 0.977x | sparse aspiration-off 0 (0/0, = live) 0.999x |
  emul -22 (56/33) 1.060x | sparse b22 -22 (26/5) 1.024x | sparse b24 -29 (36/8) 1.071x. Halves: sparse -4 on E.8 seeds
  (5/1), 0 on fresh (2/2). `_prgw` turns E.8's net +1 into -4 (s7715000 gi91 recovered).
  d8 b0 recovery of every slower sparse/b22/b24 game (8 distinct): 6 recover; s32005000 gi88 (live T6, sparse T7) and
  s7705000 gi122 (live T5, b24 T6) do NOT -- but LIVE at d8 b0 is ALSO T7 / T6 (single-game repro, d5 b20 reproduces
  the batch): the deeper unbounded search is worse than d5 b20 on both games for every arm, so the live turn is a
  budgeted tie-break outcome, not a ladder loss. Owed: root-cause why d8 b0 < d5 b20 on those two games (likely the
  no-win tie-break, docs/design/shades-t1-nowin-tiebreak.md). USER decisions: (a) sparse at 20 ms (better AND cheaper:
  -4 at 0.973x; gi88 the one non-recovered later game, which live's own d8 b0 shares); (b) a budget setting (b22 dominates
  emul: same -22 at 1.024x vs 1.060x and 5 later vs 33; b24 -29 at 1.071x) -- a settings trade. Defaults: unchanged.
- 2026-12-20 03:40 UTC (coordinator): E.8 RESIDUAL LOSER ROOT-CAUSED (agent; replays on the frozen PGO binary, src
  9e8274ee = cc705f267; traces logs/shades/e8/traces/, raw + variant arms build/scratch/shades/e8/). All 5 moved games
  reproduce; all 3 slower recover at d8 b0 (gi216 T4, gi91 T5, gi117 T5 = live). Two mechanisms, both from the sparse
  ladder's default aspiration:
  - A (2 later / 2 earlier, net 0, noise): `_pabc` prices pass 1's cache hits, the start gate estimates pass 2 at
    (c1+price) x 6 and refuses it; live sees a cheap pass 1 and runs pass 2. In all 4 games pass 2's estimate EQUALS pass
    1's (arms commit different equal-estimate lines). s7715000 gi216 T4->T5 (T2 Diabolic Tutor: Exsanguinate vs
    Nirkana), s7755000 gi117 T5->T6, s7705000 gi311 T8->T7, s7765000 gi8 T8->T7. `_pbc` recovers 216/117 but loses
    311/8: not a fix. No change.
  - B (1 later, a REAL defect): s7715000 gi91 T5->T6. Sparse's bounded T2 passes store "no win by T5" in the
    game-persistent rollout cache; `rgc::t_map.emplace` (TurnSolver.cpp ~127968) keeps the FIRST answer under a key, so
    the narrow no-win shadows the wider T3 query (11,361 units, Liliana win 6 vs live 2,653 units, Gauntlet win 5).
    MTG_P17_ISOLATE=1 makes both arms identical (T6). The widen-on-store fix exists behind `_prgw` (rgc::WidenOn ~126622;
    docs/design/sparse-heuristic-ladder.md 2026-11-25), never made default. With `_prgw`: gi91 back to T5, the other 4
    unchanged -> net 0 on the moved games.
  - Recommendation: make `_prgw` the default under bounded passes (engine-wide play change, held-out A/B; it is part of
    the sparse-ladder package awaiting the USER's Gods decision in sparse-heuristic-ladder.md); confirm on Shades with
    one pooled batch live / sparse / sparse+_prgw on the E.8 + fresh seeds when the box is free. Shades sparse adoption
    = USER's call (E.8 bar net <= 0 not met as measured; the one losing mechanism is the _prgw defect).
- 2026-12-20 03:20 UTC (coordinator): VALUE LEAF DONE 03:15 UTC (valueleaf.sh exit 0, FROZEN cc705f267). Windows CI
  for cc705f267 GREEN (run 50540237245, 1h11m). NOTHING ADOPTED: decks/Shades unchanged (no sidecar; the bare heuristic
  ladder stays live). Phase E, 8 seeds x 1000 paired games vs live (5.32325):
  staged leaf -0.00312 t (t -1.96) at 1.465x units; nlesc -0.00250 (t -1.38) at 1.471x; emul ladder -0.00550 (t -4.08)
  at 1.073x; nlfit +0.01100 (t +5.45, worse) at 1.068x. E.5 rule: every better arm costs more = a TRADE, USER's call
  (asked; default = leave as is). Staged model: logs/eval/Shades.value.STAGED.json; shapes in logs/vlq_shades/.
  C0 calibration: K=none (1-ply leaf everywhere). C.5 CLEAN. E.6/E.7 skipped (no live leaf). E.8 sparse ladder NOT
  adopted: net +1 turn over 4000 games (t +0.45; 2 earlier / 3 later: s7715000 gi91 T5->T6, gi216 T4->T5, s7755000
  gi117 T5->T6) -> RESIDUAL LOSER, owed root-cause (USER 2026-11-17 rule). NEXT (one batch, then land): re-apply the
  wasted-ritual fold (0d4eac083), the USER's cleanup discard order, the SOLVE_CHARGE_W play-setting A/B; E.8 root-cause.
- 2026-12-19 21:15 UTC (coordinator): LANDED cc705f267 on phase-1-2-deck-analyzer (full smoke 311/311 passed, makespan
  119 min; check_gt_logs 1798/0/0; lease held 19:06-21:11). Windows CI run 50540237245 watched in background
  (logs/shades/ci-5054.log). VALUE LEAF STARTED 21:11 UTC: `valueleaf.sh run decks/Shades`, PID 1949481
  (logs/shades/valueleaf.pid), log logs/shades/valueleaf.log, queue logs/vlq_shades (fresh; FROZEN at cc705f267,
  src-tree 9e8274ee25dc, PGO engine). Next slow-box join not before 01:11 UTC 12-20. After the leaf: the wasted-ritual
  fold + the USER's cleanup discard order + a SOLVE_CHARGE_W play-setting A/B (one batch).
- 2026-12-19 ~19:20 UTC (coordinator): LANDING IN PROGRESS. push_queue join -> at the HEAD at once; branch already on
  origin/phase-1-2-deck-analyzer (63 ahead, 0 behind; no rebase). landing_scope: SCOPE full (CMakeLists.txt). Running
  under `push_queue.py hold` (PID in logs/shades/land-hold.pid, log logs/shades/land-hold.log):
  logs/shades/land-validate.sh = check_references_safe, Release build (MTG_BUILD_JOBS=4, heavy.lock), full smoke
  (MTG_PGO=0), check_gt_logs; outputs logs/shades/land/{refs,build,smoke,gtlogs}.log and RESULT. On "smoke rc=0":
  `python3 scripts/push_queue.py land`, then gh run watch (--interval 60) on the pushed run, then
  `bash scripts/valueleaf.sh run decks/Shades` alone (PID waiter + 2-hourly cron). On a smoke failure (another
  deck moved by the branch's engine fixes): `push_queue.py requeue`, attribute, fix, re-join.
- 2026-12-19 19:15 UTC (coordinator): KEEP TABLE ADOPTED on wip/shades-analysis (208748162; overnight FULL-set resize
  accepted profile-absent in 4fd8d8788). With the table every Shades case is faster (d5 -0.2..-0.3 t, d0 -0.55 t);
  keep_adoption_attribution 0 unexplained in all 3 tiers x {shades, shades2hg}; GT accepted, check_gt_logs 1798/0/0.
  Table committed gzipped (.profile.json.gz, .raw.json.gz); uncompressed + journals backed up in
  logs/shades/artifact-backup/run5-20261219T1440/. NEXT: push_queue join -> lease: rebase, Release build, scoped
  smoke (MTG_PGO=0), land, CI watch; THEN valueleaf.sh run decks/Shades. WIPE_NEVER log replay dropped (needs an
  instrument build; the USER's ruling already settles the rule) -- offered to the USER.
- 2026-12-19 17:40 UTC (coordinator): MULLGEN RUN 5 DONE, VALIDATION PASSED 17:28 UTC (exit 0). Gen complete 12:42 UTC
  (K=15, 79,982 entries, bottoming_enabled, 86,070 sub-cells). Keep A/B (static vs exh, d5 b20, early stop at 4 pairs):
  -0.3053 t (se 0.0150, 4/4). Confounded bottoming A/B (lookahead vs table): -0.1288 t (se 0.0071, 4/4); table
  bottoming costs ~1/10 the CPU (1.8M vs 16.5-19.0M ms per 1000 games). mullgen's visibility regression: searched
  faster 127 / slower 59, d0 faster 347 / slower 157 (GT not accepted). Artifacts backed up:
  logs/shades/artifact-backup/run5-20261219T1440/ (cmp-identical).
  - ADOPTION step 1 RUNNING: overnight rows resized to the FULL set (d5 4x425, shades2hg 4x100; uncommitted edit to
    test/regression_cases.sh); keep table set ASIDE to logs/shades/adopt-hold/ (profile + raw); running
    `regression.sh --overnight --deck=shades,shades2hg` with the profile ABSENT (PID in
    logs/shades/adopt-overnight-absent.pid, log logs/shades/adopt-overnight-absent.log). Next: accept it, restore the
    table, smoke + regression + overnight with it, keep_adoption_attribution, accept, commit, push queue.
- 2026-12-19 ~02:30 UTC (coordinator): USER (verbatim): "Okay, please plan to run the value-leaf after the keep table is
  validated, adopted and pushed, though I may choose to redirect you at some point." PLAN after mullgen VALIDATION
  PASSED: (1) read the validation / A/B output; (2) replay the two WIPE_NEVER-slower rollouts with logs (small);
  (3) adoption per regression-testing.md "Sizing a deck's overnight rows": resize shades/shades2hg overnight rows to the
  FULL set (>= Hinata's play-row counts), run + accept them with the profile ABSENT (copy the profile aside, never
  delete), restore it, then smoke + regression (+ the overnight shades rows) with the table, keep_adoption_attribution,
  accept GT, check_gt_logs; (4) commit the keep table (.profile.json.gz + .raw.json.gz) + GT, push_queue join, at the
  lease: rebase, Release build, scoped smoke (MTG_PGO=0), land, CI watch; (5) THEN `valueleaf.sh run decks/Shades`.
- 2026-12-19 02:17 UTC (coordinator): run 5 FLOOR DONE, phase=refine since ~01:20 UTC (84,644 s): sub-refine waves
  34,207 -> 30,437 -> 23,688 -> 21,540 -> 2,148 -> 404 -> 88 -> 2 -> conv (wave 9); frozen 29,414/159,964 (18.3%,
  ~8 cells/s), idle 0%, K=15. ETA from other decks' refine curves (18% frozen at 4-9% of refine time): refine ~11-25 h,
  then validation ~3-6 h -> validated ~13:00 PDT 12-19 (range 08:00 PDT 12-19 .. 01:00 PDT 12-20).
- 2026-12-18 10:45 UTC (coordinator): USER RULINGS (verbatim): "1. Yeah, I think its fine to accept. 2. I don't want
  to mess around too much. Let's run it as-is. It sounds like we are pretty close to the goal. 3. Sure, that makes
  sense, we should only prune if we cannot extort."
  - SETTLED: (1) run 5 resuming run 4's journal (mixed play ~1.25%) is accepted; (2) generation settings stay at
    recipe `fast` as-is; (3) In Garruk's Wake: keep fold W (cast only for extort), `MTG_SHADES_WIPE_NEVER` stays OFF.
  - Run 5 at 28,214 s: size-7 floor done (roll7=230,800), sub-table floor 47.7% (41,071/86,070, ~6-9/s), idle 0%.
  - Still OPEN for the USER: SOLVE_CHARGE/OVERRUN (rec. off); ritual fold (rec. out now, re-test after keep-table
    adoption); tutor reading (rec. castable-now); MYRIAD_MAX (rec. keep); cleanup discard order (default generic).
  - Owed (agent): replay the two WIPE_NEVER-slower games with logs after the generation, before the value leaf.
- 2026-12-18 ~11:00 UTC (coordinator): USER RULINGS (verbatim): "4. I agree for generation settings. I'm not sure of
  the benefit either at play settings, but it does seem a bit weird that we don't charge the playout costs in any
  manner. For some reason I thought we did, but perhaps under-charged it. 5. This is the kind of thing we could include
  but just test against a stable hand when it falls short. That said, it might not be worth restarting generation for."
  - SETTLED: SOLVE_CHARGE / OVERRUN_MULT stay off for generation. The wasted-ritual fold is to be INCLUDED, without
    restarting the generation: re-apply 0d4eac083 after the keep table lands, validate as a play change, and judge any
    slower game with the kept hand held fixed (a different bottom is not the fold's loss).
  - Answer given on charging: the playout IS charged one unit per simulated turn-step; only the greedy subset walk
    inside each step is uncharged. Decks opt in per provider (`SolveChargeWeightOptIn`: Snow W=16, Maze's End W=1).
    The Shades measurement was W=1 (the heaviest charge). Follow-up (agent, after the pipeline): a held-out A/B at
    play settings of a lighter weight (e.g. W=16, W=4); the opt-in is per deck and would also apply to a later
    generation.
  - USER (verbatim, follow-up): "5. So essentially I'm okay with whichever order is most convenient. Either way this
    fold should be on at the end."
- 2026-12-18 ~11:10 UTC (coordinator): USER RULINGS (verbatim): "6. Win-turn is fine if we ensure that it is actually
  projected properly. Clairvoyant wins are not a huge concern. That said, my first idea was the other thing you
  implemented and that might be good enough. 7. Yes, there is no drawback and plenty of benefit to having more swamps
  in this deck. 8. Mana shoud go before tutors, but the tutors can fill the space for Exsanguinate or Doublers. If we
  are early in the game 2 dark ritual should be kept. Note that this deck loves lands so I would never empty the bucket
  of swamps. We should always have at least 1 (when 2 Dark Ritual + 1 Sol Ring) and usually more like 2 in hand."
  - SETTLED: (6) castable-now stays (it is in the running generation and measured better: 360 -14 vs -11, nothing
    unrecovered); win-turn stays available behind MTG_SHADES_TUTOR_WINTURN. (7) MTG_SHADES_MYRIAD_MAX stays ON.
  - (8) CLEANUP DISCARD ORDER, to implement after the keep table lands (play change; with the ritual fold). Keep, in
    priority: Exsanguinate (1) > doublers (2, net of board; Nirkana > Ghast > Gauntlet > Liliana) > mana > tutors.
    A tutor fills an empty Exsanguinate slot or an empty doubler slot at that slot's priority. Mana: Swamps floor 2
    in hand (1 when the hand also holds 2 Dark Ritual + Sol Ring), never 0; Dark Ritual 2 while early, else 1; then
    Sol Ring / Bauble. Shed first: In Garruk's Wake, Hymn, Thoughtseize, then extra Arena / Bauble / lands above the
    floor. Agent defaults (stated to the USER): "early" = before our turn 5; Myriad Landscape counts toward the land
    floor only when no Swamp fills it.
  - USER amendment (verbatim): "Early in the game you should keep more lands of course. Even 4 could make sense when
    we need them to drop our doublers. Keeping 3 is not a bad bet when there is extra space." As written into the
    spec: EARLY (before our turn 5), lands in hand are kept at MANA priority up to the count that lets the board's
    lands plus the hand's reach the mana value of the doublers in hand (Ghast 4, Gauntlet 5, Nirkana 6, Liliana 4),
    at most 4 in hand; a 3rd land is otherwise kept when space remains after every higher bucket (ahead of the
    shed-first group, behind the tutors). LATE: the floor above (2; 1 with 2 Dark Ritual + Sol Ring; never 0).
  - USER amendment (verbatim): "Honestly arena is also pretty solid as a 1-of. Particularly if we have a turn to cast
    it. The extra cards tend to fill in most of our other needs." As written into the spec: ONE Phyrexian Arena is
    kept at the tutors' priority while EARLY (before our turn 5: a turn to cast it and draw off it); later it sits
    just ahead of the shed-first group. A second Arena stays in the shed-first group.
  - USER amendment (verbatim): "So, as a backup to tutors or mana that could work. Similarily Liliana makes getting
    swamps relatively easy and might be worth a spot there when our spaces are not tight. (she isn't really better
    than mana up to 6, though)". As written into the spec: the one Arena is a BACKUP -- it fills an unfilled tutor or
    mana slot, ranked just behind the cards that fill those slots. Liliana (beyond being the last doubler) is a mana
    backup the same way when space is not tight; while lands on board + mana in hand are below 6, a land / mana card
    ranks ahead of her.
  - USER correction (verbatim): "Liliana is not a doubler. She is a land producing engine. She would fit better under
    mana or when we have extra space." SUPERSEDES the above on Liliana: the doublers are Nirkana > Ghast > Gauntlet
    (quota 2, net of board). Liliana is in the MANA bucket as a land engine, behind the lands / Ritual / Sol Ring /
    Bauble while lands on board + mana in hand are below 6, otherwise kept in the extra-space tier.
  - USER amendment (verbatim): "I would keep Ghast over the second Nirkana. Ghast is easier to cast which is a big
    deal. Gauntlet is less obvious, but might be worth it if we are short on mana. i.e. If we hit 5 mana first, then
    Gauntlet is better." As written into the spec: doubler order Nirkana > Ghast > 2nd Nirkana (one Nirkana plus a
    Ghast beats two Nirkana); Gauntlet ranks after them, EXCEPT when our mana (lands on board + lands and mana in
    hand) reaches 5 but not 6, where Gauntlet ranks ahead of Nirkana (castable a turn sooner).
  - USER clarification (verbatim): "(in the second spot)" and "I would keep 1 Nirkana pretty much either way,".
    SUPERSEDES the Gauntlet clause above: slot 1 = one Nirkana, always. Slot 2 = Ghast; with no Ghast, Gauntlet beats
    a 2nd Nirkana when our mana reaches 5 but not 6, else the 2nd Nirkana.
  - USER rationale (verbatim): "And that's also important because the Nirkana is a mana sink." and "We don't
    necessarily need two of that effect, even if the creature is bigger", "But we always want the one.", and "Well it
    isn't obviously the worst compared to Gauntlet as discussed. The reason is that it is still a 4/4 body. Gauntlet
    only gives a small pump." So: one Nirkana is always kept; Ghast beats a 2nd Nirkana; a 2nd Nirkana beats
    Gauntlet (a 4/4 body vs Gauntlet's +1/+1) except when our mana reaches 5 but not 6.
  - USER amendment (verbatim): "But, keeping a mix is often better because it allows us to curve out, so the Gauntlet
    may often be better than the second Nirkana." SUPERSEDES the 2nd-Nirkana-vs-Gauntlet clause: Gauntlet beats a
    2nd Nirkana while our mana (lands on board + lands and mana in hand) is below 6 -- a mixed hand curves 4-5-6;
    once our mana reaches 6 both are castable and the 2nd Nirkana's 4/4 body wins.
  - USER confirmation (verbatim): "If they cost the same I would always play Nirkana, though, the cost difference is
    the only relevant effect when tthe opponent doesn't kill our creatures." (Matches the clause above.)
- 2026-12-18 08:40 UTC (coordinator): run 5 healthy, phase=floor, roll7=226,458 at 21,010 s (last 2 h 13.6/s, rising
  past the no-Ghast region), idle 0%, K=15. Waiter on PID 1427781; 2-hourly session cron. Next: let it finish,
  then `valueleaf.sh run decks/Shades`, then land via the push queue. Open USER questions: run-4 journal reuse
  OK?; WIPE_NEVER (rec. off); gen settings; SOLVE_CHARGE/OVERRUN (rec. off); ritual fold (rec. out); tutor reading;
  MYRIAD_MAX; discard order.
- 2026-12-18 03:55 UTC (coordinator): MULLGEN RUN 5 RUNNING on 7fb546217 (src tree 9e8274ee25dc...), PGO built
  (training ~1 h 50 min under host contention); GEN started 02:45 UTC. K=15 OK (discovery cache hit, 16 -> 15).
  - CORRECTION to the 00:20 entry: NOT a fresh freeze. The d1/b1 64-game play digest is UNCHANGED by folds DS+W
    (c1d95d359536cbe3), so the gate resumed run 4's journal (44,564 cell-sides, commit 4160669f0) by design.
    The folds change ~1.25% of uniform rollouts' win turns (25/2000, 15 faster / 10 slower), so the table mixes
    run-4 and run-5 rollouts at that level. Reported to the USER; the run continues (user-requested, past 10 min).
    Pre-run copy: decks/Shades/...journal.backup-20261218T024510Z and logs/shades/journal-backup/run4-20261217T2212/.
  - Rate: 28,521 roll7 in 3,901 s (7.3/s), still in the expensive no-Ghast region; idle 0%.
  - Wrapper PID 1427781 (logs/shades/mullgen.pid); log logs/shades/mullgen.log; marker logs/shades/mullgen.DONE.
- 2026-12-18 00:20 UTC (coordinator): RELAUNCHING mullgen (run 5) with the folds (cherry-picked from wip/shades-cost),
  per the USER ("Please continue pruning and optimizing and then go straight into the mulligan generation.").
  Fresh freeze (play changed); run-4 journal backed up in `logs/shades/journal-backup/run4-20261217T2212/` and set
  aside by the gate. Recipe `fast` (R=30), K=15 expected.
- 2026-12-18 ~00:15 UTC (cost agent, `wip/shades-cost`): Stage 5f part 10 DONE (below). Two sound folds (c74723b9a)
  validated: uniform2000 -12.2% CPU, held-out 360 net -2 with 0 slower, smoke + regression 0 slower, GT accepted
  (4fea16fed). A second census found no further sound fold worth shipping. Projection with folds: floor ~4.9 h,
  size-7 table 44-57 h at 12 threads. The generation is STOPPED; relaunch needs a new freeze (play changed). Open for
  the USER: the generation settings (the only levers left that move cost), the wasted-ritual fold, WIPE_NEVER (no cost
  gain), SOLVE_CHARGE / OVERRUN_MULT (no generation gain).
- 2026-12-17 22:12 UTC (coordinator): MULLGEN RUN 4 STOPPED by the USER ("Why are we running generation if we
  are not happy with the cost yet?" -> "Yes, let's do that.").
  - Finding: the real floor rate was ~5.9-6.0 roll7/s vs run 3's 5.4 (same cells and seeds), so round 2 gave
    ~10% on the generation, not the 2.3x of the 120-hand bench; projected ~3 days vs the USER's 1-2 day target.
    PGO is not the cause (one-core check: PGO ~1.9x faster than Release on the same 30 hands).
  - Journal (play_digest c1d95d359536cbe3, commit 4160669f0, ~88K roll7) backed up to
    `logs/shades/journal-backup/run4-20261217T2212/`; original left in decks/Shades/ (resumable with the same
    recipe if play does not change).
  - Cost work runs in worktree `.claude/worktrees/shades-cost` (branch wip/shades-cost): representative
    cost sample, census, sound folds, cost+quality of the USER-owned levers (MTG_SOLVE_CHARGE, overrun ceiling).
    Relaunch only when the representative sample projects ~1-2 days.

- 2026-12-17 ~18:15 UTC (coordinator): MULLGEN RUN 4 RUNNING from scratch on 4160669f0 (src tree
  f9b1f7bdfe60...), after prune round 2 (Stage 5f part 9; tutor rule = castable-now reading).
  - Launched 15:02 UTC (`MTG_BUILD_JOBS=4 bash scripts/mullgen.sh run decks/Shades fast`); PGO rebuilt
    (jemalloc linked); GEN started 17:29 UTC.
  - Discovery 2437 s: 16 raw -> force-merge 15; K check OK. 79,982 size-7 cells, floor R=2, cap R=30,
    86,070 fused sub-table batches. First monitor: 9 roll7/s, idle 0%, RSS ~0.4 GB.
  - Wrapper PID in `logs/shades/mullgen.pid`; log `logs/shades/mullgen.log` (run 3's is
    `mullgen.run3.log`); engine log `logs/Shades_mullgen/gen.log` (append-mode, run 4 from line 1242);
    DONE marker `logs/shades/mullgen.DONE`. No supervisor (jemalloc fixes the RSS ratchet).
  - Pre-run discovery cache copied to `logs/shades/journal-backup/pre-run4/`.
  - Next: valueleaf.sh run decks/Shades, then land the whole batch via push_queue.py.

- 2026-12-17 ~03:00 UTC (speed agent): Stage 5f part 8 DONE (below). The USER's discard rulings and bucket merge
  are in (e7c33596f, 10967334a), plus the max-X fold (1a418fe03); Shades GT accepted (1ecd0fee8). The d1/b1 play
  digest moved db89d30b20d68bbf -> 5dbc257900352a77, so the stopped run2 journal cannot resume: mullgen restarts from
  scratch (`scripts/mullgen.sh run decks/Shades fast`). Keep-rollout throughput did NOT improve; the levers that
  would move it are USER-owned (part 8).
- 2026-12-17 ~07:40 UTC (coordinator): GENERATION STOPPED by the USER.
  - USER: "I guess we should stop the generation for now and work through these and any other prunes
    we need. It is surprising it is more than a couple of days even on this machine."
  - The run3 journal (digest 5dbc257900352a77, ~27K records) is in
    `logs/shades/journal-backup/run3-digest-5dbc257900352a77/`; `decks/Shades/` is clean.
  - Rate: ~5 keep rollouts/s against 15-30/s for peer decks of the same table size, so ~2.4 CPU-s
    per d1 b1 game.
  - USER prune round 2 (being implemented, see Stage 5f part 9):
    - always max X;
    - Nirkana pump on leftover mana only;
    - extort on excess mana only;
    - Liliana: +1 always, plus -3 when lethal, plus -6 at 6+ loyalty;
    - tutor rule: Exsanguinate only when lethal this turn or guaranteed next turn, else Nirkana if
      castable next turn.
  - Target: ~10-15 rollouts/s before relaunch. The 2-hourly status cron was deleted; re-create it
    at relaunch.
- 2026-12-17 ~03:27 UTC (coordinator): MULLGEN RELAUNCHED from scratch on d356c8228.
  - What it includes (Stage 5f, part 8): the USER's discard prune, the Thoughtseize+Hymn merge
    (K=15, discovery cache pre-installed) and the max-X fold.
  - The play digest is now 5dbc257900352a77. The run2 journal is in
    `logs/shades/journal-backup/run2-digest-db89d30b20d68bbf/` and is not resumable.
  - PGO rebuilds first, now linked with jemalloc (4ba5ad258).
  - Wrapper PID in `logs/shades/mullgen.pid`; supervisor v2 watches it; DONE marker
    `logs/shades/mullgen.DONE`.
  - Speed is NOT fixed: 12.6 CPU-s per d1 b1 rollout on heavy hands. The levers are user-owned:
    `MTG_SOLVE_CHARGE`, the 25x overrun ceiling, the generation setting, an X wave.
- 2026-12-16 ~20:40 UTC (coordinator): GEN RUNNING. PGO build done; gen started 17:05 UTC.
  - Floor at 12,600 s: roll7=36,293 of 214,156; 2-5/s; idle 0%.
  - The generator's RSS RATCHETS ~0.3-0.5 GB/h (7.03 GB at 18:40 -> 8.14 GB at 20:20; trace in
    `logs/shades/rss-trace.log`). It is expected to hit the 9.09 GB cap at ~22:30-23:00 UTC.
  - Stopgap: `logs/shades/mullgen_supervise.sh` (log `mullgen_supervise.log`, DONE marker
    `mullgen_supervise.DONE`).
    - It re-runs the identical command only on a NEW rss-cap abort. The journal resumes; logs are
      archived as `*-rsscap-<ts>.log`; at most 12 restarts.
    - Any other exit stops it.
  - ROOT CAUSE (agent, ~20:50 UTC): build/PGO is NOT linked against jemalloc. GCC's default
    `--as-needed`, under `-flto`, dropped `libjemalloc.so`, so every PGO binary runs on glibc malloc.
    - `readelf -d` shows no jemalloc in PGO; Release has it.
    - 7.87 of 8.28 GB resident sits in glibc per-thread arena heaps, 99.6% resident: each arena keeps
      its peak, and heavy rollouts reach ~1.1 GB.
    - Fix 4ba5ad258 (unbuilt): link jemalloc `--no-as-needed`; `build_pgo.sh` refuses a glibc-malloc
      PGO binary.
  - Supervisor v2 (`logs/shades/mullgen_supervise2.sh`, same log and markers) relaunches with
    `LD_PRELOAD=.../libjemalloc.so.2`.
    - The allocator changes only where memory lives. The startup play-digest battery refuses a
      mismatch and keeps the journal.
    - v1 was stopped at 20:54 UTC; the generator was not touched.
  - NEXT, after mullgen finishes and BEFORE the value leaf:
    - `MTG_BUILD_JOBS=4 ./build.sh pgo --resume-use` (relink with jemalloc; no retrain, src unchanged).
    - Verify with `readelf -d build/PGO/mtg | grep jemalloc`.
  - Wider impact, reported to the user:
    - Every past long PGO run used glibc malloc.
    - The "PGO ~1.3x" figure compared PGO on glibc against Release on jemalloc, so it should be
      re-measured.
- 2026-12-16 ~15:00 UTC (coordinator): MULLGEN RELAUNCHED from scratch on 43b0a1ab9.
  - The perf fixes (Stage 5f part 7) moved the d1/b1 play digest 93e3... -> db89..., so the old journal was moved to
    `logs/shades/journal-backup/digest-93e317229b3f6393/`.
  - Command: `MTG_BUILD_JOBS=4 bash scripts/mullgen.sh run decks/Shades fast` (PID in logs/shades/mullgen.pid; log
    logs/shades/mullgen.log; DONE marker logs/shades/mullgen.DONE).
  - It rebuilds PGO first. Expect ~2-3 h: the Coinflip training tail alone is ~1.6 h.
  - Floor estimate ~25 h at ~4.8 rollouts/s, before adaptive R and the sub batches.
  - Then `valueleaf.sh run decks/Shades`.
  - OPEN for the USER: discard buckets (default generic); MTG_SHADES_MYRIAD_MAX default (shipped ON, not provably
    sound per seed).

- 2026-12-16 ~14:45 UTC (perf agent): KEEP-GEN ROLLOUT COST FIXED (Stage 5f part 7 below). Three ShadesProvider changes
  (exact life guard for the single-Exsanguinate fold; (D) MTG_SHADES_ALWAYS_LAND sound fold; (M) MTG_SHADES_MYRIAD_MAX
  prune). d1 b1 rollouts -23% (12 threads) to -33% (1 thread); the 12 slowest -63%, peak RSS 4.0 -> 1.1 GB. The d1/b1
  play digest CHANGED (93e317229b3f6393 -> db89d30b20d68bbf), so the stopped journal is not resumable; mullgen restarts
  from scratch. d5 b20 play moved: wide A/B neutral (313 = 313, none slower), smoke + regression Shades GT accepted
  (every slower game recovers at d8 b0). NEXT (coordinator): land, then `mullgen.sh run decks/Shades fast`.
  USER decision owed: (M) is a prune whose default the USER owns; it ships ON under "Please work to prune things for
  shades".

- 2026-12-16 ~12:35 UTC (coordinator): MULLGEN STOPPED, perf investigation first.
  - `mullgen.sh run decks/Shades fast` ran on src tree aa5828981 (HEAD 268a6d0eb). The settings screen PICKED d1 b1
    (rho 0.9928, 0.24x play cost; K=16; written to Shades.profile.json, uncommitted).
  - Generation then aborted at 5,702 s on the RSS cap: 9.11 GB > 9.09 GB on 12 threads (`logs/Shades_mullgen/gen.log`).
  - Throughput: 107,078 size-7 cells x play/draw at 2-5 rollouts/s, so floor R=2 alone is ~40 h, before adaptive R
    and the 111,140 sub batches. Even the d1 b1 play-digest battery games took 6-14 s each.
  - Conclusion: the 1 ms budget is not bounding per-decision work. This is the known "unbudgeted CPU per unit ~10x"
    item: MTG_PLAN_WORK_COUNT is inert when budgeted.
  - Journal (3,781 records) and gencache copied to `logs/shades/journal-backup/`. It is resumable only if the fix
    keeps the d1/b1 play digest 93e317229b3f6393.
  - NEXT: agent diagnoses where a d1 b1 Shades game spends its time and memory, and fixes it; then relaunch mullgen,
    then the value leaf.

- 2026-12-16 ~06:10 UTC (coordinator): Stage 6 report given to the USER. The firebreathing toughness defect was fixed
  upstream (abe4e6e9b); our patch was dropped and the sweep record now has 0 unresolved flags. I left the push queue at
  my turn rather than hold the slow-box lease ~2 h for a full smoke over two play-neutral label fixes: 115b60770 and the
  ledger ride along with the keep-table adoption landing. wip/shades-analysis rebased onto 28951079b.
  USER (2026-12-16): "You are free to finish up anything else you have listed for shades and then move on to the
  mulligan profile and value-leaf." NEXT, strictly serial: Release build + `regression.sh --smoke --deck=shades,shades2hg`
  (confirm upstream moved no Shades play; DONE marker logs/shades/pregen.DONE) -> verify_deck --write-ledger ->
  `mullgen.sh run decks/Shades fast` -> `valueleaf.sh run decks/Shades`. Then land via the push queue (smoke/regression
  GT re-accept for the adopted keep table).
  OPEN for the USER: discard buckets (default: generic ranking).
- 2026-12-16 ~05:30 UTC (Stage 5 agent): STAGE 5 DONE. See "Stage 5: verification", "Claude-play sweep" and "Stage 6 report (draft)" below.
  - Commit 7299cf87e (claude-play label fixes; play-neutral, no GT change). Not yet on the shared branch.
  - verify_deck exited 1, on claude_sweep only: the 1 unresolved flag was the shared firebreathing-toughness defect
    (since fixed upstream, abe4e6e9b).
  - Three USER questions are listed in the Stage 6 draft.
  - No Shades GT change is owed.

- 2026-12-14 ~23:45 UTC: Stage 1 coverage run on `4d80121b3`. 7 cards missing: Nirkana Revenant,
  Crypt Ghast, Exsanguinate, Diabolic Tutor, Increasing Ambition, Wayfarer's Bauble, In Garruk's Wake.
  Already implemented (full): Gauntlet of Power, Swamp, Liliana of the Dark Realms, Dark Ritual, Sol Ring,
  Phyrexian Arena, Myriad Landscape, Thoughtseize, Hymn to Tourach.
  Scryfall JSON cached in the primary checkout's `logs/shades/scry/` (gitignored).
  Stage 2 launched as ONE serial integrator agent in this worktree (single agent: every CardParams
  field is a near-full rebuild and the 10 GB box serialises builds on `build/.heavy.lock`).

- 2026-12-15 ~00:40 UTC: all 7 cards implemented in one batch (4 new CardParams: extort,
  x_drain_each_opponent, tutor_count_from_graveyard, destroy_opp_creatures_planeswalkers), ShadesProvider routed
  first, unit tests in test/unit/test_shades_cards.cpp. Building `mtg` (log logs/shades/build1.log).

- 2026-12-15 ~04:30 UTC (fixer 2): self-discard fold fixed at emission (243e15b8f), extort affordability bound
  (243e15b8f), extort spare fold + plan price 4 (01b4ad642 + the PER=4 commit). d5 b20 12-game mean 16.3 s vs the
  ~17.2 s gate. Fold spot-check at d8 b0 clean. Remaining: the Ambition package wave (not built); suite entry and the
  3x cost check through `suite_gate.py --cost` (this table is single-game, not the pooled tier measurement).

- 2026-12-16 ~00:50 UTC (coordinator): LANDED 443abe115 on phase-1-2-deck-analyzer (push queue; full smoke under the lease
  311/311 PASS, 0 changed; check_gt_logs 1798 consistent; Windows CI green). GT accepted in all three tiers (26 keys);
  suite_gate --cost PASS 0.77x hinata. Primary checkout fast-forwarded + Release built; Shades is in the viewer (user's
  untracked primary Shades.cod moved to build/scratch/shades/primary-untracked-backup/, identical modulo CRLF).
  NEXT: Stage 5 (provider_audit --check, nonconv/fd-diverge, multi-depth, leaf_tiebreak_check, claude-play sweep, viewer
  decision audit + --verify-card, verify_deck.py --write-ledger), Stage 6 report.
  RUNNING (since ~00:55 UTC 12-16): a Stage 5 agent (Opus) doing all of the above; handoff file if it runs long:
  logs/shades/stage5-handoff.md. Coordinator then: relay results, re-accept Shades GT if a fix moved play, land via
  the push queue (slow box: join <= once per 4 h after the 00:26 landing), Stage 6 report to the user, delete the
  2-hourly status cron. SETTLED by the USER 2026-12-16: the tutor prune stays Exsanguinate/Nirkana/Ghast only ("I didn't name Gauntlet because it is generally inferior to the other 2. There are enough copies of the others to not need Gauntlet."); Liliana likewise excluded ("Liliana is also a slower card and unlikely to beat the other effects. I'm less certain of this one just because we could have games where we draw very few swamps and need her to get a consistent stream, but it still seems slow compared to playing doublers and also would rely on clairvoyance. (i.e. we know we won't be drawing swamps)"). OPEN: overnight d5 backstop
  block 30091 slowest 22.3 s (> ~15 s guide); unbudgeted CPU per unit ~10x calibration (metering follow-up).

- 2026-12-15 ~17:55 UTC (coordinator): HEAD 0568b5c7b (fixers 5+6 done; Stage 5f parts 5-6). All USER prunes plus the
  sound M3 / Gauntlet-black / opponent-discard folds are default ON; unit tests green (Shades 21/21, filters 761/761,
  pirates 20/20); Windows CI green on 50aa0a623 and 2af97c3ff. gi 35 recovers at d8 b0.
  - **Backstop screen 2** (final code, plan-work counted; logs/shades/backstop/screen2-summary.txt): 17 of 60 blocks
    abandoned a game at 2M units (~450-500 s each, so ~0.23 s per 1K units, ~10x the skill's ~45 s calibration --
    deferred metering question). Clean d3: 30041 (15.0 s borderline), 30081, 30091. Clean d5: 30041 only.
  - **Rows added to test/regression_cases.sh (uncommitted):** maps, smoke ENTRY (1001), regression ENTRY
    (2002/3003) + backstop d3 30081 / d5 30041, overnight ENTRY (4004-10010) + backstop d3 30091 / d5 30091 (d5
    slowest 22.3 s, the cheapest d5 block that finished every game; no second clean d5 block exists in 30001-30291).
  - **RUNNING:** `suite_gate.py --cost decks/Shades` (MTG_PGO=0, under the heavy lock), log logs/shades/costgate.log,
    rc in logs/shades/costgate.DONE.
  - **NEXT:** if <= 3x Hinata: full smoke (shared end-step code moved), then smoke/regression/overnight
    `--deck=shades,shades2hg`, inspect, accept, check_gt_logs, provider_audit --check, Stage 5, Stage 6, land.

- 2026-12-15 ~14:10 UTC (coordinator): HEAD 50aa0a623.
  - **Done:**
    - Smoke 303/303 byte-identical at 0d08c2b4b.
    - Stage 4 analyzer: the first run hit an RSS-cap abort (a plan-list blow-up) and was fixed by the package wave (ee78dac79). The re-run passed; the profile was committed in 2975dfff9. Discard analysis STATUS_QUO_OK, cost diagnostic COST_NEUTRAL.
    - Extort wave progressive, default ON (e0ec300e2).
    - Windows CI red on e0ec300e2 (test_pirates_provider.cpp:472, deck-routing table missing Shades) -> fixed in 50aa0a623, not yet verified locally or by CI.
    - Shared defect deferred: docs/design/self-discard-name-signature.md (0d08c2b4b).
  - **First budget-0 backstop screen** (old play, stopped early by the coordinator; logs/shades/backstop/*-preprune.txt): d5 b0 games are degenerate. 9 of 12 blocks abandoned games at 2M units, and CPU is not metered (s30131: 245K units / 1,037 s).
  - **USER RULINGS (2026-12-15, verbatim):**
    - "Please work to prune things for shades. You might need to prune the tutors in particular to get a doubler or an exsanguinate only. Nirkana Revenant is a good choice for doubler if we can spare the mana, since it can also hit the opponent. Crypt Ghast is the cheaper alternative."
    - "Liliana should always +1 on the first turn unless -3 is lethal."
  - **RUNNING:** the fixer-5 agent. It is building the tutor prune (MTG_SHADES_TUTOR_PRUNE, ON) and the Liliana first-turn +1 prune (MTG_SHADES_LILIANA_PLUS1, ON); looking for other prunes; metering plan-building at unlimited budget; running the wide A/B and the d8 b0 recovery checks; re-screening backstop blocks; and running the unit tests, including the CI fix. Handoff file if it stops: logs/shades/fixer5-handoff.md. Ledger section "Stage 5f, part 5".
  - **NEXT:**
    1. Add the rows from logs/shades/rows-draft.txt plus the screened backstop blocks to test/regression_cases.sh.
    2. Run `suite_gate.py --cost decks/Shades`.
    3. Run smoke, regression and overnight with `--deck=shades,shades2hg`, then accept, then `test/check_gt_logs.py`.
    4. Re-run smoke if any shared path moved.
    5. Stage 5: nonconv/fd-diverge, multi-depth, leaf_tiebreak_check, the claude-play sweep (~15-20 agents), the viewer audit with sweep, verify_deck.py.
    6. Stage 6 report.
    7. Land via push_queue (slow box: at most once per 4 h).
  - **OPEN for the user:** Gauntlet of Power and Liliana are excluded from the tutor targets (the user named only Nirkana and Ghast).
  - A 2-hourly session-only status cron is armed.

## Cards (Stage 2)

| card | tier | params / engine work | 2nd main | viewer bucket | status |
|---|---|---|---|---|---|
| Nirkana Revenant | 1 | `land_tap_bonus` 1 / subtype Swamp / produces B / `land_tap_bonus_you_only` (Nissa's "you tap" filter; the passive opponent never taps, so the symmetric reading is identical); `firebreathing_cost` {B} + power 1 + tough 1 | no | A: the pump is a main_phase/combat activation (existing firebreathing), no new choice | implemented |
| Crypt Ghast | 3 | `extort` (NEW): cast trigger per instance per spell (FireOnCastTriggers -> ResolveExtortTrigger), {W/B} real hybrid, DrainEachOpponent; searched pay pin + extort axis (below); same Swamp `land_tap_bonus` | no | B-reuse: the `dig` yes/no (Visionary shape), new wording in linebuild.js digPrompt; DECISIONS.md row; audit manifest `extort -> dig` | implemented |
| Exsanguinate | 2 | `x_drain_each_opponent` (NEW): DrainEachOpponent(X) both worlds; CollectActions X branch (full 0..max incl. same-plan producers + in-hand rituals; sound lethal fold); GenericProvider::XCandidates full range | no | A: X = main_phase plan variants, every X 0..max in human play; manifest MAINPHASE row | implemented |
| Diabolic Tutor | 1 | Demonic Tutor params (`tutor_to_hand`, `tutor_types` [], `tutor_shuffle_after`) | no | A: tutor axis / tutor prompt | implemented |
| Increasing Ambition | 3 | tutor params + `flashback_cost` {7}{B} + `tutor_count_from_graveyard` 2 (NEW): PerformTutorCountFromGraveyard (package, one shuffle) keyed on cast_with_flashback / from_graveyard; flashback pair axis (every multiset of 2); package keyed in both plan signatures; rollout + executor carry the graveyard cast's target (param-gated) | no | A (hand: tutor) + B-reuse (graveyard: `dragon` multi-pick "exactly 2 cards to HAND", short pick topped up; index.html "exactly" wording; DECISIONS.md row; manifest `-> dragon`) | implemented |
| Wayfarer's Bauble | 2 | existing SacLandSearch params on an artifact; CardHasPostEntryActivation clause so a cast Bauble can crack the same main (site 9) | no | A: `tutor_etb` / landsearch verb | implemented |
| In Garruk's Wake | 2 | `destroy_opp_creatures_planeswalkers` (NEW): ResolveDestroyOppCreaturesPlaneswalkers (Calming Verse simultaneous-destroy halves) both worlds; EvalCard 0 | no | none (untargeted); manifest MAINPHASE row | implemented |

### Extort: the search representation

- Each extort trigger is one slot on the shared Mihail/Visionary pin (`Plan::mihail_pay_choice`, ordinal stream
  `GameState::scripted_mihail_trigger_ordinal`). Unpinned (the base plan) = decline every trigger inside the window.
- `AppendSubdecisionAxes` (TurnSolver.cpp, "EXTORT") adds, per plan, the variants "pay the LAST m triggers",
  m = 1..bound (bound = sum over the plan's casts of the extort instances live at that cast). Sound latest-m fold:
  identical triggers; within a main phase paying later is never worse on mana (leftover floats, the pool only grows
  or is spent by the fixed casts) nor on the opponent's life (no reader before the win check); our life is guarded:
  when own death is live and life <= the plan's possible self loss (+3/action margin), that plan gets the full
  2^bound fan. `MTG_EXTORT_LATEST_FOLD=0` = always the full fan (verification hatch).
- Beyond the horizon only (greedy playout / d0 runner) an unpinned trigger pays when spare (PayDrawPlayoutSpare,
  `needs_library=false`; MarkPlayoutPayDraw marks extort plans).
- Human play: a yes/no prompt per trigger via the dig chooser ("Crypt Ghast (extort: pay {W/B} to drain 1)").
- Stands down beside a Mihail / Visionary / Well source (shared stream; no list runs both), and they beside it.

## Stage 5f: the search blow-up (fixer, 2026-12-15)

Repro: `mtg decks/Shades/Shades.cod --games 1 --seed 9008 --game-index 7 --depth 3 --budget-ms 10 --threads 1`
(`MTG_RSS_CAP_GB=2`). gdb at 1 GB RSS: `AppendSubdecisionAxes` copying Plans. `MTG_AXIS_CENSUS=1` (new diagnostic,
default off) prints the plan count in/out of `AppendSubdecisionAxes` and per axis.

Root cause 1 -- the EXTORT axis's low-life guard (TurnSolver.cpp, "EXTORT"): `self_loss` took a conservative
3 life per ACTION, so at life 16-20 every plan of 5+ actions was "at risk" and got the full 2^bound binary fan
(bound 10-13 with two Ghasts): 20,762 base plans -> millions of variants, 2.5 GB in 4 s.
Root cause 2 -- the base lists themselves: Thoughtseize at OURSELVES fans one variant per own nonland name
(7 per copy), two Exsanguinates fan X x X, and Diabolic Tutor / Ambition (hand) target axes x the Ambition
flashback package axis x the extort axis multiply (one d3 node: 1,975 bases -> 388,741 plans).

Fixes (all gated on Shades-only params / ShadesProvider; no other deck's play can move):
- EXTORT SEGMENT FOLD (engine, replaces the binary fan; `MTG_EXTORT_LATEST_FOLD=0` = full fan hatch): slots cut at
  every predicted self-loss moment (a cast's Phyrexian / pay-X life BEFORE its triggers, its lose_life_on_resolve
  AFTER them; every cast boundary when an incidental life-cost card is in reach: `ExtortIncidentalLifeCost`);
  only per-segment COUNTS matter, paid on each segment's last slots. With no reachable self loss (own death not
  live, or life > the plan's predicted loss, now exact: no 3-per-action margin unless an incidental source exists)
  it is one segment = the old latest-m fold. Sound: identical triggers; a later payment is never worse on mana;
  between loss moments only the count decides our life.
- EXTORT X-DRAIN ABSORPTION (engine; `MTG_EXTORT_XDRAIN_ABSORB=0` disables): with an Exsanguinate in the plan (the
  last one if two), payments at or before its triggers are matched or beaten by the same plan with a larger X
  (same mana, X generic, later spend), so only slots after it are fanned. Requires max X to bound the turn's mana:
  the Exsanguinate X branch now also credits a same-plan mana rock (Sol Ring) -- a completeness fix (an X only Sol
  Ring funds was never offered).
- SHADES SELF-DISCARD FOLD (ShadesProvider, `MTG_SHADES_DISCARD_PRUNE`, default ON): Thoughtseize / Hymn at
  ourselves only while a flashback card (Increasing Ambition) is in hand, and Thoughtseize then only bins it.
  Dominance argued for this card pool (no hand-size / graveyard / opponent-hand reader besides flashback).
- SHADES SINGLE-EXSANGUINATE FOLD (ShadesProvider, `MTG_SHADES_XDRAIN_SINGLE`, default ON): a two-Exsanguinate
  plan is dropped only when the list holds its sibling with ONE Exsanguinate at X = a + b + 2 (or the smallest
  lethal X), same land / other actions / decision fields; never at reachable-self-loss life.
- SHADES PLAN-LIST PRICE (`MTG_SHADES_PLAN_PRICE`, default ON, 256 plans/unit; recalibrated to 4 in part 2): the m1 plan list bills the decision
  budget (DecisionProvider::PlanListPricePer). Re-pricing only; inert at unlimited budget.
Disclosed limits: the trigger positions are PREDICTED from the plan's action order (the Visionary axis's
precedent), not observed (the Well axis's); an execution order that differs from it could misplace a segment
cut or the absorption boundary. `ExtortIncidentalLifeCost` is a maintained list.

Measured (one game per run, `--threads 1`, `MTG_RSS_CAP_GB=2`, seed 9001+gi, game-index gi%10; summaries in
`logs/shades/perf/`). Wall s / peak RSS / turns:

| gi | d3 b10 before | d3 b10 after | d5 b20 after |
|---|---|---|---|
| 0 | 0.81 / 71M / 5 | 0.87 / 67M / 5 | 2.70 / 86M / 5 |
| 1 | 0.60 / 103M / 7 | 0.78 / 95M / 7 | 1.50 / 97M / 6 |
| 2 | 22.93 / 273M / 6 | 21.85 / 238M / 6 | 31.82 / 453M / 6 |
| 3 | 0.63 / 62M / 6 | 2.73 / 73M / 6 | 6.19 / 72M / 6 |
| 4 | 35.90 / 426M / 8 | 46.01 / 224M / 7 | 41.31 / 226M / 7 |
| 5 | 19.34 / 154M / 7 | 27.42 / 98M / 7 | 55.98 / 109M / 7 |
| 6 | 2.80 / 109M / 6 | 3.32 / 77M / 6 | 5.14 / 82M / 6 |
| 7 | OOM 3.08G @4 s | 60.16 / 1.36G / 7 | 116.73 / 1.36G / 7 |
| 8 | 5.60 / 148M / 5 | 7.46 / 114M / 5 | 13.69 / 166M / 5 |
| 9 | 5.05 / 315M / 7 | 38.23 / 185M / 8 | 45.36 / 191M / 7 |
| 10 | 5.04 / 216M / 6 | 15.79 / 113M / 6 | 35.19 / 117M / 6 |
| 11 | 4.19 / 147M / 6 | 3.79 / 74M / 6 | 6.42 / 74M / 6 |

The OOM is gone and RSS is bounded (worst 1.36 GB), but wall is NOT tamed: several games still take 20-117 s at a
10-20 ms budget (play differs after the fix, so per-game walls are not paired). The remaining multiplier is the
Diabolic Tutor / Ambition hand-target axis x the Increasing Ambition flashback 2-card PACKAGE axis
(TutorMultisetOptions, ~100 multisets) x extort latest-m: one d3 node 1,344 bases -> 181,200 plans
(gy_pkg 148,070). OPEN, proposed sanctioned shapes: (a) budget-staged waves for the graveyard package on the
revwave precedent (`PlanMaxWave` / `HandHoldsPackageTutor`), (b) a lazy extort fan (PbLazy, `kFanPayDraw`-style),
(c) an extort affordability bound (m <= the plan's mana upper bound minus its cost; sound). A lossy Ambition
package restriction would be a USER-owned prune (default OFF).

Unit tests (mtg-test built in this worktree, 2026-12-15): `test_shades_cards.cpp` 12/13 cases pass (534/535
assertions); related suites (black_drain*, bloodsun_revelation, clerics_well, elves_provider, wellwisher_elves,
x_hydras: 139/139; Liliana / Visionary / Well / Revelation / Myriad / Evolving Wilds / Calming Verse / Gray Merchant /
flashback / CastFromGraveyard name filters: 96/97, the one failure being the Shades case below) pass.
RESOLVED in part 2 below (was: OPEN DEFECT, Shades provider, self-discard fold): "Shades provider: self-target discard only to bin a flashback
card" fails at `self_amb`. With 3 Swamps + Thoughtseize + Exsanguinate + Increasing Ambition in hand,
CollectActions DOES emit Thoughtseize/pt0/tutor=Increasing Ambition, and `MTG_SHADES_DISCARD_PRUNE=0` gives a plan
with it, but with the fold ON no such plan reaches `ShadesProvider::PlanListAdmit` (instrumented: the admit only
ever sees tutor=Exsanguinate self plans). So the line is lost UPSTREAM of the admit while the fold is on -- most
likely a plan-level dedupe/representative choice that merges the self-target variants and keeps the
Exsanguinate-target one, which the admit then drops. Until fixed, the fold can remove the only legitimate
self-Thoughtseize line (bin Ambition for flashback); `MTG_SHADES_DISCARD_PRUNE=0` restores it.

## Stage 5f, part 2 (fixer 2, 2026-12-15)

**Self-discard fold defect: FIXED (243e15b8f).** Root cause: `PlanSignatureFast` (TurnSolver.cpp, the `#PT` key)
keys a discard spell's player target but NOT the self-discard NAME, so plan dedup kept the first name variant in
hand order (Exsanguinate) and dropped Thoughtseize/pt0/Increasing Ambition; the old `PlanListAdmit` then dropped
the survivor. (The earlier note that `=0` gave an Ambition plan was wrong: with `=0` only the Exsanguinate-name plan
survives.) Fix: the name restriction moved to EMISSION (new hook `DecisionProvider::OffersSelfDiscardName`, default
true; CollectActions' Hymn/Thoughtseize block filters the names before building variants), so the only name offered
is the flashback card and the dedup has nothing to merge. `PlanListAdmit` keeps only the single-Exsanguinate verdict.
**SHARED PRE-EXISTING DEFECT (flagged, NOT fixed -- fixing it moves Donate's play):** any deck whose provider offers
every self-discard name (Donate's Thoughtseize; Shades with `MTG_SHADES_DISCARD_PRUNE=0`) can only ever reach the
FIRST nonland name of a self-Thoughtseize, because the signature does not key it.

**Extort affordability bound (`MTG_EXTORT_AFFORD`, engine, default ON; 243e15b8f).** A plan whose upper-bound mana
(pool now + floating + same-plan producers + Hinata ritual net + in-hand rock net, minus the casts' mana value) is
<= 0 gets no paying variant, and no variant pays more triggers than that bound. Sound: an unaffordable pinned payment
DECLINES at resolution (`ResolveExtortTrigger`: `TapForCostDirect` fails, return), so it is the base plan again (an
identity fold). Inert (no cut) for free / alternative / Phyrexian casts and any action but a cast, land drop, or
tapped land search. Census gi=9 d5 b20: 78K variants dropped game-wide.

**Extort spare fold (`MTG_SHADES_EXTORT_SPARE`, ShadesProvider via the new `ExtortSpareFold` hook, default ON;
01b4ad642).** With no reachable own death, a plan with no mid-line hand entry (tutor, Ambition, draw), no loyalty
activation and no land after its casts replaces its latest-m fan by ONE pay-when-spare variant (each trigger pays
while mana beyond the line's remaining cost is left). Dominance: in this pool spare mana after the line has no other
use. Fires rarely (gi=9: 141 of 10,383 extort inputs; most plans carry an Ambition/Tutor hand entry); paired d5 b20
A/B on 8 games neutral (`logs/shades/fix2/ab_spare`, every turn identical, wall within noise).

**Plan-list price calibrated: 256 -> 4 plans per unit.** Plan materialisation was billed at 1/256 unit, ~100x under
its wall cost (gi=7 d3 b10: one T7 decision 3.46M plans in 9 s; 48% of units spent after the budget). Paired d5 b20
A/Bs: PER 256 -> 1 mean 42.0 -> 16.9 s on 8 games with identical turns, but PER=1 costs gi=1 a turn (T6 -> T7; PER
4..256 keep T6). Final: PER=4.

**d5 b20, final defaults, 12 games** (`logs/shades/fix2/ab_per4`, A arm = PER 4; two games run concurrently):

| gi | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | mean |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| wall s | 1.72 | 0.96 | 26.99 | 1.82 | 32.41 | 37.88 | 3.98 | 54.55 | 8.67 | 12.11 | 10.87 | 3.95 | **16.3** |
| turn | 5 | 6 | 6 | 6 | 7 | 7 | 6 | 7 | 5 | 7 | 6 | 6 | sum 74 |

Gate: 3x Hinata = ~17.2 s/game. Under it, narrowly.

Unit tests (full mtg-test at bb5334167): 4921/4921 cases, 3,861,526 assertions; Shades TU 15/15 (599). PER=1 would give 12.0 s at the cost of one turn on gi=1.

**gi=9 (seed 9010).** d3 b10 now T7 in 7.8 s (pre-fix 5 s / T7; after the first fixes 38 s / T8). d8 b0: T7 in 15.8 s,
so T7 is the unlimited-budget answer. The T8 was budget starvation at the T6 decision: with `MTG_EXTORT_AFFORD=0` the
T6 search runs out and casts Bauble + Exsanguinate X=7 at once (opp 10, win T8); with the bound it finds Increasing
Ambition (Swamp) + Gauntlet of Power, then T7 Exsanguinate X=15 (win T7).

**Fold soundness spot-check, d8 b0** (`logs/shades/fix2/folds/`; each column turns ONE fold off, `MTG_RSS_CAP_GB=2`,
`--threads 1`, two runs concurrent; base run separately, so wall is unpaired). Turn / wall / peak RSS:

| gi | base (all ON) | AFFORD=0 | SHADES_EXTORT_SPARE=0 | SHADES_XDRAIN_SINGLE=0 | SHADES_DISCARD_PRUNE=0 | XDRAIN_ABSORB=0 | LATEST_FOLD=0 |
|---|---|---|---|---|---|---|---|
| 0 | T5 55.1 s 201M | T5 58.9 s | T5 58.2 s | T5 63.2 s | T5 76.1 s | T5 61.6 s | T5 74.3 s |
| 1 | T6 0.7 s | T6 0.9 s | T6 1.0 s | T6 1.0 s | T6 1.1 s | T6 1.1 s | T6 1.3 s |
| 3 | T5 11.3 s 777M | T5 13.9 s | T5 15.6 s | T5 15.6 s | T5 18.8 s | T5 15.6 s | T5 15.8 s |
| 6 | T5 6.8 s | T5 7.6 s | T5 6.5 s | T5 6.9 s | T5 6.9 s | T5 6.8 s | T5 8.3 s |
| 9 | T7 22.1 s | T7 31.0 s | T7 23.0 s | T7 21.8 s | T7 22.0 s | T7 23.8 s | T7 83.9 s |
| 11 | T6 56.1 s | T6 99.3 s | T6 74.2 s | T6 71.6 s | T6 105.0 s | T6 72.1 s | T6 124.5 s |

No fold moves a win turn at unlimited budget on these six games (36 off-runs). Caveat for DISCARD_PRUNE=0: by the
shared signature defect above, its arm can reach only the first self-discard name, so it is not a full "all names"
arm.

Still OPEN: the Increasing Ambition flashback PACKAGE axis (`ambition-pair`, e.g. 465 -> 9,918 plans at one gi=9 node)
is the remaining multiplier; the sanctioned shape is budget-staged waves (revwave / `MTG_NESTED_EXH_*` precedent).
Not built.

## Stage 5f, part 3: Stage 4 memory and the cost tail (fixer 2, 2026-12-15)

Trigger: the Stage 4 analyzer's card-score phase (1000 games, d5 b20, 12 threads, seed 20261215+3000000+gi, game
index gi) aborted at 289/1000 on the 9.09 GB cap (`logs/shades/stage4.log`); 100 of 289 games ran over 30 s.

**Memory: one plan list.** Seed 23261403 gi 188 single-threaded passes 4.4 GB (cap abort at 3 GB). gdb at 2.5 GB:
`EnumeratePlansWithLandUncachedBody` -> vector growth of `Plan` inside a mulligan-bottom playout (AIEngine::BottomCards
-> FullSearchLine -> FSLineWin -> SimulateToEnd -> SolveWithLookahead). `MTG_AXIS_CENSUS=1`: the Increasing Ambition
flashback PACKAGE axis took 27,784 base plans to +633,704 variants, built while the decision budget was still OPEN
(15,579 of 18,000 used) -- the list price is billed after the list exists, so nothing could stop it. No leak: it is
one list at a time (lists of 100-200K plans, ~6 KB per plan with the extort pins, also explain the ~750 MB per game).

**Fix: the package WAVE (`MTG_GY_PKG_WAVE`, DEFAULT ON; ee78dac79).** A budget-staged admission at emission (the
`MTG_NESTED_EXH_PUTBACK` shape moved to where the variants are BUILT): rank-major -- wave k = option rank k across every
base plan -- each admitted variant billed as it is built (one unit per `MTG_GY_PKG_PRICE_PER`, default 1, about one
candidate apply; only where the provider prices plan lists), rank >= W (`MTG_GY_PKG_WAVE_W`, default 2: the base plan
plus option 1) admitted only while the decision budget is unspent. The admitted set is emitted in the old eager order,
so a list the budget does not bind is the old list exactly; inert at an unlimited budget (DecisionBudget() is
nullptr); a larger budget reaches every rank. Cache-consistent: the m1 memo is cleared per decision epoch and
Exhausted() never reverts inside one. Param-gated on `tutor_count_from_graveyard` (Increasing Ambition only); the
billing needs a provider plan-list price (Shades), so no other deck can move (no smoke owed for this commit).
`MTG_EXTORT_WAVE` (DEFAULT OFF at the time; made progressive and adopted in part 4 below): the extort twin (pins paying >= W triggers wait once the budget is spent);
gi 188 1.24 GB -> 857 MB and gi 145 72 -> 61 s in a probe on the pre-rank-major build; not A/B'd on the wide sample.

Single-thread repros, d5 b20, `MTG_RSS_CAP_GB=3` (wall / peak RSS / turn), wave off -> on:

| gi | 188 | 145 | 11 | 62 |
|---|---|---|---|---|
| off | cap abort >4.4 GB | 72.9 s / 308M / T7 | 57.2 s / 204M / T6 | 69.2 s / 132M / T6 |
| on | 74.1 s / 572M / T7 | 70.1 s / 267M / T7 | 35.9 s / 198M / T6 | 44.3 s / 115M / T6 |

**Wide sample, one pooled `mtg --batch` per arm** (`--threads 6`, `MTG_RSS_CAP_GB=8`; jobs = card-score seeds gi 0-47 plus
the slow seeds 62 84 97 129 145 161 186 188; before = `MTG_GY_PKG_WAVE=0`, which is HEAD 0d08c2b4b's play, without 188;
outputs in `logs/shades/fix2/wide/`). Per-game thread CPU (6 workers on 2 P + 8 E cores, so inflated vs one thread):

| sample | before mean / median / max | after mean / median / max | win turns |
|---|---|---|---|
| gi 0-47 (unbiased) | 20.6 s / 4.7 s / 147 s | **15.1 s** / 4.2 s / 119 s | sum 268 = 268, every game identical |
| all 55 common | 34.6 s / max 163 s | 25.6 s / max 133 s | sum 311 = 311; no game slower or faster |
| process peak RSS | 5.90 GB | 1.28 GB (gi 188 included) | |

Unit tests after ee78dac79: Shades TU 15/15 (599); black_drain/bloodsun/clerics_well/elves/wellwisher/x_hydras 139/139; Liliana/Visionary/Well/Revelation/Myriad/Evolving Wilds/Calming Verse/Gray Merchant/flashback/CastFromGraveyard/Donate/Thoughtseize/extort/Ambition/tutor filters 250/250.

No game is slower, so there is nothing to recover at d8 b0. The tail is still heavy (gi 145 133 s, 84 122 s, 46 119 s
CPU); gi 145 is unmoved by the wave (70 s single-thread), so its cost is not the package fan -- OPEN.

## Stage 5f, part 4: the extort wave, progressive (fixer 4, 2026-12-15)

Target: the d5 b20 cost tail after the package wave. Seed 23261360 gi 145 (70 s single-thread): two T5 decisions
each ran to the 25x overrun ceiling (~460K units vs 18K); `MTG_AXIS_CENSUS` game totals put the EXTORT fan at 580,575
built variants vs the package's 63,496.

**`MTG_EXTORT_WAVE` made progressive and rank-major, DEFAULT ON** (TurnSolver.cpp, AppendSubdecisionAxes "THE EXTORT
WAVE"). The extort axis now runs in two passes. Pass 1 records one SITE per plan that gets variants (fan / spare /
the `MTG_EXTORT_LATEST_FOLD=0` binary hatch, in list order) and builds nothing. Admission (wave on and a finite
decision budget only): wave r = every site's rank-r variants (rank = triggers paid), billed as admitted at one unit
per `MTG_EXTORT_WAVE_PRICE_PER` variants (default 1, the package wave's price; only where the provider prices plan
lists, i.e. Shades); rank >= W (`MTG_EXTORT_WAVE_W`, default 2) admitted only while the budget is unspent, and the
first refusal ends admission, so the admitted set is a rank-major prefix. Pass 2 emits in the eager loop's order
(plan, then odometer), so a list the budget does not bind is the old list exactly. Inert at an unlimited budget
(DecisionBudget() is nullptr: no reads, no bill). The base (decline all) and every one-payment variant always stay;
the spare variant is rank 1. The binary hatch is not waved. The census line reports budget state without calling
Exhausted() (a budget read changes cache storability). The old exhaustion-at-list-start form is the special case
"spent before the first site".

**Who can move.** The axis runs only with an extort card on the battlefield or cast in a plan (Crypt Ghast is the
only `extort` card in cards.json; only decks/Shades holds it), and the bill also needs `PlanListPricePer() > 0`
(ShadesProvider; Blood Sun's price is default OFF and Blood Sun has no extort). With the wave inert, the two-pass
restructure emits the same list in the same order. No other deck can move.

gi 145 single-thread probe (`logs/shades/fix4/probe145`, two processes concurrently, cap 3 GB): off 59.95 s / 274 MB /
T7; on 44.65 s / 189 MB / T7. Extort variants built 580,575 -> 203,291 (240,013 waited).

**Paired A/B, d5 b20, the same 56-game wide manifest** (card-score seeds 23261215+gi, game index gi, gi 0-47 + 62 84
97 129 145 161 186 188; `build/scratch/shades/wide4/wide56.json`; one pooled `mtg --batch` per arm, sequential, one
binary; `MTG_RSS_CAP_GB=8`; **12 workers** = `nproc`, chosen because part 3 measured a 1.28 GB process peak at 6
workers, far under the 10 GB box; outputs `logs/shades/fix4/wide/{off,on}.out`, compare
`logs/shades/fix4/wide_cmp.py`). Per-game thread CPU (12 workers on 2 HT P + 8 E cores, so inflated vs one thread and
vs part 3's 6-worker numbers; this run's arms also both carry the committed baseline profile, 2975dfff9):

| sample | off mean / median / max | on mean / median / max | win turns |
|---|---|---|---|
| gi 0-47 (unbiased) | 26.3 s / 6.2 s / 179.1 s | **23.2 s** / 6.7 s / 161.5 s | sum 268 = 268 |
| all 56 | 43.9 s / 9.7 s / 179.1 s | **37.3 s** / 10.0 s / 161.5 s | sum 318 = 318 |
| process peak RSS | 1.42 GB | 1.32 GB | |
| batch wall | 267 s | 229 s | |

**Every game's play digest is identical (56/56)**, so no game is slower or faster in turns and there is nothing to
recover at d8 b0. The wave removes work only. Tail: gi 84 179 -> 128 s, 145 174 -> 140 s, 161 165 -> 135 s, 97 128 ->
86 s, 23 165 -> 121 s, 46 179 -> 162 s. The median rises 0.3-0.5 s from small games whose units are unchanged (gi 12:
7,024 units both arms, 0.6 -> 1.1 s), which is core placement noise at 12 workers, not work.

Unit test: `Extort wave: rank-major, billed per variant, ...` (test_shades_cards.cpp, through the new seam
`SubdecisionAxesUnderBudgetForTest`, declared extern in the test, which opens a decision root and forces the wave on or off).
It covers: unlimited budget, identical list; an unbound finite budget, identical list and at least one unit per
surviving variant, deterministic; a spent budget, only rank 1 and spare variants; and a limit sweep where every
result is a rank-major prefix, monotone in the budget, one limit cuts inside a wave >= 2, and a large one reaches every rank.
(The axis builds more variants than survive the later filters, here 35 + 3 spare vs 16 + 3, and bills what it builds.)

Unit tests after the default flip (`logs/shades/fix4/unit.log`): Shades TU 16/16 (1,373 assertions); filters
Liliana / Visionary / Well / Revelation / flashback / Donate / Thoughtseize / extort / Ambition / tutor 230/230
(23,897); black_drain / bloodsun / clerics_well / elves / wellwisher / x_hydras files 281/281 (21,510).

## Stage 5f, part 5: the USER's prunes, unlimited-root counting (fixer 5, 2026-12-15)

USER rulings (verbatim): "Please work to prune things for shades. You might need to prune the tutors in particular to get
a doubler or an exsanguinate only. Nirkana Revenant is a good choice for doubler if we can spare the mana, since it can
also hit the opponent. Crypt Ghast is the cheaper alternative." / "Liliana should always +1 on the first turn unless -3
is lethal." / "There is no point is keeping no activation for Liliana while it is available. That can be pruned. The +1
is pure benefit."

- **(T) `MTG_SHADES_TUTOR_PRUNE`, DEFAULT ON** (ShadesProvider::TutorCandidates, the hook every tutor axis and the
  flashback package axis build from): Diabolic Tutor / Increasing Ambition fetch only Exsanguinate, Nirkana Revenant,
  Crypt Ghast, in that order. Fallback: fewer restricted copies in the library than the fetch can need (1; 2 for the
  package) -> restricted names first, then every other legal name (never uncastable, never a short package).
- **(L) `MTG_SHADES_LILIANA_PLUS1`, DEFAULT ON** (new hook OffersSwampsPumpShrink at the -3 emission): on her entry turn
  the -3 is offered only if it could be lethal. Sound upper bound used: a combat step still ahead (`is_pre_combat`) and an
  own creature that CanAttackFull (the -3 adds damage only as combat damage vs the goldfish; no Shades creature has haste).
- **(N) `MTG_SHADES_LILIANA_NOIDLE`, DEFAULT ON** (new hook EndOfTurnLoyaltyFold + `PerformEndOfTurnLoyaltyFold`, called at
  the top of BOTH end-step twins, GameEngine::EndStep and SimulateEndAndStartNextTurn, before the mana boundary): a turn
  never ends with an activatable Liliana idle; her +1 is applied as the last act of the last main phase. Every pass stays
  offered at every root (unit test); timing (main 1 / main 2, before / after the land) stays searched. Never in human play.
- **`MTG_PLAN_WORK_COUNT`, DEFAULT ON** (TurnSolver.cpp CountPlanWorkAtUnlimitedRoot). Root cause CONFIRMED structurally:
  the plan-list price and the package / extort waves bill only `DecisionBudget()`, which is nullptr at an unlimited root,
  so that work reached no meter. Now counted into gamework (abandon_units) at the same prices at an unlimited decision
  root; nothing is refused. CORRECTION to the screen's headline: "s30131 245K units / 1,037 s" is a batch-summary
  artifact -- the job's units= omits its ABANDONED game (gi 0: 2M units in 917 s) while cpu= includes it. Real rates:
  gi 0 0.46 s/1K units, gi 4 0.60 s/1K vs ~0.3 normal -- unmetered work, but ~1.5-2x, not 4x.
  Budgeted play: inert by construction (the branch needs g_decision_budget == nullptr inside an open root) and measured:
  base vs base + `MTG_PLAN_WORK_COUNT=0`, 56/56 digests identical, units identical.

**Paired wide A/B, d5 b20** (56-game manifest, one pooled batch per arm, 12 workers, MTG_RSS_CAP_GB=8, one binary;
`logs/shades/fix5/wide/`, compare `logs/shades/fix5/cmp.py`; base = T, L, N off). Thread CPU per game:

| arm | gi 0-47 mean / median / max | all 56 mean / median / max | turn sum 0-47 / 56 | batch wall | peak RSS |
|---|---|---|---|---|---|
| base | 26.3 / 7.3 / 174.4 | 41.3 / 11.1 / 174.4 | 268 / 318 | 256 s | 1.32 GB |
| T only | 15.2 / 4.5 / 91.7 | 23.1 / 7.1 / 91.7 | 267 / 316 | 144 s | 0.84 GB |
| L only | 23.7 / 6.6 / 172.2 | 39.4 / 11.0 / 172.2 | 268 / 318 (56/56 digests identical) | 247 s | 1.34 GB |
| L + N | 20.9 / 7.0 / 148.8 | 34.4 / 11.9 / 148.8 | 266 / 315 | 227 s | 1.16 GB |
| all (T+L+N) | **13.6 / 4.4 / 84.1** | **21.1 / 6.5 / 89.0** | 265 / 314 | 126 s | 0.64 GB |

Win-turn changes vs base: T: gi 23 T8->T7, gi 145 T7->T6 (none slower). L+N: gi 18 T6->T5, gi 34 T7->T5, gi 145 T7->T6,
**gi 35 T5->T6 (slower; d8 b0 recovery NOT yet run)**. All: gi 23 T8->T7, gi 34 T7->T5, gi 145 T7->T6 (none slower).

**Tutor census with the prune off** (base arm, `MTG_TUTOR_CHOSEN_RANK`, 23 real resolutions over 56 games): Gauntlet of
Power 0, Liliana of the Dark Realms 1 (Ambition); Swamp 6 + one Swamp+Swamp package; Dark Ritual 2 + one in a package;
Increasing Ambition 2; Exsanguinate 4 (+1 package); Nirkana 4; Crypt Ghast 2. With the prune: Exsanguinate 12, Nirkana 5,
Ghast 2.

## Stage 5f, part 6: M3 fold measured, gi 35, two more sound folds (fixer 6, 2026-12-15)

Commits: 97687d1b4 (unit-test fixes), 637286558 (Gauntlet colour fold; M3 verified), 689d2e0d3 (opponent-discard fold).
Outputs: `logs/shades/fix6/` (wide A/B `wide/`, compare `cmp.py`, gi 35 `g35/`, unit logs `unit*.log`).

**Unit tests.** The three new TEST_CASEs from part 5 had never compiled and two failed: the hand tutor's axis pins
`Plan::tutor_choice` (an index), not `Action::tutor_target`; and the main enumerator never emits the empty plan (the
hosts append the pass), so the idle check now reads `TurnSolver::IdlePassWithAxes` (the EE grove precedent). Final:
Shades TU 21/21 (2,147 assertions); name filters Liliana / Visionary / Well / Revelation / flashback / Donate /
Thoughtseize / extort / Ambition / tutor / Hymn / discard 761/761; files black_drain / bloodsun / clerics_well /
elves_provider / wellwisher / x_hydras / land_tap_bonus / pirates_provider 278/278 (pirates 20/20: the Linux
confirmation of the 50aa0a623 CI fix).

**(F) `MTG_SHADES_LILIANA_M3_FOLD`, DEFAULT ON, sound.** Card check: no card in the list has a dies trigger, a creature
count, devotion, a toughness or power reader other than combat damage; Exsanguinate's X is mana. An opposing creature
keeps every target. The entry-turn rule (L) is untouched (the fold only removes more -3s). One disclosed assumption,
shared with (N): the +1 shuffles, and a useless -3 was the only way to avoid that shuffle; a shuffle is equal in
expectation (USER: "The +1 is pure benefit."). Wide A/B d5 b20 (56 games): `allnom3` = old `all` 56/56 digests; `all`
vs `allnom3` 56/56 digests identical, units 10.21M -> 9.89M (-3.1%; 21 games fewer units, none more), batch wall 126 s both.

**gi 35 (seed 23261250) T5 -> T6 in the L+N arm.** Liliana never appears in the real game (opening Ghast, Gauntlet, 2
Bauble, 3 Swamp; Liliana not drawn by T6). Single game d5 b20: base T5, L+N T6, N alone (T, L, M3 off) T6, T alone T5.
So (N) moves it and only with the tutor prune off: the search's lookahead tutors Liliana with Diabolic Tutor (drawn T4),
and the end-step +1 then shuffles inside those lines, re-pricing the T2 choice under the budget (crack Bauble vs cast
the second one), one turn lost. With (T) on Liliana is not a tutor target and the game is the base game.
**d8 b0:** base T5 (79.5 s), L+N T5 (79.6 s, the identical line), shipped all-on T5 (2.7 s). Recovers.

**(G) `MTG_SHADES_GAUNTLET_BLACK`, DEFAULT ON, sound** (ShadesProvider::EtbChoiceCandidates; the Hydras green
precedent). Gauntlet of Power's five-colour axis -> black: every basic is a Swamp, every creature card black, opponent
spawns colourless, opponent lands never tap. Re-checked at runtime over every zone (a non-black basic or a coloured
non-black creature card opens the fan); MTG_UNPRUNE=etbcolor opens it. Wide A/B: units 9.89M -> 9.06M (-8.4%), mean CPU
20.7 -> 18.3 s, batch wall 123 -> 109 s; turns 314 -> 313 (gi 18 T6 -> T5), none slower; `=0` = previous digests 56/56.

**(O) `MTG_SHADES_OPP_DISCARD_FOLD`, DEFAULT ON, sound** (ShadesProvider::OffersDiscardSpellTarget). Thoughtseize /
Hymn at the opponent only while an extort trigger is reachable this turn (extort permanent of ours, extort card in
hand, or Diabolic Tutor / Increasing Ambition in hand or Ambition in the graveyard with one in the library). Nothing
reads the opponent's hand (re-checked: no Tourach watcher; spawns not land-gated, `freeturn::SpawnNeedsLand`), a cast
spell is read only by extort. Wide A/B: digests 56/56 identical; units 9.06M -> 8.71M (-3.8%); mean CPU 19.3 -> 17.7 s.

**Census (step 4, d5 b20, single-thread, shipped defaults before G/O; `build/scratch/shades/census6/`).** gi 145 / 84 /
46 / 161: 36.9 / 38.3 / 36.6 / 23.0 s, all T6. Units split: plan-list price (u_plan_price) and lookahead candidates
(u_la_cand) dominate; worst decisions 150-230K units vs the 18K budget (gi 84 T4 227K: Gauntlet x2 in hand -> fold G).
Considered and NOT built: Exsanguinate X below max -- not dominated (leftover mana can fund a Myriad / Bauble crack or a
later cast); it would be a lossy narrowing (default OFF, A/B first).

**Backstop re-screen (budget 0, abandon 2M units, 5 games, MTG_PLAN_WORK_COUNT on, final code 689d2e0d3)**: running at
handoff; see `logs/shades/fixer6-handoff.md` for the blocks found clean so far.

## Stage 5f, part 7: keep-gen rollout cost (2026-12-16)

Commit: f59c040bf (code + unit tests). Outputs: `logs/shades/perf/` (benches `*.out/.err`, `tools/`, A/B `ab7/`).
Binary: Release, MTG_PGO=0 on every arm; base = HEAD 84421452c behaviour (rebuilt, battery digest reproduced).

**Reproduction.** The keepgen battery (`tools/mk_battery.py`, `tools/fold.py`: 64 games, seed 0x9E3779B97F4A7C15+gi,
d1 b1, max_turns 8) reproduces 93e317229b3f6393 exactly. Keep rollouts were replayed with mtg-analyze
(`MTG_KEEP_REPLAY_LIST` / `_SAMPLE`, `MTG_KEEP_BENCH=1`, `MTG_DECISION_WORK_X=1000` as mullgen.sh runs it) on a deck copy.
* Per decision at b1 (900 units), the average charged spend was 3.8K units (overrun ceiling 25x = 22.5K); 80% of the
  wall sat in decisions of 100 ms-1 s at the ceiling. Single-thread census (30 rollouts): 2.09M units, of which the
  greedy subset walk 1.25M is metered but NOT charged (MTG_SOLVE_CHARGE is the shared lever), plan-list price 470K,
  lookahead candidates 250K. About 27 us per charged unit. perf: ApplyPlanDirectBody 43% incl., mana payment 20%,
  EnumeratePlansWithLand 19%, greedy walk 14%.
* 12 threads scale to only ~2.5x one thread (0.76 s per rollout alone, 3.27 s each at 12): memory-bound.
* The RSS (the abort): the slowest logged rollouts (Myriad x3 / Bauble / Arena hands) built plan lists of 117,359 and
  326,323 plans (105,461 / 238,723 of them two-Exsanguinate plans) at ~6 KB a plan; 12 such rollouts at once peaked
  at 4.0 GB, one decision charged 92K units (the price is billed after the list is built).

**Root causes and fixes (ShadesProvider only; no shared engine code).**
1. **The single-Exsanguinate fold never fired on the big lists** (`[shades-xdrain] key_hits=0`). Its own-death guard
   counted "3 life per action", so any plan of 7+ actions exceeded 20 life and was skipped. Nothing in this pool
   loses life in our turn except Thoughtseize's 2 (Arena's loss is at upkeep), so the guard now counts each action's
   real life cost. Sound (the dominating plan only gains more). The two giant lists are gone; the largest left in
   that rollout is 66,144 plans with 59,696 dropped. No flag (MTG_SHADES_XDRAIN_SINGLE=0 still disables the fold).
2. **(D) `MTG_SHADES_ALWAYS_LAND`, DEFAULT ON, a sound fold** (ShadesProvider::OffersLandDeferral). Pre-combat with
   the drop open, the no-land plans are dropped; the land plans (land first and land after activations) stay, and
   the hosts append the idle pass (IdlePassMissing), so "do nothing" is still offered. Nothing in the list reads a
   land in hand. The deferral stays offered while a better land can arrive this turn: Liliana in hand or on the
   battlefield (+1 brings an untapped Swamp), or a tutor whose search can reach a land (tutor prune off, or fewer
   than two restricted targets left in the library).
3. **(M) `MTG_SHADES_MYRIAD_MAX`, DEFAULT ON, a provider PRUNE** (ShadesProvider::LandSearchPickWidth), under the
   USER's "Please work to prune things for shades". Myriad Landscape's "up to two" kept the 0- and 1-Swamp picks
   (card data land_search_allow_partial). Every basic here is a Swamp, so the picks differ only in Swamps moved from
   library to battlefield, and a battlefield Swamp is never worse than one left in the library: 21 Swamps, no mill,
   no deck-out. What a partial pick could buy is only a different post-shuffle draw, i.e. clairvoyance. Not provably
   sound per seed, so it is measured below. A list not in the "maximal picks first" shape keeps the full fan;
   MTG_UNPRUNE=landpick lifts it.

**d1 b1 keep rollouts, before -> after** (per-rollout ms summed; win turns paired by seed):

| bench | base | F3 | F1+F3 | F1+F2+F3 (shipped) |
|---|---|---|---|---|
| 30 random size-7, 1 thread | 22.67 s | 21.74 s | 19.06 s | **15.11 s (-33%)**, peak RSS 394 MB |
| 60 random, 12 threads | 196.1 s, RSS 692 MB | | 196.1 s | **150.9 s (-23%)**, RSS 561 MB |
| 12 slowest logged, 12 threads | 438.0 s, RSS 4,006 MB | | 287.5 s, 2,583 MB | **161.8 s (-63%)**, RSS **1,142 MB** |

Win turns: no rollout slower in any bench; 1 faster in each random sample (7 -> 6), 5 faster among the 12 slowest
(turn sum 97 -> 89). The single slowest (logged 85.6 s) runs 6.96 s -> 4.4 s alone. Throughput at 12 threads is
about 4.8 rollouts/s (was 3.7); the floor (107,078 cells x play/draw x R=2) projects to roughly 25 h of rollouts.

**d1/b1 battery digest: CHANGED**, 93e317229b3f6393 -> db89d30b20d68bbf. 2 of 64 games' digests differ (gi 1, 27),
turn sum 350 = 350; units 1.50M -> 1.09M (-27%); batch wall is tail-noisy at 12 threads (base 15.8 / 18.8 / 22.2 s,
shipped 20.4 / 15.3 / 14.5 s over three runs each), peak RSS ~650 -> ~580 MB. The stopped journal (3,781 records)
cannot be resumed: its play digest is the old one.

**d5 b20 wide A/B** (56-game manifest, `build/scratch/shades/wide6/wide56.json`, 12 workers):

| arm | turn sum | units | mean CPU | batch wall | peak RSS |
|---|---|---|---|---|---|
| base | 313 | 8.71M | 18.4 s | 109.6 s | 603 MB |
| shipped (D+M+fold) | **313** (no game slower or faster; 4 digests differ) | 7.89M (-9.4%) | 15.4 s | 95.2 s | 503 MB |
| D + fold (M off) | 313 (4 digests differ) | 8.12M | 16.1 s | 97.7 s | 618 MB |
| M + fold (D off) | 314: gi 22 T6 -> T7 | 8.46M | 16.9 s | 102.7 s | 477 MB |

gi 22 (seed 23261237): the fold alone keeps T6, so the M prune moves it when D is off. At d8 b0 the M + fold arm
plays T6 (2.9 s) as the base does (3.6 s): it recovers. In the shipped arm no game moves.

**GT (Shades only; accepted 2026-12-16).** Smoke `--deck=shades,shades2hg`: d0 unchanged; d3 5.84 -> 5.82, d5
5.80 -> 5.79, 2HG 6.00 -> 6.00 (play differs); 1 slower game (d5 gi 70, seed 1071, T5 -> T6, from (D): with
MTG_SHADES_ALWAYS_LAND=0 it is T5) recovers at d8 b0 (T5, as the base). Regression: d0 and both budget-0 backstops
unchanged; d3 5.74 -> 5.72, d5 s2002 5.5667 -> 5.5533, d5 s3003 5.56 -> 5.54, 2HG 5.68 -> 5.6667; searched slower 2,
faster 9. Both slower games recover at d8 b0: 2HG gi 70 (seed 2072) d5 T5 -> T6, d8 T5 = base T5; gi 50 (seed 2052) d5
T6 -> T7, d8 T6 = base T6. `check_gt_logs.py`: consistent 1,798, stale 0. Other decks' GT untouched (provider-scoped).

**Unit tests** (test_shades_cards.cpp; compiled as a mini-link with test_mana_payment.cpp's doctest main, 68/68 cases,
3,098 assertions): new "life guard counts the plan's own life costs", "always-land" (each sub-case fails with the
flag off) and "Myriad max" (fails with =0).

**Remaining cost (shared engine, NOT changed here; for the parent/USER):**
* the greedy subset walk is metered but uncharged (60% of census units at d1 b1; MTG_SOLVE_CHARGE, not settled);
* at b1 the 25x pass overrun ceiling, not the 900-unit budget, bounds a decision;
* 12-thread scaling ~2.5x (memory-bound; Plan 848 B, Action 640 B, GameState 1,920 B);
* mana payment (TapForCostShared) ~20% of the profile.

## Stage 5f, part 8: the USER's discard rulings, the bucket merge, keep-gen speed (2026-12-17)

Commits on `wip/shades-analysis`: e7c33596f (discard fold + test), 10967334a (buckets.json merge, expected K 15),
1a418fe03 (max-X fold + test), 1ecd0fee8 (smoke + regression GT for shades, shades2hg). Outputs: `logs/shades/speed/`
(build, unit-test, regression and accept logs; `wide/` A/B outputs). All arms MTG_PGO=0, Release, 12 threads unless
stated. Base = 9538209a0 (play digest db89d30b20d68bbf).

USER rulings this part implements (verbatim, 2026-12-17):
1. *"We should probably merge Thoughtseize and Hymn if they do nothing. Their only usage seems to be to trigger the life
   drain from Ghast."*
2. *"If we haven't pruned those discard spells we probably should. They are only castable with the Ghast prune in
   Goldfishing."*
3. *"Overall, this seems too slow, though, even for this machine. 16 buckets is not that large."*

**(1) Opponent discard only with a Crypt Ghast in play at the cast** (`MTG_SHADES_OPP_DISCARD_FOLD`, ON; ruling 2).
* Where the check lives. `OffersDiscardSpellTarget` is asked once, by `CollectActions` at the enumeration ROOT, and
  every plan is a subset of those root actions, so the hook sees the plan root, not the cast-time state. So the check
  is split: the root hook keeps Thoughtseize / Hymn at the opponent while a Ghast is on our battlefield OR in hand, and
  `PlanListAdmit` then drops any plan that casts one at the opponent with no Ghast on the battlefield at the root and
  no Ghast cast in the same plan. Generic cast order (creature tier 10 before sorcery tier 20) puts that Ghast first.
* The old tutor clause is gone: a tutored Ghast reaches the battlefield only in a breakpoint continuation, which
  re-roots and sees it in hand / in play, so nothing is lost by refusing the discard at the outer root.
* Unchanged: the watcher clause (`OpponentDiscardWatcherCount`), `SpawnNeedsLand`, and the self-target fold (bin a
  flashback card). In Garruk's Wake is untouched (question below).
* Soundness argument is in the code comment: in a goldfish the only effect of a discard at the opponent is the extort
  trigger; with no extort permanent there is no trigger, and nothing reads the opponent's hand.
* Unit test "Shades opponent-discard fold" (nothing: not offered; Ghast in play: offered and planned; Ghast in hand:
  every discard plan casts the Ghast; tutor / Ambition alone: not offered). It fails with the flag at 0.

**(2) Bucket merge** (ruling 1). `decks/Shades/Shades.buckets.json` merges Thoughtseize + Hymn to Tourach, `why` quoting
the ruling. `value_play.expected_buckets` 16 -> 15. K CHECK (discovery run with the final binary on a deck copy, 3131 s at 12 threads): "16 raw buckets ... force-merge
applied: -> 15 buckets ... K check OK: K=15 matches value_play.expected_buckets". The fresh discovery cache (play digest
5dbc257900352a77, policy_fp = the merge) was installed as `decks/Shades/Shades.keepmodel.gencache.json` (gitignored; the
old db89 cache kept at `logs/shades/speed/gencache-db89-old.json`), so the next `mullgen.sh run` should skip the ~50 min
discovery if its binary reproduces the digest (PGO is byte-identical to Release).

**(3) Speed of a d1 b1 keep rollout** (ruling 3).
Where the time goes (perf over 96 typical rollouts, inclusive): ApplyPlanDirectBody 52% (applying plans in the
lookahead and playouts), SimulateToEnd 40%, EnumeratePlansWithLand 25%, FSLineWin 20%, TapForCostShared (mana payment)
18%, BpEnumEntryFor / continuation lists 11%, the greedy walk (SolveUncachedBody) 9%, CollectActions 7%, the sub-decision
axes 5%, operator new 4%. The flat profile is diffuse: no single hot function. Single-thread census (30 rollouts):
of the metered units the greedy subset walk is 52% and is metered but NOT charged to the budget, the plan-list price
31%, lookahead candidates 11%. 98.9% of wall is in the FullSearchLineHybrid root at pre-combat main 1, and 67% of wall
sits in decisions of 100 ms-1 s, i.e. at the 25x overrun ceiling. 12 threads give ~2.5x one thread on this i5-1235U
(2 P + 8 E cores, 15 W): hardware-bound.
* The slowest lists (up to 285K plans) are built by hands holding Increasing Ambition / Diabolic Tutor / Liliana:
  62K plans before the sub-decision axes, 280K after; the multiplier per cast set is Exsanguinate's X fan (0..14) x
  the Thoughtseize target x axis variants.
* **Max-X fold** (`MTG_SHADES_XDRAIN_MAXX`, ON, a sound fold; 1a418fe03). Within an exact class of one-Exsanguinate
  plans (same land, same actions but X, same plan fields), X = a is dropped when X = a + 1 is in the class and the mana
  left above X = a + 1 is at least C, an upper bound on what a breakpoint continuation this turn could spend: C = 0
  with no hand entry; otherwise uncast hand + graveyard flashback + land-search costs + per-tutor fetch bounds;
  unbounded (no fold) on a draw, a non-Liliana loyalty ability, or a fetch that can reach a hand entry. Unused mana
  has no reader. It runs AFTER the single-Exsanguinate fold, which needs its exact X = a + b + 2 sibling still
  admitted (a first build ran it before and blocked that fold: caught by the existing unit tests). Unit test added
  (6 Swamps: X set {4}; tutor plans keep several X); it fails with the flag at 0. It drops ~11% of plans over 30
  sampled rollouts, but almost nothing on the biggest lists, where tutors / Ambition leave C unbounded.
* Repeated identical enumerations seen in the dump (one T7 list of 35,215 plans built 7x) are all inside the 64-game
  play-digest battery, not the keep rollouts: no memo miss to fix.

d1 b1 keep rollouts, same 120 rollouts (the 24 slowest logged + 96 sampled; `bench.sh`, 12 threads; includes the
~10 s battery):

| arm | user CPU | wall | rollouts/s | CPU-s / rollout | sample mean | peak RSS | win-turn sum |
|---|---|---|---|---|---|---|---|
| base 9538209a0 | 1517 s | 150.6 s | 0.80 | 12.6 | 2.71 s | 6.04 GB | 835 |
| + discard fold | 1454 s | 146.7 s | 0.82 | 12.1 | 3.08 s | 4.81 GB | 827 |
| + max-X fold (shipped) | 1528 s | 161.3 s | 0.74 | 12.7 | 2.71 s | 6.10 GB | **823** (0 slower, 11 faster vs base) |

**The keep-rollout throughput did not move**, within the noise of a 12-thread memory-bound run. At d1 b1 the work per
decision is set by the budget, the 25x overrun ceiling and the uncharged greedy walk, not by the list sizes: freed
budget is spent searching deeper (the win-turn sum falls 835 -> 823). Per the USER's collapse rule that is the budget
being spent better, but it does not answer ruling 3. The levers that would move it are all outside provider scope and
USER-owned (reported, not changed): `MTG_SOLVE_CHARGE` (charge the greedy walk, about half the metered work); the 25x
overrun ceiling, which ends most decisions; the generation setting itself (d1 b1); and a budget-staged X wave (a
re-pricing, inert at unlimited budget, needing engine work and an A/B).

**(4) Validation.**
* Unit tests (mini-link of test_shades_cards): 69/69 cases, 3161 assertions pass.
* Held-out A/B, d5 b20, 240 games never used before (seed 23262215+i, game_index 1000+i;
  `build/scratch/shades/wide/held240.json`): base turn sum 1345 -> 1341; **0 slower**, 4 faster (gi 69, 77, 148,
  158); 18 digests differ; units 25.36M -> 21.66M (-14.6%); mean CPU 13.1 -> 11.6 s per game (-12%); batch wall
  308 -> 274 s; peak RSS 845 -> 788 MB.
* Smoke + regression, `--both --deck=shades,shades2hg` (one pooled batch, 2610 games, makespan 23 min):
  smoke d0 6.964 -> 6.966, d3 5.82 -> 5.80, d5 5.79 -> 5.76, 2HG 6.00 -> 5.92; regression d0 6.911 -> 6.913,
  d3 5.72 = 5.72, d5 s2002 5.553 -> 5.540, d5 s3003 5.540 -> 5.533, 2HG 5.667 = 5.667. Net turn total -5.
  Searched depths: smoke 0 slower / 6 faster, regression 1 slower / 4 faster.
* Every slower game, at `--depth 8 --budget-ms 0`: shades2hg regression gi67 (T6 -> T7; draws diverge from T4, a
  fetch/shuffle) plays T6; shades smoke d0 gi233 (T7 -> loss) plays T5; shades regression d0 gi881 (T6 -> T8)
  plays T5. All recover.
* Checked by hand: regression d5 gi65's new "Thoughtseize -> ?" is a self-target that bins Increasing Ambition for
  flashback (the trace shows the target "you"), not an opponent discard without a Ghast.
* GT accepted (1ecd0fee8); `test/check_gt_logs.py` consistent.

**Open for the USER:**
* In Garruk's Wake (2 copies) is a 9-mana one-sided wrath, dead in the goldfish (it hits only opposing creatures and
  walkers; the spawns never block). Should it get the same treatment as the discard spells: never cast, and merged
  into a "dead card" bucket? Default: left unchanged, as briefed.
* Keep-gen speed (ruling 3): the provider-scope folds did not raise d1 b1 throughput. The candidates above
  (`MTG_SOLVE_CHARGE`, the overrun ceiling, the generation setting, an X wave) are the USER's to pick.

## Stage 5f, part 9: the USER's prune round 2 -- four rules, the extort-excess fixes, the discard-into-X fold, the tutor rule's readings (2026-12-17)

Commits on `wip/shades-analysis`: ac88b02c7 (the four rules + tests), c3f10164f (extort-excess fix 1 + test),
1ea8e13de (the discard-into-X fold + test), a44267f51 (EX fix 2), 31a8401a4 (EX fix 3 + the win-turn reading),
e2dff6331 + fa0c5691f (win-turn projection fixes), 0d4eac083 / e180dd01b (the wasted-ritual fold, reverted),
69af8749c (castable-now the default reading), 91c63294b (smoke + regression GT for shades, shades2hg). Outputs:
`logs/shades/speed2/` (rules round), `logs/shades/speed3/` (fix 1, fold, fix 2), `logs/shades/speed4/` (fix 3, the
readings, the final measurements, regression, accept). All arms
MTG_PGO=0, Release, 12 threads. Base for the A/B = 1acc524ae src (the part 8 tree, play digest 5dbc257900352a77).

USER rulings this part implements (verbatim, 2026-12-17; the second came mid-part, on the tutor rule):
> "Let's discuss what is on the table. Exsanguinate should just max x if used so that should not be a serious branch.
> Same with pumps for Nirkana Revenant. Extort should be designed to use only excess mana as well. Liliana modes should
> be straightforward for the most part. We could probably get away with +1 all of the time unless we have lethal with the
> -3 or 6 or more counters. That could drop the cost. Tutors I would be up for pruning further if we need to. For example,
> if exsanguinate doesn't give lethal this turn or ensure lethal next turn and Nirkana revenant could be played I would
> take the Revenant, since it can do more damage next turn via pump + 4 power. We could also drop the Exsanguinate option
> if low on mana and doublers."

> "I guess one option for the prune would be to calculate win-turn. That is the surefire way to avoid any edge cases."

**(1) The four rules** (ac88b02c7; each `EnvOn(..., true)`, restrict-only, never in human play or under MTG_UNPRUNED):
* `MTG_SHADES_X_ALWAYS_MAX`: the max-X fold with C = 0 (no hand-entry exception).
* `MTG_SHADES_EXTORT_EXCESS`: `DecisionProvider::ExtortExcessOnly`. The extort axis offers no fan: every plan with a
  trigger is set IN PLACE to its pay-when-spare form, reserve = the plan's non-cast spends + per tutor cast the largest
  mana value it can fetch, per fetched card.
* `MTG_SHADES_LILIANA_LETHAL_ONLY`: the entry-turn -3 lethal bound (a combat step ahead, an own attacker) on every turn.
* `MTG_SHADES_TUTOR_LETHAL` (as first shipped; superseded by the readings of (7)): the tutors fetch Exsanguinate only when it is lethal this turn (an upper bound on the turn's
  mana and combat) or next turn (this board untapped, no draws); else Nirkana Revenant when next turn's mana casts it;
  else {Nirkana, Ghast}.
* Nirkana's pump: checked, never a searched branch (no flag).
* "Drop the Exsanguinate option if low on mana and doublers": not implemented as a separate rule; the tutor rule (TL)
  already drops the Exsanguinate fetch unless it is lethal this turn or next.

**(2) The extort-excess defect and its fix 1** (c3f10164f). The rules round's held-out A/B had two 2HG games slower that did
not recover at d8 b0 (gi 334 T4 -> T5, gi 258 T5 -> T6); `MTG_SHADES_EXTORT_EXCESS=0` alone restored both.
* gi 334, T2, root dump (`MTG_FS_ROOT_DUMP=2 MTG_FS_ROOT_DUMP_SIM=1`): the Diabolic Tutor -> Crypt Ghast continuation
  scored "no win by T4" (rollout from T3 with hand Exsanguinate, Ambition, Ghast, Swamp), where the flag-off tree had
  found the T4 win (T3: Swamp + second Ghast + crack Myriad Landscape; T4: Exsanguinate X = 13, 26 drain in 2HG).
* Unit replay of that T3 board: under the rule, "Swamp + Crypt Ghast + crack Myriad" applied as "Swamp + Crypt Ghast +
  extort paid" with the Myriad UNCRACKED (2 Swamps short on T4). The spare probe (`PayDrawPlayoutSpare`) asks whether
  the rest of the line stays payable on the board as it stands, and it counted the untapped Myriad's {C}, though the
  plan's own {2},{T},sacrifice crack taps it. So the trigger paid {W/B} out of the crack's {2} and the crack failed. With
  the decline-all base removed by the rule, no variant of that plan cracked the Myriad, so the line was unfindable.
* Fix: in the excess-only block (`AppendSubdecisionAxes`, TurnSolver.cpp), each activation whose cost taps an untapped
  mana source of ours adds that source's yield (`PermanentManaYield`) to the spare reserve. This offsets exactly what the
  probe over-counts. The USER's rule still holds: one variant per plan, paying only from excess mana.
* Result: gi 334 T4 and gi 258 T5 again at d5 b20, byte-identical digests to the flag-off run (gi 258 5.6 s instead of
  88.7 s). Unit test "a {T}-cost activation's mana source is not spare": on the pre-fix tree it fails (Myriad stays
  uncracked, opponent 28 -> 27).
* Not fixed, noted: the beyond-horizon greedy playout (`MarkPlayoutPayDraw`) uses the same reserve rule, so a playout's
  extort / Leaf-Crowned Visionary payment can still starve a {T}-source activation. It has the decline-free shape only
  beyond the horizon (a permitted greedy); changing it moves other decks' play (Elves), so it is left for a separate,
  measured change.

**(3) The discard-into-X fold** (1ea8e13de; `MTG_SHADES_DISCARD_XDRAIN_FOLD`, DEFAULT ON, a sound fold). A plan P casting
Thoughtseize / Hymn to Tourach at the opponent and ONE Exsanguinate at X = a is dropped when the same plan without the
discard(s) is admitted at its class's top X = m with m >= a + c (c = the discards' mana value) or m lethal.
* Proof (in the code comment). Let F = what the board can still make minus what the rest of the line owes minus the spare
  reserve. Casts leave F unchanged, rituals and lands add the same to both plans, and an unpinned extort payment costs 1
  and happens only while F >= 1 (pay-when-spare) or never (decline-all). The start gap is F_P - F_Q = m - a - c >= 0 and
  moves only when exactly one plan pays, so drain_P - drain_Q = -c - F_P,end + F_Q,end. If P pays nothing, drain_P = a <=
  m - c. If it pays, F_P,end >= 0, and F_Q,end <= 0 because m is the top payable X and only land-search activations
  (tapped lands) may follow Q's Exsanguinate; so drain_P <= drain_Q - c. Lethal m wins at the resolution. Whatever P keeps
  is matched point for point by Q's extra drain, and kept mana buys nothing better here (the max-X fold's argument).
* 2HG: an X point and an extort payment each cost one mana and drain every head, so the argument holds per head; the
  discard drains nothing itself.
* The check found one hole in the old "nothing reads the opponent's hand" argument: the passive opponent PLAYS LANDS from
  its hand, so a Hymn can bin a gain land (or the opponent's oldest-first cleanup shed can move one), which changes its
  life. Guard: the fold runs only when no card in either head's hand or library has a land face that changes life when
  played (`etb_lifegain`, a fetch). Further guards: no discard watcher / spawn land gate; P has no hand entry, draw,
  loyalty activation or late land; Q's hand ends the turn at <= 7.
* Unit test (1v1; 2HG at team life 30; lethal; an opposing Blossoming Sands disables it); fails with the flag at 0
  (`logs/shades/speed3/flag_off_checks.log`). Unit tests 76/76 (mini-link of test_shades_cards).
* Surfaced: the existing opponent-discard fold (part 8, the USER's ruling 2) carries the same unguarded assumption
  ("nothing reads the opponent's hand"); a Hymn at the opponent with no Ghast can, in principle, bin a gain land. It is
  a USER-ruled prune, so it is unchanged; noted here.

**(4) Measurements** (base = 1acc524ae; "rules" = ac88b02c7; "new" = 1ea8e13de):

d1 b1 keep rollouts (`rb.sh`, mullgen's settings, MTG_KEEP_BENCH, 12 threads; same 120 random + 24 slowest):

| arm | 120 random: wall | rollouts/s | per-rollout sum | user CPU | RSS | win-turn sum | 24 slowest: wall | sum | turns |
|---|---|---|---|---|---|---|---|---|---|
| base | 23.6 s | 5.1 | 244.3 s | 292 s | 645 MB | 789 | 88.3 s | 935.6 s | 187 |
| rules | 10.1 s | 11.9 | 113.2 s | 160 s | 369 MB | 785 | 39.6 s | 380.8 s | 171 |
| new | 10.0 s | **12.0** | 112.2 s | 139 s | 355 MB | 785 | 40.6 s | 398.4 s | 171 |

The fix and the fold leave every bench rollout's win turn unchanged (0 changed vs rules). Play digest (d1/b1 battery)
5dbc257900352a77 -> 4713cd6f6d7ee886 (rules) -> **0b5eb88fbe8b286b** (new). At 12.0 rollouts/s the 1.5M-rollout fast
table projects to ~35 h at 12 threads (within the 10-15/s target).

d5 b20 held-out A/B, 360 games (240 std + 120 2HG, seed 23270000+i, gi 3000+i, `held360.json`):

| arm | turn sum | vs base | slower / faster | mean CPU / game | units | batch wall |
|---|---|---|---|---|---|---|
| base | 2035 | | | 12.84 s | 41.3M | 434 s |
| rules | 2022 | -13 | 5 / 17 | 9.81 s | 19.4M | 331 s |
| new | **2019** | **-16** (std -15, 2HG -1) | 2 / 17 | 9.77 s | 19.3M | 330 s |

New vs rules: 3 faster (gi 256, 258, 334, all 2HG), 0 slower, 13 digests differ.

d8 b0, new binary, every slower game: gi 208 T7 at d5 (base T6) plays **T6** at d8 b0; gi 351 T6 at d5 (base T5)
plays **T5**. Both recover. (gi 256, 258, 334 are no longer slower.)

**(5) Extort-excess fix 2** (a44267f51). A plan whose line opens a breakpoint continuation this phase (a tutor or draw,
a planeswalker cast or loyalty activation, or a walker of ours in play) also holds the mana value of every nonland hand
card it does not cast and every flashback cost in our graveyard. Regression d5 s3003 gi1 T4: "Liliana" paid extort from
the third Swamp's spare {B}; after her +1 found a Swamp the continuation had 3 mana for the second Ghast's 4, and the T5
kill was unfindable. d8 b0: gi1 T7 -> T5, regression d0 s2002 gi585 T6 -> T5.

**(6) Extort-excess fix 3: the hold is soft** (31a8401a4). Fix 2's hold made smoke d5 gi67 slower (T5 -> T6, not
recovered at d8 b0). Cause, confirmed by a unit replay on a44267f51: T4 plan "Swamp + Crypt Ghast + Increasing Ambition"
held 10 (6 per fetch for a Nirkana + 4 for the Ghast the plan itself casts, matched by a post-land hand index that pointed
at the wrong card), the leftover was 1-4, so every trigger declined; the T5 kill (X = 13 + 4 combat) was one drain short.
Fix: (a) continuation hand items are matched by card NAME against the plan's casts; (b) the hold is soft
(`MihailPayChoices::res_hold` = the items' sum, `spare_flags` bits 2-5 = the cheapest item): `PayDrawPlayoutSpare` adds the
hold only when the line's bill plus the cheapest item is payable before the payment. Mana that buys no held card is
excess. Unit test "the hold is soft (gi67 T4)" fails on the old code (opponent stays at 20).

**(7) The tutor rule's readings** (TL, inside `MTG_SHADES_TUTOR_LETHAL`; all lossy, the USER's rule). Three readings:
* **next-turn Nirkana** (ac88b02c7 as shipped; `MTG_SHADES_TUTOR_NEXTTURN_NIRKANA=1`): Exsanguinate if lethal this turn or
  next, else Nirkana alone when next turn's mana casts it, else {Nirkana, Ghast}. It lost 8 games that did not recover
  at d8 b0 (smoke gi40, gi67, regression gi835, gi980, gi388, gi677, gi24, 2HG gi0).
* **castable-now** (DEFAULT, 69af8749c): "could be played" = castable THIS turn after the tutor resolves (mana now +
  rituals + rocks + an open land drop >= its mana value); else every (T) name.
* **win-turn** (`MTG_SHADES_TUTOR_WINTURN=1`; the USER's second suggestion): for each (T) name, a deterministic projection
  (known hand, NO DRAWS, horizon this turn + 4) of the earliest kill with that card added: one land drop per turn, Swamp
  yield + Ghast / Nirkana / Gauntlet doublers, rituals and rocks, Exsanguinate at max X (from hand, or via a tutor in hand /
  Ambition's flashback), extort from leftover mana, Nirkana attacking with leftover-mana pumps from the turn after its
  cast, creature power, Liliana (-3 kill, -6 emblem, else +1 finding a Swamp), 2HG per-head drains. Every name tying the
  minimum is kept; none within the horizon keeps every name. At a non-resolution read (the axis's turn-start sizing) it
  returns the union of the "all of this turn's mana left" and "none left" projections, so sizing never undercounts.
  Fixes found on the way: library Cards carry no subtypes until looked up (held-out gi388: no Swamp for Liliana's +1),
  Liliana's -6 (gi835), a ritual burned on an unaffordable deploy (held-out gi144).
  **No-draw caveat:** the projection ignores draws, so a find that is best only after a likely draw is not preferred.
* `tutorpin::t_resolving` marks a real resolution; `tutorpin::t_fetch_count` gives the rule the fetch's real card count
  (a hand Ambition finds 1, the flashback package 2).

| reading | 8 games d5 / d8 b0 | 360 sum (net vs 2035) | slower | not recovered at d8 b0 | CPU s/game |
|---|---|---|---|---|---|
| next-turn Nirkana (v4) | 8 lost / 8 lost | 2021 (-14) | 4 | the 8 games | 11.87 |
| castable-now (v5) | all at GT | **2021 (-14)** | 3 (126, 315, 351) | **none** | 13.02 |
| win-turn (v6) | all at GT | 2024 (-11) | 6 (6, 26, 285, 315, 327, 351) | gi 26 (T7 vs base T6) | 11.63 |

Win-turn vs castable-now: +3 turns (4 slower, 2 faster). The coordinator's bar was "replaces castable-now only if it beats
or matches it", so castable-now ships. Win-turn costs ~9-11% less CPU per A/B game. Its two extra losses (gi 3026,
gi 3144 at v6) start with a T1 TIE-BREAK, not the rule: every root plan reads "no win by T9" (the search sees no draws), and
the committed plan was "Swamp + Dark Ritual", the ritual cast into nothing. In gi 3026 the real T3 resolution kept all
three names under both readings, and the search took Exsanguinate (castable-now's search took the Ghast).

**(8) The wasted-ritual fold: built, measured, reverted** (0d4eac083, reverted e180dd01b). A plan casting a Dark Ritual
whose mana its line never spends is dominated by the same plan without it. The guards were: no extort, no X, no
breakpoint, no combat pump and a hand of 7 or fewer. The fold is sound and removed the T1 waste (gi 3144 recovered). But
the 360 moved the wrong way under both readings (win-turn 2024 -> 2026, castable-now 2021 -> 2023), and smoke d5 gi67
played T6 at d5 and at d8 b0 (GT T5). The fold changed the mulligan's bottom playouts, and gi67 kept a different 5 cards.
It is a proposal for the USER, not shipped.

**(9) Throughput.** The "2x" fix-2 regression the sequential benches showed was host noise: the same binary ran 10 s ->
13 s -> 22 s on different occasions (this box shares its CPU with another container). A paired bench runs the arms
CONCURRENTLY on three 4-cpu sets, rotated over three rounds (`build/scratch/shades/speed4/latin.sh`). Per-rollout ms sums,
120 random keeps at d1 b1: 1ea8e13de 468k, castable-now 516k, win-turn 518k (+10% from fixes 2-3; win-turns identical).
Final paired bench (same design, final binary): 1ea8e13de 521k, castable-now 602k (+15.5%), win-turn 575k (+10.5%),
win-turn sums identical (785). On a quiet box 1ea8e13de ran 12.0 rollouts/s at 12 threads, so the final binary projects to
~10.4/s (win-turn ~10.9/s), inside the 10-15/s target.

**(10) Final binary** (69af8749c; castable-now, fixes 1-3, no ritual fold):
* 360 held-out A/B: **2021 vs 2035, net -14** (std 1365 -> 1352, 2HG 670 -> 669), 3 slower / 16 faster, digests
  identical to the castable-now v5 arm (0 differ). Mean CPU 12.95 s/game vs base 12.84 and 9.77 for 1ea8e13de (a
  sequential measurement on a shared host; units 23.9M vs 41.3M base).
* d8 b0 on every slower game: gi 3126 T7 (base T7), gi 3315 T6 (base T6), gi 3351 T5 (base T5): all recover. gi 3001
  plays T5 at d5 (= base, not slower). Smoke d5 gi67 plays T5 at d5 and d8 b0 (GT T5); all eight tutor-rule games at GT.

**(11) Smoke + regression GT** (`MTG_PGO=0 bash test/regression.sh --both --deck=shades,shades2hg`):
every case's average is equal or faster (e.g. shades2hg regression d5 5.6667 -> 5.5733, smoke d5 5.7600 -> 5.7300).
12 games slower, 8 of them at d0. Four smoke d0 games went from a win to UNWON at max turns: gi 227, 230, 370 and 919.
Regression d0 gi 96 also went unwon. All 12 play at or under GT at d8 b0 (`logs/shades/speed4/slower.txt`; d8 run
`build/scratch/shades/speed4/d8_gt.out`), so no flag-off attribution was needed. Accepted both tiers (91c63294b).
`check_gt_logs.py`: consistent 1798, stale 0, missing 0. The d0 games that are now unwon are the greedy runner's (a
lighter bar). They are noted, not chased.

**Open for the USER:**
* The tutor rule's reading: castable-now ships (360 -14, nothing unrecovered); win-turn (-11, gi 3026 unrecovered, ~10%
  cheaper) is behind `MTG_SHADES_TUTOR_WINTURN=1`. The no-draw caveat applies to win-turn.
* The wasted-ritual fold (sound; reverted because the measured noise went against it). Ship it or not?
* In Garruk's Wake never cast (lossy; from part 8, still open).
* The remaining metered work is the uncharged greedy subset walk (`MTG_SOLVE_CHARGE`, USER-owned; part 8).

## Stage 5f, part 11: the play batch -- the wasted-ritual fold ON, the USER's cleanup discard order, the SOLVE_CHARGE_W A/B (2026-12-20)

Commits on `wip/shades-analysis`: 6a58957ba (fold re-applied), a241c27aa (discard order + test), 04ca5ee9b (fold fix: the
Bauble / Myriad crack guard + test), bddc44b32 (smoke + regression GT for shades, shades2hg). Outputs:
`logs/shades/playbatch/` (builds, unit tests, abstat.py, cmpgames.py), heavy scratch `build/scratch/shades/playbatch/`
(ab5 = first A/B, ab6 = after the fix, logs/ = per-game JSON logs, d8slow = the d8 b0 checks).

USER rulings this part implements (verbatim): on the fold, *"This is the kind of thing we could include but just test
against a stable hand when it falls short."* and *"Either way this fold should be on at the end."*; on the discard order,
ruling (8) and every amendment in the 2026-12-18 Checkpoint entries (quoted again in the code comment); on charging,
*"I'm not sure of the benefit either at play settings, but it does seem a bit weird that we don't charge the playout
costs in any manner."*

**(1) The wasted-ritual fold, re-applied and FIXED.** 0d4eac083 re-applied as 6a58957ba (default ON, now read through
heurarm slot `SHADES_RITUAL_WASTE_FOLD` so the A/B arms pool). The first held-out A/B (ab5) had the fold arm 10 slower /
6 faster (+4 turns). Every slower game was replayed with a JSON log in both arms: the KEPT HAND AND BOTTOM WERE IDENTICAL
in all 10, so these were the fold's own losses, not a changed keep. The mechanism (gi 5232, 5121, 5233): "Dark Ritual +
Wayfarer's Bauble" -- the ritual pays the Bauble AND its {2},{T} crack -- was folded onto "Bauble". The crack is not an
action in the plan but a plan field applied after the casts from leftover mana, so the ritual-free sibling sits in the list
with the same crack pin even though its crack cannot be paid; list membership did not certify the sibling's whole line,
and the T1 land search was lost (gi 5121 then cast Exsanguinate X=0 to spend the floating mana). Fix (04ca5ee9b): no fold
when the plan casts or plays a card with `land_search_activation_cost` (Bauble, Myriad Landscape) or one is on our
battlefield; only casts and the land drop in an eligible plan. Unit sub-case "a ritual that pays an ACTIVATION is not
folded" (0 such plans before the guard).

**(2) The USER's cleanup discard order** (a241c27aa; `MTG_SHADES_DISCARD_KEEP`, default ON, heurarm slot
`SHADES_DISCARD_KEEP`). **It REPLACES the generic rule** for this deck: Shades had no cleanup-discard policy (the generic
highest-MV shed ran; 5i). The part 8 "bucket merge" is the keep table's `buckets.json` (a mulligan classifier) and is
untouched; nothing in the mulligan path reads the cleanup order. Provider ORDER only: `ShadesProvider::
CleanupDiscardCandidates` returns the full ranking through `CleanupDiscardRankingWithOrder` (staged cards stay protected),
the house mechanism takes index 0 (CleanupDiscardSearchWidth 1, as for every bucket precedent), and it is re-asked after
every shed (`CleanupDiscardShedStable` false). Keep order, first kept to first shed:
1. Exsanguinate: 1. A tutor fills the empty slot here.
2. Doublers, 2 slots net of the board: board + hand ranked together, the top 2 fill the slots. 1st Nirkana > 1st Ghast >
   {1st Gauntlet, 2nd Nirkana: Gauntlet first while MANA < 6, the 2nd Nirkana at 6+} > 2nd Ghast > the rest. Liliana is
   not a doubler. A tutor fills each slot no doubler fills, right after the kept doublers. (A Ghast + Gauntlet on the
   board do not take the Nirkana's place: ranked together, the hand Nirkana is in the top 2.)
3. Mana: lands (Swamps first) up to the land quota, then Dark Ritual (2 early, 1 late), Sol Ring, one Bauble, Liliana
   while MANA < 6, then (early) the one Arena when the land quota is unfilled. Quota: late 2 (1 with 2 Dark Ritual + Sol
   Ring in hand), never 0; early the larger of that floor and the lands that bring board + kept lands to the largest
   mana value among the kept hand doublers (Ghast 4, Gauntlet 5, Nirkana 6), at most 4.
4. Tutors: one (Diabolic before Increasing Ambition, cheaper). Early, with none left for this slot, the Arena.
5. Extra space: a 3rd land (early), Liliana at MANA 6+, the Arena (late; early when no slot needed it).
6. Overflow: further doublers by rank, Rituals, rocks, tutors, Exsanguinates, Lilianas.
7. Shed first: Wake > Hymn > Thoughtseize (highest mana value first), then a 2nd Arena (an Arena on our battlefield counts
   as the first), extra Baubles, lands above the quota (a Myriad before a Swamp).

Agent readings (stated to the USER; the spec is silent): MANA = our lands on board + our rocks' output on board + lands,
Baubles (1 each), rocks (their output) and Dark Rituals (net +2 each) in hand; the floor applies early too (the early
target can only raise it); "unfilled mana slot" for the Arena backup = lands + Baubles kept below the land quota; the
tutor tier holds one tutor; a 2nd Ghast ranks after Gauntlet / 2nd Nirkana (a mix curves out); the overflow tier (6) sits
between the extra space and the shed-first group; an extra Liliana (legend rule) is overflow; early with every slot
filled, the Arena is extra space. Unit test "Shades cleanup discard: the USER's keep order" (12 sub-cases).

**(3) Held-out A/B** (one pooled batch, 5 arms x 600 games, seed 23310000+i, game_index 5000+i, 400 std + 200 2HG,
d5 b20, profile + keep table attached; the arms are heurarm flags on one binary, and the flags-off arm was checked
byte-identical to the committed tree's binary on 32 other games, 32/32). After the fix (ab6):

| arm | turn sum (std / 2HG) | vs base | slower / faster | t | units | CPU |
|---|---|---|---|---|---|---|
| base (both off = committed tree) | 3221 (2139 / 1082) | | | | 8.36M | 1703 s |
| fold only | 3220 | -1 | 2 / 3 | -0.45 | 0.963x | 0.978x |
| **new (fold + discard)** | **3221** | **0** | 3 / 3 | 0.00 | 0.972x | 0.976x |

The discard order changes one game in 600 (new vs fold: 1 digest differs, gi 5337 T6 -> T7). Cleanups are rare here
(5i: 10 in 400 d3 games). Before the fix (ab5) the fold arm read +4 (10 / 6), new +5.

Slower games (new vs base), kept hand checked identical in each: 

| game | base -> new (d5) | first difference | d8 b0 (new) |
|---|---|---|---|
| gi 5299 | T6 -> T7 | T2: new spends Dark Ritual on Bauble + crack; base holds it for a T3 Liliana | T6 (= base) |
| gi 5390 | T5 -> T6 | T2: new plays Myriad; base plays Swamp + Ritual + Liliana (a walker plan, not eligible for the fold: a search-depth difference) | T5 (= base) |
| gi 5337 | T6 -> T7 | T1 (the discard order, through the rollouts' cleanups): new casts Exsanguinate X=1, the fold arm Bauble + crack | T6 (= base) |

All three recover at d8 b0 (both arms run there: base T6, T5, T6).

**(4) SOLVE_CHARGE_W at play settings** (same batch, arms on the new tree; `"flags": {"MTG_SOLVE_CHARGE": true}` +
`solve_charge_w`). NOT adopted: a USER-owned default.

| arm | turn sum | vs new (live, uncharged) | slower / faster | paired t | units | CPU |
|---|---|---|---|---|---|---|
| live (off) | 3221 | | | | 8.13M | 1661 s |
| W=16 | 3224 | +3 (+0.0050/game) | 3 / 0 | +1.73 | 1.002x | 0.956x |
| W=4 | 3230 | +9 (+0.0150/game) | 10 / 1 | +2.73 | 1.023x | 0.834x |

Both charged arms are slower in play and cheaper in CPU: a TRADE (W=16 -4.4% CPU for +0.005 t/game; W=4 -16.6% CPU for
+0.015 t/game, significant). Recommendation: leave Shades uncharged at play settings. (The first batch, on the unfixed
fold, read the same shape: W=16 +3 / 0.964x CPU, W=4 +7 / 0.838x.)

**(5) Tiers** (`MTG_PGO=0 test/regression.sh --both --deck=shades,shades2hg`, one pooled batch, makespan 11 min;
scenarios 791/791): every case's average is equal except shades2hg regression d5 5.4267 -> 5.4133 (gi54 T6 -> T5).
Searched: 1 slower, 1 faster, 27 play-changed at the same score; d0: 0 slower, 12 play-changed. The slower game, smoke d3
gi13 (T5 -> T6; the draws diverge at T5 after a Bauble crack moved), plays **T5 at d8 b0** (= GT). GT accepted for both
tiers (bddc44b32); `check_gt_logs.py` consistent 1798 / stale 0 / missing 0. Overnight GT left for the periodic run.

**Finding (not changed here; for the USER / the E.8 root-cause).** Several changed games open with a T1 line that casts
Exsanguinate for X = 0 or 1 (gi 5121 first arm, gi 5337, smoke d3 gi13 new: "Swamp; Dark Ritual; Wayfarer's Bauble;
Exsanguinate"). On T1 every root plan reads "no win by T9" (no draws in the search), so the tie-break picks among them, and
a plan that spends the deck's only kill card for one point of drain is not distinguished from one that keeps it. The
wasted-ritual fold removes the old shape of this tie ("Dark Ritual" cast into nothing); the X = 0 cast is the same tie
with a different sink. An Exsanguinate at X = 0 with no extort trigger is dominated by not casting it (a sound fold
candidate); the general cure is the no-win tie-break.

## Stage 5f, part 10: keep-gen cost -- measurement, census, two sound folds (2026-12-17)

Branch `wip/shades-cost` (base 503382f67). Commits: c74723b9a (the folds, unit tests, keep-replay CPU instrument),
4fea16fed (smoke + regression GT for shades, shades2hg). Scratch and every raw output:
`build/scratch/shades-cost/` (`m/` replays and censuses, `q/` held-out batches, `tools/`); the summary with every
number is `logs/shades-cost/summary.md`. All arms Release, MTG_PGO=0, d1 b1 keep rollouts replayed exactly
(`MTG_KEEP_REPLAY_LIST`), 12 threads unless noted.

**(1) What a keep rollout costs** (thread-CPU s per size-7 floor rollout):
* uniform over all 79,982 size-7 cells (n=2000): 1.51 s with the folds off (= the generation's engine), 1.33 s on.
* the cells the stopped run had visited (0..21,630, n=1000): 1.94 s off, 1.49 s on. The off arm reproduces the
  generation's own rate (6.2 roll7/s at 12 threads = 1.94 s) and matches its journal 1000/1000. The floor walks the
  Crypt Ghast count slowest, and the no-Ghast cells it reached first cost 1.28x the uniform average.
* the round-2 bench (120 rollouts, 0.93 s on 1ea8e13de) does NOT reproduce: the same 120 on the head engine cost
  1.67-1.77 s (`m/bench120_off.*`). Uniform is the population to project from.
* distribution (uniform, off): CV 1.39, p50 0.81 s, p90 3.64, p99 10.5; the dearest 10% hold 42% of the CPU; 738
  samples give +-10%.

**(2) Census** (MTG_TURN_CENSUS, single thread; 150 uniform + 150 region rollouts, folds off, then again on):
* units: the uncharged greedy subset walk (the rollout leaf's policy) is 78-82% of units, plan-list price 7-11%,
  lookahead candidates 5-6%. The walk is a small share of WALL (perf self time of the walk and its payer ~5-8%; the
  profile is flat, top symbol 3%).
* with the folds on, uniform: wall is spread over T1..T7 (20 / 18 / 15 / 14 / 15 / 10 / 7%); 66% of the wall is in
  decisions whose charged units overran the 900-unit budget by more than a third.
* unreasonable branching found and folded: Liliana keeping the no-land plans with a Swamp in hand; In Garruk's Wake
  enumerated with nothing to destroy and no extort (it was 24% / 48% of uniform / region wall).

**(3) The folds** (c74723b9a; default ON; restrict-only; each unit test fails with its flag at 0):
* `MTG_SHADES_ALWAYS_LAND_SWAMP` (DS): with a basic Swamp in hand, Liliana no longer keeps the no-land plans. Her +1
  brings only a basic Swamp, a copy of the land the drop takes now; ShuffleByKey is keyed per card, so the post-search
  library order is the same either way; the land-first plan has the same mana sooner.
* `MTG_SHADES_WIPE_FOLD` (W): In Garruk's Wake with no opposing creature or planeswalker is cast only for extort (the
  opponent-discard fold's shape; cast-time half in OffersCastNow, plan half in PlanListAdmit).
* cost: uniform2000 -12.2% CPU (-15.9% units), win-turn sum 13428 -> 13422; region1000 -22.4% CPU.
* held-out 360 at d5 b20 (seed 23270000+i, gi 3000+i; 240 std + 120 2HG): 2021 -> 2019 (net -2), 0 slower, 2 faster,
  CPU/game 12.88 -> 10.74 s (-16.7%).
* smoke + regression (shades, shades2hg): 0 games slower at any depth; searched faster: smoke d5 gi56 7->5, gi70 6->5;
  regression d3 gi24 7->6, d5 gi50 7->6, gi115 6->5, 2HG gi43 7->6; d0 smoke gi370 unwon->8, gi810 8->7. Every other
  change is play at the same score. References: 0 play-drift. Accepted per deck (4fea16fed); `check_gt_logs.py`: 1798
  consistent, 0 stale.

**(4) The USER-owned levers, measured with the folds on (not adopted):**
* `MTG_SOLVE_CHARGE=1`: generation +15.1% CPU (win-turn sum +208); held-out d5 b20 -34.6% CPU but +24 turns.
* `MTG_OVERRUN_MULT=5`: generation -0.1% CPU (+56 turns, 51 slower); held-out d5 b20 identical (0 digests differ,
  +1.0% CPU): inert at the play setting.
* `MTG_OVERRUN_MULT=10`: generation +3.2% CPU (+8 turns).
* `MTG_SHADES_WIPE_NEVER=1` (In Garruk's Wake never cast; lossy): against a same-session re-run of the folds-on arm,
  generation CPU -0.7%, units -0.9%, win-turn sum 13422 -> 13425 (2 slower, 0 faster). It buys no cost; it stays OFF
  unless the USER wants it for play reasons.
* HOST DRIFT: the folds-on arm re-run 75 minutes later (identical play, identical units) cost +9.5% CPU; the box shares
  its CPU with another container (load ~10 with nothing of ours running). Compare arms only within one session, and
  read units where play is identical.

**(5) Projection** (12 threads). The generation runs PGO, which measured ~1.9x faster than Release single-core; at 12
threads on this box the gap closes: Release on the visited region (1.94 thread-s) reproduces the PGO generation's own
6.2 roll7/s. So the 12-thread Release rates below are the generation's rates.
uniform rate with the folds 9.0 roll7/s (Release) -> floor (159,964 rollouts) ~4.9 h; the whole size-7 table at the
historical 18-23 rollouts per cell ~44-57 h, plus the size-6 and size-5 sub-tables. The sound folds alone do not
reach the 1-2 day target; neither re-pricing lever lowers generation cost. The rates carry the ~10% host drift above.

**(6) A second census round, folds on (what is left):**
Re-ran the census with the folds on (`m/census_uni150on.tsv`, `m/census_reg150on.tsv`; walk shapes
`m/sh_uni150on.err`, MTG_BRANCH_SHAPE + MTG_BRANCH_HEAVY). No further SOUND fold was found that could be shipped
and validated in this round, so nothing new ships. What is left:
* uniform (the population the full table walks): wall by turn T1..T8 = 20 / 18 / 15 / 14 / 15 / 10 / 7 / 2%; late
  turns are CHEAP here (T7 152 ms per decision). The "T6-T8 cost ~1.2 s per decision" reading was the visited
  region's (folds off). 66% of the wall is in decisions whose charged units overran the 900-unit budget by > 1/3; the
  profile is flat (top symbol 3%), so there is no per-node hot spot either.
* region (no-Ghast cells): T7 768 ms per decision. Decisions with >= 20K enumerated plans hold 26% of region wall
  (1% of uniform); 10 of them (10% of region wall) score no candidate at all: a win is taken after a 120-210K-plan
  enumeration (Increasing Ambition x2 + flashback with doubled Swamps), and 47% of the region's plans reach a
  sibling's post-apply state. Stopping an enumeration at the first proven win is an ENGINE change (every deck), not a
  Shades fold.
* the greedy subset walk (the rollout leaf's policy, permitted greedy) is 78-82% of UNITS, and its largest piece is
  the Exsanguinate X fan: the walk offers one option per X 0..max (up to 21), and in the 40 heaviest shapes 53% of
  visits sit in shapes with such a group (collapsing each to one option would remove ~47% of them). Every X is the
  largest affordable X of SOME rest-of-subset, so no provider X list can shrink it soundly; the sound form is a
  byte-identical walk skip (for a fixed rest, stop at the first payable X from the top, provided the walk's rank is
  strictly increasing in X), an engine change. Its upper bound on gain was measured with a lossy experiment binary
  (MTG_EXP_GREEDY_XMAX, not committed: the walk offered only the largest X): against the same-session folds-on arm,
  CPU -3.0% (geo-mean -2.1%), units +0.1%, 11 win turns changed (6 faster, 5 slower, net +3). The units did not fall: the walk runs
  under the per-decision work meter (`decisionwork::Exceeded` stops it), and the visits the collapse freed were
  re-spent. Even the lossy upper bound is ~3% CPU, so the byte-identical skip is not worth its engine risk now.
* Taken together: no single unreasonable branch remains whose sound removal would move generation cost measurably.
  Units are not a proxy for wall here (the walk is ~80% of units, ~3% of recoverable CPU), and the uniform wall is
  spread evenly over turns and situations. The levers that move the projection are the generation settings
  (rollouts per cell, the sub-table schedule, the per-decision work ceiling at generation), all USER-owned.

## Stage 5: verification (2026-12-16)

Code under test: `443abe115` (the landed tree; HEAD `591dc4fba` adds only the ledger), binary `build/Release/mtg`
built 2026-12-15 22:29 from that src, copied to `build/scratch/shades/stage5/mtg.s5` for every run below. Scratch
under `build/scratch/shades/stage5/`, summaries under `logs/shades/stage5/`.

| check | verdict | key number |
|---|---|---|
| provider_audit.py --check | Shades PASS (routed `Shades`, cert NotAssessed); exit 1 from OTHER decks only | RED FLAGs: Landfall, Selesnya_Lifegain (pre-existing, not Shades) |
| 5a nonconv / fd-diverge | PASS | 0 lines in 1,134 games (every smoke + regression searched row, overnight s4004 d3/d5/2hg, 4 budget-0 backstop blocks) |
| 5a byte-identity bonus | PASS | all 18 tier jobs reproduced their accepted GT digests with both harness flags on |
| 5b multi-depth | PASS with one outlier | GT: d0 6.88-6.99 > d3 5.67-5.84 >= d5 5.52-5.80; per game d5 never slower than d0; d5 slower than d3 once (s4004 gi 42) |
| 5c budget starvation | see below | 14 of 14 unwon d5 games stay unwon at b200 (10x); root searched depth 1-2 at T3-T6 at b20 AND b200 |
| 5c2 leaf_tiebreak_check | KEEP THE DEFAULT (ON) | 8 blocks x 150 at d5 b20: net -13 turns (9 worse / 18 better of 1,200), both halves negative |
| 5d claude-play sweep | 0 unresolved (the firebreathing toughness defect was fixed upstream in abe4e6e9b); 2 label fixes committed (115b60770) | 18 games; Claude 3 faster, 15 equal, 0 slower; AI 5.72 vs Claude 5.39 |
| 5e UNPRUNED oracle | PASS (partial: 66 of 150, RSS-cap abort of the unpruned arm) | 4 changed, all SLOWER unpruned; no game where a prune lost a turn |
| 5f runtime pruning | done in Stage 5f parts 1-6 | USER prunes + sound folds default ON; budget-0 still heavy (17/60 backstop blocks abandon at 2M units) |
| 5g earliest-win miner | NOT RUN | needs a full unbudgeted search per candidate; Shades unbudgeted play abandons games at 2M units (~450-500 s); 5e + the sweep stand in |
| 5h viewer audit | PASS | 40-game sweep: all expected types surfaced; oracle cross-check clean; --verify-card below |
| 5i discard bucket bound | bound <= +0.02 t/game; no policy authored (USER-owned) | MTG_SHED_WORST net +3 turns / 150 (2 games); non-cleanup shed inert (0 changed) |
| verify_deck.py --write-ledger | exit 1: GATE FAIL on claude_sweep only (the 1 unresolved shared firebreathing flag); every other gate PASS | coverage 16/16, card_costs, card_fields, regression_tiers, viewer, viewer_wiring (6 types), mismatch 7001/8001 x 60 clean, play_invariants 8 games / 220 decisions, suite, provider_policy |

## Claude-play sweep
- commit: `443abe115`
- seeds: 61001-61018 (one game per seed; disjoint from every suite seed) games: 18
- driver: 18 Claude (Opus) player agents, one per seed, `--claude-play --max-turns 8 --reveal 6`; AI benchmark = the
  shipped d5 b20 single game per seed (`build/scratch/shades/stage5/bench/`)
- flags: 0 unresolved (the one confirmed defect, combat firebreathing adding no toughness, was FIXED upstream in abe4e6e9b "Nirkana Revenant combat pump +1/+1 (was +1/+0)", 2026-12-16)

| seed | AI | Claude | note |
|---|---|---|---|
| 61001 | 5 | 5 | Gauntlet same-plan credit absent from the HUMAN menu (dismissed, below) |
| 61002 | 6 | 6 | |
| 61003 | 6 | 6 | |
| 61004 | 5 | 5 | |
| 61005 | 6 | **5** | AI fires Dark Ritual T1 into a Bauble; Claude rituals into Liliana T2, +1 x3, Tutor->Exsanguinate, -6 emblem T5. Still T6 at b200 |
| 61006 | 5 | 5 | firebreathing toughness (confirmed, below) |
| 61007 | 5 | 5 | |
| 61008 | 6 | **5** | AI T1 Dark Ritual + Exsanguinate X=1. Recovers to T5 at b200 (budget starvation) |
| 61009 | 6 | 6 | two mulligans to 5 |
| 61010 | unwon | **5** | AI keeps a 2-lander with no land in the next 7 draws; Claude mulligans. A keep-policy item (no keep table yet) |
| 61011 | 6 | 6 | deliberate idle Liliana in human play: NOT auto-activated (the NOIDLE fold stays out of human play, as designed) |
| 61012 | 6 | 6 | |
| 61013 | 6 | 6 | Ritual->Nirkana same-plan X under-count (dismissed, below) |
| 61014 | 5 | 5 | |
| 61015 | 6 | 6 | Liliana -3 mode unlabelled in the plan summary (fixed, below) |
| 61016 | 5 | 5 | Increasing Ambition flashback `dragon` 2-pick over all 46 library copies, verified |
| 61017 | 4 | 4 | |
| 61018 | 6 | 6 | firebreathing toughness (confirmed, below) |

Means: AI 5.72 (unwon = 9), Claude 5.39. Claude faster 3, equal 15, slower 0.

Surfacing seen across the sweep (every expected type): `mulligan`, `bottom`, `main_phase`, `dig` (Crypt Ghast extort
yes/no, offered only when payable), `choose_color` (all five colours), `tutor_etb` (Diabolic Tutor / Increasing Ambition
offered EVERY distinct library name -- human play is unpruned; Myriad / Bauble / Liliana +1 offer Swamp), `target`
(Thoughtseize / Hymn both players; Liliana -3 target), `discard` (Thoughtseize at ourselves: every nonland card), `dragon`
(Ambition flashback, exactly 2). Exsanguinate offered every X 0..max as plan variants in every game, maxima all checked.

### Sweep flags, each checked against `src/cards/data/cards.json` and the code

1. **Combat firebreathing adds power but no toughness. CONFIRMED; FIXED upstream in abe4e6e9b (another session, 2026-12-16), the same one-line change as the saved patch.** Flagged on
   61006, 61010 and 61018.
   - Where: `src/core/SpellEffects.h` `ApplyFirebreathing`, the `best_kind == 1` self-pump branch (~line 32361). It adds
     `temp_power_bonus += firebreathing_power` and never adds `temp_tough_bonus += firebreathing_tough`. The team-pump
     branch and the main-phase activation (modes 7/3, ~27602) add both.
   - Cards: cards.json Nirkana Revenant is `firebreathing_power 1, firebreathing_tough 1` ("{B}: +1/+1"). Shared with
     Resplendent Angel and Migloz.
   - Outcome: neutral in the goldfish, because nothing reads our attacker's toughness (no blocks, no damage to it).
   - Patch: one line, saved at `logs/shades/stage5/firebreathing_tough.patch`, not applied (shared code). It moves no
     goldfish game and would still need a full smoke because the code is shared.
2. **Play continues after a lethal Exsanguinate inside the same plan (61010). Shared; outcome-neutral; report only.**
   - `AIEngine` applies the whole plan through `TurnSolver::ApplyPlan`. `OpponentHasLost` is checked only after the plan.
   - In human play the remaining plan steps run after the opponent is at 0: a Thoughtseize was cast, its target prompt
     shown, and 2 life paid.
   - The win turn is recorded correctly.
3. **Gauntlet same-plan credit is missing from the HUMAN plan menu (61001). Dismissed as a disclosed menu gap.**
   - In human play Gauntlet's colour is not pinned until the human picks it, so `SamePlanLandTapBonusCredit(-1)` is 0 and
     the one-click "Gauntlet then spend the doubled mana" line is not offered.
   - It is reachable one frame later, after Gauntlet resolves.
   - Autonomous play carries the black variant's credit (MTG_SHADES_GAUNTLET_BLACK).
4. **Ritual -> Nirkana -> Exsanguinate X is under-counted in one plan (61013: X=2 offered, 4 real). Shared; conservative;
   note only.**
   - The same-plan land-tap credit assumes lands pay. The X line is reachable through the human continuation and, in
     autonomous play, in main 2.
5. **The extort `dig` prompt note misdescribed the choice (many agents). FIXED.** `src/main.cpp`: a decision note for the
   extort trigger. The note text only; no play reads it.
6. **Liliana -3 mode was unlabelled in the plan summary (61015): "(0)"/"(1)". FIXED.**
   - `src/main.cpp`: the ActivateLoyalty summary now uses `LoyaltySummaryChoiceSuffix`, so the plan reads "-- +X/+X",
     "-- -X/-X" or "-- pick n".
   - The viewer's variant buttons show the same summary. Label only.

Correct behaviour confirmed along the way:
- A deliberately idle Liliana in HUMAN play is not auto-activated (61011). MTG_SHADES_LILIANA_NOIDLE is a search-only fold.
- Extort is offered only when it is payable.
- Increasing Ambition's flashback picks exactly 2.
- Exsanguinate's X maxima were checked in every game.

### 5h, `--verify-card` (seed 75000, 40 games)

| card | result |
|---|---|
| Crypt Ghast (`dig`, extort) | VERIFIED |
| Increasing Ambition (`dragon`) | VERIFIED |
| Gauntlet of Power (`choose_color`) | VERIFIED |
| Thoughtseize (`target`) | VERIFIED |
| Hymn to Tourach (`target`) | VERIFIED |
| Wayfarer's Bauble (`tutor_etb`) | VERIFIED |
| Myriad Landscape (`tutor_etb`) | VERIFIED |
| Diabolic Tutor, Exsanguinate, Nirkana Revenant, In Garruk's Wake | the auditor expects no param-driven decision (see below) |
| Liliana of the Dark Realms | NOT finished by --verify-card (see below) |

- **Cards the auditor expects nothing from.** The sweep confirmed their human decisions anyway:
  - Diabolic Tutor: `tutor_etb` over every library name.
  - Exsanguinate: X as plan variants.
  - Nirkana: `firebreathe`.
- **Liliana.** Two runs were stopped after 86 min and 16 min, because each stateless replay re-plays the game at
  ~3.5 min, beside the batches. Her decisions are confirmed by the claude-play sweep instead:
  - seed 61015: the -3 `target` frame, with the mode in the plan summary since 7299cf87e;
  - seed 61005: the +1 Swamp `tutor_etb`.

### Stage 6a disclosure (draft; compiled from the code and cards.json, not memory)

**1. Global engine assumptions that shape Shades' numbers.** Single passive goldfish opponent (never blocks, casts,
attacks or taps a land; its scheduled spawns are colourless 1/1s); clairvoyant search over a known, seeded library
(Bauble / Myriad / Liliana +1 / tutors reshuffle deterministically); play settings d5 b20 (no value_play block;
`[play] depth=5 budget=20ms`); post-combat main searched (the executor enters and searches `pre=0`); lookahead
bottoming on (depth > 0); baseline mulligan profile only (min_lands 1, max_lands 5, stop_at 4, no keep table, no value
leaf); the horizon-honest no-win leaf (`GradesNoWinLeaf`, opponent life at the horizon) is ON by inheritance (5c2);
max_turns 8, unwon scored 9.

**2. Card-modelling simplifications (bracket notes, cards.json).**
| card | simplification | why it is safe / status |
|---|---|---|
| Hymn to Tourach / Thoughtseize | which opponent nonland card is taken: an exact identity fold; MDFC taken only when no plain nonland is left | the passive opponent never casts; nothing in the list reads its hand or lands |
| Wayfarer's Bauble | instant-speed crack collapsed to our main phase (PROVISIONAL, shared with Evolving Wilds) | the land enters tapped either way; no opponent turn to act in |
| Gauntlet of Power | opponent creatures never pumped (PROVISIONAL collapse) | opponent spawns are colourless |
| Liliana of the Dark Realms -3 | mode fixed at activation instead of at resolution | nothing can happen between activation and resolution in a goldfish |
| Dark Ritual | instant speed inert | single-player goldfish |
| Nirkana Revenant / Crypt Ghast | "you tap" filter (you-only) | the opponent never taps a land |
| In Garruk's Wake | evaluated 0 (destroys only opposing creatures/walkers) | spawns never block; a dead card in the goldfish |

**3. ShadesProvider hooks (every one restricts or orders only; never in human play; MTG_UNPRUNED reopens the gated ones).**
| lever (default) | what it decides | class | what it could miss |
|---|---|---|---|
| MTG_SHADES_TUTOR_PRUNE (ON, USER) | Diabolic Tutor / Ambition fetch only Exsanguinate, Nirkana, Ghast (fallback: full list when too few copies) | pruning, USER-ordered | a Gauntlet / Liliana / Ritual / land fetch (census: base fetched Swamp 6x, Ritual 3x, Liliana 1x in 56 games) |
| MTG_SHADES_LILIANA_PLUS1 (ON, USER) | entry-turn -3 only where it could be lethal (sound upper bound) | USER rule, sound bound | nothing (bound is an upper bound on damage) |
| MTG_SHADES_LILIANA_NOIDLE (ON, USER) | a turn never ends with Liliana unactivated (end-of-last-main +1) | USER rule; dominance with one stated assumption (the +1's shuffle is equal in expectation) | a line that wanted the library order kept (gi 35 recovered at d8 b0) |
| MTG_SHADES_LILIANA_M3_FOLD (ON) | -3 only as +X/+X on an attack-ready own creature pre-combat, or at an opposing creature | sound fold | nothing (no toughness/death readers) |
| MTG_SHADES_GAUNTLET_BLACK (ON) | Gauntlet colour = black while the list proves no other colour matters (runtime-checked) | sound fold | nothing |
| MTG_SHADES_OPP_DISCARD_FOLD (ON, USER 2026-12-17) | Thoughtseize / Hymn at the opponent only with a Crypt Ghast on our battlefield at the cast (on the battlefield at the root, or cast earlier in the same plan) | USER prune; sound for a goldfish without a tutored Ghast | a Ghast tutored mid-turn then a discard cast in the continuation (the continuation re-roots and sees it) -- nothing at the root |
| MTG_SHADES_XDRAIN_MAXX (ON) | an Exsanguinate plan keeps only its largest X unless a hand entry this turn could spend the spare mana (bound C) | sound fold | nothing (unused mana has no reader; guarded by C) |
| MTG_SHADES_DISCARD_PRUNE (ON) | self-targeted Thoughtseize / Hymn only to bin Increasing Ambition (flashback) | sound fold | nothing (no graveyard / hand-size reader) |
| MTG_SHADES_XDRAIN_SINGLE (ON) | a two-Exsanguinate plan folds onto the one-cast plan with X = a+b+2 when that plan exists | sound fold | nothing (guarded on self-loss) |
| MTG_SHADES_EXTORT_SPARE (ON) | extort payments: the pay-when-spare variant replaces the latest-m fan (except tutor / loyalty / late-land plans) | sound fold for this pool | nothing |
| MTG_SHADES_PLAN_PRICE (ON, PER 4) | bills the decision budget 1 unit per 4 materialised plans | budget re-pricing (inert at unlimited) | depth at b20: root searched depth falls to 1-2 mid-game (5c) |
| engine: MTG_EXTORT_LATEST_FOLD, MTG_EXTORT_AFFORD, MTG_EXTORT_WAVE, MTG_GY_PKG_WAVE, MTG_PLAN_WORK_COUNT | extort / flashback-package axes and unlimited-root metering | sound folds / budget waves / metering | nothing at unlimited budget |
| inherited: GradesNoWinLeaf (ON) | no-win horizon leaf graded by opponent life | valuation | prices stored mana at zero (5c2; s4004 gi 42 idles T3-T4 because of it) |
| inherited: generic cleanup discard ranking | shed order at cleanup | heuristic | bounded in 5i |

**4. Play-viewer auto-resolved decisions.** None found: every interactive choice surfaced in the 40-game audit sweep, the
--verify-card repros and the 18-game claude-play sweep. Known presentation gaps: (a) the HUMAN plan menu omits one-click
lines that need Gauntlet's same-plan credit (the colour is unpinned until the human picks it) -- reachable one frame later
after Gauntlet resolves; (b) combat firebreathing is greedy unless `--firebreathe-prompt` (the viewer always passes it).

### 5a-5c detail

**Batch B1** (one pooled `mtg --batch`, 12 workers, `MTG_FLAG_NONCONV=1 MTG_FD_ORACLE=1 MTG_DUMP_WINS=1`, 1,134 games, wall
1,982 s, peak RSS 3.4 GB; `build/scratch/shades/stage5/b1/`): the smoke and regression searched rows verbatim, overnight
s4004 d3/d5/2hg d5, the four budget-0 backstop blocks (30041, 30081, 30091 x2), plus 14 single-game escalations.
- **0 `[nonconv]`, 0 `[fd-diverge]`.**
- All 18 tier jobs reproduced their accepted GT digests (the diagnostics are read-only, and the binary is the GT binary).

**5b, per game from the accepted `.wins` (smoke 1001, regression 2002, overnight 4004; unwon = 9).** d3 vs d5 matched
games: 225; d5 faster 3, slower 1. d5 vs d0: never slower (d0 loses ~25% of games by T8; its loss-penalised avg 6.7-7.3).
The one d5-slower game, **s4004 gi 42 (d3 b10 T8, d5 b20 unwon)**, read in full:
- A flood hand (Swamp x3, Gauntlet, Hymn, Sol Ring, Dark Ritual; then Swamps every draw, Bauble T3, Crypt Ghast T7,
  Increasing Ambition T8). The only win is T8: Ambition -> Exsanguinate X=16 + Ghast attack, which needs (a) the land
  drops on T3 and T4 and (b) Bauble NOT cracked (its shuffle moves Ghast and Ambition away). d3 b10 finds exactly that.
- d5 b20 and d5 b200 play the identical game: no land on T3 or T4 with Swamps in hand. `MTG_FD_TRACE` shows the root
  full-depth search reaching only depth 2 (T3) and 1 (T4-T6) at both budgets, then the fallback lookahead. Its
  `MTG_TRACE_SOLVE` table at T3: every candidate `win=9`; tie-break `tb` = 20,000,000 for every line except the idle pass,
  `tb` = 7,000,000 (its leaf saw the opponent at 7). The horizon-honest no-win leaf therefore picks the idle pass.
- With `MTG_LEAF_GRADE_NOWIN=0` the same game plays land + Gauntlet T3, but then cracks Bauble (reshuffle) and still loses.
- Verdict: a flood-hand outlier explained by (1) the no-win leaf's damage-race proxy and (2) the per-decision cost of
  Shades mid-game search (depth 1-2 at b20 and b200). Not a card or rules defect. See 5c2 for the leaf measurement.

**5c, the 14 unwon d5 games at 10x budget (b200)**: smoke 1001 gi 76/78, overnight 4004 gi 42/104/271/280, 5005 gi 99/267,
6006 gi 49/156/236/263, 2hg 6006 gi 49, and 4004 gi 42 at d3 b200. **All 14 stay unwon at b200**, and every one is also
unwon at d0. (d3 b10 wins 4004 gi 42 at T8 but d3 b200 does not; the same flood-hand pattern.) These read as hands with
no win by T8 within reach of the d5 search at any budget we can afford; a d8 b0 check was NOT run (Shades unlimited play
abandons games at 2M units after ~450-500 s, see Stage 5f part 6). Sweep seed 61008 (AI T6, Claude T5) recovers to T5 at
b200: a budget-starvation instance. Sweep seed 61005 (AI T6, Claude T5) stays T6 at b200.

### 5e, the UNPRUNED oracle (B3)

`MTG_UNPRUNED=1` (every provider gate opened, process-wide), d5 b20, seed 71001, compared per game with B2's `shed~base`
arm, which used the same seed and spec. 150 games were scheduled. **The process hit `MTG_RSS_CAP_GB=7` after 781 s and
aborted (exit 137) with 66 games finished.** Unpruned Shades search is very heavy: several in-flight games had run for
289-719 s at b20. Over the 66 paired games:
- pruned 5.500, unpruned 5.561;
- **4 games changed, and all 4 are slower UNPRUNED**: gi 14 5->6, 35 5->6, 37 6->7, 67 6->7.
- **No game where a prune lost a turn.** The pruned menus spend the same b20 budget on lines that matter, which is the
  whole purpose of the USER's tutor and Liliana rulings.

Verdict: PASS on a partial sample (66 of 150). The unfinished 84 were not re-run; at 12 workers the unpruned arm does
not fit in 7 GB.

### 5c2, leaf_tiebreak_check at play settings (B2 + B4)

8 blocks x 150 paired games at d5 b20, seeds 1,000,000-1,700,000, both arms pooled. The arms are
`MTG_LEAF_GRADE_NOWIN` 0 and 1, and the metric is the loss-penalised win turn.

| split | games | net turns | worse | better |
|---|---|---|---|---|
| half A (1.0M-1.3M) | 600 | -6 | 4 | 7 |
| half B (1.4M-1.7M) | 600 | -7 | 5 | 11 |
| **ALL** | 1200 | **-13** | 9 | 18 |

- 27 changed games out of 1200 (2.25%).
- **VERDICT: KEEP THE DEFAULT (ON).** The tie-break lowers the average on both halves.
- The leaf arm is also about 14% cheaper in CPU (B2).
- s4004 gi 42 (5b) is a real case where the damage-race proxy picks the idle pass. On this sample it is outweighed by
  the games the proxy wins.

### 5i, the discard bucket bound (B2) and a proposed policy (USER-owned, NOT implemented)

Seed 71001, 150 games, d5 b20. Same-seed arms:

| arm | avg | changed vs base |
|---|---|---|
| base (generic cleanup ranking) | 5.6467 | - |
| `MTG_SHED_WORST` | 5.6667 | 2 (gi 90 5->6, gi 124 5->7), net +3 turns |
| `MTG_NONCLEANUP_SHED_WORST` | identical | 0 (inert; identical units) |

- Discarding the WORST card at every cleanup costs at most +0.02 t/game. That bounds what any bucket policy can buy.
- Stage 4 had already found only 10 cleanup decisions in 400 d3 games (STATUS_QUO_OK).

Proposed buckets, for the USER to accept or amend:
- **Payoff:** Exsanguinate, quota 1.
- **Doublers:** Nirkana > Ghast > Gauntlet > Liliana, quota 2 net of the board.
- **Tutors:** Diabolic Tutor / Increasing Ambition, quota 1 while no Exsanguinate is in hand.
- **Mana:** lands up to the target net of the board; Dark Ritual 1; Sol Ring / Bauble.
- **Shed first:** In Garruk's Wake, Hymn, Thoughtseize, then the extra Phyrexian Arena / Bauble / excess lands.

Default until the USER rules: keep the generic ranking.

## Stage 6 report (draft, 2026-12-16)

1. **Cards implemented:** 7 cards were new (Nirkana Revenant, Crypt Ghast, Exsanguinate, Diabolic Tutor, Increasing
   Ambition, Wayfarer's Bauble, In Garruk's Wake), all full tier. Four CardParams were added: extort,
   x_drain_each_opponent, tutor_count_from_graveyard and destroy_opp_creatures_planeswalkers. The other 9 were already
   full. verify_deck reports coverage 16/16 full, and every cost matches Scryfall.
2. **Mulligan profile:** the baseline only (min_lands 1, max_lands 5, stop_at 4). There is no keep table and no value
   leaf yet. The next pipeline stage is `mullgen.sh run` and then the value leaf, both the USER's to start.
3. **Results at play settings (d5 b20), from the accepted GT:**
   - Standard, pooled over the 1,450 searched d5 games (excluding the budget-0 backstops): 99.2% won by T8, average
     won turn 5.58. Loss-penalised row averages are 5.52-5.80.
   - 2HG, 400 games: 99.8% won, average won turn 5.67.
   - Other depths: d3 5.67-5.84; d0 6.88-6.99.
4. **Verification:** see "Stage 5: verification" above.
   - Clean: nonconv and fd-diverge, mismatch, play invariants, and the viewer surface.
   - Leaf tie-break: KEEP ON.
   - UNPRUNED oracle: no prune lost a turn.
   - Claude-play sweep: Claude 5.39 vs AI 5.72 over 18 games. There is 1 unresolved flag, a shared engine defect that
     is outcome-neutral in the goldfish. Two protocol-label fixes landed in 7299cf87e.
   - The USER's 10 hand-played references replay clean, and the search is 0/10 short of the human.
5. **6a disclosure:** "Stage 6a disclosure" above.
6. **Accepted deferrals:** none. Every card is fully modelled. The bracket notes are inert collapses, listed in 6a.
7. **Next steps and open items:**
   - The USER decisions under "Questions for the USER" below.
   - The budget-0 cost: CPU per unit is about 10x the calibration. A metering follow-up.
   - The shared self-discard name signature defect (`docs/design/self-discard-name-signature.md`).

### Questions for the USER (Stage 5; none blocks the work)

**SUPERSEDED 2026-12-22: the live open questions are parked in `docs/design/open-questions-shades-greenstompy.md`**
(items 1-3). Items 2-3 below are stale (the USER's cleanup discard order replaced the bucket proposal; the keep
table exists).


1. **Firebreathing toughness fix.** RESOLVED: fixed upstream in abe4e6e9b by another session (the same one-line change).
2. **Discard buckets (5i).** Approve, amend or reject the proposed bucket policy. It is worth at most 0.02 t/game.
   **Default: keep the generic ranking.**
3. **Keep policy.** min_lands 1 kept a 2-lander on sweep seed 61010; it drew no land in 7 draws, and the game went
   unwon. **Default: leave it to the keep table (`mullgen.sh run`), which is the next stage.**

## Provisional deferrals (need USER sign-off)

(none yet)

## Approved deferrals

(none)

### Checkpoint 2026-12-15 (integrator handoff)
- `mtg` + `mtg-analyze` Release build: **OK** (EXIT 0, `logs/shades/build1.log`; only a pre-existing deprecated-enum warning in DecisionProviders.cpp, not from this change).
- `scripts/audit_card_costs.py`: **rc=0**, 842/842 compared mana costs match Scryfall.
- `audit_viewer_decisions.py decks/Shades/Shades.cod --no-sweep`: clean (pre-build run).
- NOT yet run: mtg-test build + `test_shades_cards`, `audit_card_fields.py --update`/offline, Stage 3 coverage, `provider_audit.py --check`. Handoff: `logs/shades/integrator-handoff.md` (worktree).

## User references (2026-12-16)

The USER hand-played 10 Shades reference games (`references/Shades/claude_s1_gi0` .. `claude_s10_gi9`, landed 69e51588d/80b1afe5a/e3363842e).
Checked with the primary checkout's Release binary (engine as of 443abe115):
- `viewer_protocol_check.py --strict --only references/Shades/`: 9 ok, 1 repaired (s6_gi5, one stale index), 0 play-drift / board-diverged / enum-gap / contract-fail.
- `ref_bench.py --deck shades` (forced opening hands, shipped play): human avg 6.100, search avg 5.500; 0/10 short of the human, 3 faster (s4_gi3 7->6, s6_gi5 8->6, s10_gi9 human no-win -> search T6).
Logs: `logs/shades/refs/vpc.log`, `logs/shades/refs/refbench.log` (primary checkout).

<!-- verify_deck:begin (generated -- do not edit inside) -->
## Last verification (2026-12-16)

`verify_deck.py decks/Shades/Shades.cod --write-ledger` -> **PASS**

| Gate | Status | Blocking | Summary |
|---|---|---|---|
| coverage | PASS | yes | all 16 cards full (missing=0, partial=0) |
| card_costs | PASS | yes | all mana costs match Scryfall (cost/cmc only) |
| card_fields | PASS | yes | 1060 cards match snapshot (cost/PT/types/keywords); 23 allowlisted divergence(s) |
| clause_ledger | SKIP | no | covered by coverage+bracket-notes+oracle-diff |
| regression_tiers | PASS | yes | in all 3 suite tiers with GT (shades) |
| viewer | PASS | yes | self-guard + surface sweep clean |
| viewer_wiring | PASS | yes | 6 type(s) wired (emitter + GUI): choose_color, dig, dragon, legend_keep, target, tutor_etb |
| mismatch | PASS | yes | no nonconv/fd-diverge across seeds [7001, 8001] x 60 games (both arms completed) |
| play_invariants | PASS | yes | 8 game(s)/220 decisions: determinism+integrity+progress hold |
| claude_sweep | PASS | yes | Claude-play sweep recorded, 0 unresolved flags |
| suite | PASS | yes | suite gate: Shades is regression key `shades` |
| provider_policy | PASS | yes | every expected provider policy is implemented (or none applies) |

### Pending user sign-off (block the gate until fixed OR approved below)
_none_ -- every blocking gate is green or already signed off.

### Stage 6a disclosure (deferrals + not-yet-built checks)
- coverage deferral -- Nirkana Revenant: THE MANA: land_tap_bonus 1 + land_tap_bonus_subtype Swamp + land_tap_bonus_produces B + land_tap_bonus_you_only -- the Vernal Bloom / Nissa triggered MANA ability (CR 605.1b/605.4a: no stack, resolves inside the tap), credited by the shared land-Aura readers (LandAuraBonus / LandAuraAddToPool / ColorMask, the land-Aura fold, the payability key) at the projection, the payment and the real tap, executor and rollout alike. Any Swamp by its CURRENT type; every tap fires it. STACKS ADDITIVELY per tap with every other Nirkana / Crypt Ghast, Gauntlet of Power on black (a basic Swamp) and Liliana's -6 emblem (its {B}{B}{B}{B} tap is still a tap of a Swamp for mana, so the extra {B} is added on top). 'Whenever YOU tap': land_tap_bonus_you_only (the land's controller must be ours); the passive opponent never taps a land, so the symmetric reading would be identical here. SAME-PLAN: a cast Nirkana carries the credit of the Swamps still untapped after its own cost (MTG_LANDTAP_CAST_CREDIT), so 'Nirkana, then the doubled Swamps pay the next spell' is enumerable. THE PUMP: '{B}: +1/+1 until end of turn' = firebreathing_cost {B} + firebreathing_power 1 + firebreathing_tough 1 (the Resplendent Angel / Migloz shape), repeatable, no {T}, usable while summoning-sick; spent by the combat firebreathing converter on an attacking Nirkana (the standing attack / mana-payment exemption) and reserved by the beyond-horizon extort spare test. No clause deferred.
- coverage deferral -- Crypt Ghast: EXTORT: extort 1 -- a real cast TRIGGER (CR 702.101), one per extort instance per spell its controller casts (two Ghasts = two triggers), snapshotted at the cast in FireOnCastTriggers (every cast site, executor and rollout lockstep: hand casts, flashback casts, free casts; never a copy, CR 707.10, and never an ability). Its own cast does not trigger it (it is on the stack). Each trigger is an OPTIONAL payment of {W/B} (real hybrid: either colour pays; ResolveExtortTrigger); paid -> each opponent loses 1 life and we gain the life lost (DrainEachOpponent: 2HG = each head loses 1 from the team pool, we gain 2; Exquisite Blood sees one loss event per head). PAY OR NOT IS SEARCHED: the Plan::mihail_pay_choice pin, one slot per trigger in resolution order; the base plan declines every trigger and the extort axis (AppendSubdecisionAxes) adds 'pay the LAST m triggers' for m = 1..all -- a sound fold (identical triggers; paying later is never worse on mana, proof in TurnSolver.cpp); when our life is low enough for a predicted self loss (Thoughtseize, Phyrexian life, an incidental life cost) to kill us, the triggers are cut into segments at each such loss and every per-segment COUNT is a variant (paid on the segment's last slots); MTG_EXTORT_LATEST_FOLD=0 = always the full binary fan. So 'skip extort to keep mana for a bigger Exsanguinate' and 'pay every extort' are both searched lines. Beyond the horizon only (the playout / d0 runner) an unpinned trigger pays when the {W/B} is spare (PayDrawPlayoutSpare). Human play: a yes/no prompt per trigger, offered when payable. THE MANA: the Nirkana Revenant land_tap_bonus (Swamp, {B}, you only), additive with every other bonus. No clause deferred.
- coverage deferral -- Gauntlet of Power: THE COLOUR: an as-enters REPLACEMENT (CR 614.12) locked per object in Permanent::chosen_color -- etb_choose_color with land_tap_bonus_produces as the five-colour MENU (the Utopia Sprawl route, EtbColorChoiceIsNonSource). A SEARCHED choice: every cast is fanned into one variant per provider-admitted colour on the ETB CHOICE AXIS (chosen_x = colour + 1, both worlds); HydrasProvider restricts it to green by a stated dominance proof (re-checked against the list at runtime); human play is asked with every colour (choose_color). Choosing is mandatory, so an unpinned entry (a rollout leaf, a put) always locks the provider's colour. It is NOT a mana source of its own (excluded from EffectiveProducesFor). THE MANA: a triggered mana ability (CR 605.1b/605.4a) -- land_tap_bonus 1 on a BASIC land tapped FOR the chosen colour, adding that colour, credited inside the tap by the land-Aura readers (projection, payment, real tap; executor and rollout); stacks additively with Vernal Bloom / Nissa / a second Gauntlet. A cast Gauntlet carries its colour variant's same-plan credit on rock_mana. THE PUMP: +1/+1 to creatures of the chosen colour (chosen_color_pump, a ComputeLordBonus anthem pass; colour read off the definition, a token's off its own mask; lands are colourless, so a Nissa-animated Forest is not pumped). SYMMETRIC halves: the mana bonus is modelled for every controller (the opponent never taps a land); the pump reaches only its controller's creatures -- PROVISIONAL collapse: the opponent's creatures are colourless spawns, so 'creatures of the chosen color' never includes one.
- coverage deferral -- Liliana of the Dark Realms: Enters with loyalty 3; one loyalty ability per turn (loyalty_activated_this_turn), usable the turn she lands (breakpoint site 9). Vs the passive opponent she is never attacked, so loyalty only moves by her own abilities: the -3 from exactly 3 bins her; the -6 is reachable after three +1s. +1 = search_swamp_to_hand: the shared PerformLandSearch (one card with the Swamp SUBTYPE, basic or not, to HAND via EnterHand(Tutor) -- which arms the put-in-hand breakpoint so the fetched Swamp can be played the same main -- then shuffle; legal with no Swamp in the library: it searches, finds nothing and still shuffles). The pick is SEARCHED (one action per distinct pick, chosen_x); human play asks it through the tutor_etb prompt. Reveal: inert (the passive opponent reads nothing). -3 = swamps_pump_or_shrink_target: any creature on either side is a legal target (searched, enchant_target; human: the target board click at resolution over the full legal set). X = the Swamps we control counted AT RESOLUTION. The mode (+X/+X or -X/-X) is a searched variant fixed when the plan activates the ability -- by the rules it is chosen on resolution, which is equivalent here because nothing can happen between activation and resolution in a goldfish. Until end of turn via temp_power_bonus / temp_tough_bonus (cleared at cleanup); a -X that takes toughness to 0 dies at once through the shared zero-toughness SBA sweep and OnCreatureDies (death triggers, undying). With no creature on the battlefield the ability is not activatable. -6 = emblem_swamps_tap_bbbb: a per-player emblem (Player::swamp_bbbb_emblem, held for the rest of the game). Each Swamp we control then taps for {B}{B}{B}{B}, modelled as its own {B} plus an additional {B}{B}{B} through the global land-tap bonus (ForEachLandTapBonus) that every payer, the rollout mana accounting and the viewer read. A Swamp that also makes another colour would be over-credited (its other colour + {B}{B}{B}); inert here, the deck's Swamps are basics. A searched same-main continuation (site 9, kActSwampEmblemMana) lets the rest of the turn spend the emblem mana. No clause deferred.
- coverage deferral -- Dark Ritual: Burst-mana RITUAL: pay {B} (1), add {B}{B}{B} = GROSS 3 BLACK to the turn-scoped reserve (state.floating_mana.black), net +2. Modelled via ritual_floating_mana:3 + ritual_float_color:B (the coloured-float variant of Seething Song / Rite of Flame), so the black can never pay an off-colour pip (Sire of Insanity's {R}). Executor (EffectHandler ApplyRitualFloat), rollout (apply_one) and planner (the subset float credit, colour-exact) are the shared ritual path. Instant speed is inert in the single-player goldfish (no opponent turn to respond in; every main-phase line an instant reaches, a sorcery-speed cast reaches too). No drawback, so no max_casts_after. A free cast (ripple / cascade) floats its own {B}{B}{B} through the same resolution.
- coverage deferral -- Exsanguinate: x_drain_each_opponent: at resolution each opponent loses X (LIFE LOSS, not damage) and we gain the life lost (DrainEachOpponent, both worlds -- EffectHandler and apply_one, lockstep). 2HG: each head loses X from the shared team pool (2X) and we gain 2X; Exquisite Blood sees one loss per head. X IS SEARCHED: one cast variant per X; GenericProvider::XCandidates returns the whole legal range 0..max (X shares the turn's mana with the plan's other casts, the extort triggers and Nirkana's pump, so no X dominates; X = 0 is a legal cast whose extort triggers are its whole effect); max X counts every land-tap bonus, a same-plan producer and an in-hand ritual. The one fold is SOUND: every X that is lethal against the opponent's current life folds onto the smallest lethal X (the game is over). Human play: every legal X 0..max as plan variants. The win projection reads it as face loss (direct_damage). No clause deferred.
- coverage deferral -- Diabolic Tutor: The Demonic Tutor shape: tutor_to_hand for ANY card (no type filter), then shuffle (tutor_shuffle_after). Target: the searched tutor axis over the provider's TutorCandidates -- every distinct library name by default; a deck provider may only RESTRICT it. The fetched card arms the put-in-hand breakpoint, so it is castable the same main phase. Human play: every legal library card at the tutor prompt (re-asked at resolution). No clause deferred.
- coverage deferral -- Increasing Ambition: FROM HAND: the Demonic Tutor shape (tutor_to_hand, any card, shuffle) on the searched tutor index axis; the human picks at resolution. FLASHBACK: flashback_cost {7}{B} is a graveyard cast (the shared retrace/flashback enumeration and payer); only that cast is exiled as it leaves the stack. CAST FROM A GRAVEYARD -> TWO CARDS (tutor_count_from_graveyard 2): resolved as a PACKAGE (PerformTutorCountFromGraveyard -> PerformTutorPackageToHand: both cards to hand, ONE shuffle), keyed on the cast's origin (executor StackEntry::cast_with_flashback, rollout from_graveyard -- lockstep). WHICH two is SEARCHED: the flashback pair axis (AppendSubdecisionAxes) emits every distinct multiset of two over the provider's ranked candidates (a name twice only with two library copies; TutorMultisetOptions), the package riding the graveyard cast's tutor_target (keyed in both plan signatures); the unpinned base takes option 0. With one card left it finds that one. Human play: the dragon multi-pick over every library copy at resolution (the AI's pair preselected); 'two cards' has no stated quality, so the search must find min(2, library) -- a short human pick is topped up from the preselected pair. Both halves arm the put-in-hand breakpoint (castable the same main phase).
- coverage deferral -- Phyrexian Arena: upkeep_draw 1 + upkeep_life_loss 1: an UNCONDITIONAL upkeep trigger (no intervening-if, unlike Asylum Visitor's hellbent_upkeep_draw), ONE trigger per Arena (CR 603.2: two Arenas draw two and lose 2). Resolved by PerformUpkeepDrawLoseLife, called right after PerformUpkeepHellbentDraw in BOTH GameEngine::UpkeepStep (executor) and the rollout's SimulateEndAndStartNextTurn -- lockstep, ahead of every resume point and the Aether Vial charge. A real CR 121 draw (cards_drawn_this_turn, draw sink, reveal log); an empty library loses exactly as the draw step does. LIFE LOSS, not damage (no damage watchers fire); it arms own death (CR 704.5a: a long game can lose to it); in 2HG it is off the team life, and it can take Divinity of Pride below its 25-life threshold. Mandatory and untargeted: no viewer decision. Ordering among simultaneous own upkeep triggers is not surfaced (Visitor first, then Arenas in battlefield order -- nothing in the pool makes the order matter).
- coverage deferral -- Wayfarer's Bauble: A plain artifact with NO mana ability (template custom, no produces). '{2}, {T}, Sacrifice' is the searched SacLandSearch activation (PermAbilityMode::SacLandSearch: land_search_activation_cost {2} + land_search_activation_taps + land_search_activation_sacrifice_self), the Evolving Wilds / Myriad Landscape machinery on a non-land: the {T} first (an artifact has no summoning sickness, so it can crack the turn it is cast -- the site-9 post-entry breakpoint fans a cast Bauble), then the {2}, then the sacrifice (graveyard, the sacrifice watchers; not a death). PerformLandSearch puts ONE basic land card (land_search_basic_only, any basic type) onto the battlefield TAPPED (land_search_tapped) through EnterLand (a landfall), then shuffles once. WHEN to crack is the search's (an optional trailing action; a crack with nothing left to find is a dominated self-sacrifice, not offered autonomously). WHICH basic = the in-plan land-search pin; the human picks at resolution (tutor_etb). PROVISIONAL collapse shared with Evolving Wilds: the instant-speed timing is collapsed to our main phase's trailing pass (inert vs the passive opponent: a land fetched tapped gives no mana this turn either way).
- coverage deferral -- In Garruk's Wake: destroy_opp_creatures_planeswalkers: ResolveDestroyOppCreaturesPlaneswalkers (both worlds, EffectHandler and apply_one, lockstep) -- one simultaneous destroy event over every creature (an animated land included) and every planeswalker another player controls: removed together (an indestructible one stays; a token -- the passive opponent's scheduled spawns -- ceases to exist), then each departure's cascade (a creature DIES: OnCreatureDies + FireOppCreatureDies; a planeswalker only leaves). Ours are untouched. Untargeted, no choice: no viewer decision. Against the passive opponent its spawns never block or attack, so the payoff is the dies watchers only (eval 0, the Doom Blade precedent); the opponent controls a planeswalker only after a Donate / Puca's Mischief exchange, which this list does not run -- modelled anyway. No clause deferred.
- coverage deferral -- Myriad Landscape: Enters tapped (enters_tapped); taps for {C} (produces [C
- coverage deferral -- Thoughtseize: FULLY MODELLED, both worlds (ResolveDiscardTargetPlayerSpell). TARGET PLAYER: both players are offered as searched cast variants (Action::player_target, the Dimir Machinations shape; the provider may only restrict -- DecisionProvider::OffersDiscardSpellTarget, default no pruning); the human picks the player at resolution (players-only board click). AT OURSELVES we choose which nonland card of our own to discard: one searched variant per distinct nonland name in hand (Action::tutor_target), the human's `discard` pick over our nonland cards. AT THE OPPONENT (its dealt hand, core/OpponentDeck.h) the discard fires Tourach, Dread Cantor's watcher. WHICH opponent nonland card we take is an EXACT IDENTITY FOLD over its plain nonland cards (the passive opponent never casts, so they are interchangeable to every reader); a spell//land MDFC is taken only when no plain nonland is left -- that one sub-choice is not branched (disclosed: inert here, nothing in this list reads the opponent's land count). The reveal is information only (clairvoyant engine). 'You lose 2 life' is lose_life_on_resolve 2 -- LIFE LOSS, unconditional (even with no nonland to take), arms own death, and can take Divinity of Pride below 25.
- coverage deferral -- Hymn to Tourach: FULLY MODELLED, both worlds (ResolveDiscardTargetPlayerSpell): discard_target_player_random 2. TARGET PLAYER: both players are offered as searched cast variants (Action::player_target, the Dimir Machinations shape; the provider may only restrict -- DecisionProvider::OffersDiscardSpellTarget, default no pruning); the human picks the player at resolution (players-only board click). 'At random' is a SEEDED draw (game seed, turn, search count, hand size; the shuffle-variance salt), so the executor and the rollout discard the same cards. At the opponent (its dealt hand, core/OpponentDeck.h) each discard fires Tourach, Dread Cantor's watcher (+2 counters); at ourselves it takes two of our non-staged hand cards.
- allowlisted divergence -- Wanderwine Prophets [keywords]: Champion is modeled by champion_merfolk with linked exile, return, sacrifice if no champion, and searched human choice. The engine has no generic cham
- allowlisted divergence -- Galerider Sliver [keywords]: Keyword-lord: 'Sliver creatures you control have flying' grants flying to your Slivers INCLUDING itself, so the card functionally has flying (modeled 
- allowlisted divergence -- Striking Sliver [keywords]: Keyword-lord: grants first strike to your Slivers incl. itself (modeled self-innate). First strike is inert in goldfishing (no blockers). See oracle b
- allowlisted divergence -- Cloudshredder Sliver [keywords]: Keyword-lord: grants flying+haste to your Slivers incl. itself. Flying self-innate + inert in goldfishing; haste additionally granted to other Slivers
- allowlisted divergence -- Haytham Kenway [keywords]: 'Protection from Assassins' is a real keyword but inert in goldfishing (no Assassins in play); the protection-to-other-Knights is an anthem grant, not
- allowlisted divergence -- Goblin Piledriver [keywords]: 'Protection from blue' is a real keyword but inert in goldfishing (the passive opponent has no blue sources or blockers to target); the attack-trigger
- allowlisted divergence -- Progenitus [keywords]: 'Protection from everything' is a real keyword but inert in goldfishing (the passive opponent never targets, blocks, or damages); the graveyard shuffl
- allowlisted divergence -- Bloom Tender [keywords]: Scryfall lists 'vivid' in keywords -- a data quirk (no rules-meaningful innate keyword on this card); the each-color-among-permanents mana ability is 
- allowlisted divergence -- Auriok Champion [keywords]: 'Protection from black and from red' is a real keyword but inert in goldfishing on all four DEBT axes (the passive opponent never damages, targets, bl
- allowlisted divergence -- Tourach, Dread Cantor [keywords]: 'Protection from white' is a real keyword but inert in goldfishing on all four DEBT axes (the passive opponent never casts, attacks or blocks; Black D
- allowlisted divergence -- Brightcap Badger [mana_cost]: ADVENTURE CARD (CR 715), authored as TWO entries -- 'Brightcap Badger' (the {3}{G} 3/4 creature face) and 'Fungus Frolic' (the {2}{G} instant half). S
- allowlisted divergence -- Fungus Frolic [mana_cost]: The ADVENTURE HALF of Brightcap Badger // Fungus Frolic -- see the Brightcap Badger entry. Scryfall's combined mana_cost is '{3}{G} // {2}{G}'; the in
- allowlisted divergence -- Fungus Frolic [P/T]: An Instant has no power or toughness. Scryfall reports 3/4 because it describes the COMBINED card, whose creature face is the 3/4 Brightcap Badger. Gi
- allowlisted divergence -- Mycoloth [keywords]: 'Devour 2' is a real keyword and is FULLY MODELLED -- but via the `devour` CardParam, not via Keyword::Devour. The engine's Keyword enum deliberately 
- allowlisted divergence -- Brutal Cathar [keywords]: Transforming DFC (Brutal Cathar // Moonrage Brute): Scryfall reports CARD-LEVEL keywords for both faces. The front face's only keyword is Daybound, mo
- allowlisted divergence -- Moonrage Brute [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the front's Daybound and the layout's Transform; Nightbound is modelled structurall
- allowlisted divergence -- Bloodline Keeper [keywords]: Transforming DFC (Bloodline Keeper // Lord of Lineage): Scryfall reports CARD-LEVEL keywords for both faces (Flying, Transform). Transform is the layo
- allowlisted divergence -- Lord of Lineage [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the layout's Transform; the back face carries no transform of its own (transform_fr
- allowlisted divergence -- Emrakul, the Aeons Torn [keywords]: 'Protection from spells that are one or more colors' is a real keyword but INERT here (PROVISIONAL, ledger Q12): nothing in a goldfish game targets, d
- allowlisted divergence -- Garruk's Harbinger [keywords]: 'Hexproof from black' is a real keyword but INERT here (PROVISIONAL, user sign-off pending; disclosed in the card's bracket): the passive goldfish opp
- allowlisted divergence -- Bloated Contaminator [keywords]: Toxic and Proliferate are not engine keywords (the loader has no tag for either): toxic 1 is the toxic param (ApplyToxicPoison, both combat damage-ste
- allowlisted divergence -- Westvale Abbey [keywords]: Transforming DFC (Westvale Abbey // Ormendahl, Profane Prince): Scryfall reports CARD-LEVEL keywords for both faces (Flying, Lifelink, Indestructible,
- allowlisted divergence -- Ormendahl, Profane Prince [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the layout's Transform; the back face carries no transform of its own (transform_fr
- oracle_text advisory -- Dauntless Dourbark: oracle_text diverges (similarity 0.68); scryfall="Dauntless Dourbark's power and toughness are each equal to the number of Forests you control plus the number o
- oracle_text advisory -- Timber Protector: oracle_text diverges (similarity 0.46); scryfall='Other Treefolk creatures you control get +1/+1.
Other Treefolk and Forests you control have indestructible.'
- oracle_text advisory -- Heartwood Storyteller: oracle_text diverges (similarity 0.66); scryfall="Whenever a player casts a noncreature spell, each of that player's opponents may draw a card."
- oracle_text advisory -- Great Oak Guardian: oracle_text diverges (similarity 0.58); scryfall='Flash (You may cast this spell any time you could cast an instant.)
Reach
When this creature enters, creatur
- oracle_text advisory -- Lord of the Undead: oracle_text diverges (similarity 0.50); scryfall='Other Zombie creatures get +1/+1.
{1}{B}, {T}: Return target Zombie card from your graveyard to your hand.'
- oracle_text advisory -- Lord of the Accursed: oracle_text diverges (similarity 0.48); scryfall='Other Zombies you control get +1/+1.
{1}{B}, {T}: All Zombies gain menace until end of turn.'
- oracle_text advisory -- Gravecrawler: oracle_text diverges (similarity 0.57); scryfall="This creature can't block.
You may cast this card from your graveyard as long as you control a Zombie."
- oracle_text advisory -- Deeproot Pilgrimage: oracle_text diverges (similarity 0.55); scryfall='Whenever one or more nontoken Merfolk you control become tapped, create a 1/1 blue Merfolk creature token with
- oracle_text advisory -- Svyelun of Sea and Sky: oracle_text diverges (similarity 0.73); scryfall='Svyelun has indestructible as long as you control at least two other Merfolk.
Whenever Svyelun attacks, draw 
- oracle_text advisory -- Wanderwine Prophets: oracle_text diverges (similarity 0.11); scryfall='Champion a Merfolk (When this enters, sacrifice it unless you exile another Merfolk you control. When this lea
- oracle_text advisory -- Arid Mesa: oracle_text diverges (similarity 0.43); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Plains card, put it onto the battl
- oracle_text advisory -- Decimator of the Provinces: oracle_text diverges (similarity 0.22); scryfall="Emerge {6}{G}{G}{G} (You may cast this spell by sacrificing a creature and paying the emerge cost reduced by t
- oracle_text advisory -- End-Raze Forerunners: oracle_text diverges (similarity 0.15); scryfall='Vigilance, trample, haste
When this creature enters, other creatures you control get +2/+2 and gain vigilance
- oracle_text advisory -- Flinthoof Boar: oracle_text diverges (similarity 0.17); scryfall='This creature gets +1/+1 as long as you control a Mountain.
{R}: This creature gains haste until end of turn.
- oracle_text advisory -- Herald of Ilharg: oracle_text diverges (similarity 0.24); scryfall='Trample
Whenever you cast a creature spell, put two +1/+1 counters on this creature. If that spell has mana v
- oracle_text advisory -- Herald's Horn: oracle_text diverges (similarity 0.26); scryfall="As this artifact enters, choose a creature type.
Creature spells you cast of the chosen type cost {1} less to
- oracle_text advisory -- Ilharg, the Raze-Boar: oracle_text diverges (similarity 0.21); scryfall="Trample
Whenever Ilharg attacks, you may put a creature card from your hand onto the battlefield tapped and a
- oracle_text advisory -- Raggadragga, Goreguts Boss: oracle_text diverges (similarity 0.23); scryfall='Each creature you control with a mana ability gets +2/+2.
Whenever a creature you control with a mana ability
- oracle_text advisory -- Gideon, Ally of Zendikar: oracle_text diverges (similarity 0.10); scryfall='+1: Until end of turn, Gideon becomes a 5/5 Human Soldier Ally creature with indestructible that\'s still a pl
- oracle_text advisory -- Basri, Tomorrow's Champion: oracle_text diverges (similarity 0.15); scryfall="{W}, {T}, Exert Basri: Create a 1/1 white Cat creature token with lifelink. (An exerted creature won't untap d
- oracle_text advisory -- Incinerate: oracle_text diverges (similarity 0.47); scryfall="Incinerate deals 3 damage to any target. A creature dealt damage this way can't be regenerated this turn."
- oracle_text advisory -- Ensnaring Bridge: oracle_text diverges (similarity 0.43); scryfall="Creatures with power greater than the number of cards in your hand can't attack."
- oracle_text advisory -- Flamebreak: oracle_text diverges (similarity 0.53); scryfall="Flamebreak deals 3 damage to each creature without flying and each player. Creatures dealt damage this way can
- oracle_text advisory -- Pyromancer Ascension: oracle_text diverges (similarity 0.70); scryfall='Whenever you cast an instant or sorcery spell that has the same name as a card in your graveyard, you may put 
- oracle_text advisory -- Goblin Guide: oracle_text diverges (similarity 0.60); scryfall="Haste
Whenever this creature attacks, defending player reveals the top card of their library. If it's a land 
- oracle_text advisory -- Light Up the Stage: oracle_text diverges (similarity 0.69); scryfall='Spectacle {R} (You may cast this spell for its spectacle cost rather than its mana cost if an opponent lost li
- oracle_text advisory -- Crystalline Sliver: oracle_text diverges (similarity 0.61); scryfall="All Slivers have shroud. (They can't be the targets of spells or abilities.)"
- oracle_text advisory -- Galerider Sliver: oracle_text diverges (similarity 0.41); scryfall='Sliver creatures you control have flying.'
- oracle_text advisory -- Striking Sliver: oracle_text diverges (similarity 0.31); scryfall='Sliver creatures you control have first strike. (They deal combat damage before creatures without first strike
- oracle_text advisory -- Cloudshredder Sliver: oracle_text diverges (similarity 0.48); scryfall='Sliver creatures you control have flying and haste.'
- oracle_text advisory -- Hibernation Sliver: oracle_text diverges (similarity 0.49); scryfall='All Slivers have "Pay 2 life: Return this permanent to its owner\'s hand."'
- oracle_text advisory -- Cavern of Souls: oracle_text diverges (similarity 0.23); scryfall="As this land enters, choose a creature type.
{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Unclaimed Territory: oracle_text diverges (similarity 0.15); scryfall='As this land enters, choose a creature type.
{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Secluded Courtyard: oracle_text diverges (similarity 0.21); scryfall='As this land enters, choose a creature type.
{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Mutavault: oracle_text diverges (similarity 0.56); scryfall="{T}: Add {C}.
{1}: This land becomes a 2/2 creature with all creature types until end of turn. It's still a l
- oracle_text advisory -- Aether Vial: oracle_text diverges (similarity 0.35); scryfall='At the beginning of your upkeep, you may put a charge counter on this artifact.
{T}: You may put a creature c
- oracle_text advisory -- Reliquary Tower: oracle_text diverges (similarity 0.44); scryfall='You have no maximum hand size.
{T}: Add {C}.'
- oracle_text advisory -- Dwarven Hold: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.
You may choose not to untap this land during your untap step.
At the beginning of y
- oracle_text advisory -- Mercadian Bazaar: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.
{T}: Put a storage counter on this land.
{T}, Remove any number of storage counters
- oracle_text advisory -- Rushwood Grove: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.
{T}: Put a storage counter on this land.
{T}, Remove any number of storage counters
- oracle_text advisory -- Hollow Trees: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.
You may choose not to untap this land during your untap step.
At the beginning of y
- oracle_text advisory -- Tinder Farm: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.
{T}: Add {G}.
{T}, Sacrifice this land: Add {R}{W}.'
- oracle_text advisory -- Maze of Ith: oracle_text diverges (similarity 0.23); scryfall='{T}: Untap target attacking creature. Prevent all combat damage that would be dealt to and dealt by that creat
- oracle_text advisory -- Drop of Honey: oracle_text diverges (similarity 0.26); scryfall="At the beginning of your upkeep, destroy the creature with the least power. It can't be regenerated. If two or
- oracle_text advisory -- Fall of the Titans: oracle_text diverges (similarity 0.14); scryfall='Surge {X}{R} (You may cast this spell for its surge cost if you or a teammate has cast another spell this turn
- oracle_text advisory -- Temple of Epiphany: oracle_text diverges (similarity 0.60); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Thundering Falls: oracle_text diverges (similarity 0.63); scryfall='({T}: Add {U} or {R}.)
This land enters tapped.
When this land enters, surveil 1. (Look at the top card of y
- oracle_text advisory -- Land's Edge: oracle_text diverges (similarity 0.51); scryfall='Discard a card: If the discarded card was a land card, this enchantment deals 2 damage to target player or pla
- oracle_text advisory -- Throes of Chaos: oracle_text diverges (similarity 0.06); scryfall='Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland card tha
- oracle_text advisory -- Tournament Grounds: oracle_text diverges (similarity 0.37); scryfall='{T}: Add {C}.
{T}: Add {R}, {W}, or {B}. Spend this mana only to cast a Knight or Equipment spell.'
- oracle_text advisory -- Dauntless Bodyguard: oracle_text diverges (similarity 0.55); scryfall='As this creature enters, choose another creature you control.
Sacrifice this creature: The chosen creature ga
- oracle_text advisory -- Venerable Knight: oracle_text diverges (similarity 0.52); scryfall='When this creature dies, put a +1/+1 counter on target Knight you control.'
- oracle_text advisory -- Acclaimed Contender: oracle_text diverges (similarity 0.45); scryfall='When this creature enters, if you control another Knight, look at the top five cards of your library. You may 
- oracle_text advisory -- Knight Exemplar: oracle_text diverges (similarity 0.27); scryfall='First strike (This creature deals combat damage before creatures without first strike.)
Other Knight creature
- oracle_text advisory -- Valiant Knight: oracle_text diverges (similarity 0.18); scryfall='Other Knights you control get +1/+1.
{3}{W}{W}: Knights you control gain double strike until end of turn.'
- oracle_text advisory -- Kinsbaile Cavalier: oracle_text diverges (similarity 0.05); scryfall='Knight creatures you control have double strike.'
- oracle_text advisory -- Marshal of Zhalfir: oracle_text diverges (similarity 0.49); scryfall='Other Knights you control get +1/+1.
{W}{U}, {T}: Tap another target creature.'
- oracle_text advisory -- Haytham Kenway: oracle_text diverges (similarity 0.53); scryfall='Protection from Assassins
Other Knights you control get +2/+2 and have protection from Assassins.
When Hayth
- oracle_text advisory -- Adeline, Resplendent Cathar: oracle_text diverges (similarity 0.76); scryfall="Vigilance
Adeline's power is equal to the number of creatures you control.
Whenever you attack, for each opp
- oracle_text advisory -- Accorder Paladin: oracle_text diverges (similarity 0.33); scryfall='Battle cry (Whenever this creature attacks, each other attacking creature gets +1/+0 until end of turn.)'
- oracle_text advisory -- Silverblade Paladin: oracle_text diverges (similarity 0.25); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Niv-Mizzet, the Firemind: oracle_text diverges (similarity 0.16); scryfall='Flying
Whenever you draw a card, Niv-Mizzet deals 1 damage to any target.
{T}: Draw a card.'
- oracle_text advisory -- Niv-Mizzet, Parun: oracle_text diverges (similarity 0.23); scryfall="This spell can't be countered.
Flying
Whenever you draw a card, Niv-Mizzet deals 1 damage to any target.
Wh
- oracle_text advisory -- Curiosity: oracle_text diverges (similarity 0.16); scryfall='Enchant creature
Whenever enchanted creature deals damage to an opponent, you may draw a card.'
- oracle_text advisory -- Tandem Lookout: oracle_text diverges (similarity 0.38); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Hero of Bladehold: oracle_text diverges (similarity 0.50); scryfall='Battle cry (Whenever this creature attacks, each other attacking creature gets +1/+0 until end of turn.)
When
- oracle_text advisory -- Silhana Ledgewalker: oracle_text diverges (similarity 0.61); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)
This creature can
- oracle_text advisory -- Keen Sense: oracle_text diverges (similarity 0.28); scryfall='Enchant creature
Whenever enchanted creature deals damage to an opponent, you may draw a card.'
- oracle_text advisory -- Dryad Arbor: oracle_text diverges (similarity 0.49); scryfall='(This land isn\'t a spell, it\'s affected by summoning sickness, and it has "{T}: Add {G}.")'
- oracle_text advisory -- Windswept Heath: oracle_text diverges (similarity 0.18); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Plains card, put it onto the battlef
- oracle_text advisory -- Marsh Flats: oracle_text diverges (similarity 0.32); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Swamp card, put it onto the battlefi
- oracle_text advisory -- Bloodstained Mire: oracle_text diverges (similarity 0.15); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Mountain card, put it onto the battle
- oracle_text advisory -- Wooded Foothills: oracle_text diverges (similarity 0.27); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Forest card, put it onto the battl
- oracle_text advisory -- Grove of the Burnwillows: oracle_text diverges (similarity 0.20); scryfall='{T}: Add {C}.
{T}: Add {R} or {G}. Each opponent gains 1 life.'
- oracle_text advisory -- Ignoble Hierarch: oracle_text diverges (similarity 0.56); scryfall='Exalted (Whenever a creature you control attacks alone, that creature gets +1/+1 until end of turn.)
{T}: Add
- oracle_text advisory -- Skyshroud Cutter: oracle_text diverges (similarity 0.38); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have each other player gain 5 life."
- oracle_text advisory -- Plague Drone: oracle_text diverges (similarity 0.70); scryfall='Flying
Rot Fly — If an opponent would gain life, that player loses that much life instead.'
- oracle_text advisory -- Aria of Flame: oracle_text diverges (similarity 0.78); scryfall='When this enchantment enters, each opponent gains 10 life.
Whenever you cast an instant or sorcery spell, put
- oracle_text advisory -- Fiery Justice: oracle_text diverges (similarity 0.54); scryfall='Fiery Justice deals 5 damage divided as you choose among any number of targets. Target opponent gains 5 life.'
- oracle_text advisory -- Swords to Plowshares: oracle_text diverges (similarity 0.17); scryfall='Exile target creature. Its controller gains life equal to its power.'
- oracle_text advisory -- Invigorate: oracle_text diverges (similarity 0.52); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have an opponent gain 3 life.
Target
- oracle_text advisory -- Reverent Silence: oracle_text diverges (similarity 0.38); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have each other player gain 6 life.

- oracle_text advisory -- Idyllic Tutor: oracle_text diverges (similarity 0.30); scryfall='Search your library for an enchantment card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Enlightened Tutor: oracle_text diverges (similarity 0.32); scryfall='Search your library for an artifact or enchantment card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Forbidden Orchard: oracle_text diverges (similarity 0.33); scryfall='{T}: Add one mana of any color.
Whenever you tap this land for mana, target opponent creates a 1/1 colorless 
- oracle_text advisory -- Reflecting Pool: oracle_text diverges (similarity 0.26); scryfall='{T}: Add one mana of any type that a land you control could produce.'
- oracle_text advisory -- Izzet Signet: oracle_text diverges (similarity 0.05); scryfall='{1}, {T}: Add {U}{R}.'
- oracle_text advisory -- Ponder: oracle_text diverges (similarity 0.14); scryfall='Look at the top three cards of your library, then put them back in any order. You may shuffle.
Draw a card.'
- oracle_text advisory -- Preordain: oracle_text diverges (similarity 0.27); scryfall='Scry 2, then draw a card. (To scry 2, look at the top two cards of your library, then put any number of them o
- oracle_text advisory -- Expressive Iteration: oracle_text diverges (similarity 0.45); scryfall='Look at the top three cards of your library. Put one of them into your hand, put one of them on the bottom of 
- oracle_text advisory -- Crackle with Power: oracle_text diverges (similarity 0.17); scryfall='Crackle with Power deals five times X damage to each of up to X targets.'
- oracle_text advisory -- Remand: oracle_text diverges (similarity 0.12); scryfall="Counter target spell. If that spell is countered this way, put it into its owner's hand instead of into that p
- oracle_text advisory -- Memory Lapse: oracle_text diverges (similarity 0.40); scryfall="Counter target spell. If that spell is countered this way, put it on top of its owner's library instead of int
- oracle_text advisory -- Distorting Wake: oracle_text diverges (similarity 0.34); scryfall="Return X target nonland permanents to their owners' hands."
- oracle_text advisory -- Icy Blast: oracle_text diverges (similarity 0.64); scryfall="Tap X target creatures.
Ferocious — If you control a creature with power 4 or greater, those creatures don't 
- oracle_text advisory -- Hinata, Dawn-Crowned: oracle_text diverges (similarity 0.31); scryfall='Flying, trample
Spells you cast cost {1} less to cast for each target.
Spells your opponents cast cost {1} m
- oracle_text advisory -- Izzet Boilerworks: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {U}{
- oracle_text advisory -- Orzhov Basilica: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {W}{
- oracle_text advisory -- Soulfire Eruption: oracle_text diverges (similarity 0.28); scryfall="Choose any number of target creatures, planeswalkers, and/or players. For each of them, exile the top card of 
- oracle_text advisory -- Magma Opus: oracle_text diverges (similarity 0.46); scryfall='Magma Opus deals 4 damage divided as you choose among any number of targets. Tap two target permanents. Create
- oracle_text advisory -- Reality Spasm: oracle_text diverges (similarity 0.21); scryfall='Choose one —
• Tap X target permanents.
• Untap X target permanents.'
- oracle_text advisory -- Ornithopter of Paradise: oracle_text diverges (similarity 0.13); scryfall='Flying
{T}: Add one mana of any color.'
- oracle_text advisory -- Gamble: oracle_text diverges (similarity 0.22); scryfall='Search your library for a card, put that card into your hand, discard a card at random, then shuffle.'
- oracle_text advisory -- Irencrag Feat: oracle_text diverges (similarity 0.10); scryfall='Add seven {R}. You can cast only one more spell this turn.'
- oracle_text advisory -- Pyretic Ritual: oracle_text diverges (similarity 0.05); scryfall='Add {R}{R}{R}.'
- oracle_text advisory -- Seething Song: oracle_text diverges (similarity 0.08); scryfall='Add {R}{R}{R}{R}{R}.'
- oracle_text advisory -- Desperate Ritual: oracle_text diverges (similarity 0.18); scryfall="Add {R}{R}{R}.
Splice onto Arcane {1}{R} (As you cast an Arcane spell, you may reveal this card from your han
- oracle_text advisory -- Dragonlord Kolaghan: oracle_text diverges (similarity 0.53); scryfall='Flying, haste
Other creatures you control have haste.
Whenever an opponent casts a creature or planeswalker 
- oracle_text advisory -- Karrthus, Tyrant of Jund: oracle_text diverges (similarity 0.37); scryfall='Flying, haste
When Karrthus enters, gain control of all Dragons, then untap all Dragons.
Other Dragon creatu
- oracle_text advisory -- Ruby Medallion: oracle_text diverges (similarity 0.17); scryfall='Red spells you cast cost {1} less to cast.'
- oracle_text advisory -- Lotus Bloom: oracle_text diverges (similarity 0.23); scryfall='Suspend 3—{0} (Rather than cast this card from your hand, pay {0} and exile it with three time counters on it.
- oracle_text advisory -- Rite of Flame: oracle_text diverges (similarity 0.21); scryfall='Add {R}{R}, then add {R} for each card named Rite of Flame in each graveyard.'
- oracle_text advisory -- Scourge of Valkas: oracle_text diverges (similarity 0.32); scryfall='Flying
Whenever this creature or another Dragon you control enters, it deals X damage to any target, where X 
- oracle_text advisory -- Lathliss, Dragon Queen: oracle_text diverges (similarity 0.31); scryfall='Flying
Whenever another nontoken Dragon you control enters, create a 5/5 red Dragon creature token with flyin
- oracle_text advisory -- Utvara Hellkite: oracle_text diverges (similarity 0.24); scryfall='Flying
Whenever a Dragon you control attacks, create a 6/6 red Dragon creature token with flying.'
- oracle_text advisory -- Dragonstorm: oracle_text diverges (similarity 0.16); scryfall='Search your library for a Dragon permanent card, put it onto the battlefield, then shuffle.
Storm (When you c
- oracle_text advisory -- Apex of Power: oracle_text diverges (similarity 0.15); scryfall='Exile the top seven cards of your library. Until end of turn, you may cast spells from among them.
If this sp
- oracle_text advisory -- Slippery Bogle: oracle_text diverges (similarity 0.41); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)"
- oracle_text advisory -- Gladecover Scout: oracle_text diverges (similarity 0.76); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)"
- oracle_text advisory -- Kor Spiritdancer: oracle_text diverges (similarity 0.53); scryfall='This creature gets +2/+2 for each Aura attached to it.
Whenever you cast an Aura spell, you may draw a card.'
- oracle_text advisory -- Light-Paws, Emperor's Voice: oracle_text diverges (similarity 0.74); scryfall='Whenever an Aura you control enters, if you cast it, you may search your library for an Aura card with mana va
- oracle_text advisory -- Ethereal Armor: oracle_text diverges (similarity 0.33); scryfall='Enchant creature
Enchanted creature gets +1/+1 for each enchantment you control and has first strike.'
- oracle_text advisory -- Rancor: oracle_text diverges (similarity 0.68); scryfall="Enchant creature
Enchanted creature gets +2/+0 and has trample.
When this Aura is put into a graveyard from 
- oracle_text advisory -- Daybreak Coronet: oracle_text diverges (similarity 0.31); scryfall='Enchant creature with another Aura attached to it
Enchanted creature gets +3/+3 and has first strike, vigilan
- oracle_text advisory -- Armadillo Cloak: oracle_text diverges (similarity 0.56); scryfall='Enchant creature
Enchanted creature gets +2/+2 and has trample.
Whenever enchanted creature deals damage, yo
- oracle_text advisory -- Hyena Umbra: oracle_text diverges (similarity 0.52); scryfall='Enchant creature
Enchanted creature gets +1/+1 and has first strike.
Umbra armor (If enchanted creature woul
- oracle_text advisory -- Spirit Mantle: oracle_text diverges (similarity 0.66); scryfall='Enchant creature
Enchanted creature gets +1/+1 and has protection from creatures.'
- oracle_text advisory -- Spider Umbra: oracle_text diverges (similarity 0.40); scryfall='Enchant creature
Enchanted creature gets +1/+1 and has reach. (It can block creatures with flying.)
Umbra ar
- oracle_text advisory -- Ancestral Mask: oracle_text diverges (similarity 0.59); scryfall='Enchant creature
Enchanted creature gets +2/+2 for each other enchantment on the battlefield.'
- oracle_text advisory -- Alpha Authority: oracle_text diverges (similarity 0.54); scryfall="Enchant creature
Enchanted creature has hexproof and can't be blocked by more than one creature."
- oracle_text advisory -- Gryff's Boon: oracle_text diverges (similarity 0.75); scryfall='Enchant creature
Enchanted creature gets +1/+0 and has flying.
{3}{W}: Return this card from your graveyard 
- oracle_text advisory -- Audacity: oracle_text diverges (similarity 0.59); scryfall="Enchant creature
Enchanted creature gets +2/+0 and has trample. (It can deal excess combat damage to the play
- oracle_text advisory -- All That Glitters: oracle_text diverges (similarity 0.57); scryfall='Enchant creature
Enchanted creature gets +1/+1 for each artifact and/or enchantment you control.'
- oracle_text advisory -- Spirit Link: oracle_text diverges (similarity 0.32); scryfall='Enchant creature (Target a creature as you cast this. This card enters attached to that creature.)
Whenever e
- oracle_text advisory -- Lion Umbra: oracle_text diverges (similarity 0.69); scryfall='Enchant modified creature (Equipment, Auras its controller controls, and counters are modifications.)
Enchant
- oracle_text advisory -- Brushland: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{T}: Add {G} or {W}. This land deals 1 damage to you.'
- oracle_text advisory -- Branchloft Pathway: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {G}.'
- oracle_text advisory -- Darkbore Pathway: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {B}.'
- oracle_text advisory -- Goblin King: oracle_text diverges (similarity 0.31); scryfall='Other Goblins get +1/+1 and have mountainwalk.'
- oracle_text advisory -- Goblin Chieftain: oracle_text diverges (similarity 0.41); scryfall='Haste (This creature can attack and {T} as soon as it comes under your control.)
Other Goblin creatures you c
- oracle_text advisory -- Goblin Warchief: oracle_text diverges (similarity 0.52); scryfall='Goblin spells you cast cost {1} less to cast.
Goblins you control have haste.'
- oracle_text advisory -- Goblin Piledriver: oracle_text diverges (similarity 0.43); scryfall="Protection from blue (This creature can't be blocked, targeted, dealt damage, or enchanted by anything blue.)\
- oracle_text advisory -- Goblin Matron: oracle_text diverges (similarity 0.66); scryfall='When this creature enters, you may search your library for a Goblin card, reveal that card, put it into your h
- oracle_text advisory -- Mogg War Marshal: oracle_text diverges (similarity 0.56); scryfall='Echo {1}{R} (At the beginning of your upkeep, if this came under your control since the beginning of your last
- oracle_text advisory -- Siege-Gang Commander: oracle_text diverges (similarity 0.58); scryfall='When this creature enters, create three 1/1 red Goblin creature tokens.
{1}{R}, Sacrifice a Goblin: This crea
- oracle_text advisory -- Skirk Prospector: oracle_text diverges (similarity 0.31); scryfall='Sacrifice a Goblin: Add {R}.'
- oracle_text advisory -- Krenko, Mob Boss: oracle_text diverges (similarity 0.43); scryfall='{T}: Create X 1/1 red Goblin creature tokens, where X is the number of Goblins you control.'
- oracle_text advisory -- Pashalik Mons: oracle_text diverges (similarity 0.52); scryfall='Whenever Pashalik Mons or another Goblin you control dies, Pashalik Mons deals 1 damage to any target.
{3}{R}
- oracle_text advisory -- Rundvelt Hordemaster: oracle_text diverges (similarity 0.36); scryfall="Other Goblins you control get +1/+1.
Whenever this creature or another Goblin you control dies, exile the top
- oracle_text advisory -- Goblin Lackey: oracle_text diverges (similarity 0.56); scryfall='Whenever this creature deals damage to a player, you may put a Goblin permanent card from your hand onto the b
- oracle_text advisory -- Muxus, Goblin Grandee: oracle_text diverges (similarity 0.46); scryfall='When Muxus enters, reveal the top six cards of your library. Put all Goblin creature cards with mana value 5 o
- oracle_text advisory -- Goblin Chainwhirler: oracle_text diverges (similarity 0.24); scryfall='First strike
When this creature enters, it deals 1 damage to each opponent and each creature and planeswalker
- oracle_text advisory -- Twinshot Sniper: oracle_text diverges (similarity 0.50); scryfall='Reach
When this creature enters, it deals 2 damage to any target.
Channel — {1}{R}, Discard this card: It de
- oracle_text advisory -- Stingscourger: oracle_text diverges (similarity 0.71); scryfall="Echo {3}{R} (At the beginning of your upkeep, if this came under your control since the beginning of your last
- oracle_text advisory -- Hunted Phantasm: oracle_text diverges (similarity 0.34); scryfall="This creature can't be blocked.
When this creature enters, target opponent creates five 1/1 red Goblin creatu
- oracle_text advisory -- Suture Priest: oracle_text diverges (similarity 0.49); scryfall='Whenever another creature you control enters, you may gain 1 life.
Whenever a creature an opponent controls e
- oracle_text advisory -- Massacre Wurm: oracle_text diverges (similarity 0.38); scryfall='When this creature enters, creatures your opponents control get -2/-2 until end of turn.
Whenever a creature 
- oracle_text advisory -- Soul Warden: oracle_text diverges (similarity 0.15); scryfall='Whenever another creature enters, you gain 1 life.'
- oracle_text advisory -- Essence Warden: oracle_text diverges (similarity 0.24); scryfall='Whenever another creature enters, you gain 1 life.'
- oracle_text advisory -- City of Brass: oracle_text diverges (similarity 0.13); scryfall='Whenever this land becomes tapped, it deals 1 damage to you.
{T}: Add one mana of any color.'
- oracle_text advisory -- Defense of the Heart: oracle_text diverges (similarity 0.43); scryfall='At the beginning of your upkeep, if an opponent controls three or more creatures, sacrifice this enchantment, 
- oracle_text advisory -- Sylvan Scrying: oracle_text diverges (similarity 0.47); scryfall='Search your library for a land card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Crop Rotation: oracle_text diverges (similarity 0.42); scryfall='As an additional cost to cast this spell, sacrifice a land.
Search your library for a land card, put that car
- oracle_text advisory -- Varchild's War-Riders: oracle_text diverges (similarity 0.58); scryfall='Cumulative upkeep—Have an opponent create a 1/1 red Survivor creature token. (At the beginning of your upkeep,
- oracle_text advisory -- Azorius Chancery: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {W}{
- oracle_text advisory -- Tree of Tales: oracle_text diverges (similarity 0.15); scryfall='{T}: Add {G}.'
- oracle_text advisory -- Misty Rainforest: oracle_text diverges (similarity 0.15); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Island card, put it onto the battlef
- oracle_text advisory -- Verdant Catacombs: oracle_text diverges (similarity 0.26); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Forest card, put it onto the battlefi
- oracle_text advisory -- Scalding Tarn: oracle_text diverges (similarity 0.16); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for an Island or Mountain card, put it onto the batt
- oracle_text advisory -- Cosmic Spider-Man: oracle_text diverges (similarity 0.33); scryfall='Flying, first strike, trample, lifelink, haste
At the beginning of combat on your turn, other Spiders you con
- oracle_text advisory -- Mana Cannons: oracle_text diverges (similarity 0.44); scryfall='Whenever you cast a multicolored spell, this enchantment deals X damage to any target, where X is the number o
- oracle_text advisory -- Ancient Cornucopia: oracle_text diverges (similarity 0.43); scryfall="Whenever you cast a spell that's one or more colors, you may gain 1 life for each of that spell's colors. Do t
- oracle_text advisory -- Two-Headed Hellkite: oracle_text diverges (similarity 0.26); scryfall='Flying, menace, haste
Whenever this creature attacks, draw two cards.'
- oracle_text advisory -- Progenitus: oracle_text diverges (similarity 0.28); scryfall="Protection from everything
If Progenitus would be put into a graveyard from anywhere, reveal Progenitus and s
- oracle_text advisory -- Faeburrow Elder: oracle_text diverges (similarity 0.36); scryfall='Vigilance
This creature gets +1/+1 for each color among permanents you control.
{T}: For each color among pe
- oracle_text advisory -- Bloom Tender: oracle_text diverges (similarity 0.52); scryfall='Vivid — {T}: For each color among permanents you control, add one mana of that color.'
- oracle_text advisory -- Deathrite Shaman: oracle_text diverges (similarity 0.46); scryfall='{T}: Exile target land card from a graveyard. Add one mana of any color. (Activate only as an instant.)
{B}, 
- oracle_text advisory -- Lightning Greaves: oracle_text diverges (similarity 0.18); scryfall="Equipped creature has haste and shroud. (It can't be the target of spells or abilities.)
Equip {0}"
- oracle_text advisory -- Maelstrom Archangel: oracle_text diverges (similarity 0.31); scryfall='Flying
Whenever this creature deals combat damage to a player, you may cast a spell from your hand without pa
- oracle_text advisory -- Jared Carthalion: oracle_text diverges (similarity 0.60); scryfall="+1: Create a 3/3 Kavu creature token with trample that's all colors.
−3: Choose up to two target creatures. F
- oracle_text advisory -- Nicol Bolas, Planeswalker: oracle_text diverges (similarity 0.21); scryfall="+3: Destroy target noncreature permanent.
−2: Gain control of target creature.
−9: Nicol Bolas deals 7 damag
- oracle_text advisory -- Oko, Thief of Crowns: oracle_text diverges (similarity 0.42); scryfall='+2: Create a Food token. (It\'s an artifact with "{2}, {T}, Sacrifice this token: You gain 3 life.")
+1: Targ
- oracle_text advisory -- Garth One-Eye: oracle_text diverges (similarity 0.34); scryfall="{T}: Choose a card name that hasn't been chosen from among Disenchant, Braingeyser, Terror, Shivan Dragon, Reg
- oracle_text advisory -- Black Lotus: oracle_text diverges (similarity 0.36); scryfall='{T}, Sacrifice this artifact: Add three mana of any one color.'
- oracle_text advisory -- Terror: oracle_text diverges (similarity 0.32); scryfall="Destroy target nonartifact, nonblack creature. It can't be regenerated."
- oracle_text advisory -- Shivan Dragon: oracle_text diverges (similarity 0.32); scryfall='Flying
{R}: This creature gets +1/+0 until end of turn.'
- oracle_text advisory -- Regrowth: oracle_text diverges (similarity 0.46); scryfall='Return target card from your graveyard to your hand.'
- oracle_text advisory -- Unite the Coalition: oracle_text diverges (similarity 0.21); scryfall="Choose five. You may choose the same mode more than once.
• Target permanent phases out.
• Target player dra
- oracle_text advisory -- Disenchant: oracle_text diverges (similarity 0.21); scryfall='Destroy target artifact or enchantment.'
- oracle_text advisory -- Mirrorwing Dragon: oracle_text diverges (similarity 0.42); scryfall='Flying
Whenever a player casts an instant or sorcery spell that targets only this creature, that player copie
- oracle_text advisory -- Zada, Hedron Grinder: oracle_text diverges (similarity 0.57); scryfall='Whenever you cast an instant or sorcery spell that targets only Zada, copy that spell for each other creature 
- oracle_text advisory -- Goblin Instigator: oracle_text diverges (similarity 0.32); scryfall='When this creature enters, create a 1/1 red Goblin creature token.'
- oracle_text advisory -- Fists of Flame: oracle_text diverges (similarity 0.36); scryfall="Draw a card. Until end of turn, target creature gains trample and gets +1/+0 for each card you've drawn this t
- oracle_text advisory -- Luxurious Libation: oracle_text diverges (similarity 0.24); scryfall='Target creature gets +X/+X until end of turn. Create a 1/1 green and white Citizen creature token.'
- oracle_text advisory -- Fortifying Draught: oracle_text diverges (similarity 0.33); scryfall='You gain 2 life. Target creature gets +X/+X until end of turn, where X is the amount of life you gained this t
- oracle_text advisory -- Gold Rush: oracle_text diverges (similarity 0.36); scryfall='Create a Treasure token. Until end of turn, up to one target creature gets +2/+2 for each Treasure you control
- oracle_text advisory -- Ancestral Anger: oracle_text diverges (similarity 0.52); scryfall='Target creature gains trample and gets +X/+0 until end of turn, where X is 1 plus the number of cards named An
- oracle_text advisory -- Oracle's Restoration: oracle_text diverges (similarity 0.10); scryfall='Target creature you control gets +1/+1 until end of turn. You draw a card and gain 1 life.'
- oracle_text advisory -- Expedite: oracle_text diverges (similarity 0.29); scryfall='Target creature gains haste until end of turn.
Draw a card.'
- oracle_text advisory -- Impolite Entrance: oracle_text diverges (similarity 0.18); scryfall='Target creature gains trample and haste until end of turn.
Draw a card.'
- oracle_text advisory -- Scale the Heights: oracle_text diverges (similarity 0.49); scryfall='Put a +1/+1 counter on up to one target creature. You gain 2 life. You may play an additional land this turn.\
- oracle_text advisory -- Twinflame: oracle_text diverges (similarity 0.42); scryfall="Strive — This spell costs {2}{R} more to cast for each target beyond the first.
Choose any number of target c
- oracle_text advisory -- Gruul Turf: oracle_text diverges (similarity 0.39); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {R}{
- oracle_text advisory -- Kazandu Refuge: oracle_text diverges (similarity 0.50); scryfall='This land enters tapped.
When this land enters, you gain 1 life.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Rootbound Crag: oracle_text diverges (similarity 0.43); scryfall='This land enters tapped unless you control a Mountain or a Forest.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Colossus Hammer: oracle_text diverges (similarity 0.25); scryfall='Equipped creature gets +10/+10 and loses flying.
Equip {8} ({8}: Attach to target creature you control. Equip
- oracle_text advisory -- Loxodon Warhammer: oracle_text diverges (similarity 0.36); scryfall='Equipped creature gets +3/+0 and has trample and lifelink.
Equip {3}'
- oracle_text advisory -- Shadowspear: oracle_text diverges (similarity 0.54); scryfall='Equipped creature gets +1/+1 and has trample and lifelink.
{1}: Permanents your opponents control lose hexpro
- oracle_text advisory -- Grafted Wargear: oracle_text diverges (similarity 0.52); scryfall='Equipped creature gets +3/+2.
Whenever this Equipment becomes unattached from a permanent, sacrifice that per
- oracle_text advisory -- O-Naginata: oracle_text diverges (similarity 0.49); scryfall='This Equipment can be attached only to a creature with power 3 or greater.
Equipped creature gets +3/+0 and h
- oracle_text advisory -- Ancient Den: oracle_text diverges (similarity 0.02); scryfall='{T}: Add {W}.'
- oracle_text advisory -- Bone Saw: oracle_text diverges (similarity 0.29); scryfall='Equipped creature gets +1/+0.
Equip {1} ({1}: Attach to target creature you control. Equip only as a sorcery.
- oracle_text advisory -- Paradise Mantle: oracle_text diverges (similarity 0.10); scryfall='Equipped creature has "{T}: Add one mana of any color."
Equip {1}'
- oracle_text advisory -- Cathar's Shield: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +0/+3 and has vigilance.
Equip {3} ({3}: Attach to target creature you control. Equip 
- oracle_text advisory -- Accorder's Shield: oracle_text diverges (similarity 0.23); scryfall="Equipped creature gets +0/+3 and has vigilance. (Attacking doesn't cause it to tap.)
Equip {3} ({3}: Attach t
- oracle_text advisory -- Kite Shield: oracle_text diverges (similarity 0.52); scryfall='Equipped creature gets +0/+3.
Equip {3} ({3}: Attach to target creature you control. Equip only as a sorcery.
- oracle_text advisory -- Spidersilk Net: oracle_text diverges (similarity 0.22); scryfall='Equipped creature gets +0/+2 and has reach. (It can block creatures with flying.)
Equip {2} ({2}: Attach to t
- oracle_text advisory -- Golem-Skin Gauntlets: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +1/+0 for each Equipment attached to it.
Equip {2} ({2}: Attach to target creature you
- oracle_text advisory -- Skateboard: oracle_text diverges (similarity 0.19); scryfall='When this Equipment enters, tap target permanent.
Equipped creature gets +1/+0 and has haste.
Equip {1} ({1}
- oracle_text advisory -- Dragonfire Blade: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +2/+2 and has hexproof from monocolored.
Equip {4}. This ability costs {1} less to act
- oracle_text advisory -- Deconstruction Hammer: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +1/+1 and has "{3}, {T}, Sacrifice Deconstruction Hammer: Destroy target artifact or en
- oracle_text advisory -- Sram, Senior Edificer: oracle_text diverges (similarity 0.08); scryfall='Whenever you cast an Aura, Equipment, or Vehicle spell, draw a card.'
- oracle_text advisory -- Cid, Freeflier Pilot: oracle_text diverges (similarity 0.13); scryfall='Equipment and Vehicle spells you cast cost {1} less to cast.
Jump — During your turn, Cid has flying.
{2}, {
- oracle_text advisory -- Sigarda's Aid: oracle_text diverges (similarity 0.14); scryfall='You may cast Aura and Equipment spells as though they had flash.
Whenever an Equipment you control enters, yo
- oracle_text advisory -- Dwalin, Weaponmaster: oracle_text diverges (similarity 0.12); scryfall='First strike
Whenever Dwalin enters or attacks, put a hone counter on each Equipment you control. (Each hone 
- oracle_text advisory -- Ardenn, Intrepid Archaeologist: oracle_text diverges (similarity 0.17); scryfall='At the beginning of combat on your turn, you may attach any number of Auras and Equipment you control to targe
- oracle_text advisory -- Umezawa's Jitte: oracle_text diverges (similarity 0.47); scryfall="Whenever equipped creature deals combat damage, put two charge counters on Umezawa's Jitte.
Remove a charge c
- oracle_text advisory -- Kor Duelist: oracle_text diverges (similarity 0.43); scryfall='As long as this creature is equipped, it has double strike. (It deals both first-strike and regular combat dam
- oracle_text advisory -- Puresteel Paladin: oracle_text diverges (similarity 0.34); scryfall='Whenever an Equipment you control enters, you may draw a card.
Metalcraft — Equipment you control have equip 
- oracle_text advisory -- Balan, Wandering Knight: oracle_text diverges (similarity 0.30); scryfall='First strike
Balan has double strike as long as two or more Equipment are attached to it.
{1}{W}: Attach all
- oracle_text advisory -- Armored Skyhunter: oracle_text diverges (similarity 0.49); scryfall='Flying
Whenever this creature attacks, look at the top six cards of your library. You may put an Aura or Equi
- oracle_text advisory -- Kemba, Kha Regent: oracle_text diverges (similarity 0.34); scryfall='At the beginning of your upkeep, create a 2/2 white Cat creature token for each Equipment attached to Kemba.'
- oracle_text advisory -- Stoneforge Mystic: oracle_text diverges (similarity 0.44); scryfall='When this creature enters, you may search your library for an Equipment card, reveal it, put it into your hand
- oracle_text advisory -- Unexpectedly Absent: oracle_text diverges (similarity 0.28); scryfall="Put target nonland permanent into its owner's library just beneath the top X cards of that library."
- oracle_text advisory -- Boros Garrison: oracle_text diverges (similarity 0.34); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {R}{
- oracle_text advisory -- Elvish Archdruid: oracle_text diverges (similarity 0.38); scryfall='Other Elf creatures you control get +1/+1.
{T}: Add {G} for each Elf you control.'
- oracle_text advisory -- Priest of Titania: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {G} for each Elf on the battlefield.'
- oracle_text advisory -- Immaculate Magistrate: oracle_text diverges (similarity 0.16); scryfall='{T}: Put a +1/+1 counter on target creature for each Elf you control.'
- oracle_text advisory -- Joraga Warcaller: oracle_text diverges (similarity 0.31); scryfall='Multikicker {1}{G} (You may pay an additional {1}{G} any number of times as you cast this spell.)
This creatu
- oracle_text advisory -- Allosaurus Shepherd: oracle_text diverges (similarity 0.22); scryfall="This spell can't be countered.
Green spells you control can't be countered.
{4}{G}{G}: Until end of turn, ea
- oracle_text advisory -- Taunting Elf: oracle_text diverges (similarity 0.13); scryfall='All creatures able to block this creature do so.'
- oracle_text advisory -- Elvish Clancaller: oracle_text diverges (similarity 0.33); scryfall='Other Elves you control get +1/+1.
{4}{G}{G}, {T}: Search your library for a card named Elvish Clancaller, pu
- oracle_text advisory -- Imperious Perfect: oracle_text diverges (similarity 0.07); scryfall='Other Elves you control get +1/+1.
{G}, {T}: Create a 1/1 green Elf Warrior creature token.'
- oracle_text advisory -- Dwynen, Gilt-Leaf Daen: oracle_text diverges (similarity 0.26); scryfall='Reach (This creature can block creatures with flying.)
Other Elf creatures you control get +1/+1.
Whenever D
- oracle_text advisory -- Pelt Collector: oracle_text diverges (similarity 0.21); scryfall="Whenever another creature you control enters or dies, if that creature's power is greater than this creature's
- oracle_text advisory -- Galadhrim Brigade: oracle_text diverges (similarity 0.32); scryfall='Squad {1}{G} (As an additional cost to cast this spell, you may pay {1}{G} any number of times. When this crea
- oracle_text advisory -- Leaf-Crowned Visionary: oracle_text diverges (similarity 0.22); scryfall='Other Elves you control get +1/+1.
Whenever you cast an Elf spell, you may pay {G}. If you do, draw a card.'
- oracle_text advisory -- Marwyn, the Nurturer: oracle_text diverges (similarity 0.31); scryfall="Whenever another Elf you control enters, put a +1/+1 counter on Marwyn.
{T}: Add an amount of {G} equal to Ma
- oracle_text advisory -- Arbor Elf: oracle_text diverges (similarity 0.03); scryfall='{T}: Untap target Forest.'
- oracle_text advisory -- Wirewood Lodge: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{G}, {T}: Untap target Elf.'
- oracle_text advisory -- Worldly Tutor: oracle_text diverges (similarity 0.41); scryfall='Search your library for a creature card, reveal it, then shuffle and put the card on top.'
- oracle_text advisory -- Mirri's Guile: oracle_text diverges (similarity 0.44); scryfall='At the beginning of your upkeep, you may look at the top three cards of your library, then put them back in an
- oracle_text advisory -- Call of the Wild: oracle_text diverges (similarity 0.52); scryfall="{2}{G}{G}: Reveal the top card of your library. If it's a creature card, put it onto the battlefield. Otherwis
- oracle_text advisory -- Hornet Queen: oracle_text diverges (similarity 0.41); scryfall='Flying, deathtouch
When this creature enters, create four 1/1 green Insect creature tokens with flying and de
- oracle_text advisory -- Terastodon: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, you may destroy up to three target noncreature permanents. For each permanent put i
- oracle_text advisory -- Elderscale Wurm: oracle_text diverges (similarity 0.53); scryfall='Trample
When this creature enters, if your life total is less than 7, your life total becomes 7.
As long as 
- oracle_text advisory -- Craterhoof Behemoth: oracle_text diverges (similarity 0.44); scryfall='Haste
When this creature enters, creatures you control gain trample and get +X/+X until end of turn, where X 
- oracle_text advisory -- Worldspine Wurm: oracle_text diverges (similarity 0.39); scryfall="Trample
When this creature dies, create three 5/5 green Wurm creature tokens with trample.
When Worldspine W
- oracle_text advisory -- Vaultborn Tyrant: oracle_text diverges (similarity 0.47); scryfall="Trample
Whenever this creature or another creature you control with power 4 or greater enters, you gain 3 lif
- oracle_text advisory -- Natural Order: oracle_text diverges (similarity 0.38); scryfall='As an additional cost to cast this spell, sacrifice a green creature.
Search your library for a green creatur
- oracle_text advisory -- Turntimber Symbiosis: oracle_text diverges (similarity 0.45); scryfall='Look at the top seven cards of your library. You may put a creature card from among them onto the battlefield.
- oracle_text advisory -- Boros Reckoner: oracle_text diverges (similarity 0.12); scryfall='Whenever this creature is dealt damage, it deals that much damage to any target.
{R/W}: This creature gains f
- oracle_text advisory -- Burning-Fist Minotaur: oracle_text diverges (similarity 0.12); scryfall='First strike
{1}{R}, Discard a card: This creature gets +2/+0 until end of turn.'
- oracle_text advisory -- Deathbellow Raider: oracle_text diverges (similarity 0.16); scryfall='This creature attacks each combat if able.
{2}{B}: Regenerate this creature.'
- oracle_text advisory -- Fanatic of Mogis: oracle_text diverges (similarity 0.39); scryfall='When this creature enters, it deals damage to each opponent equal to your devotion to red. (Each {R} in the ma
- oracle_text advisory -- Gnarled Scarhide: oracle_text diverges (similarity 0.34); scryfall="Bestow {3}{B} (If you cast this card for its bestow cost, it's an Aura spell with enchant creature. It becomes
- oracle_text advisory -- Kragma Warcaller: oracle_text diverges (similarity 0.33); scryfall='Minotaur creatures you control have haste.
Whenever a Minotaur you control attacks, it gets +2/+0 until end o
- oracle_text advisory -- Neheb, the Worthy: oracle_text diverges (similarity 0.25); scryfall='First strike
Other Minotaurs you control have first strike.
As long as you have one or fewer cards in hand, 
- oracle_text advisory -- Rageblood Shaman: oracle_text diverges (similarity 0.35); scryfall='Trample
Other Minotaur creatures you control get +1/+1 and have trample.'
- oracle_text advisory -- Ragemonger: oracle_text diverges (similarity 0.45); scryfall='Minotaur spells you cast cost {B}{R} less to cast. This effect reduces only the amount of colored mana you pay
- oracle_text advisory -- Rakdos Carnarium: oracle_text diverges (similarity 0.36); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {B}{
- oracle_text advisory -- Dimir Aqueduct: oracle_text diverges (similarity 0.20); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {U}{
- oracle_text advisory -- Treasure Cruise: oracle_text diverges (similarity 0.15); scryfall='Delve (Each card you exile from your graveyard while casting this spell pays for {1}.)
Draw three cards.'
- oracle_text advisory -- Dig Through Time: oracle_text diverges (similarity 0.23); scryfall='Delve (Each card you exile from your graveyard while casting this spell pays for {1}.)
Look at the top seven 
- oracle_text advisory -- Sethron, Hurloon General: oracle_text diverges (similarity 0.34); scryfall='Whenever Sethron or another nontoken Minotaur you control enters, create a 2/3 red Minotaur creature token.
{
- oracle_text advisory -- Slaughter-Priest of Mogis: oracle_text diverges (similarity 0.21); scryfall='Whenever you sacrifice a permanent, this creature gets +2/+0 until end of turn.
{2}, Sacrifice another creatu
- oracle_text advisory -- Atsushi, the Blazing Sky: oracle_text diverges (similarity 0.43); scryfall='Flying, trample
When Atsushi dies, choose one —
• Exile the top two cards of your library. Until the end of 
- oracle_text advisory -- Inferno of the Star Mounts: oracle_text diverges (similarity 0.35); scryfall="This spell can't be countered.
Flying, haste
{R}: Inferno of the Star Mounts gets +1/+0 until end of turn. W
- oracle_text advisory -- Dragon Tempest: oracle_text diverges (similarity 0.34); scryfall='Whenever a creature you control with flying enters, it gains haste until end of turn.
Whenever a Dragon you c
- oracle_text advisory -- Urza's Incubator: oracle_text diverges (similarity 0.15); scryfall='As this artifact enters, choose a creature type.
Creature spells of the chosen type cost {2} less to cast.'
- oracle_text advisory -- Mind Stone: oracle_text diverges (similarity 0.25); scryfall='{T}: Add {C}.
{1}, {T}, Sacrifice this artifact: Draw a card.'
- oracle_text advisory -- Fire Diamond: oracle_text diverges (similarity 0.11); scryfall='This artifact enters tapped.
{T}: Add {R}.'
- oracle_text advisory -- Dragonspeaker Shaman: oracle_text diverges (similarity 0.15); scryfall='Dragon spells you cast cost {2} less to cast.'
- oracle_text advisory -- Glorybringer: oracle_text diverges (similarity 0.46); scryfall="Flying, haste
You may exert this creature as it attacks. When you do, it deals 4 damage to target non-Dragon 
- oracle_text advisory -- Haven of the Spirit Dragon: oracle_text diverges (similarity 0.32); scryfall='{T}: Add {C}.
{T}: Add one mana of any color. Spend this mana only to cast a Dragon creature spell.
{2}, {T}
- oracle_text advisory -- Nest Invader: oracle_text diverges (similarity 0.27); scryfall='When this creature enters, create a 0/1 colorless Eldrazi Spawn creature token. It has "Sacrifice this token: 
- oracle_text advisory -- Young Pyromancer: oracle_text diverges (similarity 0.28); scryfall='Whenever you cast an instant or sorcery spell, create a 1/1 red Elemental creature token.'
- oracle_text advisory -- Undercellar Myconid: oracle_text diverges (similarity 0.39); scryfall='Whenever this creature enters or dies, create a 1/1 green Saproling creature token.
{T}: Add one mana of any 
- oracle_text advisory -- Frontline Heroism: oracle_text diverges (similarity 0.39); scryfall='When this enchantment enters, create a 1/1 red Soldier creature token with haste.
Whenever you cast a spell t
- oracle_text advisory -- Adarkar Wastes: oracle_text diverges (similarity 0.29); scryfall='{T}: Add {C}.
{T}: Add {W} or {U}. This land deals 1 damage to you.'
- oracle_text advisory -- Caves of Koilos: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.
{T}: Add {W} or {B}. This land deals 1 damage to you.'
- oracle_text advisory -- Yavimaya Coast: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.
{T}: Add {G} or {U}. This land deals 1 damage to you.'
- oracle_text advisory -- Llanowar Wastes: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.
{T}: Add {B} or {G}. This land deals 1 damage to you.'
- oracle_text advisory -- Conservatory: oracle_text diverges (similarity 0.64); scryfall='This land enters tapped.
{T}: Add {G} or {W}.
{4}, {T}: Investigate. (Create a Clue token. It\'s an artifact
- oracle_text advisory -- Shivan Gorge: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{2}{R}, {T}: Shivan Gorge deals 1 damage to each opponent.'
- oracle_text advisory -- Mariposa Military Base: oracle_text diverges (similarity 0.26); scryfall='You may have this land enter tapped. If you do, you get two rad counters.
{T}: Add {C}.
{5}, {T}: Draw a car
- oracle_text advisory -- Eldrazi Displacer: oracle_text diverges (similarity 0.47); scryfall="Devoid (This card has no color.)
{2}{C}: Exile another target creature, then return it to the battlefield tap
- oracle_text advisory -- Emiel the Blessed: oracle_text diverges (similarity 0.48); scryfall="{3}: Exile another target creature you control, then return it to the battlefield under its owner's control.

- oracle_text advisory -- Cloud of Faeries: oracle_text diverges (similarity 0.25); scryfall='Flying
When this creature enters, untap up to two lands.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Peregrine Drake: oracle_text diverges (similarity 0.22); scryfall='Flying
When this creature enters, untap up to five lands.'
- oracle_text advisory -- Wild Growth: oracle_text diverges (similarity 0.50); scryfall='Enchant land
Whenever enchanted land is tapped for mana, its controller adds an additional {G}.'
- oracle_text advisory -- Cryptolith Rite: oracle_text diverges (similarity 0.05); scryfall='Creatures you control have "{T}: Add one mana of any color."'
- oracle_text advisory -- Overgrowth: oracle_text diverges (similarity 0.61); scryfall='Enchant land
Whenever enchanted land is tapped for mana, its controller adds an additional {G}{G}.'
- oracle_text advisory -- Fertile Ground: oracle_text diverges (similarity 0.49); scryfall='Enchant land
Whenever enchanted land is tapped for mana, its controller adds an additional one mana of any co
- oracle_text advisory -- Trace of Abundance: oracle_text diverges (similarity 0.34); scryfall="Enchant land
Enchanted land has shroud. (It can't be the target of spells or abilities.)
Whenever enchanted 
- oracle_text advisory -- Training Grounds: oracle_text diverges (similarity 0.49); scryfall="Activated abilities of creatures you control cost {2} less to activate. This effect can't reduce the mana in t
- oracle_text advisory -- Eladamri's Call: oracle_text diverges (similarity 0.61); scryfall='Search your library for a creature card, reveal that card, put it into your hand, then shuffle.'
- oracle_text advisory -- Stroke of Genius: oracle_text diverges (similarity 0.04); scryfall='Target player draws X cards.'
- oracle_text advisory -- Vexing Shusher: oracle_text diverges (similarity 0.05); scryfall="This spell can't be countered.
{R/G}: Target spell can't be countered."
- oracle_text advisory -- Essence Depleter: oracle_text diverges (similarity 0.13); scryfall='Devoid (This card has no color.)
{1}{C}: Target opponent loses 1 life and you gain 1 life. ({C} represents co
- oracle_text advisory -- Dimensional Infiltrator: oracle_text diverges (similarity 0.14); scryfall="Devoid (This card has no color.)
Flash
Flying
{1}{C}: Target opponent exiles the top card of their library.
- oracle_text advisory -- Living Wish: oracle_text diverges (similarity 0.08); scryfall='You may reveal a creature or land card you own from outside the game and put it into your hand. Exile Living W
- oracle_text advisory -- Aether Hub: oracle_text diverges (similarity 0.08); scryfall='When this land enters, you get {E} (an energy counter).
{T}: Add {C}.
{T}, Pay {E}: Add one mana of any colo
- oracle_text advisory -- Maelstrom Wanderer: oracle_text diverges (similarity 0.34); scryfall='Creatures you control have haste.
Cascade, cascade (When you cast this spell, exile cards from the top of you
- oracle_text advisory -- Annoyed Altisaur: oracle_text diverges (similarity 0.50); scryfall='Reach, trample
Cascade (When you cast this spell, exile cards from the top of your library until you exile a 
- oracle_text advisory -- Sakashima's Protege: oracle_text diverges (similarity 0.28); scryfall='Flash
Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland c
- oracle_text advisory -- Boarding Party: oracle_text diverges (similarity 0.62); scryfall='Haste
Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland c
- oracle_text advisory -- Breaching Dragonstorm: oracle_text diverges (similarity 0.26); scryfall="When this enchantment enters, exile cards from the top of your library until you exile a nonland card. You may
- oracle_text advisory -- Call Forth the Tempest: oracle_text diverges (similarity 0.40); scryfall="Cascade, cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland
- oracle_text advisory -- Creative Technique: oracle_text diverges (similarity 0.33); scryfall='Demonstrate (When you cast this spell, you may copy it. If you do, choose an opponent to also copy it.)
Shuff
- oracle_text advisory -- Dwarven Ruins: oracle_text diverges (similarity 0.09); scryfall='This land enters tapped.
{T}: Add {R}.
{T}, Sacrifice this land: Add {R}{R}.'
- oracle_text advisory -- Svyelunite Temple: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {U}.
{T}, Sacrifice this land: Add {U}{U}.'
- oracle_text advisory -- Hickory Woodlot: oracle_text diverges (similarity 0.24); scryfall='This land enters tapped with two depletion counters on it.
{T}, Remove a depletion counter from this land: Ad
- oracle_text advisory -- Melira, Sylvok Outcast: oracle_text diverges (similarity 0.34); scryfall="You can't get poison counters.
Creatures you control can't have -1/-1 counters put on them.
Creatures your o
- oracle_text advisory -- Vizier of Remedies: oracle_text diverges (similarity 0.55); scryfall='If one or more -1/-1 counters would be put on a creature you control, that many -1/-1 counters minus one are p
- oracle_text advisory -- Kitchen Finks: oracle_text diverges (similarity 0.44); scryfall="When this creature enters, you gain 2 life.
Persist (When this creature dies, if it had no -1/-1 counters on 
- oracle_text advisory -- Murderous Redcap: oracle_text diverges (similarity 0.51); scryfall="When this creature enters, it deals damage equal to its power to any target.
Persist (When this creature dies
- oracle_text advisory -- Carrion Feeder: oracle_text diverges (similarity 0.28); scryfall="This creature can't block.
Sacrifice a creature: Put a +1/+1 counter on this creature."
- oracle_text advisory -- Bloodthrone Vampire: oracle_text diverges (similarity 0.26); scryfall='Sacrifice a creature: This creature gets +2/+2 until end of turn.'
- oracle_text advisory -- Recruiter of the Guard: oracle_text diverges (similarity 0.35); scryfall='When this creature enters, you may search your library for a creature card with toughness 2 or less, reveal it
- oracle_text advisory -- Ranger of Eos: oracle_text diverges (similarity 0.33); scryfall='When this creature enters, you may search your library for up to two creature cards with mana value 1 or less,
- oracle_text advisory -- Severance Priest: oracle_text diverges (similarity 0.40); scryfall="Deathtouch
When this creature enters, target opponent reveals their hand. You may choose a nonland card from 
- oracle_text advisory -- Birthing Pod: oracle_text diverges (similarity 0.25); scryfall="({G/P} can be paid with either {G} or 2 life.)
{1}{G/P}, {T}, Sacrifice a creature: Search your library for a
- oracle_text advisory -- Chord of Calling: oracle_text diverges (similarity 0.25); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1} 
- oracle_text advisory -- Reveillark: oracle_text diverges (similarity 0.22); scryfall="Flying
When this creature leaves the battlefield, return up to two target creature cards with power 2 or less
- oracle_text advisory -- Felidar Guardian: oracle_text diverges (similarity 0.18); scryfall="When this creature enters, you may exile another target permanent you control, then return that card to the ba
- oracle_text advisory -- Voice of Resurgence: oracle_text diverges (similarity 0.32); scryfall='Whenever an opponent casts a spell during your turn and when this creature dies, create a green and white Elem
- oracle_text advisory -- Scavenging Ooze: oracle_text diverges (similarity 0.23); scryfall='{G}: Exile target card from a graveyard. If it was a creature card, put a +1/+1 counter on this creature and y
- oracle_text advisory -- Ravenous Chupacabra: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, destroy target creature an opponent controls.'
- oracle_text advisory -- Reclamation Sage: oracle_text diverges (similarity 0.16); scryfall='When this creature enters, you may destroy target artifact or enchantment.'
- oracle_text advisory -- Celes, Rune Knight: oracle_text diverges (similarity 0.25); scryfall='When Celes enters, discard any number of cards, then draw that many cards plus one.
Whenever one or more othe
- oracle_text advisory -- Drifting Meadow: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.
{T}: Add {W}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Polluted Mire: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.
{T}: Add {B}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Smoldering Crater: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.
{T}: Add {R}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Blasted Landscape: oracle_text diverges (similarity 0.30); scryfall='{T}: Add {C}.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Fetid Pools: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {U} or {B}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Irrigated Farmland: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {W} or {U}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Canyon Slough: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {B} or {R}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Sheltered Thicket: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {R} or {G}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Scattered Groves: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {G} or {W}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Glittering Massif: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {R} or {W}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Festering Thicket: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {B} or {G}.)
This land enters tapped.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Capital City: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{1}, {T}: Add one mana of any color.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Forsake the Worldly: oracle_text diverges (similarity 0.22); scryfall='Exile target artifact or enchantment.
Cycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Fluctuator: oracle_text diverges (similarity 0.17); scryfall='Cycling abilities you activate cost {2} less to activate.'
- oracle_text advisory -- Drannith Stinger: oracle_text diverges (similarity 0.26); scryfall='Whenever you cycle another card, this creature deals 1 damage to each opponent.
Cycling {1} ({1}, Discard thi
- oracle_text advisory -- Hollow One: oracle_text diverges (similarity 0.20); scryfall="This spell costs {2} less to cast for each card you've cycled or discarded this turn.
Cycling {2} ({2}, Disca
- oracle_text advisory -- Unearth: oracle_text diverges (similarity 0.24); scryfall='Return target creature card with mana value 3 or less from your graveyard to the battlefield.
Cycling {2} ({2
- oracle_text advisory -- Scrying Sheets: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{1}{S}, {T}: Look at the top card of your library. If that card is snow, you may reveal it and 
- oracle_text advisory -- Skred: oracle_text diverges (similarity 0.23); scryfall='Skred deals damage to target creature equal to the number of snow permanents you control.'
- oracle_text advisory -- Coldsteel Heart: oracle_text diverges (similarity 0.11); scryfall='This artifact enters tapped.
As this artifact enters, choose a color.
{T}: Add one mana of the chosen color.
- oracle_text advisory -- Abominable Treefolk: oracle_text diverges (similarity 0.35); scryfall="Trample
Abominable Treefolk's power and toughness are each equal to the number of snow permanents you control
- oracle_text advisory -- Arcum's Astrolabe: oracle_text diverges (similarity 0.25); scryfall='({S} can be paid with one mana from a snow source.)
When this artifact enters, draw a card.
{1}, {T}: Add on
- oracle_text advisory -- Frost Augur: oracle_text diverges (similarity 0.39); scryfall="{S}, {T}: Look at the top card of your library. If it's a snow card, you may reveal it and put it into your ha
- oracle_text advisory -- Ice-Fang Coatl: oracle_text diverges (similarity 0.21); scryfall='Flash
Flying
When this creature enters, draw a card.
This creature has deathtouch as long as you control at
- oracle_text advisory -- Jorn, God of Winter: oracle_text diverges (similarity 0.10); scryfall='Whenever Jorn attacks, untap each snow permanent you control.'
- oracle_text advisory -- Kaldring, the Rimestaff: oracle_text diverges (similarity 0.17); scryfall='{T}: You may play target snow permanent card from your graveyard this turn. If you do, it enters tapped.'
- oracle_text advisory -- Marit Lage's Slumber: oracle_text diverges (similarity 0.35); scryfall="Whenever Marit Lage's Slumber or another snow permanent you control enters, scry 1.
At the beginning of your 
- oracle_text advisory -- Rimefeather Owl: oracle_text diverges (similarity 0.26); scryfall="Flying
Rimefeather Owl's power and toughness are each equal to the number of snow permanents on the battlefie
- oracle_text advisory -- Rimescale Dragon: oracle_text diverges (similarity 0.29); scryfall="Flying
{2}{S}: Tap target creature and put an ice counter on it. ({S} can be paid with one mana from a snow s
- oracle_text advisory -- Soul's Attendant: oracle_text diverges (similarity 0.12); scryfall='Whenever another creature enters, you may gain 1 life.'
- oracle_text advisory -- Auriok Champion: oracle_text diverges (similarity 0.11); scryfall='Protection from black and from red
Whenever another creature enters, you may gain 1 life.'
- oracle_text advisory -- Ocelot Pride: oracle_text diverges (similarity 0.12); scryfall="First strike, lifelink
Ascend (If you control ten or more permanents, you get the city's blessing for the res
- oracle_text advisory -- Serra Ascendant: oracle_text diverges (similarity 0.21); scryfall='Lifelink (Damage dealt by this creature also causes you to gain that much life.)
As long as you have 30 or mo
- oracle_text advisory -- Divinity of Pride: oracle_text diverges (similarity 0.11); scryfall='Flying, lifelink
This creature gets +4/+4 as long as you have 25 or more life.'
- oracle_text advisory -- Vampire Nighthawk: oracle_text diverges (similarity 0.42); scryfall='Flying
Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)
Lifelink (Damage 
- oracle_text advisory -- Phyrexian Obliterator: oracle_text diverges (similarity 0.19); scryfall="Trample
Whenever a source deals damage to this creature, that source's controller sacrifices that many perman
- oracle_text advisory -- Phyrexian Arena: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, you draw a card and lose 1 life.'
- oracle_text advisory -- Tourach, Dread Cantor: oracle_text diverges (similarity 0.27); scryfall='Kicker {B}{B} (You may pay an additional {B}{B} as you cast this spell.)
Protection from white
Whenever an o
- oracle_text advisory -- Thoughtseize: oracle_text diverges (similarity 0.16); scryfall='Target player reveals their hand. You choose a nonland card from it. That player discards that card. You lose 
- oracle_text advisory -- Hymn to Tourach: oracle_text diverges (similarity 0.11); scryfall='Target player discards two cards at random.'
- oracle_text advisory -- Ajani's Pridemate: oracle_text diverges (similarity 0.09); scryfall='Whenever you gain life, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Voice of the Blessed: oracle_text diverges (similarity 0.26); scryfall='Whenever you gain life, put a +1/+1 counter on this creature.
As long as this creature has four or more +1/+1
- oracle_text advisory -- Daxos, Blessed by the Sun: oracle_text diverges (similarity 0.18); scryfall="Daxos's toughness is equal to your devotion to white. (Each {W} in the mana costs of permanents you control co
- oracle_text advisory -- Archangel of Thune: oracle_text diverges (similarity 0.24); scryfall='Flying
Lifelink (Damage dealt by this creature also causes you to gain that much life.)
Whenever you gain li
- oracle_text advisory -- Heliod, Sun-Crowned: oracle_text diverges (similarity 0.13); scryfall="Indestructible
As long as your devotion to white is less than five, Heliod isn't a creature.
Whenever you ga
- oracle_text advisory -- Ranger-Captain of Eos: oracle_text diverges (similarity 0.12); scryfall="When this creature enters, you may search your library for a creature card with mana value 1 or less, reveal i
- oracle_text advisory -- Ajani, Strength of the Pride: oracle_text diverges (similarity 0.27); scryfall='+1: You gain life equal to the number of creatures you control plus the number of planeswalkers you control.

- oracle_text advisory -- Apex Altisaur: oracle_text diverges (similarity 0.17); scryfall="When this creature enters, it fights up to one target creature you don't control.
Enrage — Whenever this crea
- oracle_text advisory -- World War Hulk: oracle_text diverges (similarity 0.17); scryfall='(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)
I — The next red or 
- oracle_text advisory -- Ghalta, Stampede Tyrant: oracle_text diverges (similarity 0.17); scryfall='Trample
When Ghalta enters, put any number of creature cards from your hand onto the battlefield.'
- oracle_text advisory -- Lyra Dawnbringer: oracle_text diverges (similarity 0.11); scryfall='Flying
First strike (This creature deals combat damage before creatures without first strike.)
Lifelink (Dam
- oracle_text advisory -- Youthful Valkyrie: oracle_text diverges (similarity 0.08); scryfall='Flying
Whenever another Angel you control enters, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Bishop of Wings: oracle_text diverges (similarity 0.10); scryfall='Whenever an Angel you control enters, you gain 4 life.
Whenever an Angel you control dies, create a 1/1 white
- oracle_text advisory -- Righteous Valkyrie: oracle_text diverges (similarity 0.15); scryfall="Flying
Whenever another Angel or Cleric you control enters, you gain life equal to that creature's toughness.
- oracle_text advisory -- Seraph Sanctuary: oracle_text diverges (similarity 0.12); scryfall='When this land enters, you gain 1 life.
Whenever an Angel you control enters, you gain 1 life.
{T}: Add {C}.
- oracle_text advisory -- Resplendent Angel: oracle_text diverges (similarity 0.11); scryfall='Flying
At the beginning of each end step, if you gained 5 or more life this turn, create a 4/4 white Angel cr
- oracle_text advisory -- Legion Angel: oracle_text diverges (similarity 0.07); scryfall='Flying
When this creature enters, you may reveal a card you own named Legion Angel from outside the game and 
- oracle_text advisory -- Serra the Benevolent: oracle_text diverges (similarity 0.16); scryfall='+2: Creatures you control with flying get +1/+1 until end of turn.
−3: Create a 4/4 white Angel creature toke
- oracle_text advisory -- Giada, Font of Hope: oracle_text diverges (similarity 0.11); scryfall='Flying, vigilance
Each other Angel you control enters with an additional +1/+1 counter on it for each Angel y
- oracle_text advisory -- Saproling Burst: oracle_text diverges (similarity 0.13); scryfall='Fading 7 (This enchantment enters with seven fade counters on it. At the beginning of your upkeep, remove a fa
- oracle_text advisory -- Shroofus Sproutsire: oracle_text diverges (similarity 0.06); scryfall='Trample
Whenever a Saproling you control deals combat damage to a player, create that many 1/1 green Saprolin
- oracle_text advisory -- Slimefoot, the Stowaway: oracle_text diverges (similarity 0.05); scryfall='Whenever a Saproling you control dies, Slimefoot deals 1 damage to each opponent and you gain 1 life.
{4}: Cr
- oracle_text advisory -- Vitaspore Thallid: oracle_text diverges (similarity 0.11); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Deathspore Thallid: oracle_text diverges (similarity 0.10); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Sporecrown Thallid: oracle_text diverges (similarity 0.22); scryfall="Each other creature you control that's a Fungus or Saproling gets +1/+1."
- oracle_text advisory -- Tukatongue Thallid: oracle_text diverges (similarity 0.13); scryfall='When this creature dies, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- Yavimaya Sapherd: oracle_text diverges (similarity 0.06); scryfall='When this creature enters, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- Deathbloom Thallid: oracle_text diverges (similarity 0.05); scryfall='When this creature dies, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- The Mycotyrant: oracle_text diverges (similarity 0.18); scryfall='Trample
The Mycotyrant\'s power and toughness are each equal to the number of creatures you control that are 
- oracle_text advisory -- Simic Growth Chamber: oracle_text diverges (similarity 0.21); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {G}{
- oracle_text advisory -- Psychotrope Thallid: oracle_text diverges (similarity 0.22); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Concordant Crossroads: oracle_text diverges (similarity 0.01); scryfall='All creatures have haste.'
- oracle_text advisory -- Brightcap Badger: oracle_text diverges (similarity 0.12); scryfall='Each Fungus and Saproling you control has "{T}: Add {G}."
At the beginning of your end step, create a 1/1 gre
- oracle_text advisory -- Fungus Frolic: oracle_text diverges (similarity 0.10); scryfall='Create two 1/1 green Saproling creature tokens. (Then exile this card. You may cast the creature later from ex
- oracle_text advisory -- Spore Swarm: oracle_text diverges (similarity 0.06); scryfall='Create three 1/1 green Saproling creature tokens.'
- oracle_text advisory -- Saproling Migration: oracle_text diverges (similarity 0.13); scryfall='Kicker {4} (You may pay an additional {4} as you cast this spell.)
Create two 1/1 green Saproling creature to
- oracle_text advisory -- Doubling Season: oracle_text diverges (similarity 0.28); scryfall='If an effect would create one or more tokens under your control, it creates twice that many of those tokens in
- oracle_text advisory -- Parallel Lives: oracle_text diverges (similarity 0.13); scryfall='If an effect would create one or more tokens under your control, it creates twice that many of those tokens in
- oracle_text advisory -- Primal Vigor: oracle_text diverges (similarity 0.15); scryfall='If one or more tokens would be created, twice that many of those tokens are created instead.
If one or more +
- oracle_text advisory -- Beastmaster Ascension: oracle_text diverges (similarity 0.17); scryfall='Whenever a creature you control attacks, you may put a quest counter on this enchantment.
As long as this enc
- oracle_text advisory -- Thallid: oracle_text diverges (similarity 0.17); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Thallid Shell-Dweller: oracle_text diverges (similarity 0.13); scryfall='Defender
At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters 
- oracle_text advisory -- Sporesower Thallid: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, put a spore counter on each Fungus you control.
Remove three spore counters 
- oracle_text advisory -- Utopia Mycon: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, put a spore counter on this creature.
Remove three spore counters from this 
- oracle_text advisory -- Mycoloth: oracle_text diverges (similarity 0.14); scryfall='Devour 2 (As this creature enters, you may sacrifice any number of creatures. It enters with twice that many +
- oracle_text advisory -- Lightstall Inquisitor: oracle_text diverges (similarity 0.17); scryfall='Vigilance
When this creature enters, each opponent exiles a card from their hand and may play that card for a
- oracle_text advisory -- Lyra, Archangel of Dawn: oracle_text diverges (similarity 0.06); scryfall='Flying
Whenever you gain life, put a +1/+1 counter on each Angel you control.'
- oracle_text advisory -- Sunrise Sovereign: oracle_text diverges (similarity 0.10); scryfall='Other Giant creatures you control get +2/+2 and have trample.'
- oracle_text advisory -- Stinkdrinker Daredevil: oracle_text diverges (similarity 0.11); scryfall='Giant spells you cast cost {2} less to cast.'
- oracle_text advisory -- Giant Harbinger: oracle_text diverges (similarity 0.14); scryfall='When this creature enters, you may search your library for a Giant card, reveal it, then shuffle and put that 
- oracle_text advisory -- Risen Reef: oracle_text diverges (similarity 0.15); scryfall="Whenever this creature or another Elemental you control enters, look at the top card of your library. If it's 
- oracle_text advisory -- Flamekin Harbinger: oracle_text diverges (similarity 0.15); scryfall='When this creature enters, you may search your library for an Elemental card, reveal it, then shuffle and put 
- oracle_text advisory -- Foundation Breaker: oracle_text diverges (similarity 0.17); scryfall="When this creature enters, you may destroy target artifact or enchantment.
Evoke {1}{G} (You may cast this sp
- oracle_text advisory -- Fulminator Mage: oracle_text diverges (similarity 0.07); scryfall='Sacrifice this creature: Destroy target nonbasic land.'
- oracle_text advisory -- Pyroclasm: oracle_text diverges (similarity 0.05); scryfall='Pyroclasm deals 2 damage to each creature.'
- oracle_text advisory -- Hamletback Goliath: oracle_text diverges (similarity 0.09); scryfall="Whenever another creature enters, you may put X +1/+1 counters on this creature, where X is that creature's po
- oracle_text advisory -- Borderland Behemoth: oracle_text diverges (similarity 0.06); scryfall='Trample
This creature gets +4/+4 for each other Giant you control.'
- oracle_text advisory -- Inferno Titan: oracle_text diverges (similarity 0.13); scryfall='{R}: This creature gets +1/+0 until end of turn.
Whenever this creature enters or attacks, it deals 3 damage 
- oracle_text advisory -- Surtland Flinger: oracle_text diverges (similarity 0.18); scryfall="Whenever this creature attacks, you may sacrifice another creature. When you do, this creature deals damage eq
- oracle_text advisory -- Tectonic Giant: oracle_text diverges (similarity 0.16); scryfall='Whenever this creature attacks or becomes the target of a spell an opponent controls, choose one —
• This cre
- oracle_text advisory -- Metallic Mimic: oracle_text diverges (similarity 0.17); scryfall='As this creature enters, choose a creature type.
This creature is the chosen type in addition to its other ty
- oracle_text advisory -- Smokebraider: oracle_text diverges (similarity 0.12); scryfall='{T}: Add two mana in any combination of colors. Spend this mana only to cast Elemental spells or activate abil
- oracle_text advisory -- Incandescent Soulstoke: oracle_text diverges (similarity 0.10); scryfall='Other Elemental creatures you control get +1/+1.
{1}{R}, {T}: You may put an Elemental creature card from you
- oracle_text advisory -- Fury: oracle_text diverges (similarity 0.13); scryfall='Double strike
When this creature enters, it deals 4 damage divided as you choose among any number of target c
- oracle_text advisory -- Adaptive Automaton: oracle_text diverges (similarity 0.23); scryfall='As this creature enters, choose a creature type.
This creature is the chosen type in addition to its other ty
- oracle_text advisory -- Corsair Captain: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, create a Treasure token. (It\'s an artifact with "{T}, Sacrifice this token: Add on
- oracle_text advisory -- Dire Fleet Captain: oracle_text diverges (similarity 0.17); scryfall='Whenever this creature attacks, it gets +1/+1 until end of turn for each other attacking Pirate.'
- oracle_text advisory -- Goblin Tomb Raider: oracle_text diverges (similarity 0.09); scryfall='As long as you control an artifact, this creature gets +1/+0 and has haste.'
- oracle_text advisory -- Forerunner of the Coalition: oracle_text diverges (similarity 0.22); scryfall='When this creature enters, you may search your library for a Pirate card, reveal it, then shuffle and put that
- oracle_text advisory -- Staunch Crewmate: oracle_text diverges (similarity 0.33); scryfall='When this creature enters, look at the top four cards of your library. You may reveal an artifact or Pirate ca
- oracle_text advisory -- Malcolm, the Eyes: oracle_text diverges (similarity 0.26); scryfall='Flying, haste
Whenever you cast your second spell each turn, investigate. (Create a Clue token. It\'s an arti
- oracle_text advisory -- Siren Stormtamer: oracle_text diverges (similarity 0.16); scryfall='Flying
{U}, Sacrifice this creature: Counter target spell or ability that targets you or a creature you contr
- oracle_text advisory -- Daring Buccaneer: oracle_text diverges (similarity 0.09); scryfall='As an additional cost to cast this spell, reveal a Pirate card from your hand or pay {2}.'
- oracle_text advisory -- Kitesail Larcenist: oracle_text diverges (similarity 0.16); scryfall='Flying, ward {1}
When this creature enters, for each player, choose up to one other target artifact or creatu
- oracle_text advisory -- Spirebluff Canal: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {U} or {R}.'
- oracle_text advisory -- Blackcleave Cliffs: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {B} or {R}.'
- oracle_text advisory -- Battlefield Forge: oracle_text diverges (similarity 0.18); scryfall='{T}: Add {C}.
{T}: Add {R} or {W}. This land deals 1 damage to you.'
- oracle_text advisory -- Karplusan Forest: oracle_text diverges (similarity 0.43); scryfall='{T}: Add {C}.
{T}: Add {R} or {G}. This land deals 1 damage to you.'
- oracle_text advisory -- Tarnished Citadel: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{T}: Add one mana of any color. This land deals 3 damage to you.'
- oracle_text advisory -- Grand Coliseum: oracle_text diverges (similarity 0.53); scryfall='This land enters tapped.
{T}: Add {C}.
{T}: Add one mana of any color. This land deals 1 damage to you.'
- oracle_text advisory -- Ancient Tomb: oracle_text diverges (similarity 0.17); scryfall='{T}: Add {C}{C}. This land deals 2 damage to you.'
- oracle_text advisory -- Manabarbs: oracle_text diverges (similarity 0.12); scryfall='Whenever a player taps a land for mana, this enchantment deals 1 damage to that player.'
- oracle_text advisory -- Tamanoa: oracle_text diverges (similarity 0.13); scryfall='Whenever a noncreature source you control deals damage, you gain that much life.'
- oracle_text advisory -- Rhox Faithmender: oracle_text diverges (similarity 0.37); scryfall='Lifelink (Damage dealt by this creature also causes you to gain that much life.)
If you would gain life, you 
- oracle_text advisory -- Vito, Thorn of the Dusk Rose: oracle_text diverges (similarity 0.16); scryfall='Whenever you gain life, target opponent loses that much life.
{3}{B}{B}: Creatures you control gain lifelink 
- oracle_text advisory -- Sanguine Bond: oracle_text diverges (similarity 0.20); scryfall='Whenever you gain life, target opponent loses that much life.'
- oracle_text advisory -- Exquisite Blood: oracle_text diverges (similarity 0.06); scryfall='Whenever an opponent loses life, you gain that much life.'
- oracle_text advisory -- Geralf's Messenger: oracle_text diverges (similarity 0.31); scryfall="This creature enters tapped.
When this creature enters, target opponent loses 2 life.
Undying (When this cre
- oracle_text advisory -- Dina, Soul Steeper: oracle_text diverges (similarity 0.21); scryfall="Whenever you gain life, each opponent loses 1 life.
{1}, Sacrifice another creature: Dina gets +X/+0 until en
- oracle_text advisory -- Bilbo, Birthday Celebrant: oracle_text diverges (similarity 0.24); scryfall='If you would gain life, you gain that much life plus 1 instead.
{2}{W}{B}{G}, {T}, Exile Bilbo: Search your l
- oracle_text advisory -- Purity: oracle_text diverges (similarity 0.24); scryfall="Flying
If noncombat damage would be dealt to you, prevent that damage. You gain life equal to the damage prev
- oracle_text advisory -- Spellshock: oracle_text diverges (similarity 0.09); scryfall='Whenever a player casts a spell, this enchantment deals 2 damage to that player.'
- oracle_text advisory -- Pyrohemia: oracle_text diverges (similarity 0.11); scryfall='At the beginning of the end step, if no creatures are on the battlefield, sacrifice this enchantment.
{R}: Th
- oracle_text advisory -- Rolling Earthquake: oracle_text diverges (similarity 0.08); scryfall='Rolling Earthquake deals X damage to each creature without horsemanship and each player.'
- oracle_text advisory -- Beseech the Queen: oracle_text diverges (similarity 0.20); scryfall="({2/B} can be paid with any two mana or with {B}. This card's mana value is 6.)
Search your library for a car
- oracle_text advisory -- Green Sun's Zenith: oracle_text diverges (similarity 0.17); scryfall="Search your library for a green creature card with mana value X or less, put it onto the battlefield, then shu
- oracle_text advisory -- Dimir House Guard: oracle_text diverges (similarity 0.25); scryfall="Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)
Sacrifice a creatu
- oracle_text advisory -- Shriekmaw: oracle_text diverges (similarity 0.26); scryfall="Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)
When this creature
- oracle_text advisory -- Timeless Witness: oracle_text diverges (similarity 0.29); scryfall="When this creature enters, return target card from your graveyard to your hand.
Eternalize {5}{G}{G} ({5}{G}{
- oracle_text advisory -- Acidic Slime: oracle_text diverges (similarity 0.25); scryfall='Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)
When this creature enters
- oracle_text advisory -- Ageless Entity: oracle_text diverges (similarity 0.03); scryfall='Whenever you gain life, put that many +1/+1 counters on this creature.'
- oracle_text advisory -- Selesnya Sanctuary: oracle_text diverges (similarity 0.06); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {G}{
- oracle_text advisory -- Blossoming Sands: oracle_text diverges (similarity 0.06); scryfall='This land enters tapped.
When this land enters, you gain 1 life.
{T}: Add {G} or {W}.'
- oracle_text advisory -- Verdant Sun's Avatar: oracle_text diverges (similarity 0.05); scryfall="Whenever this creature or another creature you control enters, you gain life equal to that creature's toughnes
- oracle_text advisory -- Feed the Clan: oracle_text diverges (similarity 0.04); scryfall='You gain 5 life.
Ferocious — You gain 10 life instead if you control a creature with power 4 or greater.'
- oracle_text advisory -- Nourish: oracle_text diverges (similarity 0.03); scryfall='You gain 6 life.'
- oracle_text advisory -- Eternal Witness: oracle_text diverges (similarity 0.13); scryfall='When this creature enters, you may return target card from your graveyard to your hand.'
- oracle_text advisory -- Elvish Harbinger: oracle_text diverges (similarity 0.20); scryfall='When this creature enters, you may search your library for an Elf card, reveal it, then shuffle and put that c
- oracle_text advisory -- Ezuri, Renegade Leader: oracle_text diverges (similarity 0.16); scryfall='{G}: Regenerate another target Elf.
{2}{G}{G}{G}: Elf creatures you control get +3/+3 and gain trample until 
- oracle_text advisory -- Scholar of Athreos: oracle_text diverges (similarity 0.13); scryfall='{2}{B}: Each opponent loses 1 life. You gain life equal to the life lost this way.'
- oracle_text advisory -- Brindle Boar: oracle_text diverges (similarity 0.05); scryfall='Sacrifice this creature: You gain 4 life.'
- oracle_text advisory -- Weather the Storm: oracle_text diverges (similarity 0.14); scryfall='You gain 3 life.
Storm (When you cast this spell, copy it for each spell cast before it this turn.)'
- oracle_text advisory -- Utopia Sprawl: oracle_text diverges (similarity 0.21); scryfall='Enchant Forest
As this Aura enters, choose a color.
Whenever enchanted Forest is tapped for mana, its contro
- oracle_text advisory -- Crab Umbra: oracle_text diverges (similarity 0.16); scryfall='Enchant creature
{2}{U}: Untap enchanted creature.
Umbra armor (If enchanted creature would be destroyed, in
- oracle_text advisory -- Staff of Domination: oracle_text diverges (similarity 0.09); scryfall='{1}: Untap this artifact.
{2}, {T}: You gain 1 life.
{3}, {T}: Untap target creature.
{4}, {T}: Tap target 
- oracle_text advisory -- Galvanic Alchemist: oracle_text diverges (similarity 0.18); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Seedcradle Witch: oracle_text diverges (similarity 0.08); scryfall='{2}{G}{W}: Target creature gets +3/+3 until end of turn. Untap that creature.'
- oracle_text advisory -- Trufflesnout: oracle_text diverges (similarity 0.15); scryfall='When this creature enters, choose one —
• Put a +1/+1 counter on this creature.
• You gain 4 life.'
- oracle_text advisory -- Heroes' Reunion: oracle_text diverges (similarity 0.01); scryfall='Target player gains 7 life.'
- oracle_text advisory -- Rest for the Weary: oracle_text diverges (similarity 0.05); scryfall='Target player gains 4 life.
Landfall — If you had a land enter the battlefield under your control this turn, 
- oracle_text advisory -- Accomplished Alchemist: oracle_text diverges (similarity 0.03); scryfall='{T}: Add one mana of any color.
{T}: Add X mana of any one color, where X is the amount of life you gained th
- oracle_text advisory -- Blighted Steppe: oracle_text diverges (similarity 0.04); scryfall='{T}: Add {C}.
{3}{W}, {T}, Sacrifice this land: You gain 2 life for each creature you control.'
- oracle_text advisory -- Wellwisher: oracle_text diverges (similarity 0.02); scryfall='{T}: You gain 1 life for each Elf on the battlefield.'
- oracle_text advisory -- Nykthos Paragon: oracle_text diverges (similarity 0.03); scryfall='Whenever you gain life, you may put that many +1/+1 counters on each creature you control. Do this only once e
- oracle_text advisory -- Blossoming Bogbeast: oracle_text diverges (similarity 0.05); scryfall='Whenever this creature attacks, you gain 2 life. Then creatures you control gain trample and get +X/+X until e
- oracle_text advisory -- Genesis Wave: oracle_text diverges (similarity 0.06); scryfall="Reveal the top X cards of your library. You may put any number of permanent cards with mana value X or less fr
- oracle_text advisory -- Champion of the Parish: oracle_text diverges (similarity 0.11); scryfall='Whenever another Human you control enters, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Field Marshal: oracle_text diverges (similarity 0.12); scryfall='Other Soldier creatures get +1/+1 and have first strike. (They deal combat damage before creatures without fir
- oracle_text advisory -- Thalia, Guardian of Thraben: oracle_text diverges (similarity 0.06); scryfall='First strike
Noncreature spells cost {1} more to cast.'
- oracle_text advisory -- Thalia's Lieutenant: oracle_text diverges (similarity 0.12); scryfall='When this creature enters, put a +1/+1 counter on each other Human you control.
Whenever another Human you co
- oracle_text advisory -- Rick, Steadfast Leader: oracle_text diverges (similarity 0.16); scryfall="As Greymond, Avacyn's Stalwart enters, choose two abilities from among first strike, vigilance, and lifelink.\
- oracle_text advisory -- Esper Sentinel: oracle_text diverges (similarity 0.14); scryfall="Whenever an opponent casts their first noncreature spell each turn, draw a card unless that player pays {X}, w
- oracle_text advisory -- Coppercoat Vanguard: oracle_text diverges (similarity 0.17); scryfall='Each other Human you control gets +1/+0 and has ward {1}. (Whenever it becomes the target of a spell or abilit
- oracle_text advisory -- Recruitment Officer: oracle_text diverges (similarity 0.17); scryfall='{3}{W}: Look at the top four cards of your library. You may reveal a creature card with mana value 3 or less f
- oracle_text advisory -- Jirina, Dauntless General: oracle_text diverges (similarity 0.09); scryfall="When Jirina enters, exile target player's graveyard.
Sacrifice Jirina: Humans you control gain hexproof and i
- oracle_text advisory -- Harbin, Vanguard Aviator: oracle_text diverges (similarity 0.08); scryfall='Flying
Whenever you attack with five or more Soldiers, creatures you control get +1/+1 and gain flying until 
- oracle_text advisory -- General Kudro of Drannith: oracle_text diverges (similarity 0.19); scryfall="Other Humans you control get +1/+1.
Whenever General Kudro or another Human you control enters, exile target 
- oracle_text advisory -- Cathar Commando: oracle_text diverges (similarity 0.06); scryfall='Flash
{1}, Sacrifice this creature: Destroy target artifact or enchantment.'
- oracle_text advisory -- Brutal Cathar: oracle_text diverges (similarity 0.10); scryfall='Whenever this creature enters or transforms into Brutal Cathar, exile target creature an opponent controls unt
- oracle_text advisory -- Moonrage Brute: oracle_text diverges (similarity 0.22); scryfall='First strike
Ward—Pay 3 life.
Nightbound (If a player casts at least two spells during their own turn, it be
- oracle_text advisory -- King Darien XLVIII: oracle_text diverges (similarity 0.17); scryfall='Other creatures you control get +1/+1.
{3}{G}{W}: Put a +1/+1 counter on King Darien and create a 1/1 white S
- oracle_text advisory -- Fortified Beachhead: oracle_text diverges (similarity 0.26); scryfall='As this land enters, you may reveal a Soldier card from your hand. This land enters tapped unless you revealed
- oracle_text advisory -- Silent Clearing: oracle_text diverges (similarity 0.10); scryfall='{T}, Pay 1 life: Add {W} or {B}.
{1}, {T}, Sacrifice this land: Draw a card.'
- oracle_text advisory -- Waterlogged Grove: oracle_text diverges (similarity 0.11); scryfall='{T}, Pay 1 life: Add {G} or {U}.
{1}, {T}, Sacrifice this land: Draw a card.'
- oracle_text advisory -- Adelbert Steiner: oracle_text diverges (similarity 0.02); scryfall='Lifelink
Adelbert Steiner gets +1/+1 for each Equipment you control.'
- oracle_text advisory -- Adaptive Omnitool: oracle_text diverges (similarity 0.07); scryfall='Equipped creature gets +1/+1 for each artifact you control.
Whenever equipped creature attacks, look at the t
- oracle_text advisory -- Kíli the Resourceful: oracle_text diverges (similarity 0.07); scryfall='Storied (If you control three or more artifacts, legendaries, and/or Sagas, you have an enduring story for the
- oracle_text advisory -- Almost Perfect: oracle_text diverges (similarity 0.20); scryfall='Enchant creature
Enchanted creature has base power and toughness 9/10 and has indestructible.'
- oracle_text advisory -- Arcanum Wings: oracle_text diverges (similarity 0.15); scryfall='Enchant creature
Enchanted creature has flying.
Aura swap {2}{U} ({2}{U}: Exchange this Aura with an Aura ca
- oracle_text advisory -- Boseiju, Who Endures: oracle_text diverges (similarity 0.38); scryfall='{T}: Add {G}.
Channel — {1}{G}, Discard this card: Destroy target artifact, enchantment, or nonbasic land an 
- oracle_text advisory -- Botanical Sanctum: oracle_text diverges (similarity 0.29); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {G} or {U}.'
- oracle_text advisory -- Bruna, Light of Alabaster: oracle_text diverges (similarity 0.24); scryfall='Flying, vigilance
Whenever Bruna attacks or blocks, you may attach to it any number of Auras on the battlefie
- oracle_text advisory -- Colossification: oracle_text diverges (similarity 0.14); scryfall='Enchant creature
When this Aura enters, tap enchanted creature.
Enchanted creature gets +20/+20.'
- oracle_text advisory -- Eldrazi Conscription: oracle_text diverges (similarity 0.39); scryfall='Enchant creature
Enchanted creature gets +10/+10 and has trample and annihilator 2. (Whenever it attacks, def
- oracle_text advisory -- Glittering Wish: oracle_text diverges (similarity 0.06); scryfall='You may reveal a multicolored card you own from outside the game and put it into your hand. Exile Glittering W
- oracle_text advisory -- Indrik Umbra: oracle_text diverges (similarity 0.38); scryfall='Enchant creature
Enchanted creature gets +4/+4 and has first strike, and all creatures able to block it do so
- oracle_text advisory -- Mother of Runes: oracle_text diverges (similarity 0.13); scryfall='{T}: Target creature you control gains protection from the color of your choice until end of turn.'
- oracle_text advisory -- Mythic Proportions: oracle_text diverges (similarity 0.40); scryfall='Enchant creature
Enchanted creature gets +8/+8 and has trample.'
- oracle_text advisory -- Open the Armory: oracle_text diverges (similarity 0.21); scryfall='Search your library for an Aura or Equipment card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Prodigious Growth: oracle_text diverges (similarity 0.26); scryfall='Enchant creature
Enchanted creature gets +7/+7 and has trample.'
- oracle_text advisory -- Seaside Citadel: oracle_text diverges (similarity 0.15); scryfall='This land enters tapped.
{T}: Add {G}, {W}, or {U}.'
- oracle_text advisory -- Skycloud Expanse: oracle_text diverges (similarity 0.06); scryfall='{1}, {T}: Add {W}{U}.'
- oracle_text advisory -- Somberwald Sage: oracle_text diverges (similarity 0.12); scryfall='{T}: Add three mana of any one color. Spend this mana only to cast creature spells.'
- oracle_text advisory -- Unflinching Courage: oracle_text diverges (similarity 0.43); scryfall='Enchant creature
Enchanted creature gets +2/+2 and has trample and lifelink. (Damage dealt by the creature al
- oracle_text advisory -- Linvala, Shield of Sea Gate: oracle_text diverges (similarity 0.31); scryfall="Flying
At the beginning of combat on your turn, if you have a full party, choose target nonland permanent an 
- oracle_text advisory -- Troyan, Gutsy Explorer: oracle_text diverges (similarity 0.15); scryfall='{T}: Add {G}{U}. Spend this mana only to cast spells with mana value 5 or greater or spells with {X} in their 
- oracle_text advisory -- Detention Sphere: oracle_text diverges (similarity 0.25); scryfall="When this enchantment enters, you may exile target nonland permanent not named Detention Sphere and all other 
- oracle_text advisory -- Steel of the Godhead: oracle_text diverges (similarity 0.31); scryfall="Enchant creature
As long as enchanted creature is white, it gets +1/+1 and has lifelink. (Damage dealt by the
- oracle_text advisory -- Auroral Procession: oracle_text diverges (similarity 0.07); scryfall='Return target card from your graveyard to your hand.'
- oracle_text advisory -- Reborn Hope: oracle_text diverges (similarity 0.10); scryfall='Return target multicolored card from your graveyard to your hand.'
- oracle_text advisory -- Rampaging Baloths: oracle_text diverges (similarity 0.14); scryfall='Trample
Landfall — Whenever a land you control enters, create a 4/4 green Beast creature token.'
- oracle_text advisory -- Mossborn Hydra: oracle_text diverges (similarity 0.13); scryfall="Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)
This crea
- oracle_text advisory -- Scythecat Cub: oracle_text diverges (similarity 0.16); scryfall='Trample
Landfall — Whenever a land you control enters, put a +1/+1 counter on target creature you control. If
- oracle_text advisory -- Scute Swarm: oracle_text diverges (similarity 0.15); scryfall="Landfall — Whenever a land you control enters, create a 1/1 green Insect creature token. If you control six or
- oracle_text advisory -- Moraug, Fury of Akoum: oracle_text diverges (similarity 0.17); scryfall="Each creature you control gets +1/+0 for each time it has attacked this turn.
Landfall — Whenever a land you 
- oracle_text advisory -- Avenger of Zendikar: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, create a 0/1 green Plant creature token for each land you control.
Landfall — When
- oracle_text advisory -- Omnath, Locus of Rage: oracle_text diverges (similarity 0.20); scryfall='Landfall — Whenever a land you control enters, create a 5/5 red and green Elemental creature token.
Whenever 
- oracle_text advisory -- Phylath, World Sculptor: oracle_text diverges (similarity 0.19); scryfall='When Phylath enters, create a 0/1 green Plant creature token for each basic land you control.
Landfall — When
- oracle_text advisory -- Courser of Kruphix: oracle_text diverges (similarity 0.17); scryfall='Play with the top card of your library revealed.
You may play lands from the top of your library.
Landfall —
- oracle_text advisory -- Khalni Heart Expedition: oracle_text diverges (similarity 0.19); scryfall='Landfall — Whenever a land you control enters, you may put a quest counter on this enchantment.
Remove three 
- oracle_text advisory -- Akoum Hellhound: oracle_text diverges (similarity 0.15); scryfall='Landfall — Whenever a land you control enters, this creature gets +2/+2 until end of turn.'
- oracle_text advisory -- Brushfire Elemental: oracle_text diverges (similarity 0.26); scryfall="Haste
This creature can't be blocked by creatures with power 2 or less.
Landfall — Whenever a land you contr
- oracle_text advisory -- Rampant Growth: oracle_text diverges (similarity 0.16); scryfall='Search your library for a basic land card, put that card onto the battlefield tapped, then shuffle.'
- oracle_text advisory -- Search for Tomorrow: oracle_text diverges (similarity 0.26); scryfall='Search your library for a basic land card, put it onto the battlefield, then shuffle.
Suspend 2—{G} (Rather t
- oracle_text advisory -- Cultivate: oracle_text diverges (similarity 0.24); scryfall='Search your library for up to two basic land cards, reveal those cards, put one onto the battlefield tapped an
- oracle_text advisory -- Evolving Wilds: oracle_text diverges (similarity 0.11); scryfall='{T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield tapped, then 
- oracle_text advisory -- Terramorphic Expanse: oracle_text diverges (similarity 0.11); scryfall='{T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield tapped, then 
- oracle_text advisory -- Myriad Landscape: oracle_text diverges (similarity 0.25); scryfall='This land enters tapped.
{T}: Add {C}.
{2}, {T}, Sacrifice this land: Search your library for up to two basi
- oracle_text advisory -- Primeval Titan: oracle_text diverges (similarity 0.16); scryfall='Trample
Whenever this creature enters or attacks, you may search your library for up to two land cards, put t
- oracle_text advisory -- Radiant Fountain: oracle_text diverges (similarity 0.12); scryfall='When this land enters, you gain 2 life.
{T}: Add {C}.'
- oracle_text advisory -- Haunted Fengraf: oracle_text diverges (similarity 0.12); scryfall='{T}: Add {C}.
{3}, {T}, Sacrifice this land: Return a creature card at random from your graveyard to your han
- oracle_text advisory -- Temple of Abandon: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Deceit: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Enlightenment: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Malady: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Malice: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Mystery: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Plenty: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Triumph: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.
When this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Zhalfirin Void: oracle_text diverges (similarity 0.74); scryfall='When this land enters, scry 1. (Look at the top card of your library. You may put that card on the bottom.)
{
- oracle_text advisory -- Crystal Grotto: oracle_text diverges (similarity 0.39); scryfall='When this land enters, scry 1.
{T}: Add {C}.
{1}, {T}: Add one mana of any color.'
- oracle_text advisory -- Rumble Arena: oracle_text diverges (similarity 0.44); scryfall='Vigilance
When this land enters, scry 1. (Look at the top card of your library. You may put it on the bottom.
- oracle_text advisory -- The Grey Havens: oracle_text diverges (similarity 0.24); scryfall='When The Grey Havens enters, scry 1.
{T}: Add {C}.
{T}: Add one mana of any color among legendary creature c
- oracle_text advisory -- Galadriel of Lothlórien: oracle_text diverges (similarity 0.24); scryfall='Whenever the Ring tempts you, if you chose a creature other than Galadriel as your Ring-bearer, scry 3.
Whene
- oracle_text advisory -- Clifftop Retreat: oracle_text diverges (similarity 0.37); scryfall='This land enters tapped unless you control a Mountain or a Plains.
{T}: Add {R} or {W}.'
- oracle_text advisory -- Furycalm Snarl: oracle_text diverges (similarity 0.31); scryfall="As this land enters, you may reveal a Mountain or Plains card from your hand. If you don't, this land enters t
- oracle_text advisory -- Steelshaper's Gift: oracle_text diverges (similarity 0.18); scryfall='Search your library for an Equipment card, reveal that card, put it into your hand, then shuffle.'
- oracle_text advisory -- Swiftblade Vindicator: oracle_text diverges (similarity 0.27); scryfall="Double strike (This creature deals both first-strike and regular combat damage.)
Vigilance (Attacking doesn't
- oracle_text advisory -- Lizard Blades: oracle_text diverges (similarity 0.11); scryfall="Double strike
Equipped creature has double strike.
Reconfigure {2} ({2}: Attach to target creature you contr
- oracle_text advisory -- Magnetic Theft: oracle_text diverges (similarity 0.04); scryfall="Attach target Equipment to target creature. (Control of the Equipment doesn't change.)"
- oracle_text advisory -- Forge Anew: oracle_text diverges (similarity 0.09); scryfall='When this enchantment enters, return target Equipment card from your graveyard to the battlefield.
During you
- oracle_text advisory -- Raubahn, Bull of Ala Mhigo: oracle_text diverges (similarity 0.07); scryfall="Ward—Pay life equal to Raubahn's power.
Whenever Raubahn attacks, attach up to one target Equipment you contr
- oracle_text advisory -- Speaker of the Heavens: oracle_text diverges (similarity 0.13); scryfall="Vigilance, lifelink (Attacking doesn't cause this creature to tap. Damage dealt by this creature also causes y
- oracle_text advisory -- Path to Exile: oracle_text diverges (similarity 0.12); scryfall='Exile target creature. Its controller may search their library for a basic land card, put that card onto the b
- oracle_text advisory -- Sulfur Falls: oracle_text diverges (similarity 0.27); scryfall='This land enters tapped unless you control an Island or a Mountain.
{T}: Add {U} or {R}.'
- oracle_text advisory -- Gitaxian Probe: oracle_text diverges (similarity 0.15); scryfall="({U/P} can be paid with either {U} or 2 life.)
Look at target player's hand.
Draw a card."
- oracle_text advisory -- Generator Servant: oracle_text diverges (similarity 0.15); scryfall='{T}, Sacrifice this creature: Add {C}{C}. If any of that mana is spent on a creature spell, it gains haste unt
- oracle_text advisory -- Brainstorm: oracle_text diverges (similarity 0.07); scryfall='Draw three cards, then put two cards from your hand on top of your library in any order.'
- oracle_text advisory -- Legion Lieutenant: oracle_text diverges (similarity 0.11); scryfall='Other Vampires you control get +1/+1.'
- oracle_text advisory -- Vampire of the Dire Moon: oracle_text diverges (similarity 0.37); scryfall='Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)
Lifelink (Damage dealt by
- oracle_text advisory -- Falkenrath Pit Fighter: oracle_text diverges (similarity 0.11); scryfall='{1}{R}, Discard a card, Sacrifice a Vampire: Draw two cards. Activate only if an opponent lost life this turn.
- oracle_text advisory -- Stromkirk Condemned: oracle_text diverges (similarity 0.15); scryfall='Discard a card: Vampires you control get +1/+1 until end of turn. Activate only once each turn.'
- oracle_text advisory -- Voldaren Estate: oracle_text diverges (similarity 0.35); scryfall='{T}: Add {C}.
{T}, Pay 1 life: Add one mana of any color. Spend this mana only to cast a Vampire spell.
{5},
- oracle_text advisory -- Bloodghast: oracle_text diverges (similarity 0.19); scryfall="This creature can't block.
This creature has haste as long as an opponent has 10 or less life.
Landfall — Wh
- oracle_text advisory -- Stromkirk Captain: oracle_text diverges (similarity 0.11); scryfall='First strike
Other Vampire creatures you control get +1/+1 and have first strike.'
- oracle_text advisory -- Drana, Liberator of Malakir: oracle_text diverges (similarity 0.14); scryfall='Flying, first strike
Whenever Drana deals combat damage to a player, put a +1/+1 counter on each attacking cr
- oracle_text advisory -- Mavren Fein, Dusk Apostle: oracle_text diverges (similarity 0.14); scryfall='Whenever one or more nontoken Vampires you control attack, create a 1/1 white Vampire creature token with life
- oracle_text advisory -- Vampire Socialite: oracle_text diverges (similarity 0.26); scryfall="Menace (This creature can't be blocked except by two or more creatures.)
When this creature enters, if an opp
- oracle_text advisory -- Falkenrath Gorger: oracle_text diverges (similarity 0.27); scryfall="Each Vampire creature card you own that isn't on the battlefield has madness. The madness cost is equal to its
- oracle_text advisory -- Markov Baron: oracle_text diverges (similarity 0.26); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1} 
- oracle_text advisory -- Asylum Visitor: oracle_text diverges (similarity 0.33); scryfall="At the beginning of each player's upkeep, if that player has no cards in hand, you draw a card and you lose 1 
- oracle_text advisory -- Captivating Vampire: oracle_text diverges (similarity 0.12); scryfall='Other Vampire creatures you control get +1/+1.
Tap five untapped Vampires you control: Gain control of target
- oracle_text advisory -- Bloodline Keeper: oracle_text diverges (similarity 0.12); scryfall='Flying
{T}: Create a 2/2 black Vampire creature token with flying.
{B}: Transform this creature. Activate on
- oracle_text advisory -- Lord of Lineage: oracle_text diverges (similarity 0.17); scryfall='Flying
Other Vampire creatures you control get +2/+2.
{T}: Create a 2/2 black Vampire creature token with fl
- oracle_text advisory -- Kessig Wolf Run: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {C}.
{X}{R}{G}, {T}: Target creature gets +X/+0 and gains trample until end of turn.'
- oracle_text advisory -- Harrow: oracle_text diverges (similarity 0.19); scryfall='As an additional cost to cast this spell, sacrifice a land.
Search your library for up to two basic land card
- oracle_text advisory -- Explosive Vegetation: oracle_text diverges (similarity 0.29); scryfall='Search your library for up to two basic land cards, put them onto the battlefield tapped, then shuffle.'
- oracle_text advisory -- Nature's Lore: oracle_text diverges (similarity 0.19); scryfall='Search your library for a Forest card, put that card onto the battlefield, then shuffle.'
- oracle_text advisory -- Three Visits: oracle_text diverges (similarity 0.18); scryfall='Search your library for a Forest card, put it onto the battlefield, then shuffle.'
- oracle_text advisory -- Vernal Bloom: oracle_text diverges (similarity 0.14); scryfall='Whenever a Forest is tapped for mana, its controller adds an additional {G}.'
- oracle_text advisory -- Gauntlet of Power: oracle_text diverges (similarity 0.19); scryfall='As this artifact enters, choose a color.
Creatures of the chosen color get +1/+1.
Whenever a basic land is t
- oracle_text advisory -- Nissa, Who Shakes the World: oracle_text diverges (similarity 0.25); scryfall='Whenever you tap a Forest for mana, add an additional {G}.
+1: Put three +1/+1 counters on up to one target n
- oracle_text advisory -- Kalonian Hydra: oracle_text diverges (similarity 0.15); scryfall='Trample
This creature enters with four +1/+1 counters on it.
Whenever this creature attacks, double the numb
- oracle_text advisory -- Garruk, Primal Hunter: oracle_text diverges (similarity 0.20); scryfall='+1: Create a 3/3 green Beast creature token.
−3: Draw cards equal to the greatest power among creatures you c
- oracle_text advisory -- Liliana of the Dark Realms: oracle_text diverges (similarity 0.20); scryfall='+1: Search your library for a Swamp card, reveal it, put it into your hand, then shuffle.
−3: Target creature
- oracle_text advisory -- Primordial Hydra: oracle_text diverges (similarity 0.24); scryfall='This creature enters with X +1/+1 counters on it.
At the beginning of your upkeep, double the number of +1/+1
- oracle_text advisory -- Voracious Hydra: oracle_text diverges (similarity 0.21); scryfall="Trample
This creature enters with X +1/+1 counters on it.
When this creature enters, choose one —
• Double 
- oracle_text advisory -- Neverwinter Hydra: oracle_text diverges (similarity 0.29); scryfall='As this creature enters, roll X d6. It enters with a number of +1/+1 counters on it equal to the total of thos
- oracle_text advisory -- Steelbane Hydra: oracle_text diverges (similarity 0.16); scryfall='This creature enters with X +1/+1 counters on it.
{2}{G}, Remove a +1/+1 counter from this creature: Destroy 
- oracle_text advisory -- Gargos, Vicious Watcher: oracle_text diverges (similarity 0.23); scryfall="Vigilance
Hydra spells you cast cost {4} less to cast.
Whenever a creature you control becomes the target of
- oracle_text advisory -- Skyshroud Claim: oracle_text diverges (similarity 0.26); scryfall='Search your library for up to two Forest cards, put them onto the battlefield, then shuffle.'
- oracle_text advisory -- Martyr of Sands: oracle_text diverges (similarity 0.06); scryfall='{1}, Reveal X white cards from your hand, Sacrifice this creature: You gain three times X life.'
- oracle_text advisory -- Walking Ballista: oracle_text diverges (similarity 0.06); scryfall='This creature enters with X +1/+1 counters on it.
{4}: Put a +1/+1 counter on this creature.
Remove a +1/+1 
- oracle_text advisory -- Abiding Grace: oracle_text diverges (similarity 0.11); scryfall='At the beginning of your end step, choose one —
• You gain 1 life.
• Return target creature card with mana v
- oracle_text advisory -- Emeria, the Sky Ruin: oracle_text diverges (similarity 0.19); scryfall='This land enters tapped.
At the beginning of your upkeep, if you control seven or more Plains, you may return
- oracle_text advisory -- Brainsurge: oracle_text diverges (similarity 0.09); scryfall='Draw four cards, then put two cards from your hand on top of your library in any order.'
- oracle_text advisory -- Street Wraith: oracle_text diverges (similarity 0.26); scryfall="Swampwalk (This creature can't be blocked as long as defending player controls a Swamp.)
Cycling—Pay 2 life. 
- oracle_text advisory -- Unpredictable Cyclone: oracle_text diverges (similarity 0.31); scryfall="If a cycling ability of another nonland card would cause you to draw a card, instead exile cards from the top 
- oracle_text advisory -- Curator of Mysteries: oracle_text diverges (similarity 0.16); scryfall='Flying
Whenever you cycle or discard another card, scry 1.
Cycling {U} ({U}, Discard this card: Draw a card.
- oracle_text advisory -- Emrakul, the Aeons Torn: oracle_text diverges (similarity 0.14); scryfall="This spell can't be countered.
When you cast this spell, take an extra turn after this one.
Flying, protecti
- oracle_text advisory -- Eye of Ugin: oracle_text diverges (similarity 0.17); scryfall='Colorless Eldrazi spells you cast cost {2} less to cast.
{7}, {T}: Search your library for a colorless creatu
- oracle_text advisory -- Kozilek, Butcher of Truth: oracle_text diverges (similarity 0.32); scryfall='When you cast this spell, draw four cards.
Annihilator 4 (Whenever this creature attacks, defending player sa
- oracle_text advisory -- Ulamog, the Ceaseless Hunger: oracle_text diverges (similarity 0.15); scryfall='When you cast this spell, exile two target permanents.
Indestructible
Whenever Ulamog attacks, defending pla
- oracle_text advisory -- Ulamog, the Infinite Gyre: oracle_text diverges (similarity 0.31); scryfall='When you cast this spell, destroy target permanent.
Indestructible
Annihilator 4 (Whenever this creature att
- oracle_text advisory -- Long-Term Plans: oracle_text diverges (similarity 0.09); scryfall='Search your library for a card, then shuffle and put that card third from the top.'
- oracle_text advisory -- Toxic Deluge: oracle_text diverges (similarity 0.06); scryfall='As an additional cost to cast this spell, pay X life.
All creatures get -X/-X until end of turn.'
- oracle_text advisory -- Lord of Atlantis: oracle_text diverges (similarity 0.47); scryfall="Other Merfolk get +1/+1 and have islandwalk. (They can't be blocked as long as defending player controls an Is
- oracle_text advisory -- Master of the Pearl Trident: oracle_text diverges (similarity 0.63); scryfall="Other Merfolk creatures you control get +1/+1 and have islandwalk. (They can't be blocked as long as defending
- oracle_text advisory -- Vodalian Hexcatcher: oracle_text diverges (similarity 0.39); scryfall='Flash
Other Merfolk you control get +1/+1.
Sacrifice a Merfolk: Counter target noncreature spell unless its 
- oracle_text advisory -- Phantasmal Image: oracle_text diverges (similarity 0.58); scryfall='You may have this creature enter as a copy of any creature on the battlefield, except it\'s an Illusion in add
- oracle_text advisory -- Cosi's Trickster: oracle_text diverges (similarity 0.38); scryfall='Whenever an opponent shuffles their library, you may put a +1/+1 counter on this creature.'
- oracle_text advisory -- Sink into Stupor: oracle_text diverges (similarity 0.58); scryfall="Return target spell or nonland permanent an opponent controls to its owner's hand."
- oracle_text advisory -- Dark Ritual: oracle_text diverges (similarity 0.04); scryfall='Add {B}{B}{B}.'
- oracle_text advisory -- Demonic Tutor: oracle_text diverges (similarity 0.21); scryfall='Search your library for a card, put that card into your hand, then shuffle.'
- oracle_text advisory -- Diabolic Intent: oracle_text diverges (similarity 0.25); scryfall='As an additional cost to cast this spell, sacrifice a creature.
Search your library for a card, put that card
- oracle_text advisory -- Culling the Weak: oracle_text diverges (similarity 0.13); scryfall='As an additional cost to cast this spell, sacrifice a creature.
Add {B}{B}{B}{B}.'
- oracle_text advisory -- Lake of the Dead: oracle_text diverges (similarity 0.14); scryfall="If this land would enter, sacrifice a Swamp instead. If you do, put this land onto the battlefield. If you don
- oracle_text advisory -- Profane Tutor: oracle_text diverges (similarity 0.27); scryfall='Suspend 2—{1}{B} (Rather than cast this card from your hand, pay {1}{B} and exile it with two time counters on
- oracle_text advisory -- Shadowborn Apostle: oracle_text diverges (similarity 0.17); scryfall='A deck can have any number of cards named Shadowborn Apostle.
{B}, Sacrifice six creatures named Shadowborn A
- oracle_text advisory -- Abhorrent Overlord: oracle_text diverges (similarity 0.24); scryfall='Flying
When this creature enters, create a number of 1/1 black Harpy creature tokens with flying equal to you
- oracle_text advisory -- Reaper from the Abyss: oracle_text diverges (similarity 0.15); scryfall='Flying
Morbid — At the beginning of each end step, if a creature died this turn, destroy target non-Demon cre
- oracle_text advisory -- Sire of Insanity: oracle_text diverges (similarity 0.14); scryfall='At the beginning of each end step, each player discards their hand.'
- oracle_text advisory -- Jetmir, Nexus of Revels: oracle_text diverges (similarity 0.40); scryfall='Creatures you control get +1/+0 and have vigilance as long as you control three or more creatures.
Creatures 
- oracle_text advisory -- Thrumming Stone: oracle_text diverges (similarity 0.17); scryfall='Spells you cast have ripple 4. (Whenever you cast a spell, you may reveal the top four cards of your library. 
- oracle_text advisory -- Chariot of Victory: oracle_text diverges (similarity 0.45); scryfall='Equipped creature has first strike, trample, and haste.
Equip {1}'
- oracle_text advisory -- Voyaging Satyr: oracle_text diverges (similarity 0.13); scryfall='{T}: Untap target land.'
- oracle_text advisory -- Surrak and Goreclaw: oracle_text diverges (similarity 0.63); scryfall='Trample
Other creatures you control have trample.
Whenever another nontoken creature you control enters, put
- oracle_text advisory -- Nylea, God of the Hunt: oracle_text diverges (similarity 0.54); scryfall="Indestructible
As long as your devotion to green is less than five, Nylea isn't a creature. (Each {G} in the 
- oracle_text advisory -- Extraplanar Lens: oracle_text diverges (similarity 0.51); scryfall='Imprint — When this artifact enters, you may exile target land you control.
Whenever a land with the same nam
- oracle_text advisory -- Horn of Greed: oracle_text diverges (similarity 0.27); scryfall='Whenever a player plays a land, that player draws a card.'
- oracle_text advisory -- Howling Mine: oracle_text diverges (similarity 0.37); scryfall="At the beginning of each player's draw step, if this artifact is untapped, that player draws an additional car
- oracle_text advisory -- Thraben Inspector: oracle_text diverges (similarity 0.26); scryfall='When this creature enters, investigate. (Create a Clue token. It\'s an artifact with "{2}, Sacrifice this toke
- oracle_text advisory -- Squadron Hawk: oracle_text diverges (similarity 0.19); scryfall='Flying
When this creature enters, you may search your library for up to three cards named Squadron Hawk, reve
- oracle_text advisory -- Curious Farm Animals: oracle_text diverges (similarity 0.10); scryfall='When this creature dies, you gain 3 life.
{2}, Sacrifice this creature: Destroy up to one target artifact or 
- oracle_text advisory -- Kami of False Hope: oracle_text diverges (similarity 0.09); scryfall='Sacrifice this creature: Prevent all combat damage that would be dealt this turn.'
- oracle_text advisory -- Enduring Innocence: oracle_text diverges (similarity 0.20); scryfall="Lifelink
Whenever one or more other creatures you control with power 2 or less enter, draw a card. This abili
- oracle_text advisory -- Lurrus of the Dream-Den: oracle_text diverges (similarity 0.23); scryfall='Companion — Each permanent card in your starting deck has mana value 2 or less. (If this card is your chosen c
- oracle_text advisory -- Careful Study: oracle_text diverges (similarity 0.27); scryfall='Draw two cards, then discard two cards.'
- oracle_text advisory -- Faithless Looting: oracle_text diverges (similarity 0.59); scryfall='Draw two cards, then discard two cards.
Flashback {2}{R} (You may cast this card from your graveyard for its 
- oracle_text advisory -- Purphoros, God of the Forge: oracle_text diverges (similarity 0.60); scryfall="Indestructible
As long as your devotion to red is less than five, Purphoros isn't a creature.
Whenever anoth
- oracle_text advisory -- Mystic Retrieval: oracle_text diverges (similarity 0.49); scryfall='Return target instant or sorcery card from your graveyard to your hand.
Flashback {2}{R} (You may cast this c
- oracle_text advisory -- Magus of the Bazaar: oracle_text diverges (similarity 0.22); scryfall='{T}: Draw two cards, then discard three cards.'
- oracle_text advisory -- Cephalid Coliseum: oracle_text diverges (similarity 0.62); scryfall='{T}: Add {U}. This land deals 1 damage to you.
Threshold — {U}, {T}, Sacrifice this land: Target player draws
- oracle_text advisory -- Golgari Grave-Troll: oracle_text diverges (similarity 0.53); scryfall='This creature enters with a +1/+1 counter on it for each creature card in your graveyard.
{1}, Remove a +1/+1
- oracle_text advisory -- Stinkweed Imp: oracle_text diverges (similarity 0.64); scryfall='Flying
Whenever this creature deals combat damage to a creature, destroy that creature.
Dredge 5 (If you wou
- oracle_text advisory -- Life from the Loam: oracle_text diverges (similarity 0.68); scryfall='Return up to three target land cards from your graveyard to your hand.
Dredge 3 (If you would draw a card, yo
- oracle_text advisory -- Keranos, God of Storms: oracle_text diverges (similarity 0.58); scryfall="Indestructible
As long as your devotion to blue and red is less than seven, Keranos isn't a creature.
Reveal
- oracle_text advisory -- Mogis, God of Slaughter: oracle_text diverges (similarity 0.58); scryfall="Indestructible
As long as your devotion to black and red is less than seven, Mogis isn't a creature.
At the 
- oracle_text advisory -- Klothys, God of Destiny: oracle_text diverges (similarity 0.65); scryfall="Indestructible
As long as your devotion to red and green is less than seven, Klothys isn't a creature.
At th
- oracle_text advisory -- Ephara, God of the Polis: oracle_text diverges (similarity 0.57); scryfall="Indestructible
As long as your devotion to white and blue is less than seven, Ephara isn't a creature.
At th
- oracle_text advisory -- Phenax, God of Deception: oracle_text diverges (similarity 0.65); scryfall='Indestructible
As long as your devotion to blue and black is less than seven, Phenax isn\'t a creature.
Crea
- oracle_text advisory -- Wild Defiance: oracle_text diverges (similarity 0.21); scryfall='Whenever a creature you control becomes the target of an instant or sorcery spell, that creature gets +3/+3 un
- oracle_text advisory -- Berserk: oracle_text diverges (similarity 0.25); scryfall='Cast this spell only before the combat damage step.
Target creature gains trample and gets +X/+0 until end of
- oracle_text advisory -- Temur Battle Rage: oracle_text diverges (similarity 0.33); scryfall='Target creature gains double strike until end of turn.
Ferocious — That creature also gains trample until end
- oracle_text advisory -- Might of Old Krosa: oracle_text diverges (similarity 0.33); scryfall='Target creature gets +2/+2 until end of turn. If you cast this spell during your main phase, that creature get
- oracle_text advisory -- Vines of Vastwood: oracle_text diverges (similarity 0.44); scryfall="Kicker {G} (You may pay an additional {G} as you cast this spell.)
Target creature can't be the target of spe
- oracle_text advisory -- Legion Leadership: oracle_text diverges (similarity 0.11); scryfall="Until end of turn, double target creature's power and it gains first strike."
- oracle_text advisory -- Spellskite: oracle_text diverges (similarity 0.18); scryfall='{U/P}: Change a target of target spell or ability to this creature. ({U/P} can be paid with either {U} or 2 li
- oracle_text advisory -- Blistering Firecat: oracle_text diverges (similarity 0.21); scryfall='Trample, haste
At the beginning of the end step, sacrifice this creature.
Morph {R}{R} (You may cast this ca
- oracle_text advisory -- Hystrodon: oracle_text diverges (similarity 0.31); scryfall='Trample
Whenever this creature deals combat damage to a player, you may draw a card.
Morph {1}{G}{G} (You ma
- oracle_text advisory -- Den Protector: oracle_text diverges (similarity 0.37); scryfall="Creatures with power less than this creature's power can't block it.
Megamorph {1}{G} (You may cast this card
- oracle_text advisory -- Fire-Lit Thicket: oracle_text diverges (similarity 0.36); scryfall='{T}: Add {C}.
{R/G}, {T}: Add {R}{R}, {R}{G}, or {G}{G}.'
- oracle_text advisory -- Drogskol Captain: oracle_text diverges (similarity 0.25); scryfall="Flying
Other Spirit creatures you control get +1/+1 and have hexproof. (They can't be the targets of spells o
- oracle_text advisory -- Supreme Phantom: oracle_text diverges (similarity 0.17); scryfall='Flying
Other Spirits you control get +1/+1.'
- oracle_text advisory -- Shacklegeist: oracle_text diverges (similarity 0.17); scryfall="Flying
This creature can block only creatures with flying.
Tap two untapped Spirits you control: Tap target 
- oracle_text advisory -- Spirit of the Labyrinth: oracle_text diverges (similarity 0.08); scryfall="Each player can't draw more than one card each turn."
- oracle_text advisory -- Flooded Strand: oracle_text diverges (similarity 0.12); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Island card, put it onto the battlef
- oracle_text advisory -- Geist of Saint Traft: oracle_text diverges (similarity 0.23); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)
Whenever Geist of
- oracle_text advisory -- Lingering Souls: oracle_text diverges (similarity 0.16); scryfall='Create two 1/1 white Spirit creature tokens with flying.
Flashback {1}{B} (You may cast this card from your g
- oracle_text advisory -- Patrician Geist: oracle_text diverges (similarity 0.14); scryfall='Flying
Other Spirits you control get +1/+1.
Spells you cast from your graveyard cost {1} less to cast.'
- oracle_text advisory -- Mausoleum Wanderer: oracle_text diverges (similarity 0.19); scryfall="Flying
Whenever another Spirit you control enters, this creature gets +1/+1 until end of turn.
Sacrifice thi
- oracle_text advisory -- Skyclave Apparition: oracle_text diverges (similarity 0.28); scryfall="When this creature enters, exile up to one target nonland, nontoken permanent you don't control with mana valu
- oracle_text advisory -- White Orchid Phantom: oracle_text diverges (similarity 0.21); scryfall='Flying, first strike
When this creature enters, destroy up to one target nonbasic land. Its controller may se
- oracle_text advisory -- Usher of the Fallen: oracle_text diverges (similarity 0.09); scryfall='Boast — {1}{W}: Create a 1/1 white Human Warrior creature token. (Activate only if this creature attacked this
- oracle_text advisory -- Millicent, Restless Revenant: oracle_text diverges (similarity 0.16); scryfall='Affinity for Spirits (This spell costs {1} less to cast for each Spirit you control.)
Flying
Whenever Millic
- oracle_text advisory -- Go for the Throat: oracle_text diverges (similarity 0.07); scryfall='Destroy target nonartifact creature.'
- oracle_text advisory -- Doom Blade: oracle_text diverges (similarity 0.10); scryfall='Destroy target nonblack creature.'
- oracle_text advisory -- Bloodchief's Thirst: oracle_text diverges (similarity 0.32); scryfall='Kicker {2}{B} (You may pay an additional {2}{B} as you cast this spell.)
Destroy target creature or planeswal
- oracle_text advisory -- Consuming Vapors: oracle_text diverges (similarity 0.23); scryfall="Target player sacrifices a creature of their choice. You gain life equal to that creature's toughness.
Reboun
- oracle_text advisory -- Donate: oracle_text diverges (similarity 0.10); scryfall='Target player gains control of target permanent you control.'
- oracle_text advisory -- Illusions of Grandeur: oracle_text diverges (similarity 0.28); scryfall='Cumulative upkeep {2} (At the beginning of your upkeep, put an age counter on this permanent, then sacrifice i
- oracle_text advisory -- Abyssal Persecutor: oracle_text diverges (similarity 0.14); scryfall="Flying, trample
You can't win the game and your opponents can't lose the game."
- oracle_text advisory -- Innocent Blood: oracle_text diverges (similarity 0.10); scryfall='Each player sacrifices a creature of their choice.'
- oracle_text advisory -- Puca's Mischief: oracle_text diverges (similarity 0.21); scryfall='At the beginning of your upkeep, you may exchange control of target nonland permanent you control and target n
- oracle_text advisory -- Zhur-Taa Druid: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {G}.
Whenever you tap this creature for mana, it deals 1 damage to each opponent.'
- oracle_text advisory -- Spark Elemental: oracle_text diverges (similarity 0.46); scryfall="Trample, haste (This creature can deal excess combat damage to the player or planeswalker it's attacking. This
- oracle_text advisory -- Ball Lightning: oracle_text diverges (similarity 0.53); scryfall="Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)
Haste (Th
- oracle_text advisory -- Flamekin Bladewhirl: oracle_text diverges (similarity 0.12); scryfall='As an additional cost to cast this spell, reveal an Elemental card from your hand or pay {3}.'
- oracle_text advisory -- Sunspine Lynx: oracle_text diverges (similarity 0.19); scryfall="Players can't gain life.
Damage can't be prevented.
When this creature enters, it deals damage to each playe
- oracle_text advisory -- Hellspark Elemental: oracle_text diverges (similarity 0.13); scryfall='Trample, haste
At the beginning of the end step, sacrifice this creature.
Unearth {1}{R} ({1}{R}: Return thi
- oracle_text advisory -- Nova Chaser: oracle_text diverges (similarity 0.12); scryfall='Trample
Champion an Elemental (When this enters, sacrifice it unless you exile another Elemental you control.
- oracle_text advisory -- Thunderkin Awakener: oracle_text diverges (similarity 0.17); scryfall="Haste
Whenever this creature attacks, choose target Elemental creature card in your graveyard with toughness 
- oracle_text advisory -- Mogg Maniac: oracle_text diverges (similarity 0.31); scryfall='Whenever this creature is dealt damage, it deals that much damage to target opponent or planeswalker.'
- oracle_text advisory -- Spiteful Sliver: oracle_text diverges (similarity 0.17); scryfall='Sliver creatures you control have "Whenever this creature is dealt damage, it deals that much damage to target
- oracle_text advisory -- Nomads en-Kor: oracle_text diverges (similarity 0.11); scryfall='{0}: The next 1 damage that would be dealt to this creature this turn is dealt to target creature you control 
- oracle_text advisory -- Shaman en-Kor: oracle_text diverges (similarity 0.13); scryfall='{0}: The next 1 damage that would be dealt to this creature this turn is dealt to target creature you control 
- oracle_text advisory -- Stuffy Doll: oracle_text diverges (similarity 0.14); scryfall='Indestructible
As this creature enters, choose a player.
Whenever this creature is dealt damage, it deals th
- oracle_text advisory -- Guilty Conscience: oracle_text diverges (similarity 0.13); scryfall='Enchant creature
Whenever enchanted creature deals damage, this Aura deals that much damage to that creature.
- oracle_text advisory -- Screaming Nemesis: oracle_text diverges (similarity 0.27); scryfall="Haste
Whenever this creature is dealt damage, it deals that much damage to any other target. If a player is d
- oracle_text advisory -- Blasphemous Act: oracle_text diverges (similarity 0.20); scryfall='This spell costs {1} less to cast for each creature on the battlefield.
Blasphemous Act deals 13 damage to ea
- oracle_text advisory -- Chain Reaction: oracle_text diverges (similarity 0.41); scryfall='Chain Reaction deals X damage to each creature, where X is the number of creatures on the battlefield.'
- oracle_text advisory -- Loran's Escape: oracle_text diverges (similarity 0.10); scryfall='Target artifact or creature gains hexproof and indestructible until end of turn. Scry 1.'
- oracle_text advisory -- Worn Powerstone: oracle_text diverges (similarity 0.15); scryfall='This artifact enters tapped.
{T}: Add {C}{C}.'
- oracle_text advisory -- Flooded Grove: oracle_text diverges (similarity 0.16); scryfall='{T}: Add {C}.
{G/U}, {T}: Add {G}{G}, {G}{U}, or {U}{U}.'
- oracle_text advisory -- Hedge Maze: oracle_text diverges (similarity 0.22); scryfall='({T}: Add {G} or {U}.)
This land enters tapped.
When this land enters, surveil 1. (Look at the top card of y
- oracle_text advisory -- Spawning Kraken: oracle_text diverges (similarity 0.20); scryfall='Whenever a Kraken, Leviathan, Octopus, or Serpent you control deals combat damage to a player, create a 9/9 bl
- oracle_text advisory -- Koma, World-Eater: oracle_text diverges (similarity 0.19); scryfall="This spell can't be countered.
Trample, ward {4}
Whenever Koma deals combat damage to a player, create four 
- oracle_text advisory -- Serpent of Yawning Depths: oracle_text diverges (similarity 0.29); scryfall="Krakens, Leviathans, Octopuses, and Serpents you control can't be blocked except by Krakens, Leviathans, Octop
- oracle_text advisory -- Lorthos, the Tidemaker: oracle_text diverges (similarity 0.24); scryfall="Whenever Lorthos attacks, you may pay {8}. If you do, tap up to eight target permanents. Those permanents don'
- oracle_text advisory -- Whelming Wave: oracle_text diverges (similarity 0.13); scryfall="Return all creatures to their owners' hands except for Krakens, Leviathans, Octopuses, and Serpents."
- oracle_text advisory -- Kiora Bests the Sea God: oracle_text diverges (similarity 0.23); scryfall="(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)
I — Create an 8/8 bl
- oracle_text advisory -- Summon: Leviathan: oracle_text diverges (similarity 0.22); scryfall="(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)
I — Return each crea
- oracle_text advisory -- Hullbreaker Horror: oracle_text diverges (similarity 0.12); scryfall="Flash
This spell can't be countered.
Whenever you cast a spell, choose up to one —
• Return target spell yo
- oracle_text advisory -- Brinelin, the Moon Kraken: oracle_text diverges (similarity 0.14); scryfall="When Brinelin enters and whenever you cast a spell with mana value 6 or greater, you may return target nonland
- oracle_text advisory -- Sin, Unending Cataclysm: oracle_text diverges (similarity 0.15); scryfall="Flying, trample
As Sin enters, remove all counters from any number of artifacts, creatures, and enchantments.
- oracle_text advisory -- Trench Gorger: oracle_text diverges (similarity 0.18); scryfall='Trample
When this creature enters, you may search your library for any number of land cards, exile them, then
- oracle_text advisory -- Maze's End: oracle_text diverges (similarity 0.30); scryfall="This land enters tapped.
{T}: Add {C}.
{3}, {T}, Return this land to its owner's hand: Search your library f
- oracle_text advisory -- Azorius Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {W} or {U}.'
- oracle_text advisory -- Boros Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {R} or {W}.'
- oracle_text advisory -- Dimir Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {U} or {B}.'
- oracle_text advisory -- Golgari Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {B} or {G}.'
- oracle_text advisory -- Gruul Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Izzet Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {U} or {R}.'
- oracle_text advisory -- Orzhov Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {W} or {B}.'
- oracle_text advisory -- Rakdos Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {B} or {R}.'
- oracle_text advisory -- Selesnya Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {G} or {W}.'
- oracle_text advisory -- Simic Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
{T}: Add {G} or {U}.'
- oracle_text advisory -- Planar Nexus: oracle_text diverges (similarity 0.39); scryfall="This land is every nonbasic land type. (Nonbasic land types include Cave, Desert, Gate, Lair, Locus, Mine, Pow
- oracle_text advisory -- Guild Summit: oracle_text diverges (similarity 0.35); scryfall='When this enchantment enters, you may tap any number of untapped Gates you control. Draw a card for each Gate 
- oracle_text advisory -- Gates Ablaze: oracle_text diverges (similarity 0.28); scryfall='Gates Ablaze deals X damage to each creature, where X is the number of Gates you control.'
- oracle_text advisory -- Archdruid's Charm: oracle_text diverges (similarity 0.45); scryfall="Choose one —
• Search your library for a creature or land card and reveal it. Put it onto the battlefield tap
- oracle_text advisory -- Gond Gate: oracle_text diverges (similarity 0.19); scryfall='Gates you control enter untapped.
{T}: Add {C}.
{T}: Add one mana of any color that a Gate you control could
- oracle_text advisory -- Exploration: oracle_text diverges (similarity 0.12); scryfall='You may play an additional land on each of your turns.'
- oracle_text advisory -- Burgeoning: oracle_text diverges (similarity 0.20); scryfall='Whenever an opponent plays a land, you may put a land card from your hand onto the battlefield.'
- oracle_text advisory -- Manabond: oracle_text diverges (similarity 0.32); scryfall='At the beginning of your end step, you may reveal your hand and put all land cards from it onto the battlefiel
- oracle_text advisory -- Amulet of Vigor: oracle_text diverges (similarity 0.10); scryfall='Whenever a permanent you control enters tapped, untap it.'
- oracle_text advisory -- Thran Portal: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.
As this land enters, choose a basic land
- oracle_text advisory -- Gateway Plaza: oracle_text diverges (similarity 0.24); scryfall='This land enters tapped.
When this land enters, sacrifice it unless you pay {1}.
{T}: Add one mana of any co
- oracle_text advisory -- Sea Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than blue.
{T}: Add {U} or one mana of th
- oracle_text advisory -- Manor Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than green.
{T}: Add {G} or one mana of t
- oracle_text advisory -- Cliffgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than red.
{T}: Add {R} or one mana of the
- oracle_text advisory -- Citadel Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than white.
{T}: Add {W} or one mana of t
- oracle_text advisory -- Black Dragon Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.
As this land enters, choose a color other than black.
{T}: Add {B} or one mana of t
- oracle_text advisory -- The Black Gate: oracle_text diverges (similarity 0.37); scryfall="As The Black Gate enters, you may pay 3 life. If you don't, it enters tapped.
{T}: Add {B}.
{1}{B}, {T}: Cho
- oracle_text advisory -- Heap Gate: oracle_text diverges (similarity 0.29); scryfall='{T}: Add {C}.
{1}, {T}: Add one mana of any color.
{1}, {T}, Tap an untapped Gate you control: Create a Trea
- oracle_text advisory -- Baldur's Gate: oracle_text diverges (similarity 0.22); scryfall='{T}: Add {C}.
{2}, {T}: Add X mana of any one color, where X is the number of other Gates you control.'
- oracle_text advisory -- Basilisk Gate: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{2}, {T}: Target creature gets +X/+X until end of turn, where X is the number of Gates you cont
- oracle_text advisory -- Talon Gates of Madara: oracle_text diverges (similarity 0.20); scryfall='When this land enters, up to one target creature phases out.
{T}: Add {C}.
{1}, {T}: Add one mana of any col
- oracle_text advisory -- Vexing Devil: oracle_text diverges (similarity 0.11); scryfall='When this creature enters, any opponent may have it deal 4 damage to them. If a player does, sacrifice this cr
- oracle_text advisory -- Golgari Rot Farm: oracle_text diverges (similarity 0.27); scryfall="This land enters tapped.
When this land enters, return a land you control to its owner's hand.
{T}: Add {B}{
- oracle_text advisory -- Copperline Gorge: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped unless you control two or fewer other lands.
{T}: Add {R} or {G}.'
- oracle_text advisory -- Graven Cairns: oracle_text diverges (similarity 0.25); scryfall='{T}: Add {C}.
{B/R}, {T}: Add {B}{B}, {B}{R}, or {R}{R}.'
- oracle_text advisory -- Lotus Vale: oracle_text diverges (similarity 0.25); scryfall="If this land would enter, sacrifice two untapped lands instead. If you do, put this land onto the battlefield.
- oracle_text advisory -- Scorched Ruins: oracle_text diverges (similarity 0.50); scryfall="If this land would enter, sacrifice two untapped lands instead. If you do, put this land onto the battlefield.
- oracle_text advisory -- Lotus Field: oracle_text diverges (similarity 0.14); scryfall='Hexproof
This land enters tapped.
When this land enters, sacrifice two lands.
{T}: Add three mana of any on
- oracle_text advisory -- Blood Sun: oracle_text diverges (similarity 0.09); scryfall='When this enchantment enters, draw a card.
All lands lose all abilities except mana abilities.'
- oracle_text advisory -- Fastbond: oracle_text diverges (similarity 0.19); scryfall="You may play any number of lands on each of your turns.
Whenever you play a land, if it wasn't the first land
- oracle_text advisory -- Grim Tutor: oracle_text diverges (similarity 0.17); scryfall='Search your library for a card, put that card into your hand, then shuffle. You lose 3 life.'
- oracle_text advisory -- Diabolic Revelation: oracle_text diverges (similarity 0.16); scryfall='Search your library for up to X cards, put those cards into your hand, then shuffle.'
- oracle_text advisory -- Dimir Machinations: oracle_text diverges (similarity 0.33); scryfall="Look at the top three cards of target player's library. Exile any number of those cards, then put the rest bac
- oracle_text advisory -- Keldon Champion: oracle_text diverges (similarity 0.35); scryfall='Haste
Echo {2}{R}{R} (At the beginning of your upkeep, if this came under your control since the beginning of
- oracle_text advisory -- Keldon Marauders: oracle_text diverges (similarity 0.26); scryfall='Vanishing 2 (This creature enters with two time counters on it. At the beginning of your upkeep, remove a time
- oracle_text advisory -- Flame Javelin: oracle_text diverges (similarity 0.18); scryfall="({2/R} can be paid with any two mana or with {R}. This card's mana value is 6.)
Flame Javelin deals 4 damage 
- oracle_text advisory -- Browbeat: oracle_text diverges (similarity 0.04); scryfall='Any player may have Browbeat deal 5 damage to them. If no one does, target player draws three cards.'
- oracle_text advisory -- Goblin Fireslinger: oracle_text diverges (similarity 0.07); scryfall='{T}: This creature deals 1 damage to target player or planeswalker.'
- oracle_text advisory -- Vulshok Sorcerer: oracle_text diverges (similarity 0.06); scryfall='Haste
{T}: This creature deals 1 damage to any target.'
- oracle_text advisory -- Cinder Pyromancer: oracle_text diverges (similarity 0.10); scryfall='{T}: This creature deals 1 damage to target player or planeswalker.
Whenever you cast a red spell, you may un
- oracle_text advisory -- Teetering Peaks: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.
When this land enters, target creature gets +2/+0 until end of turn.
{T}: Add {R}.'
- oracle_text advisory -- Worldfire: oracle_text diverges (similarity 0.09); scryfall="Exile all permanents. Exile all cards from all hands and graveyards. Each player's life total becomes 1."
- oracle_text advisory -- Keldon Halberdier: oracle_text diverges (similarity 0.38); scryfall='First strike
Suspend 4—{R} (Rather than cast this card from your hand, you may pay {R} and exile it with four
- oracle_text advisory -- Mystical Tutor: oracle_text diverges (similarity 0.31); scryfall='Search your library for an instant or sorcery card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Personal Tutor: oracle_text diverges (similarity 0.40); scryfall='Search your library for a sorcery card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Overmaster: oracle_text diverges (similarity 0.36); scryfall="The next instant or sorcery spell you cast this turn can't be countered.
Draw a card."
- oracle_text advisory -- Mistrise Village: oracle_text diverges (similarity 0.40); scryfall="This land enters tapped unless you control a Mountain or a Forest.
{T}: Add {U}.
{U}, {T}: The next spell yo
- oracle_text advisory -- Garruk's Packleader: oracle_text diverges (similarity 0.12); scryfall='Whenever another creature you control with power 3 or greater enters, you may draw a card.'
- oracle_text advisory -- Krosan Warchief: oracle_text diverges (similarity 0.12); scryfall='Beast spells you cast cost {1} less to cast.
{1}{G}: Regenerate target Beast.'
- oracle_text advisory -- Questing Beast: oracle_text diverges (similarity 0.34); scryfall="Vigilance, deathtouch, haste
Questing Beast can't be blocked by creatures with power 2 or less.
Combat damag
- oracle_text advisory -- Thragtusk: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, you gain 5 life.
When this creature leaves the battlefield, create a 3/3 green Bea
- oracle_text advisory -- Cragplate Baloth: oracle_text diverges (similarity 0.15); scryfall="Kicker {2}{G}
This spell can't be countered.
Hexproof, haste
If this creature was kicked, it enters with fo
- oracle_text advisory -- Kaheera, the Orphanguard: oracle_text diverges (similarity 0.34); scryfall="Companion — Each creature card in your starting deck is a Cat, Elemental, Nightmare, Dinosaur, or Beast card. 
- oracle_text advisory -- Contested Cliffs: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{R}{G}, {T}: Target Beast creature you control fights target creature an opponent controls. (Ea
- oracle_text advisory -- Elder Gargaroth: oracle_text diverges (similarity 0.14); scryfall='Reach, vigilance, trample
Whenever this creature attacks or blocks, choose one —
• Create a 3/3 green Beast 
- oracle_text advisory -- Garruk's Harbinger: oracle_text diverges (similarity 0.19); scryfall='Hexproof from black
Whenever this creature deals combat damage to a player or planeswalker, look at that many
- oracle_text advisory -- Migloz, Maze Crusher: oracle_text diverges (similarity 0.18); scryfall='Migloz enters with five oil counters on it.
{1}, Remove an oil counter from Migloz: It gains vigilance and me
- oracle_text advisory -- Nykthos, Shrine to Nyx: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.
{2}, {T}: Choose a color. Add an amount of mana of that color equal to your devotion to that co
- oracle_text advisory -- Bloated Contaminator: oracle_text diverges (similarity 0.18); scryfall='Trample
Toxic 1 (Players dealt combat damage by this creature also get a poison counter.)
Whenever this crea
- oracle_text advisory -- Woodland Bellower: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, you may search your library for a nonlegendary green creature card with mana value 
- oracle_text advisory -- Sunpetal Grove: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped unless you control a Forest or a Plains.
{T}: Add {G} or {W}.'
- oracle_text advisory -- Oblivion Ring: oracle_text diverges (similarity 0.17); scryfall="When this enchantment enters, exile another target nonland permanent.
When this enchantment leaves the battle
- oracle_text advisory -- Enchantress's Presence: oracle_text diverges (similarity 0.10); scryfall='Whenever you cast an enchantment spell, draw a card.'
- oracle_text advisory -- Sterling Grove: oracle_text diverges (similarity 0.19); scryfall="Other enchantments you control have shroud. (They can't be the targets of spells or abilities.)
{1}, Sacrific
- oracle_text advisory -- Enchanted Evening: oracle_text diverges (similarity 0.10); scryfall='All permanents are enchantments in addition to their other types.'
- oracle_text advisory -- Opalescence: oracle_text diverges (similarity 0.18); scryfall='Each other non-Aura enchantment is a creature in addition to its other types and has base power and base tough
- oracle_text advisory -- Calming Verse: oracle_text diverges (similarity 0.15); scryfall="Destroy all enchantments you don't control. Then if you control an untapped land, destroy all enchantments you
- oracle_text advisory -- Force of Vigor: oracle_text diverges (similarity 0.21); scryfall="If it's not your turn, you may exile a green card from your hand rather than pay this spell's mana cost.
Dest
- oracle_text advisory -- Parallax Wave: oracle_text diverges (similarity 0.21); scryfall="Fading 5 (This enchantment enters with five fade counters on it. At the beginning of your upkeep, remove a fad
- oracle_text advisory -- Scurry Oak: oracle_text diverges (similarity 0.52); scryfall='Evolve (Whenever a creature you control enters, if that creature has greater power or toughness than this crea
- oracle_text advisory -- Generous Ent: oracle_text diverges (similarity 0.46); scryfall='Reach
When this creature enters, create a Food token. (It\'s an artifact with "{2}, {T}, Sacrifice this token
- oracle_text advisory -- Wall of Blossoms: oracle_text diverges (similarity 0.23); scryfall='Defender
When this creature enters, draw a card.'
- oracle_text advisory -- Wall of Omens: oracle_text diverges (similarity 0.23); scryfall='Defender
When this creature enters, draw a card.'
- oracle_text advisory -- Wall of Denial: oracle_text diverges (similarity 0.39); scryfall="Defender, flying
Shroud (This creature can't be the target of spells or abilities.)"
- oracle_text advisory -- Shield Sphere: oracle_text diverges (similarity 0.29); scryfall='Defender
Whenever this creature blocks, put a -0/-1 counter on it.'
- oracle_text advisory -- Perimeter Captain: oracle_text diverges (similarity 0.37); scryfall='Defender
Whenever a creature you control with defender blocks, you may gain 2 life.'
- oracle_text advisory -- Assault Formation: oracle_text diverges (similarity 0.31); scryfall="Each creature you control assigns combat damage equal to its toughness rather than its power.
{G}: Target cre
- oracle_text advisory -- Arcades, the Strategist: oracle_text diverges (similarity 0.53); scryfall="Flying, vigilance
Whenever a creature you control with defender enters, draw a card.
Each creature you contr
- oracle_text advisory -- Overgrown Battlement: oracle_text diverges (similarity 0.20); scryfall='Defender
{T}: Add {G} for each creature you control with defender.'
- oracle_text advisory -- Tree of Redemption: oracle_text diverges (similarity 0.15); scryfall="Defender
{T}: Exchange your life total with this creature's toughness."
- oracle_text advisory -- Jaddi Offshoot: oracle_text diverges (similarity 0.33); scryfall='Defender
Landfall — Whenever a land you control enters, you gain 1 life.'
- oracle_text advisory -- Spara's Headquarters: oracle_text diverges (similarity 0.50); scryfall='({T}: Add {G}, {W}, or {U}.)
This land enters tapped.
Cycling {3} ({3}, Discard this card: Draw a card.)'
- oracle_text advisory -- Master Apothecary: oracle_text diverges (similarity 0.17); scryfall='Tap an untapped Cleric you control: Prevent the next 2 damage that would be dealt to any target this turn.'
- oracle_text advisory -- Battletide Alchemist: oracle_text diverges (similarity 0.34); scryfall='If a source would deal damage to a player, you may prevent X of that damage, where X is the number of Clerics 
- oracle_text advisory -- Soltari Visionary: oracle_text diverges (similarity 0.28); scryfall='Shadow (This creature can block or be blocked by only creatures with shadow.)
Whenever this creature deals da
- oracle_text advisory -- Glowrider: oracle_text diverges (similarity 0.10); scryfall='Noncreature spells cost {1} more to cast.'
- oracle_text advisory -- Fiend Hunter: oracle_text diverges (similarity 0.14); scryfall="When this creature enters, you may exile another target creature.
When this creature leaves the battlefield, 
- oracle_text advisory -- Leonin Relic-Warder: oracle_text diverges (similarity 0.22); scryfall="When this creature enters, you may exile target artifact or enchantment.
When this creature leaves the battle
- oracle_text advisory -- Ancestor's Prophet: oracle_text diverges (similarity 0.06); scryfall='Tap five untapped Clerics you control: You gain 10 life.'
- oracle_text advisory -- Westvale Abbey: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.
{5}, {T}, Pay 1 life: Create a 1/1 white and black Human Cleric creature token.
{5}, {T}, Sacr
- oracle_text advisory -- Ormendahl, Profane Prince: oracle_text diverges (similarity 0.07); scryfall='Flying, lifelink, indestructible, haste'
- oracle_text advisory -- Tavern Scoundrel: oracle_text diverges (similarity 0.73); scryfall='Whenever you win a coin flip, create two Treasure tokens. (They\'re artifacts with "{T}, Sacrifice this token:
- oracle_text advisory -- Frenetic Efreet: oracle_text diverges (similarity 0.59); scryfall="Flying
{0}: Flip a coin. If you win the flip, this creature phases out. If you lose the flip, sacrifice this 
- oracle_text advisory -- Well of Lost Dreams: oracle_text diverges (similarity 0.15); scryfall='Whenever you gain life, you may pay {X}, where X is less than or equal to the amount of life you gained. If yo
- oracle_text advisory -- Horizon Stone: oracle_text diverges (similarity 0.16); scryfall='If you would lose unspent mana, that mana becomes colorless instead.'
- oracle_text advisory -- Omnath, Locus of Mana: oracle_text diverges (similarity 0.22); scryfall="You don't lose unspent green mana as steps and phases end.
Omnath gets +1/+1 for each unspent green mana you 
- oracle_text advisory -- Wilderness Reclamation: oracle_text diverges (similarity 0.17); scryfall='At the beginning of your end step, untap all lands you control.'
- oracle_text advisory -- Autochthon Wurm: oracle_text diverges (similarity 0.69); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1} 
- oracle_text advisory -- Shadow of Mortality: oracle_text diverges (similarity 0.63); scryfall='If your life total is less than your starting life total, this spell costs {X} less to cast, where X is the di
- oracle_text advisory -- Kaboom!: oracle_text diverges (similarity 0.64); scryfall="Choose any number of target players or planeswalkers. For each of them, reveal cards from the top of your libr
- oracle_text advisory -- Calibrated Blast: oracle_text diverges (similarity 0.68); scryfall="Reveal cards from the top of your library until you reveal a nonland card. Put the revealed cards on the botto
- oracle_text advisory -- Krosan Verge: oracle_text diverges (similarity 0.48); scryfall='This land enters tapped.
{T}: Add {C}.
{2}, {T}, Sacrifice this land: Search your library for a Forest card 
- oracle_text advisory -- Blast of Genius: oracle_text diverges (similarity 0.54); scryfall="Choose any target. Draw three cards, then discard a card. Blast of Genius deals damage equal to the discarded 
- oracle_text advisory -- Draco: oracle_text diverges (similarity 0.66); scryfall='Domain — This spell costs {2} less to cast for each basic land type among lands you control.
Flying
Domain —
- oracle_text advisory -- Earthquake Dragon: oracle_text diverges (similarity 0.53); scryfall='This spell costs {X} less to cast, where X is the total mana value of Dragons you control.
Flying, trample
{
- oracle_text advisory -- Awakening: oracle_text diverges (similarity 0.18); scryfall='At the beginning of each upkeep, untap all creatures and lands.'
- oracle_text advisory -- Capsize: oracle_text diverges (similarity 0.65); scryfall="Buyback {3} (You may pay an additional {3} as you cast this spell. If you do, put this card into your hand as 
- oracle_text advisory -- Spell Burst: oracle_text diverges (similarity 0.73); scryfall='Buyback {3} (You may pay an additional {3} as you cast this spell. If you do, put this card into your hand as 
- oracle_text advisory -- Memory Crystal: oracle_text diverges (similarity 0.32); scryfall='Buyback costs cost {2} less.'
- oracle_text advisory -- Semblance Anvil: oracle_text diverges (similarity 0.74); scryfall='Imprint — When this artifact enters, you may exile a nonland card from your hand.
Spells you cast that share 
- oracle_text advisory -- Whispers of the Muse: oracle_text diverges (similarity 0.66); scryfall='Buyback {5} (You may pay an additional {5} as you cast this spell. If you do, put this card into your hand as 
- oracle_text advisory -- Nirkana Revenant: oracle_text diverges (similarity 0.11); scryfall='Whenever you tap a Swamp for mana, add an additional {B}.
{B}: This creature gets +1/+1 until end of turn.'
- oracle_text advisory -- Crypt Ghast: oracle_text diverges (similarity 0.17); scryfall='Extort (Whenever you cast a spell, you may pay {W/B}. If you do, each opponent loses 1 life and you gain that 
- oracle_text advisory -- Exsanguinate: oracle_text diverges (similarity 0.14); scryfall='Each opponent loses X life. You gain life equal to the life lost this way.'
- oracle_text advisory -- Diabolic Tutor: oracle_text diverges (similarity 0.25); scryfall='Search your library for a card, put that card into your hand, then shuffle.'
- oracle_text advisory -- Increasing Ambition: oracle_text diverges (similarity 0.31); scryfall='Search your library for a card and put that card into your hand. If this spell was cast from a graveyard, inst
- oracle_text advisory -- Wayfarer's Bauble: oracle_text diverges (similarity 0.17); scryfall='{2}, {T}, Sacrifice this artifact: Search your library for a basic land card, put that card onto the battlefie
- oracle_text advisory -- In Garruk's Wake: oracle_text diverges (similarity 0.16); scryfall="Destroy all creatures you don't control and all planeswalkers you don't control."
- clause_ledger: no dedicated per-clause artifact. Its function -- every oracle clause modeled/inert/deferred -- is covered by coverage(partial hard-stop) + bracket-note deferrals + viewer oracle cross-check + audit_card_fields oracle-diff. A dedicated ledger is deferred (high per-card cost, marginal added rigor).
- claude_sweep recorded at commit 443abe115 (HEAD 350ef3d77b29); re-run if play changed since (play_invariants + smoke digests track play live).

<!-- verify_deck:end -->
