
# W3 pre-compile review B: eot / ldf / off / modal / trig (2026-12-25)

Done by reading only; nothing was built. Five Opus reviewers worked in parallel, one per branch; each branch's fix
commit is pushed to its own wip branch. Base d79a583d9, except modal, whose base is wip/ctl-p4 bc8d7816e.

| branch | old tip | review commits (pushed) | new tip |
|---|---|---|---|
| wip/w3-eot | 3e310f8df | aa4dcfd95 (core), b418b7b51 (light-up, REQUIRES wip/ctl-w1, pick after 49d773fb0) | b418b7b51 |
| wip/w3-ldf | ef331c3a8 | fedc08acc | fedc08acc |
| wip/w3-off | 5bb361763 | d7fecbc27 | d7fecbc27 |
| wip/w3-modal | 86a9a4cd4 | 6166387df | 6166387df |
| wip/w3-trig | 21d533405 | 528705bde | 528705bde |

## Required rule fixes (all three done)
- **W3-OFF removal window rule -> `MTG_DUEL_REMOVAL_WINDOW_RULE`, default OFF** (OffTurnResponses.inc:65). With it off,
  every non-damage answer may target anything legal in every window; with it on, the author's narrowing applies.
  A human responder never gets the narrowing. Damage options keep the window rules already accepted for burn.
  Also: the Ratchet Bomb end-step-only tick was NOT a sound fold. Tick in response to a tapper, Null Rod, Stony Silence
  or Needle and you keep a counter; Time Stop or Sundial skips the end step entirely. It is now the default-OFF lever
  `MTG_DUEL_RATCHET_TICK_END_STEP`, and the tick is offered in every window.
- **W3-MODAL opponent draw -> searched by default; `MTG_MODAL_OPP_DRAW_DECKING_ONLY` default OFF.** There is one shared
  reader, `ModalOppDrawDeckingOnly()` in EngineFlags.h, used by both ModalOptions and the TurnSolver CollectActions
  modal block. Humans still always get it. **Structural exception:** a duel side's OWN turn (`state.duel_hex_search`)
  keeps decking-only. A non-decking forced draw on the projected library is not carried to the owner's real state, so
  offering it would make the two states silently diverge. Named partial gap `OPP-DRAW-CARRY`. Goldfish: inert,
  because no deck with these cards deals an opponent library.
- **W3-TRIG ward fold, now decided per effect kind (`ward::Via`):**
  - Activated abilities (Parallax Wave): fold kept. Declining is dominated by not activating, which keeps the fade
    counter.
  - Burn that can target a player: fold kept. Cast triggers, prowess and storm fire at cast time, so "cast at face"
    dominates "cast + decline".
  - Oblivion Ring's enters trigger: now SEARCHED, via an `OR<n>D` decline option in CollectActions. The Ring stays on
    the battlefield either way (Opalescence, Enchantress), so declining is not dominated.
  - Force of Vigor, Searing Blaze's creature half and Needle Drop: still pay whenever able, as a stated approximation
    (no face option; the engine has no play-readable cast-matters predicate). Counted in `ward::t_approx`; named GAP.

## Other fixes (by branch)
- **EOT aa4dcfd95:**
  - Hullbreaker defect was real. A human responder's off-turn own-cast bounce could bounce a COPY of the other side's
    permanent. New `duelhook::t_offturn_own_cast` scope; `FireBounceTriggerInstance` declines on every thread, so
    engine play is byte-identical. Named gap.
  - Brinelin added to `PutUnsupported` (its enter-bounce queue is never drained by PutFromHand).
  - Flash option (d) installs `HumanResolutionScope`.
  - b418b7b51: human typecycling find under `HumanResolutionScope`.
- **LDF fedc08acc:**
  - Land-counterfactual cache made thread-safe (mutex + call_once), needed beside the srace scratch-thread forecasts.
  - Starting lands limited to `fc.start`, which protects identity.
  - E8 library vs zone-hand: no card can now sit in both hand and library.
  - Library-reader mill no longer double-counts a card that crossed as Discard.
  - New gap `LDF-HAND-UNSCOPED`, plus a new optional wire key `Given::zone_hand`.
  - MSVC includes.
- **OFF d7fecbc27:**
  - Compile error: an anonymous-namespace `NoteGap` redeclaration in DuelRunner.cpp would have given an ambiguous call
    or an undefined reference. Removed.
  - Maze untap was being undone by the late attacker tap in ResolveCombatDamage. Fixed with `JornKeepsUntapped`
    (shared by executor, rollout and scorer).
  - Split gap `active_combat_split` was never counted: `ActiveAfterBlockersPut` never runs on the split route. Now
    counted in EmuWindow/RemoteWindow.
  - `OffTurnActiveWindows` read too early (tapped Maze, Maze in hand). Fixed.
  - `maze_shield_eot` folded into every key that folds `temp_base_set`; the author had only touched FungibilityKey.
  - Compiled-out families now call their branches' shared resolvers (P18 Jaya, W1-4 Ratchet, P1b Gorilla).
- **MODAL 6166387df:**
  - FoF separator scorer called Determinise AFTER placing the revealed cards, so every split scored the same. It now
    determinises first.
  - Stale per-window thread-locals in the separator: now set and restored.
  - peer_fb emulation matched the full search instead of the split. It now behaves as the split does, with
    GAP `opp_choice_split`.
  - `duel_lent` exported and imported in the scratch export: steal split parity.
  - `sizeof(GameState)` assert updated 1896 -> 1920.
  - DECISIONS.md corrected.
- **TRIG 528705bde:**
  - Ward paid through the raw `TapForCostSharedOnce`. It now pays through `TapForCostDirect`, with a rollback if
    payment fails.
  - Land-search pin alignment for countered attack triggers.
  - Umbra choice is a stated approximation (first in battlefield order; CR 616.1 gives the controller the choice) with
    a named deferral.
  - Tests for the decline branch and the `OR<n>D` pin.

## Integrator flags
- **Wire `kVersion` collision:** LDF=2, MODAL=3, R45=3. MODAL already reserves LDF's 5 MsgKinds before Steal, so its
  enum hunk is a superset. Merge order P4 -> LDF -> P8 -> MODAL, then renumber R45 (4). The kMsgNames static_assert
  keys on the last kind.
- **`sizeof(GameState)` asserts are all hand-computed and collide:**
  - LDF 1920 and MODAL 1920 (each +24 from 1896);
  - R3 1944 (Player 216 -> 240);
  - HOLD 1992.
  - Recompute at each merge step. LDF wants `duel_send_zones` to sit in padding; confirm.
- **EOT light-ups are NOT guarded.** Pick them in branch order, after core 0da68f5c1 + aa4dcfd95:
  - 1020b3153 (w1-3);
  - 49d773fb0 + b418b7b51 (w1);
  - 36fc1cfd8 (p8);
  - 3e310f8df (p5).
  - wip/ctl-w1 adds `mandatory, exclude_number` to `FireBounceTriggerInstance`. Resolve as
    `if (duelhook::t_offturn_own_cast && !mandatory)`.
  - 9 other own-state `FireOnCastTriggers` sites in OpponentResponses.cpp need the same one-line scope as their
    branches land.
- **OFF:**
  - Flip each `MTG_W3OFF_HAVE_<branch>` as its branch lands, and add fail-without/pass-with tests per family.
  - Decks that override `DuelResponseWindows`/`Menu` (EE) must call `opresp::OffTurnWindows`/`OffTurnMenu` themselves.
  - Gorilla uses `GorillaShamanCostFor` (ignores cost modifiers); P1b has `GorillaShamanCostNow`.
  - The pre-existing Q9 Vial put still diverges on split without a counted gap.
- **TRIG:**
  - Merge after r3. Conflicts at the end of OpponentResponses.cpp/.h; keep both.
  - `TrigKindBit` duplicates R3's `duelresp::KindBit`; keep one.
  - Wire `TrigContinuation` from R3's GenericWindowY trigger branch. It must set `site.countered` and offer no counter
    where `!site.counterable`.
  - Once a trigger answer exists, RunDuel's priority-hook condition and LocalPeer's `y_st`/`y_ai` must include
    `trig_mask`.
  - Ward gaps: ETB-removal creatures, Path/Swords, bounce and Magnetic Theft never ask for ward. A responder never
    prepays ward, so EE's Wave can't exile a warded attacker on the opponent's turn. Ward settles at resolution, after
    the opponent's window.
  - cards.json bracket notes for the 6 ward cards still say "inert".
- **MODAL:**
  - C9: a counter-ability plan at a CastTrigger site sets `o.counter = Graveyard`, but `site.spell` is null there. It
    must set `site.countered` and move nothing once R3b/TRIG open S1.
  - The `s1_trigger` filter drops Sublime's other plans at trigger points (lossy); remove it when S1 opens.
  - Pre-existing: the duel projects the opponent library only for mill/exile decks, so Charm/Sublime can never deck
    the opponent on a duel own turn. The fix is a `ReadsOpponentLibrary` entry plus a carried draw (`OPP-DRAW-CARRY`).
  - First compile: `-tc='W3-MODAL*'`, `-tc='P4*'`, 300-duel identity, a steal duel split vs in-process, and a FoF duel
    split vs peer_fb.
- **LDF:**
  - Lock the `*lazy_cpu_us +=` in the land maker when merging with srace's locked booking.
  - The counterfactual also fires on Wasteland/Strip sacrifice and on manlands or Dryad Arbor dying in lookahead
    combat. Include those pairings in the A/B.
  - `ResampleOpponentHidden` uses independent shuffles, not `DeterminiseSample`'s disjoint segments.
  - Once a consumer turns the zone hand on, every `players[1].hand` reader changes meaning. In particular, the viewer
    would show the sampled hand to a human as if it were real (R9).
  - `RealHandScope` must wrap only the discard itself.
  - The P20 Syphon Mind owner discard needs a viewer prompt or deferral.
  - Regenerate FcDiagMembers.inc.

## Cross-branch overlap: the same functions touched
- **DuelChannel.h/.cpp: LDF vs MODAL** in `MsgKind`, `Given`, `MsgKindName`, `Project`, `Diff`, `Apply`. This is the
  real conflict. LDF also touches `LookaheadOpponentCombatImpl` (so does HOLD). EOT and MODAL both touch `TricksOf`.
- **DuelWire.h/.cpp: LDF vs MODAL (vs R45)** in `kVersion`, `kMsgNames`, `GivenToJson`/`FromJson`, `ExportOf`,
  `ExportToJson`/`FromJson`. LDF vs MODAL in DuelProc.cpp `ImportScratch`. OFF touches only `MTG_PERM_FIELDS`.
- **Dominance.h / GameState.h: LDF, MODAL, R3, HOLD** (size asserts, new fields). OFF touches only `AtCleanBoundary`.
- **DuelSplit.inc:**
  - `YBrief`: LDF + TRIG.
  - LocalPeer/RemotePeer brief and install: LDF, MODAL, TRIG.
  - `EmuWindow`/`RemoteWindow`: OFF + TRIG.
  - `ServeYOp`: LDF + TRIG + R45.
  - `NoteGap` neighbourhood: OFF.
- **DuelRunner.cpp:**
  - `RunDuel`: LDF, OFF, MODAL, TRIG, R3 (all small hooks).
  - `RespCtx`: TRIG, R3, R45, HOLD.
  - `GenericWindowY`: TRIG, R3, R45, HOLD.
  - `ActiveAfterBlockersPut`: OFF + R45.
  - `MakeForecast`: LDF + HOLD.
- **OpponentResponses.cpp:** the functions are mostly disjoint.
  - EOT: `OwnActionOptions`, `CastOwnInstant*`, `PutUnsupported`, `BurnOptions`, `CycleResolveOwn`.
  - OFF: `Windows`, `Menu`.
  - MODAL: `ModalOptions`, `ModalAnswerOptions`.
  - TRIG and R3 both append after `ChainCopyBacks` (end of file).
  - R45: `CounterOptions`, `AnswerOptions`, `ExchangeMenu`.
  - OpponentResponses.h: end-of-file appends by EOT, OFF, TRIG, R3.
- **GameEngine.cpp `ResolveStack`: MODAL** (CastTrigger skips countered) **+ TRIG + HOLD.** TRIG also touches
  `CombatPhase`; OFF touches `CleanupStep`.
- **TurnSolver.cpp `CollectActions`: OFF** (trick-target key) **+ MODAL** (modal block) **+ TRIG** (O-Ring step), in
  distant hunks. `BuildSimKeyBase`, `FoldPhysicalCards`, `SimulateEndAndStartNextTurn`: OFF + HOLD.
- **SpellEffects.h:**
  - `FireBounceTriggerInstance`: EOT + ctl-w1.
  - `DestroyRemoveTogether`: TRIG (umbra) + P9's hook from ctl-p2.
  - OFF and TRIG are otherwise disjoint.
- **CardParams / BuildParamsFromJson / cards.json / audit_viewer_decisions.py `MAINPHASE_PARAMS` / DECISIONS.md /
  CMakeLists mtg-test:** adjacent appends by EOT, OFF, TRIG (+ R9). Trivial, keep all.
- **DuelHooks.h:** EOT and HOLD both append at the end of `namespace duelhook`.

## USER questions (each with the recommended default; none blocks the integration)
1. **`MTG_DUEL_REMOVAL_WINDOW_RULE`** (W3-OFF; default OFF, every target in every window). With it on:
   - after attackers or blockers, only attackers or their equipment and auras can be targeted;
   - draw step and beginning of combat: only noncreature permanents;
   - after a cast, only the spell's targets, and non-damage activations only when the spell threatens their source;
   - Puppetry, Crypt and planeswalker targets are window-restricted.
   **Recommend OFF** until the families land. Then run an A/B plus a d8 b0 check before any adoption.
2. **`MTG_DUEL_RATCHET_TICK_END_STEP`** (W3-OFF; default OFF, tick in every window). **Recommend OFF.**
3. **`MTG_MODAL_OPP_DRAW_DECKING_ONLY`** (W3-MODAL; default OFF, both draw targets searched). The narrowing removes:
   - deck-out set-ups;
   - safe casts when our own draw would deck us;
   - cast-trigger value;
   - card-count lines.
   **Recommend OFF.**
4. **Ward on spells with no face option** (W3-TRIG): Force of Vigor vs Summon: Leviathan, Searing Blaze's creature
   half, Needle Drop. They pay whenever able as a stated approximation until a searched decline option is built.
   Declining is only right with a cast-matters payoff. **Recommend shipping as is**, and building the decline option
   when Wizards / Archmage of Echoes lands.
5. **Q19** (carried over from W3-OFF): the active side's own after-blockers menu is built on the Q9 route; a human
   active side is a named deferral. **Recommend keeping it built**, with the deferral until R9.

---

# W3 pre-compile review A: r3 / r45 / r9 / hold (2026-12-25)

Done by reading only; nothing was built. The parent reviewed r3 and r45 itself (r45 rewrites r3's code); two Opus
agents reviewed the r9 and hold increments over a85cf0510. The branches are STACKED: r3 -> r45 -> {r9, hold}. Each
review fix was made on the lowest branch that has the defect and cherry-picked up. **Integrator:** when you replay
r9's or hold's increment over an r45 that already carries the review commits, the two picked commits come up empty --
skip them (`git cherry-pick --skip`).

| branch | new tip | review commits |
|---|---|---|
| wip/w3-r3 | 403b491c9 | 403b491c9 |
| wip/w3-r45 | 510c90737 | c3a21e124 (pick of 403b491c9), 510c90737 |
| wip/w3-r9 | 79ca9f512 | b6e26baf9, 776e323b6 (R9 agent); 5838d119a, 79ca9f512 (picks) |
| wip/w3-hold | f9e9448ee | 11f552c9b, 23a0eeb41 (HOLD agent); 374399106, f9e9448ee (picks) |

## wip/w3-r3

**Fixed (403b491c9):**
- `exch::LeaveCasting` to the graveyard skipped `MaybeReplaceGraveyardWithLibraryShuffle` and
  `FireGraveyardEntryTriggers`, which `ctrlinject::MoveCounteredSpell` applies. It now applies both. Inert at r3 (no
  option has a `card_number` until R5); HOLD's walk uses it too.
- `Exchange::PushYOp` ran `ApplyOwner` on the tracked Y state without `RevealLogPause`. That state is always a copy,
  and from R5 on the real path tracks `ys`, so Y-copy reveals/events and X's choosers could leak onto X's thread. Now
  paused. R9's WindowSpace-level pause (b6e26baf9) is redundant with it but harmless.
- `FovForecastMs` under D4 (`price_cfg` set) still tested Y's `r.unlimited`. It now tests the decider's
  `budget_ms == 0`. Inert at cap 2; it matters from R45 (X's put and X's exchange decisions in a duel where only Y is
  unbudgeted).

**Compile hygiene (read, no defect found):**
- Every call matches the tree: BoardIdentity, `FovScore::Add/RaceLess/<`, `SbaKillDeadCreatures(state, why)`,
  `RevealLogPause`, `duelhook::t_track_public`, `opresp::CanPayGenericActive/PayGenericActive`, `ScopedSideFlags`
  (DuelRunner.h), `RespCtx::OwnerPay/PitchChoice`, `PrioritySite` fields, `LookupCached(const Card&)`.
- `Memo` holds a `GameState` by value. It is complete via DuelChannel.h -> GameState.h.
- No designated initializers, VLAs or `and`/`or` tokens.

**Flagged for integrator:**
- **The cap-2 real path follows only `{res.y, res.x}`** (`ex.Follow`); a deeper decision falls back to candidate 0.
  - The cap-2 tree can contain one: X answers Y's tax counter with a NON-counter, then decides "pay" when the counter
    resolves. That decision is not flattened, because it follows an act, not a pass.
  - There the search can value "answer + pay" while play executes "answer + no pay". The one-level window made answer
    and pay exclusive, so this also breaks the cap-2 identity.
  - It needs a deck whose DuelCounterMenu offers a non-counter answer to a tax counter.
  - R45 removes it for engine sides (each decision is searched on the real path's node). R45's capped human path
    keeps it, and R9 deletes that path.
  - **Do not ship r3 on its own;** land the stack.
- **`Exchange::ChoicesOf`: a legacy tax counter whose payer is Y gives no choice** (it always counters). That is sound
  only under the U2 prune (X's tax counters are offered only when Y cannot pay). R45's ExchangeMenu keeps that prune.
  Lifting U2 (USER question below) needs a synthesized Y-payer choice: decider 1, `apply_owner` pays in Y's state,
  `apply_active` taps Y's projections.
- **`FovCounterStep` stays cap 2 through R45** (R5-FOV, a named deferral): Y cannot re-answer X's counter on its
  Force, because CastFov applies one answer. It is a completeness item; lifting it needs CastFov to walk the exchange
  as GenericWindowY's real path does.
- The `CastingEmpty` abort after a real exchange prints nothing (nit).
- Sizes are hand-computed: Player 216 -> 240, GameState 1896 -> 1944; HOLD's 1992 = r3 + 48.

## wip/w3-r45

**Fixed (510c90737):**
- **`xop::ApplyReal` (window_x_op Draw) did a raw `library.DrawTop()` into X's real hand.** The in-process real path
  draws with the option's `TrickDraw`. The split's real X therefore missed:
  - `cards_drawn_this_turn` and a deck-out's `player_lost_on_draw`;
  - the actual-draw observer (nc);
  - the draw sinks and the reveal log.

  The patch self-check would also name `cards_drawn_this_turn` as a gap on every split counter draw (Dismiss, Remand).
  ApplyReal now calls `TrickDraw` and reads the drawn cards off the hand. The new `xop::ExemptMirrored` copies the
  library and that draw bookkeeping into the patch's `pre`, at both sites (DuelSplit.inc's window path, CastFov's split
  path). test_w3_r45 checks that the real draw is counted.
- **WindowSpace's uncapped level-2 menu** built X's DuelCounterMenu without `ScopedSideFlags(x_cfg)`, which the deeper
  branch uses. In the split that ran under Y's levers. Now scoped.

**Checked by reading and found sound:**
- **AdmitWaves is a price:**
  - `share <= 0` gives INT_MAX, and it is never read at an unlimited budget.
  - It is monotone in the budget.
  - A node beyond the wave offers pass only, which is the horizon policy.
  - `dec == 1 && r.unlimited` is right, because X's own unlimited budget comes through `b <= 0`.
- **decide_uncapped:**
  - Each real decision is searched by its decider on the real path's node: no stale PV.
  - nc samples use `NcModelOf` for the other side's hidden zones, with `XBlindY` for X.
  - `Combine` sums per key over the samples.
- **Pass is first** at every node, including beyond the waves.
- **ExchangeMenu** keeps U2 consistent with ChoicesOf.
- **Deleted symbols:** none of SearchResponse, `resolves_after`, `OwnResolutionRuns` or `ResponderOwnerOps` is
  referenced anywhere in src/ or test/.
- **APIs:** every DuelXOp call (Library `RawAt` non-const, `DrawTop`, `insert`, `wire::CardToJson/ProtocolGap`), the
  nlohmann include and `HumanAsk` (namespace duel) resolve. DuelXOp.cpp is in CMakeLists.

**Flagged for integrator:**
- **AdmitWaves cost:** each admission enumerates the whole tree at the next level (`CountLeavesAll` at k+1, then
  `CountLeaves`) without a price. Measure it in the `[duel-exch-census]` before calibrating
  `MTG_DUEL_EXCH_LEAF_FLOOR_MS` (a numeric setting, default 1).
- **D2 contract:** CounterOptions and AnswerOptions no longer take the card from the hand, because the driver moves it
  via `card_number`.
  - Current consumers are fine:
    - build_answers' `payer_can_pay` reads mana only;
    - CounterOptions' `TapsOf(own, after)` reads taps only;
    - CastFov casts and leaves explicitly;
    - HOLD's walk does too.
  - Any NEW consumer that applies `pay`/`pay_active` outside the exchange must do the same, or the card stays in hand.
- **build_answers** (the capped human path, an existing shape) also lacks `ScopedSideFlags(x_cfg)`. R9 rewrote the
  capped path; check whether any copy survives.
- **Split logging:** the scratch's own real-path TrickDraw (X's SAMPLED card, before window_x_op swaps in the real one)
  runs unpaused in Y's process, so Y's reveal log or draw sink may record a sampled card name. Check one split duel's
  logs at first compile.
- **Y's own library order:** Y reads its own library order in the window search (`ys` = Y's real state; R9b leans on
  it for put-backs). That is clairvoyance about its own library, not the opponent's hidden zone. Determinise Y's own
  library for Y's decisions (R9 agent's finding).
- **`Exchange::CountRec`** de-duplicates on `BoardHash` alone (no `BoardsEqual`). It affects the price only.
- **Stated gaps (completeness, not questions):**
  - Y's non-counter options are not offered at deeper nodes (R6/R7).
  - Boros Charm's indestructible mode, a flashed-in Hexcatcher, and Sublime's counter-ability mode are not in
    ExchangeMenu.
- **Wire `kVersion`:** R45 = 3, which collides with LDF/MODAL (see review B's renumbering note).
- **Expected movers:** every deck with counters (uncapped exchange: a play change -> R5 A/B, backstop, d8 b0).

## wip/w3-r9 (R9 increment, a85cf0510..; reviewer: Opus agent)

**Fixed:**
- **b6e26baf9: use-after-free in R9b's replay op.** It captured an `OptPtr` that is a non-owning `exch::Ref` into
  GenericWindowY locals. The op now copies the `resolve_own` closure, as `OwnerOpsOf` does.
- **b6e26baf9: `Pending::own_describe` is now a `shared_ptr`.** The closures can hold a whole GameState.
- **b6e26baf9: `WindowSpace::ApplyOwner` runs under `RevealLogPause`.** It is also covered by the r3 fix above.
- **b6e26baf9 / 776e323b6: viewer priority stops.**
  - `PriorityAsk` now emits `held` (CR 117.3c) and `as_responder`.
  - The JS holds priority only after the human's own act.
  - It stops on the human's own object after a resolution.
  - Step stops apply only to a human responder.
- **b6e26baf9: choice-node prompts and DECISIONS.md.**
  - The prompts now name what they decide.
  - DECISIONS.md had called the human menu "unpruned". It now names two gaps:
    - U2 applies to the human X;
    - a human responder's non-counter instants are offered at the root only.
  - DECISIONS.md also gains an R9b `duel_owner_choice` row.

**Checks run:** `node --check` on duel.js and on index.html's inline script, and `viewer_decision_types_check.js`
(60 types), all pass. `audit_viewer_decisions.py` needs a deck argument, so it did not run.

**Flagged for integrator:**
- **R9b cost:** `ProbeOwn` runs `resolve_own` about 3 or more times per resolution per search path. Own choice nodes
  are priced only through the per-leaf `fc_n`. Measure it in the census.
- **R9b is a play change:** put-back, scry and Cyclone free-cast picks move from `OwnerPick` to the exchange leaf
  scorer. Expect Cyclone, Snow and Mill duels to move: A/B, backstop rows, d8 b0.
- **Split:** one extra `window_hand` round trip per taken window. It also fixes R45's bug where the menu was listed
  from a scratch hand.
- **Human games:** an engine X always samples a human Y's hand (USER Q5).
- **Conflict with hold:** GenericWindowY needs two one-line placements:
  - `r.hold_eot_after` and `HoldEotReset` go after `r.resolve_stack_first = ...`;
  - `r.hold_eot_after = false;` goes just before `r.resolve_stack_first = false;`.

  The `x_label` lambda and `fc_n = leaves` are gone in R9.

## wip/w3-hold (HOLD increment, a85cf0510..; reviewer: Opus agent)

**Fixed:**
- **11f552c9b: `BuildSimKeyBase` now folds `duel_fc_ctr` and `scripted_opp_reaction`** when they are non-empty, which
  happens only in a duel lookahead, so goldfish and control keys are byte-identical. Without it, two lookahead states
  that differ only in a Remand/Lapse strike shared transposition entries (unsound). The other four key sites already
  folded both.
- **23a0eeb41: the H0/H3 census counters are now reported.** They were saved and restored around every forecast and
  never printed. Now `[duel-hold] lookahead census: ...` at exit under `MTG_DUEL_HOLD_CENSUS` (default off), via
  `hold::CensusOn/Take/Add`. The per-hook land scan now runs only under the census.

**Checked by reading and found sound:**
- All calls and portability.
- The pass rank-0 at each reaction point.
- The wave orders in the unit tests (traced by hand).
- `MTG_DUEL_HOLD_REACT_UNITS`: inert when `g_decision_budget` is null; at a finite budget it stops only past wave 0,
  after the decision's own turn (turn-complete).
- The four levers: EnvOn default off; REACT_UNITS is an EnvInt defaulting to 2.
- No unbudgeted-only gates, and no hidden-zone reads outside the forecast model.

**Flagged for integrator:**
- **`sizeof(GameState) == 1992`** = r3's 1944 + 48 (two vectors).
- **H5 counter-replays are unpriced:** a full lazy forecast replay under the `ForecastCounterAlts` mutex, which goes to
  `lazy_cpu_us`, not the decision budget. Measure it; if large, charge it to the decision budget (still inert at b0).
- **Unpinned in-window crossings:**
  - Breakpoint enumeration and uncovered crossings play pass, or the playout rule if `MTG_DUEL_HOLD_PLAYOUT=1`.
  - The playout lever does not enforce "beyond the horizon only".
  - `react_unpinned` counts rollout turns too; a TurnSolver-side counter is needed to isolate in-window ones.
- **`MTG_DUEL_HOLD_WINDOW_EOT`** covers only GenericWindowY windows, not CastFov.
- **Stated model gaps:**
  - Pitch options with `pitch_count > 1` are dropped.
  - The walk has hard loop guards: `2*(hand+bf)+8` acts and follow-up depth 8.
- **Unit test risk:** `OppReactionBoundaryPinsForTest` crosses without a provider. Attach one if
  `SimulateEndAndStartNextTurn` dereferences it.
- **Hygiene:** FcDiagMembers.inc lacks `scripted_opp_reaction` and `duel_fc_ctr`.
- **Expected movers:** Cyclone (Remand, Brainstorm), Midrange Burn (Bolt), Merfolk (Vial, flash).

## Conflict surface among the four (stacked: only r9 vs hold are siblings)

- **DuelExchange.cpp:**
  - r3 creates it.
  - r45 adds `AdmitWaves`, `PriorityAsk` and `CountLeavesAll`.
  - r9 edits `Pending::N`, `ChoiceLabel`, `ChoicesOf`, `BeginResolve`, `ApplyChoice`, `FinishResolve`, `PriorityAsk`
    and `CountLeaves`, and adds `OwnOrFinish`, `ProbeOwn` and `AskHumanAt`.
  - hold does not touch it.
- **DuelRunner.cpp:**
  - `GenericWindowY` and `WindowSpace`: r3, r45 and r9 rewrite them; hold adds two lines.
  - `RespCtx`: r3 (`price_cfg`), r45 (`x_xop*`), hold (`hold_eot_after`).
  - `FovCounterStep`, `FovSpace` and `CastFov`: r3 and r45.
  - `ActiveAfterBlockersPut`: r45 (+ OFF from review B).
  - `FovForecastMs`: r3.
  - `PlayForecast`, `MakeForecast`, `CaptureHook` and `FovForecast`: hold only.
- **DuelSplit.inc:** r45 (`WindowXLibSync`, `ArmXOp`, `ServeYOp` `window_x_op`); r9 (window_hand fetch on X's first
  decision).
- **Dominance.h:** the sizeof asserts (r3, hold).
- **CMakeLists `mtg-test`:** r3, r45, r9 and hold append adjacent lines (keep all).
- **tools/play/DECISIONS.md:** r3, r45 and r9.

## USER questions (review A)

1. **The U2 tax-counter prune inside counter wars (USER-owned, LOSSY there; surfaced by the R45 author).** X's tax
   counters (Miscalculation, Hexcatcher, Wanderer) are offered only when Y cannot pay. In a deeper exchange that
   removes lines such as "tax-counter now, to drain Y's mana before its own counter". **Recommended default:** keep U2
   as it is (your existing ruling) and have the integrator build ChoicesOf's Y-payer choice, so that lifting U2 can be
   A/B'd with data.
2. **Viewer priority-stop defaults (R9 Q2).**
   - It stops at: the opponent's object on top; the opponent's declare attackers, declare blockers and end step; a
     human active side; the human's own object after a resolution.
   - It auto-passes at: the opponent's beginning of combat and draw step.
   - It never holds priority after the human's own act unless asked.

   **Recommended default:** keep them.

Not questions (status):
- `MTG_DUEL_EXCH_LEAF_FLOOR_MS` (default 1) and `MTG_DUEL_HOLD_REACT_UNITS` (default 2) are calibrated from the census
  at first compile.
- The HOLD levers `MTG_DUEL_HOLD_PAY`, `_PLAYOUT` and `_WINDOW_EOT` stay off until their A/B.
- R9b ships ON as a completeness change, validated as a play change.
