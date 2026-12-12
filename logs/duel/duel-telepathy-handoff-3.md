# duel-telepathy handoff 3 (2026-12-12 ~17:20 UTC; agent stopped at ~283K on the parent's order)

Predecessor handoffs: logs/duel/duel-telepathy-handoff.md (1); handoff 2 was never written: agent #2 handed off with a
brief, not a file. Design text and measurements: docs/design/duel-nc.md 7.8 + 7.8.1 (filled in, commit 587e7beca).
S = /workspaces/MagicDeckTester/build/scratch/duel/telepathy. Worktree: /workspaces/MagicDeckTester/.claude/worktrees/duel-telepathy
(branch wip/duel-telepathy, clean, PUSHED at 587e7beca). Binary under test: S/binT3/ (= content of d92a9173f; HEAD.txt).

## Done (commits on wip/duel-telepathy, all pushed)
- 2ee0e2a3e + 118333fb3: nck (from wip/duel-nck-rebased; gated by agent #2: units, identity 23/23, K=1 nc_known=off smoke
  21/21 == tip, nc_known=on 20/21 with only B9__elementals__e004_g15 moving).
- afd6e7c7f: Telepathy + start_perms fixture + agreement metric v1 + m_public_known on the duel wire. It compiled cleanly on
  the first build.
- a728f8aad: FIX. The other side's PROJECTION is named "Telepathy (opp)", and the first version read the bare name only,
  so HandRevealed was false in every real duel state. revealed_hands::Note now records both names. The unit test builds
  the projection through duel::Snapshot.
- 311f0d55d: agreement metric v2 (log only). Adds an ORACLE probe (X's engine on X's real state), the fields
  rev/hu/hm/kt, "PHASE TYPE card" lines with draws, a cut at the next DRAW phase (Emrakul extra turns) and
  scripts/duel_agree_report.py.
- d92a9173f: FIX. A revealed hand is now marked at every window of the owner's turn, not only at the turn start and end.
  Before this, EE's Calming Verse on the other side's Telepathy made it forget EE's draw-step card. The window hook is
  installed while the hand is revealed; it returns false when Y has no window mask.
- 587e7beca: duel-nc.md 7.8 + 7.8.1 measurement; the report script selects arms by job-name prefix.

## Which commits depend on nck (for landing on top of wip/duel-nck-land)
- afd6e7c7f: the DeterminiseSample / HiddenLibrary hunks (DuelChannel.cpp) need nck: DeterminiseSample, t_nc_known
  and keep/hidden_hand all come from nck. The DuelWire.cpp public_known hunk is taken separately by the landing agent,
  so drop it or expect it to be a no-op. Everything else in it is independent of nck except the context lines: the
  RunDuel hunks sit next to nck::t_k, and the BatchRunner hunks next to nc_k.
- a728f8aad, 311f0d55d, d92a9173f, 587e7beca: no nck API, but their textual context is nck-era DuelRunner.cpp
  (nck::t_k lines), so they rebase cleanly only onto a tree with nck.
- Conclusion: rebase the 5 telepathy commits (afd6e7c7f..587e7beca) onto wip/duel-nck-land after it lands. Not before.

## Gates on S/binT3 (final content)
- units 4674/4674 pass (S/unitsT3.log), including test_duel_telepathy (4 cases).
- MTG_DUEL_AGREE=0 (no trace) vs =1 (trace), NO__ jobs: 18/18 .wins identical (S/runs/noonlyT3 vs S/runs/agreeT3).
- binT (= a728f8aad, metric v1) K=1 nc_known=off smoke vs tip_off: 21/21 identical (S/smokeT_off).
- STILL RUNNING: identity 23 on binT3 and the K=1 nc_known=off smoke on binT3 (see below).

## Agreement results (S/runs/agreeT3; full table in duel-nc.md 7.8.1)
- Probe "model seq" (Y's model of X played X's exact rest of turn): TP 163/214 (76%), NO 11/216 (5%). First action: TP
  89%, NO 20%. With the hand fully known (rev=1, hm=0): 157/174 (90%), and 154/167 (92%) when X also has no private
  known top.
- Per active side: TP EE 71/106 (67%), opponents 92/108 (85%); NO 2/109, 9/107.
- ORACLE = real: 214/214 TP and 215/216 NO. The one NO miss is Cyclone's Remand response, which the probe does not
  model. The probe machinery therefore replays X exactly, and every model-vs-real mismatch comes from INFORMATION ONLY.
- The 51 TP disagreements, all explained:
  - 34 info:hand. Telepathy was gone: EE removes the opponent's Telepathy in 12/18 TP duels (destroyed 6, pitched FoV 3,
    Wave 3), and Giants destroyed EE's once.
  - 10 info:draw: in-turn draws.
  - 4 info:top: Ponder / Brainstorm known tops.
  - 3 info:other, each root-caused by hand to private library information: the Unpredictable Cyclone exile-until
    reveal; Silvergill Adept's enters-draw (no DRAW log line); a London-mulligan bottom (Creature Giving e003_g04n).
- Windows: only 4 informative records per arm. In TP, 1 agrees and 1 is a hidden hand. The 2 Merfolk records have the
  full hand known; the window scorer is a cheaper engine by design (FovForecastMs ~20 ms vs the 100 ms turn budget, not
  blind, no lookahead). A diagnostic is running (below).
- Found, not fixed: etb_self_draw (Silvergill Adept) logs no DRAW action. Fixing it moves the play digest, so GT would
  churn for decks that run such creatures.

## Running jobs (all detached; mine; small-job lane)
- S/gatesT3.sh, PID 3846374. It is now in its smoke step: S/smokeT3_off, lane PID 3930567, mtg PID 3930804, writes
  S/smokeT3_off/DONE. It then writes S/gatesT3_result.txt and the marker S/gatesT3.DONE. Its own identity step was
  killed (memory-blocked at cap 8), so the result file's identT3 line reads "missing" or the moved dir: ignore it and use
  identT3b.
- Identity on binT3 at cap 5: lane PID 3930582 (bash -c 3930580). Output S/identT3b, marker S/identT3b/DONE. Compare it
  against /workspaces/MagicDeckTester/build/scratch/duel/nc/landid (MUST be 23/23; the compare snippet is in
  S/gatesT3.sh).
- Window-scorer diagnostic: MTG_FOV_FC_MS=100 MTG_DUEL_AGREE=1 on the 2 Merfolk TP jobs (S/runs/fcms.json). Lane PID
  3930936 (bash -c 3930935). Output S/runs/fcms100 (batch.err, tr/), marker S/runs/fcms100/DONE.
- My waiter shell (bpb5ndjhc) dies with me; the next agent arms its own.

## Remaining, in order
1. When S/identT3b/DONE and S/smokeT3_off/DONE exist, check that identity is 23/23 vs nc/landid and that smokeT3_off ==
   S/tip_off (21/21).
2. When S/runs/fcms100/DONE exists, run
   `python3 <wt>/scripts/duel_agree_report.py TP=S/runs/fcms100/batch.err@S/runs/fcms100/tr` and read the window
   records. If the full-hand Merfolk window records agree at the 100 ms scorer price, the mismatch is the scorer's price
   (a USER-owned setting; K and per-sample budget are "not a question yet"). Otherwise root-cause it. Replace the
   DIAGNOSTIC_FCMS placeholder line in duel-nc.md 7.8.1 with the result, then commit and push wip/duel-telepathy.
3. Optional, log only: add kb (Library::BottomPlaced) to the [agree] line so mulligan-bottom knowledge is classified
   automatically.
4. Report to the parent: gates, the table, the classes, the fixes (a728f8aad, d92a9173f), and the landing note above.

## USER rulings (verbatim)
- "Q6: I assume this is correct, since the two have different information? They cannot fully simulate the same lines as a result, though they should match when all information is known. A good test could be for both players start with a copy of Telepahthy out. (which makes the opponents hand be visible) In that case, they should have close to the same information. (except for topdecks after casting cards like ponder."
- "Also note that what we see from discard or other things that reveal the opponents hand should be remembered and not resampled."
- "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts under uncertainty."
- "We do need the duel-viewer to act the same as normal play."
- "Delete, don't lever."
- K / per-sample budget: "The last item should not be a question yet." (not a question until the nck A/B is analysed)
- No greedy pick inside the search window; pass is always offered; completeness at large budget.

## Hard rules from the brief
Never push feature/control-mode or phase-1-2-deck-analyzer. Use the lane only (at most 2 slots per job). No `timeout`.
No `cd X &&`. No rm on variable paths. Never edit a running script in place. references/ is commit-only. Hand off at
~250K tokens.
