# int13j: combined duel branch (int13i + the s10fix set + duel-memo + the 12-31 prunes + vote-adaptive + LIFE_TIE ON)

Integrator agent, 2026-12-31. Branch `wip/ctl-int13j` on `wip/ctl-int13i` (240fc0995b). Worktree
`.claude/worktrees/ctl-int13j`. Cherry-picked (no merge commits). Every source branch is based directly on 240fc0995b
except `wip/prunes-cyc` (on `wip/s10fix-cyc2`; only its own two commits were taken).

NOT included (per brief): wip/duel-prunes, wip/duel-speed2 / speed levers, wip/duel-parworlds (later int13k).

## Fold order and commits

| # | source branch (tip) | int13j commits | conflicts |
|---|---|---|---|
| 1 | wip/s10fix-cyc2 (5e96676a06; contains s10fix-cyclone) | 2a49b16e09 4f91e0bac1 16d1c9403a 0b17d1597e | none |
| 2 | wip/s10fix-merfolk (31084c4a45) | 4649c17138 6f47173148 9b6e42a5da | none |
| 3 | wip/s10fix-rules (e13d4aee63) | 4a3cfdd682 0e98f8158e b54dd5dbda d8eb65f7bf b87162e995 e078c985aa 08920dd405 | none |
| 4 | wip/s10fix-forecast (64aae4f826) | a35f7f8dd1 accb644a5f b3e680a619 e648035c24 | none |
| 5 | wip/s10fix-nowin (3593a3f563) | 14223cea30 e39af2b6d1 | HeuristicArm.h (enum + kNames tail) |
| 6 | wip/s10fix-counterhold (6f11fc91bb) | 6c887ac982 | HeuristicArm.h, CMakeLists.txt (test list) |
| 7 | wip/s10fix-exec (1afcb9bdea) | 1e006a0d0a 01412777a5 24e30428ae c0bc68e192 | none |
| 8 | wip/duel-memo (d25e04540e) | 584a7bc87c a460646714 1db74bb7df | none |
| 9 | wip/prunes-cyc (72b23446ca; own 2 commits) | c71aae6dbc 8548b250e1 | 8 files (below) |
| 10 | wip/prunes-deck (ff6802b7c6) | 939cd2949c 6909049407 | HeuristicArm.h, CMakeLists.txt |
| 11 | wip/prunes-ee (9f93fe4139) | 9ccc52f1cc 7f6398f6b0 | HeuristicArm.h, CMakeLists.txt |
| 12 | wip/vote-adaptive (4429fd5305) | 0ed19d1665 6aad31c152 | CMakeLists.txt |
| + | new | c0b15cb545 `MTG_DUEL_LIFE_TIE` default ON (USER 12-31) | - |

## Conflicts and resolutions

- **`src/ai/HeuristicArm.h`** (nowin, counterhold, prunes-cyc, prunes-deck, prunes-ee): every branch appended slots at the
  enum tail and at the `kNames` tail. Kept all, in fold order, identically in both lists (the existing
  `static_assert(sizeof(kNames) == COUNT)` holds; the enum order and the name order were compared line by line).
  vote-adaptive's three slots (NCK_SUPERMAJ, NCK_COMPLETE_GATE, NCK_ADAPT_K) auto-merged right after
  DUEL_FC_ADD_CF_AFFORD, in the same position in both lists. Final tail order: NCK_SUPERMAJ, NCK_COMPLETE_GATE,
  NCK_ADAPT_K, DUEL_EOT_FETCH_RULE, FETCH_HOLD_KNOWN_TOP, DUEL_PONDER_HINT, NCK_NOWIN_SURVIVAL, NCK_FUTURE_DMG_TIE,
  DUEL_LEAF_HELD_COUNTER, DUEL_HOLD_PLAYOUT_THREAT, DUEL_CYC_REMAND_RANK, DUEL_RETURN_COUNTER_TOP, DUEL_CYC_PB_BUCKETS,
  DUEL_DELUGE_PRESSURE, CYCLONE_KEEP_LAST_CYCLONE, DUEL_INSTANT_WINDOWS, DUEL_VIAL_WINDOWS, DUEL_STOMPY_TUTOR_SHORTLIST,
  DUEL_PERM_RANK, DUEL_MBURN_MUSTKILL, DUEL_MBURN_T1_MOUNTAIN, EE_WAVE_WINDOWS, EE_CAST_V2. Every other reader
  (FlagRegistry, BatchRunner, TurnSolver arm fold, GameEngine) loops to `COUNT` or goes through `SlotOf`/`Name`.
- **`CMakeLists.txt`**: test-list lines; kept every added test (test_s10fix_cyc2, test_s10fix_cyclone, test_s10fix_merfolk,
  test_s10fix_nowin, test_s10fix_counterhold, test_s10fix_exec, test_duel_fact_memo, test_prunes_cyc, test_prunes_deck,
  test_prunes_ee, test_vote_adaptive). New sources InstantWindows.cpp, CardRoles.cpp merged cleanly.
- **prunes-cyc vs s10fix-counterhold** (adjacent-text conflicts, both kept):
  - `DecisionProviders.h`: counterhold's `DuelRemandKeep` virtual + prunes-cyc's `DuelPutBackBuckets` / `InstantWindowsLive`.
  - `CycloneDuel.{h,cpp}`: counterhold's `RemandTargetsInList` / `DuelRemandKeep` + prunes-cyc's `DelugePressureOn` /
    `DuelPutBackBuckets` / `InstantWindowsLive`. (The keep-both text dropped the shared closing brace of
    `DuelRemandKeep`; restored by hand.)
  - `DuelResponse.h` (`duelresp::Responder`): counterhold's `PlayoutCounters` + prunes-cyc's `ReturnCounterThreat`
    (closing brace of the first restored by hand). `DuelBase.h`: both overrides.
  - `OpponentResponses.h`: one `struct StackEntry;` forward declaration kept (the duplicate dropped); both declaration
    blocks kept. `OpponentResponses.cpp`: the two hunks interleaved around a shared middle (the ThreatTier read), so
    each function was rebuilt whole: `PlayoutCounterWorthy` (counterhold) then `LethalFixedBurnAt` +
    `ReturnCounterThreatScore` + `EndStepDrawCard` (prunes-cyc), each with its own copy of the shared middle.
  - NOT refactored (note for later): counterhold's `PlayoutCounterWorthy` rule 1 duplicates prunes-cyc's
    `opresp::LethalFixedBurnAt` (both records name it a merge point: fold the two).
- Not wired (note for later, per brief): prunes-deck's `CardRolesOf(def)` / `SetCardRoleTable(...)` (DeckPrunes.h) and
  prunes-ee's `duelroles::Find` (CardRoles.{h,cpp}, `src/cards/data/duel_card_roles.json`) both land unconnected.
- `GameState` sizeof: s10fix-forecast's `static_assert(sizeof(GameState) == 2264)` (Dominance.h) stands; s10fix-rules'
  GameState.h change adds only enum values and a method (no member), so the size is unchanged by it.
- vote-adaptive's record notes overlaps with wip/duel-parworlds: coordinate at int13k.

## Compile fixes

None needed. Every TU and every new test file (test_prunes_cyc/deck/ee, test_vote_adaptive, test_s10fix_*, test_duel_fact_memo)
compiled on the first full build (also pre-checked with `g++ -fsyntax-only`).

## Test fixes (runtime failures of the never-run tests; one commit per branch)

| commit | branch | failure | fix |
|---|---|---|---|
| 1aab44c419 | prunes-cyc | test_prunes_cyc.cpp:141 `ReturnCounterThreatScore(Opalescence) > wave` | **card fact**: Parallax Wave is {2}{W}{W} = MV 4, not 3 (the record says "MV 3" too). The score code is right (MV first, tier breaks ties); the test now checks Opalescence (tie on MV, loses on tier) < Wave and Craterhoof (MV 8) > Wave |
| 209b9ad0c6 | prunes-ee | test_prunes_ee.cpp:122 `CHECK_FALSE(benefits("Craterhoof Behemoth"))` | **data**: duel_card_roles.json gave Craterhoof `benefits_others: [etb_team_pump, static_evasion]`; its haste is its own and the team trample/pump is a one-shot ETB (the record's Q-B2 excludes it). Dropped `static_evasion`. Affects only the DEFAULT-OFF MTG_EE_WAVE_WINDOWS |
| d84df32520 | s10fix-counterhold | test_s10fix_counterhold.cpp:183-185 (window-leaf Remand never cast) | **test setup**: the responder's own state had `active_player_index = 1` (AvailableManaPool then reads no mana) and the active side's Islands used raw numbers instead of projections (`kDuelProjectionBase + n`, so `opresp::Unusable` marked both unusable). Fixed both in the test; no engine change. Caveat: the lever's real-play firing is unverified here (its lever-ON smoke game below has the same digest as the inert levers' games) |

Also seen (pre-existing, not fixed): `Flamekin Bladewhirl` (test_red_elementals.cpp) fails when its file is run alone or lands
first in a unit_par shard (it relies on an earlier test loading cards.json). int13i's binary fails the same way standalone.
It showed up in the first 48-shard run only because the shard boundary moved; the 40-shard run passed.

## Unit suite

`scripts/unit_par.sh` on d84df32520, 10 cores: **6405 / 6405 test cases in 40 shards; PASS** (was 6339-6340 on the fix
branches; +66 from the folded test files).

## Default flags in int13j (grep of `EnvOn(...)` in src at d84df32520)

| flag | default | expected |
|---|---|---|
| MTG_DUEL_ATTACK_HOLD (D-6) | ON | ON |
| MTG_DUEL_DEATH_RANK (D-7) | ON (3 readers) | ON |
| MTG_DUEL_PROGRESS_TIE | ON | ON |
| MTG_CYCLONE_LTP_LAND (+ _NARROW, _SONG) | ON | ON |
| MTG_EE_TUTOR_FADING_WAVE | ON | ON |
| MTG_DUEL_LIFE_TIE | ON (c0b15cb545) | ON |
| MTG_DUEL_MBURN_T1_MOUNTAIN | ON | ON |
| MTG_NCK_NOWIN_SURVIVAL | ON | ON |
| MTG_NCK_FUTURE_DMG_TIE | ON | ON |
| MTG_DUEL_EOT_FETCH_RULE | ON | ON |
| MTG_FETCH_HOLD_KNOWN_TOP | ON | ON |
| MTG_DUEL_HOLD_GY_REPLAY | ON | ON |
| MTG_DUEL_FC_ADD_COUNTED | ON | ON |
| MTG_DUEL_LA_PRECOMBAT_BOARD | ON | ON |
| MTG_DUEL_LA_SWITCH_PREV | ON | ON |
| MTG_NCK_DROPPING_NOT_PLAYED | ON | ON |
| MTG_CTRL_FACT_MEMO | ON | ON |
| MTG_CYCLONE_PB_ELDRAZI_SECOND | OFF | OFF |
| MTG_DUEL_PONDER_HINT | OFF | OFF |
| MTG_DUEL_LEAF_HELD_COUNTER, MTG_DUEL_HOLD_PLAYOUT_THREAT, MTG_DUEL_CYC_REMAND_RANK | OFF | OFF |
| prunes-cyc: MTG_DUEL_RETURN_COUNTER_TOP, MTG_DUEL_CYC_PB_BUCKETS, MTG_DUEL_DELUGE_PRESSURE, MTG_CYCLONE_KEEP_LAST_CYCLONE, MTG_DUEL_INSTANT_WINDOWS | OFF | OFF |
| prunes-deck: MTG_DUEL_VIAL_WINDOWS, MTG_DUEL_STOMPY_TUTOR_SHORTLIST, MTG_DUEL_PERM_RANK, MTG_DUEL_MBURN_MUSTKILL | OFF | OFF |
| prunes-ee: MTG_EE_WAVE_WINDOWS, MTG_EE_CAST_V2 | OFF | OFF |
| vote-adaptive: MTG_NCK_SUPERMAJ, MTG_NCK_COMPLETE_GATE, MTG_NCK_ADAPT_K (+ ADAPT_KMAX 16 / MARGIN 1 / STEP 4) | OFF | OFF |
| diagnostics: MTG_CTRL_FACT_MEMO_VERIFY, MTG_SWL_NOCOMMIT_TRACE | OFF | - |

Every flag added by the folded branches is in the table (diff of `EnvOn` lines vs int13i). prunes-cyc also reads the
existing MTG_DUEL_CYCLE_NEEDS_REPLACER at a new site with its existing default (ON).

## Goldfish-affecting changes now in (no tier run, no GT accepted, per brief)

- s10fix-exec fix C (clean cast loop arms the deferred tutor/put re-solve) and fix D (SolveWithLookahead pass 0 is never
  rolled back by the overrun guard): play changes everywhere, goldfish included.
- s10fix-rules item 4 (`GameEngine::CleanupStep`): an expired staged card (Light Up the Stage) now stays in exile; goldfish
  play moves only where something reads exile. Item 6 is log-only (draw lines in draw order; digest identical by design).
- Everything else folded is duel-only or default OFF. Smoke / regression GT will move through C and D; accept through the
  normal flow after the parent's tier run.

## Repros (pooled: ONE `mtg --batch`, 12 threads, plus a 1-thread side process for the env-only checks)

Binary for the repros: c0b15cb545 (`build/scratch/int13j/mtg-int13j.repro-c0b15cb545`; the later commits change only tests
and the default-OFF roles json). Env: `MTG_NCK_TRACE=1 MTG_CTRL_FACT_MEMO_VERIFY=1`. Jobs are the set10 manifest's jobs
(`build/scratch/duel/set10/manifest.json`) with `stop_after_round`. Output: `build/scratch/int13j/run/{main,side}/`.

| job (stop) | checks | result |
|---|---|---|
| S10__Stompy__MBurn__01 (r2) | T1 Mountain (B = Burn); forecast A/B | B T1 `PLAY_LAND Mountain` (as set10; the rule holds). Board same as set10 through r2; the LA trace was not enabled, so the forecast reading itself was not inspected |
| memo identity: same job, MTG_CTRL_FACT_MEMO=0 (side process) | digest equal | **ON + VERIFY c939a84685282217 == OFF c939a84685282217**; VERIFY over all 26 main games aborted nothing (`[ctrl-fact-memo] hits=2.7e10`) |
| R14__Cyclone__Merfolk__00 (r2) | cyclone item 2 (dropping candidate not played) | `[nc-k] dropping cand 4 not played {Scalding Tarn + Seething Song}` printed; 0 `[exec-drop]` lines in the whole batch; the r2 Tarn is not cracked in main 1 (cracked at end of turn -> Xander's Lounge, the EOT rule). As expected |
| S10__Merfolk__Cyclone__00 (r3) | merfolk item 1 (GY replay) | A's T3 vote: cands=10, pick=1 changed=1; plays Silvergill + Mistbinder (set10: Silvergill + Kumena's Speaker). The vote moved and has >= 2 candidates, but the record's expected Hexcatcher line was NOT the pick |
| S10__Stompy__Merfolk__01 (r2) | merfolk item 2 (FC_ADD_COUNTED: no Elf copy) | B's T2 is unchanged from set10: Island + **Phantasmal Image** (vote cands=13, pick=1 changed=1). The record expected Merfolk NOT to copy an Elf; it still casts the Image. **Mismatch: needs the merfolk owner's look** |
| S10__Merfolk__EE__01 (r4) | nowin item 1 (survival before progress) | EE's r4 main 1 now casts **Opalescence** (set10: Presence + Sterling Grove), exactly the record's expected change |
| S10__MBurn__EE__00 (r8) | nowin item 2 (suspend tie key); cyc2 EOT crack for EE | diverges at A's T4: Burn now suspends Rift Bolt in main 1 (set10: main-2 Swiftspear), the new tie key at work; the r8 decision is not reached on the same board. EE B r7: `end-of-turn crack keys ... rule=crack` -> Forest, matching cyc2's "crack unless Burn's reach >= 4/4/3" |
| S10__MBurn__Cyclone__01 (r7) | cyclone item 1 + cyc2 EOT fetch rule | diverges early; Burn wins at **r6** (set10: r7). B r5 at 5 life: `end-of-turn crack keys fetch=39 rule=crack` -> Mountain (to 4 life), then Searing Blaze + Grim Lavamancer at r6 and Cyclone is dead. No `known-order` suffix printed (no known order at that crack). The record's r6 check is not reachable. **Worth a look: the life rule cracked at 5 vs Burn and Cyclone died the next turn** (whether that 1 life decided it is not established) |
| S10__Stompy__MBurn__00 (r5) | rules item 4 (LUTS stays in exile) | ran clean (digest 6eb5f29d2f838da3); the exile zone was not inspected (unit test test_staged_lockstep pins it, PASS) |

## Lever-ON crash smoke (one short game per lever, both sides armed via job `flags` / `duel.b_flags`; pooled in the same batch)

All 19 finished, no abort / assert / VERIFY mismatch. Template stop round 3 (DELUGE_PRESSURE: r2).

| lever | template | digest |
|---|---|---|
| MTG_DUEL_PONDER_HINT, MTG_DUEL_CYC_REMAND_RANK, MTG_DUEL_INSTANT_WINDOWS, MTG_DUEL_LEAF_HELD_COUNTER, MTG_CYCLONE_PB_ELDRAZI_SECOND (env, side process) | S10__Stompy__Cyclone__01 | b5a28972025c56c1 (all five equal: likely inert by r3) |
| MTG_CYCLONE_KEEP_LAST_CYCLONE | S10__Stompy__Cyclone__01 | ad7b0367c03fbbd2 |
| MTG_DUEL_CYC_PB_BUCKETS | S10__Stompy__Cyclone__01 | d467e12057ffa72e |
| MTG_DUEL_RETURN_COUNTER_TOP, MTG_DUEL_HOLD_PLAYOUT_THREAT | S10__Stompy__Cyclone__01 | 710e56296a0b9829 (both) |
| MTG_DUEL_DELUGE_PRESSURE | S10__Cyclone__MBurn__01 | 31066e38d08f3715 |
| MTG_DUEL_VIAL_WINDOWS, MTG_DUEL_PERM_RANK | S10__Stompy__Merfolk__00 | e5c74e0911f3a9c4 (both) |
| MTG_DUEL_STOMPY_TUTOR_SHORTLIST | S10__Stompy__MBurn__01 | ab4de9b06e857db8 (baseline at r2: c939a84685282217) |
| MTG_DUEL_MBURN_MUSTKILL | S10__MBurn__Stompy__01 | af3c9285d49f8fd8 |
| MTG_EE_WAVE_WINDOWS, MTG_EE_CAST_V2 | S10__EE__MBurn__00 | dd9936ed3f9da944 (both) |
| MTG_NCK_SUPERMAJ, MTG_NCK_COMPLETE_GATE, MTG_NCK_ADAPT_K | S10__Stompy__MBurn__00 | fe72d94a0abaa710 (all three) |

(No lever-off baseline at the same stop round was run for most templates, so equal digests only suggest inertness.)

## Binary

`/workspaces/MagicDeckTester/build/scratch/int13j/mtg-int13j` = d84df32520 (src_tree da885cdcc6, Release, clean src).
Test binary beside it: `mtg-test-int13j`.

## For the parent / USER

1. S10__Stompy__Merfolk__01: Merfolk still casts Phantasmal Image at T2 (s10fix-merfolk item 2 expected no Elf copy).
2. S10__Merfolk__Cyclone__00: the T3 vote moved, but not to the expected Hexcatcher line.
3. S10__MBurn__Cyclone__01: the EOT fetch life rule cracked at 5 life vs Burn; Cyclone died the next turn (r6, set10 r7).
4. Merge points left for later (not refactored, per brief): counterhold's `PlayoutCounterWorthy` rule 1 vs prunes-cyc's
   `LethalFixedBurnAt`; prunes-deck `CardRolesOf`/`SetCardRoleTable` vs prunes-ee `duelroles::Find` (both unwired).
5. Card fact corrected in a test: Parallax Wave is MV 4. prunes-cyc's record (and a comment in counterhold's
   `RemandTargetsInList`) calls it MV 3. The Remand-top scoring is right as coded: Wave and Opalescence tie on MV, and the
   declared tier breaks the tie.
6. Pre-existing test-isolation defect: test_red_elementals' Flamekin case needs an earlier cards.json load.
7. The MTG_DUEL_LEAF_HELD_COUNTER lever-ON smoke game matched the inert levers' digest. Whether it fires in real play is
   for its A/B to show.
