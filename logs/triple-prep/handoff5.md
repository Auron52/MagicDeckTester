# Triple Triad -- handoff 5 (Claude subagent, 2026-12-13 ~18:40 UTC)

Read first: this file, then `logs/triple-prep/progress5.md` (details of this session), then handoff4 only if needed.
Worktree `/workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex`, branch `wip/triple-triad-codex`
(HEAD = 80ca1cc93 src + docs). S = `/workspaces/MagicDeckTester/build/scratch/claude-triple-fold` (this session's
files in `S/rb/`).

## Done

- **Binaries** (all on the build volume):
  - `S/mtg-T-rebased`: Triple-only, src of 62cb797df.
  - `S/mtg-G-rebased`: general fix, src of 80ca1cc93 = HEAD.
  - `S/mtg-O-787557d3`: origin base 787557d36, built in the scratch worktree `.claude/worktrees/triple-origin-base`
    (now used by the bisect).
  - `S/mtg-B0-47aa5bf6`: old base 47aa5bf61. It is a copy of orchard-pretap's Release build, whose src tree equals
    47aa5bf61:src.
  - `S/mtg-test-G`: the HEAD unit binary.
- **check_gt_logs.py**: 1762 consistent, 0 STALE, 0 missing.
- **Unit**: `scripts/unit_par.sh S/mtg-test-G` gives 5186 / 5186 PASS. That covers the test_known_library and
  test_brainstorm updates.
- **Identity run**: T binary, `MTG_PGO=0 MTG_BIN=S/mtg-T-rebased regression.sh --both` in one pooled batch, NO
  accept. Results are saved in `S/rb/bothT-save/` (logs + results), with the log at `S/rb/bothT.log` and the batch
  log at `S/rb/bothT-batch.log`.
  - Keys: 739 PASS, 58 FAIL, 0 new.
  - Scenarios: PASS (scen.rc 0).
  - Reference replays: 472 ok, 619 repaired, 1 beaten. There were 0 play-drift, 0 shuffle-dead, 0 board-diverged and
    0 enum-gap. Suboptimal require-beat: 2 of 2 beaten.
  - Audit, smoke tier: searched rows 3 slower / 2 faster, 109 play-changed; d0 rows 9 slower / 16 faster, 347
    play-changed.
  - Audit, regression tier: searched rows 3 slower / 4 faster, 223 play-changed; d0 rows 12 slower / 5 faster, 360
    play-changed.
- **ATTRIBUTION: the movement is TRIPLE-CAUSED.** The origin binary reproduces GT on all 15 moved d0 rows. So the
  rebase base is clean, and the movement comes from our squash. This is the "non-Triple movement = defect" case.
- **Aura change (AuraSpellCastLegal via LegalEnchantTargets)**: rules-correct (CR 303.4a: an Aura spell targets
  what it will enchant; CR 601.2c: with no legal target it cannot be cast). No moved deck holds an Aura, so it
  causes NONE of the movement. No split is needed on that evidence. It does also change land Auras with an explicit
  target, which are now validated through the land arm.
- `scryfall_reference.json`: the squash rewrote 711 lines, replacing em-dashes with `—` escapes. It is a
  reference file that the engine does not read, so this is cosmetic. `cards.json` is NOT re-dumped. Its semantic
  changes vs origin are Marsh Flats and Verdant Catacombs (template basic_land -> custom, plus land_search_* params),
  Arbor Elf (untap_target_land, Forest), and the new cards Congregation at Dawn, One with the Multiverse, Platinum
  Emperion and Triple Triad. The engine reads cards.json at RUNTIME from the cwd (`--cards-json` overrides it).

### Movement table (T vs origin GT; FAIL keys per deck, all digest moves)

edf 9 (+edf2hg 1), walls 7 (+walls2hg 2), merfolkturns 7 (+2hg 1), fivecolour 7 (+2hg 3), extraturns 7 (+2hg 2),
dragonstorm 3, donate 3 (+2hg 1), mill 2 (+mill2hg 2), sea 1.

Games that moved a full turn, all slower except where noted:

| Game | Turns |
|---|---|
| mill_smoke_d5_s1001 gi3 | 5->6 |
| mill_smoke_d3_s1001 gi3 | 5->6 |
| mill2hg_smoke_d5_s1001 gi3 | 5->6 |
| extraturns_regression_d5_s3003 gi41 | 5->6 |
| fivecolour_regression_d5_s3003 gi184 | 4->5 |
| walls_regression_d5_s3003 gi111 | 4->5 |
| edf_smoke_d0_s1001 gi692 | 7->8 |

For the remaining faster/slower games, see the audit in `S/rb/bothT.log`.

Single-game diffs, origin vs T:

| Game | What changed |
|---|---|
| Mill d5 gi3 (seed 1004, `--budget-ms 20`, profile) | T plays Polluted Delta BEFORE Ruin Crab + Hedron Crab and loses the landfall mills. Origin casts the crabs first. |
| Five Colour d0 (seed 1006 gi5) | T holds Scalding Tarn and cracks it after Oko. Origin cracks it on the land drop. The final board is the same. |
| Merfolk Turns d0 (seed 1010 gi9) | T logs an extra Merfolk Sovereign activation. |
| Extra Turns d0 (seed 1004 gi3) | Origin casts Walk the Aeons twice; T casts it once and taps differently. |

The tool for these diffs is `S/rb/d0diff.sh <tag> "<Deck>/<Deck>" <seed> <gi>`.

### Bisect (pre-rebase history, which reproduces the movement exactly)

Commits: `S/rb/bisect_commits.txt`. Line 1 is the base 47aa5bf61, lines 2-80 are the 79 src commits of
47aa5bf61..a98897d46, and line 80 = a98897d46 (= S/mtg-A-tripleonly). Old base -> a98897d46 moves the same games
per row as O -> T. Donate is the exception: the old base predates Donate support, so it reads 999/1000 vs O. Use
Donate only within the history.

The script is `S/rb/bisect_run.sh <idx...>`.
- It runs under the box lock and builds in `.claude/worktrees/triple-origin-base`. The build is skipped when
  `S/rb/bis/<idx>/mtg` exists.
- It runs the moved d0 rows `S/rb/d0fail.json` from THIS worktree with that commit's cards.json.
- Output goes to `S/rb/bis/<idx>/`, with progress in `S/rb/bisect.log`. Compare two points with
  `S/rb/bcmp.sh S/rb/bis/<a> S/rb/bis/<b>`.

Done points: 1 10 20 30 40 60 80. The groups found so far:

| Interval | Decks that move | Notes |
|---|---|---|
| 1-10 | donate, fivecolour, sea, walls | idx 10 = afcf7b3df "WIP Triple: preserve legal land costs and add lazy ordered-choice traversal". That commit introduced `FetchEntryCallbacksAllowCollapse` (SpellEffects.h ~14402): a fetch collapses only when no landfall / subtype-enter-draw / gy-landfall watcher is present AND every own permanent has a card definition, so a defless Elk blocks it. idx 9 is not yet run, so idx 10 is not yet confirmed as the sole cause. |
| 20-30 | dragonstorm (1 game per row), merfolkturns | |
| 30-40 | nothing | |
| 40-60 | edf, extraturns | idx 50 was building when I stopped. Candidate: idx 51 fff1855a5 "Validate live mandatory cast victims before mana payment" (Walk the Aeons buyback sacrifices Islands). |
| 60-80 | nothing | |

Mill is not in the d0 rows (it has no d0 row that moved). Attribute it by a searched single-game repro at the found
commits. The likely candidate is the same fetch-collapse rule, since Polluted Delta enters before the crabs with
landfall watchers present.

## Running jobs (ALL die when this agent stops -- relaunch them)

- The bisect (PIDs 3681193 / 3699512) was on idx 50, then 70. It DIES with this agent. Relaunch it from the parent's
  own background task. Idx 70 is unnecessary because 60-80 is clean.
  `bash S/rb/bisect_run.sh 50 9 25 35 45 55 > S/rb/bisect.out 2>&1`
  There is no DONE marker per point. Watch for the `BISECT_DONE` line in `S/rb/bisect.log`. Each point takes ~8.5 min
  under the lock. Then refine each interval to a single commit: 21-30 for dragonstorm/merfolk (split them if they
  differ), and 41-60 for edf/extraturns. Run idx 9 to confirm idx 10 alone for group 1-10.

## Remaining, in order

1. Finish the bisect. Attribute every moved deck to a single Triple commit and name its mechanism (the diff in that
   commit). For each one, decide which of the following it is:
   (a) a Triple-scoped change leaking into other decks. This is a DEFECT: re-gate it to Triple only, e.g. on
       `triad_rules_observable` / the provider.
   (b) a genuine GENERAL rules correction. Split it out of the 62cb797df squash into its own commit placed BEFORE the
       Triple commit, with its own per-deck measurement, so it can land as a general fix. This is the same treatment
       the brief ordered for the Aura change.
   The fetch collapse (idx 10) looks like (b) with an over-conservative arm (`d == nullptr` blocks the collapse for
   defless tokens / Elk), so check it with `.claude/skills/mtg-rules.md`. The Mill slower game (landfall crabs lose
   mills because the land comes first) needs explaining. It may be the search failing to find "crabs first" once the
   fetch becomes a real battlefield entry. That would be a search/completeness defect, not a rules one.
   After the fixes, re-run the identity smoke on the Triple-only commit. The target is that every non-Triple key
   PASSES (or every move is attributed to a split-out general commit).
2. General-fix movement (handoff4 step 4): ONE pooled smoke+regression run of S/mtg-G-rebased (rebuilt after step 1),
   NO accept. The comparison baseline is the T run saved in `S/rb/bothT-save/` (rebuild T too if step 1 changes it).
   Compare per deck: digests/.wins, and units + wall per job from each batch.log. Use
   `S/rb/both_run2.sh <tag> <bin>`, which saves to `S/rb/<tag>-save`. It takes the lock when free and holds it until
   the run ends.
3. Scenarios: they passed in the identity run (no separate step needed unless the code changes). Then the 8-game
   check: `--games 8` d5 b20 `--threads 2` on Triple, in the lane. Then `MTG_PB_LAZY_CANDS_VERIFY=1` to completion:
   `S/verify.sh <bin> vlazy 2 <cap> MTG_PB_LAZY_CANDS_VERIFY=1`, with RSS cap 16-20 on a quiet box (`free -g` first).
4. Stage 4:
   - `python3 scripts/analyze_deck.py "decks/Triple Triad/Triple Triad.cod" --no-rebuild` per
     `.claude/skills/analyze-deck.md` (it writes the baseline profile; the cost diagnostic runs pooled at play
     settings).
   - `python3 scripts/provider_audit.py --check`.
   - `python3 scripts/suite_gate.py --cost "decks/Triple Triad"`, which must be <= 3x Hinata. If it is over, the next
     goal is tractability, not exemption.
   - Report all the numbers.
5. Update `docs/design/analysis-Triple Triad.md` and push wip/triple-triad-codex.

Box notes: the lane was jammed for long stretches. When the lock holder is a single d8 b0 tail, CLAUDE.md allows
starting the next big run (I did so once for the identity run, with 16 GB free, and took the lock when it freed).
The scratch worktree `.claude/worktrees/triple-origin-base` is detached and owned by this work. Remove it later only
via `scripts/safe_worktree_remove.sh`.

## Rules and rulings (verbatim from the brief)

- "These are settled: do not raise them as questions. The squash rebase is fine (the backup ref exists).
  MTG_PREP_EMIT_CUT is the sanctioned re-pricing shape. Whether the general fix lands with Triple or separately is
  the parent's call, made after step 4."
- "Any movement that is Triple-caused on a non-Triple deck is a defect to find before going on."
- "In particular, the squash includes a GENERAL rules change to AuraSpellCastLegal: an Aura with no target named is
  castable only when a legal host exists (CR 601.2c). If it moves any Aura deck, split it out of the Triple squash
  into its own commit placed before the Triple commit, with its own per-deck measurement, so it can land as a
  general rules fix. Check the change against .claude/skills/mtg-rules.md."
- "If keys fail, first smoke origin's own binary, as the handoff says: origin's src moved after its last GT accept."
- "Never wrap any command in a timeout."
- "One big process at a time, under flock build/scratch/claude_box.lock; two other agents share the box. Small work
  goes through `bash scripts/box_lane.sh --slots <=2 -- <cmd>`, and never hold a slot while idle. MTG_RSS_CAP_GB is
  at most 20."
- "Pool runs into one `mtg --batch`."
- "No greedy pick inside the search window. "Do nothing" must always remain an option."
- "Sound folds default ON. Lossy narrowing defaults OFF and is USER-owned."
- "Never accept GT."
- "Never push the shared branch, and never use push_queue.py: the parent lands. Push only wip/triple-triad-codex."
- "Never json.dumps cards.json."
- "Never touch Codex PID 2688203 or the stopped Coin launchers 2760531, 2761584, 2775190 and 2805337."
- "Never touch the PRIMARY checkout /workspaces/MagicDeckTester's branch or files."
- "Launch jobs from your own background tasks, with PID- or marker-keyed waiters (one per job, never pgrep -f)."
- "Use an RSS cap of 16-20 on a quiet box, and check `free -g`." (LAZY_CANDS_VERIFY)
- "`python3 scripts/suite_gate.py --cost "decks/Triple Triad"`, which must be at most 3x Hinata. If it is over, the
  next goal is tractability, not exemption."
- HANDOFF RULE: at ~250K context, finish the current step, commit, and write the next handoff file. It must give
  done (hashes), remaining in order, every rule verbatim, running jobs with RELAUNCH commands, and measurements.
  Push it, stop with a short report, and never exceed 400K.
- From handoff4 (still standing): "Do not commit test/ref_bench.json, build.lock, run4.pid, or PRIMARY's untracked
  decks/Triple Triad/." "Keep the Triple-only commits BEFORE the general budget-scope fix 2b908f8fc, so the two can
  land separately." "For test/regression_gt.txt and gt_logs, never hand-merge numbers."

## Open USER questions (carried; none new from this session)

- MTG_PREP_EMIT_CUT changes Triple's budgeted play (re-pricing; inert at unlimited). It is structurally Triple-only.
- The general budget-scope fix (80ca1cc93): land it with the Triple work or separately? The numbers are owed (step 2).
