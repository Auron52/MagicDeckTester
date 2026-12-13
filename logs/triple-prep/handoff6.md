# Triple Triad -- handoff 6 (Claude agent #6, 2026-12-13 ~20:45 UTC)

Read first: this file, then `logs/triple-prep/progress6.md` (attribution table and proof). Read handoff5 only if you
need it.

- Worktree: `/workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex`
- Branch: `wip/triple-triad-codex`, pushed (force-with-lease over 0dc5c7f1c)
- S = `/workspaces/MagicDeckTester/build/scratch/claude-triple-fold` (this session's files are in `S/rb/`)

## Done

- **Attribution is complete.** Every non-Triple move traces to one commit (table in progress6.md). The fix for each:
  - **(a) Triple-scoped leak, re-gated.** afcf7b3df `FetchEntryCallbacksAllowCollapse` held the fetch on any
    landfall board. That moved walls, sea, donate and fivecolour, plus the searched games mill gi3, walls gi111 and
    fivecolour gi184. It now returns true when `!deck_has_static_life_locks`, and the stamp (GoldFishRunner
    StampDeckTraits) now includes `controller_life_cant_change`. The landfall unit test is split into a no-lock case
    (collapse, as in origin) and a lock case (held entry).
  - **(b) General fixes, split into commits BEFORE the Triple commit:**

    | Commit | Change | Deck it moves | Measurement |
    |---|---|---|---|
    | C1 `1ad5385c4` | Walk buyback / sac-land / sac-creature victims checked before mana (CR 601.2h; the old code paid for phantom casts) | extraturns | d0 smoke faster 7 / slower 0 / newloss 2, wins 958->958. d0 regression faster 1 / slower 1 / newloss 4, wins 960->957. Searched gi41 s3003 b20 T5->T6, RECOVERS to T5 at d8 b0. |
    | C2 `651a6de4d` | AuraSpellCastLegal for every Aura, land Auras and unset host included (CR 303.4a, 601.2c) | edf | d0 smoke faster 1 / slower 1 (gi692 7->8), regression faster 1. The mechanism: a 2nd Trace of Abundance pinned to a land the 1st Trace shrouded. |
    | C3 `1f7ed019d` | `TopSpellNewlyPlayable` re-decision (the spell twin of Courser) | merfolkturns | d0 smoke faster 5 / slower 3, regression faster 2 / slower 3, wins unchanged. Slower d0 gi146: after the re-decision, the depth-0 runner taps Tidal Warrior, so it does not attack. |
    | C4 `2ca412308` | Marsh Flats and Verdant Catacombs templates -> battlefield fetch | none on the d0 rows | |
    | C5 `5156a2bd3` | Splice excludes staged (Apex exile) copies (CR 702.47a) | dragonstorm | 1 game per d0 row, same win turn |

- **Proof** (d0 rows `S/rb/d0fail.json`):
  - GEN5 = origin + C1..C5 (`S/mtg-GEN5`, cards `S/rb/cards-G4.json`) is game-identical to T' (`S/mtg-Tp1`) on all
    15 moved rows.
  - O vs T' moves only edf, extraturns, merfolkturns and dragonstorm.
  - T' searched games: mill gi3 T5, walls gi111 T4, fivecolour gi184 T4, all equal to origin.
- **History:**

  | Commit | Contents |
  |---|---|
  | `787557d36` | origin |
  | C1..C5 | the five general fixes above |
  | `58e1eb95a` | Triple squash + fixup + the C1/C2 unit tests |
  | `724a37eaf` | the general budget-scope fix (was 80ca1cc93) |
  | then | the docs commits |
  | then | progress6 / handoff6 |

  - Backup of the pre-split tip: `backup/triple-pre-split-0dc5c7f1c-fixup` (pushed).
  - Rewrite script: `S/rb/rewrite.sh` (plumbing). `HEAD:src == 724a37eaf:src`.
- **CI:** run 49158860520 (Windows) for the force-push. It was in progress at 20:45. Check it:
  `gh run view 49158860520`.

## Running (detached, survives the agent): `S/rb/chain6.sh`, PID 3763322 (PID file `S/rb/chain6.pid`)

20:33 UTC: the first identity run died in its `mtg-regression-test` build. The cause was a 9p read ENOMEM on
SpellEffects.h ("Cannot allocate memory"): transient, not a code error. Its log was saved as
`S/rb/bothTp1.enomem.log`. I reset the markers and relaunched the chain at 20:34. Its first stage waits for the box
lock, then reruns the identity.

Its stages write marker lines to `S/rb/bisect.log`. The last marker is `CHAIN6_DONE`. If it died, relaunch it with
the command below. Done stages are skipped.
`setsid bash S/rb/chain6.sh > S/rb/chain6.out 2>&1 < /dev/null &` (the real PID is the child; find it with
`ps -eo pid,args | grep chain6.sh`).

1. **Identity run of T'**: `both_run2.sh bothTp1 S/mtg-Tp1`, started 20:19. Its PID is in `S/rb/bothTp1.pid`. It
   writes `S/rb/bothTp1.DONE`, the log `S/rb/bothTp1.log` and the save dir `S/rb/bothTp1-save/`. It takes ~65 min.
   The chain relaunches it if it died without DONE.
2. **GEN5 subset** (`S/rb/subset_gen.sh`): reruns every non-Triple FAIL key of bothTp1 with GEN5. Output goes to
   `S/rb/subGEN5/`, the log to `S/rb/subGEN5.log`, and the marker is `SUBSET_DONE keys=N differing=D`.
   - Target: D = 0. That means every non-Triple move is a split-out general commit.
   - Scenario FAIL keys are not in the manifest and print as "missing". Check those by hand.
   - If D > 0, first rerun the same subset with S/mtg-Tp1 as a determinism control.
3. **G' build** (`S/mtg-Gp` from 724a37eaf), then **G' smoke+regression**: `both_run2.sh bothGp`, which writes
   `S/rb/bothGp.DONE` and `S/rb/bothGp-save/`. That run is handoff step 2, the general budget-scope fix's movement.
   Compare it per deck against `S/rb/bothTp1-save`: digests and `.wins` (`S/rb/fs.py <a.wins> <b.wins>` prints
   faster/slower), plus units and wall per job from each `logs/combined/batch.log`.
4. **Unit build** of the tip under the lock (`S/mtg-test-6`), then `scripts/unit_par.sh S/mtg-test-6 2` in the lane.
   Log: `S/rb/unit6.log`. Marker: `UNIT_DONE`.
   - The new tests: two landfall fetch cases, Walk buyback victims (test_extra_turns_permanents) and land Aura
     legality (test_edf_aura_payer).
   - Do NOT build mtg-test in the lane while a regression tier runs. regression.sh builds `mtg-regression-test` in
     the SAME build dir, and two ninjas in one dir race. I killed one lane unit build for exactly that reason.

## Remaining, in order

1. When `SUBSET_DONE` lands, check D = 0 and resolve any scenario FAILs.
   - If a split commit's movement includes a slower SEARCHED game, it must recover at `--depth 8 --budget-ms 0`.
     Explain every slower game.
   - Optional: a per-commit unit test for C3/C5. They have none yet; their behaviour is covered only by the d0
     identity.
2. When `GP_DONE` lands, report the G' (general budget-scope fix) per-deck movement vs bothTp1. This is handoff4
   step 4.
3. When `UNIT_DONE` lands, every case must PASS.
4. Run the 8-game check, `--games 8` d5 b20 `--threads 2`, on Triple with `S/mtg-Gp`, in the lane. Then
   `S/verify.sh S/mtg-Gp vlazy 2 <cap> MTG_PB_LAZY_CANDS_VERIFY=1` to completion, with cap 16-20 on a quiet box
   (`free -g` first).
5. Stage 4:
   - `python3 scripts/analyze_deck.py "decks/Triple Triad/Triple Triad.cod" --no-rebuild` (per analyze-deck.md).
   - `python3 scripts/provider_audit.py --check`.
   - `python3 scripts/suite_gate.py --cost "decks/Triple Triad"`, which must be <= 3x Hinata. If it is over,
     tractability becomes the goal. Never exempt the deck.
6. Update `docs/design/analysis-Triple Triad.md` (the 20:40 checkpoint is already written; add the results). Push
   `wip/triple-triad-codex`, plain push now; no more force.
7. Later, only via `scripts/safe_worktree_remove.sh`: remove the scratch worktree
   `.claude/worktrees/triple-origin-base` (detached, owned by this work).

## Rules and rulings (verbatim from the brief, carried)

- "These are settled: do not raise them as questions. The squash rebase is fine (the backup ref exists).
  MTG_PREP_EMIT_CUT is the sanctioned re-pricing shape. Whether the general fix lands with Triple or separately is
  the parent's call, made after step 4."
- "Any movement that is Triple-caused on a non-Triple deck is a defect to find before going on."
- "In particular, the squash includes a GENERAL rules change to AuraSpellCastLegal: an Aura with no target named is
  castable only when a legal host exists (CR 601.2c). If it moves any Aura deck, split it out of the Triple squash
  into its own commit placed before the Triple commit, with its own per-deck measurement, so it can land as a
  general rules fix. Check the change against .claude/skills/mtg-rules.md." (DONE: it moves EDF; it is C2.)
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
- From the agent-6 brief: "Every slower game a general fix causes must be explained. Search/completeness defects get
  fixed, and each slower game must recover at d8 b0 (`--depth 8 --budget-ms 0`)." "Rebase only."

## Open USER questions (carried)

- MTG_PREP_EMIT_CUT changes Triple's budgeted play (re-pricing; inert at unlimited). It is structurally Triple-only.
- The general budget-scope fix (724a37eaf, was 80ca1cc93): land it with the Triple work or separately? Its numbers
  come from chain6 stage 3.
- The five split general commits C1..C5 can land ahead of Triple on their own. Each moves only the decks listed above,
  and none moves GT on a deck it should not.
