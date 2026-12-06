# Duel S1 handoff -- FIFTEENTH agent (2026-12-06 ~01:45 UTC). Read this block first, then the fourteenth block below.
# Scratch: /workspaces/MagicDeckTester/build/scratch/duel/s15

## DONE (wip/duel-s1, pushed)
* b126e92a1: the 14th agent's WIP builds (fixes: Library vs vector in Diff, bit-field CHECK in test_duel.cpp).
  PARENT CORRECTION applied: Tasha's Hideous Laughter at the REAL resolution acts on EE's REAL library top. The run is
  recorded against the projection (GameState::duel_until_mv_runs/_threshold/_cards, in the 4-byte hole before
  extra_turn_order, sizeof 1800 unchanged; written only when the library top is a projection card) and crosses as
  MsgKind::ExileUntilMv, which the owner repeats on its real top cards. Searches/forecasts see only the determinised
  copy. Surgical's library search (a card removed from BELOW the top) crosses as ExileName (owner exiles the name from
  its real library + hand). Deck-out: a projected library running out no longer wins by itself (x_won masks
  opponent_decked); the owner's REAL library after Apply decides (y_lost). Identical for fixed-count mills.
  CPU FIELDS (coordinator's check): [duel] a_cpu_ms/b_cpu_ms and [duel-cost] setup_cpu_ms were CUMULATIVE per batch
  worker since the side-thread pool (2026-12-04; DuelRunner finish() read the pooled thread's absolute CPU).
  PooledThread now records the thread CPU at acquire; readings are per-duel deltas. Byte-identical: smoke 60/60 digests
  equal between the pre-fix and fixed binaries. The bucket fields (fresh/live/blk/dev/xc/pitch) were always deltas.
* 2c1c4dc68: audit rows MODELLED with file:line (s15/p_audit.py; Hedron Crab row carries the Tasha split; Surgical row
  notes the name search).

## GATES
units 4481/4481 (s15/ut); goldfish/control identity 12/12 .wins identical vs s13/ident/new (s15/ident/new);
duel smoke rc 0, 0 abandoned, EE 25/60 (s13: 25/60), 29/60 duels changed digest vs s13.

## SAMPLE (320 paired duels, TS fetch=searched, b100 both sides, binary s15/bin/mtg 5020695b137c, 31.8 min on 24 cores)
`python3 s15/cmp.py s15/samp/batch.err exp7/batch.err s14/oldmill/batch.err` -- EE wins old -> new:
burn 6->4, creature_giving 26->27 (5 to EE, 4 away; 341 gifts), cyclone 32->25 (23 extra turns), elementals 8->8,
mill 40->17 (936 cards milled), modernrwburn 0->0, pd 25->23, spirits 21->18, stompy 6->4.
TOTAL 164/320 (51.3%) -> 126/320 (39.4%); 10 flips to EE, 48 away (Mill 23 of them). Attribution is by mechanism
co-occurrence, not separate arms: Mill = E8, Cyclone = E11, CG = E1, the rest mostly E10 returns (retA) + E3.
Per-duel CPU now reads 79.6 s a+b per duel (setup 10.0 s), matching the exp7 wall estimate (~79 core-s).
bud2 "+69% in-duel CPU" recomputed from [duel-cost] deltas (s15/cpu69.py on bud2/pooled.err): b20 13.0 h -> b100
19.8 h per 1,500 duels = +52% (turns 3.9 -> 11.0 h, forecasts 9.1 -> 8.8 h). The doc's 14.5 -> 24.5 h is not
reproducible from these buckets. Its "shared mulligans dominate total cost" rested on setup_cpu_ms, which was
cumulative (420 h per 1,500 duels, impossible): with ~79 core-s per duel the b100 increment (+6.8 h per 1,500) is
~20% of a duel's total, not "a few %". The b100 verdict itself (quality) is unaffected.

## NEXT, in order
1. E2 response window for the NON-ACTIVE side (Counterspell UU "counter target spell"; Drown in the Loch UB modal,
   counter if MV <= controller's graveyard count; Vodalian Hexcatcher: sac a Merfolk, counter noncreature unless pays
   {1}; Remand; Mausoleum Wanderer: sac, counter instant/sorcery with MV <= its power). Sketch: a third hook in
   core/DuelResponseHooks.h, `t_cast_response(GameState&, const StackEntry&)`, called by the executor when a spell
   the active side cast is about to resolve in its REAL turn (same pattern as t_cycle_response, AIEngine.cpp ~:10546);
   RespCtx (DuelRunner.cpp ~:145) gains Y's counters in hand + mana Y can pay as of before X's turn, minus what earlier
   responses this turn spent; ApplyResponses discards the counter / sacrifices the creature in Y's state. Y's choice to
   counter must be SEARCHED (SearchPitch shape: Y's state forward with vs without), not a rule in the engine. X's
   search does not anticipate counters in v1 (it does not know Y's hand). Unit tests + smoke + paired sample as here.
2. Reverent Silence (AL) valued as a wipe (duel-provider.md B). 3. Emrakul annihilator edict (E6) + protection on
   projections. 4. MED rows.
3. Doc: correct the +69% / "mulligans dominate" sentence in docs/design/duel-s1-results.md (~:778) with the numbers above.

## RUNNING: none. BOX.lock released.
## USER rulings received by this agent: none. Parent rulings: Tasha acts on the REAL library at the real resolution,
## determinised only in search/forecasts (applied); b100 both sides, fetch=searched for the sample (applied).
## Open USER questions: none.

# Duel S1 handoff -- FOURTEENTH agent (2026-12-05 ~21:55 UTC, stopped at the coordinator's request, context > 250K).
# Read this block first, then the thirteenth block below. Scratch: /workspaces/MagicDeckTester/build/scratch/duel/s14

## DONE (WIP commit on wip/duel-s1, this block's commit) -- SOURCE ONLY, NOT YET BUILT OR TESTED
Five 1v1 mechanisms from docs/design/duel-deferral-audit.md, all duel-only paths (goldfish byte-identical by construction:
the one engine edit tests `left.m_number >= kDuelProjectionBase`, which no goldfish/control card reaches):
* E1 GIFT: DuelChannel.h MsgKind::Gift + Msg::gift; DuelChannel.cpp Diff (~:352) sends one Gift per controller-1 TOKEN
  made in the active side's state (Hunted Phantasm, War-Riders, Orchard, Skyclave leave token); Apply (~:382) creates it
  under the receiver with a fresh token number through FireEtbWatchers. Nontoken = control change, still `unsupported`.
* E10 LINKED EXILE (Wave / O-Ring): the OWNER holds the link. Diff's Exile carries Msg::link (exiler's source no.);
  Apply -> LinkOwnerExile (~:239) parks the card linked to kProjBase+source. Returns: (a) projection leaves the owner's
  state -> SpellEffects.h ~:17439 FireLeavesBattlefieldTriggers now calls ReturnExiledUntilLeaves for projection numbers;
  (b) source leaves in the exiler's state -> Project keeps OwnLinked projection cards in exile (Given::linked), Diff sends
  Return (+ any later Destroy/Exile/Bounce/Tap), Apply Return (~:406) puts it back; (c) safety net ReturnUnlinked (~:252)
  in Project. Combat window: DuelRunner.cpp ~:199 CombatResponse exiles via FadeExilePermanent linked to the paying
  Wave's projection (RespCtx::waves/wave_ex), ApplyResponses (~:363) spends that Wave's counter and ParkLinked (~:231).
* E3 CROSS-SIDE PUNISHERS: CrossSideCard (~:77: on_cast_trigger_damage / land_tap_damage_each_player /
  each_player_draw_cap_per_turn) -> Snapshot keeps the real name + definition (def_absent false) for those projections,
  so Eidolon, Spellshock, Manabarbs, Spirit of the Labyrinth fire in the OTHER state. ArmCrossSide (~:83, called in
  DuelRunner begin() ~:1203) sets dmg_events_armed / deck_has_draw_cap in a state whose opponent's list holds them.
  NOT modelled: PD's Tamanoa/Purity lifegain on that damage (E9).
* E8 LIBRARY (Mill, Ulamog CH attack): ReadsOpponentLibrary (~:94) per side; driver fills PublicView::library with
  HiddenLibrary (~:108: seeded determinisation of owner's hand+library, hand share removed, projection numbers);
  Project loads it into players[1].library and sets opponent_library_dealt (deck-out gate live); Diff sends Mill /
  ExileTop counts; Apply mills / exiles the owner's REAL top cards. Approximations: Tasha's count comes from the
  determinised library; Surgical's library exiles would count as ExileTop; Archive Trap free cost not carried.
* E11 EXTRA TURNS: DuelRunner.cpp ~:1256 the round's side order is a vector; a side with NextExtraTurnIsOurs() after
  its turn is queued again (round not advanced; TurnSeqCapped guard; no end-of-turn fetch cracks for an extra turn).
* [duel-cost] line gains `ext= gift= ret= mill=` (BatchRunner.cpp; Side/SideCost counters).
* Unit tests appended to test/unit/test_duel.cpp: gift; 4 linked-exile cases; cross-side; library/mill.
* Audit table edits are READY but NOT applied: s14/p_audit.py (run it after tests pass; check the file:line numbers).

## RUNNING (my own jobs; safe to let finish or kill)
* Lane build of mtg + mtg-test: ENDED WITHOUT A RESULT. s14/build_mtg.log ends "ninja: build stopped: interrupted by
  user" (not stopped by me; the script PID 1377507 is gone, no build.DONE). No compile error was logged before the stop.
  Rerun `bash s14/build.sh` (full rebuild: SpellEffects.h changed) -- or a full-core ./build.sh under BOX.lock after exp7.
* OLD-arm Mill duels (frozen pre-s14 binary 1d0cbc749c9f, 40 TS-shaped Mill jobs from exp6b A): DONE rc=0, EE won
  40/40 (s14/oldmill/batch.err) -- the baseline the NEW Mill rows of the s14 sample compare against.

## NEXT, in order
1. When build.DONE: fix any compile error; copy build/Release/mtg to s14/bin/mtg (frozen copy); `bash s14/units.sh`
   (lane, marker s14/ut/DONE) -- duel cases first if anything fails: mtg-test -tc="Duel*".
2. Goldfish/control identity: `bash s14/ident.sh` (new arm only; base = s13/ident/new, which is HEAD:src before s14);
   diff the .wins digests of s14/ident/new vs s13/ident/new: must be identical (12 jobs).
3. Duel smoke (s13/smoke_manifest.json, 60 duels) under BOX.lock once exp7 is DONE (pattern: s13/smoke.sh with s14/bin/mtg).
4. Paired sample: s14/samp/manifest.json (320 duels: TS jobs from exp7 for creature_giving/pd/burn/modernrwburn/cyclone/
   spirits x40, stompy/elementals x20, + 40 Mill) on s14/bin/mtg under BOX.lock after exp7 (ask the parent: it schedules
   big runs). Compare: `python3 s14/cmp.py <new batch.err> exp7/batch.err s14/oldmill/batch.err` (per deck EE old/new,
   flips, ext/gift/ret counts). Expect EE's share to FALL (Mill most of all; CG; PD/Burn/MRW; UC) -- report honestly.
5. Commit per mechanism if desired (the WIP commit holds all five), apply p_audit.py, push wip/duel-s1 (fetch+rebase).

## REMAINING HIGH GAPS (audit order)
1. E2 cast-response window for the non-active side: Counterspell, Drown in the Loch (MIL), Vodalian Hexcatcher (MER,
   then the EE tax exception), Remand, Mausoleum Wanderer; FoV end-step pitch. Biggest build: generalise CycleResponse.
2. Reverent Silence (AL) valued as a wipe: duel provider work (duel-provider.md B).
3. Emrakul: annihilator as an owner-chosen edict (E6), protection from colours on projections.
4. Then MED: Drogskol hexproof grant (needs a param, e.g. lord grants hexproof -- not a name check), E7 target folds.

## USER rulings received by this agent: none (the brief's carried ones are in the blocks below).
## Open USER questions: none new. Default taken: Tasha's exile count approximated from a determinised library.

# Duel S1 handoff -- THIRTEENTH agent (2026-12-05 ~18:00 UTC). Read this block first, then the twelfth block's USER
# rulings and the "## USER rulings, VERBATIM (2026-12-04)" block. Scratch: /workspaces/MagicDeckTester/build/scratch/duel/s13

## DONE (wip/duel-s1, pushed)
* 020ec3faa: end-step refund model DELETED; TIMING model (TurnSolver.cpp DuelLandTimingFold + provider hook
  DecisionProvider::LandTimingRuleLive; DuelShockHeldToMain2; duel fetch hold at every life (FetchResolvesOnPlay /
  FetchCrackOnPlayOffered); DuelRunner.cpp EndOfTurnFetchCracks + SearchFetchCrack (held fetches crack at the end of the
  opponent's turn into a TAPPED land, target searched on copies with a shuffled library); [duel-cost] xc=; lands= x codes);
  the USER's Vexing Devil rule (SpellEffects.h DuelDefenderLetsDevilThrough + DuelHooks t_devil + DuelRunner
  DevilDefenderReasons); unit tests rewritten (test_duel.cpp); exp6b per-deck write-up in results section 11; section 12.
* 4a91dc8d3: cherry-pick of 53655a951 (wip/duel-fov: FoV targets under EE, projections keep shroud), clean.
* 5c286dbc1: results section 12 -- bud verdict (b100), gates, smoke, exp7 launch.
* Gates: units 4472/4472 (s13/ut); goldfish/control identity 12/12 (s13/ident); smoke 60/60 rc 0 (s13/smoke): TS 13/30,
  TT1 6/15, TBS 6/15 = exp6b A on the same pairs. Frozen binary build/frozen/duel/1d0cbc749c9f/mtg (= HEAD:src).
* CI (Windows) for 5c286dbc1: run 47550241342 (watch started by me; check `gh run view 47550241342`).

## RUNNING
* exp7: loop PID 1325450 (build/scratch/duel/exp7_loop.sh, setsid, BOX.lock per iteration, RSS cap 34, --resume, 12
  iterations), log exp7/batch.err.iter<N>, exp7/loop.log, markers exp7/DONE / exp7/STOPPED. 6,750 duels = TS / TT1 / TBS
  at b100 x 15 decks x (100 set-1 + 50 'n' pairs). Started 17:50 UTC, expected ~6-8 h.

## INTERIM exp7 (18:45 UTC, 1,424 / 6,750 duels, 4 decks so far; s13/summary7.py on exp7/batch.err.iter1)
* TS vs OLD model (bud1+bud2 b100, searched shock pay, same hands, set-1 pairs): +3.3 pp (se 1.3; 13 pairs to TS / 3 away;
  n=300). Fetch arms: TT1-TS +0.0 (1/1, n=449), TBS-TS -0.2 (0/1, n=453) -- nearly identical so far.
* End-of-turn cracks ~1 per 6 duels (TS 73 in 453: 59 basic, 14 shock; held-on 52); crack-search CPU 1.9-3.2 s / duel
  vs EE in-turn CPU ~11 s / duel. Rate fell from ~50 to ~12 duels/min as the heavy decks (merfolk, spirits ~1,300 s
  CPU/duel) arrived: expect DONE ~23:00-01:00 UTC.
* The thirteenth agent stopped at ~210K context before exp7 finished (2-min waits for 5+ h would pass 250K); a NEW agent
  (or the parent) does NEXT 1. Nothing else of the thirteenth agent's is running except the CI watch (dies with it).

## exp7 DONE 2026-12-06 00:01 UTC -- summarised into results section 12 by the thirteenth agent itself (NEXT 1 is
## done). Open: critter -7.0 pp (3/10 pairs) vs the old model, not root-caused.

## NEXT (superseded)
1. When exp7/DONE (merge segments if >1 iteration: scripts/duel_merge_segments.py, as exp5): `python3
   build/scratch/duel/s13/summary7.py build/scratch/duel/exp7/batch.err build/scratch/duel/bud1/batch.err
   build/scratch/duel/bud2/batch.err` -> results section 12 (per deck TS/TT1/TBS, TT1-TS, TBS-TS, TS vs old b100 on set
   1, crack counters), anchor comparison WITH the keep-table asymmetry. Commit + push wip/duel-s1.
2. If STOPPED: read loop.log; rerun the loop script (it resumes from .partial).

## OPEN USER QUESTIONS
* Fetch default (searched / top1 / basic): exp7 gives the numbers.
* Devil "spare" / "soon" definitions (results section 12) are agent defaults for review.
* Tax-counterspell exception: OWED -- Vodalian Hexcatcher (Merfolk) and Mausoleum Wanderer (Spirits) counter abilities
  are PARTIAL in cards.json and not modelled in the duel; model Hexcatcher first?
* Carried: develop_alt (exp6b A +1.4 pp, 47/24 pairs) default ON; pitch_res OFF; block prune OFF.

## USER rulings received by this agent (VERBATIM, 2026-12-05)
* "Because, for example, you might draw cards that decide how you want it to enter or your opponent might do something.
  Except for with the fetch, we cannot react on this decision at instant speed."
* "One of the tricky parts is that sometimes you want to play it before because your opponent has a counterspell with a
  mana cost to avoid it. That would be one of the exceptions where you may have it enter untapped even without having a
  use for the mana.."
* "The only issue is that you cannot make clairvoyant decisions like that. Better would be to play the land or crack the
  fetch at the earliest legal time prior to when we need it."
* Devil: "The general rule is if you have a blocker that can kill it or removal you can spare or will go off soon. In
  those cases the Devil should resolve." and "Well, to be fair, a 5-toughness creature that we can spare to block is
  decent against devil. If anything it just buys a little time for us to go off, so it isn't useless."

# Duel S1 handoff -- TWELFTH agent (2026-12-05 ~16:35 UTC, stopping at ~250K at the parent's request). Read this block
# first, then the "## USER rulings, VERBATIM (2026-12-04)" block below. Scratch: /workspaces/MagicDeckTester/build/scratch/duel/s12

## DONE
* wip/duel-s1 = f64d28c0f (fast-forward onto wip/duel-perf, pushed by the parent): EE Sprawl colour fold, lazy alt
  forecasts, `a_turn_budget_ms` / `b_turn_budget_ms`. f64d28c0f itself = my perf-doc commit (final b100 sample: EE wins
  23 -> 25 / 48, 31 / 48 identical, 4 flips (3 to EE), CPU / EE turn 3.3x; e071 after the fold: T1 root = 4 plans).
* exp6b resume verified (REUSED 1,846). exp6b DONE (parent): C 42.6%, A 44.0%, merged log build/scratch/duel/exp6b/merged.err.
  The per-deck paired write-up in results section 11 is still OWED (s12/summary6b.py = exp6/summary.py with arms C/A, set 1).
* Q1 verified in code: the develop forecast is NOT clairvoyant (results section 11 has the argument).
* Results section 11 written (docs/design/duel-s1-results.md), incl. the refund model marked SUPERSEDED.
* WIP commit (this block's commit) of the uncommitted src/test diff -- see below. It has NOT linked: the lane build's
  `mtg` link failed (s12/build_mtg.rc = 1, `undefined reference to g_duel_shock_kept / g_duel_real_state`) because
  GameEngine.cpp.o was compiled BEFORE I added those definitions to GameEngine.cpp (an edit during the build; the source
  is correct -- a plain rebuild should link). The mtg-test build was stopped by me mid-way (16:33). Nothing of mine runs.

## WIP DIFF, file by file (keep / delete)
* KEEP -- land_free_first DELETED (USER Q2: "No, we should not search that choice."): DecisionProvider.h (ShockPayPinOrder
  hook + DuelHooks include), DuelHooks.h (t_land_free_first), DuelRunner.h/.cpp, BatchRunner.cpp (manifest keys),
  SpellEffects.h (ShockPayPinEnumOrder, FetchedShockPayPinned, g_fetched_shock_pin, FetchedShockPinScope), LandPlay.cpp
  (the fetch pin scope), TurnSolver.cpp (fetched-shock pin fan removed; Blood Sun hand pin back to literal 1,0).
  LandShockPayPinned no longer reads t_land_life (Blood Sun's SearchesShockLandPay only). Goldfish byte-identical by
  construction (unverified: identity never ran).
* DELETE (SUPERSEDED, clairvoyant) -- the END-STEP REFUND model: Permanent.h `shock_refund_pending`;
  SpellEffects.h MarkShockRefundPending + PerformEndStepShockRefunds + the `shock_paid_natural` lines in EnterLand;
  LandPlay.cpp `shock_paid_natural`/`pinned` marking; GameEngine.cpp + TurnSolver.cpp end-step calls; key folds in
  TurnSolver.cpp (bit 1<<40, mix 0x5C0C4, Fold 0x5C0C4, equality), Dominance.h (boundary + mfold), SpellEffects.h
  (LandfallTargetFoldKey, RemovalSelfTargetFoldKey "|srp"), DecisionProviders.cpp (state vector), ManaPayment.cpp
  (lockstep check + `pain = 1` band); GameEngine.cpp g_duel_* counters. test_duel.cpp's refund assertions go with it
  (keep its "each fetch target once, no pin" checks).
* KEEP (arms, lossy ones default off) -- fetch modes: DuelHooks.h `t_fetch_mode`, DuelRunner.h `fetch_mode`,
  BatchRunner.cpp `fetch`/`a_fetch`/`b_fetch` = searched|top1|basic, DecisionProviders.cpp/.h DuelBasicFetchPrune +
  NarrowOnPlayFetch dispatch; test_duel.cpp "Duel fetch modes" case + DuelIntScope.
* KEEP (diagnostic; drop shk= when the refund goes) -- `[duel-cost] ... lands=<turn>:<b|s|o..>[f] shk=<kept>/<ref>`
  (DuelRunner.cpp Side::lands, DuelRunner.h SideCost, BatchRunner.cpp printf).

## s12 scripts (build/scratch/duel/s12)
make_exp7.py <exp6b manifest> <out> <P> [arms] (arms B20/B50/B100/B200/FT1/FBS on P pairs/deck from exp6b set 1;
B's mulligan key keeps budget_ms so hands stay paired); smoke_manifest.json (48 duels: B20/B100/FBS x 1 pair/deck);
gates.sh (lane: goldfish identity gf.json vs duel-perf bin2, then the smoke; binary expected at s12/bin/mtg -- never
created); summary6b.py; build_chain.sh (spent).

## NEXT, in order
1. Implement the TIMING shock model (USER, verbatim below) on wip/duel-s1, replacing the refund model; delete the
   refund code listed above. Check against .claude/skills/mtg-rules.md; keep "do nothing" available; no greedy pick, no
   new search branch for pay-vs-tapped; covers the fetch-hold gap (ConsiderFetchHold not offered at life > 3).
2. Vexing Devil defender rule per Q5 (+ amendment) below; an RV0-style arm vs the old rule on the two Devil decks.
3. Build (lane, ./build.sh), units (s11/units.sh pattern, worktree data), goldfish identity, a small duel smoke.
4. exp6b per-deck paired write-up (summary6b.py on merged.err vs exp5), results section 11.
5. exp7 (one pooled batch, BOX.lock, cap/resume loop, setsid nohup, record the REAL loop pid): baseline (A + timing
   model) at the duel budget the parent's bud1/bud2 result supports, fetch arms FT1/FBS, Devil arm. The parent hands
   the bud1 (b20/b50/b100, done) and bud2 (running) results to you.
6. Commit + push wip/duel-s1 only (never phase-1-2-deck-analyzer, no push queue).

## USER rulings 2026-12-05, VERBATIM
* Q1: "If this is clairvoyant the answer is no. If it is non-clairvoyant then perhaps." (verified non-clairvoyant)
* Q2: "No, we should not search that choice. Instead we should leave it untapped if we can afford to within the context
  of the current line. The bigger question is whether we should get a basic instead when we use a fetchland."
* Q2 follow-ups: "Okay, we should fix those cases, then." and, SUPERSEDING both the refund and a lazy pay: "The only
  issue is that you cannot make clairvoyant decisions like that. Better would be to play the land or crack the fetch at
  the earliest legal time prior to when we need it." Parent's task reading: hold the shock drop (or the fetch, crackable
  at instant speed incl. the opponent's turn); mana needed now -> untapped, 2 life paid then (life >= 2); not needed this
  turn -> enters tapped as late as legal (a hand shock in EE's last main phase, a fetch at the end of the opponent's
  turn), mapped onto the solver's land-drop / fetch actions without a greedy pick or a new search branch.
* Q3: "Duels should probably have a higher budget than Goldfishing. I'll leave testing this out to you."
* Q4: "Yes, I think they might need to forecast non-clairvoyantly to a degree. We'll have to see whether the cost is
  untenable."
* Q5 Vexing Devil: "The general rule is if you have a blocker that can kill it or removal you can spare or will go off
  soon. In those cases the Devil should resolve. That is pretty close to what you have, but perhaps not exactly."
  Amendment: "Well, to be fair, a 5-toughness creature that we can spare to block is decent against devil. If anything it
  just buys a little time for us to go off, so it isn't useless." -> RESOLVES iff (a) a blocker that can kill a 4/3, OR
  (a2) a toughness>=5 blocker we can spare, OR (b) removal we can spare, OR (c) we will go off soon; else take the 4.
  Define "spare" and "soon" precisely, write them down, report them as defaults.
* Q6 respond: "Yes, it should stay on."
* Q7 block prune: the USER asked why it is lossy (the parent answers; it stays OFF).
* Q8 pitch_res: "Okay, we can leave this off, it is weird the cast is that rare, though. There are some good targets. A
  solid example would be fluctuator, though the deck can cycle in advance and Cyclone is a very strong case." (a separate
  parent-launched agent analyses the rare Force of Vigor casts; not yours.)
* Branch: own-branch work stays on wip/duel-s1 / wip/*, push directly, no push queue, never phase-1-2-deck-analyzer.
* Handoff rule: hand off at ~250K context (never above 400K).

# Duel S1 handoff -- ELEVENTH agent (2026-12-05 ~08:00 UTC). Read this block first. USER rulings VERBATIM: the fifth
# block ("## USER rulings, VERBATIM (2026-12-04)") and the seventh block's branch rules -- all still in force. Scratch:
# /workspaces/MagicDeckTester/build/scratch/duel/s11 (copies of the scripts in logs/duel/s11/).

## DONE
* 2253d89d6 (src): `land_free_first` moved OUT of TurnSolver.cpp into a PROVIDER ordering hook
  (DecisionProvider::ShockPayPinOrder, appended at the class end; SpellEffects.h ShockPayPinEnumOrder enumerates both
  pins in the provider's order, PAY-first fallback on anything but a permutation). DEFAULT OFF (USER question). Plus the
  traced-duel mulligan route fix (below). s10/patch_free_first.py is SUPERSEDED (logs/duel/s11/patch_lff.py is what
  landed).
* Results doc section 10 written (forecast root cause, classification, land_free_first, determinism, e071, gates,
  exp6 launch); handoff commit = this block's commit.
* DETERMINISM: the RD antilife e008 mismatch was the REPLAY route, not pool history. `--game-trace-dir` ran the
  mulligan on the side's own thread (no sharing); the batch route (shared/computed on a helper thread) reproduces exp5
  exactly (alone, after R0, log on). Fix: a traced duel computes its mulligan on a helper thread like the batch route
  (full logger, uncached). Proof (s11/det, 17 RD/RDW duels, 8 decks + e008): pool on/off 17/17, threads 2 vs 1 17/17,
  fixed binary batch + traced 17/17 each vs the old batch; smoke (traced, fixed binary) Rdup0..2 = exp5 digest.
* e071 VERDICT: budget starvation, not an engine bug. Skips T1 only with race+develop+respond all on; EE's fresh turns
  then cost 20.0k units each (b20 = 18k units, binds every turn) vs 6.9-9.8k with any one off. At EE b100 and b500 it
  plays Foothills + Sprawl on T1 (same game both, converged); the duel is still lost. No source change.
* GATES (frozen build/frozen/duel/606a03097dc9/mtg = HEAD:src of 2253d89d6): units 4469/4469 against the WORKTREE's
  data (s11/units.sh: shadow root on the build volume, symlinks into the worktree, binary copied into root/build/Release,
  CWD = root; the walk-up-to-primary defect stays a USER report); goldfish/control identity 12/12 jobs vs s10/base/mtg;
  64-duel sample vs exp4 R: 58 identical, 6 differ (2 winner flips: creature_giving e002 EE win->loss, pd e015 EE win->
  none), explained in section 10 (v5 RulePlan change + 18 rebased card-data changes; divergence at EE's own turn).
* SMOKE 49/49 rc 0 (s11/smoke): Da1 (alt) vs Da0: 3 of 12 rc losses -> wins, 0 reverse, removal now on Remedy /
  War-Riders / DotH / Suture Priest; W1F vs W1: 2 of 11 L-losses -> wins (critter e095, elementals e031), 0 reverse,
  unused shocks now enter tapped (+2 life in 5/11).

## RUNNING
* exp6 (9,600 duels, ONE pooled batch, manifest `build/scratch/duel/exp6/manifest.json`, arms C = RDW develop_alt off /
  A = develop_alt on / AF = A + a_land_free_first, each on exp5's 1,600 pairs + 1,600 new 'n' pairs): loop PID 1186786
  (`build/scratch/duel/exp6_loop.sh`, setsid nohup, flock BOX.lock per iteration), batch log
  `exp6/batch.err.iter<N>`, loop log `exp6/loop.log`, marker `exp6/DONE` (or `exp6/STOPPED`). Started 07:10 UTC; 424
  duels by 07:49 (early jobs compute the EE mulligans; expect it to speed up -- projection ~8-14 h). Heartbeat 24/24.
  The parent session's 2-hourly timer covers the box; my waiter dies with me -- re-arm on the PID or the marker.

* CI for 54e5d0d63 (Windows build): run 47496040704, queued at handoff; the parent watches it.

## NEXT, in order
1. When exp6/DONE: `python3 build/scratch/duel/exp6/summary.py build/scratch/duel/exp6/batch.err
   build/scratch/duel/exp5/batch.err` -> fill the exp6 paragraph of results section 10 (per deck set1/new/all, C-A,
   C-AF, A-AF paired; C vs exp5 RDW = the rebase's blocking change), against the anchor (exp5 RDW 43.1% / 16 decks,
   47.0% / 12 creature decks), keep-table asymmetry stated next to every anchor comparison. Commit, push wip/duel-s1.
2. If STOPPED: read loop.log; the loop resumes from .partial records (rerun the loop script).

## OPEN USER QUESTIONS (numbers so far)
* land_free_first default (OFF): smoke 2/11 L-losses flipped, 0 reverse; exp6 AF vs A gives the number.
* develop / develop_alt default: develop OFF so far (exp5 RD +2.6 pp, RDW +13.9 pp over R0); develop_alt ON with
  develop (smoke 3/12 flips, 0 reverse); exp6 C vs A gives the number.
* pitch_res default (OFF; FoV casts 28 / 1,600 RDW duels).
* e071-type budget starvation: under RDW EE's turns bind the b20 budget (20k vs 7-10k units); options = a cheaper
  lookahead leaf (the Wave joint search re-run per leaf) or a larger EE duel budget. USER call.
* Unit binary data walk-up reaches the PRIMARY checkout's src/ from a worktree build (HeuristicDefaults.h); worked
  around with a shadow root.
* Carried: respond default (taken ON), block prune (-0.3 pp, recommend OFF), Devil thresholds.

# Duel S1 handoff -- TENTH agent (2026-12-05 ~07:00 UTC, stopping at ~275K context at the parent's request). Read this
# block first. USER rulings VERBATIM: the fifth block ("## USER rulings, VERBATIM (2026-12-04)") and the seventh block's
# branch rules -- all still in force. Scratch for everything below: /workspaces/MagicDeckTester/build/scratch/duel/s10.

## DONE
* REBASED wip/duel-s1 onto origin/feature/control-mode ad0f13ef3 (the v5 integration: Q3 threat test, swings 3, Q5).
  One conflict (SpellEffects.h includes: kept both CtrlPerms.h and DuelHooks.h). NOT yet re-gated (see NEXT 2).
* WIP commit (this handoff's commit; UNBUILT when committed, a full-core build of it is running -- see RUNNING):
  - `develop_alt` (manifest, a_/b_, DEFAULT ON with develop): COUNTERFACTUAL FORECASTS (DuelChannel.h ForecastAlt,
    MakeForecast in DuelRunner.cpp, LookaheadOpponentCombat). The forecast is also played without each noncreature
    nonland permanent of the opponent's start board (and, when the main forecast burns, without each nontoken
    creature); a lookahead line that removed one reads that forecast (several removed: the least-burning one).
    Counter `dalt=` on [duel-cost]; `[duel-dev]` log line (log on) prints each forecast's per-turn burn/attackers and
    each alt's burn. New unit test "Duel develop: a line that removed their engine reads the forecast made without it".
  - `pitch_res` (manifest, DEFAULT OFF): SearchPitch's last key -- among candidates tied on alive/won/DefenderLeaf,
    more nonland MV on Y's battlefield + cards in hand after the continuation wins. `pitch=<n>/<ties>` on [duel-cost].
* NOT APPLIED (script ready; copies of every s10 script are in logs/duel/s10/): `land_free_first` (manifest, DEFAULT OFF pending USER) =
  `python3 build/scratch/duel/s10/patch_free_first.py` -- the searched shock pay (played or fetched) enumerates
  ENTER TAPPED before PAY so a tie keeps the 2 life (same land: no colour differs; both options still searched). It
  edits TurnSolver.cpp (adds an include of DuelResponseHooks.h) -- apply ONLY after the running build is done.

## FINDINGS
1. FORECAST HARM ROOT CAUSE (step 1). Replays `s10/rc/` (frozen exp5 binary a534f84dcead, exp5 cards.json
   `s10/cards_exp5.json`; 23/24 exp5 jobs reproduce exactly). 12 RD-lose/R0-win pairs (antilife e103 e180 e094 e008,
   creature_giving e151 e080 e170 e008, pd e068 e117 e148 e097) x arms R0 / RD / RDa (EE forecasts only) / RDb
   (opponent forecasts only): 11 of 12 losses come from EE's OWN forecast (RDa loses, RDb = R0 wins); 1 (pd e097) from
   the opponent's forecast of EE. Mechanism: the forecast is made BEFORE EE's turn and its burn and development are
   applied in every lookahead line unconditionally, so removing an ENGINE (a noncreature, or a burn creature) is worth
   nothing to the lookahead while removing a creature is worth its attack. EE's removal moved from engines to
   creatures: antilife e180 O-Ring Skyshroud Cutter instead of Tainted Remedy (R0) -> Aria + Reverent Silence flipped
   by Remedy, dead round 3; antilife e094 Birds instead of Remedy; e008 Ignoble Hierarch instead of Remedy;
   creature_giving e080 Birds instead of Varchild's War-Riders; e170 Birds instead of Defense of the Heart; e151 no
   removal instead of Suture Priest (a creature burn engine -> why alts include creatures when the forecast burns).
   pd e068/e148/e117: different early sequencing/life (EE+Opal land-kill line not taken) -- consistent with a
   pessimistic one-sample forecast flattening the search (all lines dead -> ties); not yet confirmed with [duel-dev].
   Fix = develop_alt (above). Expected to fix the engine-removal cases; the pd flattening is the open part.
2. NON-DETERMINISM with develop: RD__antilife__e008_g01 replayed differently from exp5 (exp5 a_cpu 693 s,
   a_digest 7a4b13c0; replay 23 s, f633ef63). R0 was 1600/1600 identical, so it is develop-specific; suspect
   thread-local state on the POOLED scratch thread (PooledThread / t_side_pool) leaking into MakeForecast. The smoke
   manifest has 3 duplicate copies (Rdup0..2) to test it in one batch.
3. LOSS CLASSIFICATION under RDW (step 2; replays `s10/cls/`, 21 = 7 per deck, all exact to exp5; Opus subagent):
   primary: stompy (ii) unseeable Natural Order/Craterhoof 5, (N) 1, (L) 1; critter (iii) keep/mana 3, (N) 2,
   (i weak) 1, (O: O-Ring target Soul's Attendant over Voice of the Blessed) 1; elementals (i) 3 (1 clear: cast a 2nd
   Sterling Grove holding Wave at 7 life), (L) 2, (iii) 1, (W: own-turn Wave counter on a 1/1) 1. (E) 0. Wave response
   fired in only 2/21. OWN LIFE PAYMENTS (L) decide or contribute in 12/21 (elementals 6/7): untapped Temple Garden
   with nothing cast on T1 (e013, e031, e038, e095, e170), shocks fetched untapped; e071 skipped a T1 land drop
   holding Forest + 2 Foothills (looks like an engine defect: investigate).
4. LEAF PROPOSAL (step 3): (a) life: the land search's ties keep PAY first (the engine rule) and EE's goldfish leaf
   gives life no value unless the lookahead kills EE -> land_free_first (lossless tie order, default off, USER) as the
   cheap step; a real life key in the duel goldfish leaf is the principled follow-up. (b) the FoV pitch: pitch_res
   (above); FoV casts are rare (28 in 1600 RDW duels), so it cannot move win share measurably -- report its tie count.
   (c) colour access: priced by the goldfish rollouts already (clairvoyant); not changed.

## RUNNING (mine; kill freely -- probes)
* Full-core build of the WIP under BOX.lock: wrapper PID 1168564 (`s10/build.sh`), ninja 1168681, log `s10/build.log`,
  marker `s10/build.DONE` (rc=). At 202/387 at ~07:00 UTC. Waiters btl0pxipo and b9it83r3p (this agent's) were both
  waiting on `s10/build.DONE` (they print rc and the log tail); they die with this agent -- re-arm your own.
* Snapshot of the integration-tip binary for the goldfish identity gate: `s10/base/mtg` (copied from
  build/wt/control-mode/Release/mtg, built 01:47 after the last src commit 85ac87a65 of feature/control-mode).

## NEXT, in order
1. When build.DONE is rc=0: apply `patch_free_first.py`, rebuild (incremental: TurnSolver.cpp + duel TUs; under
   BOX.lock, `env -C <wt> ./build.sh`). Never edit src while a build runs.
2. Gates (after the rebase + WIP): units from the worktree's own build/Release/mtg-test with the WORKTREE's data (the
   v5 agent warns the test binary walks up to the PRIMARY checkout's src/ for data files: run with the worktree's
   cards.json, e.g. a frozen data copy beside the binary, and say how); goldfish identity: the 12 goldfish/control jobs
   of `build/scratch/duel/s9/ident/manifest.json` on the new binary vs `s10/base/mtg` (must be identical: the WIP is
   duel-only); duel sample: its 64 R0 jobs vs exp4 R -- differences expected from the v5 blocking change (Q3 RuleKills
   threat test feeds RulePlan, the attacker lookahead's opponent model) -- explain them (block lines differ).
3. Smoke `s10/smoke/manifest.json` (49 jobs, made by `s10/make_smoke.py`; needs land_free_first in the binary): the 12
   rc pairs as Da0 (a_develop, alt off) vs Da1 (alt on) with log -> check [duel-dev] burn/alt lines and whether Da1
   now removes Remedy / DotH / Suture Priest; 11 L-category RDW losses as W1 (alt) vs W1F (alt + free-first) -> does
   EE now play Temple Garden tapped on T1 (if not, the solver does not keep the first of tied options: find its tie
   rule); Rdup0..2 determinism. Run like s10/rc/run.sh (new BIN = the worktree build, current cards.json).
4. exp6, ONE pooled batch: `python3 build/scratch/duel/exp6/make_manifest.py build/scratch/duel/exp5/manifest.json
   build/scratch/duel/exp6/manifest.json` -> arms C (RDW, develop_alt off) / A (alt on) / AF (alt + a_land_free_first)
   on exp5's 1,600 pairs + 1,600 NEW pairs ('n' suffix; the larger RDW sample: per-deck se ~5 pp at 100 duels, so
   doubling is worth it) = 9,600 duels, ~5-6 h (exp5: 8,000 duels in 3.9 h). Freeze the binary under
   build/frozen/duel/<HEAD:src>/, copy exp5_loop.sh to exp6_loop.sh (BIN/O), setsid nohup, check heartbeat ~24/24 at
   10 min, waiter on exp6/DONE; ask the parent for the 2-hourly timer (the run overlaps 12:30-20:00 UTC). Summary:
   `python3 build/scratch/duel/exp6/summary.py exp6/batch.err exp5/batch.err` (per deck set1/new/all, C-A, C-AF,
   A-AF paired, C vs exp5 RDW = the blocking change, forecast/alt/pitch-tie counters).
5. Results doc section 10 (forecast root cause, classification table, exp6), commit, push wip/duel-s1.

## OPEN USER QUESTIONS (with numbers so far)
* land_free_first default (lossless tie order; L in 12/21 sampled RDW losses) -- numbers from exp6 AF vs A.
* develop default (OFF): RD +2.6 pp, RDW +13.9 pp over R0 in exp5; harm traced to the unconditional forecast (11/12),
  fixed by develop_alt -- exp6 C vs A gives the number.
* pitch_res default (OFF; tiebreak only; FoV casts 28 / 1,600 RDW duels).
* Carried: respond default (taken ON, RW +8.2 pp), block prune (-0.3 pp, recommend OFF), Devil thresholds.

# Duel S1 handoff -- NINTH agent (2026-12-05 ~02:00 UTC). Read this block first; the eighth block follows (its design
# notes for (b)/(c) still hold). USER rulings VERBATIM: the fifth block ("## USER rulings, VERBATIM (2026-12-04)") and
# the seventh block's branch rules -- all still in force.

## DONE (pushed to wip/duel-s1)
* 4f77e26f5 results section 8b: exp4 (B 27.6 / R 29.2 / Ra 29.8 / RL0 29.3 / RP 28.9; RV0 onedropburn 4 -> 1) and the
  RL0 > R root cause (replays `build/scratch/duel/rl0rc/`, 4 pairs reproduce exp4 exactly): life is a TIE in EE's
  search (merfolk e096_g17: R cracks Foothills into untapped Temple Garden T1 with nothing to cast), the basic fetch
  costs a white source the horizon does not see (spirits e035_g16: Forest T1 -> Tutor gets EE not Wave -> dies), and a
  changed fetch target re-deals EE's library (pairing lost; per-deck deltas mostly noise). dragons e007_g06: same
  lands, wider fan at 20 ms changes the T6 plan, race model misses 12 dragon damage.
* 517630eb4 compile fix (Combat.h); Force of Vigor pitch SEARCHED (`SearchPitch`, DuelRunner.cpp; mana dominates pitch;
  one candidate per name; Y's next 2 turns on a copy; ties cheapest first); `t_leaf_heal` in SearchWaveBlocks only
  (fixes unit test "Wave ... keeps its counter when a safe block exists"). Gates: units 4434/4434, goldfish identity
  12/12 (`build/scratch/duel/s9/ident`, `s9/ident_cmp.py`), duel R0 = exp4 R 64/64. Frozen binary
  `build/frozen/duel/a534f84dcead/mtg` (= HEAD:src of 517630eb4).
* 89a19476b results section 9 (responses, forecast, pitch, smoke numbers); exp5 RL0D arm; exp5_summary.py handles it.
* Smoke `build/scratch/duel/s9/smoke` (36 duels): FoV cycle hook fires on the real state (6 casts / 15 Cyclone RW
  duels), pitch search ran (1-3 names); forecast cost 4.2 s/duel (EE side) and 6.5 s/duel (opponent side).

## exp5 DONE 05:46 UTC (b52b1543f): R0 29.2 / RW 37.4 / RD 31.8 / RDW 43.1 / RL0D 30.1 (16 decks); RDW 47.0 over
## 12 creature decks; R0 = exp4 R 1600/1600; results section 9, table logs/duel/exp5-summary.md. Nothing running.

## NEXT, in order
1. (DONE b52b1543f) When exp5 is DONE: merge segments if >1 iteration (`scripts/duel_merge_segments.py build/scratch/duel/exp5 iter1
   ...`), then `python3 logs/duel/lossrc/exp5_summary.py build/scratch/duel/exp5/batch.err
   build/scratch/duel/exp4/batch.err`; R0 must equal exp4 R on all 1,600 (identity). Write the numbers into results
   section 9 + section 0 (EE vs the anchor, keep-table asymmetry next to every anchor number); push.
2. USER questions (with numbers): develop default (opponent model, OFF), respond default (taken ON), block prune
   (exp4: -0.3 pp, no CPU gain -> recommend OFF), Devil thresholds (agent's), land-life tie order (life-free first?
   lossless ordering; spirits shows a basic can cost a colour, so not obviously better -- the leaf is the real fix).
3. Rebase onto origin/feature/control-mode when the control v5 integration is pushed (at 05:50 UTC it is ab878b71f:
   control-scoring 5.6.1 + ctrl_block keyword audit / rampage fix, which changes blocking -- NOT rebased, not clearly
   the v5 integration; ask the parent),
   at a clean point (no build in this tree), then re-gate.

# Duel S1 handoff -- EIGHTH agent (2026-12-05 ~00:30 UTC, stopping at the parent's request, ~280K context). Read this
# block first; the seventh/sixth/fifth blocks follow unchanged (USER rulings VERBATIM are in the fifth block and the
# seventh block's branch rules; all still in force).

## State: (b) and (c) are WRITTEN, NOT YET COMPILED (WIP commit on wip/duel-s1, this handoff's commit)
Files: `src/core/DuelResponseHooks.h` (NEW: kept out of DuelHooks.h, which SpellEffects.h includes, so the change does
not rebuild every TU), `src/duel/DuelChannel.{h,cpp}`, `src/duel/DuelRunner.{h,cpp}`, `src/runner/BatchRunner.cpp`,
`src/core/GameEngine.cpp` (combat call site), `src/ai/AIEngine.cpp` (cycle call site), `test/unit/test_duel.cpp`
(6 new TEST_CASEs at the end). Expect compile fixes on the first build.

### (c) Instant-speed response window -- manifest `respond` (`a_`/`b_`), "on" | "off", DEFAULT ON (adds options only;
"pass" is always candidate 0). Set on the RESPONDING side.
* Real combat (GameEngine, just before `DuelForceScope`): `duelhook::t_combat_response` -> `CombatResponse`
  (DuelRunner.cpp) -> `duel::SearchWaveBlocks(real_exile=true)`: every subset W of the targetable attackers with
  |W| <= EE's Wave fade counters (size ascending, biggest first; complete at budget 0, cap `kWaveSubsetCap`=16 else),
  each W exiled on a copy, then SearchBlocks of the rest; scored by DefenderLeaf under the WAVE COUNTER PRICE
  (`duel::t_leaf_wave_left`: the unspent counters remove the attacker's biggest creatures from the race/board, so a
  counter is spent only for what it saves THIS combat). Chosen W exiled in X's real state (ApplyOwnerOp Exile:
  permanent, the channel's existing convention for Wave exiles), atk_idx rebuilt (`RebuildAttackers`), X's committed
  line dropped; the joint search's block plan is handed to BlockHook as `BlockCtx::preset` (no re-search).
* EE's own race lookahead (`LookaheadOpponentCombat`, `t_lookahead.respond`): the same joint search on the mirrored
  state t (attackers just removed), EE's Wave counters in s decremented. This is what lets EE's own search value
  holding Wave counters for the opponent's turn.
* Cyclone: AIEngine's executor cycle site, before `CycleDrawReplacer` applies: `duelhook::t_cycle_response` ->
  `CycleResponse` -> `duel::SearchFov`: pass, then every 2-set, then every 1-set of the cycler's artifacts /
  enchantments; each scored on a copy (targets destroyed, cycler's hand+library DETERMINISED with a seed, the walk
  resolved and a creature hit put on the battlefield) by DefenderLeaf; ties -> pass. Payment: FoV's mana cost if EE's
  untapped sources pay it (idle on the other side's turn), else exile the CHEAPEST other green hand card (agent
  default; the leaf does not see hands -- disclose). Chosen targets destroyed in Cyclone's real state, its line dropped.
* Y's resources are read on Y's thread before X's turn (`ReadResources`: Wave counters, FoV numbers, mana, green
  cards by definition -- hand cards can be placeholders), and what Y did is applied on Y's thread after X's turn
  (`ApplyResponses`: Wave counters, FoV to graveyard, pitch to exile or TapForCostSharedOnce).
* Log: `[duel-resp]` lines (log on); `[duel-cost]` gains `rsp=<wave exiles>/<fov casts>/<lookahead wave exiles>`.
* Known gaps: Wave exiles never return (as before); FoV only at the cycle window; EE's own lookahead does not model FoV
  responses; protection from white not checked (hexproof only).

### (b) Development forecast -- manifest `develop` (`a_`/`b_`) "on" | "off", DEFAULT OFF (an opponent model, like
`race`; only acts with race on); `develop_turns` (default 3).
* Before X's turn (DuelRunner round loop): `MakeForecast` on a scratch PooledThread: goldfish setup for thread-locals,
  COPY of Y's state with X's current public board projected in (`Project(st, xv)`), COPY of Y's AIEngine (its real
  settings), Y's hand+library `Determinise`d (one seed), per-game caches cleared; Y's next N turns played with
  `RunDuelTurn`; `CaptureHook` (as the duel block hook of the copy) records each combat: board snapshot (pumps
  included), attacker numbers, RulePlan blocks, combat damage on a probe; per turn `burn` = life loss minus combat.
* X's lookahead (`LookaheadOpponentCombat`, `t_lookahead.forecast`): opponent turn k = s.turn_number - base + 1:
  burn applied, existing projections take the combat view's stats, NEW permanents that attacked are added before
  combat; after combat the end view's stats, and the other new permanents (`DevelopTo`). X's per-game caches are
  cleared at each turn with a forecast (the forecast changes the hook without changing the state).
* Forecast CPU is booked to X (`cpu_us`), `[duel-cost] dev=<n>/<cpu ms>/<permanents added in lookahead>`.
* Identity: with develop off and respond off, LookaheadOpponentCombat keeps the old early return; DefenderLeaf is
  unchanged at t_leaf_wave_left = 0. Gate it (below).

## RUNNING (do not take BOX.lock while exp4 runs)
* exp4: loop PID 1079168, marker `build/scratch/duel/exp4/DONE` / `STOPPED`, log `exp4/loop.log` (2,391 / 8,600
  partials at 00:23 UTC; ~4,700/h -> expect ~01:45-02:30 UTC + tail). When DONE: merge segments if >1 iteration
  (`scripts/duel_merge_segments.py build/scratch/duel/exp4 iter1 ...`), then `python3 logs/duel/lossrc/exp4_summary.py
  build/scratch/duel/exp4/batch.err build/scratch/duel/exp3/batch.err`; write results doc sections 0 / 8 (EE vs the
  anchor with the keep-table asymmetry next to every anchor number; RL0 / RP / RV0 vs R; prune `prn=` share and RP
  flips -> USER question); push.
* LANE BUILD of the WIP (mine, a probe: kill freely): `build/scratch/duel/s8_build.sh`, wrapper launched with setsid
  (pid file `s8_build.pid` holds the wrapper's parent, already gone; find the `box_lane.sh` / ninja processes by
  `ps`), log `s8_build.log`, marker `s8_build.DONE`. It is a ~403-edge (near-full) rebuild at 2 jobs beside exp4 --
  it will crawl. DuelRunner.cpp was edited AFTER the build started: `touch src/duel/DuelRunner.cpp` before trusting
  any object. Recommended: when exp4 is DONE, stop the lane build and build full-core under BOX.lock
  (`flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock env -C <wt> ./build.sh`).

## NEXT, in order
1. exp4 report (above).
2. Build (fix compile errors), units from the worktree's own `build/Release/mtg-test` (`scripts/unit_par.sh`; the 6 new
   Duel tests: Wave choice + rebuild, leaf price, lookahead Wave, forecast develop, Determinise, FoV vs Cyclone).
3. Goldfish identity vs frozen v4 (`build/scratch/duel/identity/` manifest, as before). Duel identity: the new binary
   with `respond: off` must replay exp4's R byte for byte (exp5's R0 arm checks it in full; a quick subset first).
4. Smoke: `build/scratch/duel/s8/smoke/manifest.json` (24 jobs: RW / RDW x cyclone, stompy, burn, merfolk, log on):
   look for `[duel-resp]` (Wave / FoV fired? the cycle hook only fires if the executor works on the registered real
   state -- verify), `dev=` costs per side (develop is on BOTH sides in exp5: if forecasting EE for the opponent is too
   costly, make it a_develop only and say so).
5. exp5 (ONE pooled batch, after exp4 releases the box): manifest `build/scratch/duel/exp5/manifest.json` (6,400 jobs,
   made by `exp5/make_manifest.py` from exp4's R: R0 respond off, RW respond on, RD develop on, RDW both). Freeze the
   binary under `build/frozen/duel/<HEAD:src>/`, copy `exp4_loop.sh` to `exp5_loop.sh` (new BIN / O), launch detached
   with `setsid nohup`, check the heartbeat ~24/24 in 10 min, waiter on `exp5/DONE`. Summary:
   `python3 logs/duel/lossrc/exp5_summary.py build/scratch/duel/exp5/batch.err build/scratch/duel/exp4/batch.err`
   (per deck R0/RW/RD/RDW, paired vs R0, CPU, response and forecast counts, R0 vs exp4 R identity).
6. Results doc: a section 9 for (b)/(c); USER questions with numbers: develop default (opponent model), respond
   default (taken ON), FoV pitch order, plus the seventh agent's open ones (Devil thresholds, block prune, race default).
7. Rebase onto origin/feature/control-mode when the v5 integration has pushed (it had not at 23:50 UTC), at a clean
   point (no build running in this tree), then re-gate.

# Duel S1 handoff -- SEVENTH agent (2026-12-04 ~23:55 UTC, stopping at ~250K context). Read this block first; the
# sixth and fifth agents' blocks follow unchanged (USER rulings VERBATIM are in the fifth block, still in force).

## Branch rules (USER 2026-12-04, given to the seventh agent)
"you don't need to wait for the push queue if you are using your own branch" / "we shouldn't be using the shared branch
for this work". Push `wip/duel-s1` directly to origin when a consistent step is done; never push or land on
`phase-1-2-deck-analyzer`; never use push_queue.py; no merge commits. A separate agent is integrating control v5 onto
`feature/control-mode`; it had NOT pushed by 23:50 UTC (origin tip still f3c55aa62, v4 arms). When it has: rebase
wip/duel-s1 onto it at a clean point (never while a build in this tree runs or is queued), rebuild, re-gate (units from
the worktree's build/Release/mtg-test, goldfish identity, duel identity).

## DONE this session (all pushed to origin/wip/duel-s1, tip 25b17d00a + this handoff commit)
* 36ef5b7ea exp3 FINAL (all 5,259 jobs, iter1+iter2 merged): results doc section 0 + table
  (`logs/duel/exp3-summary.txt`). 13 exp2 decks: B 28.8%, R 30.3%, Ra 30.2%; 16 decks: B 26.8 / R 28.6 / Ra 28.5;
  Bnk +3.5 pp on its 4 decks (21.0 -> 24.5); Cyclone B 51 -> R 61 (+10.0, se 3.3); burn decks 1-7%.
* GATES of dddef8a13 (results doc 6b): goldfish identity 12/12; duel identity pool on vs off 0 diffs; new vs exp3 binary
  22 lines differ in `units` only (no digest/winner/life); shared vs unshared mulligan 0 diffs; 24-thread RSS probe
  plateaus at 5-5.5 GB (peak 8.0) over 32 min vs the old binary's 9.8 GB at 7 min and climbing.
  Units: 5442930d4 + 25b17d00a fixed test fallout: lock4 / lock35 spawn bodies numbered 700001+ (now projections under
  IsSpawnNumber) renumbered to 600001+; the Prevent Damage "lone Vito" test was order-dependent (no card-DB load; failed
  when a shard boundary moved) -> EnsureCardsPd(). Final: 4428/4428.
  TRAP: run units from the WORKTREE's build/Release/mtg-test, never a frozen copy: ResolveHeuristicDefaultsPath walks up
  from the EXECUTABLE, so a binary under build/frozen/ reads the PRIMARY checkout's cards.json (8 bogus evasion fails).
* MODEL FIXES (results doc section 8): 953b4d69d (a) searched land life (`land_life`: searched DEFAULT | rule: fetch
  fans every target in a duel, hand + FETCHED shock pay/tapped pins) and (d) Vexing Devil defender default (`vexing`:
  defender DEFAULT | rule); 6c86d86eb (e) block prune (`block_prune`: on | off DEFAULT, lossy, per defending side,
  `[duel-cost] ... prn=real/lookahead`). Unit tests in test_duel.cpp. Binary frozen at
  `build/frozen/duel/d30c65016996/` (HEAD:src of 25b17d00a). Goldfish identity on it: 12/12 identical. Smoke duel batch
  (`build/scratch/duel/s7/smoke`, 14 jobs) ran clean; the prune fired in the lookahead (prn=0/534).

## RUNNING: exp4 (the ONE pooled re-run after the fixes)
* Loop `build/scratch/duel/exp4_loop.sh` (copy of exp3's; MTG_RSS_CAP_GB=34, --resume, up to 12 iterations), loop PID
  1079168 (`exp4/loop.pid`), started 23:53 UTC under BOX.lock; log `exp4/loop.log`; markers `exp4/DONE` /
  `exp4/STOPPED`; per-iteration `exp4/batch.{out,err}.iter<i>`. Manifest `exp4/manifest.json` (made by
  `exp4/make_manifest.py` from exp3's): 8,600 duels = B, R, Ra (1,600 each, 16 decks x 100 exp3 pairs), Bnk (400),
  RL0 = R with land_life rule (1,600), RP = R with block_prune on (1,600), RV0 = R with vexing rule (200: the two
  Devil decks, onedropburn + modernrwburn). Expect ~2.5-3 h (exp3: 5,259 jobs in 1.6 h).
* When DONE: if more than one iteration ran, merge (`python3 scripts/duel_merge_segments.py build/scratch/duel/exp4
  iter1 iter2 ...`), then `python3 logs/duel/lossrc/exp4_summary.py build/scratch/duel/exp4/batch.err
  build/scratch/duel/exp3/batch.err` (per deck: every arm; R/Ra/Bnk vs B; RL0/RP/RV0 vs R; B and R vs exp3's same arm
  = the channel fix + land life + Devil together). Read the prune's share of removed declarations from `prn=`.
  Report EE vs the USER anchor (>50%, ~60% vs current creature lists; weak vs Breaching, burn, Cyclone-like) with the
  keep-table asymmetry (USER 2e) next to every anchor number; fill results doc sections 0 / 8.
* Not in the CronCreate window (23:53 UTC start); the parent owns any timer.

## REMAINING, in order
1. exp4 report (above). For the lossy prune (RP vs R): per-deck win share, cost per duel, flipped pairs (look at each
   flip) -> a USER decision; default stays OFF.
2. (b) An opponent that DEVELOPS in the lookahead (spec 2.4, `git show origin/wip/true-1v1-scoping:docs/design/
   true-1v1-scoping.md` section 2.4): the opponent's kill round at a leaf from the OPPONENT deck's value sidecar (or its
   horizon rollout) on ONE seeded determinisation of its unseen cards. The exp3 loss analysis ranks it first with (a):
   14+5 of 40 losses passive lookahead (R catches part), 11 development no public board shows.
3. (c) Instant-speed response window (plan section 6 item 7): Force of Vigor vs Cyclone's cycle trigger, Parallax Wave in
   the opponent's combat.
4. Known gaps of (a): no fetch HOLD at life > 3 (ConsiderFetchHold), no pin for a top-of-library (Courser) fetch.
5. RSS: the pool bounds it; the owner of the per-thread leak is still unnamed (section 5 NEXT) -- low priority.
6. Housekeeping: `.claude/worktrees/duel-dev` (branch wip/duel-s1-dev, edit-only, its two commits are cherry-picked
   into wip/duel-s1 as 953b4d69d / 6c86d86eb) -- removed at the end of this session if the reference check passed
   (see the final report).

## Open USER questions (nothing waits on them)
* Vexing Devil "mid-to-late" (now BUILT, default on): the defender lets the Devil through when its public board has a
  Parallax Wave or a creature with power >= 3 / toughness >= 5, OR round >= 4, OR life after taking 4 <= 8. Numbers:
  RV0 vs R in exp4.
* Block prune (BUILT, default OFF, lossy): definition above; adopt or not on the exp4 RP numbers.
* Race lookahead (R) default: R vs B is +1.8 pp over 16 decks in exp3 (+10 on Cyclone, -4 on Giants); default still
  OFF pending the USER.
* Searched land life is ON by default in the duel (it only adds options, USER ruling 2d) -- information, not a question;
  RL0 measures what it moves.

# Duel S1 handoff -- SIXTH agent update (2026-12-04 ~21:20 UTC). Read this block first; the fifth agent's handoff
# follows unchanged below it (USER rulings VERBATIM are there and still in force).

## Sixth agent: state
* EXP3 IS RUNNING (launched 20:38 UTC, started 21:00 after a landing smoke released BOX.lock): loop script
  `build/scratch/duel/exp3_loop.sh` (copy of exp2_loop.sh: frozen `build/frozen/duel/46072c4bd2af/mtg`,
  MTG_RSS_CAP_GB=34, --resume, up to 12 iterations), loop PID 1003975 (`build/scratch/duel/exp3/loop.pid`), log
  `exp3/loop.log`, markers `exp3/DONE` / `exp3/STOPPED`, per-iteration `exp3/batch.{out,err}.iter<i>`. First heartbeat
  21:09: 24/24 busy, rss 11.4G at 10 min (the cap cuts a segment at ~30-40 min; the loop resumes).
  When DONE: merge segments `python3 scripts/duel_merge_segments.py build/scratch/duel/exp3 iter1 iter2 ...` (only the
  iters that exist; reused jobs print cpu=0), then `python3 logs/duel/lossrc/exp3_summary.py <merged batch.err>`
  (per deck B / R / Ra / Bnk win share, paired R-B / Ra-B / Bnk-B, CPU per duel). Interim (iter1, 5 decks): B 24.4%,
  R 28.0%, Ra 28.3%; R-B +1..+4 pp per deck. No CronCreate tool in a subagent: the PARENT should own the 2-hourly
  status timer (the run touches the 13:30-21:00 UTC window).
* LOSS ROOT CAUSE DONE: results doc section 3b. 40 traced exp2 B losses (`build/scratch/duel/lossrc/`, scripts copied
  to `logs/duel/lossrc/`): (i) passive lookahead 14 clear + 5 weak; (ii) invisible development 11 (stompy NO/Craterhoof,
  burn spells); (N) no answer 5; (iii) keep/mana 3; (E) enchantment removal 2. Own fetch/shock damage: 21 of 40 would
  survive the killing attack without it.
* CODE (commit dddef8a13, WIP, being built): (a) `--game-trace-dir` full per-side duel traces (diagnostic);
  (b) CHANNEL FIX `GameState::IsSpawnNumber` -- projections (>= 700000) were read as spawns by the token tests, so a
  Wave exile / bounce of a projection crossed as DESTROY (dies triggers, e.g. Worldspine Wurm's 3 5/5s) + unit test;
  (c) `MTG_DUEL_THREAD_POOL` default ON -- the RSS growth is thread churn (results doc section 5; one-thread probe
  +1.2 MB/duel under jemalloc AND glibc, flat with the pool, identical play).
  Build: `build/scratch/duel/fix_build.sh` (lane, 2 jobs, mtg + mtg-test; full rebuild because GameState.h changed),
  log `fix_build.log`, marker `fix_build.DONE`.
## Sixth agent STOPPING (~22:15 UTC, ~250K context). Supersedes the "state"/"NEXT" blocks above where they differ.
* exp3: 5,250 / 5,259 jobs landed by 22:12 in iter2 (tail: B__stompy__e092_g01 running 0.5 h); loop PID 1003975 still
  owns it; DONE marker `build/scratch/duel/exp3/DONE`. Near-final numbers are in results doc section 0 (B 28.8%, R 30.3%,
  Bnk +3.5 pp, Cyclone R +10.1). TODO: when DONE, merge (`scripts/duel_merge_segments.py build/scratch/duel/exp3 iter1
  iter2 [iter3]`), re-run `logs/duel/lossrc/exp3_summary.py <merged batch.err>` (pass a FILE, not a process
  substitution: the script reads it twice), fix the CPU column, finalise section 0.
* The lane build of the fixes (`build/scratch/duel/fix_build.sh`, mtg + mtg-test) crawls at 2 jobs beside exp3
  (3/399 in 45 min): kill it when exp3 is DONE and build full-core under BOX.lock (`flock .../BOX.lock env -C <wt>
  ./build.sh`), then units (`scripts/unit_par.sh`), goldfish identity vs frozen v4, duel identity pool on/off
  (`MTG_DUEL_THREAD_POOL=0`), and the 24-thread RSS probe with the new binary. Commits: dddef8a13 (code), 8ca66a23e,
  155153cd4 (docs); all on wip/duel-s1.
* No USER question added beyond the three listed below.

## Sixth agent: NEXT, in order
1. When fix_build.DONE: `scripts/unit_par.sh` in the lane (2 slots) or after exp3; goldfish identity vs frozen v4
   (`build/scratch/duel/identity/` manifest, as the fifth agent did) -- (b) must be goldfish-inert (no number >= 700000
   outside a duel); duel identity (`scripts/duel_ident.py`, s4/ident manifest) pool on vs off: expect 0 diffs, and
   B vs the frozen binary: expect diffs ONLY in duels where a projection was Wave-exiled / bounced.
2. After exp3: 24-thread RSS probe with the pool (`build/scratch/duel/rss_probe.sh <newbin>
   build/scratch/duel/rss1/manifest_noshare.json <out>`), expect flat RSS.
3. Report exp3 (B vs R vs Ra vs Bnk per deck, anchor, Cyclone + the two burn decks) into results doc sections 0 / 3 / 7.
4. Recommended next model fixes: searched shock/fetch (USER 2d) + an opponent model that develops (spec 2.4).

# Duel S1 handoff (2026-12-04 ~20:50 UTC; FIFTH agent stopping at ~270K context)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel`, branch `wip/duel-s1` (push THIS branch only; never
phase-1-2-deck-analyzer or feature/control-mode). Plan: `docs/design/duel-s1-plan.md` (sections 6 items 7-9, 7).
Results doc (partly filled): `docs/design/duel-s1-results.md`. Spec: `git show wip/true-1v1-scoping:docs/design/true-1v1-scoping.md`.
Rules: no `timeout`, no `cd X &&` (use `git -C` / `env -C`), no `rm` on variable paths, no `pgrep -f` waits, never edit a
running script, one big job at a time under `flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock`,
long runs detached (`setsid nohup`, DONE marker), past ~250K context hand off.

## USER rulings, VERBATIM (2026-12-04)
(1) "We should probably search blocks to an extent, but heuristically prune obvious cases."
(1b) "There are some cases where blocking is obvious and we should prune the no block case as well. That doesn't always
need to be available. Cases that make it trickier are when you have pumps and such. In those cases no block should always
be available, but if the opponent has none of those and the block is safe we should do it." Parent default: prune
no-block only if the block is safe AND no trick is possible on either side, judged from PUBLIC info (the attacker's open
mana vs the instant-speed pumps/flash in its decklist). Lossy, so measure it vs unpruned SearchBlocks.
(2) "it should beat most creature decks, except insane ones like Breaching Dragonstorm. I would expect an over 50% winrate
at least against the decklists we currently have. Probably higher like 60% or so. Its weakness is decks that don't need a
board beyond lands to win, have significant removal for enchantments or counterspells."
(2b) "EE might lose to Cyclone, particularly if it can land Emrakul off the first cycle. However, Force of Vigor seems
quite good in that matchup as you can respond to the cycle."
(2c) "Burn might be tough because there is no way to gain life. Those matchups are likely some of the worse ones, but
should sometimes be winnable by locking down whatever creatures are out. As a side note this is a case where we need to
let Vexing Devil through as a creature in the mid to late game."
(2d) "Burn is a case where the 'always get shockland' heuristic is often wrong. In that situation you often fetch basics
or have the land enter tapped if you don't need it this turn."
(2e) "One thing I should note, though, is that without a mulligan profile it is somewhat expected that the other decks
would win out more often. So EE will be punished by its lack of a profile."
Earlier USER words (prototype, "all options on the table", 1v1 is a necessity): see git history of this file
(`git show ceba1cfdf:logs/duel/duel-s1-handoff.md`, lines 7-38) -- still in force.

## DONE this session (commit d3e38a781 + this handoff commit)
* BUILD of the second slice (shared mulligan L1, race lookahead, Bnk): clean first time. Frozen binary
  `build/frozen/duel/46072c4bd2af/mtg` (HEAD:src of ceba1cfdf / d3e38a781; src unchanged since).
* UNITS 4424/4424 (`scripts/unit_par.sh`, 24 cores), Duel* 10/10.
* GOLDFISH IDENTITY vs frozen v4: 12/12 jobs, 62 games identical (`build/scratch/duel/identity/new_s5`).
* SHARING IDENTITY (`build/scratch/duel/s4/ident/{old,noshare,new}`): old vs noshare 0 diffs (54 duels, 67 jobs);
  noshare vs SHARED 0 diffs (even the cold-cache change moved nothing). Routes 23 computed / 85 shared; CPU 0.41x on
  this 2.3-duels-per-seed set (exp2-sized runs: projected ~84% saving).
* RACE DEBUG game 72 (`build/scratch/duel/s4/race72/run`): R does not change it (EE digest identical B vs R; EE dies
  round 4 from 14 to -13 in one attack: Stompy Surprise's Natural Order / Craterhoof out of a board that dealt 0 damage
  rounds 1-3). Opponent-model gap (never develops), not a defect. Lookahead ran (la=4787/5792) and was CHEAPER than B
  (1.2 s vs 1.5 s). Keep SearchBlocks in the lookahead.
* EXP2 merged across segments: `scripts/duel_merge_segments.py build/scratch/duel/exp2 run2 iter1 iter2 iter3 iter4`
  (already run; originals kept as batch.{err,out}.final). 5,850 [duel] lines, no game printed twice. FINDING: a
  `--resume` run prints cpu=0 for every REUSED job (partial records carry no CPU); the merge restores CPU from the
  segment that played it (ms/units/digest equal on all 6,308). Worth fixing in BatchPartial (add cpu to the record).
* EXP2 REPORT: `build/scratch/duel/exp2/report.md` = `logs/duel/exp2-report.md`; results doc sections 1, 2 (a), 3 (b),
  4 (c), 6 (gates) written. Headlines: CPU/duel 59.8 s (B), 86.6% = EE's mulligan, LIVE re-solves 0.5%, block search
  <0.1%, skippable 0%. EE duel win share B 28.8% (19.9% without mill / creature_giving, which are CHANNEL GAPS: mill
  never reaches EE, gifted creatures never cross) vs USER anchor >50% / ~60% => LARGE MISS (model defect; likeliest
  cause: passive opponent in each side's lookahead = plan 6.1, which R tests). Per deck B: stompy 11, burn 5, dragons 29,
  critter 11, creature_giving 56, antilife 18, mill 100, spirits 19, merfolk 9, giants 53, elementals 13, pd 51,
  breaching 0. ALL 13 opponents ship a keep table, EE none (state next to every comparison). Brule vs B on 650 pairs:
  +0.3 pp (se 0.8), 30 pairs differ, CPU x1.01. (c): cheap score (logit all + deck) AUC 0.917 held out, per-EE-game corr
  0.75 vs control mode 0.41; control mode raw is worse than a constant on log loss.

## RSS INVESTIGATION (step 5) -- IN PROGRESS, the blocker for every big duel batch
State is in results doc section 5. Facts: allocator is jemalloc; growth is LIVE allocated bytes (9.2 GB at 7 min on 24
threads); heap diff = side-thread search caches (mana cache McTier1Insert, manaoracle pay structs, TT, plan enum);
single-thread repro `build/scratch/duel/tlsprobe/duelleak` (source duelleak.cpp; run `env -C <worktree>
.../duelleak <n_duels> <depth>`; prints jemalloc stats.allocated per duel; dumps prof at duel 2 and n-1 when run with
MALLOC_CONF=prof:true,...): ~1.5-6 MB per duel, not changed by MTG_TIER2_OVERFLOW=0, legacy mana-across-games, or
tcache:false. Valgrind (jemalloc intercepted, `tlsprobe/vg.txt`): nothing reachable at exit, so not a classic leak.
A second detached valgrind copy may still be running (`tlsprobe/vg2.txt`, DONE marker `tlsprobe/vg2.DONE`, launcher pid
in `tlsprobe/vg2.pid`); it duplicates vg.txt, kill it if it is in the way.
NEXT, in order:
1. Discriminate "owner freed at thread exit" from "jemalloc accounting": in duelleak.cpp print stats.allocated
   ALSO inside a side thread just before it exits, or simpler: build the probe against glibc malloc (drop -ljemalloc;
   read mallinfo2().uordblks) and see if the per-duel growth persists. If it vanishes under glibc => jemalloc + thread
   churn (fix: reuse side threads from a per-worker pool, or `mallctl("thread.tcache.flush")` / `arena.<i>.purge`;
   or MALLOC_CONF tuning); if it persists => find the owner (heap-diff stacks: `jeprof --text --cum --base=...`;
   suspects are per-game caches NOT cleared at duel end: try calling `TurnSolver::ClearPerGameCaches()` and
   `ManaCacheClearPerGame()` on each side thread at the end of RunDuel (the teardown lambda) and re-measure).
2. Fix, rebuild, re-measure on the 24-thread probe (`build/scratch/duel/rss_probe.sh <bin> <manifest> <outdir>
   [ENV=..]`, manifest `build/scratch/duel/rss1/manifest_noshare.json`, ~21 min of work; RSS in `<outdir>/rss.tsv`).
   NOTE the shared-mulligan cache `g_mull_cache` (DuelRunner.cpp) is a NEW unbounded process-wide cache (one post-mulligan
   state + AIEngine copy per key, kept forever): measure its size per entry; evict an entry once all duels naming it are
   done if it is large.
3. Re-run identity (goldfish + sharing, `build/scratch/duel/gates_s5.sh`-style) if the fix touches play code.

## Remaining queue after RSS (in order)
6. (done) race debug game 72.
7/8. Results doc: fill section 0 (summary), 5 (RSS: root cause + fix), 7 (next); mention the cpu=0-on-resume finding.
9. THE POOLED RERUN, ONE batch: manifest ALREADY MADE at `build/scratch/duel/exp3/manifest.json` (5,259 jobs: arms B, R,
   Ra on 16 decks x 100 pairs = stompy,burn,dragons,critter,creature_giving,antilife,mill,spirits,merfolk,giants,
   elementals,pd,breaching + cyclone,onedropburn,modernrwburn; Bnk on stompy,giants,merfolk,critter; plus 59 solo games
   for the 3 new decks; sharing ON, same_seed_inflight 1; the 13 old decks' 1,300 pairs are exactly exp2's). EE solo
   games for the report come from exp2 (merge exp2's `solo__ee__*` job lines + `.wins` into exp3 before `report`, or
   teach duel_report.py a `--solo-from` dir). New-deck solo cost is small (cyclone 2.9 s, onedropburn 0.09 s, modernrwburn
   0.27 s per game). Bnk cost not checked: watch the first Bnk duels' B-side setup_cpu_ms. Launch DETACHED under BOX.lock:
   `setsid nohup flock .../BOX.lock env -C <worktree> MTG_RSS_CAP_GB=34 <frozen bin> --batch exp3/manifest.json
   --threads $(nproc) --cards-json <worktree>/src/cards/data/cards.json --game-log-dir exp3 --resume > exp3/batch.out
   2> exp3/batch.err; echo EXIT $? >> exp3/batch.out; touch exp3/DONE` (with the RSS cap + a resume loop like
   `build/scratch/duel/exp2_loop.sh` if the leak is not fixed). Check the heartbeat ~24/24 within 10 min. Report R vs B vs
   exp2 B per deck (win share, cost) and EE vs the USER anchor with the keep-table asymmetry, and Bnk vs B.
10. Then the USER-ruled queue: shock/fetch choice in the duel (plan 6 item 9), block-option prune (plan 7.4; numbers vs
    unpruned SearchBlocks), Vexing Devil defender-side choice (plan 6 item 8), FoV response window (plan 6 item 7), the
    "die later" tie-break (plan 7.2 gap). Opponent-model gap seen in game 72 (the lookahead opponent never develops:
    haste / pump / Natural Order kills are invisible) belongs on this list.

## Open questions for the USER (nothing waits on them)
* Vexing Devil "mid-to-late" definition (plan 6 item 8): defender lets it through when it has a lock piece or an answer
  to a 4/3 on board, OR round >= 4, OR taking 4 puts it at <= 8 life. Default taken; not built.
* Block prune definition (plan 7.4, the parent default under ruling 1b). Not built.
* Race lookahead opponent model "attacks with everything, never develops" (plan 7.2): default OFF until R is measured.
