# Curses landing -- handoff (claude curses-land subagent -> Codex, 2026-12-28 ~20:00 UTC)

## Codex takeover — 2026-12-28

Owner: Codex `/root/curses_resume`, goal: finish §3b verification, provisional complete discard buckets/bottoming and ledger toward landing-ready, then commit/push only `wip/curses-land-20261228`. Parent `/root` owns Planeswalkers and shared landing. Current stage: reconcile stopped chain4, final binary/test state and Stage 5 gates before bottoming implementation. Legacy chain4 PIDs 1179139 / 1191388 are absent; do not restart its 12-thread p4 batch (already completed) or six-thread bs2 blindly. Parent authorizes `scripts/box_lane.sh --slots 2 --cap-gb 2`, engine threads <=2 and common `build/claude-side.lock` serialization with Coin. PW Stage 4 python738193 / engine738218 is alive and untouched; parent owns it. Preserve PRIMARY's untracked list and user-owned files.

Continuity: active-turn yielded timer cell **4**, armed at takeover, issues separate 30-minute ownership and two-hour overnight notices; verified running. Parent is arranging shared standby `/root/continuity_backup` (acknowledgment pending). No verified continuation here survives closure of the host conversation; keep the turn active. New long jobs require PID/marker waiter and exact commands/paths recorded below. Next: finish workflow reads, inspect build6 and partial backstop evidence, snapshot final binary, launch focused verification on approved lane. Other agents own all other worktrees and PRIMARY files.

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/curses-land-20261228`, branch `wip/curses-land-20261228`
(pushed to origin; NOT on the shared branch). Build dir symlink -> `/workspaces/MagicDeckTester/build/wt/curses-land-20261228`.
Scratch: `/workspaces/MagicDeckTester/build/scratch/claude-curses/land/` (below: `$S`). Ledger: `docs/design/analysis-Curses.md`
(NOT yet updated for this landing -- see "Remaining" item 6).

## Done (commits, all on top of origin phase-1-2-deck-analyzer c33d6c797)

| commit | what |
|---|---|
| f4b5cd1b6 | Curses onboarding: squash of wip/curses-20261224-claude 6a32856e3..70fb70020, 3-way applied onto c33d6c797 (the Cantrips commits 9a940d183 / b75ece87a already on origin were reverted out of the patch first). Union resolutions in CMakeLists, audit_viewer_decisions.py, DecisionProviders.h/.cpp, GameState.h, main.cpp, test_pirates_provider.cpp, HeuristicArm.h, Dominance.h, SpellEffects.h, TurnSolver.cpp; AIEngine.cpp took origin (the executor twin of InsertSequencedTransmutes is obsolete under origin's one-applier 1d53c873c); Combat.cpp applies Bloodletting's dmgscale before the Gisela block at both damage loops; GoldFishRunner lock-param OR list combined. |
| 85cd7071a | Restores WildPairProvider's closing brace lost in the union merge. ALSO (accidentally) carries the `test/regression_cases.sh` Curses suite rows -- reword/split before landing if wanted. |
| 0e26e5ead | sizeof(GameState) kept at origin's 2056 (int32 upkeep pin + two Curse deck bools moved into padding holes; verified with gdb ptype /o). |
| ad693b036 | `MTG_CURSES_HOLD_ZERO_POWER` (CursesProvider::ShouldAttackWith; sound dominance, DEFAULT ON): a 0-power attacker with no attack value (Birds) stays home. Fixes the 5d sweep flag on seed 8450003 (Birds auto-attacked, its mana lost for main 2). Unit test added. |
| 1e2d98227 | `MTG_CURSES_TRANSMUTE_BLOOD_WITH_MIS` amendment arm of the USER's transmute target prune, DEFAULT OFF (USER-owned). Unit test in test_curses_landwipe.cpp. |
| c8df4fc03 | Stage 4 baseline profile `decks/Curses/Curses.profile.json` (analyze_deck --no-rebuild --analyzer-seed 20261228 on the 1e2d98227 build, run on 8 side cores: 12 analyzer threads outgrew the 4 GB cap twice). Cost diagnostic NO_COST_INTERACTIONS; discard analysis STATUS_QUO_OK; provider policy PASS. Output `$S/stage4.{json,err,done}`. |
| fc4dedfbd | Viewer drop label: an Aura cast refused by AuraSpellCastLegal now reports the drop (PlayReportDrop + g_enum_drop_names), so the full-order menu labels "Jokulhaups, Utopia Sprawl -> <land>" with `drops`. Labels only, nothing autonomous reads them (same shape as the cast-cap block). Repro verified on the build: plans 0/4/8 now carry `drops: ["Utopia Sprawl"]`, the legal order and Jokulhaups-alone unlabelled (`$S/flag16b.txt`). Byte-identity of autonomous play and the test reruns are still owed (item 1). |

Deck copy: `decks/Curses/Curses.cod` content-identical to PRIMARY's (PRIMARY has CRLF; .gitattributes eol=lf; `cmp` on the
working copy IDENTICAL). PRIMARY's untracked `decks/Curses/` was left untouched.

Suite rows in `test/regression_cases.sh` (85cd7071a): DECK_FILE/DECK_PROF `[curses]`; SMOKE `curses 0 1001 1000 0`,
`curses 3 1001 10 10`, `curses 5 1001 40 20`, `curses2hg 5 1001 20 20`; REGRESSION `curses 0 2002 1000 0`, `3 2002 15 10`,
`5 2002 60 20`, `5 3003 60 20`, `curses2hg 5 2002 30 20`; OVERNIGHT ENTRY d0 4004/6006/8008/10010 x2000, `3 4004 25 10`,
`5 4004/5005/6006/7007 300 20`. **Backstop rows NOT yet added** (screen running, item 2).

## Measurements

Tests on bin-1e2d98227 (snapshot `$S/bin-1e2d98227/`): mtg-curses-test 56/56; mtg-curses-landwipe-test 62/62; scenarios
870 passed / 0 failed (`$S/scen2.txt`); FULL mtg-test 5783/5783 passed (`$S/mtgtest2.txt`). (The drop-label commit is not
yet covered by these; see item 1.)

Cost gate (`$S/cost/gate.txt`; pre-hold binary 0e26e5ead, OLD 12-26 profile; one pooled interleaved batch): **PASS**.
GATED ms/game real: curses d5 b20 4,074.5 / hinata d5 b30 24,679.1 = **0.165x**; units 40,122 / 135,954 = 0.295x.
Secondary d3 b10: units 0.166x, ms 0.077x. Curses bottoming = 14,789 of 18,864 ms/g total (~78%). Re-measure on the new
profile is optional (the margin is ~4x).

ab2hg A/B (`$S/ab2hg/`, pre-hold binary 0e26e5ead, OLD profile, 1000 jobs one batch, d5 b20 max_turns 8;
1v1 seeds 7860001+gi, 2HG 7850001+gi, game_index gi):

| arm | avg | se | wins/200 | ms/g |
|---|---|---|---|---|
| c1v1_p1 (shipped: transmute prune ON) | 6.045 | 0.068 | 195 | 13,232 |
| c1v1_p0 (prune OFF) | 6.040 | 0.068 | 195 | 17,322 |
| c2hg_k5p1 (shipped: 2HG wipe clock N=5) | 6.525 | 0.073 | 192 | 21,921 |
| c2hg_k4p1 | 6.545 | 0.072 | 192 | 22,093 |
| c2hg_k5p0 | 6.495 | 0.073 | 192 | 25,778 |

Paired: p0-p1 1v1 -0.005 (se 0.005), sum -1, 185 digest-equal, faster gi99 8->7. k4-k5 2HG +0.020 (se 0.014), sum +4;
slower gi72 5->6, gi73 5->6, gi133 6->8, gi155 6->7; faster gi60 (supports the USER's N=5). k5p0-k5p1 2HG -0.030
(se 0.016), sum -6, 170 digest-equal; faster with prune off gi13/47/60/92/107/178/182/199, slower gi59/gi98.
Root cause from logs (`$S/glog`): (A) 2HG gi47/107/182 -- with a Misfortunes ours, the prune forces Thirst, but
Misfortunes' upkeep fetches Thirst anyway; Bloodletting then makes Bloodletting + Bolt + doubled Curses kill a turn
earlier. (B) 2HG gi199 / 1v1 gi99 -- transmute for Brainspoil reshuffles the library (a clairvoyant draw-order artifact).
d8 b0 recovery of the prune's slower games NOT run (they are the USER-ruled lossy prune's own losses).

p4 batch (`$S/p4/out.txt`, summary `$S/p4/summary.txt`; bin-1e2d98227 + NEW profile c8df4fc03; 1500 jobs one batch,
d5 b20 max_turns 8, same seeds):

| arm | avg | se | wins | ms/g |
|---|---|---|---|---|
| h1v1_h1 (hold ON, shipped) | 6.050 | 0.068 | 197/200 | 7,180 |
| h1v1_h0 (hold OFF) | 6.050 | 0.068 | 197/200 | 7,318 |
| a1v1_m1 (BLOOD_WITH_MIS ON) | 6.045 | 0.068 | 197/200 | 7,829 |
| h2hg_h1 (hold ON, shipped) | 6.520 | 0.075 | 189/200 | 14,837 |
| h2hg_h0 | 6.520 | 0.075 | 189/200 | 15,378 |
| a2hg_m1 (BLOOD_WITH_MIS ON) | 6.500 | 0.075 | 189/200 | 15,173 |
| md_d0 (seed 9009+gi, default max turns) | 7.650 | 0.109 | 72/100 | - |
| md_d3 b10 | 5.980 | 0.109 | 96/100 | 3,984 |
| md_d5 b20 | 5.960 | 0.108 | 96/100 | 6,809 |

* Hold: h0 vs h1 **200/200 digest-equal in BOTH formats** -- the hold changed no game here. Either the per-job heurarm
  flag does not reach CursesHoldZeroPowerOn in batch, or Birds attacks never mattered in these seeds. CHECK (item 3).
* Amendment BLOOD_WITH_MIS vs shipped: 1v1 -0.005 (se 0.005), sum -1, 0 slower, 1 faster (gi9 7->6), 197 digest-equal;
  2HG -0.020 (se 0.010), sum -4, **0 slower**, 4 faster (gi98 6->5, gi109 7->6, gi115 8->7, gi119 6->5), 191 digest-equal.
* 5b multi-depth: d3 vs d5 +0.020 (2 slower: gi4 6->7, gi35 6->7); d0 is greedy (+1.69). Sane: deeper never worse.

Stage 5d claude-play sweep: 16 games, Sonnet players (brief `logs/curses/sweep-brief.md`), d5 b20 max-turns 8.
Seeds 8450001-008 on bin-0e26e5ead, 8450009-016 on bin-1e2d98227.

| seed | AI | Claude | note |
|---|---|---|---|
| 8450001 | 5 | 5 | |
| 8450002 | 5 | 5 | |
| 8450003 | 5 | 5 | FLAG: 0-power Birds auto-attacked (mana lost for main 2) -> fixed ad693b036 |
| 8450004 | 7 | 7 | |
| 8450005 | 6 | 6 | minor: transmute tapped a Mountain needlessly, {G} floated (no effect) |
| 8450006 | 6 | 6 | |
| 8450007 | 6 | no win by T8 | opponent at 8 |
| 8450008 | 6 | 6 | |
| 8450009 | 6 | 7 | Claude kept 7 the AI mulliganed; not like-for-like |
| 8450010 | 6 | 6 | |
| 8450011 | 6 | 6 | cosmetic: decision `events` list lacks Thirst's upkeep damage entry (life totals right) |
| 8450012 | 6 | 6 | |
| 8450013 | 7 | 7 | |
| 8450014 | 6 | 6 | |
| 8450015 | 6 | 6 | |
| 8450016 | 7 | 7 | FLAG (verified by repro `$S/flag16.txt`): T7 menu offers "Jokulhaups, Utopia Sprawl -> Stomping Ground" (and Tomb / Forest); the wipe destroys the host and the Sprawl silently stays in hand with NO `drops` label (MTG_DBG_ORDER_PROBE=7 showed drops=[]). Policy (TurnSolver g_order_drop_label note): LABEL, never delete such orderings -> fixed by the drop-label commit. Cosmetic: T6 menu had two identical "Savage Lands after the casts, cast Jokulhaups" entries. |

AI 16/16 wins, avg 6.00; Claude 15/16 wins, avg 6.07. Flags: 2 real, both fixed; 0 unresolved (once item 1 verifies).

## Running jobs (leave running)

* **chain4** (`$S/chain4.sh`, bash PID 1179139, holds `build/claude-side.lock`, owner line in
  `build/claude-side.lock.owner`): p4 done (rc 0, 19:53); now **bs2** = budget-0 backstop screen, `$S/bs2/manifest.json`
  (56 jobs: 28 blocks seeds 30001..30541 step 20, d3 and d5, 3 games each, abandon_units 2,000,000), mtg PID 1191388,
  `--threads 6` on cores 20-31 (12 threads hit the 4 GB cap in the first attempt, `$S/p3/err.fail.txt`), MTG_SLOW_GAME_MS=5000.
  Output `$S/bs2/{out,err}.txt`; status `$S/chain4.status`; **DONE marker `$S/chain4.DONE`**. Releases the side lock at exit.
* A build (`./build.sh release`, mtg + mtg-analyze) under `build/claude-build.lock` may still be compiling TurnSolver.cpp
  for the drop-label commit; log `$S/build6.log`.

## Remaining, in order

1. Drop label: when `$S/build6.log` ends rc 0, snapshot to `$S/bin-<hash>/`, re-run the repro
   `mtg decks/Curses/Curses.cod --profile decks/Curses/Curses.profile.json --claude-play --seed 8450016 --max-turns 8 --choices "1,6,1,-1,-1,7,0,-1,-1,3,-1,-1,9,0,-1,-1,2,0,-1,-1,0,0,-1,-1"`
   and confirm plans 0/4/8 carry `drops: ["Utopia Sprawl"]`. Show byte-identity of autonomous play vs bin-1e2d98227 (a few
   dozen d5 b20 games, compare digests), rebuild + run mtg-curses-test / landwipe / scenarios / references replay if the
   viewer-menu change could touch a saved reference (it is human-menu only). Add a unit test if practical.
2. bs2 screen: when `$S/chain4.DONE` exists, read `$S/bs2/out.txt`: pick one clean block (all 6 games finished, no
   abandonment, modest units) for REGRESSION and one for OVERNIGHT; add backstop rows at the top of REGRESSION_CASES and
   OVERNIGHT_CASES following the wildpair 30301 / 30441 pattern and comments. First partial reading (p3 attempt, before
   the cap kill): d5 b0 games run 50-230 s each, several with large bottom_work; prefer the cheapest clean blocks.
3. Hold A/B came back 400/400 digest-equal: verify `heurarm::Flag(CURSES_HOLD_ZERO_POWER, ...)` reaches the batch's
   per-job `flags` (e.g. replay seed 8450003 with the lever off/on and check whether Birds attacks). If the lever is
   simply inert on these seeds, record it as such (a sound dominance, default ON either way).
4. Stage 5 still owed: 5a (`MTG_FLAG_NONCONV=1` d3 and `MTG_FD_ORACLE=1` d5, ~40 games each, `--threads 1`, lane);
   5c2 `scripts/leaf_tiebreak_check.py decks/Curses/Curses.cod` (default 24,000 games ~10 h on 12 cores; a smaller
   `--blocks/--games` run must be reported as NO SIGN if it is one); 5h
   `scripts/audit_viewer_decisions.py decks/Curses/Curses.cod decks/Curses/Curses.profile.json`; `scripts/verify_deck.py`;
   5e/5g/5i: disclose as UN-RUN unless run. 5i discard: Stage 4 discard analysis said STATUS_QUO_OK, but no discard
   BUCKETS / bucket bottoming are drafted for Curses (USER 12-27 rule: every deck gets AI-drafted cast order + discard
   buckets for USER review; bottoming is ~78% of Curses' per-game cost).
5. Optional: re-run the cost probe on the new profile + hold binary (margin is ~4x, so not blocking).
6. Update the ledger `docs/design/analysis-Curses.md`: stage-status rows (rebase, Stage 4 c8df4fc03, tests, cost gate,
   ab2hg + p4 tables, sweep with `## Claude-play sweep` section: commit, seeds 8450001-016, flags 0 unresolved), the hold,
   the amendment proposal, and the drop label. Push `wip/curses-land-20261228`.
7. Hand back to the coordinator, who does the push_queue landing (smoke/regression GT accept for the new curses keys).

## USER rulings (verbatim)

From the coordinator's brief (2026-12-28): "focus on all of the possible items you can think of to land various decks
and get them running in the viewer" and "Please continue autonomously overnight."

Every Curses deck ruling is quoted VERBATIM in the ledger (`docs/design/analysis-Curses.md`): sections "USER rulings
(verbatim)" (line 42), "Cast order (USER 2026-12-26 ...) -- APPROVED as is" (119), "The Curse clock and the situational
Misfortunes order" (168), "The Curses-working gate on the land wipes (W5)" (309), "Approved deferrals" (492) and "USER
rulings 2026-12-27" (506 to the end), which include the transmute target prune ("If we haven't prune the transmute for
Brainspoil it should almost always go for Curse of Misfortunes, with the exception being when you already have one. When
you do, Curse of Thirst is usually a good follow-up."), the Bloodletting exception ("Maybe if you have a hand that would be
lethal after landing it via bolts?"), the six Misfortunes/Bloodletting lines, and the 2HG wipe clock N=5. They are copied
below verbatim from the ledger for convenience.

## USER rulings (verbatim)

2026-12-25, on the land wipes (binding):
- "As a side note Jokulhaups has actual lock potential, though it doesn't lock an opponent with lands in hand."
- "It is the kind that is probably pure downside, except if you already have curses working on board, especially Curse of Misfortunes."
- "Yes, it isn't always worth it to do this in goldfishing, so it is fine to skip playing it. This will still underestimate the power of Jokulhaups which usually ends the game when Curse of Misfortunes is out, but will at least give it some upside."
- "And yes, Wildfire is a poor man's version of Jokulhaups. Worth considering in the same places if it would fully wipe the opponent's board."

2026-12-26, on Q10 (cast order) and Q11 (deferrals) -- status after each:
- Q10: "10. Please separate this into one item per line. I do think that Jokulhaups should be first, though, with lands second (if possible, otherwise before Jokulhaups) and Utopia Sprawl immediately following those two because it can me mana-neutral if used early." -- **IMPLEMENTED** (see "Cast order" below).
- Q10 follow-up: "Yes, that makes sense, though we should make the order full with one item per line. I don't like unlisted orders because they act different based on hand order. Can you make that a rule for any orders that are drafted?" -- **IMPLEMENTED for Curses** (every nonland card has its own rank; a unit test asserts it for the decklist; CastOrderTotalByName breaks any tie by name). The cross-deck rule ("any orders that are drafted") is for the orchestrator to record in the repo docs.
- Q11 float: "11. We should float mana for our line for sure." -- **IMPLEMENTED**: doomed untapped mana creatures (Birds) now float before Jokulhaups / Wildfire, like the lands already did (below).
- Q11 Misfortunes: "I don't think declining is worth it for Curse of Misfortunes as long as we have a curse to add. (you cannot add duplicates so it is possible to run out, though most of the time they die first)" -- **IMPLEMENTED** as a CursesProvider prune, default ON (below).
- Q11 Bloodletting: "I don't understand the Bloodletting comment" -- explained below; then: "I agree that we should make sure to count bolt as 6 if we can land a Bloodletting." -- **IMPLEMENTED** (below).
- Q11 other deferrals (Pierced Heart planeswalker clause inert; "can't be regenerated" inert; Kodama's Reach always takes two; 2HG teammate sacrifices not modelled) -- **SIGNED OFF (USER 2026-12-26, by not objecting when listed).**
- List: "Unfortunately I think I just realized that the deck is out of date. I'll update you." -- **DONE** (the new list, below).

2026-12-26, the new list (binding):
- "I put an updated Curses.cod in place of the original in the main worktree, with the other renamed. It is pretty similar except a couple of minor land differences and the biggest change is two of the curses being swapped." -- **DONE**: the list is copied in; Cruel Reality and Curse of Fool's Wisdom implemented; cast order re-ranked.
- "Right, the tutor change also seems like it was something I was considering for a modification. Since it isn't in the physical list it will stay out for now." -- **DONE**: Diabolic Tutor is sideboard-only (unreachable); the rank test asserts it is not in the main zone.
- "What I mean is that the physical list has 3 Brainspoil, so our first version of the list will have exactly that. In the future if we screen it this may change in a newer version." -- **DONE**: 3 Brainspoil; a future screen's list is a new version.
- "Realistically Grim Tutor would probably be better in that place anyway." -- **RECORDED** as a future screening candidate (below), NOT in the first version.

2026-12-26, the second round (order, Brainspoil, gate, deferrals) -- status after each:
- Asked "Wildfire is at rank 50 (after land drop / Sprawl / Reach) by weak dominance -- OK or first like Jokulhaups?":
  "1. Let's treat it the same as Jokulhaups I suppose." -- **IMPLEMENTED**: Wildfire rank 2, right after Jokulhaups,
  ahead of the land drop / Sprawl; the land-drop position "right after Wildfire" is offered exactly like "right after
  Jokulhaups" (both are `PutsLandfallWatcher`s; test_curses.cpp asserts the plan exists). Kodama's Reach stays after both
  wipes.
- Asked about the tied placements (curse block order, Bolt < Brainspoil < Deluge): "2. We should brainspoil transmute
  earlier. Honestly casting brainspoil should probably be pruned in goldfishing." -- **IMPLEMENTED**: the transmute is
  item 4 of the order (after Sprawl, before the Curses) and is applied there inside a plan (below); casting Brainspoil is
  pruned (`MTG_CURSES_BRAINSPOIL_CAST_PRUNE`, below). The rest of that question stays open (below).
- Q3 (do Cruel Reality and Fool's Wisdom count as "curses working" for the Jokulhaups / Wildfire gate?): "3. Yes, Cruel
  Reality and Fool's wisdom both hurt the opponent, though, to be fair, Fool's Wisdom and Curse of Thirst are a bit
  lacking on their own and might not really suffice unless the opponent is low." -- **ANSWERED**: the gate stays as it
  is (both count). The possible refinement (Thirst or Fool's Wisdom on its own opens the gate only when the opponent is
  low) is a question to the USER below; NOT implemented.
- Q4 (the four new-card deferrals: Fool's Wisdom on us, forced draws, madness discard preference, Cruel Reality taking
  the oldest creature): "4. Yes, those work." -- **SIGNED OFF**.
- On the remaining tied placements (the Curse block order, Bolt before Toxic Deluge): "Curse order doesn't really
  matter that much because most run in the opponent's upkeep. Yours is fine. Bolt before Toxic Deluge is probably okay
  as the Deluge is only used to work toward a lock and the bolt usually goes face." -- **APPROVED**: the full 15-item
  order in "Cast order" below stands as is.

2026-12-26, the third round (the wipe gate's clock, Misfortunes' fetch order) -- status after each:
- On the gate threshold and the gate itself: "1. Any of those three are okay if testing them looks good, but I would
  lean more toward 5 or 4. That said, the bigger question is actually turns remaining to the kill. It should be
  something like 4 or 5 at most, possibly 4." -- **IMPLEMENTED** as the Curse clock (below), N =
  `MTG_CURSES_WIPE_KILL_TURNS`, default 4; the N = 4 / N = 5 / old-gate measurement is NOT yet run.
- On Misfortunes' fetch order: "2. I actually prefer Thirst if we are playing a thirst this turn from hand. They add up
  super quickly and can be followed up by bloodletting next turn for lethal. Cruel Reality is a good option if not and
  they don't have a bunch of critters to sacrifice. Bloodletting is usually only a better play when it sets up lethal
  with lightning bolt or if there is already damage represented. Your order is reasonable, but you need to take the
  situations I mentioned into account." and the refinement the same day: "2. That works, but I would probably
  prioritize Cruel Reality higher if they have no creatures and we have no Curse of Thirst followup, because they lose 5
  a turn. We can check if what is represented by adding the other curse is more than 5." and then: "No it doesn't need
  to beat 5 if the opponent has creatures to soak up the damage and we aren't going to wipe." -- **IMPLEMENTED** as the
  situational order (below). Then, clarifying that: "I meant that we might need to branch when the opponent has
  creatures and it isn't clear whether we will be clearing things for cruel reality. I suppose we could branch only when
  we have a sweeper. Maybe we could even discard the Cruel Reality line when we don't play a sweeper." --
  **IMPLEMENTED** for the Misfortunes TUTOR only (below): with a creature on the head, Cruel Reality is a searched
  branch only while we hold a castable sweeper (Jokulhaups, Toxic Deluge, or a Wildfire whose 4 damage kills every
  opposing creature), otherwise pruned (`MTG_CURSES_TUTOR_CR_NEEDS_SWEEPER`, default ON per the USER's suggestion; its
  =0 arm is owed in the measurement).
- On whether casting Cruel Reality from hand should follow the same rule: "We'll leave the cast from hand option for now.
  Curses from hand are not useless for either Curse of Thirst damage or clearing the board to simplify a lock." --
  **ANSWERED**: casting Cruel Reality from hand is NOT pruned; the sweeper rule is the Misfortunes tutor's only.


## Approved deferrals

USER 2026-12-26 (by not objecting when listed): Pierced Heart planeswalker clause inert; "can't be regenerated" inert;
Kodama's Reach always takes two; 2HG teammate's own sacrifices not modelled.
USER 2026-12-26 ("4. Yes, those work."): Curse of Fool's Wisdom on us not modelled; forced draws aimed at the opponent not
hooked; the cleanup shed does not prefer Fool's Wisdom for madness; Cruel Reality's passive opponent sacrifices its oldest
creature.

## Open questions for the USER (2026-12-26)

* None open. The second round's two (Misfortunes order; Thirst / Fool's Wisdom alone only when the opponent is low) are
  answered by the third round (the clock subsumes the second). The clock's N (4, 5, or the old gate) becomes a USER
  decision once the paired measurement is in; it is not run yet.

## USER rulings 2026-12-27
* Clock N, VERBATIM: "3. I would probably do 4 turns. 5 turns is possible, but risky. Highly likely it slows us down at 5
  turns." -> N = 4 (already the shipped default, arm k4; k5 measured identical on 200 games).
* Locked-wipe amendment, VERBATIM: "4. What does that mean? Why would we not want to count their upkeeps when that is how
  we damage them?" -> the proposal was badly worded. Curse damage IS counted at every upkeep. The proposal is only about
  the 4-TURN LIMIT: while the wipe leaves the opponent locked, each opposing turn is a FREE turn (MTG_FREE_TURNS: the
  round does not advance), so those upkeeps cost no turns on the win-turn clock. Re-asked the USER whether the limit
  should be lifted (gate opens whenever the attached Curses are lethal at all) when the wipe locks. Not implemented.
* Follow-up, VERBATIM: "4. I don't get what you mean. If it does lock them for a turn or two that isn't enough if we ignore
  the 4 turn limit. Are you checking ahead clairvoyantly to find out whether they will escape the lock before we win or
  something?" -> Answer: yes, effectively. A lock is (no land in play OR no nonland in hand) and no creature; whether it
  HOLDS until a slow Curse clock kills depends on the opponent's hidden hand and future draws. The free-turn accounting
  itself is not clairvoyant (it reads the board after each opposing turn), but a gate that relied on the lock persisting
  would have to peek at hidden cards. gi95 / gi138 were the OLD gate getting lucky on locks it could not have known
  would hold. Amendment DROPPED (agent recommendation; the USER's N = 4 stands unamended). gi95 / gi138 stay as
  explained slower games for the clock-vs-old comparison.
* USER confirmation, VERBATIM: "Yes, and realistically most of the time a 4-turn lock won't even hold, so allowing it to go
  longer is usually not recommended. As we discussed this would only work with heavy clairvoyant knowledge about the
  opponent which I would rather not take advantage of." -> closed: N = 4, no lock exception.
* USER, VERBATIM: "But, to be clear, Curse of Misfortunes or Cruel Reality are perfectly able of killing in 4 turns on
  their own. It's only the other curses that may fall short without any help." -> checked against the clock
  (CursesProjectedKillUpkeep): Cruel Reality alone = upkeep 4 at 20 life (existing unit case); a lone Misfortunes with
  the Curses in our library = upkeep 4 (fetches Cruel Reality, Thirst, then Bloodletting), new unit case 341fa0534. Both
  admitted at N = 4. Caveat raised with the USER: 2HG's shared 30 life -> a single Cruel Reality needs 6 upkeeps and is
  refused there; one on each head kills in 3.
* USER, VERBATIM: "Good point, maybe we should make it 5 turns in 2HG." -> `CursesWipeKillTurns(const GameState&)`: 2HG
  uses MTG_CURSES_WIPE_KILL_TURNS_2HG (DEFAULT 5), 1v1 stays 4; the old-gate selector 0 still applies to both. Unit
  cases added (one Cruel Reality vs 30 -> upkeep 6, refused; vs 25 -> upkeep 5, admitted in 2HG). Moves Curses 2HG play:
  its 2HG rows need re-measuring/accepting with the rest of the Curses batch.
* USER, VERBATIM: "Though I guess this still won't be enough for Cruel Reality it should for Curse of Misfortunes which is
  the standard go to." (lone Misfortunes vs 30 = upkeep 5, unit-tested) and "Unfortunately the lock is easier to break
  out of in 2HG so this isn't super amazing, but it may still beat skipping the wipe if we can save a turn or two." ->
  2HG N is a per-job integer lever (CURSES_WIPE_KILL_TURNS_2HG, default 5) and a paired 2HG A/B N=4 vs N=5 is queued.
* USER, VERBATIM: "And, as always, the lock underrates the power of wipes like Jokulhaups which are quite difficult to
  crawl back from in reality." -> reading rule for the 2HG N=4 vs N=5 A/B: the goldfish model underprices the wipe, so a
  wash (net 0, or within noise) favours N = 5; only a clear measured loss argues for 4, and that goes to the USER.
* USER, VERBATIM: "(and even those that might try to finish off the curse player need to deal with the creature sacrifice
  from Cruel Reality and the the lifegain from Fool Wisdom. It is very rare that the opponent(s) can handle Curse of
  Misfortunes -> Jokulhaups unless they have permanents (Enchantments or Planeswalkers) that were not wiped." -> Curse of
  Misfortunes -> Jokulhaups is the deck's core line; the clock admits it in both formats (1v1 upkeep 4, 2HG upkeep 5,
  unit-tested). Reinforces reading a 2HG A/B wash as N = 5.
* USER, VERBATIM: "If we haven't prune the transmute for Brainspoil it should almost always go for Curse of Misfortunes,
  with the exception being when you already have one. When you do, Curse of Thirst is usually a good follow-up." ->
  (the transmute is NOT pruned; only Brainspoil's CAST is) `CursesProvider::TutorCandidates` orders the transmute's
  exact-MV targets: Misfortunes first unless we control one or hold one, then Thirst. ORDER only (every name still a
  searched variant). Asked the USER whether to also RESTRICT the transmute to that single target (a lossy prune).
* USER, VERBATIM: "I'm not sure we should try every order. It seems better to try a full prune and see what we come up
  with." -> MTG_CURSES_TRANSMUTE_TARGET_PRUNE (heurarm slot, LOSSY, USER-RULED DEFAULT ON): the transmute finds ONLY
  Misfortunes, or Thirst once we have a Misfortunes (full ordered list when neither is in the library). A/B vs
  order-only (=0) owed with the Curses batch; results go to the USER.
* USER, VERBATIM: "It's arguable whether there might be cases where Bloodletting is worthwhile. Maybe if you have a hand
  that would be lethal after landing it via bolts? If using Curse of Thirst to damage in their upkeep we are probably
  better off playing another of those. We can play with it a bit to see if there is a counterexample of this sort." ->
  the prune keeps Bloodletting as a SEARCHED second variant when hand burn x 2 (x any attached Bloodletting) + the doubled
  next-upkeep Curse damage reaches the opposing life (no mana check; the search decides). The A/B's order-only arm
  (prune =0, every target searched) is the counterexample hunt: any game it wins faster gets its transmute target read.
* USER, VERBATIM (2026-12-27, six lines on what Curse of Misfortunes should fetch; the Bloodletting point is about
  Misfortunes only, NOT the Brainspoil transmute):
  1. "Bloodletting is arguably above Fool's Wisdom or Cruel Reality when I think about it. The reason is that you can
     search for a Bloodletting and play Bloodletting in the same turn causing damage x4. So I probably should mention
     that option for the prune as well. If we have a damage source already or want to play Bloodletting this turn for
     some reason getting Bloodletting with Curse of Misfortunes is pretty good." / "(and 5 mana is easier than 6 or 7 as
     long as we have the 2 red)"
  2. "It is still worse than curse of thirst because that sets up the kill next turn with Bloodletting, but still a good
     option."
  3. "The problem with the Bloodletting is that if you search and play it this turn you get no damage. However, it still
     hits for quite a lot on the next turn when Curse of Thirst drops."
  4. "But typically you would prefer to drop Curse of Thirst first and then get bloodletting and play the extra one next
     turn."
  5. "I don't think Bloodletting is a better choice than Curse of Thirst for Brainspoil. I was talking about what you
     search with Curse of Misfortunes. That is the case where, if you knew you were playing Bloodletting this turn, you
     might search for Bloodletting to have 2 for a subsequent turn. (because you cannot do this later)"
  6. "But you would still prefer to hold it if there isn't something crucial to play next turn and there typically
     isn't."
  -> BUILT (`MTG_CURSES_TUTOR_BLOOD_PROMOTE`, heurarm slot, ORDER only, DEFAULT ON; =0 restores the previous order
  exactly, tie order included). In `CursesSituationalTutorOrder`, after rule 1 (Bloodletting sets up lethal) and rule 2
  (the Thirst followup):
  * 2a. Thirst when no damage Curse (Thirst / Pierced Heart) is attached to that head and a Curse of Thirst is legal
    (line 4: Thirst first, then Bloodletting and the extra copy on a later turn).
  * 2b. Otherwise Bloodletting when a damage Curse is attached to that head, or burn is castable this turn (any instant /
    sorcery with a `damage` param that can hit a player, payable now). Holding a Bloodletting does NOT promote it (lines
    3 and 6: the x4 deals nothing on its own, and the hand copy is usually held). The "last chance" line of line 5 (fetch
    one, cast the hand copy this turn) stays findable: the search branches over every fetch in the window and over
    casting or holding the hand copy.
  * Tie order (line 2): Thirst > Bloodletting > Cruel Reality > Fool's Wisdom, then Misfortunes, Pierced Heart, the rest
    (was Cruel Reality > Thirst > Bloodletting > Fool's Wisdom).
  * The clock's projection (`CursesProjectedKillUpkeep`, nothing castable) gets no 2a / 2b; only the tie order reaches it.
  * The Brainspoil transmute is UNCHANGED (line 5): `MTG_CURSES_TRANSMUTE_TARGET_PRUNE` and its lethal Bloodletting
    exception stay exactly as built.
  * RESOLVED (coordinator 2026-12-27, USER to confirm): the first build put Thirst ahead of Cruel Reality on a
    creatureless head with nothing attached. The 2026-12-26 refinement ("I would probably prioritize Cruel Reality higher
    if they have no creatures and we have no Curse of Thirst followup") is the more specific ruling, and the Bloodletting
    thread was about Thirst vs Bloodletting only. So on a head with no creatures (or a castable sweeper) and no Thirst
    followup, Cruel Reality goes ahead of Thirst and 2a applies among the rest. USER CONFIRMED, VERBATIM: "If you have
    a thirst in hand you are likely to play getting it first would be better than dropping Cruel reality." / "Otherwise
    Cruel Reality on a creatureless opponent would be better." / "Because it does more immediately in that case."
    "Likely to play" is built as the existing Thirst-followup test (`thirst_castable`): the Thirst is in hand and payable
    THIS turn from the mana available at the trigger, counting the turn's untapped land drop from hand. With it, rule 2
    already fetches Thirst first; without it, Cruel Reality goes first on a creatureless head (unit-tested both sides).
  The lever moves Curses play: it rides the planned Curses A/B (ON vs OFF) and the batch's GT accept.
  PLAY CHECK (8b565b838, box lane 2 slots / `--threads 2`, d5 b20 max_turns 8, MTG_BOTTOM_ROLLOUTS=0 both arms, 40 paired
  games seed 7820001+gi, game_index gi, lever per job): ON avg win turn 6.175 vs OFF 6.200 (39/40 wins each); 1 faster
  (gi3, 7 -> 6), 0 slower; 32/40 digest-equal (differ: gi 3, 6, 20, 21, 24, 26, 34, 37); units ratio 1.006. Q15 is on
  both arms. Small sample; the planned 1000-job A/B decides.
  PLAY CHECK 2 (Cruel Reality ahead of Thirst on a creatureless head without a castable Thirst + projection-based Q15;
  same manifest, settings and seeds, box lane 2 slots): ON 6.200 vs OFF 6.200 (39/40 wins each); 0 faster, 0 slower;
  39/40 digest-equal (differs: gi26, same T5 win); units ratio 0.993. The OFF arm is byte-identical to play check 1 on
  all 40 games, so the projection-based Q15 (on both arms) moved none of these games. On the ON arm, 7 of the 8 games the first
  build had changed (gi 3, 6, 20, 21, 24, 34, 37) now replay OFF's game exactly: they were creatureless-head fetches without
  a castable Thirst, where Cruel Reality now goes first as in the old order. That includes gi3, the one game the first
  build won faster (T6), now OFF's T7 again (re-checked single-threaded: same digest). One game, within noise; the
  planned 1000-job A/B decides.
  Units: Curses subset 76/76 (4625 assertions); full mtg-test 5589/5589.

## Open USER questions (default in effect until answered)

1. Transmute target prune (`MTG_CURSES_TRANSMUTE_TARGET_PRUNE`, USER-ruled ON): with it OFF, 2HG wins 6 game-turns
   faster per 200 games (8 faster / 2 slower), 1v1 1. Root cause (A) above. PROPOSED AMENDMENT
   `MTG_CURSES_TRANSMUTE_BLOOD_WITH_MIS` (with a Misfortunes already ours, Bloodletting stays a second searched target
   beside Thirst): measured 2HG -4 (4 faster, 0 slower), 1v1 -1 (1 faster, 0 slower) on the new profile. Adopt the
   amendment (default ON)? **Default: the USER's prune exactly, amendment OFF, until the USER rules.**
2. 2HG wipe clock N=5 confirmed better than N=4 (+4 turns for N=4): informational, no action.
3. Disclosure: no discard buckets / bucket bottoming drafted for Curses yet (bottoming ~78% of per-game cost).
