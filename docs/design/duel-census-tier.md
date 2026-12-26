# The duel census tier

The standing regression route for duel play, and the only one for the duel-only (control) decks. Enchanted Evening is
the precedent: a goldfish-disabled `decks/<Name>/<Name>.modes.json`, so no goldfish ground truth exists for it.

Branch `wip/duel-census-tier`. Tools: `scripts/duel_census.py` (detect, accept, cost) and
`scripts/duel_census_triage.py` (judge). Spec: `test/duel_census_tier.json`. Ground truth: `test/duel_census_gt.json`.
Tests: `test/duel_census_test.py` and `test/unit/test_duel_response_digest.cpp`.

## 0. USER rulings (verbatim)

- **X-3 (2026-12-26):** "It makes sense to be to have pre-existing games to verify and yes, the first step is detecting
  a change in how the deck played. Then we want to determine if it is a good one or bad one, which we would primarily do
  by playing against an old version, mostly looking for regressions where the new version went win -> loss and
  analyzing why that happened. As usual we would keep consistent seeds and such so that difference are more minimal and
  traceable. In the absolutely worst case the user could provide their take, but we should have a good approach for
  handling this situation such that asking the user to weigh in is very very rare."
- **X-3b (2026-12-26):** "One thing for the differences is that we should use inference to analyze any changes in
  behaviour and think about whether it is a potential regression or not even if there was no change in the win status.
  This is because we won't be able to play a large enough 1v1 set to be sure that it is an improvement, though we should
  still have a decent set. Also, we should have reference games once I have had a chance to generate those to compare
  against."
- **X-3b addendum:** "We expect there to be fewer play differences with changes, hopefully, though we'll have to see how
  this approach works in practice."
- **X-2 (same day):** the control decks are duel-only (no goldfish suite). This tier is their regression route.

## 1. Detect: the pooled census

Each **subject** deck plays every **small-set** deck (EE, Stompy, Merfolk, Cyclone, MBurn) in both seats, on fixed
seeds, in ONE pooled `mtg --batch`. Today the subjects are the small set itself: 20 ordered pairings x 10 deals = 200
games. A duel-only deck joins by adding a `decks` entry with a new `slot` and listing it in `subjects`. It then plays
the five small-set decks, not every other subject. It must clear the cost cap (section 4) first.

- **Seeds.** A deck's seed for deal d is `seed_base + 1000 * slot + d`. Each deck has its own shuffle per deal, and the
  shuffle is the same against every opponent. Both decks of a game share parity (`parity=forced`, so seat A's parity
  decides who plays first). The seat swap is therefore the play/draw swap on the same two shuffles, and the parity
  alternates by deal. A slot is never reused or renumbered, so adding a deck never moves another deck's games.
  `game_index = game_index_base + d`.
- **Settings** are those of the stage-3 census (`build/scratch/duel/stage3_stack/manifest_base.json`): race, respond,
  develop, develop_alt on; 100 ms turn budgets, 20 ms window budget; nc on with K = 8; `log` on (the replay traces
  carry the search's "why" lines that the triage packets show).
- **Per-side levers go INSIDE the job's `duel` object** (side A's in the job's `flags`, side B's in `duel.b_flags`).
  A top-level `b_flags` was silently ignored (found 2026-12-26; the BatchRunner refusal is on `wip/duel-m2-alap`
  de2a601a6). The generator refuses any top-level `*_flags` key (`check_job_flags`).
- **Fingerprint per game:** winner, round, `a_digest`, `b_digest` (and the response digests alone, `a_rdigest` /
  `b_rdigest`). **Per ordered pairing:** A wins, B wins, no-result count, mean round, and a hash over the games'
  fingerprints. **Per deck** (both seats): wins, win -> not-win and not-win -> win counts.
- **The gate** is `verify_duel_small_set_census.check` (refactored into a function, CLI unchanged). It requires every
  job's single `[duel]` result, every ordered pairing, equal deals per seat, seat swaps with swapped seeds, parity,
  play/draw balance, all three traces per game, a clean `batch.DONE`, no isolation and no `unsupported:`.

```
python3 scripts/duel_census.py run        # a BIG job: the parent runs it under the box lock, one at a time
python3 scripts/duel_census.py report     # re-print the last run against the ground truth
python3 scripts/duel_census.py accept     # promote the last inspected run (never hand-edit, never re-run to regenerate)
```

`run` uses the harness binary (`engine_bin`: PGO+LTO when it is fresh, `pgo_ensure` first). It snapshots that binary
(as `mtg.kab`, hard-linked as `mtg`), `cards.json` and every tier deck's folder into `build/duel_census/run/inputs/`
(the build volume), then runs the snapshot with `--threads $(nproc)`, traces on.

**Resumable and preemptible (`--resume`, pass it on EVERY launch, the first included).** Only a `--resume` launch makes
mtg bank each finished game (`<logs>/<job>.partial`), and a later `--resume` reuses them. A run dir from a resumable
launch is continued when its manifest, spec and snapshot match: no rmtree, no re-snapshot (the snapshot IS the run's
engine, whatever the tree has built since), and `batch.out` / `batch.err` are appended to (a reused game prints no
`[duel]` line again). Anything else is replaced. The snapshot runs as `mtg.kab`, the comm name `burst_build_v2.sh`'s
`pause_k` and the bigq queue SIGTERM, so a burst preempts the tier; then `run` exits **143** without `batch.DONE` and
without finishing, and the queue relaunches it. A game killed after printing its `[duel]` line but before it was
banked is replayed and prints twice; `finish` keeps one line when the copies' fingerprints agree (the raw stream is
kept as `batch.err.raw`) and leaves differing copies for the gate to fail. Keep the environment identical across
launches (the partials' identity includes the `MTG_*` environment). It verifies the run, writes `test/results/duel_census.json` and
`logs/duel_census/last_report.txt`, and prints the comparison. Exit 0 = identical to GT, 3 = verified but moved, 1 = the
gate failed.

## 2. The response digest (the instrument gap, closed)

**The gap.** On 2026-12-25 (`docs/design/duel-sweep-s1-followups.md`) EE-vs-Merfolk play moved and both digests did
not. Merfolk's after-cast window chose Vodalian Hexcatcher "sacrificing Kumena's Speaker" instead of "sacrificing
itself". A side's GameLogger folds only that side's own engine decisions. Choices it makes on the OTHER side's turn
are applied through owner ops and channel messages that no logger records. That covers response windows, block
declarations, Wave exiles, Force casts, the annihilator edict and the end-step sweep.

**The fix** (`src/duel/DuelRunner.cpp`). Every real response decision is recorded, always and not only with `log`, as
content only: labels and card numbers, never a leaf count, score or CPU figure. A sound search collapse therefore
leaves the digest unchanged. The records:

| record | where it is recorded |
|---|---|
| `win:<window>:<label or pass>`, then `win>X: ...` / `win>Y: ...` for each later act of the exchange's real line, and `win>countered` | `GenericWindowY` (every generalised window, every responder) |
| `blk:<attacker>=<blockers>;...` | `BlockHook` (every real declaration except mode None), in `BlockCtx::picks` |
| `wave:<wave>:<exiled>[:t]` | `RespCtx::wave_ex` (the combat Wave exiles, and the annihilator's pre-exiles) |
| `fovcast:<card>:<window>:p/m` and `fov:<window><p/m>:<targets>[|answered:<label>]` | `CastFov` / `RespCtx::fov_cast` |
| `fovstep:hold / cast / cast|<answer>`, `fovpass:<window>` | `FovCounterStep`, `NoteFovWindow` |
| `aab:<label or pass>` | the active side's after-blockers answer |
| `annih:<n>:<sacrificed>` | the annihilator edict (engine and human defender) |
| `msg:<kind>:<number>:<amount>:<link>:<name>[:<gift>]` | every channel message the responder receives |
| `sweep:own/opp:<round>:sweep/hold` | `SweepWindow` (folded into the sweeping side's own digest) |

After each of the active side's turns, the process that holds the responder Y folds the half-turn's record into Y's
GameLogger (`GameLogger::FoldExternal`), before Y applies it. In-process this happens in `RunDuel`; in the split it
happens in `DuelSplit.inc`, in the responder's process. The same record goes into `rdigest`, the response digest
alone, reported as `a_rdigest=` / `b_rdigest=` on the `[duel]` line and in `DuelResult`; the split's `finish` reply
carries it. The goldfish digest is unchanged, because `FoldExternal` is never called outside a duel.

**Consequence:** every duel digest changes once, when this lands (almost every half-turn carries a channel message).
Digests from before the change cannot be compared with digests after it. The tier's first GT is accepted from a binary
that includes the fold.

**Test** (`test_duel_response_digest.cpp`): the fold is empty-neutral, order- and content-sensitive. The test also
plays a real duel twice, where the only difference is the LABEL of the window option the responder takes (the effect on
the active state is the same). The responder's digest and `rdigest` differ between the two runs; the active side's
digest, the winner and the round do not. Before the fix both digests were identical.

## 3. Accept flow

As for the goldfish tiers: `run -> report -> triage every moved game (section 5) -> accept`. `accept` refuses a run
that failed its gate, a binary built from a dirty `src/`, or a cost measurement run. It writes
`test/duel_census_gt.json` (meta, pairings, per-game fingerprints). It also promotes the run's snapshot (binary,
cards, decks, traces and batch output) to `<primary checkout>/build/duel_census/baselines/<binary sha>-<spec sha>/`,
and records that path in the GT's `meta.baseline_dir` (plus `meta.wire_protocol`). **That snapshot is the triage's OLD
arm.** It is on the PRIMARY checkout's build volume, so the triage finds it from any worktree or branch whose GT names
it; a worktree's own `build/` would hide it from every other tree. It is regenerable from git at the GT's recorded
commit, so it lives on the build volume. When the recorded path is absent (another machine), the tools fall back to
the legacy `build/duel_census/baseline/`. Commit the GT file together with the change that justified it. The tier is not run between fixes;
like the overnight tier it is run periodically, and before landing a duel-moving change.

## 4. Cost cap

The goldfish 3x rule, against a duel yardstick: **EE vs Stompy, both seats** (pinned; only the USER changes it, as with
the goldfish yardstick). A deck enters only if its mean CPU per census game is at most **3x** the yardstick's. The mean
is taken over both seats and every small-set opponent, and the yardstick is timed in the SAME pooled run.

```
python3 scripts/duel_census.py run --subjects <Deck> --with-yardstick --run-dir build/duel_census/cost_<Deck>
python3 scripts/duel_census.py cost --run-dir build/duel_census/cost_<Deck> --deck <Deck>   # exit 1 = over 3x
python3 scripts/duel_census.py cost --refill        # refill test/duel_census_cost.json from the last full tier run
```

The table is refilled only from one pooled run, never from a per-deck loop. CPU is the `[duel]` line's `a_cpu_ms +
b_cpu_ms`, which is per duel since the side-thread pool fix. It is about 0.65-0.7 of the game's wall time on its
worker (the same ratio in the stage-3 census and the first tier run), so it is fine for RATIOS but understates what
the box pays; the box cost below is wall per game (the `SLOW-GAME` line). A deck over the cap is not added, and the
suite is not skipped for it: getting the deck under the cap becomes the first goal, as with the goldfish gate.

**Measured cost (2026-12-26). The earlier "~45 CPU-s per game, 2.5 CPU-h per tier" was wrong by more than 10x.** No
data supports the 45 s: the stage-3 census's own `batch.err` (600 games, PGO, a7036f46) gives a mean of **501 CPU-s
and 778 wall-s per game**, i.e. ~44 box-hours for a 200-game tier at that engine. The first tier run (Release,
e01ddc579 + the census commits, 20 threads) was stopped by the coordinator after 1.7 h with 35 of 200 games done. The
finished games (the cheap survivors: they are the ones that finished) cost, per game, in box-hours:

| pairing (A vs B) | stage-3 (PGO) | first tier run (Release, finished games only) | ratio |
|---|---|---|---|
| Stompy vs Cyclone | 0.09 | 0.84 (6 games) | 9.3x |
| Stompy vs EE | 0.40 | 0.51 (9) | 1.3x |
| Stompy vs MBurn | 0.09 | 0.20 (10) | 2.2x |
| Stompy vs Merfolk | 0.11 | 0.32 (10) | 2.9x |

PGO accounts for ~1.3x of it. The rest, 1-7x on the same pairings and settings, is the engine: the duel work landed
between a7036f46 and e01ddc579 made the same games more expensive (open: root-cause it). Projection for 10 deals: the
stage-3 per-deal cost (4.42 box-h over the 20 pairings) times the observed growth (2.7x from the finished games, a
lower bound; 3.6x counting the 20 games still running at the stop as finished then, also a lower bound) gives
**~120-160 box-hours (Release; ~95-125 with PGO), ~6-8 h wall on 20 threads**, plus a tail of single games that run
1.5 h or more. The run is therefore resumable and preemptible (`run --resume`, section 1) and goes through the
coordinator's preemptible big-job queue.

## 5. Judge: new against old on the same seeds

When a digest moves, the triage answers "good or bad" by playing the NEW engine against the OLD one.

**How two binaries meet.** The two-process duel (`"proc": "split"`) puts side B in an opponent server. A new duel
field, `"opponent_bin"` (with `"opponent_cards_json"`), makes that server ANOTHER binary. `BatchRunner::OpponentServer`
keeps one child per (binary, cards) pair. The main process holds side A. So a batch whose main is the NEW binary
plays:
- **NO**: new A vs old B (server = the accepted binary, old decks and cards).
- **NN**: new vs new over the same split route. This is the route's identity control against the in-process census
  game.

A second batch whose main is the OLD binary plays:
- **ON**: old A vs new B.
- **OO**: old vs old, the control against the GT.

The seat swap needs both batches, because the server always holds side B. The OLD-main batch therefore needs an
accepted binary that already has `opponent_bin`, which holds for every GT accepted after this lands. The tool checks
for it and says when ON / OO cannot run. Each batch is ONE pooled run.

**The wire check.** Old and new must speak the same duel wire protocol (`wire::kVersion`, printed by `mtg --version` as
`protocol`). It is checked twice:
- `judge-manifest` reads both binaries' `--version`. On a mismatch it does not emit NO / ON at all (only the
  same-build controls NN / OO), says so, and `classify` reports every lost win as ROUTE-GAP.
- The engine asks a FOREIGN server (`opponent_bin`) `hello` when it spawns it (`BatchRunner` `OpponentServer`). A
  version mismatch, or a binary that does not serve at all (one older than the split exits, so the channel reads end
  of input), prints `[duel-split] REFUSED ...` once, and every job naming that server fails as a split gap
  (`FAILED` / `gaps=1`, abandoned). No duel is ever played across two protocols.
The check covers the protocol NUMBER only. A wire change that forgot to bump `kVersion` is caught by the per-member size
checks (`ProtocolGap`) where the layout moved, and otherwise only by the route identities: NN must reproduce the new
tier's games and OO the GT's.

**The route check** (`route-check`, then `route-report`): deal(s) N of every tier pairing replayed over the split with
side B's server named EXPLICITLY as the same binary (arm NN, so the foreign-server path and its hello check run). Every
NN game must match the tier's in-process game exactly: winner, round, both digests, both response digests. With
`--foreign-bin/--foreign-cards/--foreign-root`, arm FX also puts side B in another build's server for the first
`--foreign-n` games; those must complete with no gap when the protocols match, and be REFUSED when they do not. Re-run it
after any change to the split (`DuelSplit.inc`, `DuelProc`, `DuelWire`) and whenever a triage shows a ROUTE-GAP.

```
python3 scripts/duel_census_triage.py route-check [--deals 0] [--threads N] [--foreign-bin B --foreign-cards C --foreign-root R]
bash logs/duel_census/route/<stamp>/run_route.sh        # DONE marker build/duel_census/route/<stamp>/ROUTE.DONE
python3 scripts/duel_census_triage.py route-report --out logs/duel_census/route/<stamp>   # exit 1 = the route is not faithful
```

**Lever mode.** When the change is a lever (`--lever '{"MTG_X": true}'`), one in-process batch on one binary is
enough. The lever goes on side A (job `flags`) and/or side B (`duel.b_flags`) per arm. OLD is the lever's negation,
set explicitly, so the arms do not depend on the binary's default. Lever mode also allows the DPE clairvoyance check
(below), which runs in-process only.

```
python3 scripts/duel_census_triage.py packets           # divergence packets: old GT trace vs new trace (no engine run)
python3 scripts/duel_census_triage.py judge-manifest [--second-set 4] [--lever JSON]   # writes run_judge.sh
bash logs/duel_census/triage/<stamp>/run_judge.sh       # the PARENT runs it (big job); DONE marker JUDGE.DONE
python3 scripts/duel_census_triage.py classify --out logs/duel_census/triage/<stamp>
```

**Per moved game, the judge games are:**
1. Both seats of the moved deal in all four arms.
2. The **second seed set**: N fresh deals of the same pairing, both seats, in every arm. This is the variance check.
3. Each result-changed game **replayed in isolation**: alone, on one thread, on the new binary. Execution-context
   sensitivity has produced phantom flips before.

**Machine classification** (provisional, per deck whose win was lost):
- **PHANTOM**: the isolated replay's digest differs from the tier's. This is a determinism defect, ours to fix, and
  the "move" is not play.
- **ROUTE-GAP**: NN differs from the in-process census game, or the split reported `gaps`. The judge games cannot be
  compared for this game; it falls back to the packet alone.
- **OWN-PLAY**: the new deck loses to the OLD opponent, where old-vs-old won, and the second set agrees. This is a
  regression candidate in the deck's own play. **OWN-PLAY?VARIANCE-LIKELY** means the second set does not agree.
- **OPPONENT-SIDE**: the new deck still beats the old opponent, so the loss came from the opponent's new play. The
  question becomes whether the opponent improved (a good change) or the deck now responds wrongly to it (our defect).
  The inference verdict decides.
- **VARIANCE-LIKELY**: the new deck loses to the old opponent and old-vs-old also lost the paired game.
- **NO-JUDGE-GAMES**: the judge arms are missing.
- Games where no win was lost: **RESULT-BETTER**, **RESULT-SAME** (a play-only move) and **NEEDS-JUDGE**. These still
  get an inference verdict (X-3b).

## 6. Inference verdicts: every behaviour change (USER X-3b)

The sample cannot prove an improvement statistically. The per-game inference verdicts are the main signal; the win-rate
delta is supporting evidence.

- **The packet** (`packets/<job>.md`) holds:
  - the pairing, the seats, who is on the play, and each deck's result old -> new;
  - the FIRST DIVERGENT STEP of the two replay traces (content compared without the volatile fields: `why`, boards,
    sequence numbers, prose) and which side made it;
  - the board just before it (both sides' life, hand, battlefield, graveyard, library);
  - the search's own `why` lines at that step on both sides;
  - both lines for the next 40 steps, and both final boards.

  A divergence at a DRAW is marked as not a decision: an earlier event the replay does not record diverged, such as a
  shuffle or a library order.
- **Grouping.** Games are grouped by the first divergent decision: the same pairing, the same deck making it, the same
  phase, and the same kind and card on each side. A group of more than two games gets one or two representatives
  judged, and its size is reported (X-3b addendum).
- **Fan-out** (`FANOUT.md`): one Opus agent per batch of packets (default 8), never one per game. Win -> loss games come
  first, then other result changes, then play-only moves. Each agent first reads this section and the decks' cards in
  `src/cards/data/cards.json` (never card recall). For each game it returns:
  - **verdict**: likely regression / likely improvement / neutral / unclear;
  - **class**: our defect / opponent responding wrongly / clairvoyant line (not a regression; USER 2026-10-13) /
    variance;
  - **mechanism**: the first divergent decision, what each side did, and why one line is worse;
  - for a group representative, whether it speaks for the whole group.
- **Clairvoyance.** A lost line that needed knowledge of hidden cards is not a regression. In lever mode the DPE
  (`docs/design/duel-dpe.md`) re-draws, at the divergent half-turn, what the deciding side could not know, and scores
  both continuations. In binary mode the judge reads the packet's hand and library state.
- **A real loss is root-caused, never accepted**: an engine or card-model bug, the opponent's model, provider or
  forecast (the defect is not always the current player's; USER 2026-12-22), or a prune premise. Confirm it on the
  second seed set before treating it as real.
- **USER input is the last resort.** It is asked only for a game whose verdict stays "unclear" after the packet, the
  judge games and the second set, and only with the packet attached.
- **The report** gives the counts per verdict per pairing, and per group the size and representative verdicts.

## 7. Changed-game counts in practice (X-3b addendum: "we'll have to see how this approach works in practice")

One row per change judged on the tier. Add the row when the triage closes.

| date | change | games moved / total | groups | win -> loss | verdicts (regr / impr / neutral / unclear) |
|---|---|---|---|---|---|
| (none yet) | | | | | |

## 8. Hook: the USER's 1v1 reference games (X-3b, later)

When the USER has hand-played 1v1 reference games (`references/<deck>/`, saved by the viewer), they become a second
comparison. The plan:
1. Replay each reference with the duel replay checker (`test/duel_replay_check.py`).
2. At every decision of the engine side, list where the engine departs from the reference's choice.
3. Feed each departure into the same packet and verdict protocol (section 6), with the reference as the "old" line.

Nothing is built for this until references exist. The packet format already takes any two traces (`--old-trace` /
`--new-trace`).

## 9. Open items

- The split route has known gaps (`proc_gaps`): NO / ON games with gaps are ROUTE-GAP, and the census itself stays
  in-process. How often the judge route is usable per deck is measured by `route-check` (section 5).
- **Deals per pairing** is the single knob `deals` in `test/duel_census_tier.json` (default 10, 200 games). Changing it
  adds or removes whole deals: the existing deals keep their seeds, so the GT's games for deals still in the tier stay
  comparable, and new deals show as NEW games (accept them like any other change).
