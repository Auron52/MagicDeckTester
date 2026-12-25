# No-greedy closures (wip/ctl-nogreedy) -- handoff

Worktree `.claude/worktrees/ctl-nogreedy`, branch `wip/ctl-nogreedy` (pushed), base 2ae88fdb5 (wip/ctl-premerge tip at
creation). Nothing built: every commit is written without a build. The brief said: *"Write the code only; do not
build."*, *"DO NOT BUILD. The CPU is booked. Check every identifier against its real declaration in the tree."*,
*"Commit each item on wip/ctl-nogreedy and push that wip branch. Never push feature/control-mode."*, *"Do NOT touch the
ctl-premerge worktree."*, *"keep each change local and self-contained, one commit per item"*, *"Leave any USER-owned
choice as recorded in the checkpoint's open questions, with its default."*

## Done (one commit each, cherry-pick in this order)
- 5c7955b5a P1b: dig / proliferate-pinned plans fanned over the combat destroy ranks (product).
- ca12c3dbc P17: Well of Lost Dreams X decided in base-128 digits (no 128/256 cut); kDothPinMaxOrd checked (not a gate).
- 004769440 P17: Curse of Misfortunes "search and find nothing" (CursePutFailToFind, menu's last entry).
- 544ecfce5 P18: Chandra Ablaze -2 pins EVERY madness trigger (TapDiscardPin::mad_extra, ResolvePendingMadness `extra`).
- c22379553 P9 wiring: Pillage's "can't be regenerated" honoured (destroy_target_no_regenerate -> may_regenerate).

## Remaining, in order (both need ONE new plan -> state pin; no spare bits exist)
1. **P1b: the SECOND combat destroy trigger in one combat** (two Deus, Trygon carrying the Sword). Today
   `FireCombatDamageDestroy` (SpellEffects.h) reads bits 12-15 of `scripted_combat_dig` once; the next trigger reads 0
   = the provider's front (counted `g_typed_destroy_unpinned`). The int32 pin is full: dig 0-11, destroy 12-15,
   proliferate 16-30, sign bit = "none". Design: a new pin `Plan::combat_destroy_ext` (int) /
   `GameState::scripted_combat_destroy_ext` (int32): 4 bits per ordinal for destroy ordinals 1..7 (rank + 1),
   spent one ordinal per trigger after ordinal 0 (shift), cleared with the combat pin at the end of combat damage
   (Combat.cpp `SpendCombatDigPin`) and at both turn starts. Fan in TurnSolver's "SEARCHED COMBAT DESTROY TRIGGER"
   block: when a plan can bring 2+ triggers (count present kinds: two attack-capable Deus/Trygon, or a Sword host
   that itself carries a trigger), cross ordinal 1 over the same width W (StatePinVariantRanks per digit), priced
   with ChargeDecisionUnits per extra variant (inert at unlimited budget).
2. **P18: Monument to Endurance's mode at the CLEANUP discard** (`ResolveDiscardModalTriggers`, cause "cleanup",
   counted `g_monument_cleanup_default`). In window: the cleanup discard itself is searched (Plan::discard_choice), so
   its Monument modes must be too. It is NOT among the checkpoint's open USER questions; the P18 doc's Q2 asks it,
   but the no-greedy rule settles it and the brief asks for it to be searched. Design: a plan pin carrying the
   Monument mode sequence for the cleanup sheds (same "<id>=<seq>" shape as TapDiscardPin::mon, or a packed int: 2 bits
   per trigger, mode + 1), installed into `g_monument_pin` around the cleanup discard in BOTH worlds (GameEngine.cpp
   ~2352, TurnSolver.cpp ~92943, AIEngine.cpp ~13231 trial), fanned where discard_choice is fanned (one sequence per
   MonumentModeSeqs(state, me, hand - 7)). It could share the new int with item 1 (disjoint bit ranges, each consumer
   clears its own bits), halving the plumbing.
   Note: `scripted_discard_choice` pins only the FIRST cleanup shed; later sheds take the ranked default (a
   pre-existing in-window greedy, outside this brief -- flag it).

### Plumbing sites for a new plan -> state pin (mirror `combat_dig_choice` / `scripted_combat_dig` at each)
Plan side: TurnSolver.h:2167 (decl); AIEngine.cpp:776 (has-pin), 820 (state matches pin); TurnSolver.cpp 1071, 1764
(dump), 33507 (plan key fold -- MUST fold), 33922, 34001, 69419 (equality), 92049, every base-plan skip list
(109834, 109926, 110087, 110213, 110367, 111714, 111831, 111949, 112102, 112305, 112600, 114322), 113517, 114397,
116816, 117099 (diff), 141939 (json), 156026 (plan -> state apply).
State side: GameState.h:2435 (decl; find padding or re-measure); FcDiagMembers.inc (add the member); Dominance.h:1172
(fold -- MUST fold, value-gated) and the sizeof(GameState) == 2000 assert (re-measure; never add deltas);
DecisionProviders.cpp:49964 (key); TurnSolver.cpp 93141 (clear), 120318 (mix), 125255, 149264 (diff), 155805 (json);
GameEngine.cpp:690 (clear); DuelRunner.cpp:3231 (fresh copy); Combat.cpp:921-927 (spend at end of combat).
Plan size: kPlanDomAssertedSize (872) -- re-measure. Line numbers are at c22379553 (from `git grep -n "combat_dig_choice\|scripted_combat_dig\b"`; re-grep after any rebase).

## Also found, not done (report to the parent)
- Jaya Ballard's `no_regen` ("can't be regenerated this turn" on a creature it damaged): needs a per-Permanent
  this-turn bit read by the shield chokepoint (Permanent size assert 344). A rules gap now that P9's shield is live.
- Terror's "can't be regenerated": its `destroy_target_creature` JSON param is read by no resolver (conjure-only
  target, Garth One-Eye); inert.
- Defense of the Heart's put menu is capped at 128 ranks (DothUpkeepPutList `kDothPinRankMask + 1`): the same
  representation cut the Well had; the digit technique (P17WellXDecide) would close it. Pre-existing, not P14/P17.
- The Harbinger dig axis's kCombatDigProductCap = 27 ("latest ordinals take the front past it") is a cap acting as a
  gate (pre-existing, Beasts).
- P9 USER question stands: duel RegenOptions prune "never a second shield on one creature" (possibly lossy).

## Running jobs
None.
