> **SUPERSEDED (USER 2026-12-25): never wait on Windows CI and never use it as the compile oracle.** CI results are notifications only. Compile locally (lane or burst build). An agent whose only remaining work is "waiting on CI" reports and stops.

# Control decks: write-ahead batch agents (W1-2, W1-3, W1-4, P1a): common brief

You write the code for ONE build batch of the control-deck project ahead of time, so that when the box is free the
serial integrator can cherry-pick your branch into the integration worktree and build it incrementally. CPU is the
scarce resource right now; your judgement is the point. Opus-level care is expected.

## Base brief: read it, it still applies except where changed below
`/workspaces/MagicDeckTester/logs/control-decks/w1-1-agent-brief.md` -- every rule there binds you (no greedy pick in
the search window, executor/rollout LOCKSTEP, heuristics only in a DecisionProvider to restrict/order, "do nothing
more" always offered, EnvOn flags, mtg-rules/mtg-ai skills, the drafts are STALE so verify every claim against your
tree, card text only from the verified Scryfall cache, byte-identity for existing decks except E-items, each E-item its
own commit with a static audit of which suite decks it moves, cards.json + scryfall_reference.json rows, CardParams
registration everywhere a key is listed, doctest unit tests that fail without / pass with, viewer choosers, duel
reachability with deferrals noted in the oracle bracket, the final-report shape).

## What is different for you
* **Your worktree:** `/workspaces/MagicDeckTester/.claude/worktrees/ctl-<batch>` on branch `wip/ctl-<batch>`
  (full checkout), created off `wip/ctl-w1` 39638cb25. That base holds the W1-1 batch (Wizards + typecycling +
  bounce) which is **written but not yet compiled**: another agent is compiling and fixing it in
  `.claude/worktrees/control-w0` right now. Treat W1-1's new code as provisional; do not edit W1-1's files beyond
  what your batch needs, and never touch the control-w0 worktree or any other agent's worktree.
* **Do NOT build** (no `./build.sh`, no cmake, no compiler runs). Write carefully: grep every identifier, signature
  and include you use, mirror existing code shapes.
* **Test-case prefix:** `<BATCH> ` (e.g. `W1-2 `, `W1-3 `, `W1-4 `, `P1a `) and test file
  `test/unit/test_ctl_<batch>.cpp` (one or more), added to `add_executable(mtg-test ...)` in `CMakeLists.txt`.
* **Commit often; you MAY push your own branch** (`git -C <wt> push -u origin wip/ctl-<batch>`) so the work survives
  a container loss. Never push any other branch (never `feature/control-mode`, never a shared branch). Never commit
  files under `logs/`.
* **Other write-ahead agents run at the same time** on sibling batches off the same base (W1-2 pinger/walkers, W1-3
  spell resolvers, W1-4 permanents/statics/copy, P1a typed destroy spells; second wave: P2 destroy-all/sweepers,
  P9 regeneration shield, P11 cast-lock, P20 opponent discard). Stay inside your batch's cards and
  E-items (the plan's section 3/5 rows). Where you must touch a shared hot spot (`SpellEffects.cpp`,
  `CardDatabase.h/.cpp`, `cards.json`, `CMakeLists.txt`), keep the edit local and self-contained (append your params
  in a block with a `// <BATCH>:` comment, put card entries beside similar cards) so the later cherry-pick conflicts
  stay trivial. If you find a mechanism another batch also needs, implement your part and note the overlap in the
  report rather than building the other batch's piece.
* **Handoff file:** `logs/control-decks/<batch>-handoff.md` (on the ~250K trigger; 400K never-exceed).
* **Extra report item:** a short "integrator first-compile checklist": the files/lines most likely to need compile
  fixes, and the order to validate (units filter, byte-identity probes, any duel probe).

## USER rulings in force (verbatim where quoted)
* No greedy pick inside the search window; heuristics only in a provider to restrict/order (CLAUDE.md, 2026-09-30).
* "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling." (2026-12-22) --
  so any lossy prune you propose ships default OFF and is listed as a USER question with its data plan.
* Completeness: a budget may re-price work, never make a line unfindable at unlimited budget (2026-10-06). A cap on an
  enumeration is a budget PRICE (inert at unlimited budget), never a hard gate. (Parent ruling applied in W1-1: the
  Naban/Archmage 128 cap became a budget price.)
* Sound identity/dominance folds may live in the engine and default ON (e.g. Channeler's goldfish bounce restriction).
* Wizards legend rule: "Yeah, I think it's fine to just keep the card when you have a legend. I don't think there is
  any benefit to keeping the token in the deck." / "Technically that should probably be a provider prune rather than
  a forced decision, though, since it is possible some other deck could have a reason to keep the token."
* Everything else: `logs/control-decks/USER-RULINGS.md` and the plan's section 8 defaults.
