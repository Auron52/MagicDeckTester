# int13k-b integration record (merge + syntax check only; NOT built)

Integrator agent, 2027-01-01. Branch `wip/ctl-int13kb`, worktree
`/workspaces/MagicDeckTester/.claude/worktrees/ctl-int13kb`, started from `wip/ctl-int13k` 93be780691 (= int13k-a:
s11fix-vote + s11fix-burn + s11fix-repro + duel-prunes + duel-speed2 + duel-speed7 + duel-parworlds + duel-cfcost; record
`logs/duel/int13k-a-handoff.md`). Everything was cherry-picked, no merge commits. Scope per the brief: merge + syntax check;
no build, no unit-test run, no games (int13k-a's build held the lane). The parent builds once int13k-a validates.

## Picks (in fold order)

Only the commits each branch adds over its own base (`git log <base>..<tip>`).

| # | source (tip; base) | int13k-b commits | conflicts |
|---|---|---|---|
| 1 | s11fix-lethal 1841e78e68 (base int13j 1488e2f33e) | ecc439e56f 101f896b7c f79511de1f d0145447d7 74c7cf761c | none |
| 2 | s11fix-cyc b9bd6ce9d5 (base s11fix-vote d0adc4ca5b) | 2c6fe4bc13 bbd53fb263 31ff4a71ce | none |
| 3a | s11fix-sb b1e93106d5 (base s11fix-vote d0adc4ca5b), minus 787a5fb771 | 207a22cab9 3db4c3c2ec 3afe25986e 7664c01248 b90e8028c0 a17a225424 066a028e27 60c7290292 7304655648 73261b13e4 af3f6bc6ec | CMakeLists.txt (below) |
| 3b | s11fix-fcast e7d8799c4f (base s11fix-sb b1e93106d5) | edb860840f d9904fe79d 3864f85922 083966a0e3 | none |
| 4 | data: Elderscale Wurm note | dc8c3c2741 | none |

### Skipped duplicate

- **787a5fb771** (s11fix-sb's cherry-pick of s11fix-burn 74eeadcb17). int13k-a already carries it as **eaaea35d85**.
  `git cherry 93be780691 origin/wip/s11fix-sb d0adc4ca5b` marks it `-` (patch-equivalent); not picked.

## Conflicts and resolutions

- **207a22cab9** (s11fix-sb A), `CMakeLists.txt` unit-test list: s11fix-cyc's `test/unit/test_s11fix_cyc.cpp` line
  (HEAD) against s11fix-sb's `test/unit/test_s11fix_sb.cpp` line at the same spot. Kept both (cyc first, then sb). The four
  new unit tests are all registered once: test_s11fix_lethal / _cyc / _sb / _fcast.
- Every other pick auto-merged. The overlapping files were reviewed by hand, since "auto-merged" does not mean
  "compatible":
  - `src/ai/NcK.h` (cyc + sb): cyc adds `CttRevealFoldOn/CttIsPostReveal` (root key), `HonestReduction/HonestTwinOn`,
    `OwnLifeWalkOn/WalkCycleLife`; sb adds `ExpiringSpellTieOn/HoldsExpiringStagedSpell` plus one clause in
    `InstantCastMask` after s11fix-burn's now-mode clause. Disjoint; both behaviours kept.
  - `src/ai/AIEngine.cpp` (cyc on top of int13k-a's speed/cfcost vote changes): the honest-twin block sits after
    s11fix-vote2's land-swap twins and before the deciding-cell re-score; it adds candidates through the same
    `add_cand`/`score(from)` path. The `[nc-k]` summary line gains an `honest=%d` field before `job=` (log format change;
    speed's `duelcost::t_vote_*` lines follow unchanged).
  - `src/duel/DuelChannel.cpp` (lethal's `LaMirrorRelink` + sb's block trace), `src/duel/DuelHold.cpp/.h` (lethal's
    `Walk::MirrorActive` links + fcast's top-level forecast `Walk` constructor and `ForecastEndStep*`),
    `src/duel/DuelRunner.cpp` (fcast, three commits on int13k-a's FovForecast with speed's `WinLeafPlyScope`): disjoint
    hunks.

## Flag defaults (every `EnvOn("MTG_...", true)` under src/ and test/, HEAD vs 93be780691)

Base: 1521 default-ON flags. int13k-b: 1530. Added, exactly the nine the brief names; none removed, none flipped:

| flag | from |
|---|---|
| MTG_NCK_OWN_LIFE_WALK | s11fix-cyc |
| MTG_NCK_CTT_REVEAL_FOLD | s11fix-cyc |
| MTG_NCK_HONEST_TWIN (+ `MTG_NCK_HONEST_TWIN_CAP` int, default 2) | s11fix-cyc |
| MTG_EXPIRING_SPELL_TIE | s11fix-sb |
| MTG_DUEL_RULE_BLOCK_REACH | s11fix-sb |
| MTG_DUEL_FOV_MODEL_PRICE | s11fix-fcast |
| MTG_DUEL_FC_EOT_WINDOW | s11fix-fcast |
| MTG_DUEL_FOV_EOT_WINDOW | s11fix-fcast |
| MTG_DUEL_FOV_LAST_PLY_WIN | s11fix-fcast |

New default-OFF flags: `MTG_DUEL_BLOCK_TRACE` (diagnostic), `MTG_DUEL_EOT_SACBURN_DEFER` (lever, OFF), `MTG_DUEL_FC_EOT_TRACE`
(diagnostic). s11fix-lethal adds no flag: `LaMirrorRelink`, `TeraOwnVictimClass`'s landwalk-enabler class and
`TeraMenuPrune`'s widening are always on (its record: "Model correction, no lever"). Each branch record's flag table
(`logs/duel/s11fix-{cyc,sb,fcast}.md`) agrees with this list. The s11fix-burn flags s11fix-sb's record lists
(SPARE_INSTANT_NOWMODE ON, WINDOW_SACDRAW_SURPLUS OFF, SPARE_MDFC_LAND_TIE ON, EXPIRING_LAND_TIE ON) are already in the
base via eaaea35d85. No HeuristicArm.h change in this fold.

## Elderscale Wurm note (dc8c3c2741)

The `cards.json` note said the ongoing damage floor is "NOT modelled in a search's own projection of our life". Since
6cc8d1cc4d (s8fix-floor, `core/LifeFloor.h`, `MTG_DUEL_LIFE_FLOOR_PROJ` default ON) one helper applies it to the real
state (DuelChannel ReplayLife, always) and to every projection (the engine's combat and burn damage to a player in any
search, the lookahead's forecast burn and combat, the race leaf, the hold-back clock projection; the opponent's search
sees the Wurm as its `(opp)` projection). The note now says so, plus the rule's limits (damage only, only at 7 or more,
full damage still dealt). Note text only; no parameter changed. s11fix-lethal's record asked for this correction.

## Syntax check

SYNTAX_PLACEHOLDER

## Validation the build should run (collected from the branch records)

Common setup (as int13k-a): binary from `env -C <worktree> env MTG_PGO=0 ./build.sh`, each repro 1 lane slot,
`--threads 1`, cards `build/scratch/duel/set11/cards.json`, the set11 manifest job with `duel.stop_after_round`
(pattern: `build/scratch/s11fix-cyc/m1.json` + `run1.sh`). Every fix here moves forecasts, so a game may diverge before
its target round; then read the same window type where it occurs.

Unit tests (new or changed): test_s11fix_lethal.cpp, test_s11fix_cyc.cpp, test_s11fix_sb.cpp, test_s11fix_fcast.cpp,
test_duel_forecast_threat.cpp (Emrakul case now pins the end-step window off, plus a window-on check),
test_duel_sweep_s1.cpp (should be unaffected).

| src | job | stop round | flags | expected on int13k-b |
|---|---|---|---|---|
| lethal 1 | S11__Merfolk__Stompy__01 | 3 | `MTG_DUEL_LA_TRACE=1 MTG_DUEL_LA_TRACE_K=0` | B's r3: no `opp holds 3 of 3` after an `enter` whose board has Ghalta / Terastodon; those turns `combat atk=3 ... us=-2`; the vote moves off "Natural Order, Terastodon destroys nothing" (Ghalta -> Terastodon offers K=1 on Turntimber #50) |
| lethal 1 (b) | S11__Merfolk__MBurn__00 | 7 | `MTG_DUEL_LA_TRACE=1` | r7 seq 103: Burn no longer reads "win T8" on all 8 worlds against the Seas'd-Mountain islandwalk (not replayed by the branch) |
| cyc 2 | S11__Cyclone__Merfolk__00 | 4 | `MTG_NCK_TRACE=1` | r4 seq-62 re-vote: ONE `Unpredictable Cyclone + Street Wraith` candidate (no `#ctt<n>`), `rounds=` well below 20, r4 A turn `cpu_ms` far below 420 s |
| cyc 1b | S11__Cyclone__Merfolk__00 | 4 | `MTG_NCK_TRACE=1` (control `MTG_NCK_OWN_LIFE_WALK=0`) | on a 1/8 vs 1/8 tie: `landtie=0`; control shows `landtie=1` and picks `{Brainstorm}` |
| cyc 3 | S11__Cyclone__Merfolk__00 | 2 | `MTG_NCK_TRACE=1` | r2 T2 seq 23: `[nc-k]   honest twin of cand <c> {land=Cascade Bluffs + 0:Seething Song + 0:Ponder + 0:Brainsurge} (drops Seething Song,Brainsurge, ...)`, `honest=1`, a `cand <n> {land=Cascade Bluffs + 0:Ponder} wt:` row |
| cyc 3 | S11__Merfolk__Cyclone__00 | 2 | `MTG_NCK_TRACE=1` | r2 B T2 seq 17: the same twin line and row for B |
| cyc 1a (optional, lever OFF) | S11__Cyclone__Merfolk__00 | 4 | job flags `{"MTG_NCK_ADAPT_K": true}` | seq-62 vote escalates past K=8 (`adapt ... k0=8 K=12|16`) |
| sb A | S11__MBurn__Cyclone__01 | 4 | `MTG_NCK_TRACE=1` | A's r4 casts a Lightning Bolt; no `ex=['Lightning Bolt','Lightning Bolt']` at the end of r4 |
| sb A | S11__Cyclone__MBurn__01 | 4 | `MTG_NCK_TRACE=1` | B casts the staged Bolt |
| sb B | S11__MBurn__Cyclone__00 | 4 | `MTG_NCK_TRACE=1` | A's r4 vote has no `win T4 v=100 {Mountain + Searing Blaze ...}` row on all 8 worlds |
| sb 3 | S11__MBurn__Stompy__01 | 4 | `MTG_DUEL_BLOCK_TRACE=1` | r4 `[block-trace]` cand=1 lists the defender's creatures; `Vaultborn Tyrant(tok)` absent |
| fcast 3 (+ sb 2) | S11__MBurn__Stompy__00 | 3 | `MTG_FOV_DUMP=1` (control `MTG_DUEL_FOV_LAST_PLY_WIN=0`) | A's r3 end-step `[duel-resp] ... window end-step: pass` (no "Fireblast (sacrificing two Mountains) -> Elvish Archdruid"); pass leaves killing on y2 read `2/1/...`, Fireblast `1/0/...`; control brings the shot back. NOTE: s11fix-sb's own repro for this seq expected the shot (it predates fcast); on int13k-b the fcast expectation applies, and fcast recommends leaving `MTG_DUEL_EOT_SACBURN_DEFER` OFF (or deleting it) once this passes |
| fcast C | S11__Cyclone__MBurn__01 | 5 | `MTG_FOV_DUMP=1 MTG_DUEL_FC_EOT_TRACE=1` | B's r5 after-blockers window: pass keys carry wins (outcome 16 not 8); `[fc-eot] site=fov ... pick>0` lines; pass, or equal win counts with the Blaze ahead on `won` only |
| fcast 2 | S11__Stompy__MBurn__00 | 3 | `MTG_DUEL_FC_EOT_TRACE=1 MTG_DUEL_FC_TRACE=1` (CPU arm `MTG_DUEL_FC_EOT_WINDOW=0`) | `[fc-eot] site=fc` lines in Burn's forecasts of Stompy for samples holding Worldly Tutor with a Forest open, picking the Tutor |

Cost watch: fcast's `MTG_DUEL_FOV_MODEL_PRICE` measured +10% to +51% window CPU (one 88-leaf Stompy end-step window
97 s -> 147 s, past the 60 s ceiling); cyc's honest twin adds up to 2 candidates per dropping decision; cyc's CTT fold
should cut seq 62's 420 s turn.

## Open USER questions carried by the branch records (defaults taken; nothing blocks)

See each record's "USER questions" section: s11fix-lethal (opponent block rule trading a mana creature; attack hold-back
clock ignoring the crack-back), s11fix-cyc (OWN_LIFE_WALK scope; adopt NCK_ADAPT_K; a Cyclone "go off now" tie order;
cycler conservation without a Cyclone; fetch shuffle of a known junk top; end-step draw spells), s11fix-sb (EOT_SACBURN_DEFER
adoption; RULE_BLOCK_REACH ON), s11fix-fcast (window forecast price; speed tie-break among equal win counts;
EOT_SACBURN_DEFER).
