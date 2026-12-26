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

RERUN_PLACEHOLDER

## What remains

- Goldfish and reference traces still lack the suspend and upkeep records and the DISCARD relabel. They are gated to the
  duel replay on purpose, so that no existing log, digest or reference replay moves.
- The responder's board lags until the SYNC (architectural: Y's own state changes only there). The RESPONSE records
  now land at the SYNC, beside the SYNC step.
- The Remand hand-diff sites in AIEngine (~11580, ~13218-13262) may also double a draw. Unverified; checker rule 7 will
  flag one if it happens.
- The split duel runner (`DuelSplit.inc`) has no replay recorder, so its sync was not changed.
