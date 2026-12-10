# Donate keep buckets / control prune: HANDOFF 3 (2026-12-10 ~10:15 UTC), for a Codex agent

You start with no context. Read, in this order:
1. This file.
2. `docs/design/donate-keep-buckets.md`: the spec, with sections 1-9 and every USER ruling verbatim.
3. `logs/donate/buckets-handoff2.md`: the previous handoff. This file supersedes it, but it has more detail on ab2.
4. `CLAUDE.md` hard rules. The ones that bite here:
   - no greedy pick inside the search window (a provider may only RESTRICT or ORDER options);
   - the idle pass is always available;
   - completeness at unlimited budget;
   - no unbudgeted-only gates;
   - pooled `mtg --batch` only;
   - no timeouts;
   - build only with `./build.sh`;
   - never edit a running script, nor a header mid-build.

   Also read `.claude/skills/coding-conventions.md` before touching flags and `.claude/skills/mtg-rules.md` before touching rules logic.

## Where things are

- Worktree: `/workspaces/MagicDeckTester2/.claude/worktrees/donate-buckets`, branch `donate-buckets`. It is local only. **NEVER push.**
  Its `build/` is a symlink to `/workspaces/MagicDeckTester2/build/wt/donate-buckets`.
- Scratch: `S=/workspaces/MagicDeckTester2/build/wt/donate-buckets/scratch/claude-donate-buckets`. Summaries go to the worktree's `logs/donate/`.
- A perf agent works in worktree `.claude/worktrees/donate`, branch `donate-analysis`, and may add commits.
  Before the joint measurement (task E), rebase onto the latest `donate-analysis`. Rebase, never merge. Verify the rebase by diffing the patch diffs: `git diff <old-base> <old-HEAD>` vs `git diff donate-analysis HEAD`, comparing only the +/- lines.
- **RESOURCES (USER): Donate gets 6 threads in total, and the perf agent holds 4. So use at most 2 threads for engine runs AND builds combined.**
  - Build with `MTG_BUILD_JOBS=2 ./build.sh release`. For unit tests add `-- --target mtg-test`. `./build.sh -- -jN` does NOT cap.
  - Run batches with `--threads 2`.
  - While rc1 runs, it holds both threads. Do not build or run anything until it finishes.
- Never touch the primary checkout or any play viewer.
- Wait on long runs with a PID or DONE-marker waiter. Never use `pgrep -f`, never use a timeout, and never kill another session's processes.

## Done (commits; NOTE that ALL hashes changed in this session's rebase)

This session (agent 3) rebased `donate-buckets` onto `donate-analysis` 6f743de55. That base includes 733ed98b6: the perf agent's WIP `MTG_XTURN_M2_FOLD` "serving" form, which is NOT yet validated by them.
- One conflict, in `src/ai/HeuristicArm.h`: kept donate-analysis's `XTURN_M2_FOLD` line and put our Donate slots after it.
- Rebase verified: the patch diffs are identical (pre `git diff 6d01f8aeb a38d78c38` vs post `git diff donate-analysis HEAD`, +/- lines, `diff` rc=0).

| new hash | old hash | what |
|---|---|---|
| b765afab0 | 7d595b14b | keep buckets + control prune. All levers DEFAULT OFF, as per-job heurarm slots. Built and unit-tested pre-rebase. |
| 586e0d682, 950c1f20b | f3fcc6110, efc8d22df | spec commits |
| **42ecbdf1c** | **99a0fcdb2** | **WIP, STILL UNBUILT AND UNTESTED**: `MTG_DONATE_FETCH_FIRST` (DEFAULT OFF), `MTG_DONATE_ILLUSIONS_PAY` (DEFAULT ON), `MTG_DONATE_ILLUSIONS_DECLINE_FIRST` (DEFAULT OFF), the new hooks `DecisionProvider::EchoInvertRestrictLive` / `EchoInvertOffered`, and `EchoInvertAllowedMask` in TurnSolver.cpp. Unit tests are appended to `test/unit/test_donate_buckets.cpp`. |
| c537c0611 | a38d78c38 | handoff 2 |

I read the WIP source for errors without compiling it. Everything it uses exists: `Permanent::age_counters`, `CardParams::cumulative_upkeep_cost`, `HasUpkeepSacUnlessPay`, `IsPendingEchoObligation` (always pending for a repeating cumulative upkeep), `ResolveProvider`, `Action::def`.

The ordinal mapping matches the upkeep walk: pending obligations in battlefield order, then the plan's casts. The age is `age_counters + 1` for battlefield obligations and 1 for a fresh cast.

The last build in this worktree is from 2026-12-09 23:56. It predates both rebases, so expect a near-full rebuild: DecisionProvider.h and HeuristicArm.h both changed.

## Remaining, in order

1. **Build** 42ecbdf1c, i.e. HEAD, ONLY after rc1 finishes: `MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-test`, then `MTG_BUILD_JOBS=2 ./build.sh release`. Fix compile errors.
   - Run the unit tests: `build/Release/mtg-test -tc="Donate*"`, then the whole target.
   - Run `test/scenarios.sh`.
   - `ILLUSIONS_PAY` is DEFAULT ON, so it moves Donate play. That is a play change; accept GT only through the normal flow.
   - Commit as a non-WIP commit, or amend.
2. **Finish task A** (rc1 analysis, below). Classify every slower game.
   - USER adoption bar for a lossy prune: *"if a prune is providing better quality overall, not cutting off lines that we cannot immediately recognize as clairvoyance and presumably helping performance then we can adopt it."*
   - A game a bigger budget does not recover gets the known-top blind verdict.
   - If it is not clairvoyance, root-cause it: find the first decision where the arms diverge (single games with `--log-dir`; repro lines are in `m.err`) and name the bucket rule. Then AMEND the rule; do not drop the lever.
   - Adopt (default ON, one commit each, numbers in the message) what passes. The control prune (P) is the USER's own ruling.
3. **USER's non-clairvoyant put-back test.**
   - Arms: `MTG_DONATE_PUTBACK_BUCKETS` on vs off, both on top of prune + buckets.
   - Use the known-library-top blind: manifest `"blind_salt": k` per job, several salts per game. It hides only the unknown library and keeps the seen top. See `blindsearch` in `src/ai/AIEngine.cpp` ~1990. The put-back pair / Ponder order are re-chosen at the real resolution by the blind chooser.
   - Held-out seeds, d3 and d5, ONE pooled batch.
   - Read every game where the put-back or Dig take looks wrong or comes out slower. Amend the bucket rule and re-measure.
   - Set it default ON when it is better or equal under the blind and cheaper, with no unexplained slower game.
   - REPORT every bucket-rule amendment to the USER: they are the USER's heuristic.
4. Measure `MTG_DONATE_FETCH_FIRST` and `MTG_DONATE_ILLUSIONS_PAY`. ILLUSIONS_PAY stays default ON unless it measures worse. Fold both into one pooled batch with task 3 or 5.
5. **Task E**: one pooled joint held-out measurement on the rebased binary, with FRESH seeds (e.g. 8008; not 7007 or 2002, which chose the adoption), at d3 b10 and d5 b20.
   - Arms: base (all Donate levers off) and the adopted set. Optionally add the 5/6 variants and the put-back blind pair if they were not already measured.
   - Generator: `$S/mkE.py out.json '<adopted flags json>' <seed> <games>`.
   - Compare: `python3 $S/cmpE.py <m.err> adopt:base,...`.
   - Per-game results come from the `SLOW-GAME ... job=<name> gi= wt= units=` lines (every game prints one).
6. Update the spec (section 8 results; the slower-game classification) and `logs/donate/buckets-status.md`. Commit.

Run a batch:
`setsid nohup <bin> --batch m.json --threads 2 > m.out 2> m.err & echo $! > m.pid`, then `touch DONE` from a wrapper.
For an example, see how rc1 was launched: `$S/rc1/` (`m.json`, `m.pid`).

## Running job (agent 2's own probe; let it finish)

- **rc1**: bash 3876961, mtg **3876962**, binary `$S/mtg.ab2` (the PRE-rebase ab2 binary). Started 08:18 UTC.
- Manifest `$S/rc1/m.json` (generator `$S/mkrc.py`). Per-game lines are in `$S/rc1/m.err`; per-job lines are in `$S/rc1/m.out`. DONE marker: `$S/rc1/DONE`.
- Contents: 31 recovery jobs at 10x budget (`rc_<arm>_<set><gi>_d<D>_b<B>`, d3 b100 / d5 b200), then 96 known-top blind jobs (`bl_<arm>_<set><gi>_d3_s<salt>`, d3 b10, salts 0-5).
- Progress: 57/127 games at 10:13 UTC. The blind games take ~60-100 s each, so expect ~11:30 UTC.
- Seeds: held-out (`ho`) uses seed 7007+gi with game_index gi; train (`tr`) uses 2002+gi.

## Measurements so far

ab2 final (per-game lists: `logs/donate/ab2-final.txt`; all 420 games won). Held-out s7007 x25, train s2002 x10, d3 b10 / d5 b20, no profile:

| arm | ho d3 avg / units xA | ho d5 avg / units xA | tr d3 | tr d5 |
|---|---|---|---|---|
| A base | 5.520 / 1.00 | 5.400 / 1.00 | 5.500 | 5.500 |
| P prune | 5.400 / 0.70 | 5.320 / 0.68 | 5.400 (0.70) | 5.400 (0.67) |
| B buckets | 5.320 / 0.68 | 5.360 / 0.74 | 5.400 (1.01) | 5.400 (0.96) |
| PB | 5.400 / 0.52 | 5.320 / 0.51 | 5.500 (0.76) | 5.500 (0.70) |
| PBO (ordering only, `MTG_DONATE_BUCKET_RESTRICT=0`) | 5.400 / 0.75 | 5.240 / 0.75 | 5.500 (0.85) | 5.500 (0.83) |
| PBT (+put-back) | 5.280 / 0.49 | 5.240 / 0.46 | 5.500 (0.70) | 5.500 (0.66) |

Arm flags: P = `MTG_DONATE_CONTROL_PRUNE`; PB = P + `MTG_DONATE_KEEP_BUCKETS`; PBO = PB + `MTG_DONATE_BUCKET_RESTRICT=false`; PBT = PB + `MTG_DONATE_PUTBACK_BUCKETS`.

Slower games vs A in ab2:
- P: ho gi24 (6->7 at d3 and d5).
- Bucket arms:
  - tr gi0 (5->6 in all bucket arms, both depths);
  - ho gi18 (PB/PBO/PBT d3 7->8, d5 6->7; B d5 6->8);
  - ho gi23 (B, PB 5->6; PBO d3 5->7).

**rc1 recovery at 10x budget (win turn; units in parentheses):**

| game | A | P | PB | PBO | PBT |
|---|---|---|---|---|---|
| ho gi18 d3 b100 | 5 (3.5M) | 5 (1.1M) | 6 (8.2M) | 7 (9.8M) | 6 (8.1M) |
| ho gi18 d5 b200 | 5 (3.9M) | 5 (1.3M) | 6 (11.4M) | 6 (13.5M) | 6 (13.9M) |
| ho gi23 d3 / d5 | 5 / 5 | 5 / 5 | 5 / 5 | 5 / -- | -- |
| ho gi24 d3 b100 | 7 | 6 | -- | -- | -- |
| ho gi24 d5 b200 | 7 | 6 | -- | -- | -- |
| tr gi0 d3 b100 | 5 (835K) | 5 (504K) | 6 (261K) | 6 (271K) | 6 (242K) |
| tr gi0 d5 b200 | 5 (1.19M) | 5 (796K) | 6 (71K) | 6 (82K) | 6 (80K) |

Readings:
- **P is clean.** gi24 is P's only slower game, and at 10x P wins it a turn FASTER than A (6 vs 7). gi18/gi23 are fine. So P meets the bar: faster overall, 0.68-0.70x units, and its slower game recovers. **Adopt P (MTG_DONATE_CONTROL_PRUNE default ON) once the build/tests pass.**
- **gi23 recovers** for every bucket arm at 10x.
- **The bucket arms are NOT recovered on ho gi18 or tr gi0 by budget.** On tr gi0 the bucket arms use 10-17x FEWER units than A at d5 b200 and still lose a turn. Under 10x budget that means a whole line is unreachable: a RESTRICTION removed it. The bucket choice is the likely culprit: Ponder's single disposition, Preordain's firm verdict, or the one-candidate cleanup discard. But PBO (ordering only, nothing removed) is also 6, so check the order-only path too. That suggests the Ponder/Preordain default the search then follows, or the PUTBACK-independent shed order.
- **tr gi0 is the cheapest root-cause target** (PB d5 b200 = 71K units, ~6 s).
  - Repro: `<bin> decks/Donate/Donate.cod --games 1 --seed 2002 --game-index 0 --depth 5 --budget-ms 20 --threads 1 --log-dir <dir>`, with env `MTG_DONATE_CONTROL_PRUNE=1 MTG_DONATE_KEEP_BUCKETS=1` vs only `MTG_DONATE_CONTROL_PRUNE=1`.
  - Diff the two game logs to find the first divergent Ponder / Preordain / discard decision.

**THE OPEN GAME-18 QUESTION (ho gi18, seed 7025, game_index 18).**
- The bucket arms are a turn slower even at 10x budget: 6 vs A/P 5 at d5; 6-7 vs 5 at d3. Yet they spend MORE units than A (8-14M vs 3.5-3.9M).
- The rc1 blind ensemble (d3 b10, salts 0-5) is partly in. In order s0..s5, wt=-1 means no win within the turn horizon:
  - A: 5, -1, -1, -1, -1, -1
  - P: -1, 8, -1, 5, -1, 6
  - PB: -1, 8, -1, -1, 7, -1
  - PBO: 5, 8, 7, 5, -1, -1
  - PBT: -1, -1 (s2-s5 pending)
- So under the blind, gi18 is a near-unwinnable game for EVERY arm, A included (A: 5/6 salts no-win). The clairvoyant win-5 lines of A and P look like they read the library order, which points toward clairvoyance.
- But A's 5/6 no-wins under blind are themselves suspicious: a goldfish Donate game rarely goes past the horizon. **Check whether the blind machinery has a Donate-specific defect** (e.g. a re-solved breakpoint or the blind chooser mishandling Brainstorm/Ponder) before you lean on this verdict. `MTG_SEARCH_BLIND_NOOP=1` (diagnostic) runs the machinery with nothing blinded; its result should match clairvoyant play.
- Then root-cause the first divergent bucket decision of PB vs P at clairvoyant d5 b20 and decide whether it is a bucket-rule defect (amend it) or a clairvoyant line the bucket order cannot see.
- Do the same comparison for tr gi0 when its blind jobs land (`bl_*_tr0_*`). Those, plus the ho23/ho24 blind jobs, are still pending in rc1.

Analysis tool for rc1: `python3 $S/cmp.py` / `cmp2.py` exist for the ab2 naming. For rc1, just parse the `SLOW-GAME` lines:
`grep SLOW-GAME $S/rc1/m.err | sed -E 's/.*job=(\S+) gi=([0-9]+) wt=(-?[0-9]+) units=([0-9]+).*/\1 wt=\3 u=\4/' | sort`.

## Code facts learned (agent 3, read-only)

- The ranking is `donatebuckets::DonateBucketRank` (DecisionProviders.cpp ~81680). Its consumers are around ~81880-82000:
  - `TopDispositionPick` (Ponder keep-or-shuffle / Preordain keep set);
  - `ReorderSingleCandidate`;
  - `ScryVerdict` / `ScryKeptOrder`;
  - `PutBackRanking` / `LookTakeRanking` (PUTBACK lever);
  - `CleanupDiscardShedOrder`.
- **Ponder keeps whenever ANY looked card fills a non-fodder bucket.** A looked cantrip always does: the cantrip bucket is uncapped. So does any looked land while lands (bf + hand) < 5, because bucket 7 also counts as "filling". In practice Ponder almost never shuffles under the buckets, and with RESTRICT on the shuffle option is not offered at all. **This is a prime suspect for the tr0/gi18 losses.** The spec's text, "keep the top three ... if any fills an open bucket", was implemented literally. If this is the cause, the amendment (e.g. count only buckets 1-3 / 5-6 as "open" for the Ponder keep test, or offer both dispositions) is a bucket-rule change that must be reported to the USER.
- The Illusions decline prune needs no Puca exception: the Puca exchange resolves before echo obligations in both worlds.

## USER rulings (verbatim)

- 2026-12-09 ~22:10 (buckets / control prune): the full text is in the spec under "USER ruling (verbatim, 2026-12-09 ~22:10 UTC)". Reproduced here:
  > We can heuristically prune a lot of the control spells in donate, though Toxic Deluge and Innocent Blood should be
  > available when we have an Abyssal Persecutor out. For Ponder and Preordain we should make a discard heuristic and
  > then use what we keep there to inform it. The Heuristic is pretty simple: Keep Illusions of Grandeur (Abyssal
  > Persecutor backup) + Donate (Puca's Mischief backup if the opponent has targets), lands to get to 5 followed by
  > cantrips. For the cantrips keeping one delve spell is a good idea as long as we can drop a number of spells.
  > Arguably we could keep a kill spell as well if we are relying on or have an Abyssal Persecutor out. So with the
  > cantrips we would attempt to have the discussed cards in hand, particularly trying to get Illusions. If we are
  > lacking in these pieces we would prioritize cantrips over lands beyond the next 2, since we are highly likely to draw
  > them later.
- 2026-12-09 ~22:30 fetch lands: *"Fetch lands would be preferable if handled right because they allow us to ditch
  unimportant cards we viewed with Brainstorm or Ponder and also are good Dredge fodder."* / *"Sorry yes, I meant
  delve."* / *"I don't think we need to hold fetches in this deck as there is no landfall. We just might want to play the
  land after brainstorm or ponder."*
- 2026-12-10 ~06:30 Illusions upkeep: *"As a side note, we can heurisitically prune our payment. We need to pay it unless
  we can change control of it using something like Puca's Mischief."* / *"(change control of it before the sacrifice
  would happen that is)"* / *"I mean realistically its true that you could just lose the 20 life, but that is always
  going to be dominated by not playing it when we did in a goldfish scenario."* / *"Yeah, I don't expect it to matter
  much, but if the delve does matter at all I would at least prune doing this with our only copy of Illusions and only
  consider it for the first turn."*
- 2026-12-10 put-back / take: *"Yes, Brainstorm put-back and Dig Through Time would be best taking advantage of the
  discard buckets. We should test it non-clairvoyantly, though, and address any issues we run into."*
  - The parent's instructions with it: use the known-library-top blind; pair PUTBACK on vs off, both on top of the adopted prune + buckets, on held-out seeds at d3 and d5, in ONE pooled batch at 2 threads.
  - Read every game where the put-back or take looks wrong or is slower, name the bucket rule, and AMEND it. Do not drop the lever.
  - Default ON once it is better or equal under the blind and cheaper, with no unexplained slower game.
  - REPORT every amendment.
- Standing adoption ruling: *"if a prune is providing better quality overall, not cutting off lines that we cannot
  immediately recognize as clairvoyance and presumably helping performance then we can adopt it"*.
- Resources: *Donate gets 6 threads in total; a perf agent holds 4* -> 2 threads for runs AND builds. Never push. Never touch the primary checkout or a viewer.
- Context rule (USER, `CLAUDE.md`): past ~250K context, finish the step, commit, write a handoff, and stop. Stop between 250K and 350K; never exceed 400K.

## Open USER questions (none yet with data in)

None yet. Once the bucket-rule root cause is found, any amendment (e.g. the Ponder keep test above) is a change to the USER's heuristic: report it with its numbers.
