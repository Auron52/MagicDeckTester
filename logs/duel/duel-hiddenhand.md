# Duel hidden hand: targeted discard in the duel (wip/duel-hiddenhand)

Owner: duel-hiddenhand agent, 2026-12-28. Base: origin/wip/ctl-int10 d49baa564 (same tree as the int10 landing of
feature/control-mode). Sources: `docs/design/analysis-8 Rack.md` G1 / G7 / section 6 S2 (origin/wip/ctl-8rack-plan),
`logs/control-decks/8rack-integration-plan.md` R8-A / R8-B (origin/wip/ctl-8rack-cards).

## 1. The gap (confirmed at d49baa564)

Targeted discard does nothing in the duel. The chain:

1. `duel::PrepareDuelState` clears the opponent's hand in a side's own state (`src/duel/DuelChannel.cpp:4309-4314`).
2. The only route that puts it back is the W3-LDF zone view (`FillZoneView` -> `Project`, `DuelChannel.cpp:907-940`,
   `DuelZoneWire.cpp:131-166`), and it is armed per card by `ZoneReadsOf` (`DuelZoneWire.cpp:89-104`). No P20 card is
   in it (the P20 line is written out as a comment, `DuelZoneWire.cpp:72-77`); only The Stone Brain reads the hand.
3. So in a duel side's state `players[1].hand` is EMPTY, and the P20 post-pass (`TurnSolver.cpp:63622-63662`,
   `oppdiscard::ExpandTargetedDiscardCast`, `OpponentDiscard.h:372-440`) offers no opponent variant: an empty target hand
   is the "sound no-op fold". Thoughtseize / Inquisition / Hymn are never cast at the opponent; Mind Twist gets no X
   (`RandomXCandidates` returns nothing at hand 0); Syphon Mind's base cast is dropped (`OpponentsHoldCards` false).
   It is documented as deferred: `OpponentDiscard.h:31-36` "DUEL (W3, DEFERRED)".
4. Even with the hand present, four more defects stood behind it:
   * (a) **The pick was a greedy executor fallback.** `ResolveTargetedDiscard` (`OpponentDiscard.h:282-286`) takes the
     provider's first name when the plan's pin is not in the hand at resolution. In a duel the pin is planned on a SAMPLE
     of the hand, so the real resolution would almost always fall back (a no-greedy violation), and it never opened
     `RealHandScope`, so the discard would have hit the SAMPLE (the `LDF-HAND-UNSCOPED` gap), never the owner's real card.
   * (b) **The K-sample root key carried the pick** (`nck::RootKey`, `src/ai/NcK.h`, `>` + tutor_target). A pick names a
     card only some samples hold, so the candidate was "absent" on the others and dropped (the 6.9 defect shape), and
     the no-op fold dropped Inquisition on any sample whose hand had no eligible card: casting into a hand you have not
     seen is legal and a whiff is a real outcome.
   * (c) **The discard was worth nothing to the lookahead.** The opponent's development is the forecast, played on ITS
     OWN determinisation of the hand before our turn (`MakeForecast` / `PlayForecast` / `DeterminiseSample`,
     `DuelRunner.cpp:4147-4166`); the zone view's sampled hand (`DealCanonical`) was an independent sample. A card our
     line discarded was not removed from the forecast (no hand counterfactual: `ForecastAlt` / `ForecastRemovalAlt`
     cover permanents only), and may not even have been in the forecast's hand. So a discard cost the card, mana and
     life and bought nothing: the search would rightly never cast it.
   * (d) **The sampler ignored mulligans** (the zone view's `DealCanonical` is uniform). The keep-conditioned sampler
     (`nckeep::ConditionedHand`, `MTG_DUEL_NC_KEEPCOND`, default OFF pending its own A/B `4x-nckeep`) runs only inside
     `DeterminiseSample` (the forecast).
   * (e) **Owner-choice discard** (Syphon Mind) took `hand[0]` of the sample in a duel state (`CleanupShedIndex` only
     runs with `opponent_library_dealt`, false in a duel), and the executor never told the owner (`RecordOwnerDiscard`
     had no caller), so the real owner never discarded.

Repro (unit, `test/unit/test_duel_hiddenhand.cpp`): `ZoneReadsOf(Thoughtseize)` had no hand bit, and a duel state with
no zone hand gets no Thoughtseize variant from the post-pass (the before-picture; the same test then stamps the hand and
sees one variant per eligible name).

## 2. Design

The principle: in every sampled world the opponent's hand the search acts on IS the hand the forecast plays, a discard
replays the forecast without that card, and the real resolution re-solves the pick on the real revealed hand.

* **H1 (`MTG_DUEL_HIDDEN_HAND`, DEFAULT ON, completeness).** `ZoneReadsOf` adds `kZoneHand` for every P20 card
  (`oppdiscard::IsOpponentDiscardCard`): the side's state gets the opponent's hand COUNT (public) and a sample of its
  unknown cards, the revealed cards pinned (`m_public_known`). Gated per list, so every duel whose lists hold no such
  card is byte-identical.
* **H2 (forecast-aligned hand, same flag).** `MakeForecast` records the forecast's determinised hand (after
  `DeterminiseSample`, so it is keep-conditioned exactly when the forecast is). The side's real state at turn start
  (sample 0) and every K view (`ResampleOpponentHidden`, sample k, reading forecast k installed by `InstallNcKSample`
  just before) take THAT hand: known cards kept, the rest of the hidden multiset to the library. Mulligan-awareness and
  revealed-card tracking are therefore the forecast's own (`MTG_DUEL_NC_KEEPCOND`, `MTG_DUEL_NC_REVEALFIX`). A hand that
  cannot be matched falls back to the old deal.
* **H3 (`MTG_DUEL_HAND_CF`, DEFAULT ON, modelling fix): the hand counterfactual (FC-DISCARD).** `RemovalCounterfactual`
  also fires when a line's opponent hand differs from the forecast's recorded hand: the cards that left it (discarded:
  graveyard; exiled) and the cards in it the forecast did not deal (a revealed real hand) join the removal set as hand
  entries. The maker replays the SAME forecast (same frozen state, engine copy, seed, sample: common random numbers) with
  the hand edited AFTER the determinisation (the discarded cards to the graveyard, the revealed cards pulled from the
  library into the hand, displaced dealt cards back to the library). Lazy and set-keyed, as the land counterfactual.
* **H4 (pick-free root key, same flag as H1).** `nck::RootKey` omits a reveal-pick pin aimed at the opponent: "cast
  Thoughtseize at the opponent" is ONE root decision; inside each sample the search still branches over that sample's
  eligible names (a max inside the chance node, duel-control-response-architecture.md 3.7). Duel receiver states also
  offer the unpinned WHIFF cast when the sampled hand holds nothing eligible but its count is not 0, so the candidate
  is playable on every sample (completeness).
* **H5 (`MTG_DUEL_DISCARD_RESOLVE`, DEFAULT ON, no-greedy fix): the real resolution.** In a duel side's executor the
  targeted resolver opens `RealHandScope` (revealed for reveal-and-pick, not for random), so the discard reaches the
  owner (Discard / RevealHand messages). The pick is RE-SOLVED on the revealed real hand by the executor's own search
  (`AIEngine::BlindChooseOutcome` machinery, a duel resolution chooser installed by `RunDuelTurn` for every engine side;
  blinded only under nc): each eligible name is applied on a copy, the copy's forecast is H3's replay on the real hand
  minus that card, the executor's search values it; ties go to the provider's order. The plan's pin is only the order
  hint. Without a chooser (depth 0 / rollout: the permitted greedy) the pin, then the provider's first, as before.
* **H6 (owner-choice and random).** Random (Hymn, Mind Twist): in a sampled world the seeded random draw over that
  world's hand is the sampled outcome; at the real resolution the draw is over the real hand (`RealHandScope`, not
  revealed: what stays is resampled). Owner choice (Syphon Mind): in our worlds the OPPONENT picks by the generic
  non-cleanup discard ranking with the discarder as active player (`ChooseNonCleanupDiscardIndex`), never `hand[0]`;
  in the real game the executor records `RecordOwnerDiscard` so the owner discards in its own process (`DiscardOwner`,
  still the owner's provider order: named gap LDF-OWNER-DISCARD, G7).
* **Goldfish: untouched.** Every change is gated on the duel receiver stamp (`kZoneRecvHand`), the duel's real-hand
  scope, a duel-only chooser pointer, or `nck` (K > 1 only in a duel). The goldfish opponent's discard path
  (`opponentdeck::CleanupShedIndex`, the dealt passive hand) is not reached by any new branch.

Not in scope (named): FC-HAND (the forecast's per-turn hand count; no consumer until The Rack lands, R8-D); the owner
SEARCHING its own discard choice (G7, LDF-OWNER-DISCARD); the opponent's own provider for its choice in our worlds
(today the generic ranking); Raven's Crime / Wrench Mind / Liliana bodies (R8-B / R8-F, the cards agent).

## 3. Status

(filled in below as the work lands)

### 3.1 Status at handoff (2026-12-28, first agent)
* Code for H1-H6 written, plus unit tests `test/unit/test_duel_hiddenhand.cpp` (8 cases). NOT YET BUILT: burst `hh1`
  was queued behind three other bursts when the agent handed off (marker
  `build/scratch/duel/stage3_stack/burst_hh1.DONE`). No game has been run. See `logs/duel/duel-hiddenhand-handoff.md`.
* Switches: `MTG_DUEL_HIDDEN_HAND` (DEFAULT ON: H1 zone line, H2 alignment, H4 pick-free key + whiff),
  `MTG_DUEL_HAND_CF` (DEFAULT ON: H3), `MTG_DUEL_DISCARD_RESOLVE` (DEFAULT ON: H5 chooser). All completeness / modelling
  fixes, so default ON; nothing lossy was added.
* Conflict to expect: `wip/duel-rootkey` (ed0e622d9) rewrites `nck::RootKey`. Keep its tokens and re-apply H4's
  opponent-pick rule on the tutor_target token (and the whiff = same key).

### 3.2 Second agent (2026-12-28): review by reading, fixes, A/B jobs (NOT built, NOT run)
USER 2026-12-28: *"Ideally if we do some CPU work it would be on a combined branch. (at the end)"*. The parent cancelled
burst `hh1` before it started (`burst_hh1.DONE` = `build=cancelled test=cancelled`), so nothing here is compiled. The
committed H1-H6 code and the unit tests were reviewed by reading (symbols, signatures, includes, namespaces, the stamp
and real-hand plumbing in DuelZoneWire.cpp / DuelChannel.cpp / DuelProc.cpp ImportScratch). Fixes in this commit:
* **H5 no-win plateau (behaviour; the real defect found).** `AIEngine::BlindValueFrom`'s pre-combat path (EvalLa off,
  the default) values a candidate with `FullSearchLineHybrid` and returns `tb = 0`, so on the duel's no-win plateau
  (most duel decisions) every Thoughtseize/Inquisition pick tied at "no win" and option 0 (the plan's pin, else the
  provider's first) won: a searched-in-name, order-hint-in-fact pick. Now the duel pick chooser sets
  `blindsearch::t_nowin_tiebreak` and a no-win candidate is graded by the same no-win fallback TakeTurn uses
  (`SolveWithLookahead` on a fresh decision budget, `LastCommittedTieBreak`). Scoped to the duel pick only: the goldfish /
  nc blind choosers are unchanged. (Its objective is still the duel search's own: win turn, then the graded no-win leaf.
  When MTG_DUEL_WINPROB lands as the duel objective, this chooser should read the same win-probability value.)
* **H6 viewer prompt.** `ChooseNonCleanupDiscardIndex` consults `g_play_discard_chooser`; on a human caster's real state
  the Syphon Mind model call would have asked the HUMAN to pick from the opponent's SAMPLED hand. The prompt is held off
  for that model call (the real owner discards in its own process via RecordOwnerDiscard).
* **H4 root key.** The whiff test read `a.def` (enumeration scratch, may be null on a stored plan action): now
  `ActionCastDef(a)`, so the whiff and the picks always share `>@hand`.
* **Gating.** The resolver's real-hand scope opens only on a receiver state and with MTG_DUEL_HIDDEN_HAND on (no
  allocation per goldfish/rollout resolution; `=0` is the exact pre-route resolver, Stone Brain lists included).
  `MakeForecast` records `det_hand` (and so builds the hand-counterfactual maker) only when the other side reads Y's hand
  (`Y.st.duel_send_zones & kZoneHand`, set by ArmCrossSide in both routes): every duel without a hand reader builds the
  forecast it did before.
* `DuelRunner.cpp`: the OpponentDiscard.h include moved out of the `__has_include(OpponentChoice.h)` block.

Notes from the review (no change made):
* **Stone Brain lists move too.** H2/H3 key on the receiver stamp `kZoneRecvHand`, which The Stone Brain already set, so
  its duels now align the sampled hand to the forecast and replay the forecast after a hand exile (correct, but a move).
* **Leaf-burn term** (`DuelChannel.cpp` ~2058) reads `opp.hand.size()`; with a hand reader it now sees the real count.
* **Bottom bias.** A displaced/aligned card is put back with `Library::push_back` (bottom; as ResampleOpponentHidden and
  RealHandScope already do), so in a forecast replay it cannot be drawn within the horizon. Common random numbers keep the
  draws comparable; noted, not changed.
* **H3 edge.** A dealt card that left the opponent's hand in our line for the battlefield (a flash response) reads as
  dest 7 (back to the library). Rare; noted.
* **H5 cost** (unmeasured): per real Thoughtseize/Inquisition with n >= 2 eligible names, n executor searches plus up to
  two forecast replays each (the hand-edited forecast 0; the no-win fallback re-reads the cached one). No K fan-out: the
  real revealed hand is fully known. H3 elsewhere: one replay per distinct hand-edit set per forecast (cached), i.e. after a
  discard roughly one per K sample for the rest of that turn.
* Swamps / Crucible have no profile; the sanity / A/B manifests omit it for side A (untested that the runner accepts it).
* `RCS` goldfish at d3 b10 (`GF_rcs_d3`, BASE binary mtg.base = int10) ran one game > 2 h before I stopped the run:
  pre-existing, unrelated to this branch; worth a look by whoever owns RCS.

Base-arm data kept (old binary, before the stop): `build/scratch/hiddenhand/hh_base/` (4 of 5 sanity duels done:
Swamps vs Stompy/EE/Cyclone, Crucible vs Merfolk; Crucible vs MBurn killed) and `build/scratch/hiddenhand/gf/base/`
(goldfish identity, Crucible + Esper done: digests 18774ec540b7aee0 / e08eeb2f3fb9ca4b; Swamps/RCS/Stompy incomplete).

A/B jobs written (pending): `build/scratch/bigq/jobs/2050-hiddenhand_{off,on}.job.pending`; report
`build/scratch/bigq/hiddenhand_on/report.py`. They need the COMBINED branch's binary copied to
`build/scratch/bigq/hiddenhand_{off,on}/mtg.kab` (identical bytes) and `env -C` / `--cards-json` repointed at that tree.

Validation owed on the combined branch (in order): compile + `mtg-test` (incl. test_duel_hiddenhand.cpp, 8 cases);
goldfish identity old vs new on Swamps / RCS / Esper / Crucible / Stompy d3 b10 (`build/scratch/hiddenhand/gf/`
manifest + run_gf.sh; digests must match); the 5 duel sanity games (`build/scratch/hiddenhand/run_arm.sh`, with
`MTG_BLIND_TRACE=1` for `[blind-outcome] ... duel_discard_pick`), read decision by decision; then the 2050 A/B.
