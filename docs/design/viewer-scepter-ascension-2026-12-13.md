# Viewer: Scepter imprint display + always-taken Scepter / Ascension / suspend optionals; Creatureless Burn generation (2026-12-13)

Checkpoint for in-flight work (primary checkout, branch `phase-1-2-deck-analyzer`).

## User requests (verbatim)

- "Isochron Scepter should have the imprinted card attached to it like an Aura. Also, the decision whether to
  cast the spell should be disabled for the time being. The only case I can imagine wanting to do that is if the
  board changed in between the activation and the cast. None is relevant to goldfishing."
- "Pyromancer ascension should also skip the counter question. It is default yes."
- "Another thing we may want to add to the list is skipping the question of whether to cast rift bolt or other
  cards from suspend. That is a yes in essentially every situation I can think of, particularly in goldfish."
- "Yes, i finished a set of 10 references for Creatureless Burn. Please test the engine vs those and, if
  everything passes continue to run the mulligan profile and value-leaf overnight."
- "(for Creatureless Burn, Modern Auras should wait for references to be created)"
- "I don't need the viewer anymore." (after the 2026-12-13 ~10:00 UTC OOM restart)

## Changes (all human-play only; autonomous play already always took all three)

- `src/main.cpp` `JsonBattlefield`: new `imprinted_card` field on a Scepter row (from `ScepterImprintedCard`).
  Removed the `scepter_cast_copy`, `ascension_counter` and `suspend_cast` operation words (no longer emitted).
- `src/core/EffectHandler.cpp` `ResolveScepterCastCopy`: prompt removed; the copy is always cast when legal.
- `src/core/SpellEffects.h`: Pyromancer Ascension's counter prompt removed (always taken); the suspend
  "may cast" prompt removed -- human play takes the provider default `TakeFreeCast` (Generic: cast unless its
  on-cast self-damage would kill us), as autonomous play always did.
- `tools/play/index.html`: Scepter imprint drawn under the Scepter (EXILED style, Scepter tooltip); dead
  `scepter_cast_copy` / `ascension_counter` / `suspend_cast` panel branches removed.
- `tools/play/DECISIONS.md`: Creatureless Burn row and the Rift Bolt sentence updated.
- `test/viewer_protocol_check.py`: `always_taken_free_cast()` -- a recorded TAKE of any of the three prompts is a
  losslessly skippable dead frame in the deletion alignment (a recorded DECLINE stays loud). All 41 recorded
  "(suspend)" frames across 6 decks were takes (chosen 0).
- `test/unit/test_creatureless_burn.cpp`: case "Scepter's copy cast and Ascension's quest counter are always
  taken, never prompted" (compiled only by the full `mtg-test`, i.e. overnight / Windows CI).

## References

Creatureless Burn: s1-s5, s7-s10 (9 games; no s6) committed + pushed (`af095e9a7`, `3050c4c94`, next commit);
s10 also under `references/suboptimal/Creatureless_Burn/`.

## State (updated 2026-12-13 20:30 UTC)

- 2026-12-13 ~10:00 UTC: container OOM-restarted (my `suite_gate.py --cost` -- a pooled tier -- beside a 4-job
  build). Viewer NOT restarted (user no longer needs it).
- Verified on the rebuilt binary (all PASS): `viewer_protocol_check --strict` over Creatureless Burn + the 5
  suspend decks: 59 refs, 19 ok / 40 repaired, 0 drift, same win turns. `ref_bench --deck creatureless_burn`:
  9 refs, search 5.000 vs human 5.333, 0 short, 3 faster (s2, s5, s10). Scoped smoke creaturelessburn 3/3
  byte-identical. `viewer_decision_types_check.js` OK. (`viewer_client_check.js` not re-run.)
- Committed LOCALLY as `cf72f2f0a` (NOT pushed: gated; land after the generators, full smoke needed).
- OVERNIGHT CHAIN RUNNING: `logs/creaturelessburn_gen/chain.sh`, PID 24799 (`chain.pid`), started 10:42 UTC at
  `MTG_BUILD_JOBS=2` (a -j4 PGO build reached 8/10 GB within a minute; killed and relaunched). Status:
  `logs/creaturelessburn_gen/STATUS`, DONE/STOPPED markers there; stage logs `pgo.log`, `mullgen.log`,
  `valueleaf.log`; keepgen progress `logs/Creatureless_Burn_mullgen/gen.log` (`monitor:` lines).
  - PGO ok 13:04. mullgen settings screen picked d1 b3 (0.15x play), K=16, written to the deck profile.
  - Gen (fast, R cap 30) started 13:54: 102,338 size-7 cells + 106,620 sub-tables (sub 100% by 18:29);
    at 20:29 in refine subwave 2 (46,674), spec7 begun, 0% idle, 7 GB free.
  - Chain on quarantine (rc!=0 with a `.DISABLED` file) still runs the value leaf; a real failure -> STOPPED.
- Session cron (2-hourly at :17, session-only) + a PID waiter (110-min cap, re-arm) watch it; both die with the
  session -- a new session must re-arm a waiter on the PID and recreate the 2-hourly timer.

## Follower (added 2026-12-14 01:37 UTC)

`logs/creaturelessburn_gen/follow.sh` (detached, PID in `follow.pid`) waits for the chain to exit, then
gzips the keep table (`gzip -kn`) and COMMITS the deck artifacts LOCALLY (profile.json, value(.DISABLED).json,
keepmodel profile/raw `.json.gz`). It never pushes. Its lines go to the same `STATUS` file ("follower: ...").
So if the owning session runs out of budget, the remaining work is only: land through `push_queue.py join`
(full smoke `MTG_PGO=0` under the lease), then watch Windows CI.

## Chain result (2026-12-14)

* **Mulligan: ADOPTED** 08:00 UTC. Keep (exhaustive vs static) -0.0645t (4/4 seed pairs, t -8.6);
  confounded bottoming -0.0443t (4/4, t -10.2). Its own regression run (visibility only): 2 pass / 5 moved.
* **Value leaf: NOT ADOPTED** (E.5, USER's call): staged +0.00587t (t +5.0, 1.45x units), nlesc +0.00613t,
  nlfit +0.01313t, emul +0.00350t (0.91x units) -- all notably worse. Staged model stays in
  `logs/eval/Creatureless Burn.value.STAGED.json`. E.8 sparse ladder: net +1 turn (1 game of 4000, seed 7715000
  gi 397 T5->T6) -- a RESIDUAL LOSER the rules say to root-cause (owed, small).
* Follower committed the artifacts; rebased onto origin 09b4c75b7 (conflicts with origin's Semblance Anvil imprint
  in main.cpp / index.html resolved: one shared `imprinted_card` field, Anvil and Scepter each fill their own row).
* Overnight d5 play rows resized 300 -> 425 (Hinata's floor, keep-table adoption). Detached GT run
  `logs/creaturelessburn_land/gt.sh` (PID file `pid`, `STATUS`, `DONE`): Release build, then deck-scoped
  smoke / regression / overnight, NO accept. Next: read audits, accept each tier with the same `--deck=`,
  commit GT, `push_queue.py join`, smoke under the lease (`landing_scope.py`), land, watch Windows CI.

## Landed (2026-12-14 19:54 UTC)

`32519f0a3` landed through the push queue after a full smoke under the lease (`MTG_PGO=0`, 303/303, no play
changes; lease build 14 min + smoke 116 min). Before it: keep-adoption attribution on regression -- 725 changed
games, 0 unexplained, OFF replay reproduces old GT (rebase did not move the deck); GT accepted for smoke /
regression / overnight with `--deck=creaturelessburn,creaturelessburn2hg`.

**E.8 residual loser root-caused: budget churn.** Seed 7715000 gi 397 (one-game jobs `seed 7715397,
game_index 397, max_turns 8`, scratch `build/scratch/cb_sparse_loser/`): shipped d5 b20 live T5 (34,041 units)
vs sparse T6 (11,389 units) reproduces; at d8 b0 both arms win T5 with the identical digest a27abc4698324cf1.
Recovers at large budget, so not a completeness defect; sparse stays NOT adopted (the E.8 rule wants net <= 0).

## STATUS: COMPLETE (2026-12-14 ~22:30 UTC)

All landed: `32519f0a3` (batch) and `75d328102` (urgent CI fix: two midrange-burn suspend tests updated to the
no-prompt ruling). Windows CI green on 75d328102. Timer and waiters removed. Nothing running.
Open USER questions: value leaf stays off (recommended); keep table kept despite overnight searched +0.07t/g;
should `landing_scope.py` give SCOPE none for test/unit files only mtg-test compiles. Modern Auras waits on refs.

## Next steps

1. When the chain is DONE: commit the adopted mulligan / value-leaf artifacts locally, report verdicts.
2. Then land the batch (`cf72f2f0a` + artifacts) via `push_queue.py join` (full smoke under the lease,
   `MTG_PGO=0`), and watch Windows CI.
3. Modern Auras generation waits for the user's references.

## Why the overnight d5 rows read slower under the keep table (2026-12-14 23:50 UTC)

Overnight d5 (paired 4x300 old vs new GT) read +0.039 t/g slower. Decomposed per game using the
keep gate's own wins (`logs/keepmodel_exh_keep_Creatureless_Burn_r1/wins`, same seeds 4004..7007,
static arm reproduces the old GT 1199/1200), loss = T11, 4x425 games:

| step | delta t/g | t | faster / slower |
|---|---|---|---|
| keep: static -> table (both look-ahead bottom) | -0.087 | -3.0 | 242 / 179 |
| bottom: look-ahead -> table (table keep) | +0.138 | +12.0 | 1 / 183 |
| net (what GT shows) | +0.051 | +1.7 | 218 / 291 |

The no-table bottomer plays trial games on the real library order, so it is clairvoyant per seed;
the table can essentially never beat it game for game (1 of 184). Not seed-specific.

Fair check on FRESH seeds (3101000/3202000/3303000/3404000, 4x400, d5 b20,
`MTG_CONFOUND_BOTTOM=3` on both arms; `logs/cb_fair_ab/`): new shipped policy (table keep + table
bottom) vs old (static keep + look-ahead bottom) **-0.1125 t/g, se 0.033, t -3.4, 4/4 seeds faster,
unwon 47 -> 32**, and the table arm costs ~4x less CPU (no bottoming trial games).
