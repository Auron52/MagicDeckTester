# s12fix-utfix: the int13k-d unit failures (validator build/scratch/int13kd/validation-handoff.md)

Branch `wip/s12fix-utfix`, base `origin/wip/ctl-int13ke` (f524afc7ec). The memspike x3 failures are KNOWN and already
fixed (69d88372fa); this branch handles the other seven. Six are test-side; ONE is a real engine defect (item E), and it
is the root cause of repro kb-lethal1. Item F, listed as real, turned out to be a test-setup bug.

No build (inference-first brief). Every changed TU passed `g++ -fsyntax-only` through the lane
(`build/scratch/s12fix-utfix/syntax.sh`, log `syntax.log`). No unit case could be run on the new tests (no relink); the
expected results are stated per item.

## A. test_duel_wp10b.cpp:613 "the windows EE names before the opponent's turn follow its board": TEST UPDATED

- Mechanism: `EnchantedEveningDuel::DuelResponseWindows` (src/ai/duel/EnchantedEveningDuel.cpp:1318) now ORs in
  `EtbTrigger` whenever a live Wave is on board and `MTG_DUEL_EE_WAVE_ETB` is on (s12fix-ee item 1, default ON,
  USER-ruled direction: a plain Wave answers an enters trigger that benefits the other creatures). The "without the
  Opalescence" subcase expected WP10b's four windows only.
- Fix: the subcase expects `EtbTrigger` as well. The case is ABOUT which windows each board names, so it tracks the
  default rather than pinning the flag off (the flag is a cached static and cannot be toggled inside one binary anyway).
- Expected: passes at the default; fails with `MTG_DUEL_EE_WAVE_ETB=0` (the reverse of int13k-d).

## B. test_duel_wp10d.cpp:486-487 "cand11-fix": TEST UPDATED (branches on the flag)

- Mechanism: `DuelOtherSideShowsHexcatcher` (src/ai/ManaPayment.cpp:4991-5000) counts a forecast-added Hexcatcher when
  `DuelFcHexCountsOn()` (s12fix-fc item 9, `MTG_DUEL_FC_HEX_COUNTS`, default ON), which reverses the cand11 exclusion on
  purpose.
- Fix: the forecast-added subcase branches on `DuelFcHexCountsOn()` (declared in the test, as test_s12fix_fc.cpp does).
  ON: shows a Hexcatcher, and the fodder is the tapped Lord (#21). OFF: the cand11 expectations.
- Expected: passes at both flag settings.

## C. s11fix-sb item B (test_s11fix_sb.cpp:119): TEST BUG, FIXED

- Verified: `SbRoot()` sets `s.duel_hex_search = true` (test_s11fix_sb.cpp:65), so the "outside a duel side's search"
  subcase was inside one and read 7.
- Fix: that subcase sets `s.duel_hex_search = false`.
- Expected: 0 there, as the subcase states. The other subcase is unchanged (7 / 7 / 10).

## D. s12fix-cyc item 5 (test_s12fix_cyc.cpp:206): TEST EXPECTATION WRONG, FIXED

- Verified against cards.json: Force of Vigor is {2}{G}{G} (MV 4). Its pitch ("exile a green card from your hand rather
  than pay") needs ANOTHER green card. With 2 Forces and 4 lands, one is paid and the other has nothing to pitch (the paid
  one is on the stack), so 1 is correct. `DefenderHandForceCasts` (src/ai/DuelDefenderModel.cpp:590) computes
  paid = min(2, 4/4) = 1, left = 1, pitched = min(1, (0+1)/2) = 0.
- Fix: expect 1 at 4 lands. Added 8 lands -> 2, and 2 Forces + Calming Verse at 4 lands -> 2 (paid + pitch the Verse).
- Expected: all three pass on the current code.

## E. s11fix-lethal item 1 (test_s11fix_lethal.cpp:117,127,128) + repro kb-lethal1: REAL ENGINE DEFECT, FIXED

**Mechanism.** A LORD'S EVASION GRANT NEVER REACHED THE OTHER SIDE'S STATE.
- Landwalk and type reads are correct. `ctrlblock::UnblockableEv` (src/ai/Blocking.cpp:306-313) reads the CURRENT land
  type (`DefenderHasLandType` -> `LandTypeChangedToIsland`, so the islandized Forest IS an Island, as the test's own
  check confirms). What is missing is the attacker's islandwalk bit.
- `EvasionOfRaw` (Blocking.cpp:367-419) gets a lord's grant through `LordReaches(a, *def(a), p)`, i.e. from the LORD'S
  DEFINITION. In the other side's state the lord is a projection:
  - `duel::SnapshotPerm` (src/duel/DuelChannel.cpp:~760-775) bakes only flying / reach / trample / menace (plus
    first/double strike, deathtouch, lifelink) into a projected creature's keywords. It bakes no landwalk and no other
    `kEv*` bit.
  - The projected lord is either def-less, or (a plain lord, X-3b 2026-12-26) carries its live twin
    `"Lord of Atlantis (opp)"`. The twin is built in CardDatabase.cpp's load (~line 356-372) and holds ONLY
    power/tough_bonus + subtypes_affected + lord_excludes_self. It has no `lord_grants_evasion`.
- So in Stompy's (or any opponent's) state no projected Merfolk ever had islandwalk. This affected the real-board check,
  the lookahead's notional combat, and the race.
  - In the test, `CanBlock(Terastodon, projected Adept)` read true on the own board.
  - In the mirror the whole team was blockable: 3+3+2+2 = 10, less the one blocked Adept = 7, hence `alive=false`,
    life 0 at 7 life.
- It also silently disabled s11fix-lethal item 3. `OpposingLandwalkMask` (src/ai/duel/DuelProviders.cpp:~1453, comment:
  "EvasionOf reads a lord's grant, a projection's included") read no islandwalk on real projections. So
  `TeraLandwalkEnabler` was false in real games, and Terastodon's own-victim order never ranked the islandized land first.
- That is kb-lethal1 exactly. Natural Order -> Ghalta + Terastodon destroyed nothing. The forecast's Merfolk "holds 3 of 3"
  because the rule's blocks (Ghalta 12/12, Terastodon 9/9) could block every unpumped-evasion Merfolk. The real Merfolk
  attacks through the Island.
- History: islandwalk has never crossed. `git log -S Islandwalk -- src/duel/DuelChannel.cpp` is empty. The 12-02 blocking
  evasion commit (3997c6fb25) added the lord read on real defs only.

**Fix** (src/cards/CardDatabase.cpp, the WP9 twin block). A PLAIN lord's twin now also carries `lord_grants_evasion`,
`lord_evasion_types` and `lord_evasion_excludes_self`.
- It is live, so the grant ends when the projected lord leaves (CR 611.3c), the same way its P/T bonus does.
- It covers Lord of Atlantis and Master of the Pearl Trident (islandwalk), Goblin King (mountainwalk), and Rageblood
  Shaman / Sunrise Sovereign (trample; already baked, so the OR is idempotent).
- The set of twins is unchanged: only lords that already had a twin get the keys. No projection's `def_absent` flips.
- Flag `MTG_DUEL_LORD_EVASION_LIVE`, DEFAULT ON (a rules correction of the other side's model; =0 = the int13k-e twin).
  It is read once at card load.

**Remaining gaps, stated, not fixed here:**
- A NON-plain evasion lord has no twin, so its un-baked grant still does not cross. Serpent of Yawning Depths'
  `OnlyBlockedByLordSubtypes` is the only such bit in the pool; Galerider / Cloudshredder Sliver fly, Surrak / Nylea give
  trample and Iroas menace, all of which are baked.
- A baked trample from a twin lord outlives the lord in the receiving state (pre-existing; now also granted live).
- A def-less projected Tide Shaper has no `self_pump_if_opponent_island` (it should be 3/3 against our islandized land;
  the projection reads 2/2). Its own gap, not touched here.

**Test** (test_s11fix_lethal.cpp item 1, updated):
- The own-board block checks: the Terastodon cannot block the Adept or the Tide Shaper (both Merfolk), and CAN block the
  Lord ("other Merfolk").
- Life 7 -> 9. With islandwalk honoured the unblockable attack is Adept 3 + Adept 3 + Shaper 2 = 8, and the Lord stays
  home or is blocked. At 7 life the line dies with or without the fix (10 - 3 = 7 before), so the old expectation
  "alive, life 1" could never hold: the Tide Shaper is a Merfolk too. At 9, the fixed model gives alive at 1; the broken
  one gives 2 (or 9 if everything is held).
- Expected: all of item 1 passes. Item 3 (built on real defs) is unchanged.

**Repro** (combined build): kb-lethal1 = S11__Merfolk__Stompy__01 stop_after_round 3
(`build/scratch/int13kd/rep/kb-lethal1/`). Expected:
- In Stompy's T3 la-trace the boards with Ghalta + Terastodon no longer read `opp holds 3 of 3` / `4 of 4`. The forecast
  Merfolk attacks with its islandwalkers through the islandized Forest #50.
- `[tera]` menus rank #50 first (`TeraOwnVictimClass` 0).
- Stompy either has Terastodon destroy #50 (turning the islandwalk off) or chooses another line. It should not pass with
  "destroy nothing" while the lethal islandwalk stands.
- Control: `MTG_DUEL_LORD_EVASION_LIVE=0` reproduces set 11 and int13k-d.
- Expect wider play movement in every pairing against Merfolk (Lord / Master), for the side holding Islands or
  Island-made lands (Cyclone, and anyone hit by Tide Shaper / Spreading Seas). It is a model correction, so accept the GT
  through the normal flow.

## F. s11fix-sb item 2 (test_s11fix_sb.cpp:194,197,198): TEST-SETUP BUG (not the engine), FIXED

- Mechanism: `SbEotMenu` built X's state WITHOUT our Mountains' projections.
  - `Gone(X, own)` (src/ai/duel/OpponentResponses.cpp:227-237) lists every permanent of ours whose projection is not on
    X's battlefield, so both Mountains read "gone".
  - `SacLandOrder(..., gone, true)` (OpponentResponses.cpp:677-695) skips them, `mtn.size() < 2`, and the two-Mountain
    way is never built (BurnOptions, OpponentResponses.cpp:990).
  - So no Fireblast appeared at any lever setting. Lines 196 passed only vacuously.
- The real channel always projects our lands into X (duel::Project). The neighbouring tests build X through `Ours()`,
  which projects (test_duel_sweep_s2.cpp:75-90, whose flag-6 case gets the same Fireblast menu).
- The game evidence agrees: set 11 S11__MBurn__Stompy__00 seq 39 DID offer and pick the shot.
- Fix: `SbEotMenu` puts the two Mountains' projections (Snapshot, tapped) into X.
- Expected: the lever OFF offers "Fireblast (sacrificing two Mountains) -> S11 Test Druid". ON withholds it at 0 damage /
  0 temp toughness and offers it at damage 1 or temp toughness -1. So lines 194-198 all pass.
- No engine change.
- About the int13k-d repro kb-fc3 ("PASS: end-step pass, options=1"): it ran at the default `MTG_DUEL_FOV_LAST_PLY_WIN`
  (s12fix-fc). I did not establish what `options=1` counts in that line. kb-fc3-ctl (FOV_LAST_PLY_WIN=0, queued in the
  validator's driver) is the game-level check that the menu still holds the shot. Set 11 shows the engine menu building it
  from a projected board.

## G. The unit runner's counting glitch (6482 / 6483, rc=3): REPORT ONLY

- The cause is stdout/stderr interleaving in one file.
  - `scripts/unit_par.sh` runs each shard with `> shard_i.log 2>&1`. doctest's `--duration` lines go to stdout, which is
    block-buffered when redirected. The engine's `[ctrl-inject]` JSON lines go to stderr, unbuffered.
  - A stdout block boundary fell inside the duration line `0.596007 s: ctrl_inject: destroy goes through the dies
    cascade ...`. `0.5` was written at the start of shard_1.log line 677, glued in front of a `[ctrl-inject]` line.
    `96007 s: ctrl_inject: ...` landed at line 704.
  - unit_par's count regex `^[0-9]+\.[0-9]+ s: ` misses both halves. So 6482 were counted, `ran != TOTAL`, and it exited 3.
- The case ran and passed. It is a runner artifact, not a test result.
- Suggested fix (not made; the runner is a gated script and not in my brief): send each shard's stderr to its own file
  (`2> shard_i.err`), or run the binary under `stdbuf -oL`. The count then reads an undisturbed stdout.

## Files
- src/cards/CardDatabase.cpp (item E)
- test/unit/test_duel_wp10b.cpp (A), test_duel_wp10d.cpp (B), test_s11fix_sb.cpp (C, F), test_s12fix_cyc.cpp (D),
  test_s11fix_lethal.cpp (E)
- build/scratch/s12fix-utfix/syntax.sh, syntax.log

## USER questions
None. Item E is a rules/model correction and ships default ON per the brief. Every other item is test-only.
