# int13k-a integration record (2027-01-01)

Branch `wip/ctl-int13k` (built tree 93be780691, `HEAD:src` 5480d7a764). Base `origin/wip/s11fix-vote` b3cc1e235b (= int13j 1488e2f33e + s11fix-vote + s11fix-vote2). Integrator #1 did the fold, conflicts and build 1 (sections copied from `logs/duel/int13k-a-handoff.md`). Integrator #2 did the syntax check, build 2, unit tests, identity test, repros and the budget_bind.py fix. Cherry-picks only; no merge commits.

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

## Flags, re-verified in the final tree (integrator #2)

Grep of `EnvOn("MTG_...", true)` over `src/` at 93be780691 (the built tree) against the base b3cc1e235b: **no flag left the
default-ON set**. Exactly 12 joined it, all expected by the brief:

| flag | source | default |
|---|---|---|
| MTG_SPARE_INSTANT_NOWMODE, MTG_SPARE_MDFC_LAND_TIE, MTG_EXPIRING_LAND_TIE | s11fix-burn | ON |
| MTG_DUEL_EOT_LIFE_SAVE_ONLY | s11fix-repro | ON |
| MTG_DUEL_BLOCK_ONE_FOLD, MTG_DUEL_WAVE_TWIN_FOLD, MTG_DUEL_FC_ADD_TRUNC, MTG_DUEL_BIND_LOG (log only) | duel-prunes | ON |
| MTG_DUEL_CHOOSER_STOP, MTG_DUEL_OUTCOME_DUP_FOLD | duel-speed7 | ON |
| MTG_DUEL_PW_SPEC, MTG_DUEL_CF_PREFETCH (parallel-worlds mode only; MTG_DUEL_PAR_WORLDS unset = sequential in batch) | duel-parworlds, duel-cfcost | ON |

Already ON before this fold and still ON, each with exactly one `true` read (three for DEATH_RANK): NCK_NOWIN_TOPS,
NCK_IDLE_YIELDS, EXEC_SECTION_AFTER_MERGE, BP_RESOLVE_NOPROG_FOLD, LIFE_EOT_CRACK_PRICE, NCK_LAND_SWAP (CAP 2),
NCK_OWN_LIFE_TIE, DUEL_LIFE_TIE, DUEL_PROGRESS_TIE, DUEL_ATTACK_HOLD, DUEL_DEATH_RANK, EE_TUTOR_FADING_WAVE,
CYCLONE_LTP_LAND (+ _NARROW, _SONG), DUEL_MBURN_T1_MOUNTAIN.
Confirmed OFF (plain `EnvOn("MTG_X")` / heurarm slot): NCK_ALIVE_LAMBDA (PM 500), NCK_ADAPT_SUSPECT, DUEL_EARLY_LAND,
CYCLONE_KEEP_LAST_CYCLONE, DUEL_WINDOW_SACDRAW_SURPLUS (ONE read: the dedupe held), DUEL_CHOOSER_BUCKETS,
NCK_PAR_COMPLETENESS, FCAST_AFFORD, FCAST_POOL, DUEL_BLOCK_PRICE, NCK_RESCORE_BASE_CEIL, NCK_COMPLETENESS_PRICE,
NCK_VOTE_POOL, DUEL_COMBAT_PRICED, DUEL_WINDOW_POOL, DUEL_OUTCOME_POOL; EnvInt NCK_VOTE_POOL_W0_SHARES = 1.
**Defaults: no mismatch with the brief.**

## Build

- **Build 1** (integrator #1) FAILED in AIEngine.cpp (parworlds re-score splice); fixed in **2cf98238c5**: HEAD's pool-admission block had been spliced after the
  FIRST `const nck::Cell& rc = cells[ci];` (the lane post loop, not the commit loop), so the post loop lost its body and
  TakeTurn was one `}` short; the 14 lines were restored from the pre-resolution backup (details in
  `logs/duel/int13k-a-handoff.md`, "Build").
- **Pre-build syntax check** (integrator #2): `g++ -fsyntax-only` with the Release compile_commands.json flags on **105
  TUs**: every .cpp the fold changed (AIEngine, DuelHold, DuelLandForecast, DuelRunner, DuelChannel, TurnSolver,
  Blocking, DuelProviders, OpponentResponses, main) + DecisionProviders.cpp + every .cpp (src and test/unit) that includes
  a header the fold changed (NcK.h, DuelSpeed.h, DuelParWorlds.h, DuelCfPrefetch.h, DuelPruneStats.h, BudgetBindLog.h,
  ChooserFold.h, LifeTwin.h, DuelHold.h, DuelProviders.h, OpponentResponses.h, DuelSplit.inc). **0 errors** (one
  pre-existing `-Wdeprecated-enum-enum-conversion` warning in DecisionProviders.cpp:60668). Script:
  `build/scratch/int13k/syntax.py`, logs `build/scratch/int13k/logs/syntax/`.
- **Build 2** (lane, 2 slots, Release, MTG_PGO=0, tree 93be780691 / `HEAD:src` 5480d7a764): **PASS**, 719/719, no
  further fix needed. Log `build/scratch/int13k/logs/build2.log`.
- Binaries: `build/scratch/int13k/mtg-int13k-a` (sha256 12e2a7fa0cfb4cba...) and `build/scratch/int13k/mtg-test-int13k-a`
  (sha256 0541547877c03cfc...), copies of `build/wt/ctl-int13k/Release/{mtg,mtg-test}`.

**Build fixes in total: one** (2cf98238c5, the lost lane-post-loop body in TakeTurn). No other hand-merged file needed a
change.

## Unit tests

`scripts/unit_par.sh build/Release/mtg-test 2` through the lane (2 slots): **PASS, 6441 / 6441 test cases** (8 shards).
Log `build/scratch/int13k/logs/unit1.log`. No integration breakage and no failing shard. The known order-dependent
test_red_elementals Flamekin case did not fail in this sharding.

## Parworlds identity test (light shape)

`MTG_PW_TEST_SHAPE=light mtg-test-int13k-a --test-case='duel-parworlds*'` through the lane (2 slots; the 4-lane arm
oversubscribes them, which is harmless for an identity check): **PASS, 2 / 2 cases, 48 / 48 assertions.** EE vs Stompy
160 s, Cyclone vs EE 705 s. `[parworlds] votes=8 parallel=8 ... seq_lever=0 spec_kept=8 spec_discarded=0`: the votes really
ran on the lanes with the speculative stage 1 kept, so the hand-merged no-win tops capture (`pw_tops` / `spec_tops` pushed
in world order) plays byte-identically to the sequential route. Log `build/scratch/int13k/logs/pw_light.log`.

## Repros (binary mtg-int13k-a, 1 lane slot each, --threads 1, cards build/scratch/duel/set11/cards.json)

All 11 exited 0. Output `build/scratch/int13k/rep/<tag>/{out,err}.txt`, traces in `rep/<tag>/trace/`.

| tag | job / stop | expected | verdict | evidence |
|---|---|---|---|---|
| v1 | S11__Cyclone__Stompy__00 r1 | A's T1 land; `nwtop=1 yield=1` | **land + nwtop MATCHED; yield=0** | `[nc-k] seed=11510051 T1 ... cands=4 pick=3 changed=1 landtie=1 nwtop=1 yield=0 swap=1`; trace `T1 MAIN_1 PLAY_LAND Mountain`. The yield did not fire because the pass was not the pick: each land candidate wins world 0 on T5 and the pass only on T6 (`cand 0 {<pass>} wt: 6 nw...`, `cand 3 {land=Mountain} wt: 5 nw ... 8`), so key (2) already chose a land. The land swap turned `land=Scalding Tarn` into `{land=Mountain}` (life). So the outcome is the intended one, reached by the vote itself. |
| v2 | S11__Cyclone__Stompy__01 r1 | A's T1 `land=Scalding Tarn`, `yield=1` | **yield MATCHED; the land is Mountain, not Tarn** | `idle yields: pass cand 2 -> cand 0 {land=Mountain}`; `cand 0 {land=Mountain} wt: nw nw nw 7 14 nw 7 nw` vs `cand 1 {land=Scalding Tarn} wt: ... 14 ...` (3/8 vs 1/8); `[nc-k] seed=11510052 T1 ... yield=1`; trace `T1 MAIN_1 PLAY_LAND Mountain`. The Mountain proposal wins more worlds than the Tarn. |
| v3 | S11__Merfolk__MBurn__00 r5 | 2 `[nc-k] seed=11510081 T5` lines; one main-2 search; no `[exec-bp-noprog]` | **MATCHED** | `grep -c "[nc-k] seed=11510081 T5 "` = 2 (`{land= + 0:Light Up the Stage dig}`, then `{land=Mountain dig}`); `[exec-bp-noprog]` = 0. The output has no `[search]` lines to count main-2 searches directly. The duel trace has 86 steps in total, with no MAIN_2 step at T5 (set11 ran 56 re-entries at this step). |
| v4 | S11__MBurn__EE__00 r3 | seq 31 land swap (`swap=1/2`), Forest + Presence scored | **NOT REPRODUCED (diverged)** | The game diverges at EE's T1: it plays `Forest`, where set11 played `Temple Garden`, and casts T2 Utopia Sprawl. At T3 EE plays `Temple Garden + Oblivion Ring` (cands 0-11, all O-Ring lines; Temple Garden `#rad0` pays no life; `swap=0`, no `land swap` line). Seq 31's premise (Foothills leaders that pay life) does not arise, so the swap cannot be checked on this game. |
| v5 | S11__Cyclone__MBurn__01 r4 | `seed=11510092 T4` lines: a handful, not ~62 | **MATCHED** | 1 line at T4 (2 at T3); no `[exec-bp-noprog]`. |
| v6 | S11__EE__MBurn__01 r3 | no re-solve loop | **MATCHED** | 1 `[nc-k]` summary per side per turn T1-T3. |
| v7 | S11__MBurn__EE__01 r5 | no loop; the staged Fiery Islet is the drop, the Mountain stays | **loop MATCHED; Islet part consistent, weak (diverged)** | At most 3 summaries per turn (A's T3, two Light Up the Stage re-solves). The game diverges at A's T3 (two LUtS in main 1). T4: T3's LUtS staged Islet card 12 (`kept: [20, 12]`, expiring T4), and T4 drew Islet card 11; `PLAY_LAND` card 12, so the expiring staged copy was the drop. T5: `PLAY_LAND Fiery Islet` with the drawn Mountain kept (`hand ['Searing Blaze', 'Mountain']`). Set11's exact state (staged Islet vs drawn Mountain) does not occur. |
| b1 | S11__MBurn__Merfolk__00 r4 | r3 main 2 Searing Blaze + Skewer; r4 landfall Blaze on a Mistbinder | **r3 MATCHED; r4 moot** | `T3 MAIN_2 CAST_SPELL Searing Blaze`, `T3 MAIN_2 CAST_SPELL Skewer the Critics` (set11: Skewer alone). Blaze was spent at r3, so the r4 hand (`Price of Progress, Mountain, Chandra's Incinerator`) has no Blaze: `T4 MAIN_1 PLAY_LAND Mountain`. |
| b2 | S11__Merfolk__MBurn__01 r9 | A: no land drop, Phantasmal Image cast, Sink kept | **MATCHED** | T9: `DRAW Phantasmal Image`, `CAST_SPELL Phantasmal Image`, `COMBAT ATTACK`, no PLAY_LAND; Sink into Stupor (drawn T8) not cast. |
| b4 | same, r5, `MTG_DUEL_WINDOW_SACDRAW_SURPLUS=1` | no Fiery Islet sacrifice at A's end step (seq 60) | **MATCHED** | Through A's r5 end step and B's r5, B's battlefield stays `['Mountain', 'Fiery Islet']` (set11 step 63-64: RESPONSE draw, Islet to the graveyard). In b2 (guard OFF, the default) the Islet is gone by r6, as in set11. The game differs from b2 from A's T4 on. |
| r1 | S10__MBurn__Cyclone__01 r5 | EOT `end-of-turn crack keys ... rule=crack` at Burn's r5 end step | **MATCHED** | `[duel-resp] ... by=B round=5 end-of-turn crack keys fetch=39 rule=crack ...` then `end-of-turn crack 39 -> Mountain (of 2)`: the crack is unchanged, as s11fix-repro predicted. |

Repro wall (one thread, loaded box): v1 454 s, v2 978 s, v3 6,872 s, v4 2,703 s, v5 3,854 s, v6 3,103 s, v7 4,275 s,
b1 814 s, b2 3,360 s, b4 3,013 s, r1 4,780 s.

## scripts/budget_bind.py and the two [budget-bind] formats

The old parser did not crash on speed6's `side= turn= what= job= cap_ms= spent_ms=` line (DuelSpeed.h BudgetBindLine:
vote_search / vote_w0 / vote_declined_round / window_leaf). But it folded those lines into the duel-prunes table as
`fc=?` records with 0 binds, and `--own` dropped them. Fixed in this commit: a record with `what=` and no `fc=` goes to
its own table (job, side, turn, what -> records, cap_ms, spent_ms). The duel-prunes table is unchanged. Tested on one
line of each shape with and without `--own`. Both shapes are log-only; the pools that print speed6's line are default OFF.

## Notes / for the parent

- **Commit route.** The coordinator reuses the ctl-int13k worktree after the unit tests, so this record and the
  budget_bind.py fix were committed in a detached scratch worktree (`.claude/worktrees/int13k-rec`) on top of 93be780691,
  and pushed to `origin/wip/ctl-int13k`. The local `wip/ctl-int13k` ref in the shared repo was NOT moved. Fetch origin to
  pick it up.
- v1/v2 deviate from the s11fix-vote record's literal signatures (v1 `yield=0`; v2 Mountain, not Tarn), but both reach
  the fix's intent (a T1 land rather than the idle pass), through key (2) and through the Mountain proposal winning 3/8
  worlds. The parent should decide whether that is acceptable.
- v4 (the land-swap twin at seq 31) is untested by this repro: the game diverges at EE's T1 (it now plays a basic Forest
  T1). A targeted check would need a fixture of seq 31's board. The unit tests of nck::LandSwapGroup / LandSwapOrder pass.
- Still open from integrator #1 (cosmetic or default-OFF paths): `ctrlblock::AttackerClasses` declaration not moved to
  Blocking.h; MTG_NCK_PAR_COMPLETENESS's sequential xsearch and the adaptive-futures world loop have no VoteSearchScope
  (both paths OFF, as is the vote pool).
