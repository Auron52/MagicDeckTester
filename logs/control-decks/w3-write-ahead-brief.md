> **SUPERSEDED (USER 2026-12-25): never wait on Windows CI and never use it as the compile oracle.** CI results are notifications only. Compile locally (lane or burst build). An agent whose only remaining work is "waiting on CI" reports and stops.

# Control decks: W3 (duel architecture) write-ahead agents: common brief

You write the code for ONE W3 duel-architecture package ahead of time, uncompiled, so the serial integrator can
cherry-pick it later. CPU is scarce; your judgement is the point.

## Read first
1. `/workspaces/MagicDeckTester/CLAUDE.md` (binding).
2. `/workspaces/MagicDeckTester/logs/control-decks/write-ahead-brief.md` -- the common write-ahead rules (no builds,
   commit often, push only your own `wip/` branch, handoff at ~250K / never above 400K, final-report shape with an
   integrator first-compile checklist, USER rulings verbatim). Everything there applies, EXCEPT the base and naming:
   * **Base:** `wip/counterspells-cards` d79a583d9 (= I1: R0, R1, R2 on top of the stage-3 duel tip
     `wip/duel-stage3-final` 2fb1076b4). Your worktree `/workspaces/MagicDeckTester/.claude/worktrees/w3-<pkg>` on
     branch `wip/w3-<pkg>` (already created for you).
   * **Test prefix** `W3-<PKG> `, test file `test/unit/test_w3_<pkg>.cpp`, added to mtg-test in CMakeLists.txt.
   * **Handoff file:** `logs/control-decks/w3-<pkg>-handoff.md`.
3. `docs/design/duel-control-response-architecture.md` (the design: sections 1-13; your package's rows in section 11)
   and `docs/design/control-decks-integration-plan.md` section 6 (the W3 table). Also, as your package needs:
   `docs/design/duel-stack-priority.md`, `docs/design/duel-hold-vs-deploy.md`, `docs/design/duel-provider.md`.
   The design docs were code-read at 2fb1076b4; verify every `file:line` against your tree.

## Duel rules that bind you (in addition to the goldfish ones)
* **No greedy pick inside the search window** -- a window/menu decision with search depth remaining is searched; a
  provider may only ORDER or RESTRICT (a sound fold) options. "Pass / do nothing more" is always an option.
* **Both routes agree:** the in-process route and the split route (`src/duel/DuelSplit.inc`, `DuelWire`, `DuelChannel`)
  must produce the same game. If your package cannot wire the split route yet, record a named GAP kind (the existing
  gap mechanism) and say so -- never let split silently diverge.
* **Duel default identity:** with your package's new behaviour unreachable (no card of yours in either list), the 300
  duel games must stay byte-identical, and goldfish/control identity must hold. Say in your report which decks' duel
  play you expect to move and why.
* **Hidden information:** never read the opponent's hidden zones (hand, library order) in a search except through the
  existing non-clairvoyant models (nck samples, the open list). The K-sample machinery (`nck`) is the route.
* **Prices, not gates:** a cap on an enumeration is a budget price (inert at unlimited budget).
* **Human side:** every new decision a human can face gets a viewer prompt or a named deferral (`tools/play/DECISIONS.md`
  + `scripts/audit_viewer_decisions.py`); R9 is the general package, but do not leave a human silently auto-picked.
* **Sibling W3 agents run at the same time** on other packages off the same base and will touch
  `OpponentResponses.cpp`, `DuelRunner.cpp`, `DuelResponse.h`, `DuelSplit.inc`, `DuelWire.*`. Keep your edits local and
  self-contained (new functions/files where possible, small marked hooks `// W3-<PKG>:` in shared code), so the
  cherry-picks conflict trivially. Do not build another package's piece; note overlaps in the report.
* The duel stack being validated now adds two commits on top of 2fb1076b4 (Parallax Wave after-blockers answer:
  `src/ai/duel/OpponentResponses.cpp`, `src/duel/DuelSplit.inc`, `src/duel/DuelRunner.cpp`, `src/ai/Combat.cpp`;
  scratch-copy race hook/switches: `src/duel/DuelRunner.cpp`). They are on `wip/duel-stage3-stack`; read them
  (`git show 912b4eec3 d9e83d81a`) so your hooks will not fight them.

## USER rulings (verbatim where quoted)
* "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling." (2026-12-22)
* EE attacks with the animated Parallax Wave every turn unless the opponent has a hexproof creature or a punisher
  (2026-12-24).
* All others: `logs/control-decks/USER-RULINGS.md`, and the architecture doc's section 13 defaults (U1 default (a):
  the exchange runs in the responder's process with one nested `window_x_op` message).
