# Duel replay viewer: handoff (third agent, 2026-12-11 ~06:25 UTC, parent session 9343bb0f)

Worktree `.claude/worktrees/duel-replay`, branch **`wip/duel-replay-fd`** (based on origin/feature/control-mode
7c4c598f3 = NC landed at 996f4817c). Never push feature/control-mode or phase-1-2-deck-analyzer (the parent lands).

## USER rulings (VERBATIM)

* 2026-12-09: "Another thing I think is necessary before I play games against the engine is a replay viewer that shows
  one card played at a time for 1v1. I would like to evaluate the play of each player before I play against them as we
  need that feedback first." / "The speed should be configurable in case it runs too slowly of course."
* 2026-12-10: "I would like to view a representative sample (maybe 5 games each) of Enchanted Evening vs each matchup we
  can run to start." / "My hope is that the non-clairvoyant 1v1 play will be much closer to human play and hence be
  easier to evaluate."

## Commits

| commit | branch | what | gated path |
|---|---|---|---|
| `6a6ae6473` | wip/duel-replay-sets, wip/duel-replay-fd | viewer SET picker (label, size, EE W-L; lowest `--order` first); `duel_replay.py index --label/--order/--key-prefix`; per-set feedback keys `<set>__<job>_gi<n>` (set1 keeps its keys) | scripts/, tools/replay |
| `8b46ead76` | same | duel-references s.10: set2 + per-deck W-L set1 vs set2 | docs |
| `efae17a85` | wip/duel-replay-fd | `[fd]` recorder: FdSolve in RootTrace.h, FSLineWin wrapper + root-option hooks, FullSearchLine*/Hybrid arming (self-recursion with identical args), DuelRunner drain; README | src/ |
| `5c8e277b6` | wip/duel-replay-fd | `[fd]` option text = FsPlanText (shows the land / host / targets) | src/ |
| `a57efbced` | wip/duel-replay-fd | memo-answered committed pass shows the earlier pass that scored the same line | src/duel |

**Land now (parent):** `6a6ae6473` + `8b46ead76` (pushed as `wip/duel-replay-sets`). Viewer: duel.html is served from
file, and `tools/play/duel_replay.js` is unchanged. A browser reload should pick it up; restart the primary viewer only
if it caches pages. Until this lands, the old page lists set1 and set2 MIXED under each opponent, with nothing to tell
them apart.
**Land after the identity proof passes:** `efae17a85`, `5c8e277b6`, `a57efbced` (push wip/duel-replay-fd first). These
are src changes, so they go through the push queue / smoke as normal for the parent.

## Sets (`build/scratch/duel/replays/`)

* **set1** (clairvoyant cand11): re-indexed with label "set1: clairvoyant (cand11 fb4e7cf17)", order 1, keys unchanged
  (old index kept as `set1/index.v0.json`).
* **set2** (NC, binland 996f4817c sha256 5d83853e..., manifest = set1's + `"nc":"on"`): 105/105, BOX.lock 04:10-04:40 UTC,
  `set2/check.txt` = 105/105 consistent, index label "set2: non-clairvoyant (NC, 996f4817c)", order 0 (the default).
  EE 45-59 + 1 draw (landfall e165_g08 hit 15 rounds); set1 was 56-49. The per-deck table is in duel-references s.10.
  This set has no `[fd]` lines (binland predates the recorder).

## Running (leave running; check markers)

1. **`build_fd3.sh`** PID 3365879: lane build of mtg (a57efbced), then a guarded swap of `binfd2/mtg` **only if set2fd
   has not started** (it rewrites `set2fd/bin.txt` + `inputs.sha256`), then a lane build of `mtg-test`. Markers:
   `build_fd3.MTG.DONE` ("mtg=<rc> swapped=yes|no"), `build_fd3.DONE` (adds mtg-test rc). Logs: `build_fd3.log`,
   `build_fdtest.log`. Units have NOT been run yet: after it finishes, run
   `bash scripts/box_lane.sh --slots 2 -- env -C <worktree> build/Release/mtg-test` (expect all pass; NC baseline
   4649/4649).
2. **`run_set2fd.sh`** PID 3352669: queued on BOX.lock since 06:21 UTC (another waiter, 3362931, was ahead). In one hold,
   two concurrent arms at nproc/2 threads each, using `binfd2/mtg`: R = trace+log -> `set2fd/trace`, N = plain ->
   `set2fd/N`. Then `ident.py set2/R.err set2fd/R.err set2fd/N.err > set2fd/ident.txt`. Marker: `set2fd/R.DONE`
   ("R=<rc> N=<rc> ident=<rc>"); status: `set2fd/status.txt`; binary provenance: `set2fd/bin.txt`.
3. **CI** run 48722011313 (Windows, wip/duel-replay-fd @ 5c8e277b6): in progress at 06:24; log
   `replays/ci_48722011313.log`; check with `gh run view 48722011313`. (A push of a57efbced triggers a new run.)

## Identity proof status

* Smoke (`replays/smokefd/`): dragons e141_g16 and onedropburn e168_g17. The fd binary with trace (F), the fd binary
  plain (P), and set2/binland all give identical outcome, round, life, both digests, msgs, blocks and units.
  `ident.py F P` -> differences=0. F2 (rebuilt FsPlanText binary) dragons is identical too.
* Full proof = `set2fd/ident.txt` must read `duels=105 decks=21 differences=0` (O = set2 binland + trace, R, N).

## Remaining, in order

1. (a57efbced is pushed with this handoff; its CI run is the newest on wip/duel-replay-fd: `gh run list --branch wip/duel-replay-fd`.)

2. When `build_fd3.DONE` lands: run the units (above).
3. When `set2fd/R.DONE` lands: read `ident.txt`. If differences=0:
   `python3 test/duel_replay_check.py set2fd/trace` (expect 105/105). Then swap so that set2 = the fd set:
   `mv replays/set2 build/scratch/duel/replays_archive/set2-nofd` (outside the replay root, so the viewer stops listing
   it), then `mv set2fd set2`, then
   `python3 scripts/duel_replay.py index .../set2 --commit <bin.txt src> --binary .../binfd2/mtg --label "set2: non-clairvoyant (NC, 996f4817c + [fd] why)" --order 0`.
   Keys stay `set2__...`, so feedback carries over (same games, as identity proves).
   If `swapped=no`, the replays lack only a57efbced's memo fallback (cosmetic).
   If there IS a difference: the recorder must be play-identical, so root-cause it (suspects: the FSLineWin wrapper, the
   self-recursive arming in FullSearchLine*, FsPlanText side effects).
4. Record the identity numbers + `[fd]` in duel-references s.10 (replace the "Open gap: Enchanted Evening's own turns
   show no [search] line" text), commit, push wip/duel-replay-fd, and tell the parent: land efae17a85..HEAD.

## What `[fd]` shows (verified on the smoke)

Header `[fd] A T3 full-line (hybrid) d5: 4 passes, committed pass 3; chose land=...: ... (win T7)`, then
`passes: 1=d1/rollout/8 opts/win T7, ...*`, then the committed pass's root options, best line first. B&B-cut options
read `no better than T<n>`. Only budgeted decisions are shown. The opponents that use fd (e.g. Dragons) show it too.

## Open questions (defaults taken)

* Set2 ran binland, without `[fd]`. It is regenerated with `[fd]` after the identity proof rather than delayed.
* The order of the options within one win turn is the search's scoring order, not its tie rule. `chose` is
  authoritative.
