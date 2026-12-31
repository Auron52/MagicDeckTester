# prunes-cyc: Cyclone duel prunes (USER prune items 4, 5, 6, 12 of 2026-12-31)

Agent prunes-cyc, 2026-12-31. Branch `wip/prunes-cyc` off `origin/wip/s10fix-cyc2` (5e96676a06: s10fix-cyclone + the fetch
rule + the Ponder hint, on int13i). Inference only: no build, no unit-test run, no replay (none could confirm anything: the
set10 binary lacks this code). Every changed translation unit passes `g++ -fsyntax-only` with int13i-heldup's flags
(`logs/duel/prunes-cyc-syntax.sh <files>`, RC=0): DuelHold.cpp, OpponentResponses.cpp, CycloneDuel.cpp, InstantWindows.cpp,
DecisionProviders.cpp, test_prunes_cyc.cpp.

**Every lever is DEFAULT OFF.** They are lossy provider restrictions or USER-owned orders, so they need data (an A/B, plus d8
b0 / DPE on the slower games) and the USER's agreement before adoption. Each one only RESTRICTS or ORDERS options. The search
still branches over what remains, the idle pass is never touched, and human play is never narrowed. Each lever has a heurarm
per-job slot, appended at the enum tail of `src/ai/HeuristicArm.h` in this order: `DUEL_RETURN_COUNTER_TOP`,
`DUEL_CYC_PB_BUCKETS`, `DUEL_DELUGE_PRESSURE`, `CYCLONE_KEEP_LAST_CYCLONE`, `DUEL_INSTANT_WINDOWS`. When folding, keep the enum
and the name table in the same order: s10fix-counterhold also appends three slots.

| item | lever | kind | code |
|---|---|---|---|
| 1 Remand in forecasts | `MTG_DUEL_RETURN_COUNTER_TOP` | lossy restriction (cost) | `Walk::Events` / `Walk::ReturnCounterTarget` (DuelHold.cpp), `duel::hold::TopReturnCounterIndex` (DuelHold.h), `duelresp::Responder::ReturnCounterThreat` (DuelResponse.h) + `DuelBase` override, `opresp::ReturnCounterThreatScore` / `LethalFixedBurnAt` (OpponentResponses) |
| 2 put-back buckets | `MTG_DUEL_CYC_PB_BUCKETS`, `MTG_DUEL_DELUGE_PRESSURE` | USER-owned order | `CycloneBucketKeepNeedLive` + `CycloneProvider::DuelPutBackBuckets` (DecisionProviders), `CycloneDuel::ReadDelugePower` / `DuelPutBackBuckets` (CycloneDuel) |
| 3 last Cyclone | `MTG_CYCLONE_KEEP_LAST_CYCLONE` | lossy prune | `CycloneDropLastCycloneCycle`, called in `CycloneProvider::SearchedCycleSources` |
| 4 instant windows | `MTG_DUEL_INSTANT_WINDOWS` | lossy prune, SHARED category | `src/ai/duel/InstantWindows.{h,cpp}` (new); Cyclone: `CycloneInstantWindowFacts` / `CycloneInstantWindowCycleFilter` (DecisionProviders), `CycloneDuel::OffersCastNow` / `InstantWindowsLive` |

Unit tests: `test/unit/test_prunes_cyc.cpp` (registered in CMakeLists.txt). Written, NOT run.

---

## Item 1. Remand only at the top threat of each forecast turn

USER (verbatim): *"That makes sense, Even better if it costs a lot because they can replay cheap spells."*

**Where the cost is.** In the own-turn lookahead, each forecast cast is a searched reaction digit
(`Walk::Events`, pinned crossings). A counter that RETURNS its spell (Remand to hand, Memory Lapse to the top) switches the
line to the H5 counter counterfactual, which replays the whole forecast game with that strike (`ForecastCounterAlts`). It is
charged by P1 (`ChargeCtrReplay`). So each counterable cast of EE's turn opens one more forecast game. In s9slow-cyc
(S9__Cyclone__EE__01) counter replays were 26.3% of Cyclone's forecast units: 196 strikes, 145 of them in forecast turn 0.

**The prune.** Behind the lever, a returning counter that would read a replay (`src.ctr != nullptr && src.k >= 1`) is kept in
the menu ONLY at the turn's top-threat cast. At every other cast it is dropped. Pass, hard counters (Force of Will: no
replay, cheap), Vial puts, cycling and every other action stay at every point. The struck model without a replay is
untouched. The top is computed lazily, only when a returning counter actually appears in a menu. It is computed over the
whole forecast turn on one mirror (the menus' own board model) and computed again over the rest of a replay's turn after a
strike switches the line to that replay (so a second Remand can still hit the replay's recast threat).

**Threat ranking** (`opresp::ReturnCounterThreatScore`, provider side; read by `DuelBase::ReturnCounterThreat`):
1. lethal fixed burn at us: above everything;
2. otherwise mana value (printed + X), weight 8. This follows the USER's point: a returned cheap spell is just replayed;
3. ties broken by the owner's declared threat tier (0-5) of a permanent spell (the counterhold rule-2 read). Parallax Wave
   (MV 3, T1) beats an undeclared 3-drop, but never beats a 4-drop.

Ties go to the earliest cast. The search still branches: at the top cast, pass vs Remand is a digit as before.

**Expected effect.** On an EE turn casting Utopia Sprawl, Sterling Grove and Opalescence, only Opalescence keeps the Remand
digit, so 3 replay chains become 1. In S9__Cyclone__EE__01's r2-r8 most EE turns cast 2-3 counterable spells. The expected
cut is roughly half to two thirds of the counter-replay games (about 13-17% of Cyclone's forecast units in that game), plus
smaller react fans at the crossings. This is an estimate from the event counts, not a measurement. Lossy case: a Remand on a
cheaper key spell cast in the same turn as a costlier one (EE's first Sterling Grove beside a Wild Growth is fine; beside an
Opalescence it is not modelled).

**Merge point (s10fix-counterhold).** That branch's `MTG_DUEL_HOLD_PLAYOUT_THREAT` (unpinned rollout turns) picks from the same
`keep` list, so it inherits this restriction once both are folded: a returning counter is then spent only at the top threat,
which also bounds its replays. Its `opresp::PlayoutCounterWorthy` rule 1 is my `opresp::LethalFixedBurnAt` (fold the two).
Both branches add `struct StackEntry; class DecisionProvider;` forward declarations to OpponentResponses.h (harmless
duplicates) and a virtual to `duelresp::Responder` / an override to `DuelBase` beside the same anchor (an adjacent-text
conflict; keep both).

**Repro (the parent's build).** S9__Cyclone__EE__01 (`build/scratch/s9slow-cyc/r1/manifest.json`: seed 10410022, game_index
9821, duel seed 10400022), `MTG_DUEL_FC_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=4`, run with the lever at 0 and at 1. Expected: A's
counter-replay games in r3 / r4 (18 / 18 in the set9 replay) drop, the main and land counterfactual games are unchanged up to
the first decision that differs, and `[nc-k]` `extra_units` fall. For the decision, check whether any A decision changes in
r1-r4 (it may: a lossy prune).

**Unit tests:** `TopReturnCounterIndex` (empty, all -1, highest, ties earliest); the score (Fireblast > Bolt by mana value;
lethal Bolt at 3 life above Emrakul; the tier breaks a mana-value tie and never overturns it). The walk itself has no fixture
test (it needs a forecast fixture; the census `react_replayed` in the repro is the check).

## Item 2. Opponent-aware put-back buckets

USER (verbatim): *"We already should be using our discard bucketing, but modify it to work in 1v1. For example, we should
value Toxic Deluge if it is good against the opponent or board and build that into our heuristic."*

**What was already there (read from code).**
- The put-back (Brainstorm / Brainsurge JUNK pick), the Ponder ranking and the known-top rule read the keep-need TIERS of
  `CycloneGoOff`. They use the discard's bucket model (`CycloneBucketRankOf`) only under `MTG_CYCLONE_BUCKET_KEEPNEED`
  (DEFAULT OFF). So the put-back does NOT use the discard bucketing today, which is what the USER expected it to do.
- **Toxic Deluge is already opponent-aware in both models** (`MTG_DUEL_DELUGE_RANKS`, DEFAULT ON since USER Q13 2026-12-22):
  `CycloneDuel::ReadDelugePower` reads the opponent's committed creature board over its mana, plus the profile's bodies.
  **It does NOT fall against EE:** `OpponentProfile::creature_cards` counts the enchantments an in-deck Opalescence
  animates, so EE is read as a creature deck (LIVE). Under Opalescence the animated enchantments are on the board read
  (`is_animated`), up to TOP. A Deluge under Opalescence kills EE's animated Grove / Wave / Presence, which is exactly where
  it is good. I changed nothing there.
- **Remand:** s10fix-counterhold's `MTG_DUEL_CYC_REMAND_RANK` (DEFAULT OFF) lifts the first Remand (keep need 65, bucket tier
  92) against a list with at least 4 copies of MV 4+ or lock pieces. I reuse it and do not duplicate it.
- **Force-type cards:** the Cyclone list (`decks/Unpredictable Cyclone/*.cod`) holds no Force of Will and no other
  counterspell besides Remand, so there is nothing to rank. The bucket model's Remand rule keys on
  `counters_target_spell_to_hand`, not on the name.

**What I built.**
- `MTG_DUEL_CYC_PB_BUCKETS` (DEFAULT OFF): on a DUEL side (`CycloneDuel::DuelPutBackBuckets`; goldfish never), the keep needs
  come from the bucket model (`CycloneBucketKeepNeedLive` = `CycloneBucketKeepNeedOn()` or the duel lever, with
  `MTG_CYCLONE_BUCKET_DISCARD` on). The put-back search then runs over the bucketed candidates exactly as today
  (`CycJunkPick` / `PutBackCandidates` are unchanged; only the ranking they read changes). The bucket model carries the duel
  tiers: live/top Deluge, and the duel Remand once counterhold is folded. The cantrip-rank cache key gets the bucket word
  when this is live.
- `MTG_DUEL_DELUGE_PRESSURE` (DEFAULT OFF): against an opponent that pressures our life (`OpponentProfile::pressures_life`:
  Burn), the Deluge read also sums opposing creature combat power: LIVE from 1, TOP from 3. It only ever raises the level.
  Reason: every point of power is damage taken each turn, so a cheap-X wipe of a small board is worth a card there. Grim
  Lavamancer (MV 1 on 3 Mountains) read DEAD before. The constants are my calibration; the USER owns them.

**Expected change on the set10 put-back cases.**

| case | before | with the levers | which lever |
|---|---|---|---|
| S10__MBurn__Cyclone__01 seq 41 (Burn's r3 end step): Brainstorm put back Emrakul (top) + Deluge, Grim Lavamancer on Burn's board | Deluge DEAD (level 0: 1 MV over 3 lands; Burn has 7 creatures, not a creature deck) -> put back | Deluge LIVE (keep need 70, above selection 60 / other 50): it stays in hand, and the put-back takes the next-lowest card (the second Eldrazi or a surplus land) | `DUEL_DELUGE_PRESSURE` |
| S10__MBurn__Cyclone__01 seq 47 (r3): Ponder saw Deluge, LTP, Wraith and shuffled | Deluge dead in the scorer | Deluge counts as a live card in `ScoreTopDisposition`. The Ponder hint (s10fix-cyc2) already reads KEEP from the Wraith (250) | `DUEL_DELUGE_PRESSURE` (+ `DUEL_PONDER_HINT`) |
| R14__EE__Cyclone__02 (G4) seq 29-36 (r3): Brainstorm put back Remand + Cyclone vs EE | Remand keep need 30 (below every spell) | Remand 65 / tier 92 with counterhold's lever: kept over a surplus dig / Ponder, and a surplus card goes back instead | counterhold `DUEL_CYC_REMAND_RANK` (both models); `DUEL_CYC_PB_BUCKETS` makes the put-back read the same order as the discard |
| S10__Cyclone__Stompy__01 seq 48 (r4): cleanup discard of Remand vs Stompy | discard bucket tier 50 (goldfish) | tier 92 with counterhold's lever (Stompy's list: Natural Order, Craterhoof and the fatties at MV 4+). LTP or Brainsurge is discarded instead | counterhold `DUEL_CYC_REMAND_RANK` |

Exact picks depend on the whole hand, which the reviews list only partly. The rows give the direction, not a certainty.

**Unit tests:** the pressure read (Lavamancer: 0 -> 1 with the lever; a quiet profile stays 0; 3 power -> TOP; no creature
unchanged); the goldfish side never reads the duel lever.

## Item 3. Never cycle the last Cyclone while none is out

USER (verbatim): *"Yes, that sounds like a good prune, though I wonder if it is generically correct if we say need an extra
cyclone to mitigate removal and already have cyclone out? It shouldn't be cycled for a card if we have none, though."*

**Card facts** (set10 cards.json). Unpredictable Cyclone has `Cycling {2}`. That is the only way the deck discards it as a
cost. Its replacement applies only to "a cycling ability of ANOTHER nonland card", so its own cycle is a plain draw when none
is out. With one out, cycling a spare walks to the next ENCHANTMENT, which in this list means another Cyclone.

**What "cycles" it:** only its own cycling ability, which is ruled. Not ruled, and left untouched: Brainstorm / Brainsurge
put-backs (they place it on top and do not discard it), the cleanup discard, and the Cyclone walk (it exiles from the
library, never from hand).

**The prune** (`CycloneDropLastCycloneCycle`, called in `SearchedCycleSources`, so it covers the own-turn cycle seeds in the
search and in human-play-shaped seeding, though never for a human). When no Cyclone of ours is on the battlefield and
exactly one is in hand, that Cyclone is not a cycle source. Cases:
- With one in play, cycling the spare stays searched (the USER's removal-insurance doubt; nothing ruled).
- With two in hand, neither is "the last".
- A plan that CASTS the only Cyclone has none left to cycle, so no cast-then-cycle line is lost.
- The opponent-turn windows already never offer cycling without a Cyclone out (`MTG_DUEL_CYCLE_NEEDS_REPLACER`, ON).

It applies in goldfish and in the duel alike, since it is the same provider. Goldfish GT is unchanged with the lever off.

**Known gaps.**
- The playout policy beyond the horizon (`SelectDigSource` -> generic) can still pick the Cyclone. It is a permitted greedy
  and is left as is.
- A two-Cyclone hand whose dig chain cycles both in one plan is not covered (only the seed list is filtered).

**Expected set10 change.** S10__MBurn__Cyclone__00 seq 34-37 (B = Cyclone, r3, rated "decided the game (likely)"): Ponder kept
Cyclone on top and drew it, then the one-sample post-Ponder continuation cracked the Tarn and cycled the only Cyclone for a
Mountain. With the lever on, that seed does not exist. The continuation keeps the Cyclone, and the r5 Cyclone + Wraith walk
(about 50% to a fatty per the review) stays live.

**Repro.** S10__MBurn__Cyclone__00 (A = Burn seed 10510091, B = Cyclone seed 10500091, gi 9990), `duel.stop_after_round` 3,
`MTG_CYCLONE_KEEP_LAST_CYCLONE=1` (or the heurarm job flag): B's r3 has no `cycle Unpredictable Cyclone` and the Cyclone is
still in hand at the end of r3.

**Unit tests:** lever off (nothing dropped); one in hand, none out (dropped); two in hand (kept); one out (kept).

## Item 4. Instant-speed windows: a SHARED category, Cyclone first

USER (verbatim): *"Maybe on this, but it really depends. One of the cases where you don't want to hold back is when you
think you can win now. Wraith should be cycled on our turn if we have a decent chance of hitting Emrakul with Cyclone so the
opponent doesn't get to go again. etc."*

**What the windows already do (read from code).** The opponent-turn windows are already narrow:
- Instant draws (Brainstorm, Brainsurge) are offered at the opponent's END STEP (plus AfterCast only for an untap-after-cast
  card).
- Cycling is offered at the end step only with a Cyclone of ours out (`MTG_DUEL_CYCLE_NEEDS_REPLACER`, ON), and at AfterCast
  only when that Cyclone is threatened (in response to removal).

So the open side was OUR turn: main-phase Brainstorms and cycles the end step could take instead (e.g. S10__Cyclone__Stompy__01
seq 25 / 43: main-1 Brainstorm tapping Remand's mana).

**Ponder is a sorcery**, so it has no other window and is out of scope. The category covers instants and cycling only.

**The shared category** (`src/ai/duel/InstantWindows.{h,cpp}`, namespace `instwin`; the prune doc's "shared prune
CATEGORIES, enabled per deck" shape: one generic premise + exceptions, decks opt in).
- PREMISE: on our turn, an in-scope use (`InScope`: an end-step Draw-class instant, `opresp::EndStepDrawCard`; or any card with
  cycling) is restricted away from the main phase.
- EXCEPTIONS (any one admits the use, and it stays a searched option):
  - E1 win-now, the deck's own test;
  - E2 land-drop dig: the drop is open and no land is in hand;
  - E3 floating mana (a ritual's, gone by the end step);
  - E4 no end-step route: the end step would not offer the use, so deferring would mean never.

Responses (in response to removal, at the opponent's casts) are separate windows and untouched. The deck calls
`AdmitOwnTurnUse` from its own restriction hooks: `OffersCastNow` for the spells, `SearchedCycleSources` for the cycles. Each
deck has its own DEFAULT-OFF lever. The category is never applied in human play or in goldfish (there is no opponent end step
there).

**Cyclone's facts** (`CycloneInstantWindowFacts`).
- **A cycle with a Cyclone out:** E1 holds iff the cycler is a creature (the walk) and
  `instwin::WalkHitChance(creature, extra-turn Eldrazi) >= kDecentChance` (1/3). This is the USER's "decent chance of hitting
  Emrakul ... so the opponent doesn't get to go again", read non-clairvoyantly: known library positions first (a known
  Emrakul on top = 1, a known Curator = 0), then, from the first unknown position, the share of extra-turn Eldrazi among the
  remaining creatures. Only the ORDER of our library is hidden; its contents are our decklist minus what is out. A
  non-creature cycle under a live Cyclone (a spare Cyclone, Xander's Lounge) is deferred to the end step.
- **A cycle with no Cyclone out:** E4 (end-step cycling is pruned there), so it is never restricted. A plan that casts the
  Cyclone and then cycles keeps its seed.
- **Brainstorm / Brainsurge:** E1 when the go-off is this turn (`CycloneGoOff`: k == 0, no piece missing, a creature cycle
  payable), or when the one missing piece could be cast this turn if found (5 mana this turn). That is the USER's "our main
  when digging or when it's a win-now attempt".

**Expected set10 effect.**
- S10__Cyclone__Stompy__01 seq 25 and seq 43 (main-1 Brainstorm tapping Remand's mana): NOT changed. Both had 2 lands and none
  in hand with the drop open, so E2 admits the main-phase dig (the search still chose it; holding Remand there is the
  counter-hold value item, not this prune).
- R14__Cyclone__EE__01 (G2) seq 23-24 (held Brainstorm, missed the land drop): unchanged (E2 admits; the vote picked pass).
- Main-phase cantrips with a land already in hand and no win-now are restricted, so the opponent's end step takes them, for
  example the r1 Brainstorm of Cyclone-Merfolk CM seq 9-15, which had a second Tarn and a land in play.
- Wraith / Curator cycles under a live Cyclone with a thin Eldrazi share (below 1/3) move to the end step.

**Known side effect.** `OffersCastNow` is also read by the rollouts (beyond the horizon), which have no end-step window
unless `MTG_DUEL_HOLD_PLAYOUT` is set. So with the lever on, a rollout of our later turns casts a restricted Brainstorm
nowhere. The A/B measures that.

**Repro.** S10__Cyclone__Stompy__01 (A = Cyclone seed 10510052, B seed 10500052, gi 9951), stop round 3,
`MTG_DUEL_INSTANT_WINDOWS=1`: seq 25's Brainstorm is still proposed (E2). For a restricting case, use any Cyclone r2+ main
with a land in hand, a Brainstorm and no Cyclone castable: no `Brainstorm` in the main-phase candidates, and a window
end-step Brainstorm candidate.

**Unit tests:** the walk chance (unknown 1/3, known Emrakul 1, known Curator 0, known land walked past); the premise and each
exception (Brainstorm restricted with a land in hand; E2, E1, E4 admit; Ponder out of scope; the opponent's turn never
restricted); Cyclone's cycle facts (1/2 win-now, 1/4 deferred and filtered, no Cyclone out = no end-step route).

---

## A/B plan (the parent's combined build; adoption needs the data AND the USER)

One pooled batch, heurarm per-job arms, `MTG_PGO=0` on every arm for wall-clock:
- **Arm R (item 1):** `MTG_DUEL_RETURN_COUNTER_TOP` on vs off. Cyclone vs EE, both seats, plus Cyclone vs Stompy. Report
  win% and per-decision units / wall. Fold with counterhold's arms: {off}, {R}, {counterhold A+B}, {A+B+R}. Any slower /
  lost game gets a d8 b0 (DPE) check that the dropped strike did not hold the game's best line.
- **Arm P (item 2):** `DUEL_DELUGE_PRESSURE`, and `DUEL_CYC_PB_BUCKETS` (+ counterhold's `DUEL_CYC_REMAND_RANK`), on Cyclone vs
  all four. These are orders, so the bar is win% only; then the USER's call.
- **Arm L (item 3):** `CYCLONE_KEEP_LAST_CYCLONE` on vs off. Cyclone vs all four in the duel, plus a goldfish Cyclone sample
  (it applies there too). Expect a small effect: the cycle of the last Cyclone is rare.
- **Arm W (item 4):** `DUEL_INSTANT_WINDOWS` on vs off. Cyclone vs all four. Watch the rollout side effect (above) and
  per-decision wall (fewer main-phase plans).

Sizes: 50+ games per arm and pairing (the K A/B's scale) only shows large shifts. Per the 12-22 rule, confirm any loss on a
separate seed set before treating it as real, and check whether the defect is on the opponent's side.

## USER questions (defaults taken; nothing blocked)

1. **"Decent chance" for the Wraith-on-our-turn rule (item 4).** I read it as P(the walk's first creature is an
   extra-turn Eldrazi) >= 1/3, non-clairvoyant (known positions, then library contents). The share counts Emrakul only
   (the extra-turn cast trigger), because your reason was "so the opponent doesn't get to go again". Should the Ulamogs
   count too (they exile / destroy permanents, but give no extra turn), and is 1/3 the right bar? Default: Emrakul only,
   1/3.
2. **Deluge vs a life-pressure deck (item 2).** Against Burn, Deluge becomes LIVE once Burn has any creature with power
   (Lavamancer alone), and TOP at 3 total power. Before, it was LIVE only when the board's mana value matched Burn's lands.
   Is a single Lavamancer / Swiftspear worth holding Deluge for? Default: the levels as built, lever OFF.
3. **Item 3 in goldfish too?** The last-Cyclone prune lives in the shared Cyclone provider, so the lever also applies to
   goldfish Cyclone. Your ruling came from the duel review, but the play reason ("it shouldn't be cycled for a card if we
   have none") holds in goldfish as well. Default: one lever for both, OFF.

## Files

- `src/duel/DuelHold.{h,cpp}`: `TopReturnCounterIndex`, `Walk::ReturnCounterTarget`, the `Events` filter (item 1).
- `src/ai/duel/DuelResponse.h`, `src/ai/duel/DuelBase.h`: `Responder::ReturnCounterThreat` + override (item 1).
- `src/ai/duel/OpponentResponses.{h,cpp}`: `LethalFixedBurnAt`, `ReturnCounterThreatScore` (item 1), `EndStepDrawCard`
  (item 4).
- `src/ai/DecisionProviders.{h,cpp}`: `CycloneBucketKeepNeedLive`, `DuelPutBackBuckets` (item 2);
  `CycloneDropLastCycloneCycle` (item 3); `InstantWindowsLive`, `CycloneInstantWindowFacts`,
  `CycloneInstantWindowCycleFilter` (item 4).
- `src/ai/duel/CycloneDuel.{h,cpp}`: the Deluge pressure read and `DuelPutBackBuckets` (item 2); `OffersCastNow` hook and
  `InstantWindowsLive` (item 4).
- `src/ai/duel/InstantWindows.{h,cpp}` (new, in CMakeLists.txt): the shared category (item 4).
- `src/ai/HeuristicArm.h`: five slots. `test/unit/test_prunes_cyc.cpp` (in CMakeLists.txt).
  `logs/duel/prunes-cyc-syntax.sh`.
