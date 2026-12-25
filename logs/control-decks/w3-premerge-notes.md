# W3 (duel architecture) text-level pre-merge onto the control pre-merge (wip/w3-premerge)

Base: e869c4072 (wip/ctl-premerge tip, compiles on GCC 13). Worktree `.claude/worktrees/w3-premerge`. No builds. rerere
enabled (resolutions recorded). Picks log: `logs/control-decks/w3-premerge-picks.log` (new <- original). Tools:
`w3_pick.sh` / `w3_continue.sh` (copies of the premerge ones pointed here), `w3_size.py` (sizeof-assert hunks: both
comment histories + a `PREMERGE-W3-SIZE` marker), `w3_listunion.py` (one-line JS list token union), and the existing
`premerge_set.py` / `premerge_union.py` / `premerge_fcd.py` / `premerge_audit.py`.

Every W3 branch is based on d79a583d9 (I1) except modal (wip/ctl-p4 bc8d7816e). I1 is in the base (ad2b0ea62 picked with
resolutions, so its patch-id differs; d79a583d9 docs = equivalent). `git cherry` per branch found no other commit of any W3
branch already in the base, so every branch's own increment was picked.

## Pick order (dependency order from the review notes)
LDF -> MODAL (MODAL reserves LDF's MsgKinds) -> r3 -> r45 -> r9 -> hold (stacked; R45 renumbered to wire 4) -> TRIG (after
r3) -> EOT (core 99ea/3a1d/0da6 + review aa4dcfd95, then light-ups 1020b, 49d7, b418b, 36fc, 3e31) -> OFF (last, so its
landed-branch switches see everything).

## Skipped picks
- c3a21e124 (r45), 5838d119a (r9), 374399106 (hold): re-picks of r3's review fix 403b491c9 -> empty, skipped.
- 79ca9f512 (r9), f9e9448ee (hold): re-picks of r45's review fix 510c90737 (already in as 8214d1956). Not empty because the
  WindowSpace level-2 hunk now sits beside my P11 line; the only conflict was that line; nothing staged -> `--skip`.

## Resolutions (file / hunk / kept / why)
- LDF 9d86f5f06: Dominance GameState assert (see sizes below). DuelChannel.cpp ArmCrossSide: P14/P15/P16 deck stamps, then
  LDF's `duel_send_zones |= ZoneReadsOf(*d)`.
- MODAL ec42596fb: DuelChannel.cpp TricksOf `combat`: W1-1 `bounce_target_permanent`, P1a `HasExactDestroyTarget(p)` AND
  MODAL `ModalCombatTrick(p)`.
- **MODAL 9161ebfdf vs LDF (the real conflict):** MsgKind enum = LDF's comment + `Discard..Emblem,` + MODAL's Steal comment +
  `Steal` (MODAL reserved exactly LDF's five, same order, so the numbers are unchanged). MsgKindName and kMsgNames: MODAL's
  superset (static_assert keys on Steal). Given fields, Diff (LDF DiffZones then MODAL's stolen loop), GivenFromJson: unions.
  kVersion 3 with both comments. Protocol doc 3.3: LDF's detailed text + MODAL's Steal description. (MODAL's Snapshot
  `CrossNumber`, Project lent-keep, Apply Steal, scratch `duel_lent` export/import all auto-merged beside P15's code.)
- MODAL d1ee68a80: index.html SUBDECISIONS token union (+fof_separate, opp_choice_pick).
- MODAL eb0e8d64c: ModalOptions: P11's `o.cast_def = d;` + MODAL's C9 comment.
- r3 eb4ac374c / MODAL 6166387df / hold 4b762fbab, 7445773e6 / LDF: sizes (below).
- **r45 e317e4771: wire kVersion 4** (renumbering LDF 2, MODAL 3, R45 4; R45 wrote 3). Protocol doc `window_x_op` row says
  "wire version 4; written as 3". FcDiagMembers.inc token merge (+casting).
- **r9 af1bcb35b: GenericWindowY** took R9's side (build_answers and the precomputed answer lists are deleted; X's menus are
  built per node in WindowSpace). The only base-side change there was P11's `DropLockedCasts(cast, 0, answers[y])`, so it
  MOVED: `DropLockedCasts(x, 0, ...)` after X's level-2 DuelCounterMenu, and `DropLockedCasts(x, n.holder, ...)` after the
  deeper nodes' DuelExchangeMenu (new coverage: the uncapped nodes are R45's, P11 never saw them). Marked `PREMERGE-W3`.
- r9 988bd0d9d (viewer): duel.js DUEL_TYPES = MODAL's fof_separate/opp_choice_pick + R9's four; index.html SUBDECISIONS +
  labels likewise (R9's isDuelDecision already routes MODAL's two); audit: ours (Mind Twist, Foil rows) with R9's FoW
  wording; DECISIONS.md: MODAL and R9 sections both.
- r9 x hold placements (review A): auto-merged as specified -- `r.hold_eot_after` + `HoldEotReset` right after
  `r.resolve_stack_first = ...`, and `r.hold_eot_after = false;` beside `r.resolve_stack_first = false;` (the second
  `resolve_stack_first = false` site is ActivePutSpace's, unpaired in hold's own tree too).
- hold 4b762fbab: BoundaryFan::RecordOnState takes P17's `doth_ext` AND HOLD's `react_pins` (in that order); its one caller
  passes `&best.doth_ext, best.react`.
- **hold 7445773e6 vs LDF in LookaheadOpponentCombatImpl:** LDF's land counterfactual first; when it applies,
  `csrc.ctr = nullptr` (H5 has no replay of a land counterfactual; "null = none available" falls back to H3's struck model)
  `PREMERGE-W3`; otherwise HOLD's indexed alt loop (sets csrc.ctr/base). HOLD's later `duel_fc_ctr` override then LDF's
  `k == 1 && land` block as merged. Forecast struct: LDF start_lands/removal + HOLD ctr.
- TRIG c7ba9478b: burn resolution: E8's creature-target re-check, then TRIG's `ward::Settle` (a fizzling spell pays no ward).
- TRIG 200b4f720: DestroyRemoveTogether spared loop iterates TRIG's umbra `list` with P9's `|| ConsumeRegenShield(...)`.
  Umbra replaces before a shield is considered (CR 616.1 leaves the order to the controller; keeping the shield is never
  worse).
- TRIG f4b8ac913: OpponentResponses .cpp/.h end-of-file: R3's ExchangeMenu then TRIG's TriggerResponses.inc / declarations
  (the include stays at global scope, as in TRIG's tree). GameEngine ResolveStack: MODAL C9 and TRIG added the same
  `if (site.countered) continue;` -- one copy, TRIG's comment + a note.
- EOT 99ea74993: CardParams union (W1-5 + EOT). 3a1dbc5fd: W1-1's IsSink (IsSingleTargetBounceSpell) kept; EOT's removal of
  IsFlashCreature kept (no caller left). **aa4dcfd95: FireBounceTriggerInstance = `if (duelhook::t_offturn_own_cast &&
  !mandatory)` decline (review resolution), then ctl-w1's `!mandatory && ...` prune.** DuelHooks.h: HOLD then EOT blocks.
  3e310f8df: PutUnsupported = W1-4's `EntersAsCopy()` + EOT's Gearhulk clause.
- OFF 5cbbb9d4f: Combat.cpp both `prevented` tests = `CombatDamagePreventedNow(state) || RegenLeftCombat(...)` (E17/P9) `||
  MazeShielded(state, p)`; Dominance refusal = `RegenShields() != 0 || maze_shield_eot`; Blocking UnblockedDamage: W1-2's
  Master of Cruelties branch FIRST, then Maze (Maze prevents combat damage, not MoC's unblocked trigger); cleanup resets,
  Permanent bits, DuelWire fields, BuildSimKey mixes, DECISIONS: unions; audit: ours + OFF's Maze row.
- OFF 17f3a428f: Windows() = P9/P11/P10/P4 clauses + `| OffTurnWindows(own)`; Menu(): P4 ModalOptions then OFF OffTurnMenu.
- OFF d7fecbc27: `maze_shield_eot` beside P9's RegenShields at every key / refusal / parity site (unions; the two
  `return false` conditions carry both); DuelRunner: R45's ActivePutSpace kept, the `NoteGap` redeclaration dropped (the
  review's compile fix).

## Fix-up commits (mine)
- a11df2067: **keep R3's `duelresp::KindBit`, drop TRIG's `duelhook::TrigKindBit`**; `kTrigKindsMask` moved beside KindBit
  as `duelresp::kTrigKindsMask` (DuelResponse.h already includes DuelResponseHooks.h); split, test and comments updated.
- 7d17e1265: **all nine `MTG_W3OFF_HAVE_<branch>` = 1** (W1, W1-2, W1-3, W1-4, P1a, P1b, P15, P18, P19 are all in the base).
  Each family's helpers checked to exist. Header kept until the first compile passes (a failing family can go to 0).
- a8d45e6b9: `PREMERGE-W3-SIZE` markers on both `sizeof(Permanent) == 344` asserts.
- 1386ea717: FcDiagMembers.inc gains duel_send_zones, duel_lent, duel_zone_ops, scripted_opp_reaction, duel_fc_ctr
  (Player::casting came with R45); the header comment (dropped by premerge_fcd.py's token merge at the R45 pick) restored.
  Token check vs e869c4072: nothing lost, no duplicates.
- 92e16ff09: **base defect, not W3:** `scripts/audit_viewer_decisions.py` did not parse at e869c4072 (two body-less loyalty
  `if` headers, IndentationError; two adjacent set tests, SyntaxError -- W1-2 29e9d664a + P16 14387cf88 + P18). One rule
  each now. **Drop on rebase if wip/ctl-premerge fixes it first** (it is not fixed there as of e869c4072).

- a665f3ca2: test_w3_off.cpp's three `CHECK(...maze_shield_eot)` cast to bool (GCC cannot bind a bit-field to doctest's
  `bool&`; the control compile's cb2a76e3e class). No other W3 test CHECKs a bit-field.

## Checks run (no build)
- `premerge_audit.py` threshold 1 over every pick: every flag is an intended reshape (size asserts, kVersion, list unions,
  the composed conditions, the one-copy countered skip, `&& !mandatory`); the two "missing" includes in 7445773e6 (<map>,
  <mutex>) were already present (LDF).
- No conflict markers anywhere; JSON data check after every pick; `py_compile` on every scripts/ and test/ .py (after
  92e16ff09); `node --check` on duel.js and index.html's inline script.

## Sizes (all `PREMERGE-W3-SIZE`, computed, MEASURE at first compile; base values measured by the control compile)
- `sizeof(Player) == 248` = 224 + R3 `casting` (std::vector<Card>).
- `sizeof(GameState) == 2144` = 2000 + LDF duel_zone_ops + MODAL duel_lent + HOLD scripted_opp_reaction + HOLD duel_fc_ctr
  (four vectors, +96) + 2 x Player growth (+48); LDF duel_send_zones assumed in the padding after duel_guide_reveals.
- `sizeof(Permanent) == 344` (Dominance.h, DuelWire.cpp) unchanged: OFF's maze bit is the 26th of the P9/P15/P18 run.
- StackEntry (424), Card (136), Plan (872): no W3 member change.

## First-compile fix-up list (for the integrator)
`git grep -n "PREMERGE-W3" -- src test` lists every marker.

### Will or may not compile / assert until checked
1. The three sizes above (Player 248, GameState 2144, Permanent 344) -- measure; never add deltas.
2. `MTG_W3OFF_HAVE_*` all 1 compiles nine families never compiled against their real branches. A family that fails can be
   set to 0 in OffTurnLanded.h while fixed. Then delete the header and the #if wrappers.
3. RecordOnState (TurnSolver.cpp): P17 `doth_ext` + HOLD `react_pins`; HOLD's BoundaryFan code (rx_ranks_ / Cross) was
   written against the fixed `ranks_[kDothPinMaxOrd]` arrays that P17 turned into vectors -- check every index.
4. `duelresp::kTrigKindsMask` (moved from core): any remaining `duelhook::TrigKindBit` in code arriving later.
5. LDF review: lock `*lazy_cpu_us +=` in the land maker when srace's locked booking (wip/duel-srace-forecast, NOT in this
   tree) merges.
6. GCC test bit-field trap: fixed for test_w3_off (a665f3ca2); watch for it in code arriving later.
7. FcDiagMembers.inc: W3 members appended by hand (rule above); also the HOLD review's hygiene note is now covered.

### Integration wiring owed (compiles, intent incomplete)
8. OFF: fail-without / pass-with tests per family (test_w3_off.cpp only prints the switches). Decks overriding
   DuelResponseWindows/Menu (EE) must call `opresp::OffTurnWindows/OffTurnMenu`. Gorilla in OffTurnResponses.inc uses
   `GorillaShamanCostFor` (no cost modifiers); the planner wraps it in EffectiveActivationCost and P1b has
   GorillaShamanCostNow -- check PushAbility applies the modifiers. Q9 Vial put still diverges on split without a gap.
9. EOT review: the other own-state `FireOnCastTriggers` sites in OpponentResponses.cpp need `OffTurnOwnCastScope` (2 of
   ~22 sites have it: EOT's own; the reviewer counted 9 that need it but did not list them -- classify which casts run in
   the responder's state on the other side's turn).
10. EOT x MODAL R8: R8 installs `oppchoice::t_real_pick` only for X's real state (DuelModal.inc), so EOT's end-step Fact or
    Fiction cast by the RESPONDER still gets the predicted separation (EOT's stated deferral can now be closed).
11. TRIG: wire `TrigContinuation` from R3's GenericWindowY trigger branch (set `site.countered`; no counter where
    `!site.counterable`); once a trigger answer exists, RunDuel's priority-hook condition and LocalPeer `y_st`/`y_ai`
    include `trig_mask`. Ward gaps and the six cards.json "inert" brackets (review B).
12. MODAL C9: a counter-ability plan at a CastTrigger site must set `site.countered` (site.spell is null there) now that R3b
    / TRIG open S1; remove the lossy `s1_trigger` filter on Sublime's plans when S1 opens. OPP-DRAW-CARRY.
13. LDF x HOLD H5: a line that both removed a starting land and returned a counter-struck spell: H5's `duel_fc_ctr`
    override replaces the land counterfactual's turns for later turns (`land != nullptr` block still runs on k == 1).
    Decide the composition when H5 is validated.
14. P11 cast locks now also filter the uncapped exchange nodes (new behaviour on R45's nodes; inert without a lock card).
15. R45: AdmitWaves census cost before calibrating `MTG_DUEL_EXCH_LEAF_FLOOR_MS`; D2 contract (pay/pay_active no longer take
    the card from hand); split logging of X's sampled draw; Y's own library order (determinise). R9b cost (ProbeOwn) and
    play change. HOLD: H5 replays unpriced; `MTG_DUEL_HOLD_REACT_UNITS` calibration; `OppReactionBoundaryPinsForTest`
    without a provider.
16. Expected duel movers at the first duel smoke (from the reviews): every deck with counters (R45 uncap, R9b), Cyclone /
    Midrange Burn / Merfolk (HOLD), EE / Stompy / Cyclone (LDF), ward/umbra decks (TRIG). Goldfish/control identity should
    hold (every W3 change is duel-gated or a fold of a field that is never set outside a duel).
17. The base defect fixed in 92e16ff09 (audit script) -- tell the wip/ctl-premerge owner.
