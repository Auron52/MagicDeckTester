# duel-telepathy handoff (2026-12-12 ~00:20 UTC; agent stopped at ~340K on the parent's order)

## Branches
- wip/duel-nck-rebased = wip/duel-nc-k (f13f76fa1 + a4007c066) rebased onto origin/feature/control-mode bef329436:
  2ee0e2a3e (nck) + 118333fb3 (nck handoff). PUSHED. Pure rebase. NOT YET BUILT (queued, see below).
  Worktree .claude/worktrees/duel-telepathy is checked out on it (clean) -- the queued build reads THIS tree: do not edit it
  until S/buildR.DONE exists.
- wip/duel-telepathy = wip/duel-nck-rebased + one commit (Telepathy + agreement metric + wire fix), made with git plumbing
  from the edited copies in S/edit/ (identical content). NEVER COMPILED. PUSHED.
  To work on it: after buildR.DONE, `git -C <wt> checkout wip/duel-telepathy` (incremental build in the same build dir:
  only duel/*, BatchRunner, CardDatabase.cpp, tests recompile; no core header was touched on purpose).

## Rebase conflicts and resolution
- CMakeLists.txt: test list -- kept both (test_duel_wire/proc from tip, test_duel_nck from nck).
- src/duel/DuelChannel.cpp Determinise: tip added NcPublicHandStamps (c12: hand-naming stamps -> counts) inside the NC
  branch; nck split Determinise into DeterminiseSample (known cards kept, K stratified samples). Merged = nck structure +
  hidden_nums filled from the hidden pool (known hand cards and the known top excluded) + NcPublicHandStamps called at the
  end of the NC path, with a new `first_sampled` arg (= keep.size()): the held-since-main-1 bits go to the first SAMPLED
  hand cards (after the known ones), not hand[0..]. With nothing known, first_sampled = 0 = tip's behaviour.
- DuelRunner.cpp / .h, BatchRunner.cpp, DuelChannel.h auto-merged.
- Integration gaps for the nck landing (NOT fixed in the pure rebase):
  * the split driver (DuelSplit.inc: its own MakeForecast ~791/1180 and RunDuelTurn ~2310) has no K>1 sample forecasts and
    never sets nck::t_k -> viewer-proc duels run K=1 whatever nc_k says ("viewer must act the same as normal play").
  * Card::m_public_known was not on the duel wire (the size guard cannot see a padding member). FIXED on wip/duel-telepathy
    (DuelWire.cpp CardToJson/FromJson "public_known") -- the landing should take that hunk.

## Gates chain (detached, ppid 1): S/gatesR.sh PID 3654636, log S/gatesR.log, marker S/gatesR.DONE
S = /workspaces/MagicDeckTester/build/scratch/duel/telepathy. Lane jobs (2 slots each), queued behind other agents' lane jobs:
1. tip smoke (nc_known off manifest nck/smoke_known_off.json) with S/bin_tip/mtg (= build/wt/duel-viewer-proc-c11 Release,
   src tree 7bb7afa8 == bef329436:src, clean, binary newer than all src) -> S/tip_off/
2. ./build.sh in the worktree -> S/buildR.log, S/buildR.DONE (rc), bins copied to S/binR/
3. units -> S/unitsR.log/.DONE; smoke K=1 nc_known=off -> S/smokeR_off (MUST equal tip_off); identity -> S/identR
   (MUST be 23/23 vs build/scratch/duel/nc/landid); smoke nc_known=on (c11 smoke manifest) -> S/smokeR_on.
4. S/gatesR_result.txt, then S/gatesR.DONE.
If gates pass: wip/duel-nck-rebased is the nck landing candidate (+ the wire hunk + a DuelSplit K wiring decision).

## Telepathy (on wip/duel-telepathy; design text = docs/design/duel-nc.md 7.8)
- Oracle (Scryfall): Telepathy {U} Enchantment "Your opponents play with their hands revealed." cards.json entry appended
  (template custom, param opponents_play_with_hands_revealed). Loader -> side table src/cards/RevealedHands.h
  (revealed_hands::RevealsOpponentHands/Note/Any; implemented at the end of CardDatabase.cpp) -- deliberately not a
  CardParams field (CardDatabase.h is in every PCH; the duel NC model is the only reader). analyze_deck.py gap check added.
- duel::HandRevealed(s,p) / MarkRevealedHand(s,p) (DuelChannel.cpp, next to HiddenLibrary). Under t_nc_known:
  DeterminiseSample keeps a revealed hand whole (in order) in every sample; HiddenLibrary excludes known hand cards
  (revealed, m_public_known, staged) from the library pool (this also changes nc_known=on for public cards w/o Telepathy).
  RunDuel marks X's revealed hand at its turn start (after Project) and after RunDuelTurn (if X.cfg->nc).
- Manifest duel "start_perms" / "a_start_perms" / "b_start_perms" (names validated in BatchRunner; SideConfig::start_perms;
  AddStartPermanents in begin() after PrepareDuelState, numbers 900+, controller 0, no cast). In-process only.
- Unit tests: test/unit/test_duel_telepathy.cpp (registered in CMakeLists): static read for card + projection; revealed
  hand kept in every K sample, library sampled; nc_known off / no Telepathy resample; memory after it leaves; HiddenLibrary.
- Rules review done against mtg-rules skill (static ability, CR 400.2/611.3a; no game action). Note: under EE's
  Opalescence a Telepathy is a 1/1 creature (real rules) -- a confound between the TP and NO arms, not a bug.

## Agreement metric (log only, MTG_DUEL_AGREE=1, needs --game-trace-dir)
- FovScore::x_line (DuelChannel.h; not in the order; Add keeps det 0's). FovForecast uses a full xlg when on and stores
  the x0 ply's CAST_SPELL/PLAY_LAND lines (AgreeLines). AgreeNote at NoteFovWindow (fov windows) and GenericWindow.
- Real side: AgreeObserve chained in front of ReplayRec::OnLog on each side's logger -> Side::acts (turn, "TYPE card").
- AgreeProbe: at X's draw-step window (t_window now also installed when the metric is on; GenericWindow returns at the
  mask check otherwise) -- NcModelOf(X) played to end of turn by a copy of X's engine at X's PlayBudgetMs, blind
  (blind_salt=1), with X's duel switches (t_lookahead incl. X's dev forecast, land/fetch/gift/Devil flags) copied onto
  the pooled scratch thread and restored after. One record per X turn (windows alone are ~1.5 per duel).
- After RunDuelTurn: one "[agree] job= gi= round= active= turn= window= chose= first= seq= npred= nreal= pred=[..] real=[..]"
  line per record. Report: python3 S/agree_report.py TP=<err> NO=<err> [--dis TP].
- Runs prepared, NOT started: S/runs/agree.json (18 TP__ jobs with start_perms ["Telepathy"] + 18 NO__ twins; decks
  cyclone/boars/merfolk/dragons/giants/creature_giving x3 from the nck ab manifest; cheap: 24-45 s CPU per duel + probes).
  Run with the worktree's cards.json (has Telepathy): MTG_DUEL_AGREE=1 box_lane --slots 2 -- env -C <wt> <bin> --batch
  S/runs/agree.json --threads 2 --cards-json <wt>/src/cards/data/cards.json --game-log-dir S/runs/agree
  --game-trace-dir S/runs/agree_tr. Log-only check: S/runs/no_only.json with MTG_DUEL_AGREE=0 (no trace) must give
  identical .wins to the NO__ jobs above. Also re-run identity 23/23 + K=1 nc_known=off smoke on the telepathy binary.

## Remaining, in order
1. Wait S/buildR.DONE / S/gatesR.DONE; check gatesR_result.txt (identity 23/23, smokeR_off == tip_off, units pass).
2. checkout wip/duel-telepathy in the worktree, build (lane, 2 slots), fix compile errors, units (test_duel_telepathy).
3. Gates on the telepathy binary: identity 23/23, K=1 nc_known=off smoke == tip_off; AGREE=0 vs 1 byte-identity.
4. Agreement runs (TP vs NO), report; root-cause every TP disagreement not explained by private library knowledge
   (known tops after Ponder/Brainstorm/scry), blind-search draws, or blocks. Fill duel-nc.md 7.8 with numbers.

## USER rulings (verbatim)
- "Q6: I assume this is correct, since the two have different information? They cannot fully simulate the same lines as a result, though they should match when all information is known. A good test could be for both players start with a copy of Telepahthy out. (which makes the opponents hand be visible) In that case, they should have close to the same information. (except for topdecks after casting cards like ponder."
- "what we see from discard or other things that reveal the opponents hand should be remembered and not resampled"
- "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts under uncertainty."
- "We do need the duel-viewer to act the same as normal play."
- No greedy pick inside the search window; pass is always offered; completeness at large budget.
- "The last item should not be a question yet." (K / per-sample budget: not a question until the nck A/B is analysed)
