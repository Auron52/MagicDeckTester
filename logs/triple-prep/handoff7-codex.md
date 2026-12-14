# Triple Triad -- handoff 7, for Codex (written by Claude agent #7, 2026-12-14 ~01:35 UTC)

You are taking over the Triple Triad deck integration from a chain of Claude agents. This file is meant to be
self-contained. Read it first, then `logs/triple-prep/progress7.md` (the measurement detail) and, only if you need
history, `logs/triple-prep/progress6.md` / `handoff6.md`. Read the repo's `CLAUDE.md` (it applies to you too:
build only with `./build.sh`, no timeouts, one big process at a time, never accept GT, never push the shared branch).

- Worktree: `/workspaces/MagicDeckTester/.claude/worktrees/triple-triad-codex`
- Branch: `wip/triple-triad-codex` (pushed; plain push, no force needed any more)
- Origin base: `787557d36` (the shared branch `phase-1-2-deck-analyzer` at the time of the rebase)
- Scratch dir: S = `/workspaces/MagicDeckTester/build/scratch/claude-triple-fold` (build volume; agent #7's files
  are in `S/rb/`). Binaries there: `S/mtg-O-787557d3` (origin), `S/mtg-GEN5` (origin + C1..C5), `S/mtg-Tp1` (T',
  the Triple tip WITHOUT the budget-scope fix), `S/mtg-Gp` (G', the full tip src == `724a37eaf:src` == HEAD:src),
  `S/mtg-test-6` (unit binary at the tip, includes the CI fix). Card files: `S/rb/cards-O.json` (origin),
  `S/rb/cards-G4.json` (for GEN5); T'/G' use the worktree's `src/cards/data/cards.json`.
- The worktree's own `build/Release/mtg` + `mtg-analyze` were rebuilt at 01:33 UTC from HEAD (for analyze_deck).
  Note: `cmp` says it is not byte-identical to `S/mtg-Gp` (built by `S/rb/build_patched.sh` in a separate tree, so
  embedded paths differ); src is the same. Treat them as equivalent for play, but if you need to prove that, run a
  small d0 job on both.

## 1. Done (commit hashes, oldest first on top of origin 787557d36)

| Commit | What | Moves (d0 rows) |
|---|---|---|
| C1 `1ad5385c4` | Mandatory cast victims (Walk buyback, sac-land, sac-creature) validated before mana is paid (CR 601.2h) | extraturns |
| C2 `651a6de4d` | AuraSpellCastLegal for every Aura, land Auras and unset host included (CR 303.4a, 601.2c) | edf |
| C3 `1f7ed019d` | `TopSpellNewlyPlayable` re-decision (spell twin of Courser) | merfolkturns |
| C4 `2ca412308` | Marsh Flats / Verdant Catacombs -> battlefield fetch model | none |
| C5 `5156a2bd3` | Splice reveals only a hand copy, never a staged (Apex exile) one (CR 702.47a) | dragonstorm |
| `58e1eb95a` | Triple Triad deck engine work (squash) + fixup + the C1/C2 unit tests | Triple only (proven; see 5) |
| `724a37eaf` | General budget-scope fix: every real-decision chooser owns its decision budget (all decks) | none (see 5) |
| docs commits | `f5ea51a1c` .. `049f373cb` (ledgers, handoffs 3-6) | -- |
| `6c7cfe1ff` | CI FIX (test-only). **Squash it into C2 `651a6de4d` when C2 lands** (the test lives in C2) | -- |
| `98968f188` | progress7 | -- |
| this file | handoff7-codex | -- |

Per-commit measurements for C1..C5 are in `progress6.md` / `handoff6.md` (table "General fixes").
Backup refs (pushed): `backup/triple-pre-split-0dc5c7f1c-fixup`, `backup/triple-pre-rebase-2026-12-13`.

**The CI fix.** Windows run 49158860520 failed "Aura cast legality: a land Aura's named host must still be a legal
target" (test_edf_aura_payer.cpp:180/181/184). The test put name-only stub Cards (`PhAp`: m_name + RehashName) on
the battlefield; `Card::IsLand()` reads the Card's own `m_type_mask`, which a stub leaves 0, so
LegalEnchantTargets' land arm saw no land. Test bug, not engine, not Windows-specific: the earlier Linux 5186/5186
run predated the test. Now the battlefield holds `CardDatabase::Instance().Lookup(name)->card`. Linux: file 3/3
cases (64/64 assertions); full units 5189/5189 PASS (`S/rb/unit7.log`). Windows CI run 49166361443: success.

## 2. Remaining, in order

1. **Determinism control** (queued, see 4): chain6's SUBSET step found 5 of 30 non-Triple FAIL keys where T'
   differs from GEN5 -- all SEARCHED merfolkturns rows (smoke d3/d5 s1001; regression d3 s2002, d5 s2002,
   d5 s3003). Target was 0 (every non-Triple move should be a split-out general commit). `S/rb/ctl7.sh` reruns the
   5 keys with `S/mtg-Tp1`; result `S/rb/subTp1ctl/cmp.txt`, one line per key:
   `vsTp1run=<N>` (T' vs its own earlier run: 0 = deterministic) and `vsGEN5=<N>`.
   - If vsTp1run > 0: the searched merfolk rows are not deterministic between runs (investigate: thread-count or
     contention dependence; regression rows run budgeted, budget is in units, so it should be deterministic).
   - If vsTp1run == 0 and vsGEN5 > 0: something in the Triple commit `58e1eb95a` moves merfolkturns searched play.
     USER ruling: "Any movement that is Triple-caused on a non-Triple deck is a defect to find before going on."
     Find it (bisect the Triple squash's general-reaching changes; the d0 merfolk rows were identical, so look at
     search-only paths: budget/cut changes such as MTG_PREP_EMIT_CUT gating, enumeration memo, prep DFS folds --
     anything not gated on `triad_rules_observable` / Triple-only traits). Re-gate or split it out like C1..C5.
2. **MTG_PB_LAZY_CANDS_VERIFY** (queued): `S/rb/vlazy7.sh`, the Triple repro (`--seed 1 --game-index 3 --depth 5
   --budget-ms 20 --threads 1`) with `MTG_PB_LAZY_CANDS_VERIFY=1`, `MTG_RSS_CAP_GB=18`, under the box lock. Output
   `S/vlazy7.out`, `S/vlazy7.err` (look for verify mismatches/aborts, `Elapsed`, `Maximum resident`); markers
   `VLAZY7_START/VLAZY7_DONE` in `S/rb/bisect.log`. Must complete with no mismatch.
3. **Cost batch and gate** (queued): `S/rb/cost7/run.sh`. The parent's ruling: NO provisional suite cases, NO GT
   accept; a DIRECT pooled batch -- Triple and Hinata in ONE `mtg --batch`, under the box lock, MTG_PGO=0, cap 20,
   Triple at its intended shipping settings (d5 b20 play row; d3 b10 gate row) and Hinata's exact regression rows
   (d3 b10 75 g s2002; d5 b30 150 g s2002 + 150 g s3003). Triple rows: d3 b10 30 g s2002; d5 b20 30 g s2002 + 30 g
   s3003 (no profile yet). 12 threads (a Triple game peaks ~3 GB). Output `S/rb/cost7/out` (per-job lines
   `name: played=N avg=.. digest=.. ms=<sum of game ms> units=.. cpu=..`), `S/rb/cost7/err` (SLOW-GAME lines),
   per-game `S/rb/cost7/w/*.wins`; markers `COST7_START/COST7_DONE`.
   Gate: ms/game = sum(ms)/sum(played) pooled over seeds per (depth, budget); take each deck's largest searched
   value (exclude budget 0); Triple must be <= 3x Hinata (cached Hinata 5,748 ms/game -> 17,245; use the value
   measured in THIS batch). This is the same metric as `scripts/suite_gate.py` (`ms=` field).
4. **Census and cost reduction, if over 3x** (it very likely is; see 5). Census queued: `S/rb/cen7/run.sh` (lane,
   1 slot) runs `MTG_TURN_CENSUS=<tsv>` single-threaded on the four costly games (s8 g7, s1 g0, s2 g1, s6 g5);
   status `S/rb/cen7/status` (`CEN7_DONE`); TSVs `S/rb/cen7/s<seed>_g<gi>.tsv`. Analyse with
   `python3 scripts/turn_census.py summary|rank|explain <tsv>` (doc: `docs/design/per-decision-work-census.md`).
   The parent's brief: "profile where the units and time go: census per decision, the worst games (145 s, 120 s),
   and the two turn-limit games 1 and 5. Report the mechanism and a proposed sound collapse." If over 3x, getting it
   under 3x is the FIRST goal (never exempt the deck). Prior findings (analysis doc 14:00 checkpoint): the leftover
   cost was 146k-438k-plan REAL candidate lists at depth-1 nodes after the decision budget is spent -- one base
   board's plain odometer (one preparation script, no axis). Re-pricing lever that exists: `MTG_ENUM_CHARGE`
   (default OFF, USER-owned). Sound folds default ON; lossy narrowing default OFF and is USER-owned.
5. **Stage 4** (per `.claude/skills/analyze-deck.md`): `python3 scripts/analyze_deck.py "decks/Triple Triad/Triple
   Triad.cod" --no-rebuild` (binaries already rebuilt); `python3 scripts/provider_audit.py --check`. The deck has
   no `.profile.json` yet; analyze_deck creates it (then consider re-measuring cost with the profile attached).
   Do NOT run `suite_gate.py --cost` (Triple has no suite cases; it would not measure, and adding cases is out).
6. **Update `docs/design/analysis-Triple Triad.md`** with a new checkpoint at the top (results of 1-5).
7. **Stage 5 and the claude-play sweep** per `analyze-deck.md` / `claude-play.md` (the sweep's driver matches the
   parent agent: a Codex session spawns Codex agents; record it as "Codex-play sweep").
8. **Landing:** one batched landing of C1..C5 + Triple + the budget-scope fix (+ the CI fix squashed into C2) via
   `scripts/push_queue.py`, done by the PARENT session only. Subagents never push the shared branch.
9. Later, only via `scripts/safe_worktree_remove.sh`: remove the scratch worktree
   `.claude/worktrees/triple-origin-base` (detached, owned by this work). Run `python3
   scripts/check_references_safe.py` first.

## 3. USER rulings and standing rules (VERBATIM from handoff6)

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
  next goal is tractability, not exemption." (Superseded in METHOD by the parent's 2026-12-14 ruling in 2.3 above:
  Triple has no suite cases, so measure with the direct pooled batch; the 3x rule and "tractability, not
  exemption" stand.)
- HANDOFF RULE: at ~250K context, finish the current step, commit, and write the next handoff file. It must give
  done (hashes), remaining in order, every rule verbatim, running jobs with RELAUNCH commands, and measurements.
  Push it, stop with a short report, and never exceed 400K.
- From handoff4 (still standing): "Do not commit test/ref_bench.json, build.lock, run4.pid, or PRIMARY's untracked
  decks/Triple Triad/." "Keep the Triple-only commits BEFORE the general budget-scope fix 2b908f8fc, so the two can
  land separately." "For test/regression_gt.txt and gt_logs, never hand-merge numbers."
- From the agent-6 brief: "Every slower game a general fix causes must be explained. Search/completeness defects get
  fixed, and each slower game must recover at d8 b0 (`--depth 8 --budget-ms 0`)." "Rebase only."
- From the agent-7 brief (parent): adoption bar "every slower game recovers at --depth 8 --budget-ms 0 and every
  deck net <= 0 ("+1 is not neutral. 0 is neutral.")"; "never revert/delete/move anything under references/";
  "don't commit test/ref_bench.json"; "Never block on a question -- state it with your default and keep going."
- Parent, 2026-12-14 (cost): "Do NOT add provisional suite cases and do not accept GT. Measure cost with a direct
  pooled batch: Triple and Hinata in ONE mtg --batch, under the box lock, MTG_PGO=0 on both, MTG_RSS_CAP_GB=20, at
  Triple's intended shipping settings and Hinata's suite settings. Compute ms/game per depth and budget, and gate
  on the largest. If Triple is over 3x Hinata, the first goal is getting it under 3x. The cost is likely the
  original Stage 4 prep-explosion area, so profile where the units and time go: census per decision, the worst
  games (145 s, 120 s), and the two turn-limit games 1 and 5. Report the mechanism and a proposed sound collapse."

## 4. Running and queued jobs (at 01:35 UTC 2026-12-14)

IMPORTANT: these four were launched as background tasks of the Claude agent-7 session. Do NOT kill them. If that
session is closed they may die with it; check with `kill -0 <pid>` and, if gone without its DONE marker, relaunch
with the command given (each is re-runnable from scratch). The box lock `build/scratch/claude_box.lock` was held
at 01:35 by another agent's big batch (`build/scratch/claude-orchard/chain19.sh`, not ours -- do not touch it);
the three lock jobs below are waiting on it (flock order between them is arbitrary).

| Job | PID (bash) | Gate | Relaunch | Output | Done marker |
|---|---|---|---|---|---|
| determinism control | 3920835 | box lock | `bash S/rb/ctl7.sh` | `S/rb/subTp1ctl/{cmp.txt,batch.out,batch.err}` | `CTL7_DONE` in `S/rb/bisect.log` |
| LAZY_CANDS_VERIFY | 3930539 | box lock | `bash S/rb/vlazy7.sh` | `S/vlazy7.{out,err}` | `VLAZY7_DONE` in `S/rb/bisect.log` |
| cost batch | 3931541 | box lock | `bash S/rb/cost7/run.sh` | `S/rb/cost7/{out,err,w/}` | `COST7_DONE` in `S/rb/bisect.log` |
| census (4 games) | 3931772 (box_lane) | lane, 1 slot, cap 6 | `cd <worktree> && bash scripts/box_lane.sh --slots 1 --cap-gb 6 -- bash S/rb/cen7/run.sh` | `S/rb/cen7/*.tsv, *.out, *.err` | `CEN7_DONE` in `S/rb/cen7/status` |

Waiter pattern: `while kill -0 <pid> 2>/dev/null; do sleep 60; done` (never `pgrep -f`).

## 5. Measurements

**chain6 (done 00:53 UTC):**
- Identity of T' (`S/rb/bothTp1.log`, save `S/rb/bothTp1-save/`): 30 non-Triple FAIL keys (edf, extraturns,
  merfolkturns, dragonstorm), as expected from C1/C2/C3/C5.
- SUBSET with GEN5 (`S/rb/subGEN5.log`): keys=30, differing=5, all searched merfolkturns rows (see 2.1).
- G' vs T' (`S/rb/bothGp.log` vs `bothTp1.log`, per-job `logs/combined/batch.log` in each save dir): 797 jobs,
  **0 digest differences**; units 990,826,367 -> 990,850,980 (+0.002%); cpu +0.8% (contended box). The general
  budget-scope fix `724a37eaf` is outcome-neutral on the whole smoke+regression suite. FAIL sets identical (30).
- UNIT at the tip: 5189/5189 PASS.

**merfolkturns C3 d0 slower games** (6 games; `S/rb/mf8/`; repro form seed=base+gi, game_index=gi, games=1
reproduces every d0 turn exactly):

| game | origin d0 | G' d0 | d8 b0 origin | d8 b0 G' |
|---|---|---|---|---|
| smoke gi121 | 6 | 7 | 5 | 5 (same digest) |
| smoke gi146 | 5 | 6 | 5 | 5 (same digest) |
| smoke gi402 | 5 | 6 | 5 | 5 (same digest) |
| regression gi228 | 5 | 6 | 5 | 5 (same digest) |
| regression gi462 | 6 | 7 | 6 | 6 (same digest) |
| regression gi739 | 5 | 6 | 4 | 4 (same digest) |

All recover at d8 b0. Mechanism (game logs `S/rb/mf8/logs/{O,Gp}-<gi>`, diff script `div.py`): every divergence
comes right after Emperor Mihail II resolves (it makes Merfolk castable from the library top, so C3's
TopSpellNewlyPlayable re-decision fires in main 1). At d0 that re-decision is the depth-0 runner (the permitted
D0Runner greedy, beyond the horizon) and its second main-1 pass does more before combat: moves Lightning Greaves
from Mihail to Dockhand pre-combat (Mihail loses haste; damage 4->1: gi402, gi228, gi739); activates an X=0 tap
ability on an attacker (gi146 Tidal Warrior 2->1; gi121 Merfolk Sovereign 6->4); or casts the top Dockhand
pre-combat with the mana origin spent on Wanderwine Prophets in main 2 (gi462). None reaches a searched game.

**8-game check** (G', `--games 8 --seed 1 --depth 5 --budget-ms 20 --threads 2`, lane; `S/rb/g8.{out,err}`):
6 won / 2 unwon (gi1 seed 2, gi5 seed 6), avg 7.375 (unwon = max_turns+1), 4:12 wall, 3.11 GB peak RSS.
SLOW-GAME: gi0 (seed 1) 144.7 s, 3,994,752 units, win T8 (same unit count as the documented "s1 gi3" repro);
gi7 (seed 8) 120.4 s, 9,137,549 units, win T6; gi1 (seed 2) 62.0 s, 527,063 units, unwon.

**Rough cost reading** (NOT a measurement; contended box, wall not per-game ms): ~504 core-s / 8 games ~ 63 s/game
at d5 b20, vs the 3x limit of ~17.2 s/game (Hinata 5,748 ms/game) -> roughly 11x Hinata. The cost batch (2.3)
gives the real number.

## 6. Open USER decisions (with data)

- `MTG_PREP_EMIT_CUT` changes Triple's budgeted play (re-pricing; inert at unlimited). It is structurally
  Triple-only. (Carried; settled as "the sanctioned re-pricing shape" -- reported for information.)
- The general budget-scope fix `724a37eaf`: land with the Triple work or separately? Data: 0 digest diffs on all 797
  smoke+regression jobs vs T', units +0.002%. (Parent's call per the ruling above; the parent's current plan is one
  batched landing of C1..C5 + Triple + this fix.)
- C1..C5 can land ahead of Triple on their own; each moves only its listed deck, and C1's/C3's slower games recover
  at d8 b0 (C1: extraturns gi41 s3003 b20 T5->T6 recovers to T5; C3: the table above).
- `MTG_ENUM_CHARGE` (default OFF, USER-owned re-pricing lever): only relevant if the census shows the cost is the
  post-budget REAL-list odometer; bring its measured effect to the USER, do not adopt it.
- Pending finding: if the determinism control says the 5 merfolk searched rows are Triple-caused, that is a defect
  to fix (USER ruling), not a question.
