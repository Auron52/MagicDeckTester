# duel-nc-k handoff (2026-12-11 ~11:50 UTC; agent stopped at ~350K tokens)

Branch wip/duel-nc-k (worktree .claude/worktrees/duel-nc-k), base origin/feature/control-mode fa8b29b90 (src == 996f4817c == binland).
Commit f13f76fa1 (pushed): K joint samples + stratified opponent hands + public card knowledge (nc_known). Design: docs/design/duel-nc.md section 7
(7.0 rulings, 7.1 joint sample, 7.2 decision + aggregate + strategy fusion, 7.3 sites, 7.4 stratification, 7.5 known cards, 7.6 behavioural inference DESIGN,
7.7 status = TODO fill with measurements as section 6.9). NOTHING compiled yet: the first build is running.

## What is built (code)
- src/ai/NcK.h: nck::t_k (side K, thread-local, set only on a side's own thread for its real turn), nck::InstallSample hook, RootKey (land + actions with
  kind/name/X/enchant_target/tutor_target + legend keeps; every do-nothing plan = "<pass>"; breakpoint continuation NOT in key), RootFilter (include/exclude,
  read at FSLineWin outermost node: plan loop, bp wave loop after Report, tranche + Revelation scorers; guarded bp_root && g_rollout_nest==0),
  Aggregate/Better/Pick (1 samples won, 2 mean win turn with no-win=max_turns+1, 3 candidate order -> K=1 choice wins ties; per-sample weights hook).
- src/ai/AIEngine.cpp TakeTurn main-1 FullSearchLineHybrid: MTG_BLIND_K vote DELETED, replaced by: K free searches (one per joint sample, fresh per-decision
  budget) -> candidates = distinct root keys + "<pass>" -> every candidate scored on every sample by the same search with root restricted (depth = that
  sample's reached depth, fresh budget; own answer keeps its value) -> budget-staged completeness rounds (exclusion searches while cross-eval units <
  K x decision budget; unlimited = until exhausted) -> drop keys a sample cannot play -> nck::Pick. "[nc-k]" stderr line per decision (MTG_NCK_TRACE=1: per-candidate values).
- src/duel: SideConfig::nc_k (manifest duel "nc_k", default MTG_DUEL_NC_K or 1), fov_window_k defaults to nc_k unless given; K forecasts per X turn
  (MakeForecast/PlayForecast sample param; fck vector; hook InstallNcKSample switches t_lookahead.forecast + ClearPerGameCaches); human side K=1.
  DeterminiseSample(s, player, seed, sample): sample 0 == Determinise; k>0 = k-th disjoint segment of sample 0's permutation as unknown hand, rest reshuffled.
- Item A (known cards): Card::m_public_known (padding after m_ts_saved_tough); EnterHand marks public reasons (Reveal/Tutor/Stage/Bounce/Recur/Countered/
  StagedMerge), clears on private (Draw/DrawStep/Opening/Dig) when duelhook::t_track_public (set = c.nc in InstallThreadSettings); PerformTutor
  tutor_to_top marks the card (all gauntlet top-tutors reveal). Determinise keeps public hand cards, staged cards and a public top (KnownTopRun>=1 &&
  flagged) under duel::t_nc_known = nc && nc_known. Manifest "nc_known" on/off (default on; off = 996f4817c determinisation, A/B control only).
  Known gaps: Silvergill Adept reveal records nothing; Goblin Guide top reveal not marked; a drawn public top is treated as unknown (conservative);
  OpponentResponses.cpp:1073 back_to_hand bypasses EnterHand (unmarked).
- test/unit/test_duel_nck.cpp (registered in CMakeLists): aggregate incl. USER sweeper shape, RootKey/filter, stratified samples (disjoint, multiset,
  frequency 7/40), K=3 TakeTurn deterministic + order-invariant, EnterHand marks, known cards stay in every sample, nc_known on == off with nothing known.
  NOTE: one test REQUIREs Library::insert(begin) sets KnownTopRun>=1; if not, fix the test (or mark via KnownInsert).

## Running jobs (scratch S=/workspaces/MagicDeckTester/build/scratch/duel/nck)
1. build1.sh PID 3446241: lane 2-slot ./build.sh -> S/build1.log, S/build1.DONE (rc), copies mtg + mtg-test to S/bin1/, then runs S/gates1.sh -> S/gates1.log:
   units (S/units1.log, units1.DONE) + smoke1off (K=1 nc_known off, manifest S/smoke_known_off.json) -> then ident1 (goldfish/control vs nc/landid) +
   smoke1 (K=1 known on) -> then smoke4 (MTG_DUEL_NC_K=4). Result S/gates1_result.txt, marker S/gates1.DONE.
   Build at 2 jobs x 517 objects: expect 2-4 h. A compile error kills it: fix, commit, rerun S/build1.sh (rewrites build1.DONE).
2. syncheck (lane 1 slot, box_lane PID 3447320): -fsyntax-only of DuelChannel/DuelRunner/BatchRunner/test_duel_nck -> S/syncheck.log (OK/FAIL lines, rc=).
3. ab_chain.sh PID 3446768: waits for gates1.DONE, requires units SUCCESS, identity 23/23, K=1 nc_known=off smoke 21/21 identical to nc/smoke5 (binland),
   smoke4 rc=0; else writes S/ab/STOPPED. Then flock BOX.lock -> one pooled batch S/ab/manifest.json (2398 jobs: NK__ = K=4 nc_known off, weight x4;
   NA__ = K=1 nc_known on; both ab4's 1199 duels) --threads nproc, resume loop. Markers S/ab/DONE | S/ab/STOPPED; S/ab/loop.log logs lock acquisition.
   If gates fail and get fixed: rerun the gates, then relaunch ab_chain.sh. Check the [batch] heartbeat within 10 min of lock acquisition.
   Projection: NK ~4x ab4 duel CPU (ab4 = 52 core-h duel CPU; opp forecasts of EE 94 ks = biggest share), NA ~1x -> ~11-14 h wall + tail.
4. gh run watch 48771977279 (Windows CI of f13f76fa1) PID 3446997 -> S/ci_48771977279.log (rc= at end). This commit was NEVER compiled locally: a red CI may
   just mean a compile error (fix first).
No CronCreate available to this agent: the run spans the 12:30-20:00 UTC window; the parent's cron (a1b68fd0) must cover it.

## Remaining, in order
1. Build passes (fix compile errors), syncheck/units pass (fix test_duel_nck if the KnownTopRun REQUIRE fails).
2. Gates: identity 23/23 vs nc/landid; K=1 nc_known=off smoke == nc/smoke5 (21/21); smoke1 (known on) differences only in duels with known cards (explain);
   smoke4: read "[nc-k]" lines (agree0, proposed, cands, rounds, dropped, changed, extra_units), check no frequent "dropped" (root-filter leak / key absent),
   CPU vs smoke5.
3. A/B report: python3 S/rep.py S/ab/batch.err /workspaces/MagicDeckTester/build/scratch/duel/nc/ab4/batch.err (EE win % ALL first, non-burn, burn,
   per deck with se, flips -> S/ab/batch.err.NK.flips.txt / .NA.flips.txt, CPU per EE turn, forecasts, total). Root-cause the clearest flips both ways.
4. Fill duel-nc.md 6.9 / 7.7 with numbers; land-drop inference arm (design 7.6, cheap: snapshot hand numbers on a missed drop, factor ~0.1 per sample
   holding a snapshot land) not implemented; counter/sweeper need an importance/exposure measure first.
5. USER decision with numbers: K (1 vs 4), per-sample budget; nc_known default on (sound fix, report its A/B).
Scope left at one sample (justified 7.3): main 2 + main-1 SolveWithLookahead fallback (root shortcuts return unscored), breakpoint re-solves,
crossing/resolution searches, reveal choosers. Main 2 is the next site if K shows a gain.

## USER rulings (verbatim, as forwarded)
- "it seems to me that our sampling should align with the sampling we do for the library. So, in other words we sample all unknown cards at once a certain number of times in order to make our decisions."
- "How does one potential future make sense for our decision making? Doesn't that risk relying fully on one situation? So for example, if against a deck with sweepers you might sample a hand with none and assume you can go wide, but the real hand has sweepers. Probably the reason this hasn't caused that much trouble yet is because we knew the opponent's hand?"
- "we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts under uncertainty."
- "I mean granted assuming their library could also cause some issues, but assuming the hand is even worse." (coordinator: stratify/antithetic on the hand, unbiased, never "assume the worst")
- "We should probably still sample the library somewhat, but if we are already doing hands we could just do the library at the same time." (joint sample; stratification on the hand only; library sampled within each sample)
- "The only tricky thing that a real player does that I'm not sure we can fully include is the idea of "if they had this they would have played it previously". That is usually to see with lands when none were played and sometimes with counterspells or something of that nature. Also note that what we see from discard or other things that reveal the opponents hand should be remembered and not resampled."
- "The didn't counter case would be more often for if you played something important (rather than insignificant) and they could have payed a certain counterspell (say a 2-mana one) and chose to waste the mana instead. You don't know so much when they spend it on something else and even then it would only apply to the cards they held at the time. I agree, even then, that it should be a weighting against certain cards rather than a full dismissal of them. There is a similar case for sweepers. It wouldn't be expected to hold them back in the face of a large board, particularly with multiple. If they held it back, it usually means they don't have another for after. This inspires less confidence than the counterspell case, though. Usually wasting your counterspell mana (rather than casting the counterspell) is only worth it if you prevent them from casting something important. (i.e. they hold back their spell to avoid your counterspell) So what that means if that if you tapped out for something relevant and they didn't counter and didn't spend their mana in some other way they probably couldn't counter it."
- "What I meant more was holding a sweeper to wait for more creatures to drop is not usually a good idea if you have 2. So, if they held back it gives some evidence to the one they cast being the only one they had." (replaces "swept and kept going")
- "Particularly if holding back puts their life total at risk by waiting."
- "i.e. If they have to risk lethal lines from your aggressive deck (say though lord pumps) that makes it very unlikely they have another." (cost of a wait = lethal EXPOSURE from the engine's forecast of max damage, not only damage taken)
Coordinator conditions (counter evidence): important spell (engine valuation), caster tapped out, opponent had right untapped mana for a deck counter,
mana went unused; only cards held then; down-weight never remove. Missed land drop = first/strongest case. All = likelihood weights on the K samples.
