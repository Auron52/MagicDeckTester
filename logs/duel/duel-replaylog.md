# Duel replay log gaps (set6 review, row B) -- findings and fixes

Branch `wip/duel-replaylog` (off `wip/ctl-int9` 5ee326efe). Fix agent B, 2026-12-26.

Every new replay record is **log only**. It is gated on the logger's replay-detail flag
(`GameLogger::SetReplayDetail`), which only the duel recorder sets (`RunDuel` with `--game-trace-dir`). Nothing it records
is folded into the play digest: an off-phase and every `GameLogger::LogOnly` scope make `FoldByte` a no-op. Goldfish,
reference, scenario and untraced duel logs are therefore unchanged. The one play-relevant change is item 4 (duel life
events). It affects only the life events one side sends the other, and the set6 decks have no card that reads them.

## Items: where each gap came from, and the fix

| # | Gap | Origin | Fix | Test |
|---|-----|--------|-----|------|
| 1 | Sterling Grove upkeep activation has no step | engine: `AIEngine::CastUpkeepTutor`'s Grove branch calls `ResolveSacTutorTop` with no log call, and the upkeep has no open logger phase, so every `Log*` call there is dropped by the `m_in_phase` guard | the upkeep runs as an `UPKEEP` off-phase (`GameEngine::RunTurnFrom`, `UpkeepOffPhase`), and the Grove branch logs an ABILITY "sacrifice it: search for an enchantment, put it on top of your library (upkeep)" (log only) | unit: off-phase records and folds nothing; re-run: EE__Merfolk__01 |
| 2 | Rift Bolt suspend invisible: no step, no exile entry | engine: `ApplySuspend` and `CastOffSuspend` never logged; `ReplayRec::Board` never listed `Player::suspended_cards` | `ApplySuspend` logs ABILITY "suspend ({R}): exiled with N time counter(s)"; `CastOffSuspend` logs CAST_SPELL "free (suspend)" with its target (in the UPKEEP off-phase). Both only on the duel's real state (`SuspendReplayLogger`: `g_duel_life_real`) with a replay logger. `Board()` lists suspended cards in exile with `suspended:true` and a `time` counter (`arrive_turn - TurnSeq`, at least 1). The viewer gives them an amber ring and a "(suspended, N time counters)" title | unit (Lotus Bloom suspend logged only on the real state); re-run: Cyclone__MBurn__00 |
| 2b | Does the opponent's model see a suspended card? | -- | **Yes. No play bug.** The public export carries it (`DuelWire.cpp` `st.suspended = pl.suspended_cards`; NC resampling treats it as known). The forecasts count it: probe_ctlint5 Cyclone__MBurn__01 round 2 `by=A ... [burn=6` (Bolt + the suspended Rift Bolt); EE__MBurn__01 round 4 `by=A ... [burn=9` (three suspended Rift Bolts). The review's "msgs=2" is unrelated (the forecast reads the export, not the message count) | -- |
| 3 | Draw steps doubled (Silvergill Adept, Spreading Seas) | engine: `GameEngine::ResolveStack`'s hand-diff DRAW lines repeat a draw the card's own triggered draw already logged (`SpellEffects.h` TriggeredDraw `LogDraw`, added 2026-12-12) | `GameLogger::LogDrawUnlessLogged(mark, ...)`: a card already recorded as a DRAW since the resolution's mark is folded exactly as before but not recorded again. Applies in every mode; the digest is unchanged. (Brainsurge's repeated DRAWs are distinct cards, so they are correct.) | unit: dedupe with an equal digest; checker rule 7 |
| 4 | Damage listed twice in life lines ("dmg3 dmg3 ... rest3") | engine (model bug): `DealPermanentAbilityDamage` marked the damage (via `dmgev::DealDamageEvent` when armed, explicitly when not), then `RecordNoncombatDamageToPlayer` marked it again. Each mark records a duel life event (`GameState::NoteDuelLife`). The armed Eidolon-style on-cast trigger had the same double | split out `RecordNoncombatDamageAlreadyMarked`, which both sites call. The receiver now replays one event per hit. The net was already right (the `rest` term repaired it), so play is unchanged unless Purity, Tamanoa or Elderscale Wurm's floor reads the events; none is in the set6 decks | unit: one event, armed and unarmed; checker rule 7 |
| 4b | (burnbugs' report) "dmg3 x6, dmg4 x2, rest13" | the same mechanism as 4: every duel Bolt / Chain Lightning resolves with a fixed pin through `ResolveFixedBurnPin`, which calls `DealPermanentAbilityDamage`. `DuelSplit.inc:539` `duel_life_add` is NOT a source: it is the split runner's prefix-delta transport (it appends only the events past the snapshot's, and the check at :609 refuses a non-prefix) | the fix in 4 | as 4 |
| P/T | (burnbugs' report) the trace's `pt` shows printed P/T without lord bonuses, for both sides | recorder: `ReplayRec::Perm` wrote `card.m_power/m_toughness` | `pt` is now the current P/T in the state the board is read from (`CombatPowerOf` / `LethalToughness`: lords, counters, Auras, Equipment, animation, CDAs; read only); `ptPrinted` carries the printed one when it differs, and the viewer tints a modified P/T with "printed X/Y" as its title | re-run |
| 5 | Response draws and an upkeep Worldly Tutor not logged | engine: both happen outside a logger phase (Y's own responses are applied to Y's real state at the SYNC; the upkeep cast is in UpkeepStep) | the upkeep off-phase (item 1); at the SYNC, `ApplyResponses` runs inside a `RESPONSE` off-phase with Y's logger as the reveal logger, so draws, put-backs and reveals are recorded. The split runner (DuelSplit.inc) has no replay recorder, so it is unchanged | unit; re-run |
| 6 | Waterlogged Grove's sacrifice labelled DISCARD | engine: the sac-draw path in `AIEngine::PerformDigFull` called `LogDiscard` | `LogDiscard(num, name, &"sacrifice it: draw a card")` records an ABILITY on a replay logger, with the same fold ("X"+num) | unit; checker rule 8 |
| 7 | Why panel: "chose no cast" when a spell was cast | engine trace + recorder text: under the K-world vote (NC-K) the panel lists every world's full-line record. A world whose own search finds no winning line returns an empty line, printed as "chose no cast". The vote's pick was printed only to stderr (`[nc-k] ... pick=`) | each record is labelled (`FdSolve::label`: "NC-K world k: its own search's proposal", "NC-K score: candidate c {..} on world k", "NC-K completeness round r, world k"); an empty no-win record reads "found no winning line"; and a new **"NC-K vote"** note lists every candidate's per-world win turns and marks the PLAYED one. The viewer rewrites the old wording in existing sets too | checker rule 8 |

## Checker (`test/duel_replay_check.py`)

New rules: (7) a side's DRAW of one card twice in a row is an error, and so is a SYNC whose life events take more life
than the message lost when it has no gain (a doubled damage event). (8) A DISCARD of a card that was on the battlefield
is an error, and so is an `[fd] ... chose no cast` Why line. Self-test: `python3 test/duel_replay_check_test.py`.
On the existing probe_ctlint5 traces the checker now reports 0/40 consistent: every old gap is flagged.

## Re-run (play unchanged)

Three set6 games (from probe_ctlint5's manifest: CEN__EE__Merfolk__01, CEN__Stompy__Merfolk__01,
CEN__Cyclone__MBurn__00) were replayed traced on two binaries through `box_lane --slots 2`, with the same cards.json
(the branch does not touch it):
- **base**: the ctl-int9 Release binary (5ee326efe);
- **mine**: this branch at e79c66438 (burst `replaylog1`: build=0, test=0, 5886/5886 doctest cases including the
  6 "Replay log" cases).

Outputs: `build/scratch/duel-replaylog/rerun/{base,mine}/` (`batch.out`, `batch.err`, `trace/`), comparison script
`build/scratch/duel-replaylog/compare.py`.

**Play: identical.** Every job's digest, avg and round are the same on both arms:

| Job | digest (both arms) | avg |
|-----|--------------------|-----|
| CEN__Cyclone__MBurn__00 | 0a7fd2e801d6934b | 16.0 |
| CEN__EE__Merfolk__01 | f6a33d915b413f35 | 16.0 |
| CEN__Stompy__Merfolk__01 | ce54e7f3cc0e3ed3 | 16.0 |

All 67 `[duel]` / `[duel-turn]` / `[nc-k]` lines are identical once timing fields are removed. In the whole of
`batch.err` (199 lines each) exactly one non-timing line differs, and it is the intended fix (item 4):

    base: [duel-msg] ... round=2 from=B life events: dmg3 dmg3 dmg2c dmg3 dmg3 rest6 -8
    mine: [duel-msg] ... round=2 from=B life events: dmg3 dmg2c dmg3 -8

The other differing fields are CPU counters (`[duel-cost]` `fresh=n/units/cpu_ms` and `dev=n/cpu_ms/...`, and the
Force of Vigor window line's `x=`/`y=`/`pitch=` CPU ms) plus heartbeat/SLOW-GAME wall. The life-event dedupe changes
only what the receiver replays, and with no Purity / Tamanoa / Elderscale Wurm in these decks the net is the same
(the old `rest6` repaired it), so the play is unchanged, as expected.

**Checker** (`test/duel_replay_check.py`, rules 1-8):
- base traces: 0/3 consistent. The old gaps are flagged: the doubled damage events (Cyclone__MBurn step 26, `rest6`),
  4 doubled DRAWs (EE__Merfolk step 51; Stompy__Merfolk steps 56, 76 and 92, the Silvergill Adept / Spreading Seas
  repeats), and every "[fd] ... chose no cast" Why line (hundreds across the three games).
- mine traces: **3/3 consistent, 0 errors.** Only notes remain (cards in flight during a REVEAL/HOLD, the pending-SYNC
  hand overlap): the same notes as base, plus three for the new RESPONSE DRAW steps (Brainstorm is off the hand and
  not yet in the graveyard).

Step counts: Cyclone__MBurn 75 -> 81 (+6 RESPONSE records: A's end-step Brainstorm resolving as 3 DRAWs and a REVEAL
of the put-back, plus one RESPONSE DRAW each for A and B later); EE__Merfolk 61 -> 62 (+2 for the upkeep Sterling Grove
ABILITY and its REVEAL "Parallax Wave to top", -1 for the doubled draw); Stompy__Merfolk 101 -> 98 (the 3 doubled
draws gone).

Eyeballed in the mine traces:
- UPKEEP: EE__Merfolk step 28 ABILITY "Sterling Grove: sacrifice it: search for an enchantment, put it on top of your
  library (upkeep)", then step 29 REVEAL, then step 30 the DRAW of that Parallax Wave.
- RESPONSE draws: Cyclone__MBurn steps 39-42 (Emrakul, Remand, Remand drawn, then Brainstorm puts back Emrakul and
  Unpredictable Cyclone).
- NC-K vote note: present in every game (e.g. "NC-K vote over 8 worlds, 4 candidates ...: PLAYED candidate 1 {land=
  Waterlogged Grove + 0:Kumena's Speaker}").
- `pt`: lords and prowess are shown (Kumena's Speaker 3/3 printed 1/1 with lords, Silvergill Adept 4/3 printed 2/1;
  Monastery Swiftspear 2/3 only in the turns it got a prowess trigger, back to 1/2 at END_TURN).
- No Rift Bolt was cast in these three games, so the suspend records (item 2) are covered by the unit test only.

**Remand sites (AIEngine ~11627-11680 cycle free-cast Remand, ~13282-13340 the remand_by rider):** no doubled draw,
by code reading. `CastAndResolveRemand` (ManaPayment.cpp) draws with `DrawIntoHandDetailed`, which logs nothing, and
the caller logs each card past `before_draw` exactly once. X then resolves (if it can't be countered) through
`ResolveStack`, whose hand snapshot is taken when X starts resolving, after the Remand's draws, so its diff cannot
include them. Rule 7 could not confirm it empirically: no Remand is cast in these three games or in any duel trace on
the box (`build/scratch/duel-replaylog/remand_scan.py` over probe_ctlint4/5, ctl-int9/dr1, landchoice, eeplay,
duel-combat, duel-holdtie, duel-burnbugs: 0 Remand-family casts; Cyclone bottoms or holds it). Rule 7 will flag one
if a later set casts it.

Cosmetic leftovers seen in the RESPONSE records (not errors; left as is):
- The responder's board during the RESPONSE records is its own real state before the SYNC applies the round's life
  events, so A's life reads 8 on steps 39-42 and 7 again at the SYNC (step 43). This is the known "responder's board lags
  until the SYNC" item.
- A RESPONSE DRAW step's board does not show the drawn card in hand yet; the hand catches up at the REVEAL that ends the
  resolution. Main-phase DRAWs show the post-resolution hand instead.

**Viewer replay set (log-fix check):** `build/scratch/duel/replays/set6_logfix_check/` (3 replays, index label "set6
log-fix check (replay-log fixes only, play identical; wip/duel-replaylog e79c66438)", order 90 so it sorts after the
existing sets and does not become the default). No viewer was started or restarted.
`test/duel_replay_check.py --syntax` passes (page script, duel_replay.js, server.js).

## What remains

- Goldfish and reference traces still lack the suspend and upkeep records and the DISCARD relabel. They are gated to the
  duel replay on purpose, so that no existing log, digest or reference replay moves.
- The responder's board lags until the SYNC (architectural: Y's own state changes only there). The RESPONSE records
  now land at the SYNC, beside the SYNC step.
- The Remand sites in AIEngine: no doubled draw by code reading (see Re-run). Not confirmed by a trace, because no duel
  trace on the box casts a Remand. Checker rule 7 will flag one if it happens.
- Cosmetic RESPONSE board details (the life blip before the SYNC, and the drawn card appearing at the REVEAL): see Re-run.
- Suspend records (item 2) are checked by the unit test only, because no Rift Bolt was cast in the re-run games.
- The split duel runner (`DuelSplit.inc`) has no replay recorder, so its sync was not changed.
