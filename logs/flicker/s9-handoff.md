# Flicker suite/verification (S9) handoff -- 2026-12-28, addressed to a CODEX agent

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/flicker-integrated`, branch `flicker-integrated` (LOCAL; never
push, never join the push queue; the parent lands it). Scratch: `S9=/workspaces/MagicDeckTester2/build/scratch/claude/flicker-s9`,
`S8=/workspaces/MagicDeckTester2/build/scratch/claude/flicker-s8`. Predecessor: `logs/flicker/s8-handoff.md`. Ledger
`docs/design/analysis-Flicker.md`; checkpoint `docs/design/checkpoint-flicker-analysis.md` ("2026-12-28: S9").
Handed off because the USER ended the Claude session (not the context trigger).

## Done (commits on flicker-integrated, newest last)

- `f8a154b07` Venser token-fix A/B (fix = `02754e7af`): 200 held-out pairs (61001+gi, d5 b20) net 0, 0 slower, 0 faster,
  7/8 chunk digests equal, units +0.17%. Ledger sweep section now `flags: 0 unresolved`. Full scenario suite on the fix
  binary 863/863. `mtg-test` rebuilt + run on that tree: **5491/5491**.
- `a0ae8b088` USER item-8 ruling (below) built: the END-STEP blink (`FlickerProvider::EndStepBlinkOptions`,
  DecisionProviders.cpp) drops DECLINE whenever a drawback-free target (`FlickerBlinkNoDrawback`) is offered; when the
  item-8 drops leave no drawback-free target while one is legal, the dropped drawback-free targets come back in BASE
  order; amendments (a)(b) replaced, (c) kept. Unit tests updated (`test/unit/test_flicker_rules.cpp`): **5491/5491**.
- `56df596799` decline prune MEASURED + ledger section "Item 8: USER ruling on (a)(b)(c) -- the decline prune, built and
  measured (2026-12-28)" + checkpoint. Adoption bar met (numbers below). It is the shipped config now (SITUATIONAL_BLINK
  default ON already). HeuristicArm.h slot comment still names (a)(b)(c) -- stale nit, left to avoid a full rebuild.
- Re-benchmark (Stage 5d sweep benchmark, `$S8/bench/`, binary `$S8/mtg.final` = copy of the a0ae8b088 build, old run
  moved to `$S8/bench/a7c/`): ai_win 99101..99118 = 7,7,7,7,5,8,5,7,6,7,7,6,7,6,7,7,6,7 -- **identical** to a7c113233.
  Nothing to change in the sweep section (record "re-benchmarked on a0ae8b088: unchanged" when you next edit it).

## RUNNING at handoff -- do NOT kill it

Verification chain `$S9/vchain.sh`, **PID 2124068** (setsid session leader; pid file `$S9/vchain.pid`), started
~19:05 UTC 2026-12-28, 1 thread, MTG_PGO=0, binary = build/Release/mtg of a0ae8b088 (`$S9/mtg.new`, `$S8/mtg.final`).
Stages, in order, each with a marker in `$S9/`:

| # | stage | marker | output | status at handoff |
|---|---|---|---|---|
| 1 | sweep benchmark | `v1_bench.DONE` | `$S8/bench/{out,err}.log` | DONE (identical, above) |
| 2 | mismatch harnesses (`$S8/mm/run.sh`: nonconv then fd_oracle, ~2.5 h) | `v2_mm.DONE` (+ `$S8/mm/nonconv.DONE`, `$S8/mm/DONE` hold the rc) | `$S8/mm/{nonconv,fd_oracle}.{out,err}` | running |
| 3 | play_invariants (`--seeds 7001,8001 --games 4 --json`) | `v3_pi.DONE` (rc) | `$S9/play_inv.json`, `.err` | pending |
| 4 | verify_deck `--no-sweep` | `v4_verify.DONE` (rc) | `$S9/verify.out` | pending |
| 5 | Stage 5c2 `leaf_tiebreak_check.py --blocks 4 --games 57 --threads 1 --tag flicker-s9` (~4.5-6 h) | `v5_5c2.DONE` (rc) | `$S9/c2.out`; batch at `logs/leaf_tiebreak/flicker-s9.{json,out}` | pending |
| 6 | suite GT RUN (no accept): `THREADS=1 MTG_BUILD_JOBS=1 MTG_RSS_CAP_GB=12 bash test/regression.sh --smoke --regression --deck=flicker,flicker2hg` (~7-8 h) | `v6_gt.DONE` (rc) | `$S9/gt_run.out`, `test/logs/` | pending |
| -- | whole chain | `vchain.DONE` | | |

Wait (PID-based, never pgrep): `while kill -0 2124068 2>/dev/null && [ ! -e $S9/vchain.DONE ]; do sleep 30; done`
(or wait per stage on its marker). Expected whole-chain end roughly 08:00-12:00 UTC 2026-12-29.

## Remaining, in order

1. When `v2_mm.DONE`: `grep -c '\[nonconv\]\|\[fd-diverge\]' $S8/mm/*.err`. ONE line = a defect to root-cause (fix,
   re-validate). Record in the ledger Stage 5 section.
2. When `v3_pi.DONE` / `v4_verify.DONE`: read rc + summaries (small python, never cat). verify_deck's `regression_tiers`
   gate will read FAIL "partial (overnight: no GT)" until the periodic overnight run -- report it, never sign it off.
   After GT is accepted, run `MTG_RSS_CAP_GB=4 python3 scripts/verify_deck.py decks/Flicker/Flicker.cod --no-sweep --write-ledger`.
3. When `v5_5c2.DONE`: read the verdict in `$S9/c2.out`. KEEP/NEUTRAL = nothing; "NO SIGN AT THIS SAMPLE" is NOT a pass
   (report it); OPT OUT = the metric decides (analyze-deck.md 5c2). Record in the ledger: size `--blocks 4 --games 57`
   (2 arms x 4 x 57 = 456 games at play settings), reason = sized for ~6 h at Flicker's 1-thread allowance.
4. When `v6_gt.DONE`: inspect the run (only flicker / flicker2hg keys move; scenario gate inside the tier shows any moved
   fixture), then accept with the SAME command plus `--accept`; then `git diff test/regression_gt.txt` (only flicker keys
   + header) and `python3 test/check_gt_logs.py`; commit locally. Overnight GT is left to the periodic overnight run.
5. Update ledger + checkpoint, commit locally (`GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=maintenance.auto
   GIT_CONFIG_VALUE_0=false git -c gc.auto=0 commit ...`). Do not regenerate the profile. Report to the parent.

## Measurements (S9)

| run | result |
|---|---|
| Venser token fix vs before (200 pairs, d5 b20, 61001+gi) | net 0, 0/0, 7/8 digests equal, units +0.17% |
| mtg-test (Venser tree) / (decline-prune tree) | 5491/5491 / 5491/5491 |
| decline prune vs OFF, d5 b20 98001 gi 0-99 | **-3** (1 slower / 4 faster) |
| decline prune vs shipped (a)(b)(c), d5 b20 | **-1** (1 / 2) |
| decline prune vs OFF, d3 b10 98101 gi 0-99 | **-9** (0 / 9) |
| decline prune vs shipped, d3 b10 | **-1** (0 / 1) |
| slower game 98028 gi 27 (T7 vs T6) | diverges at the MULLIGAN (no keep table: bottom by full-game trials under the tested config; new bottoms Hinterland Harbor, OFF Spara's HQ); **d8 b0: T6, RECOVERED** (72 s, 146 MB) |
| d5 REAL units/game: new / OFF / shipped | **37,635** / 47,437 / 48,083 (-21%) |
| cost gate (same pooled batch, Hinata d5 b30 x60) | **units 0.473x PASS** (shipped was 0.604x); **wall 0.235x**, CPU 0.235x, wall/cpu 1.00 (v6 WALL gate PASS, FINAL; `--contended` PASS) |
| sweep benchmark on a0ae8b088 | identical to a7c113233 |

Logs: `$S9/i8new/` (new + OFF + Hinata, one pooled batch on the new binary), `$S9/i8shp/` (shipped arm on
`$S8/mtg.vt`), readout `python3 $S9/i8ab.py`; gate outputs `$S9/gate_v6.txt`, `$S9/gate_v6c.txt`; recovery `$S9/recov/`.
The v6 gate script is `$S9/suite_gate_v6.py` (from branch `costbar-sanity` 6fcf1d44dc, not landed); it must be COPIED
into the worktree's `scripts/` to run (it imports deck_registry and derives ROOT from its own path) -- delete the copy after.

## USER-owned items (report with data; never settle)

- The decline-prune READING (the coordinator's, applied as written; the USER can correct it): decline is dropped at the
  END-STEP blink whenever a drawback-free target is offered; kept only with no target or when every target has a
  drawback (token, counters, attachment, a Slime that must hit our own permanent); Venser +2 (pre-combat) untouched;
  (c) + the item-8 restrictions kept; (a)(b) removed; fallback = dropped drawback-free targets in base order. Consequence
  to tell the USER: an item-8 drop (Slime far from the lock, an unneeded wall, an idle Channeler) now bites only when
  ANOTHER drawback-free target is offered; alone, such a target is blinked. No measured game shows (a) or (b) still
  carrying a result.
- Information: hold-fetch fold ON per the USER's 2026-12-21 ruling (plays identically to OFF on 400 games, -0.09%
  units). Sweep 99108: the default keep policy mulligans a 7 Claude kept and won a turn faster with (keep policy is the
  USER's; the mulligan profile comes later).

## USER rulings (VERBATIM)

New on 2026-12-28 (S9):
- Decline prune: "2. Most of the time we should prune "Don't Blink", particularly if we are careful to avoid doing this
  before combat. If it is after combat why would we prune it? c) seems okay, but (a) and (b) are mostly addressed just by
  pruning "don't blink". Note that there may be a few corner-case exceptions including having no target to blink, but as
  long as we do indeed bliink after the attack phase there is no drawback to doiing so."
- Cost bar: "As I said, wall time is preferred, but we need an approach that can work under contention as well.
  Regarding the reprice let's wait on that and find out how it would work after we have dealt with the current decks.
  I'll admit that A is kind of an issue. We probably shouldn't allow that. Potentially we could do a wall or CPU time
  sanity check on the bar just to make sure we aren't getting messed up by using units or something else that doesn't
  effectively track wall time."
- "To be clear, the sanity check is not guaranteed to be 0.65 because of contention, but I think we'll assume that it
  should not be above some other number like 0.8 or 0.9 without there being an issue at least worthy of a re-measure."
- "So, essentially, the expectation would be that the deck will still be faster than Hinata even in the worst case."
- "But, to be clear, this is only when running under contention. If we can get more accurate wall numbers and find they
  pass the 0.65 bar we just stop."
- (suite_gate v6 commit message, USER 2026-12-28): "I think I already answered this. The real gate is wall time, but we
  give some leeway on those numbers if there is contention. We may use units or some other measure (CPU time?) for the
  situation where there is contention."
  How to report the gate: units (<= 0.65x Hinata) AND wall/CPU from the same pooled batch; time >= 1.0x fails,
  0.8x-1.0x = re-measure. Another agent is adding this to suite_gate.py; you only report both numbers.

Carried (from s8-handoff.md, verbatim):
- Cost bar: "the bar is <= 0.65x Hinata per REAL game (bottoming excluded), comparing "play settings of the deck to play
  settings on Hinata ... They don't need to be the same settings, but what we ship for the deck"". "The 0.65 is
  preferably wall time, but on this box we should use work units because of contention." "I'm the only one who decides
  when an exception is required."
- "To be clear, I don't want to make an exception for the suite entry without a lot more effort. Exceptions should be
  very rare as my goal is to have almost all decks notably faster than Hinata after the keep table is active."
- Item 8: build a situational prune. "we shouldn't waste time on a stopgap solution. We should just spend our time
  building the situational order."
- Item 8 (ledger, verbatim): "My take here is that we should evaluate the situation and make a call on the order. If the
  lock is near completion then we should include a target that advances it and if it is far off we should drop that
  route. Thragtusk should probably always be one of the options if it is out, but for the walls it depends a bit on how
  much we need cards. If we have land drops and cards to drop it may be relatively low value to flicker. Similarily the
  bird token is worth considering when we have no Thragtusk and it increases our clock. Otherwise it is dropped."
- Free turns: "If we knew we could reach lethal with free turns we could test that and stop early and maybe that is
  worth doing if we don't already. The problem cases are the ones where we can't reach lethal because we would need to
  find a relatively optimized line. In this case that would mostly be a line where we have landed a good amount of power
  on board, but we also need to consider that there might be a win available which makes it more difficult to stop the
  search early."
- "As-in, Extra Turns and Blood Sun have a lot of help because they can heuristically go off and reach a win condition
  in most cases. Here things are much less consistent."
- "I'm not sure about the budget option. It seems like we could lock ourselves out pretty easily and I still don't quite
  understand why the cost is so high. From what you said the deck usually has damage on board, so we should end the game
  with a few extra turns."
- "But I think the heuristic rollout to bound and-or find a win before the turn advances is probablly a good idea."
- "To be clear, I'm not 100% dismissing the budget case, but I have real misgivings about it because you can imagine
  extra turns happening where we literally have no budget remaining." (The budget-aware nesting route is ON HOLD.)
- Design 3: "2. Yes, this would be a depth 0 or some similar heuristic rollout. The idea is similar to Combo Off turns,
  but we perhaps do not need to build a dedicated heuristic because the main goal is to dump creatures and go for the
  kill as quickly as possible."
- Hold-fetch fold (ledger, verbatim): "3. That seems to make sense to adopt then. It's unfortunate it had one slower
  game, though, but its only at depth 3 which is less crucial and there are likely some clairvoyance lines causing
  issues. Possibly we should do a larger test at play settings first."
- "We don't need to hold fetches on the deck do we?" (USER 2026-12-27 via the coordinator; answered in s8-handoff.md:
  the search holds a fetch only when the clairvoyant library order makes an unshuffled draw worth more; with a plain
  land beside it the fold drops the hold line soundly.)

COORDINATOR (2026-12-28, the decline-prune brief, verbatim on the order): "Order: let the mtg-test build finish and run
the unit tests. Then make this change, rebuild only what it needs, and measure it. Re-run mismatch, play_invariants,
verify_deck, 5c2 and GT on the NEW config: anything run on the old config is wasted once play changes. Stay at 1 thread,
with MTG_RSS_CAP_GB on every run (12 batch, 4 single) and MTG_PGO=0. No pushes." -> the chain above is exactly that.

## Hard rules

Flicker's share is 1 thread in total, builds included (MTG_BUILD_JOBS=1; never overlap a build with a batch); other
agents share the box. MTG_RSS_CAP_GB on every engine run (12 batch / 4 single), MTG_PGO=0. Build only with ./build.sh.
No timeouts. Long runs detached (setsid -f + pidfile + DONE marker), waited on with `kill -0 <pid>` or the marker, never
pgrep/pkill by name; never kill what you did not start (the running chain is S9's -- leave it). One pooled --batch per
run. No greedy in the search window; "do nothing" always available at phase roots; a budget never makes a line
unfindable at unlimited budget. Adoption bar: every slower game recovers at d8 b0 and every deck net <= 0 ("+1 is not
neutral. 0 is neutral."). USER-owned decisions are never settled by an agent; never block on a question. References
commit-only; don't run the viewer; don't touch flicker-panh; rebase only; commit locally, never push; never change
mulligan/keep policy or play settings to pass the cost gate; don't regenerate the profile. Hand off at ~250K context.
