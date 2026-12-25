> **SUPERSEDED (USER 2026-12-25): never wait on Windows CI and never use it as the compile oracle.** CI results are notifications only. Compile locally (lane or burst build). An agent whose only remaining work is "waiting on CI" reports and stops.

# Control decks: CI compile-fix agents: common brief

The control-deck write-ahead branches (`wip/ctl-*`) were written WITHOUT compiling, because the local box's CPU is
reserved for the duel runs. Every push of a `wip/*` branch that touches `src/**` starts the GitHub Actions Windows
build (`.github/workflows/build.yml`: MSVC build + the full `mtg-test` unit suite). That CI is our compile oracle.
Your job: make your assigned branches **compile and pass their own new unit tests on CI**, without any local build.

## Rules (read `/workspaces/MagicDeckTester/CLAUDE.md` too; these bind hardest)
* **No local builds** (no `./build.sh`, no cmake, no compiler). No `timeout`, no `pgrep -f`/`pkill -f`, no
  `cd X && ...` (use `git -C <wt>` and absolute paths), no `rm` on variable paths.
* Work only in each branch's existing worktree: `/workspaces/MagicDeckTester/.claude/worktrees/ctl-<batch>`. Never touch
  other worktrees or the primary checkout's working tree. Push only your assigned `wip/ctl-*` branches (never a shared
  branch, never `feature/control-mode`). Never rewrite pushed history (add fix commits; no rebase/amend of pushed commits).
* **gh API budget is SHARED** (5,000/h for every session on this machine): poll `gh run list` at most every 5 minutes per
  agent, always `gh run watch <id> --interval 60` if you watch, and on HTTP 403 check `gh api rate_limit --jq
  .resources.core` and wait for the reset. Run `gh` with `-R` or from a git directory (`gh` fails outside a repo; use
  `git -C <wt>`-style: `gh run list --repo $(git -C <wt> remote get-url origin)` or run from the worktree path via
  `env -C <wt> gh ...`).
* Wait for CI with a `run_in_background` waiter (a small shell loop that polls every 5 min until the run for your
  pushed SHA completes), never by repeated "still waiting" turns. Batch fixes: fix EVERY error a log shows before
  pushing again (one CI run is ~30-60 min plus queueing).
* Read the failed log with `gh run view <id> --log-failed` and grep `error C[0-9]+|fatal error|error:` for compile
  errors, and `TEST CASE:|ERROR:|FATAL ERROR:` for test failures. MSVC errors can differ from GCC's; write portable
  standard C++ (the Linux build uses GCC; keep both happy: no MSVC-only or GCC-only constructs).
* **Fixes must keep the design**: fix the compile error / the test the way the batch's author intended (read the batch's
  final report in its handoff file or commit messages). Never "fix" by deleting a feature, weakening a test to pass
  vacuously, or adding a greedy pick. The no-greedy / lockstep / completeness rules of the base brief
  (`logs/control-decks/w1-1-agent-brief.md`) still apply to any code you touch.
* **Size static_asserts** (`Dominance.h` `sizeof(Permanent)/sizeof(GameState)/sizeof(Player)`, `DuelWire.cpp`): the
  assert message tells you what to check (fold the new field into dominance::Build() / put it on the duel wire). Do that
  properly, then set the number. MSVC and GCC layouts can differ: if the code already has per-compiler values, follow
  that pattern; otherwise note the MSVC value in the commit and flag that the Linux value must be confirmed at the local
  build.
* **Base-inherited failures are not yours.** Branches cut from `wip/ctl-w1` 39638cb25 inherit W1-1's Windows test
  failures (run 51669259464 on `wip/ctl-w1` c98c927db and 51662941956 on 39638cb25 list them: Cast order PROPOSED/
  WISH_LATE, Weather flex, Attach (A), bp continuation cache, Dig searched choice (gi1106, MTG_TH_DIG_PRUNE), Duel sweep
  S1, WP16 R2-62, Presence range, Equip host fold, Hand-piece Thefts, Unlanded hand copy, Fluct drawn land, free turns,
  pay refine, Three Tree City, INT-9, Sacrifice claims, ...). Another agent owns W1-1. Fix only failures in YOUR
  branch's new tests (prefix named in your task) and any failure your branch newly causes vs its base's run (compare the
  two failure lists). Branches cut from `wip/counterspells-cards` d79a583d9 have a GREEN base (run 51675859795): any
  failure there is the branch's.
* Context rule: past ~250K tokens, finish the current fix, commit+push, write `logs/control-decks/ci-fix-<group>-handoff.md`
  (per branch: last pushed SHA, CI run id + state, remaining errors), stop.

## Final report (compact)
Per branch: final SHA, CI run id and result (compile OK? new tests pass? remaining failures and whether base-inherited),
the fixes made (one line each), anything that changed behaviour (should be nothing beyond the batch's intent), and any
issue the integrator must know (layout numbers to confirm on GCC, a design question).
