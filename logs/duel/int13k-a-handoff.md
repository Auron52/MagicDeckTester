# int13k-a handoff (integrator agent #1, 2027-01-01)

Branch `wip/ctl-int13k`, worktree `/workspaces/MagicDeckTester/.claude/worktrees/ctl-int13k`. It starts from
`origin/wip/s11fix-vote` b3cc1e235b (= int13j 1488e2f33e + s11fix-vote + s11fix-vote2). Everything was cherry-picked, with no
merge commits. Handed off under the 250K rule at the coordinator's request.

## Brief (verbatim essentials from the coordinator)

- Fold s11fix-burn, s11fix-repro, duel-prunes, duel-speed2 ("includes speed6/speed7"), duel-parworlds and duel-cfcost.
- Dedupe the SACDRAW guard (keep one, default OFF) and PonderHintVerdict (two copies).
- Do NOT fold s11fix-lethal, s11fix-cyc or s11fix-sb (they come in int13k-b).
- Expected defaults: see the flags table below. Report any mismatch rather than silently changing it.
- Build: `bash scripts/box_lane.sh --slots 2 --cap-gb 10 -- env -C <worktree> env MTG_PGO=0 ./build.sh`.
- Unit tests go through the lane (2 slots).
- Copy the binary to `build/scratch/int13k/mtg-int13k-a`.
- Repros: 1 lane slot each, `--threads 1`, `env -C <worktree>`, `MTG_PGO=0`, cards `build/scratch/duel/set11/cards.json`.
- Write the record at `logs/duel/int13k-a-integration.md`.
- Push `wip/ctl-int13k` only (wip/* only; NEVER feature/control-mode, main or phase-1-2-deck-analyzer).
- Never touch pid 978594 (the set11 20-thread batch) or anything under `build/scratch/duel/set11`, except to read it.

## Source-branch discrepancy (for the parent)

`origin/wip/duel-speed2` (bd59b48f83) does NOT contain speed7. speed7 is ONE commit on top of it, on
`origin/wip/duel-speed7` (59a313aed5). The brief's expected defaults name speed7's flags (CHOOSER_STOP, OUTCOME_DUP_FOLD,
CHOOSER_BUCKETS, W0_SHARES, WINDOW_SACDRAW_SURPLUS), so I folded `wip/duel-speed7`, i.e. speed2 plus that one commit.
`origin/wip/duel-speed` (43f4a94ce6) has 2 extra commits that change only docs (panel txt); I did not fold them.

## Fold order and commits (all on wip/ctl-int13k)

| # | source (tip) | int13k commits | conflicts |
|---|---|---|---|
| 1 | s11fix-burn 74eeadcb17 | eaaea35d85 | none |
| 2 | s11fix-repro a6e88b5b9c | 45a375d84e 069974c794 19e979fcc6 | none |
| 3 | duel-prunes 68a138fde3 (6 commits on int13i) | 6aad01b468 1c488e50cc 2f015ada6e 2f6a04b02a 834f785963 5a329730d3 | none |
| 4 | duel-speed7 59a313aed5 = speed2 bd59b48f83 (14 commits on int13i) + 1 | 43552d8053 3e1dc7a562 ab3f76a98d 50802b2ecf cb9d0b3eb3 616253a06e d403b540d8 1339e02a50 1728f9874e 3879bddcc1 4616f214ee 909af09809 2894477c46 cd7fe548da 36fc6aad7b | see below |
| 5 | duel-parworlds ba3a072905 (own 4; its 6 duel-speed base commits came in with #4) | b2dcff22de 96d4f24f34 d3a5366172 2168f810a0 | see below |
| 6 | duel-cfcost 66d8e512c3 (own 3) | 044b32941d fd7ad5ccf9 178cf161b2 | see below |

## Conflict resolutions (all by hand; all in files that compile together only after the full fold)

- **37ca82cdd8** (`HeuristicArm.h`, `AIEngine.cpp`):
  - enum and kNames tails: kept both, HEAD first.
  - Completeness-price line: kept HEAD's `comp_gate`, took speed's per-job `s_comp_price`.
  - `[nc-k]` fprintf: HEAD's args (nwtop/yield/lambda/swap) + speed's `duelcost::t_vote_*` lines.
- **63ea39f24e** (moves the 4 speed slots out of heurarm): HEAD kept, minus the 4 slots FCAST_AFFORD, DUEL_BLOCK_PRICE,
  NCK_RESCORE_BASE_CEIL and NCK_COMPLETENESS_PRICE in both lists. `s_comp_price` went back to plain `EnvOn`. Net:
  HeuristicArm.h is byte-identical to s11fix-vote's.
- **b96e206d60**:
  - AIEngine: HEAD's `int K` + `k_cap` + speed's `vpool`.
  - World loop: speed's `VoteSearchScope` around HEAD's `run_top`.
  - DuelHold.cpp: HEAD's counter-replay body (s10fix-merfolk `tax_paid` continue, prunes-cyc `ret_top`/`ret_from`),
    nested inside speed's FCAST_AFFORD admission block.
- **af17245d27**: kept both (HEAD's tops/run_top + `vpool.Phase`).
- **f53ca64f58**:
  - Both the top0/_rt0 capture and speed5's vpool-before-world-0 / w0_scope.
  - `_rt0.reset(); w0_scope.reset();`.
  - Dropped HEAD's later second vpool construction.
  - `if (!w0_pool) vpool.Phase(...)`.
  - DuelRunner FovForecast: added `WinLeafPlyScope` to HEAD's counterhold lambda, which also applies the `ApplyResponses`.
- **59a313aed5 (speed7)**:
  - DecisionProvider.h / DecisionProviders.{h,cpp}: kept HEAD (int13j's copy of PonderHintVerdict + KnownTopWorthHolding)
    and dropped speed7's verbatim copy notes. **PonderHintVerdict dedupe: ONE copy** (DecisionProvider.h:~6239 virtual;
    CycloneProvider override, DecisionProviders.cpp ~44203).
  - AIEngine BlindChooseDrawSpell: speed7's `s_chooser_stop` + HEAD's Ponder-hint block; `pick` is non-const and
    PickOverSamples gets `s_chooser_stop`.
  - **SACDRAW guard dedupe:** speed7's OpponentResponses hunks were identical to s11fix-burn's copy, so git applied them as
    a no-op. ONE copy: `opresp::SacDrawLandSurplus`, `MTG_DUEL_WINDOW_SACDRAW_SURPLUS`, default OFF.
- **fdd6096fac (parworlds)**. This is the semantic merge. Parworlds was written on int13i, with no s11fix-vote,
  vote-adaptive or vote pool.
  - The parallel stage-1 lane task arms `RootTopScope` per world into `pw_tops[k]`; after WaitAll these are pushed into
    `tops` in world order, so the no-win tops exist on the lanes too.
  - `cell_search` carries speed2's VoteSearchScope / vleft / vcut (CellRes gained `bool vcut`). vleft is computed only
    when `vpool.Armed()`: 1 + the unknown cells other than (c,kk), which is exactly the old count.
  - csame uses `!r.vcut`.
  - The re-score loop has HEAD's pool admission (rc_left/rc_admit/rc_stop), then parworlds' pw post, then the commit
    loop.
  - The death rank has HEAD's dr_left/Phase plus the parworlds pw block.
  - The end block is `if (pw) {reset}` and then the smaj shortcut.
  - **New gates (int13k):** the lanes stay off when `vpool.Armed()` (MTG_NCK_VOTE_POOL, shared state) or when the
    adaptive futures are on (`k_cap != K`: MTG_NCK_ADAPT_K / _SUSPECT add worlds past the lane count). Both are DEFAULT
    OFF. In cdb0aa01bb's cause mask they are folded into bit 64 (sequential lever).
- **cdb0aa01bb**: took parworlds' cause-mask gate; bit 64 = `SequentialLeverOn() || vpool.Armed() || k_cap != K`.
- **ba3a072905 (speculative stage 1)**:
  - HEAD's top0/vpool/w0 block comes first, then the spec machinery.
  - `pw_why()` bit 64 = `SequentialLeverOn() || vpool.Armed() || AdaptKOn() || AdaptSuspectOn()`.
  - `post_stage1` has a new last parameter, `std::vector<nck::RootTopCapture>& ts` (RootTopScope per lane), fed by
    `spec_tops` (spec) or `pw_tops` (non-spec). The spec copy loop pushes `spec_tops[kk]` into `tops` in order.
  - HEAD's adaptive-futures block stays after `score(0)`, followed by `pclk.Lap(2)`.
  - The `[nc-k-wall]` print comes after `pw.reset()` and before the smaj block.
- **0406971686 (cfcost)**:
  - AIEngine: took the dry-twin block; its `post_stage1` call gets `spec_tops`. The twins do NOT arm RootTopScope, which is
    correct: dry, discarded.
  - DuelLandForecast.cpp `[duel-cf] made` trace: took cfcost's (a superset of duel-prunes' fields; log only).
- Backups of the pre-resolution conflict files: `build/scratch/int13k/AIEngine.pw-conflict.cpp`,
  `AIEngine.spec-conflict.cpp`. Resolver helper: `build/scratch/int13k/resolve_both.py`.

Not done / notes for the record:

- duel-prunes asked to move the `ctrlblock::AttackerClasses` declaration from DuelChannel.cpp:41 into Blocking.h. Left
  as is (cosmetic).
- Two `[budget-bind]` line formats now coexist, both log only:
  - duel-prunes' TurnSolver.cpp `job= side= fc= root=` (parsed by `scripts/budget_bind.py`);
  - speed6's DuelSpeed.h `side= turn= what= job= cap_ms= spent_ms=`.
  Check whether budget_bind.py tolerates the second.
- MTG_NCK_PAR_COMPLETENESS (OFF) on the sequential route does not apply VoteSearchScope to its xsearch (the pool is OFF
  too).
- The adaptive-futures world loop (AIEngine ~6224) has no VoteSearchScope (both OFF).

## Flags (grep of `EnvOn/EnvInt` in src at the fold tip; no flag read was removed vs int13j)

All match the brief's expectation:

| flag | default | expected |
|---|---|---|
| NCK_NOWIN_TOPS, NCK_IDLE_YIELDS, EXEC_SECTION_AFTER_MERGE, BP_RESOLVE_NOPROG_FOLD, LIFE_EOT_CRACK_PRICE, NCK_LAND_SWAP (CAP 2), NCK_OWN_LIFE_TIE | ON | ON |
| SPARE_INSTANT_NOWMODE, SPARE_MDFC_LAND_TIE, EXPIRING_LAND_TIE (s11fix-burn) | ON | ON |
| DUEL_EOT_LIFE_SAVE_ONLY (s11fix-repro) | ON | ON |
| DUEL_CHOOSER_STOP, DUEL_OUTCOME_DUP_FOLD (speed7) | ON | ON |
| DUEL_PW_SPEC, DUEL_CF_PREFETCH (parallel-worlds mode only; PAR_WORLDS EnvInt default 0 in batch) | ON | ON |
| DUEL_BLOCK_ONE_FOLD, DUEL_WAVE_TWIN_FOLD, DUEL_FC_ADD_TRUNC (duel-prunes) | ON | ON |
| DUEL_BIND_LOG (duel-prunes, log only) | ON | (log) |
| int13j ON set: DUEL_LIFE_TIE, PROGRESS_TIE, ATTACK_HOLD, DEATH_RANK (3 readers), EE_TUTOR_FADING_WAVE, CYCLONE_LTP_LAND + _NARROW + _SONG, DUEL_MBURN_T1_MOUNTAIN | ON | ON |
| NCK_ALIVE_LAMBDA (PM 500), NCK_ADAPT_SUSPECT, DUEL_EARLY_LAND (LAND_ALWAYS 2 / IDEAL 3) | OFF | OFF |
| DUEL_WINDOW_SACDRAW_SURPLUS (one copy), DUEL_CHOOSER_BUCKETS, NCK_VOTE_POOL_W0_SHARES=1 | OFF | OFF |
| NCK_PAR_COMPLETENESS, CYCLONE_KEEP_LAST_CYCLONE | OFF | OFF |
| speed levers: FCAST_AFFORD, FCAST_POOL, DUEL_BLOCK_PRICE, NCK_RESCORE_BASE_CEIL, NCK_VOTE_POOL (+_FIXED, _W0), DUEL_COMBAT_PRICED, DUEL_WINDOW_POOL, DUEL_OUTCOME_POOL | OFF | (OFF per records) |
| diagnostics: DUEL_DCOST, DUEL_PRTRACE, DUEL_PRUNE_STATS | OFF | - |
| int13j OFF levers (prunes-cyc/deck/ee, vote-adaptive SUPERMAJ/COMPLETE_GATE/ADAPT_K, PONDER_HINT, counterhold) | unchanged OFF | OFF |

## Build

**Build 1 (lane, 2 slots, Release, MTG_PGO=0; log `build/scratch/int13k/logs/build1.log`): FAILED.** Only
`src/ai/AIEngine.cpp` failed (the first 10 of 726 steps ran before ninja stopped):
`AIEngine.cpp:13900:35: error: qualified-id in declaration before '(' token` (`AIEngine::TryPlaySpecificLand`), plus 25
more of the same kind.

Cause: my parworlds resolution (b2dcff22de) of the re-score hunk spliced HEAD's pool-admission block after the FIRST
`const nck::Cell& rc = cells[ci];`, which is the one in the lane post loop, not the one in the commit loop. The post
loop lost its body, and TakeTurn was left one `}` short.

**Fixed in 2cf98238c5**: the 14 lines were restored from the pre-resolution backup. Every touched file was then checked
with a brace-balance scan (`build/scratch/int13k/braces.py`): AIEngine.cpp, DuelHold.cpp, DuelRunner.cpp,
DuelLandForecast.cpp, DecisionProvider(s).{h,cpp} and HeuristicArm.h all come out at depth 0.

**NOT rebuilt since the fix** (I stopped for the handoff). The next agent's first step is the rebuild. Other TUs were
never reached, so more compile errors are possible elsewhere, e.g.:
- DuelLandForecast.cpp's cfcost trace uses `std::replace` and `pf`;
- DuelHold.cpp's nested afford block uses `src.est_units`.

## Remaining, in order

0. **Rebuild**: `bash scripts/box_lane.sh --slots 2 --cap-gb 10 -- env -C /workspaces/MagicDeckTester/.claude/worktrees/ctl-int13k env MTG_PGO=0 ./build.sh` (run_in_background; log under build/scratch/int13k/logs/). Fix any further integration compile errors.
1. **Unit tests** through the lane, 2 slots:
   `bash scripts/box_lane.sh --slots 2 --cap-gb 10 -- env -C <worktree> bash scripts/unit_par.sh build/Release/mtg-test 2`.
   Wait on a DONE marker. Known pre-existing issue: test_red_elementals' Flamekin case fails when its shard runs it
   first/alone (see int13j record).
   Also worth running: the parworlds identity check `MTG_PW_TEST_SHAPE=light` (see docs/design/duel-parworlds.md;
   ~20 min at 4 lanes), because the no-win tops capture was hand-merged into the lanes.
2. **Copy the binary**: `build/wt/ctl-int13k/Release/mtg` (the worktree's build/ symlinks there) to
   `build/scratch/int13k/mtg-int13k-a`.
3. **Repros**: the manifests are already written, one dir per tag under `build/scratch/int13k/rep/<tag>/`
   (`mk_repros.py`; list in `rep/list.txt`). Run `bash build/scratch/int13k/run_repros.sh` (run_in_background). It queues
   11 one-slot lane jobs and writes `rep/<tag>/DONE` each and `rep/ALL.DONE`.

   | tag | job | stop | expectation |
   |---|---|---|---|
   | v1 | S11__Cyclone__Stompy__00 | r1 | A's T1 plays a land; `[nc-k]` line has `nwtop=1 yield=1` |
   | v2 | S11__Cyclone__Stompy__01 | r1 | A's T1 `land=Scalding Tarn`, `yield=1` |
   | v3 | S11__Merfolk__MBurn__00 | r5 | exactly 2 `[nc-k] seed=11510081 T5` summary lines; one main-2 search at T5; no `[exec-bp-noprog]` |
   | v4 | S11__MBurn__EE__00 | r3 | seq 31: `[nc-k]   land swap of cand ...` line (NCK_TRACE) and `swap=1/2`; Forest + Presence candidate scored |
   | v5 | S11__Cyclone__MBurn__01 | r4 | `seed=11510092 T4` lines: a handful, not ~62 |
   | v6 | S11__EE__MBurn__01 | r3 | no re-solve loop |
   | v7 | S11__MBurn__EE__01 | r5 | no re-solve loop; burn item 4: the staged Fiery Islet is the drop, the Mountain stays |
   | b1 | S11__MBurn__Merfolk__00 | r4 | r3 main 2 Searing Blaze + Skewer; r4 landfall Blaze on a Mistbinder |
   | b2 | S11__Merfolk__MBurn__01 | r9 | A: no land drop, Phantasmal Image cast, Sink kept |
   | b4 | S11__Merfolk__MBurn__01 | r5 | with SACDRAW=1: no Fiery Islet sacrifice at A's end step (seq 60) |
   | r1 | S10__MBurn__Cyclone__01 (set10 manifest, same cards) | r5 | EOT `end-of-turn crack keys ... rule=crack` at Burn's r5 end step (s11fix-repro: unchanged crack) |

   The expectations come from `logs/duel/s11fix-vote.md`, `s11fix-burn.md` and `s11fix-repro.md` on the branch.
   s11fix-repro's optional LA-trace repro (S10__Stompy__Merfolk__01, ~35 min) was NOT queued; it is a diagnostic, not a
   fix check.
4. **Integration record** `logs/duel/int13k-a-integration.md`: copy this file's fold/conflict/flag sections, then add the
   build/unit/repro results. Commit and push wip/ctl-int13k.

No running jobs of mine. Tip at handoff: see `git log -1` on wip/ctl-int13k (the handoff commit; the code fix is 2cf98238c5).
