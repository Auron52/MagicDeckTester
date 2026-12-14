# Stage 1b: the two-process duel -- implementation plan and status

Owner branch `wip/duel-viewer-proc`. Design: `docs/design/duel-references.md` 3.2 and 8 (stage 1b). Wire:
`docs/design/duel-protocol-v1.md`. This file is the checkpoint for the work: what exists, what is next, in order.

## 1. Done (stage 1a, and the 1b building blocks)

| piece | file | tested by |
|---|---|---|
| `mtg --version` (protocol, commit, HEAD:src tree, src dirty, build mode, compiler) | `cmake/BuildInfo.cmake`, `src/main.cpp` | run it |
| wire v1 codecs: Card, Permanent (X-macro of every member), PublicView, Msg (+ life events, gifts), Given, block Plan, CombatView, public-state export, patch edits; enum names, hex64, ProtocolGap | `src/duel/DuelWire.{h,cpp}` | `test/unit/test_duel_wire.cpp` |
| wire LOOPBACK in the in-process duel (`MTG_DUEL_WIRE_LOOPBACK=1`): every PublicView and Msg crossing goes encode -> JSON text -> decode | `src/duel/DuelRunner.cpp` (`Loop`) | identity run: loopback == plain |
| scratch-state import from an export (`ImportScratch`) | `src/duel/DuelProc.{h,cpp}` | `test/unit/test_duel_proc.cpp` |
| NDJSON frame channel, per-session demux, request / reply with NESTED callbacks (`FrameChannel`, `WireSession`), the server child spawn (POSIX) | `src/duel/DuelProc.{h,cpp}` | `test/unit/test_duel_proc.cpp` (pipe pair, nested `blocks` inside `turn`) |

## 1b. Status 2026-12-09: the split driver and server exist (`src/duel/DuelSplit.inc`)

`DuelSplit.inc` is included at the end of `DuelRunner.cpp` (it reuses the anonymous-namespace machinery without
moving it; `RunDuel` is untouched). The shape differs from section 4's first sketch and is SYMMETRIC: one half-turn
(`Half`) always runs in the ACTIVE side's process against a `Peer` for the responder: `LocalPeer` (the responder is in
this process: direct hooks when both are, or scratch decisions on an import of the active side's export when the
active side is remote) or `RemotePeer` (every responder operation is a wire call; hooks are stubs). Both processes
answer responder operations with one dispatcher (`ServeYOp`). Wire messages: protocol doc sections 4-5 (revised).

* Batch `"proc"`: `inproc` (default, RunDuel), `split` (RunDuelSplit; one `--duel-opponent-server` child per batch
  process), and the DIAGNOSTIC `peer` (both sides through `Half` + direct `LocalPeer`: must equal `inproc`), `peer_f` /
  `peer_b` / `peer_fb` (the split's scratch forecast / scratch blocks+Devil emulated in one process: `split` must equal
  `peer_fb`, so every split difference is attributed to one of the two).
* SPLIT so far: the channel (view, apply, bounces, end-step syncs), blocks (all modes), Vexing Devil, the forecast
  (from the export), and combat_response's Wave exiles (12ec35c0b: Y's unchanged CombatResponse on a scratch import;
  `RespCtx::x_ops` records its exiles, X replays them with `ApplyCombatReply`), and the annihilator edict (Y's unchanged
  AnnihilatorHook on a scratch import; its pre-sacrifice Wave exiles as `x_ops`, `rebuilt`, victims by number:
  `ApplyAnnihReply`; it was the only gap in the f49c3559f 60-duel comparison, the 1 split != peer_fb duel). Cycle / end-step responses act only
  through a Force, so without one they decline as in-process. The Force of Vigor crosses too (combat / cycle / end step:
  `ScratchResponse`; the request carries X's `given`, Y's process builds a fresh AIEngine for its model of X
  (`FreshXAi`), `CastFov` records its Destroy as an op). NOT split (a `[duel-split] GAP` line,
  `DuelResult::proc_gaps`, never approximated): a WP10 window (+ counter) -- next.
* 2026-12-09 fix f49c3559f: block plans are CARD NUMBERS end to end (`ctrlblock::Plan`); the earlier code indexed the
  scratch battlefield by them (the 360-duel comparison's SIGSEGV) and mapped replies back through `IndicesOf`.
* Known fidelity differences of the split (by design, measured): the forecast and the block search run on a scratch
  state whose hidden zones are determinised (the in-process code reads the other side's real hand / library), with a
  fresh engine (no committed line) and default per-job arms for the modelled side; the block search runs on the
  DEFENDER's thread (its thread-local settings) instead of the attacker's.

: run the EXISTING decision code on a scratch state, send its effect as a patch

Every cross-side hook today (`BlockHook`, `CombatResponse`, `CycleResponse`, `EndStepResponse`, `GenericWindow`,
`AnnihilatorHook`, `DevilKillChoice`) runs on the active side X's thread against X's REAL state `s`, reading the
responder Y's context (`BlockCtx`, `RespCtx`: Y's resources read before the turn, `y_st`, `y_ai`, `owner`), and both
DECIDES and APPLIES (e.g. `FadeExilePermanent(s, ...)`, `CastFov(s, ...)`, a window option's `resolve(s)`), while
recording Y's own side of it in `RespCtx` for `ApplyResponses` after the turn.

In the split, X's process installs a REMOTE stub for each hook. The stub sends the request (spec section 5) with
`ExportOf(s)` (+ the combat view / window site). Y's process:

1. `ImportScratch` the export into `xs` (X's deck from `open`'s OtherSpec, X's seed and game index; the determinisation
   seed = the window seed the in-process code already uses, `RespCtx::seed` / `FovSeed`);
2. points its own `RespCtx::real` / `BlockCtx` at `xs` and calls the UNCHANGED hook function on `xs` (so every search,
   prune and provider menu is Y's own binary's, as design 3.2 item 2 requires); Y's `RespCtx` records what Y did,
   exactly as today, and Y applies it to its own state at the next `apply` with `after_turn` (`ApplyResponses`);
3. DIFFS `xs` before / after the hook into a patch (`wire::Edit`): a permanent gone -> `fade_exile` (it is in `xs`'s
   exile linked to a projected Wave), `exile` / `destroy` / `bounce` / `sacrifice` by where it went; `tapped`, `damage`,
   counters, temp bonuses changed -> `tap` / `untap` / `damage` / `counters` / `pump` (or `perm`, the whole record);
   life -> `life`; the hook's out-parameters (`atk_idx` -> card numbers, `declared_n`, the preset block plan,
   `countered`, `turn_over` / dead flags) ride beside the patch.

X's stub applies the patch to its real `s` in order (`FadeExilePermanent` for `fade_exile` so the link is recorded the
same way, `ctrlinject::ApplyOwnerOp` for the rest), runs the creature SBA (`SbaKillDeadCreatures`, as `GenericWindow`
does after a closure), re-finds attackers by number (`duelhook::RefindAttackers`) and returns the hook's usual result.
What a patch cannot express (an effect on X's hidden hand or library) is a `gaps` note: logged, counted, never
approximated.

`blocks` is the same shape without a patch: the reply is the Plan (blocker card numbers), plus `deviated` / `cands`
for the cost line. `devil` replies one bool. `counter` (the active side's own answer to a responder's window action)
goes the other way: Y's process asks X's process, which runs its `DuelCounterMenu` search on its REAL state.

## 1c. On cand11 (branch `wip/duel-viewer-proc-c11`, 2026-12-09): the port and what is left

The split was built on WP10a, where no deck names a window. cand11 (WP9b + WP10a..e + viewer-ui) fills the menus, so the
split is ported onto it (cherry-picks of every `wip/duel-viewer-proc` commit; one conflict, `CastFov`'s WP10d answer)
and `Half` mirrors cand11's RunDuel changes: the human side's InstallOnThread / mulligan skip / Bind, `x_view_life`
(sent in `view` as `x_view_life`), `Y.block.human`, WP9b's `wave_loop_need`, the human Devil choice (`human_choice`;
the `view` reply's `human`, the `devil` request answers by HumanDevilChoice on the scratch), the human pitch,
`added_perms` / `x_window_dmg` (`Peer::AfterXTurn`, local only), the `gw` counters and the `[duel-gw]` line, and
`on_half_turn` (local; a remote Y is a counted gap). `[duel-fov]` / `[duel-gw]` now print on the peer and split paths
too (`SplitSummaryLines`, from the per-side costs; B's come back in `finish`).

Counted gaps that remain (never approximated): every WP10 window with a non-empty menu (`window`), and X's WP10d
counter-answer to a Force (`fov_counter`: `RespCtx::x_unsplit`, reported as `unsplit` in a response reply). A human side
over the split throws (the human route reads the opponent's REAL state for its frames: a public mirror of B kept from
its exports is owed, with `on_half_turn` reading the mirror and B's digest from the server).

### The window split: design (not built yet)

GenericWindow runs on X's thread against X's REAL state and needs, at once: Y's MENU (closures over Y's own state, so
only Y's process can build it), X's ANSWERS (`DuelCounterMenu` on X's state, reading X's real HAND), and the joint
SearchResponse; then it applies the chosen pair to X's real state. Closures cannot cross the wire, so:

1. **Where it runs: Y's process, on a scratch import of X**, like every other response (the decision is Y's binary's,
   design 3.2 item 2). X's stub sends `window` with `active` = X's export, the site (`window`, attackers by number,
   `declared_n`, `exalted_bonus`, `blocks` by number, the AfterCast `spell` = a StackEntry codec, new), X's `given`
   (the scorer), and **X's HAND** (card list). Default taken (surfaced): the scratch's hand is X's real hand, because
   in-process X's answers and the scorer both read it; a determinised hand would offer X counters it does not hold.
   The library stays determinised.
2. **X's answers** come from Y's process's model of X (`xmodel_->provider`, the same provider class), on the scratch
   with the real hand: the same list X would build. A label check at apply time catches a mismatch (-> gap).
3. **The effect, as a STAGED patch.** A recorder (`RespCtx::x_rec`, null in-process) is called by `apply_pair` on the
   real path only (`&g == r.real`) at three points: after Y's `pay_active`, after X's answer, after Y's `resolve` + SBA
   + countered-spell move; and by `SyncWaveProjections`. Y's stages become state diffs (`wire::Edit`, extended: whole
   `perm` records by number, zone moves by number incl. the stack, life / poison, a small whitelist of GameState flags
   such as `noncreature_cast_lock`); X's stage is NOT diffed: the reply names X's answer (index + label) and X's
   process re-runs its own `DuelCounterMenu` on its real state after stage 1 and applies that answer itself (its hand
   and library are real there; a draw draws X's real top card). Effects of Y's stages on X's hidden zones -> gap.
4. **Out-parameters** ride beside the patch: `countered`, `turn_over` + `x_dead` / `y_dead` (X restores its own state
   at that point: the stub records it, as GameOverCheck does), `added_perms` (X's Given), `x_window_dmg`, the attackers
   re-found by number, and the `gw` counters (Y's side, as now).
5. **The FoV counter step** (WP10d) uses the same mechanism: the answered branch of `CastFov` is stage 2 only.
6. **Gates**: units (a codec + recorder test per stage), then a cand11 respond-ON comparison where windows fire
   (EE's loop sweep, WP10c opponents): split == peer_fb on gap-free duels with `window` / `fov_counter` gaps 0.

### The window split under NC (2026-12-11; SUPERSEDES item 1's "X's real hand" default above)

The USER's non-clairvoyance rulings (2026-12-10, verbatim): *"Hmm... We do need the duel-viewer to act the same as normal
play."* / *"Okay, we need to fix that. You can't play fairly vs the opponent unless you hide your library."* / *"Beyond
any cards you actually know like those that were revealed by Ponder or other effects and those that we put back with
Brainstorm etc."* Item 1's default (the scratch's hand = X's REAL hand) would hand Y's process the one hidden zone the
in-process joint search already leaks: today `GenericWindow` builds X's answers with `DuelCounterMenu` on X's real
state, and the joint `SearchResponse` picks Y's option KNOWING which counters X really holds. That is Y reading X's
hand, inside Y's own decision. So the window is redesigned as TWO decisions, each by its owner, each on what its owner
can know (open question for the USER below; this is the default taken):

1. **Y's option (Y's process).** Y builds its menu on a scratch import of X whose hidden zones are the usual
   canonical-order determinisation (ImportScratch, `t_nc_canon`): X's hand is a SAMPLE from X's hidden pool, never the
   real one. Y's model of X (`xmodel_`: X's provider class, X's public settings) builds X's possible answers on that
   sampled hand, and the joint search runs exactly as today. Only `res.y` is used; the model's `res.x` is discarded
   (it was Y's belief about X, not X's choice). Y's stage-1 effect (`pay_active` on the active side) goes back as a
   patch with the option's index + label.
2. **X's answer, searched with X's real hand but only AFTER y is fixed.** Y's closures (`resolve`, the counter move,
   Y's `pay`) cannot cross the wire, so X's answer search runs in Y's process, but as a separate request that can only
   come after Y's choice is final: `window` (X's export, no hand) -> reply `y` + stage-1 patch; THEN `window_answer`
   (y, X's real hand) -> X's answer search -> reply `x` + label + the stage-2/3 patches. Pass is always one of X's
   answers. The search's scorer reads a DETERMINISED copy of Y (Y's hidden zones canonical-sampled, Y's pins cleared),
   because this search is X's decision and X does not know Y's hand.

**Exactly how the responder's decisions cannot read X's real hand:** (a) ORDER: the hand travels only in
`window_answer`, which X sends after Y's reply to `window` has fixed `y`; Y's process has no route from
`window_answer` back into a Y decision of the same window (the y index is an input of that request, not an output);
(b) ISOLATION: `window_answer` runs on the X-model thread (`xai_thread_`, X's settings, `TurnSolver::ClearPerGameCaches`
before and after), on a scratch GameState built for that request and destroyed with it; it writes nothing into Y's
`RespCtx`, `BlockCtx`, engine, transposition tables or Y's thread-locals except the two applied options' public
records (`owner_ops` for y's and x's `pay`, which Y applies to its own state), and the reply holds only the answer
index + label; (c) PUBLIC RESIDUE ONLY: what Y can learn afterwards is the answer X actually plays (a cast counter is
public); (d) a unit test runs a window twice with two different real X hands that share the same answers-played and
asserts byte-identical Y state, Y engine digest and Y log after the window. In-process the same roles apply:
`GenericWindow` under `SideConfig::nc` runs stage 1 on a determinised copy of X (canonical sample, X's pins cleared)
and stage 2 on X's real state with the scorer on a determinised Y, so `inproc == split` holds and the in-process duel
stops reading X's hand in Y's decision. `"nc": "off"` keeps cand11's joint search byte-identical.

**Alternative (not the default): no hand ever crosses.** X runs its answer search in its own process and asks Y's
process for each leaf's effect (`window_eval`: the probe export after X's answer -> Y applies `resolve` on a scratch and
returns the public patch). Stronger by construction, but one round trip per answer leaf.

**This is a play change to the in-process duel** (the in-process window stops reading X's hand), so it is validated
as one: units, the 23/23 goldfish/control identity (untouched: no window outside duels), the nc-off 300-duel identity,
then a held-out A/B (nc two-stage vs nc joint) on the decks whose windows fire (EE loop sweep, WP10c opponents), and
`split == inproc` on gap-free duels with `window` gaps 0.

**OPEN QUESTION for the USER (default taken: the two-stage design above).** Does the non-clairvoyance ruling cover the
RESPONDER reading the ACTIVE side's hand inside a response window (today's in-process joint search does), and the
active side's answer reading the responder's real hand through the scorer? The default treats both as clairvoyance
and removes them. The alternative (keep the joint search, send X's real hand to Y's process for the window only)
would keep in-process play unchanged but contradicts "you can't play fairly vs the opponent unless you hide your
library" applied to hands.

**Answered by the USER 2026-12-11 (verbatim):** *"Yes, we shouldn't read the opponent's hand. We should, however, know how
many cards they have and do some rollouts under uncertainty."* So both readings are removed (the default stands). And
Q5, the human active side: *"It should look at what it thinks the best play is, but then adjust to what I actually
do."* -- the engine fixes its own option y on its forecast of the human's answer (no hand read) and then ASKS the human
for the answer x (`duel_answer`); it never applies an x it chose for the human.

### Status 2026-12-11 (tenth agent): gate3_g PASSED; WP10 in-process half built on `wip/duel-wp10-nc`

* **gate3_g** (663 duels at 28f0ff74a, NC on): gap-free identical everywhere -- respond-off split vs inproc 55/55, vs
  peer_fb 55/55, peer 60/60; respond-ON split 50/50, peer 60/60, peer_b / peer_fb 50/50; cand11-21 split 15/15. Every
  difference is in a duel with a `window` gap (117 gap lines, all `window`). Goldfish/control identity 23/23 vs the NC
  landing binary. One fidelity note (peer_fb, Burn e012_g09R): the import's hidden pool held 46 cards for 45 slots;
  the extra card is a Light Up the Stage card whose play window EXPIRED -- an expired staged card is dropped (the turn-start merge skip; `ExpireStagedCards` in the search),
  so it is in NO zone of the real state (it should stay in exile), the export's public zones miss it, and the import
  counts it hidden (dropping one real hidden card). Outcome identical; it matters for the window split's model of X
  (the sample would hold a card X cannot have). Fix owed (either the export lists the vanished cards, or the expiry
  moves them to exile -- the latter is a goldfish play change).
* **WP10 in-process** (`GenericWindow` and the Force counter step `FovCounterStep`), under Y's nc OR a human X:
  stage 1 = Y's choice on `NcModelOf(X)` (canonical sample of X's hidden zones, salts re-keyed, pins cleared) with the
  answers that model holds; the model's x is discarded. Stage 2 = X's REAL answer for the fixed y: X's own search with
  the scorer's Y sampled under X's nc (`XBlindY`), or the human's pick (`duel_answer`, registered in the viewer). nc
  off and no human: the joint search, unchanged. Unit test: `duel NC: the responder's model of the active side reads
  only its hidden multiset, hand size and the seed`.
* **For the split half:** stage 1 must use the SAME model as in-process: `NcModelOfPlayer(import, 0, seed)` with the
  in-process seed (`FovSeed(r, s, 8 + window, gw_windows) ^ 0x4E43584D` for GenericWindow, `seed ^ 0x4E43464F` for
  the counter step); the canonical sort makes it independent of the import's arrangement, so inproc == split holds
  whenever the import's hidden MULTISET is right (see the Light Up the Stage note above).

## 3. The forecast (design 3.2 item 4a)

`MakeForecast(Y, pv, xv, ...)` copies `Y.st` and `Y.ai` today. In the split, the forecaster X asks Y for `export`,
`ImportScratch`es it with the forecast seed `fseed` (already keyed on Y's public seed and the round), builds an
`AIEngine` for Y's deck from the OtherSpec profile and Y's SideConfig, and calls `PlayForecast` with it. The same
for the FoV scorer's responder side (`RespCtx::y_st` / `y_ai`: Y's own process holds those, so that part is LOCAL in
the split) and its active side (`RespCtx::x_ai`: X's engine copy -- in Y's process this becomes Y's own engine
built for X's deck, playing the imported `xs`). Both are scratch-state changes: MEASURED, not hidden.

### 3a. Part 2: the scratch state's public fields (2026-12-10, `wip/duel-viewer-proc-c11`)

Method: the peer arms' DIAGNOSTIC `fc_diag` (ScratchForecast): 1 = Y's real hand + library + top-stack knowledge in
place of the determinised import, 8 = the import's fidelity notes and pool mismatches, 16 = the GameState / Player
members on which the import differs from Y's real state, 32 = copy the members named in `MTG_FCD_COPY` from Y's real
state (bisect). "fcd25" (1+8+16) isolates everything BUT the hidden order, which NC removes from the in-process arm.

* **Part 2 (3e43ab3b3):** ArmCrossSide on the import; the export carries `staged` / `suspended`, `next_token`,
  `boundary_dredge_active`, `opponent_library_dealt`, `opp_searched`.
* **gate1_a** (3e43ab3b3, the 120 g5 bases): peer == inproc 60/60 off and 60/60 on. fcd25 == inproc **59/60 off,
  60/60 on**. fcd8 (scratch only, the hidden order still differs) 23/60 / 11/60, expected until NC.
  The one residual, creature_giving e007_g18 respond-off (inproc A8, fcd25 A6), was bisected with fc_diag 33 on that
  game: copying `scripted_upkeep_tutor` alone gives A8; battlefield alone, or the per-turn counters together
  (mv_cast / land_entered / gy_size_at_turn_start / m1start_hand_turn / prepay_wild_true / ...), stay A6. That member
  is Y's PRIVATE plan pin (its search's next-upkeep tutor choice), i.e. clairvoyance the split must not carry; the
  NC package's `ClearPrivatePins` resets every `scripted_*` member in the in-process forecast copy, which removes this
  residual by construction. The per-turn counters are confirmed inert (reset at Y's untap / re-stamped at main 1).
* **Part 2b (db4511044):** the export carries `sideboard` (Player::sideboard numbers; a wish reveals the card it
  takes), and ImportScratch puts each wished card back into the hidden pool -- the Prevent Damage "hidden pool N,
  export holds N+1" notes were Living-Wished Vito / Tamanoa (25 notes in gate1_a). The permanent codec gains
  `chosen_color` / `chosen_player`: both sat in pad bytes, so the size guard missed them, and fc_diag 16 reported
  "battlefield [i] codec-equal" diffs (123 in gate1_a).
* **gate2_c** (db4511044; gate1's 480 duels + fcd57 = fcd25 with Y's real `scripted_upkeep_tutor`, 600 duels, one
  BOX.lock batch): peer == inproc 60/60 off, 60/60 on; **fcd57 == inproc 60/60 off, 60/60 on**; fcd25 59/60 off (the
  pin game) and 60/60 on; fcd8 23/60 and 11/60 (hidden order, NC). Fidelity notes 0 (gate1_a: 25), battlefield diffs
  0 (gate1_a: 123). So with the hidden zones and Y's private plan pin set aside -- exactly what NC removes from the
  in-process arm -- the scratch import reproduces the in-process forecast on all 120 bases. Remaining member diffs
  are per-turn counters and main-1 stamps (inert, bisected above), Y's other private pins (`scripted_legend_keep`,
  `scripted_doth_put`; NC clears them), `p0.suspended_cards` (exported; most likely the m_def memo, which fc_diag 16
  does not resolve for suspended cards) and the extra-turn / islandize fields below.
* **Part 2c (38ddafd2e):** the export carries `extra_turns` (pending_extra_turns / extra_turns_taken / in_extra_turn,
  public, read by TurnSeq; cyclone e000_g09R) and `islandize_seen` (deck_has_islandize, a sticky stamp; merfolk
  e024_g15nR). Neither moved play in gate2_c; carried because they are public and the forecast reads them.
  Check (`p2/check2c`, 38ddafd2e, those two bases + creature_giving e007_g18 x inproc / peer / fcd25 / fcd57): all
  identical to inproc except fcd25 on the pin game (as expected); in_extra_turn / extra_turns_taken /
  deck_has_islandize diffs 0. Units 4650/4650.
* **Final gate** waits for NC on feature/control-mode: rebase, rebuild, split == inproc on the g5 60 off + 60 on and
  a cand11-era identity set, peer_b (ScratchX) included.

## 4. The split driver and the server, in order

1. `--duel-opponent-server` (main.cpp): `FrameChannel(0, 1)`, accept sessions, one thread per session running
   `WireSession::Serve` with a handler that owns a `Side` (the struct in DuelRunner.cpp, moved to a header-private
   `DuelSide.h` so both the driver and the server use it). Handlers: `open` (build SideConfig from SideSpec: load deck,
   profile via the batch profile cache, provider by deck), `begin`, `pre_turn`, `view`, `export`, `turn`, `apply`,
   `end_sync`, `finish`, `close`. `hello` on the process session "".
2. `RunDuelSplit(const DuelConfig&, proc::ServerChild&)` in DuelRunner.cpp: the same loop as `RunDuel`, with every
   operation on side B replaced by a `WireSession::Call` (the session handler answers B's callbacks for A). Keep
   `RunDuel` itself untouched: the in-process duel must stay byte-identical (gate).
3. The remote hook stubs and the owner-side wrappers (section 2), one at a time with a unit test each:
   blocks -> devil -> annihilator -> combat_response (Wave + FoV at declare attackers) -> cycle_response ->
   end_step_response -> window (+ counter). Then the fetch crack, gifts and the sweep window: these are the OWNER's
   own end-of-turn decisions and need no callback (they run inside `turn` / `pre_turn` in the owner's process).
4. Batch: duel block `"proc":"split"` (+ `"opponent_exec"`): one server child per batch process, sessions keyed by
   `job:gi`. The heartbeat covers both processes (the child's CPU via /proc).
5. Gates: units; goldfish/control 23-job identity; default in-process 300-job identity; loopback 300 == plain; then the
   measured split sample: 60 duels across decks, split vs in-process, each difference explained (which hook, which
   scratch-state field). Write `build/scratch/duel/viewer_proc/READY.txt`.

## 5. Open points (defaults taken)

* Windows: the spawn and the fd transport are POSIX only; on Windows `"proc":"split"` throws "not supported yet"
  (the viewer and the bench run in the Linux container). Default taken: POSIX first, a Windows `CreateProcess` +
  anonymous-pipe port later.
* The export's `turn_flags` (spec 3.4) carry only the fields listed in `ExportOf`; each split-vs-in-process difference
  that traces to a missing GameState field adds that field (append-only).

### Status 2026-12-11 (eleventh agent): the window split is BUILT (one request + a nested hand fetch)

The two-request shape above (`window` -> y, then `window_answer`) became ONE `window` request with a NESTED
`window_hand` callback, which keeps GenericWindow itself unchanged and gives the same order guarantee:

* **Y's process runs GenericWindow unchanged on the scratch import** (`LocalPeer::Window`): X's `given` and a fresh
  engine for its model of X feed the scorer, as for the Force responses. Stage 1 (Y's choice on `NcModelOf(scratch)`,
  the in-process seed) runs on the sampled hand. **Only once `y` is fixed** does GenericWindow call `RespCtx::x_hand`,
  which sends `window_hand` back to X's process (answered from the state X's stub is waiting in) and puts the real hand
  into the scratch (`HandSwap`: hand = the real one, library = the rest of the pool). X's answers are then built and
  searched exactly as in-process. With nc OFF the legacy joint search fetches the hand first (it reads X's hand by
  design). In-process `x_hand` is null and every call happens where it did before (byte-identical).
* **The effect crosses as a STATE PATCH** (`StatePatchOf` / `ApplyStatePatch`, DuelSplit.inc): every scalar member
  of GameState / Player by name, the battlefield in order (unchanged permanents by number, others as records), exile,
  graveyards, stack, and the hand when it is the real one. The responder CHECKS its patch (applied to its copy of the
  state before, compared member for member with the state after, `FcStateDiff`); anything uncovered (a change to X's
  sampled library above all) is reported as `gap` and counted on X's side (`[duel-split] GAP window_patch:<members>`).
  So the patch is self-verifying and a new kind of closure effect shows up as a named gap, never silently.
* **Out-parameters:** `taken`, `countered`, the remapped spell targets (as card numbers), the EtbTrigger after-resolve
  part (kept in Y's process, `window_after` runs it on a fresh scratch when the spell has resolved and returns a
  patch), the projections put onto X's battlefield and the damage dealt to X (RemotePeer::AfterXTurn), and the game
  over (X's stub does GameOverCheck's thread-local part and records X's own real state as the dead state).
* **The Force counter step** (`FovCounterStep`) uses the same `x_hand` fetch after Y's cast-or-hold choice; X's answer
  is applied on the scratch by CastFov and crosses as an op `{"op":"patch",...}` (the `fov_counter` gap is gone).
* **Export fidelity (the Light Up the Stage note, and a bigger one it exposed):** the export now carries `limbo`
  (card numbers of the list in NO zone) and the `stack`. An AfterCast / EtbTrigger window's spell is held OFF the stack
  by the engine while the window is open, so EVERY such window's import counted it hidden (pool one card too big, a
  real hidden card dropped). That would have broken split == inproc at stage 1. The same mechanism covers the expired
  Light Up the Stage card. Play-neutral for goldfish / control / in-process duels (export only). The alternative fix
  (expiry moves the card to exile) is a goldfish play change and is only DESCRIBED here: in the real-state turn-start
  merge and `ExpireStagedCards` (TurnSolver.cpp), push the expired `StagedCard::card` into `exile` instead of dropping
  it; it changes what exile-reading cards see and so needs the normal play-change validation. Not done.
* **Remembered reveals (the nck branch, `nc_known`):** stage 1's model of X is `NcModelOf` = Determinise under
  `t_nc_canon`, which pools hand + library. When nck lands, the model should keep X's KNOWN hand cards (revealed by a
  discard or a reveal effect) in every sample: the one place to pass that set is `NcModelOf` (in-process) and its split
  twin in `LocalPeer::Window` (the same function, on the scratch), so both stay equal if the known set is exported
  with the state (it is public).
* **Still open:** a human side over the split (item 3 above). `peer_b` / `peer_fb` emulate the window the split way (`EmuWindow` -> `LocalPeer::Window`, the hand read from X's own state), so split == peer_fb still isolates the wire.

### Status 2026-12-11 (twelfth agent): landing pushed; the cyclone difference root-caused; NC hand stamps made public

* **Landing:** `wip/duel-wp10-land` = b34dd7a3d (on origin/feature/control-mode 65db43973), pushed. On its binary:
  units 4663/4663, goldfish/control identity 23/23 vs the NC landing binary.
* **The cyclone peer/split vs in-process difference (W9 e000_g09, e000_g09R, e007_g12, e007_g12R, B9 e007_g12) was the
  EXPORT, not the engine or the thread.** X (Unpredictable Cyclone) reads Y's library (Ulamog the Ceaseless Hunger), so
  X's real state holds Project's view library of Y in `players[1].library`. The export carried only `library_n`, so the
  scratch's projected library was EMPTY; in the Force scorer's X ply Ulamog's attack exile then set `opponent_decked`
  and every candidate scored as "Y lost" (MTG_FOV_DUMP keys `0/...`), and the tie-break picked the cast. Fix
  (65b61afe1): seat 1 of the export carries `"library"` (the other side's own cards, top first), imported into
  `players[1].library`. MTG_FOV_DUMP lines print the loss flags (opponent_decked, won_by_effect, own_death_live,
  player_lost_on_draw, OpponentHasLost / poison / active).
* **NC hand stamps (cf467bd70, play change under nc only, ruled by the USER):** three per-turn stamps name the active
  side's hand cards by number (`m1start_hand_mask`, `m1_hand`, `combat_hand`); a determinised model (NcModelOf, the
  Force / window scorer probes) read them against its SAMPLED hand, i.e. which sampled cards the real hand holds.
  `NcPublicHandStamps` (Determinise, canon mode) keeps only the counts. `top_stacked_*` was already cleared there;
  `first_draw_card_number_this_turn` matters only as zero / nonzero outside hash keys (left); `pending_miracle_card_number`
  (Temporal Mastery only) is transient between a draw and its trigger (left, noted).

### Status 2026-12-11 (thirteenth agent): split == peer_fb == in-process on the cyclone gate; the scorer's deck-out fixed

* **The cyclone residual was LOG-ONLY.** After 65b61afe1 every trace line (MTG_FOV_DUMP included) matched; only
  `a_digest` (the active side's game log) differed. In-process, three builders run on COPIES of the responder's state
  on the ACTIVE side's thread, whose real logger was live: `BuildWindowMenu` (the Remand option's `o.pay(after)` draws),
  `build_answers` (`payer_can_pay`), and `GameOverCheck` (Y's response-applied copy: a taken Remand's draw). Their draws
  went into X's real log; the split builds them in the responder's process on a scratch and never logged them. Each now
  runs under `RevealLogPause` (b0e3ed1b5, 62439a172). Gate (S/c13/gate2, binary mtg_c13b): split == peer_fb ==
  in-process 5/5, 0 gaps, 0 failures.
* **The Force / window scorer decked a library reader's projection (E8 in the scorer, 62439a172; a play change, both
  paths alike).** `FovForecast`'s views were `Snapshot`s without a library; `Project` empties the projected library of a
  view without one while `opponent_library_dealt` stays set, so a READER's first end-of-turn opponent draw set
  `opponent_decked`: Cyclone's scorer ply "won" on turn 3 (`y1 turn=3 ... flags=10101`). Now each scorer view carries
  `HiddenLibrary` of the owner's state (window + ply seed) exactly when the receiver reads libraries
  (`RespCtx::x_reads_lib` / `y_reads_lib`, set in both Briefs), as the real exchange does. After the fix the cyclone gate's
  FOV dump has no decked flag at all; e000_g09 flips B7 -> A8 (both arms alike). Diagnostic manifest key
  `"scorer_lib": "off"` (in-process RunDuel only) restores the old views for the A/B.
* **Same defect class, NOT fixed (noted):** the end-step sync (`end_step_sync` / `EndStepSyncP`) projects a view with no
  library, so a reader's REAL state loses the projected library for the rest of that end step; on its OWN end step the
  end-of-turn opponent draw then sets `opponent_decked` (cleared again for the win check, E8). Rare (a reader acting in a
  sweep window); a fix should keep the projected library and its Given numbers across that Project.

### Status 2026-12-13 (fourteenth agent): c12 / c13 measured; end-step library carried; the human side over the split

* **c12 NC stamps (382 W10on duels, `mtg_c12a` = cf467bd70 vs `wp10/new`):** 382 / 382 byte-identical (winner, round,
  lives, both digests). No decision in this sample read a hand-naming stamp through a determinised model, so the change
  (an information-hiding fix, ruled by the USER) moves no game here. CPU x1.10 overall, even across decks (box load: the
  run shared the box with the lane; no game differs, so no per-node cost can differ).
* **c13 decking A/B (the 48 W10on duels with a library reader, `__lib` vs `__nolib`, one pooled batch):** 42 / 48
  byte-identical; EE win 0.792 -> 0.812 (+0.021, se 0.021): cyclone 0.824 -> 0.853 (one flip, e000_g09 B7 -> A8),
  critter 0.714 -> 0.714. Of the six that moved: one flip to EE, three EE wins faster (e008_g03 9 -> 8, e067_g16
  11 -> 9, e056_g17 11 -> 10), one EE win slower (e026_g00n 7 -> 8), one loss with B's life -5 -> -3 (e003_g17n). No deck
  net worse. CPU lib / nolib x1.24 (EE side x1.46 even on the identical games): the scorer's projection no longer ends at
  a turn-3 phantom deck-out, so each forecast plays its full horizon. That is the honest cost of the fix, not a leak.
  The `__nolib` arm reproduces c12's winner / round / lives on all 48 (11 digests differ: the log pauses of 62439a172).
* **End-step sync library (E8), FIXED (4f69c2995):** `CarryProjectedLibrary` puts the reader's own projected library
  into the end-step view, so `Project` keeps it and the Given keeps its numbers. Both paths. Inert in every current duel
  (only a Wave + Opalescence side syncs at an end step, and Enchanted Evening reads no library). Unit test in
  `test_duel.cpp`.
* **The human side over the split (item 3 of section 1c), BUILT (`wip/duel-wp10-c14`):**
  * B's public MIRROR: `Peer::Mirror` (replaces `LocalState`); `RemotePeer::Mirror` sends `mirror`, the server answers
    with B's export and `HalfTurnDigest` of B's REAL state, the driver rebuilds a scratch (`ImportScratch`, a fixed seed:
    hidden zones sized, never B's cards). Refreshed at the bind and at every half-turn end; B's real state changes only
    there (a response is applied after the active side's turn), so the frames read what in-process frames read.
  * `DuelConfig::on_half_turn` gains `a_digest` / `b_digest` (`duel::HalfTurnDigest`, moved from main.cpp's
    `DuelStateDigest`, byte-identical), computed in the process holding each state. B's half: the server's `Half` sets
    `HalfOut::half_end` at its on_half_turn point and the driver calls on_half_turn after `turn` returns.
  * The human ACTIVE side's answers (USER Q5, `duel_answer` in GenericWindow / FovCounterStep): in the server the model of
    a human A carries `RemoteHuman` as its `SideConfig::human` (side json `"human": true`), so B's window runs exactly as
    in-process with a human X (Y blind, then the human's answer); the ask crosses as `human_ask`, nested in the window
    request, answered by the driver's HumanSide on the thread that made that request (A's own thread, as in-process).
  * A human B over the split is a protocol gap (the viewer's human is always A).
  * The viewer (`main.cpp RunClaudeDuel`): `MTG_DUEL_VIEWER_PROC=split|inproc`; the split's server builds B and its
    model of A from the paths exactly as the batch's split does (A's model without a keep table when the viewer loaded
    none, as claude-play does). Windows always runs in-process (POSIX-only transport).
  * Unit test (`test_duel_human.cpp`): a scripted human over the split (server on a thread, pipe pair) vs in-process:
    same questions, same public opponent at every read, same digests, same game; EE vs Giants and Cyclone vs EE, both
    policies.
