# int13k-d integration record (wip/ctl-int13kd)

Base: `wip/ctl-int13kc` 72048bd8c3 (int13k-c). Scope: cherry-pick, flag check and syntax check. **No build and no games.**
The parent builds int13k-d incrementally in the ctl-int13k tree.

All three source branches fork from 72048bd8c3 itself, so each branch's own commits are exactly
`git log 72048bd8c3..origin/wip/s12fix-<x>`. wip/s12fix-budget is stacked on wip/s12fix-cf, so cf's two commits were
picked once (under cf) and budget contributed only its own three.

## Picks (cherry-picked in this order, oldest first)

| source | source commit | int13k-d commit | what |
|---|---|---|---|
| wip/s12fix-cyc 43fb44c869 | 43fb44c869 | 1d7cf91885 | bound leader never a dropping plan (MTG_NCK_BOUND_CLEAN_LEAD ON), defender FoV at the cycle (MTG_DUEL_DEF_HAND_CYCLE_FOV ON), surplus-Cyclone Remand prune (MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE OFF); AIEngine.cpp, DuelDefenderModel.cpp, NcK.h, TurnSolver.cpp, CycloneDuel.{h,cpp}, test_s12fix_cyc.cpp, CMakeLists line, record logs/duel/s12fix-cyc.md + repro manifests logs/duel/s12fix-cyc-repro/ |
| wip/s12fix-cf ec4b95059d | 921b43e756 | ddaaea0915 | addition prefix resume (MTG_DUEL_FC_ADD_RESUME ON, live only under MTG_DUEL_CTR_RESUME) + permissive flagged CF allowance (MTG_DUEL_CF_ALLOW OFF); DuelChannel.h, DuelLandForecast.cpp, DuelPruneStats.h, DuelRunner.cpp, test_s12fix_cf.cpp, CMakeLists line |
| | ec4b95059d | 1e28d1a19c | record logs/duel/s12fix-cf.md + manifests/tools logs/duel/s12fix-cf/ |
| wip/s12fix-budget 12a1531cd7 | 72b5ab8ac4 | 79a1b9e832 | forecast per-turn scope carries the FIT R (MTG_DUEL_FC_CARRY_LEARNED ON, live only under MTG_DUEL_CTR_RESUME) + FIT reuses the calibration's d1 pass (MTG_FIT_CAL_REUSE OFF; _VERIFY diagnostic); TurnSolver.{h,cpp}, DuelChannel.h, DuelLandForecast.cpp, DuelRunner.cpp, test_s12fix_budget.cpp, CMakeLists line |
| | 098e167b6f | 9eb9cead5f | record logs/duel/s12fix-budget.md + logs/duel/s12fix-budget/ |
| | 12a1531cd7 | 49d07296e4 | record: cross-deck b2 split (parent) |

## Conflicts and resolutions

**None.** Every pick applied cleanly. Git auto-merged `src/ai/TurnSolver.cpp` for the budget pick, because cyc had also
touched it, in disjoint hunks. `CMakeLists.txt` took all three new unit tests (lines 572, 579 and 580:
test_s12fix_cyc.cpp, test_s12fix_cf.cpp, test_s12fix_budget.cpp). cf and budget share DuelChannel.h, DuelLandForecast.cpp
and DuelRunner.cpp, but budget was written on top of cf, so those applied in sequence. No handoff-only or log-only commit
had to be skipped. All three records (logs/duel/s12fix-cyc.md, s12fix-cf.md, s12fix-budget.md) are in the tree.

## Flag defaults

Diff of every `EnvOn("MTG_...", true)`, `EnvOn("MTG_...")` and `EnvInt("MTG_...", N)` string over src/ and test/unit,
72048bd8c3 -> int13k-d. Only additions, and **nothing removed or changed**:

| flag | source | default in int13k-d | reader | intended |
|---|---|---|---|---|
| MTG_NCK_BOUND_CLEAN_LEAD | s12fix-cyc #19 | ON | src/ai/NcK.h:1306 | ON (sound ordering fix) |
| MTG_DUEL_DEF_HAND_CYCLE_FOV | s12fix-cyc #23 | ON | src/ai/DuelDefenderModel.cpp:587 | ON (opponent-model gap) |
| MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE | s12fix-cyc #21 | OFF | src/ai/duel/CycloneDuel.cpp:223 | OFF (lossy prune, USER question) |
| MTG_DUEL_FC_ADD_RESUME | s12fix-cf Fix 1 | ON (inert while MTG_DUEL_CTR_RESUME is off) | src/duel/DuelLandForecast.cpp:142 | ON |
| MTG_DUEL_FC_ADD_RESUME_VERIFY | s12fix-cf | OFF (diagnostic) | src/duel/DuelRunner.cpp:5752 | OFF |
| MTG_DUEL_FC_ADD_RESUME_MAX | s12fix-cf | EnvInt 64 | src/duel/DuelRunner.cpp:4443 | 64 |
| MTG_DUEL_CF_ALLOW | s12fix-cf Fix 2 | OFF | src/duel/DuelLandForecast.cpp:194 | OFF (lossy, USER's call) |
| MTG_DUEL_CF_ALLOW_MULT | s12fix-cf | EnvInt 64 | src/duel/DuelLandForecast.cpp:199 | 64 |
| MTG_DUEL_FC_CARRY_LEARNED | s12fix-budget Fix B | ON (inert while MTG_DUEL_CTR_RESUME is off) | src/duel/DuelLandForecast.cpp:143 | ON |
| MTG_FIT_CAL_REUSE | s12fix-budget Fix A | OFF | src/ai/TurnSolver.cpp:146210 | OFF |
| MTG_FIT_CAL_REUSE_VERIFY | s12fix-budget | OFF (diagnostic) | src/ai/TurnSolver.cpp:146211 | OFF |

Existing flags the records name, unchanged: MTG_DUEL_CTR_RESUME OFF (DuelRunner.cpp:4451; s12fix-cf Q1 took the default
"left OFF", so Fix 1 and Fix B are inert until the USER turns it on), MTG_DUEL_FC_ADD_CF ON, MTG_DUEL_FC_ADD_TRUNC ON,
MTG_FCAST_TURN_POOL OFF, MTG_DUEL_DEF_HAND_FOV ON, MTG_DUEL_LEAF_CYCLE_FOV OFF, MTG_DUEL_DELUGE_LTP ON,
MTG_DUEL_CYC_REMAND_RANK OFF, MTG_DUEL_RETURN_COUNTER_TOP OFF, MTG_NCK_DROPPING_NOT_PLAYED ON, MTG_NCK_HONEST_TWIN ON.

int13k-c's defaults survived (from logs/duel/int13kc-integration.md): NCK_IDLE_NOM2, NCK_IDLE_LANDONLY,
NCK_IDLE_LAND_FIRST, NCK_COMP_NOWIN_TOPS, DUEL_EE_PITCH_BUCKET, DUEL_EE_WAVE_ETB, DUEL_KNOWN_TOP_MAIN,
DUEL_EE_AURA_SPREAD, DUEL_LA_ISLANDIZE, DUEL_FC_HEX_COUNTS, DUEL_LA_OPP_LOOP_SWEEP, DUEL_LA_FADE_UPKEEP and
DUEL_LA_FADE_SYNC are all ON. DUEL_DEF_WAVE_RESERVE and DUEL_EARLY_LAND are OFF.

## Syntax check

`g++ -std=gnu++20 -fsyntax-only` through the lane (1 slot, `box_lane.sh --slots 1 --cap-gb 4`), using ctl-int13k's Release
compile_commands with the src/test `-I` rewritten to the ctl-int13kd tree (the build's generated/ and _deps/ dirs are only
read; new unit tests borrow test_s11fix_vote.cpp's entry). Scripts: build/scratch/int13kd/{syntax.py,syntax_run.sh,
syntax_list.txt}; per-file logs: build/scratch/int13kd/logs/syntax/. **SYNTAX DONE bad=0** (rc=0, 2027-01-01T22:08:12Z). Every
line names the ctl-int13kd path:

```
OK  rc=0 errors=0 .../ctl-int13kd/src/ai/AIEngine.cpp
OK  rc=0 errors=0 .../ctl-int13kd/src/ai/DuelDefenderModel.cpp
OK  rc=0 errors=0 .../ctl-int13kd/src/ai/TurnSolver.cpp
OK  rc=0 errors=0 .../ctl-int13kd/src/ai/duel/CycloneDuel.cpp
OK  rc=0 errors=0 .../ctl-int13kd/src/duel/DuelLandForecast.cpp
OK  rc=0 errors=0 .../ctl-int13kd/src/duel/DuelRunner.cpp
OK  rc=0 errors=0 .../ctl-int13kd/test/unit/test_s12fix_budget.cpp
OK  rc=0 errors=0 .../ctl-int13kd/test/unit/test_s12fix_cf.cpp
OK  rc=0 errors=0 .../ctl-int13kd/test/unit/test_s12fix_cyc.cpp
OK  rc=0 errors=0 .../ctl-int13kd/test/unit/zz_int13kd_headers_tu.cpp   (uncommitted TU: NcK.h, CycloneDuel.h, DuelChannel.h, DuelPruneStats.h, TurnSolver.h)
```

No warnings on the source files. Each test TU has one `-Winvalid-pch` warning: ctl-int13k's mtg-test .gch was rejected,
so GCC parsed the PCH's text header (`cmake_pch.hxx`). That header's quoted includes resolve through the ctl-int13kd `-I`
first, so the test TUs were checked against the ctl-int13kd headers. All three new tests are registered in CMakeLists.txt
(lines 572, 579, 580).

## Repros (union of the three records; for the validator)

Run each through the lane, one slot, from the int13k-d tree (the manifests use repo-relative deck paths, so `env -C` the
tree):

```
bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 1 --cap-gb 6 -- env -C <int13kd tree> env MTG_PGO=0 <ENV> <mtg> \
  --batch <manifest> --threads 1 --cards-json /workspaces/MagicDeckTester/build/scratch/duel/set11/cards.json \
  --game-log-dir <dir> --game-trace-dir <dir>
```

Unit tests: `mtg-test -tc="s12fix-cyc*"`, `-tc="s12fix-cf*"`, `-tc="s12fix-budget*"` (none of them has been run yet:
they need a build).

### s12fix-cyc (manifests logs/duel/s12fix-cyc-repro/)

| # | manifest | ENV | expected |
|---|---|---|---|
| cyc-19 | r19_S10r_Cyclone_EE_00_r2.json (stop 2) | MTG_NCK_TRACE=1 | in Cyclone's r2 vote `bound` no longer cuts {Myriad Landscape} / {Blood Crypt}; no "dropping cand ... not played" step leaves only `<pass>`; Cyclone plays a land (Myriad Landscape or Blood Crypt) instead of passing with two lands in hand. `MTG_NCK_BOUND_CLEAN_LEAD=0` reproduces the pass |
| cyc-20 | r20_S11_EE_Cyclone_01_r4.json (stop 4) | MTG_FOV_DUMP=1 | diagnosis only (~2 CPU-h): the Cyclone branch's FovForecast shows EE resolving Enchanted Evening / Opalescence, with no Remand window, before Cyclone's T+2 combo turn, and that branch scores below the Deluge branch |
| cyc-21 | r21_S11_Cyclone_EE_00_r6.json (stop 6) | MTG_DUEL_CYC_SURPLUS_REMAND_PRUNE=1 | at seq 89-94 the free-cast Cyclone is taken (or declined) with no Remand on it, and Remand stays in hand. Without the flag the Remand play reproduces |
| cyc-23 | r23_S11_Cyclone_EE_01_r6.json (stop 6) | MTG_NCK_TRACE=1 | in Cyclone's r6 vote (seq 89) the worlds whose sampled EE hand holds FoV + a green pitch card no longer read the Song/Song/LTP/Cyclone/Curator line as T6 (a plain draw instead), so the vote is no longer 8/8 T6. The play may not change; the value should |

### s12fix-cf (manifests logs/duel/s12fix-cf/)

| # | manifest | ENV | expected |
|---|---|---|---|
| cf-A identity | cyc_ee00_r1.json (S10r__Cyclone__EE__00, stop 1) | MTG_DUEL_CTR_RESUME=1 MTG_DUEL_FC_ADD_RESUME_VERIFY=1 MTG_DUEL_CF_TRACE=1 MTG_DUEL_PRUNE_STATS=1 | every `[cf-resume] verify` line `same=1` (about 56 of EE's 81 addition games resumable); EE's r1 `[nc-k]` line as in cf-B's control arm |
| cf-B saving | same | arm 1 MTG_DUEL_CTR_RESUME=1 MTG_DUEL_DCOST=1; arm 2 the same + MTG_DUEL_FC_ADD_RESUME=0 | same `[duel]` digest and `[nc-k]` lines; `[duel-dcost]` fc_add CPU of EE's T1 about half in arm 1 (units unchanged) |
| cf-C allowance | cyc_ee00_r2.json (stop 2) | MTG_DUEL_CF_ALLOW=1 MTG_DUEL_DCOST=1 (optionally + MTG_DUEL_CTR_RESUME=1) | r1 identical to the default (no `[cf-allow]` line in round 1); `[cf-allow] cut` lines in EE's r2 searches; EE's r2 turn far below set 11's 14,201 s; compare its r2 decision with set 11's (Heath + Sterling Grove, seq 13-14) |
| cf-D #26 | ee_cyc01_r4.json (S10r__EE__Cyclone__01, stop 4) | default, then MTG_DUEL_CTR_RESUME=1, then + MTG_DUEL_CF_ALLOW=1 | set 11: EE r2 8,765 s, r3 21,989 s, r4 16 h+ unfinished. Multi-hour per arm: only if the long tail is wanted |

### s12fix-budget (manifests logs/duel/s12fix-budget/; cyc_ee00_r1.json is byte-identical to s12fix-cf's)

| # | manifest | ENV | expected |
|---|---|---|---|
| bud-A reuse identity | cyc_ee00_r1.json | MTG_DUEL_FC_ADD_CF=0 MTG_FIT_CAL_REUSE_VERIFY=1 MTG_P16_TRACE=1 | output byte-identical to the default; one `[fit-cal-reuse] verify` line per first-FIT forecast decision (8 in EE's T1 main forecasts); the `same=` count decides whether Fix A is an identity |
| bud-B reuse saving | same | arm 1 default; arm 2 MTG_FIT_CAL_REUSE=1 (both + MTG_DUEL_FC_ADD_CF=0 MTG_P16_TRACE=1) | arm 2: every T1 Cyclone forecast decision shows `F1:0/0/3/...` after its `C1`; Cyclone forecast units about -21% (`p16split.py ... Cyclone 18000`); compare EE's `[nc-k]` line and `[fc-trace] ... casts=` per world |
| bud-C carry | same (additions ON) | arm 1 MTG_DUEL_CTR_RESUME=1 MTG_P16_TRACE=1; arm 2 + MTG_DUEL_FC_CARRY_LEARNED=0 | arm 2 reproduces s12fix-cf r1s (a `C1` in Cyclone's T2 and T3 forecast decisions, T2 ~70K units); arm 1 has `C1` only at T1 of each forecast game and T2 ~34K; compare both to the default (`logs/duel/s12fix-cf/cmp_scope.py`): arm 1 should differ from the default in fewer worlds / addition games than s12fix-cf's 2/8 and 13/81 |
| bud-D resume identity | same | MTG_DUEL_CTR_RESUME=1 MTG_DUEL_CTR_RESUME_VERIFY=1 MTG_DUEL_FC_ADD_RESUME_VERIFY=1 | every `[ctr-resume] verify` and `[cf-resume] verify` line `same=1` |
| bud-b2 cross-deck | b2_cyc_mf_st_r1.json | MTG_P16_TRACE=1 | already run by the parent on int13k-a (record section 1.3b): the overrun is Cyclone-specific |

## Open USER questions carried by the three records (defaults taken; nothing waits)

See each record's questions section. s12fix-cyc "Questions for the USER": Q1 (#21) whether the surplus-Cyclone Remand
prune applies in the small set (OFF); Q2 (#24) whether Cyclone conserves cyclers when no Cyclone can follow; #25
RETURN_COUNTER_TOP (report only). s12fix-cf section 8: Q1 turn MTG_DUEL_CTR_RESUME on (left OFF), Q2 adopt MTG_DUEL_CF_ALLOW
and at which multiplier (OFF), Q3 Cyclone forecast decisions use ~3x their budget. s12fix-budget section 6: Q1 a
forecast-only FIT ceiling, Q2 full MTG_DUEL_CTR_RESUME identity, Q3 turn MTG_FIT_CAL_REUSE on (OFF, decide after bud-A).
