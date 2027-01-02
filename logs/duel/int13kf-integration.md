# int13k-f integration record (wip/ctl-int13kf)

Base: `wip/ctl-int13ke` 9e201dfc89. Scope: cherry-pick, conflict resolution, flag check, union syntax check and link-risk
check. **No build and no games.** Worktree `.claude/worktrees/ctl-int13kf`; scratch `build/scratch/int13kf/` (pick.sh,
resolve_union.py, flags2.py, syntax.py, syntax_run.sh, syntax_list.txt, hdr/, logs/).

## Source ranges (each branch's own commits only)

Every branch was cut from 9e201dfc89 except s12fix-manaland and s12fix-fullresume, whose merge-base is f524afc7ec (an
int13k-e ancestor, 3rd commit below its tip); `git cherry 9e201dfc89 <branch>` lists all of their commits with `+` (none
applied). Ranges `git log <merge-base>..origin/wip/<branch>`, tips at pick time:

| branch | tip picked | commits |
|---|---|---|
| wip/s12fix-manaland | 53d758c562 | 3 |
| wip/s12fix-fullresume | 56cbd2b8ac | 4 |
| wip/idea-mburn | **e970fdd97f** (final tip per the coordinator) | 7 |
| wip/idea-s2-dragonstorm | df78a23051 | 3 |
| wip/idea-s2-mill | **4260f581f0** | 3 |
| wip/idea-quality | a44ff654b9 | 2 |
| wip/idea-worlds | **ae657e6dbd** (moved past the briefed 89ae28326a during the picks; the extra commit is logs only) | 4 |
| wip/idea-reuse | 1a06bf7b1b | 3 |
| wip/idea-fcfid | **557f74d4a6** | 3 |
| wip/idea-winprob | 95b35ea474 | 2 |
| wip/idea-cyclone | **3aaace6f15** (final tip per the coordinator) | 2 |
| wip/idea-timectl | 2420814eeb | 2 |
| wip/idea-nck | **c820931db0** | 4 |
| wip/idea-s2-delver | **4937fb6cc9** | 6 |
| wip/idea-s2-8rack | **a6af90ea68** | 3 |
| wip/idea-s2-wknights | f356975c4c | 2 |
| wip/idea-xdeck | 4b7675653d (late addition, base 9e201dfc89) | 1 |

After the picks `git cherry wip/ctl-int13kf origin/wip/<branch>` shows `+` only for the commits whose patch-id changed
through a conflict resolution or a CMakeLists auto-merge (one per branch: 255d8804c1, 1867668b63 / 3aaace6f15 side, 0eb9221f74,
ec40b7d1a6, b8adcd5314, bccc26a13d, 33d1bc7321, 02253c9aef, 7962f107a7, dd8f697220 (its test hunk was already applied),
4b7675653d): every commit of every branch is in.

## Picks (cherry-picked with `-x`, in this order)

| source | source commit | int13k-f commit | what |
|---|---|---|---|
| s12fix-manaland | 79aa2e39bd | 9573f2f3bd | early land-drop prune counts STANDING MANA (duelland::StandingMana in DuelProviders.cpp), per-deck thresholds in mana (placeholders), MTG_DUEL_EARLY_LAND stays OFF; test_s12fix_manaland.cpp, test_s12fix_vote seq 32 in mana units |
| | 4678c5a90b | 99f25bdc16 | record logs/duel/s12fix-manaland.md |
| | 53d758c562 | 69d77578eb | record: seq 32 replay result |
| s12fix-fullresume | c1598cc9ce | 634f65ef9e | forecast snapshots carry the whole per-game state (TurnSolver::PerGameState, manaoracle / RouteMemos per-game save/restore); MTG_DUEL_FC_FULL_RESUME ON, MTG_DUEL_CTR_RESUME defaults to it; test_s12fix_fullresume.cpp |
| | d342e24efb | f90bf2b60f | record + repro manifest logs/duel/s12fix-fullresume/ |
| | c776525ed4 | 26fe35eae2 | handoff |
| | 56cbd2b8ac | db12e2ff90 | syntax-clean note |
| idea-mburn | 28b072b65c | 54d6b361e1 | doc duel-idea-mburn.md; W1 MTG_DUEL_WINDOW_LANDFALL_HOLD (OFF); test_idea_mburn.cpp; logs/duel/idea-mburn scripts |
| | 9b55034293 | 1fbb86703c | doc script paths |
| | 81af92a7f6 | 5d9a5a95b4 | R1 MTG_PHASE_REENTRY_NOPROG_STOP (ON): execdrop::PhaseReentryRepeats, GameEngine::MainPhase |
| | ace1a196cc | 9ae24d27fe | handoff |
| | 7962f107a7 | ae04d2f30b | A MTG_DUEL_WINDOW_OWN_TURN_FULL (OFF), B MTG_SWL_NOWIN_LAND_KEEP (OFF); NcK.h, TurnSolver.cpp, DuelRunner.cpp, DuelSpeed.h; test fix (W1 test loads cards.json); mk_repros.py |
| | 85ad72adb4 | 223ef87f23 | doc 3d (kb-sbA1 slow Burn turns = Cyclone forecast overrun, not the loop) |
| | e970fdd97f | a4de204cf0 | doc: syntax checks rc=0 |
| idea-s2-dragonstorm | ec40b7d1a6 | b8e498be8d | S1 storm counts every caster (GameState::duel_exch_casts_this_turn, StormCount, StackEntry::storm_count, wire), S2 countered storm copies resolve, DragonstormDuel declarations; test_duel_dragonstorm_stage2.cpp |
| | 8215e49a4d | 22fccb2a2d | doc duel-stage2-dragonstorm.md |
| | df78a23051 | 490c244034 | S1 at the DuelHold / DuelRunner reaction-cast sites |
| idea-s2-mill | b8adcd5314 | ff0c265629 | Mill M-C1..M-C5, M-P1, M-P2 (all ON), DuelMill.h, doc, test_duel_stage2_mill.cpp |
| idea-quality | bccc26a13d | cdd41d54df | MTG_DUEL_FOV_VIAL0_MAJORITY (OFF), doc, test_idea_quality_fov.cpp |
| | a44ff654b9 | 6b496ae57e | doc syntax status |
| idea-worlds | 255d8804c1 | 4a498dd998 | MTG_NCK_ADAPT_PAIRED / MTG_NCK_ADAPT_COST_PCT (OFF / 0), MTG_DUEL_NC_UNSPENT (OFF), Player::nc_unspent (pad byte), wire carry, doc, scripts, test_idea_worlds.cpp |
| | b78962fca2 | 766c1a4d51 | handoff |
| | 89ae28326a | 27ed1833ab | handoff (layout probe) |
| | ae657e6dbd | 0644a983aa | syntax clean, sizeof(Player) unchanged (logs) |
| idea-reuse | 33d1bc7321 | 19fefdc861 | MTG_DUEL_CF_COPY_FOLD (OFF) + _VERIFY, doc, test_idea_reuse.cpp |
| | eea5b42370 | 2ae256e7cc | MTG_DUEL_BLOCK_MEMO_CENSUS (log only, OFF) |
| | 1a06bf7b1b | 85538acb88 | doc section 6 |
| idea-fcfid | 02253c9aef | beb14bb9c1 | MTG_DUEL_FC_FID (print only, OFF), FcFidelity.h, doc, census scripts, test_fcfid.cpp |
| | 3e8270b4c8 | 65ae78e5e5 | doc syntax status |
| idea-winprob | b3c38a8444 | 68612efc7b | doc + scripts/duel_winprob_*.py |
| | 95b35ea474 | 39bb99da6b | manifest a_force_mulligan / b_force_mulligan (unset = byte-identical), test_duel_force_mulligan.cpp |
| idea-cyclone | 1867668b63 | 31e838f1fc | MTG_NCK_CYCLER_CONSERVE (OFF), CyclerConserve.h, HoldHints bit, doc, scripts, test_idea_cyclone.cpp |
| idea-timectl | 882c4a5b16 | e55ef82db7 | scripts/duel_move_cost.py + doc + snapshots |
| | 2420814eeb | 4f2c6d8fa6 | snapshot regenerated |
| idea-nck | 0eb9221f74 | 0bdfc0290e | MTG_NCK_DIG_TWIN_FOLD (+ _VERIFY), MTG_NCK_ROUND_OWN (all OFF); NcK.h, AIEngine.cpp, TurnSolver.cpp (census note); doc; test_idea_nck.cpp |
| | 5bc68ee7a0 | 8be0e30841 | handoff |
| | f3fa12dcd5 | a9c9056650 | syntax passed note |
| idea-s2-delver | 3fd95e8f93 | 1c6785b426 | Gearhulk flash + recast (MTG_DUEL_GEARHULK_FLASH, OFF), Sanctuary order (MTG_DELVER_SANCTUARY_ORDER, OFF), doc, test_delver_stage2.cpp |
| idea-s2-8rack | 4975718868 | 3e5db6f746 | B1-B4 + pick tables (MTG_DUEL_BRIDGE_HAND_COUNT, MTG_DUEL_OWNER_ART_ALT, MTG_DUEL_OWNER_MODEL_GENERIC, MTG_8RACK_PICK_ORDER, MTG_8RACK_LOCK_PIECES, all OFF), doc, test_8rack_stage2.cpp |
| idea-s2-wknights | f2e0cb3672 | dc50da4c23 | WhiteKnights provider (MTG_DUEL_WK_THREAT ON, MTG_DUEL_WK_UA ON), off-turn Swords/UA (MTG_DUEL_OFFTURN_EXILE_REMOVAL OFF), doc, test_duel_wknights.cpp |
| | f356975c4c | 6fade95ac5 | doc |
| (int13k-f fix) | | 4fbb19aef8 | CMakeLists: one test_idea_mburn.cpp entry (see conflict 6) |
| idea-cyclone | 3aaace6f15 | 005592bb31 | MTG_DUEL_CYC_OPT_CENSUS (OFF, log only): CycOptCensus.h (header-only), TurnSolver.cpp hook, test cases, doc, scripts |
| idea-nck | c820931db0 | f252b8b855 | N4 MTG_NCK_EXCL_FOLD (+ _VERIFY, OFF), N3 MTG_NCK_COMPLETE_BOUND_CHECK (OFF, log only); AIEngine.cpp, NcK.h, TurnSolver.cpp, test, doc |
| idea-s2-delver | ef8fcd13ca | a5865ee620 | syntax fix (exile is GameState::exile), doc |
| idea-xdeck | 4b7675653d | 8a0bb50447 | XDECK-1 MTG_DUEL_DECK_AT_DRAW, XDECK-2 MTG_DUEL_TRUE_SEARCH (GameState::lib_searches, ShuffleAfterSearch vs ShuffleNotSearch), XDECK-3 MTG_RESPONSE_MANA_FOLD, XDECK-4 MTG_DUEL_DRAGON_PING_TARGET (all ON); DuelXdeckRules.h, doc duel-idea-xdeck-rules.md, test_duel_xdeck_rules.cpp |
| (int13k-f fix) | | b49370eb1f | Mill M-C2 reads the true search mark (conflict 9) |
| idea-fcfid | 557f74d4a6 | 82cf47d5dd | compile fix: CaptureHook's creature test inline (CreatureNow is file-local to DuelChannel.cpp) |
| idea-s2-mill | cbdabb767f | 6160faacb5 | compile fixes: DuelSplit Brief param `X` (was `x`), test helper Library -> FillLibrary |
| idea-s2-mill | 4260f581f0 | e3e96d8742 | doc syntax status |
| (int13k-f fix) | | f5b17ca12d | test_8rack_stage2.cpp:101 CHECK of a GameState bit-field through a bool cast |
| idea-s2-8rack | dd8f697220 | 63ffebf71f | the same test fix upstream (applied cleanly as a no-op on the test) + doc |
| (int13k-f flags) | | 1696dbb771 | 8 Rack levers default ON per the coordinator: MTG_DUEL_BRIDGE_HAND_COUNT, MTG_DUEL_OWNER_ART_ALT, MTG_DUEL_OWNER_MODEL_GENERIC, MTG_8RACK_LOCK_PIECES (MTG_8RACK_PICK_ORDER stays OFF: discard orders belong to the USER) |
| idea-s2-8rack | a6af90ea68 | 9a120deaee | round 2 (all ON): A2 MTG_DUEL_REAL_HAND_REFRESH (RealHandScope drops turn-start real-hand cards now in a public zone), A3-sync MTG_DUEL_OWNER_SYNC (owner-choice discards use the owner's policy on its real hand), A1 MTG_DUEL_PICK_K (the duel discard pick takes the side's K; tie-break nck::RankSumCost); AIEngine.cpp, NcK.h, OpponentDiscard.h, DuelChannel.h, DuelRunner.cpp, DuelZoneWire.cpp, tests, doc |
| idea-s2-delver | e394c09b77 | 482179af64 | C2 MTG_EXCH_MODAL_COUNTERS (ON): modal counters (Cryptic, Sublime) at the exchange's deeper nodes; DuelRunner WindowSpace marks a cast_def / chain copy item as a Spell and an S1 point's object 0 as Triggered |
| | 5e83d06d4c | 12267a533c | C3 MTG_DUEL_TRIG_COUNTER_ABILITY (ON): S1 trigger points open only when the responder holds a castable Sublime Epiphany (TriggerResponses.inc); GenericWindowY's gate ORs the trigger mask |
| | 1bd3a41822 | 65448548ba | C4 MTG_DUEL_GEARHULK_OBJECTS (OFF): Gearhulk's recast as its own follow-up object |
| | 4937fb6cc9 | 08d95bc3fb | doc C2-C4 |

All records, handoffs and logs subdirectories came in with their commits (logs/duel/s12fix-manaland.md,
logs/duel/s12fix-fullresume.md + s12fix-fullresume/, logs/duel/idea-mburn/, logs/duel/ideas/{mburn,worlds,nck}-handoff.md,
logs/duel/ideas/worlds/, logs/duel/ideas/cyclone/, logs/duel/fcfid/, logs/duel/timectl/). No modify/delete conflict arose,
so no `git add -f` was needed.

## Conflicts and resolutions

1. **mill (b8adcd5314) / src/ai/duel/DuelBase.h.** manaland added the `duelland::StandingMana` declaration and rewrote the
   PREMISE comment from L (lands) to M (standing mana); mill added `TrapPunishFetchOn` + `ArchiveTrapPunish` before the
   same (old) PREMISE comment. Resolved: StandingMana declaration, then mill's Archive Trap block, then manaland's M-version
   PREMISE comment (one copy). Mill's LandDropPunisher hook change auto-merged.
   *Semantic note (not a combine error, inert while MTG_DUEL_EARLY_LAND is OFF):* mill's `MillDuel::EarlyLandThresholds`
   {2, 4} (M-P2, MTG_DUEL_MILL_LAND_THRESHOLDS ON) was written in LANDS; after manaland the thresholds are read in MANA.
   For a mostly-land mana base the two coincide; the Mill owner should restate them in mana.
2. **mill (b8adcd5314) / src/ai/duel/OpponentResponses.cpp.** mburn W1 (`LandfallWindowCastAdmitted`,
   `WindowLandfallHoldOn`) and mill (`EotArchiveTrapOn`, `CycleMillCrossOn`, `OffTurnPushDrownOn`) appended at the same
   anchor. Union, both kept (mburn first).
3. **worlds (255d8804c1) / src/duel/FcDiagMembers.inc.** dragonstorm appended `X(duel_exch_casts_this_turn)` to
   MTG_FCD_GS (+ a comment line); worlds appended `X(nc_unspent)` to MTG_FCD_PL. One-line macros, so the whole block
   conflicted. Resolved: dragonstorm's comment, dragonstorm's MTG_FCD_GS line, worlds' MTG_FCD_PL line (checked token-wise:
   each side differs from the other by exactly its own member). Both members are present.
4. **reuse (33d1bc7321) / src/duel/DuelRunner.cpp.** fullresume's `DuelFullResumeCheckForTest` and reuse's
   `DuelCopyFoldCheckForTest` were both appended after the same test entry; diff interleaved them (shared `add` lambda
   body). Reconstructed both functions whole, fullresume first; each is byte-identical to its source commit's version
   (checked with diff against c1598cc9ce / 33d1bc7321).
5. **CMakeLists.txt unit-test list**, union each time (HEAD lines first): reuse 33d1bc7321 (mburn + reuse), fcfid
   02253c9aef (fullresume + fcfid), cyclone 1867668b63 (mburn, reuse + cyclone), nck 0eb9221f74 (manaland + nck);
   other picks auto-merged.
6. **CMakeLists.txt, mburn 7962f107a7**: that commit only rewrote the comment of its own test_idea_mburn.cpp line, and the
   automatic union kept the old and the new line (a duplicate source). Fixed in 4fbb19aef8: one entry, new comment, old
   position. Final list: 17 new test files (xdeck's test_duel_xdeck_rules.cpp included), each listed once (the only duplicate name in the file is the pre-existing
   test_mana_payment.cpp comment mention).

7. **xdeck (4b7675653d) / src/core/GameState.h** (author note b). dragonstorm's `std::int16_t duel_exch_casts_this_turn`
   and xdeck's `std::array<std::uint8_t, 2> lib_searches` both went into the padding after `std::int16_t duel_fc_src`.
   Kept both, dragonstorm first. Layout: duel_fc_src follows the vector duel_fc_ctr (8-aligned) and precedes the vector
   scripted_exchange_tail, with 6 pad bytes (Dominance.h's note: "2 bytes + 6 of padding on GCC and MSVC"); the two new
   members take 2 (align 2, offset +2) + 2 (align 1, offset +4) of those 6, so sizeof(GameState) stays 2264 on GCC and
   MSVC. The union syntax check compiles the Dominance.h assert (see below).
8. **xdeck / src/duel/FcDiagMembers.inc.** xdeck appended `X(lib_searches)` to MTG_FCD_GS; HEAD had dragonstorm's
   `X(duel_exch_casts_this_turn)` and worlds' `X(nc_unspent)` (MTG_FCD_PL). Union: HEAD's lines plus `X(lib_searches)`.
9. **xdeck / src/duel/DuelRunner.cpp + src/duel/DuelSplit.inc, `pv.searched`** (author note a). mill had
   `pv.searched = !opresp::EotArchiveTrapOn() && Y.st.search_count != Y.search_seen`, xdeck had
   `pv.searched = LibrarySearchMark(Y.st) != Y.search_seen`. Resolved as both: `!opresp::EotArchiveTrapOn() &&
   LibrarySearchMark(Y.st) != Y.search_seen`, `Y.search_seen = LibrarySearchMark(Y.st)` (both routes). Then, as a separate
   commit b49370eb1f, the three other mill M-C2 reads of the shuffle ordinal were switched to `duel::LibrarySearchMark`:
   RespCtx::x_search_base (RunDuel), XInfo::search_count (the split's Half) and MenuCtx::active_searched
   (BuildWindowMenu), so base and current value always come from the same counter. The split route builds that menu on
   an ImportScratch copy of the active side, which had no lib_searches, so the exporter's lib_searches[0] now rides the
   public export (PublicExport::lib_search, JSON `lib_search`, omitted when 0; DuelWire.{h,cpp}, DuelProc.cpp
   ImportScratch). Without that the split and in-process menus would disagree under MTG_DUEL_TRUE_SEARCH. Archive Trap
   (Mill) only; inert for the current 5.

Auto-merged without conflict and inspected: DuelWire.{h,cpp} / DuelProc.cpp (dragonstorm exch_casts + worlds nc_unspent,
separate lines), DuelChannel.{h,cpp}, DuelLandForecast.cpp, AIEngine.cpp, TurnSolver.cpp, GameEngine.cpp, HeuristicArm.h
(worlds' two slots appended at the end of both the enum and the name table; its static_assert ties them).

## Flag defaults (9e201dfc89 vs int13k-f tip)

Whole-tree scan of every `EnvOn/EnvInt/EnvDouble("MTG_...", default)` under src/ at both commits
(`build/scratch/int13kf/flags2.py` over `git archive` extracts): 2850 flags at int13k-e, 2904 at int13k-f. 54 additions,
one changed default, no removals. Cross-checked against every `"MTG_..."` literal added in the diff: the only extra
literals are existing flags (MTG_DUEL_CF_TRACE, MTG_DUEL_PRUNE_STATS) and the existing getenv diagnostic MTG_FOV_FC_MS.
HeuristicArm gains slots NCK_ADAPT_PAIRED and DUEL_NC_UNSPENT (both read as `heurarm::Flag(slot, env)` with env OFF).

**Default ON (all as briefed):**

| flag | read at | from |
|---|---|---|
| MTG_DUEL_FC_FULL_RESUME | DuelLandForecast.cpp FcFullResumeOn | fullresume |
| MTG_DUEL_CTR_RESUME | DuelRunner.cpp CtrResumeOn: **default changed** from OFF to `FcFullResumeOn()` (= ON) | fullresume |
| MTG_DUEL_FC_FULL_RESUME_MB | EnvInt 1024 (snapshot byte budget; refusals result-neutral) | fullresume |
| MTG_PHASE_REENTRY_NOPROG_STOP | GameEngine.cpp MainPhase | mburn R1 |
| MTG_DUEL_STORM_ANY_CASTER | DuelExchange.cpp NoteExchangeCast | dragonstorm S1 |
| MTG_STORM_COPIES_SURVIVE_COUNTER | SpellEffects.h | dragonstorm S2 |
| MTG_DUEL_DSTORM_DECLARE | DragonstormDuel.cpp | dragonstorm |
| MTG_DUEL_MILL_GY_TRIGGERS | DuelMill.h | mill M-C1 |
| MTG_DUEL_EOT_ARCHIVE_TRAP | OpponentResponses.cpp (also DuelRunner/DuelSplit `pv.searched`) | mill M-C2 |
| MTG_DUEL_CYCLE_MILL_CROSS | OpponentResponses.cpp | mill M-C3 |
| MTG_DUEL_OFFTURN_PUSH_DROWN | OpponentResponses.cpp | mill M-C4 |
| MTG_DUEL_TRAP_PUNISH_FETCH | DuelBase.h (inside the OFF early-land prune) | mill M-C5 |
| MTG_DUEL_MILL_FETCH_WIDE | MillDuel.cpp | mill M-P1 |
| MTG_DUEL_MILL_LAND_THRESHOLDS | MillDuel.cpp | mill M-P2 |
| MTG_DUEL_WK_THREAT | WhiteKnightsDuel.cpp | wknights |
| MTG_DUEL_WK_UA | WhiteKnightsDuel.cpp | wknights |
| MTG_DUEL_DECK_AT_DRAW | DuelXdeckRules.h DeckAtDrawOn | xdeck |
| MTG_DUEL_TRUE_SEARCH | DuelXdeckRules.h TrueSearchOn | xdeck |
| MTG_RESPONSE_MANA_FOLD | SpellEffects.h ResponseManaFoldOn | xdeck |
| MTG_DUEL_DRAGON_PING_TARGET | SpellEffects.h DragonPingTargetOn | xdeck |
| MTG_DUEL_BRIDGE_HAND_COUNT | DuelZoneWire.cpp BridgeHandCountOn (flipped in 1696dbb771) | 8rack B1 |
| MTG_DUEL_OWNER_ART_ALT | OpponentDiscard.h OwnerArtAltOn (flipped in 1696dbb771) | 8rack B3 |
| MTG_DUEL_OWNER_MODEL_GENERIC | SpellEffects.h ChooseNonCleanupDiscardIndex (flipped in 1696dbb771) | 8rack B4 |
| MTG_8RACK_LOCK_PIECES | EightRackDuel.cpp (flipped in 1696dbb771) | 8rack |
| MTG_DUEL_REAL_HAND_REFRESH | DuelZoneWire.cpp RealHandRefreshOn | 8rack A2 |
| MTG_DUEL_OWNER_SYNC | OpponentDiscard.h | 8rack A3-sync |
| MTG_DUEL_PICK_K | AIEngine.cpp BlindChooseOutcome | 8rack A1 |
| MTG_EXCH_MODAL_COUNTERS | OpponentResponses.cpp ExchModalCountersOn | delver C2 |
| MTG_DUEL_TRIG_COUNTER_ABILITY | TriggerResponses.inc (needs MTG_EXCH_MODAL_COUNTERS too) | delver C3 |

**Default OFF (all as briefed or stated by the branch):** MTG_DUEL_WINDOW_LANDFALL_HOLD, MTG_DUEL_WINDOW_OWN_TURN_FULL,
MTG_SWL_NOWIN_LAND_KEEP (mburn); MTG_DUEL_FOV_VIAL0_MAJORITY (quality); MTG_DUEL_NC_UNSPENT (`EnvOn(..., false)`),
MTG_NCK_ADAPT_PAIRED, MTG_NCK_ADAPT_COST_PCT = 0 (worlds; parameters MTG_NCK_ADAPT_ALPHA_PCT 20,
MTG_DUEL_NC_UNSPENT_EPS_PCT -1); MTG_DUEL_CF_COPY_FOLD, MTG_DUEL_CF_COPY_FOLD_VERIFY, MTG_DUEL_BLOCK_MEMO_CENSUS (reuse);
MTG_DUEL_FC_FID (fcfid); MTG_NCK_CYCLER_CONSERVE (cyclone); MTG_NCK_DIG_TWIN_FOLD, MTG_NCK_DIG_TWIN_FOLD_VERIFY,
MTG_NCK_ROUND_OWN (nck); MTG_DUEL_GEARHULK_FLASH, MTG_DELVER_SANCTUARY_ORDER, MTG_DUEL_GEARHULK_OBJECTS (delver); MTG_8RACK_PICK_ORDER (8rack);
MTG_DUEL_OFFTURN_EXILE_REMOVAL (wknights, OffTurnResponses.inc: `EnvOn("MTG_DUEL_OFFTURN_EXILE_REMOVAL")`, confirmed OFF);
MTG_DUEL_CYC_OPT_CENSUS (cyclone, log only); MTG_NCK_EXCL_FOLD, MTG_NCK_EXCL_FOLD_VERIFY, MTG_NCK_COMPLETE_BOUND_CHECK
(nck, the last log only).
MTG_DUEL_EARLY_LAND unchanged (OFF). No flag outside the briefed ON list defaults ON.

## Struct sizes

Claimed unchanged by the picks, and asserted in the tree: Dominance.h `sizeof(Player) == 256` (worlds' nc_unspent in the
pad byte after pending_death_scry), `sizeof(GameState) == 2264` (dragonstorm's int16 duel_exch_casts_this_turn AND xdeck's
array<uint8_t, 2> lib_searches, together 4 of the 6 pad bytes after duel_fc_src: conflict 7), `sizeof(Permanent) == 344`; DuelWire.cpp `sizeof(StackEntry) == 424` (dragonstorm's int16 storm_count in
the 2 pad bytes after the two bools), `sizeof(Card) == 136`, `sizeof(ManaPool) == 44`. No pick changed an assert value. The
union syntax check compiles DuelWire.cpp and a Dominance.h TU, so a size change would fail it (see below).

## Syntax check

`g++ -std=c++20 -fsyntax-only` through the lane (`scripts/box_lane.sh --slots 1 --cap-gb 8`, TurnSolver.cpp last), using
ctl-int13k's Release compile_commands with the src/ and test/ include paths rewritten to the ctl-int13kf tree
(`build/scratch/int13kf/syntax.py`, `syntax_run.sh`, `syntax_list.txt`; per-file logs `build/scratch/int13kf/logs/syntax/`).
Set: every changed .cpp under src/ and test/ (DuelSplit.inc, FcDiagMembers.inc through DuelRunner.cpp; OffTurnResponses.inc
and TriggerResponses.inc through OpponentResponses.cpp) plus one TU per changed header (`build/scratch/int13kf/hdr/zz_*.cpp`,
38 headers, each `#include`d alone). 78 files.

**Run 1** (the tree at commit 8a0bb50447 + b49370eb1f, i.e. every pick through xdeck): `SYNTAX DONE bad=2` (76 OK,
rc=1 2027-01-02T11:18:25Z). Both errors were single-branch defects, not combination errors:
* DuelRunner.cpp:4341 `CreatureNow` not declared (fcfid; CreatureNow is file-local to DuelChannel.cpp) and
  DuelSplit.inc:1467 `x` not declared (mill; the Brief parameter is `X`). Both fixed upstream while the run went:
  picked 557f74d4a6 (-> 82cf47d5dd) and cbdabb767f (-> 6160faacb5; it also renames the mill test helper Library ->
  FillLibrary, which run 1 then checked clean).
* test_8rack_stage2.cpp:101 `cannot bind bit-field s.GameState::deck_has_attack_statics to bool&` (doctest CHECK binds by
  reference). Fixed in f5b17ca12d (`CHECK(static_cast<bool>(...))`); the 8rack author's identical fix dd8f697220 then
  applied cleanly.

**Run 2** (the files changed after run 1 read them, at the final tip: test_8rack_stage2.cpp, DuelZoneWire.cpp,
EightRackDuel.cpp, the OpponentDiscard.h and SpellEffects.h TUs (8 Rack flag flip), test_delver_stage2.cpp,
OpponentResponses.cpp (delver C2-C4, TriggerResponses.inc), DuelRunner.cpp): **`SYNTAX DONE bad=0`**
(rc=0 2027-01-02T11:22:26Z, logs `build/scratch/int13kf/logs/syntax2/`).

**Run 3** (8 Rack round 2, a6af90ea68 -> 9a120deaee: test_8rack_stage2.cpp, DuelZoneWire.cpp, the NcK.h / OpponentDiscard.h /
DuelChannel.h TUs, DuelRunner.cpp, AIEngine.cpp): **`SYNTAX DONE bad=0`** (rc=0 2027-01-02T11:29:37Z, logs
`build/scratch/int13kf/logs/syntax3/`). New out-of-line functions duel::RealHandRefreshOn / duel::PruneDepartedRealHand
(DuelChannel.h) are defined in DuelZoneWire.cpp inside `namespace duel` only (external linkage); nck::RankSumCost and the
OpponentDiscard.h additions are header inline; the test helpers are anonymous.

Struct-size asserts compiled clean in run 1: the Dominance.h TU (Player 256, GameState 2264 with both
duel_exch_casts_this_turn and lib_searches, Permanent 344) and DuelWire.cpp (StackEntry 424, Card 136, ManaPool 44); no later
commit touches a struct. HeuristicArm.h's enum/name-table static_assert compiled clean too. A syntax check does not catch link
errors; see the link-risk check below.

## Link-risk check

* Test forward declarations (the int13k-b failure shape): only two in the new tests, `duel::DuelFullResumeCheckForTest`
  (test_s12fix_fullresume.cpp:28) and `duel::DuelCopyFoldCheckForTest` (test_idea_reuse.cpp:27). Their definitions
  (DuelRunner.cpp:5514 and :5580 at the tip) sit in `['ns:duel']` (nsat.py), not anonymous, not `static`: external linkage.
  Every other helper the new tests define is inside the test's own anonymous namespace (checked per file), so there is no
  cross-TU duplicate symbol either (names such as Load / Put / Fresh / Real are reused across tests, all anonymous).
* New out-of-line functions declared in changed headers, definition namespace == declaration namespace, none `static`,
  none anonymous: RouteMemosSave/RestorePerGame (global), manaoracle::Save/RestoreRefineMemoPerGame,
  TurnSolver::Save/RestorePerGameState / PerGameStateBytes, delverduel::{SanctuaryTopRank, ControlsUnflippedDelver},
  dstormduel::{DeclareOn, IsComboPieceName}, duelland::StandingMana, eightrack::{PickTable, IsEightRackLockPiece},
  opresp::{WindowLandfallHoldOn, EotArchiveTrapOn, CycleMillCrossOn, OffTurnPushDrownOn, LandfallWindowCastAdmitted},
  wkduel::{ThreatOn, UaOn, RealDuel} (CritterLifegainDuel.cpp's own anonymous RealDuel is a different TU-local function),
  duel::{FovMajorityGateActive, ScopedFovMajorityGate, FovDetsAtLeastPass, FovMajorityAllows,
  FovTargetsHoldZeroCounterVial, DuelFovVial0MajorityOn, FcFullResumeOn, CfCopyFoldOn, CfCopyFoldVerifyOn, CfCopyPool,
  CfRemapTurns, ZoneSendsOwnOf, BridgeHandCountOn}, duel::exch::NoteExchangeCast, nckeep::{UnspentFlag, UnspentFactorFor}.
  holdhint::ForBase is an inline forward declaration defined in the same header; so is SpellEffects.h's
  ShuffleLibraryImpl (xdeck). Late additions (CycOptCensus.h header-only inline; nck's NcK.h additions inline; xdeck's
  DuelXdeckRules.h inline) add no out-of-line declarations, and their tests' helpers are all in anonymous namespaces.
  **No fix needed.**

## Expected play movement (validation guide)

Current set: EE, Stompy, Merfolk, Cyclone, MBurn. Everything new is OFF except the ON list above. Of the ON list:

* **Deck-scoped, inert for the current 5:** MTG_DUEL_DSTORM_DECLARE, MILL_FETCH_WIDE, MILL_LAND_THRESHOLDS (provider of
  Dragonstorm / Mill only); MTG_DUEL_WK_THREAT / _WK_UA (WhiteKnightsDuel only); MTG_STORM_COPIES_SURVIVE_COUNTER (only a
  countered `tutor_to_battlefield` storm spell, i.e. Dragonstorm); MILL_GY_TRIGGERS (a mill of a real library with
  Emrakul / Gyre / Worldspine), CYCLE_MILL_CROSS (Fractured Sanity), OFFTURN_PUSH_DROWN (Fatal Push / Drown in the Loch:
  none of the 5 lists holds them; checked on the .cod files), TRAP_PUNISH_FETCH (inside the OFF early-land prune). manaland: inert while
  MTG_DUEL_EARLY_LAND is OFF (StandingMana is only called from Premise).
* **Claimed identity, gated by a unit test:** MTG_DUEL_FC_FULL_RESUME + MTG_DUEL_CTR_RESUME (now ON together). The claim is
  resumed child == default forecast child in fingerprint, units and digest (additions at rounds 2 and 3), and recording a
  snapshot leaves the parent unchanged. Gate: `mtg-test -tc="s12fix-fullresume*"` on the integration build. If it fails,
  flip FcFullResumeOn to OFF (which also restores CTR_RESUME OFF). Expected: identical decisions and outputs, fewer units
  and less wall. Risk: per-game state added by OTHER picks is not in PerGameState; every such addition here is either in
  GameState (copied with the state: duel_exch_casts_this_turn, nc_unspent) or behind an OFF flag (nck dig census,
  quality gate, reuse fold), so the claim should carry over, but the unit test on the combined binary is the check.
* **Can move play in every current pairing (new; flag to the coordinator):**
  1. **MTG_PHASE_REENTRY_NOPROG_STOP** (R1). Fires only when a blind duel side's breakpoint re-solve follows a pass that
     changed nothing (equal ProgressStamps, no unknown draw, no window / drop / seed re-solve, not human). The staged-card
     path is already fixed at the source in int13k-e (s11fix-vote2 B), and mburn doc 3d says R1 would not fire on the
     int13k-d kb-sbA1 slow turns, so expected mostly inert; where it fires it ends the phase instead of re-rooting a search
     (a later re-search is not guaranteed identical, so that is a play change). Goldfish: BpReSolveRequested is a duel-side
     request, so goldfish tiers should not move; worth one smoke to confirm.
  2. **MTG_DUEL_STORM_ANY_CASTER** (dragonstorm S1). NoteExchangeCast increments GameState::duel_exch_casts_this_turn for
     EVERY exchange option carrying a `spell_def` or `cast_def` (any deck's response or answer spell: Force, Remand, a
     window burn spell; also the DuelHold walk and EndStepPlayout reaction casts), and that field is folded value-gated into the Dominance key, FoldPhysicalCards, BuildSimKeyBase,
     BuildDedupKey and BuildBreakpointKey. Only Dragonstorm reads the count, but the KEYS of post-response states change
     value (and split states that differ only in the count). Under a budget that can move play through TT replacement /
     ordering, so byte identity for pairings with instant-speed exchanges (all five) is not guaranteed.
  3. **MTG_DUEL_EOT_ARCHIVE_TRAP** (mill M-C2). Besides the Archive Trap menu it retires the WP8 next-turn fold:
     `pv.searched` is now always false, so `GameState::opponent_searched_library_this_turn` is never set in a duel from the
     other side's searches (fetch cracks, tutor searches). That flag is folded into the Dominance key and BuildSimKeyBase,
     so after an opponent's fetch the next turn's keys change value (the only card reading it is Archive Trap). Same class
     of possible movement as item 2.
  4. **xdeck ON flags.** MTG_DUEL_TRUE_SEARCH: its author expected the per-turn "opponent searched" bit (folded into the
     keys) to move play; in THIS tree that bit is already never set from the other side's searches, because mill's
     MTG_DUEL_EOT_ARCHIVE_TRAP (ON) makes `pv.searched` false (item 3), so TRUE_SEARCH itself only changes which counter
     the Archive Trap checks read (lib_searches is not folded into any key): expected inert for the current 5 once item 3
     is accounted for; with EOT_ARCHIVE_TRAP=0 it would be a mover (fewer false "searched" bits, e.g. Ponder shuffles).
     MTG_DUEL_DECK_AT_DRAW: only when a mill / exile-top message empties a real library (not a current-set pattern).
     MTG_RESPONSE_MANA_FOLD: only when an opposing destroy hits a Sol Ring / mono-colour Lotus Bloom -- **Stompy plays Sol
     Ring and EE plays Force of Vigor**, so EE-vs-Stompy games where Force of Vigor takes a Sol Ring can move (Stompy now
     floats the Ring's mana before the destroy resolves).
     MTG_DUEL_DRAGON_PING_TARGET: Scourge of Valkas only (deck_has_dragon_ping).
  5. **8 Rack levers (now ON).** Bridge cap (B1) reads only an Ensnaring Bridge; B3 only an "unless an artifact" discard
     (Wrench Mind); B4 only a side whose list reads the opponent's hand while modelling the opponent's discard; lock pieces
     only the 8 Rack provider. None of the five lists holds an opponent-discard card or a Bridge (checked: cards.json
     oracle text of every card in the five .cod lists, regex `target/each player|opponent ... discards`), so expected
     inert for the current set; 8 Rack duels and discard-casting decks move. The round-2 levers (REAL_HAND_REFRESH,
     OWNER_SYNC, PICK_K, all ON) act the same way: PICK_K only inside BlindChooseOutcome while
     `blindsearch::t_nowin_tiebreak` is set, which only the DuelPick chooser (a reveal-and-choose discard resolved on the
     opponent's revealed real hand) sets; OWNER_SYNC only on an owner-choice discard record; REAL_HAND_REFRESH only inside
     a real-hand scope (a side whose list reads the opponent's hand, `duel_send_zones & kZoneHand`). None of the five
     lists casts discard or reads hands: identity expected.
  6. **Delver C2/C3 (ON), identity expected for the current 5** (coordinator / author): modal counter options exist only
     for a modal card with a counter mode (Cryptic Command, Sublime Epiphany) and the S1 trigger points open only for a
     held, castable Sublime Epiphany; none of the five lists holds one. The ungated WindowSpace kind marking (a cast_def /
     chain-copy item is a Spell, an S1 object 0 is Triggered) is read only by ExchangeMenu, whose hand-counter spell
     branch still needs `def` (unset there), per the author. Exchange tests that must still pass: test_w3_r45,
     test_s7fix_ce, test_w3_x (plus test_delver_stage2).
  Also in the five lists, for the record: Stompy holds Worldspine Wurm and Cyclone holds Emrakul / Ulamog, the Infinite
  Gyre (MTG_DUEL_MILL_GY_TRIGGERS cards), but the flag acts only when a real library is MILLED, which no current-set card
  does.
* **Recommended validation shape:** run the current-set sanity with defaults, and (if anything moves) one arm with
  `MTG_DUEL_STORM_ANY_CASTER=0 MTG_DUEL_EOT_ARCHIVE_TRAP=0 MTG_DUEL_TRUE_SEARCH=0 MTG_PHASE_REENTRY_NOPROG_STOP=0` to
  attribute it, plus `MTG_RESPONSE_MANA_FOLD=0` for EE vs Stompy (TRUE_SEARCH goes with EOT_ARCHIVE_TRAP: with the trap flag at 0 the true-search counter decides the
  folded bit); with those at 0 the current set should be byte-identical to int13k-e apart from the resume route (which is identity by its test).
  Also `MTG_DUEL_CTR_RESUME=0` as a fourth knob if a difference remains.

Unit tests to run on the integration build (TEST_CASE name prefixes, case counts): `s12fix-manaland:*` (5),
`s12fix-vote*` (5), `s12fix-fullresume:*` (2, the identity gate), `idea-mburn*` (7), `S1*` / `S2 *` / `DS-P*`
(dragonstorm, 6), `S2-MILL*` (7), `idea-quality*` (4), `idea-worlds*` (6), `idea-reuse*` (5), `fcfid:*` (4),
`duel*force*` (test_duel_force_mulligan.cpp, 3), `idea-cyclone:*` (5), `idea-nck*` (5), `Stage2*` (delver, 5),
`8RACK*` (9), `WK*` (4), xdeck (test_duel_xdeck_rules.cpp); then the whole suite.

## Not yet included

Nothing outstanding at the time of writing: every branch in the table is in at the tip shown (late arrivals wip/idea-nck
c820931db0, wip/idea-s2-delver 4937fb6cc9, wip/idea-s2-8rack 4975718868, wip/idea-s2-wknights f356975c4c, wip/idea-xdeck
4b7675653d, and the final idea-mburn e970fdd97f / idea-cyclone 3aaace6f15; fix tips idea-fcfid 557f74d4a6, idea-s2-mill
4260f581f0, idea-s2-8rack a6af90ea68 after dd8f697220). wip/idea-s2-8rack's round 2 (A2, A3-sync, A1: a6af90ea68) is in. Tips re-checked 2027-01-02T11:24Z: every branch's origin tip equals the tip picked.

## Open USER questions carried from the picked records

Not re-stated here (each branch's doc has its own final section); the defaults above are the branch authors' and the
coordinator's. The one new item from the merge itself: the Mill thresholds unit change (conflict 1 note).
