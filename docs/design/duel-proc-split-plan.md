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
  through a Force, so without one they decline as in-process. NOT split (a `[duel-split] GAP` line,
  `DuelResult::proc_gaps`, never approximated): anything with a Force of Vigor in hand (combat / cycle / end step: its
  scorer needs the active side's engine, `RespCtx::x_ai`), and a WP10 window (+ counter) -- next in order: the Force
  (build an AIEngine for X's deck from the OtherSpec in Y's process; CastFov's edits on X's state as ops), window +
  counter.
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

## 3. The forecast (design 3.2 item 4a)

`MakeForecast(Y, pv, xv, ...)` copies `Y.st` and `Y.ai` today. In the split, the forecaster X asks Y for `export`,
`ImportScratch`es it with the forecast seed `fseed` (already keyed on Y's public seed and the round), builds an
`AIEngine` for Y's deck from the OtherSpec profile and Y's SideConfig, and calls `PlayForecast` with it. The same
for the FoV scorer's responder side (`RespCtx::y_st` / `y_ai`: Y's own process holds those, so that part is LOCAL in
the split) and its active side (`RespCtx::x_ai`: X's engine copy -- in Y's process this becomes Y's own engine
built for X's deck, playing the imported `xs`). Both are scratch-state changes: MEASURED, not hidden.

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
