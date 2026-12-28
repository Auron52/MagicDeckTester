# Handoff: duel fetch target, second case (S7__Cyclone__Merfolk__00 seq 43-44)

Written by the duel-fetchfix agent at the 250K context trigger. INFERENCE ONLY: no builds, no engine runs, no cmake.
`g++ -fsyntax-only` on single files is OK. Prefix git with `-c gc.auto=0 -c maintenance.auto=false`. Never merge, and
push only wip/* branches. Never touch references/ or the primary checkout's working tree. No `timeout`, no `cd X && ...`,
no `pgrep -f` / `pkill -f`. When you pass ~250K tokens, write a handoff and stop.

## Done

- First fix: `wip/duel-fetchfix` 24c65653b. It is on `wip/ctl-int11` as **10851367a** (built as int11g 8717f760e, in the
  set7 binary). It adds the untapped axis to `RuledFetchPrune` (src/ai/duel/DuelProviders.cpp), the WP21 rule (c) and
  the rule (b) fallback. The full write-up is `logs/duel/fetch-target-fix.md`.
- That fix covers ONLY the **crack-on-play** route: `NarrowOnPlayFetch`, then `DuelFetchTargets`, then
  `RuledFetchPrune`. That route's candidate key carries the target (`land=Scalding Tarn>X`).

## The new case: it is NOT the crack-on-play path (answer (b))

Trace: build/scratch/duel/set7/trace/S7__Cyclone__Merfolk__00_gi9770_duel.json. Tools: build/scratch/set7tools/
{game,why}.py with `new`. Reviewer's notes: logs/duel/set7-review/Cyclone-Merfolk.md, row 43-44.

- State at r3 T3, A = Cyclone:
  - life 10;
  - battlefield: Steam Vents and Myriad Landscape (C), both untapped;
  - hand: Curator {2}{U}{U}, Emrakul, Island x2, Remand {1}{U}, Scalding Tarn, and Brainsurge {2}{U} (drawn this turn).
  - Hand has NO missing colour (U is already produced).
- seq 43 is PLAY_LAND Scalding Tarn. seq 44 is a separate **ABILITY** (the held Tarn is activated in the plan). Xander's
  Lounge enters tapped, and Brainsurge is never cast (A.json turn 3 has only those two actions).
- The NC-K vote played candidate 0, `{land=Scalding Tarn + 30:Scalding Tarn(x1) #am17 #sacsrc42 + 0:Brainsurge}`.
  Every world's root list has ~30 options under that SAME label, all `v=401` and all no-win.
- **So the target here comes from the in-plan land-search PIN (`Plan::land_search_pins`).** That pin is an index into
  `LandSearchPicksMemo`'s ordered pick list, fanned in TurnSolver.cpp ~117747-117830, "(1) In-plan pins". The base plan
  (empty pins) is pick 0, and the variants are the other picks.
- `RuledFetchPrune` is never consulted on this route, so 10851367a cannot affect it.
- `nck::RootKey` (src/ai/NcK.h ~134) has **no token for `land_search_pins`**, nor for `land_search_act_slot`. The
  ~30 pick variants therefore collapse into ONE candidate key. The vote then plays `cline[c]`, the line from the lowest
  world that proposed the key (AIEngine.cpp ~5421-5455, `take_line`). That is world 0's own committed plan, with
  whatever pin world 0's search picked on a no-win plateau where every option ties at v=401.

## Not yet established (the next agent's job, in order)

1. **Which pin did world 0's plan carry, and why the Lounge?** My estimate of the pick order for this state:
   - Cyclone's `LandSearchFetchPickOrder` is the plain `LandSearchPickOrder` (MTG_FETCH_PICKS_PLAIN). Lack is 0, so
     the list stays in the class order, sorted by name: Blood Crypt, Island, Mountain, Steam Vents, Watery Grave,
     Xander's Lounge.
   - `DuelBase::NeedReorder` then sorts by `LandNeedScore` (DuelProviders.cpp ~814). That score ignores enters-tapped,
     so Island, Steam Vents, Watery Grave and the Lounge tie on top.
   - On this estimate pick 0 is Island and the Lounge is pick 3. **Verify this.** In particular, check whether the
     unpinned in-plan activation resolves through the memo's pick 0 or through `PerformFetch` and `FetchCandidates`
     (Cyclone's `CycloneFetchTier` order). If it is the latter, the base plan's pick differs from the memo's pick 0:
     an index/route mismatch between the search and the executor.
2. **Does the search keep a plan whose Brainsurge is unaffordable?** With the Lounge (tapped) only Vents and Myriad are
   untapped, which is 2 mana for {2}{U}. Check two things:
   - whether the apply silently skips the failed cast and the plan survives with its enumeration-time `value`, so it
     ties at v=401 with the feasible pins on the no-win plateau;
   - whether the activation runs in the TRAILING pass after the casts. DecisionProviders.cpp ~27740 says an in-plan
     fetch activation runs after every cast unless `land_search_act_slot` positions it first. If so, "Tarn(x1) +
     Brainsurge" with the trailing slot never had the mana in ANY pin, so the activation-first twin is the one that
     matters.
3. **Candidate fixes (choose after 1-2):**
   - (i) Put the in-plan pins and act slot into `nck::RootKey` (`AppendActionAxes` / a plan-level token under
     `KeyAxesOn()`), so the vote scores each pick separately and cannot replay an arbitrary tie.
   - (ii) If infeasible casts survive the apply, drop or mark that plan (an engine soundness fix).
   - (iii) Make the pick ORDER tapped-aware on our turn: in `DuelLandPickOrder` / `LandNeedScore`, rank an untapped-
     capable pick above a surely-tapped one with equal need. That is an order only, so it is allowed. Under ties the
     first pin then is not the Lounge. This only mitigates; (i) or (ii) is the real fix.
   - Add a test in `test/unit/test_duel_landchoice.cpp` (or an NcK key test) for whichever fix is chosen.
4. Rebase `wip/duel-fetchfix` onto `origin/wip/ctl-int11` first (24c65653b is already there as 10851367a, so after the
   rebase it should drop out as already applied), fix, run the syntax check, then push `wip/duel-fetchfix`.

## USER rulings in force (verbatim)

- "Only heuristics in the provider are allowed to interfere with the search and there just to prune options."
- "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling."
- "When I say basics against burn I mean for fetch lands and even then it is not a hard prune as we need to fill in our
  colours... For regular non-basics you play them whenever it is convenient, taking advantage of cases where we don't
  need the mana in particular. (this is also a case where we may fetch nonbasics vs burn) In a deck with shock lands we
  may choose to be a bit cautious, but it would be rare to hold back on casting things to avoid the 2 damage. Either way
  the search can make the decision as to whether we should hold back to save the life as the damage should be taken
  exactly when we need to take it to play our spells."

## Open USER question (from the first fix)

Should WP21 rule (c) become a full dominance fold, with life and basic-ness as axes even when unpressured? The default
taken was no: only the untapped axis was restored.
