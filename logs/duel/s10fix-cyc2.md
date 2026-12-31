# s10fix-cyc2: the end-of-turn fetch RULE (replaces s10fix-cyclone item 1) and the Ponder one-sample hint

Agent s10fix-cyc2, 2026-12-31. Branch `wip/s10fix-cyc2` off `origin/wip/s10fix-cyclone` (bde2bacade, on int13i
240fc0995b). Item 1 replaces s10fix-cyclone item 1. Inference only: no build and no unit-test run. Every changed
translation unit passes `g++ -fsyntax-only` with int13i-heldup's flags (`logs/duel/s10fix-cyc2-syntax.sh <files>`, RC=0).
No replay ran: the one queued (S10__Merfolk__Cyclone__01 to round 2, `MTG_BLIND_TRACE=1`, for item 2's per-sample Ponder
values) waited behind the small-job lane, and I stopped it (my own run) rather than hold the lane.

| item | change | kind / default |
|---|---|---|
| 1 fetch crack timing | the end-of-opponent's-turn crack-vs-hold is a provider RULE, not a search: crack, unless a landfall payoff, an unaffordable life point or a known top we care about holds it. The target is still searched among the ruled targets | USER-ruled play change. `MTG_DUEL_EOT_FETCH_RULE` DEFAULT ON (=0: the old searched crack-vs-hold, hold first, as the A/B control) |
| 1b known top | the exception, decided by a cheap provider heuristic (`KnownTopWorthHolding`: Cyclone reads its expendability model; the generic default is the deck's Ponder keep rule) | USER-ruled (12-31 answer). `MTG_FETCH_HOLD_KNOWN_TOP` DEFAULT ON |
| 1 life addendum | hold when after paying, life is within the opponent's visible reach (+3 vs a life-pressure deck) | USER addendum, part of the rule |
| deleted | `MTG_DUEL_EOT_KNOWN_SAMPLES` (s10fix-cyclone's K-sample evaluator: `BoundaryBestOverSamples`, `LibraryOrderKnown`, `EotKnownSamples`, the `all_keys` out-param), `MTG_DUEL_EOT_HOLD_TIES` (`EotHoldTiesOn`, `EotCrackTargetOf`, `EotCrackPickOf`) and their tests | delete, don't lever |
| 2 Ponder hint | when the K-sample keep-vs-shuffle preference RESTS ON ONE SAMPLE (leave-one-out), the deck's discard-ranking verdict on the three cards decides | lossy narrowing. `MTG_DUEL_PONDER_HINT` DEFAULT OFF (the USER adopts after an A/B) |

All three levers have heurarm per-job slots (`DUEL_EOT_FETCH_RULE`, `FETCH_HOLD_KNOWN_TOP`, `DUEL_PONDER_HINT`, appended at
the enum tail of `src/ai/HeuristicArm.h`: when folding with other branches that also append slots, keep the enum and the
name table in the same order).

---

## Item 1. Fetch crack timing is a rule

**USER rulings (verbatim).** "Cracking at the end of the opponent's turn makes sense when we don't use the mana. To be clear
here, though. I'm not suggesting that we search such things. I'm suggesting that we don't search and just simply crack it as
late as we can prior to needing the mana. We should only hold beyond the end of the opponents turn if we need the landfall."
Addendum: "(or I guess if we can't afford to pay the life we may also hold it)" / "(but that would be rare)". Known top: "Good
point. A top that we know and care about should also have an exception, but we should use heuristics as much as possible to
mitigate any costs from that." Earlier (12-30): a held fetch is cracked only when committing to a cast.

### (a) Own turn and instant windows: cracked only to pay, at payment (already the case, verified, unchanged)

- Own turn: `DuelLandTimingFold` (TurnSolver.cpp, `LandTimingRuleLive` = every duel side) drops a plan that cracks a fetch
  (on play, a crack-first root, an in-plan crack) whenever the same plan without the crack exists (with the pass as the empty
  twin). Actions are compared with casts of cards drawn inside the plan removed, so a shuffle or a draw does not count as a
  reason. So a crack survives only where its land pays for the line's casts (or the twin cannot pay as executed).
- Instant windows: a held fetch is held-up mana (`OpponentResponses.cpp` `FetchPayMenu`). It is cracked AT PAYMENT for the
  instant, and the target is chosen for that instant.
- One crack in a window that is not a payment stays: "cracked in response" when the opponent's spell would TAKE the fetch
  (`SpellTakesFetch`: a land destruction / Spreading Seas on it). This is consistent with the rule ("as late as we can prior
  to needing the mana": the fetch will be gone).

### (b)/(c) The opponent's end step: the rule

`src/duel/DuelRunner.cpp` `EndOfTurnFetchCracks` asks the provider for each held instant fetch, on X's thread, human sides
excepted (a human is still offered hold + every target): `DecisionProvider::DuelEotFetchHold` (DecisionProvider.h; -1 for a
goldfish provider), answered by `DuelBase` with the shared `duelprov::EotFetchHoldOf` (`src/ai/duel/DuelProviders.{h,cpp}`).

1. `MTG_DUEL_EOT_FETCH_RULE=0` -> -1: the old searched crack-vs-hold (hold candidate 0, ties hold).
2. `kEotHoldLandfall` (`LandfallPayoffHeld`): a permanent we control with a landfall trigger (`DefHasLandfallTrigger`), or a
   card in hand that has one, or a spell that reads a land entering this turn (`landfall_damage`: Searing Blaze;
   `cast_lifegain_landfall`).
3. `kEotHoldLife` (`FetchLifeUnaffordable`; the USER addendum). Defined from public danger signals and kept narrow: hold
   when `life - 1 <= OpposingBoardReach + (opp.pressures_life ? 3 : 0)`. `OpposingBoardReach` = every creature / animated
   permanent the opponent controls attacking unblocked on its next turn (CombatPowerOf, doubled for double strike; a
   tap-pinger's ping when larger). The +3 (`kEotBurnAllowance`, one Lightning Bolt) applies only against a deck whose
   profile pressures our life (WP21's `pressures_life`: Burn). The constant is mine. Rare by construction: against Burn with
   an empty board it holds only at 4 life or less; against a quiet deck only when the board threatens lethal.
4. `kEotHoldKnownTop` (`MTG_FETCH_HOLD_KNOWN_TOP`, DEFAULT ON): the cards at known library positions
   (`KnownLibraryTop`: `Library::KnownAt`, top 32) are judged by `DecisionProvider::KnownTopWorthHolding` on the view of our
   coming turn (`EotNextTurnView`: we are active, our permanents are untapped, the land drop is open). This is a cheap
   heuristic: no samples and no forecast games.
   - Default (every deck): the deck's Ponder keep rule on the set (`KeepReorderTop`: keep iff some card passes
     `ScryKeepOnTop`). A tutored enchantment (Sterling Grove) holds. A land with two lands out cracks.
   - **Cyclone** (`CycloneProvider::KnownTopWorthHolding`, DecisionProviders.cpp), from the ONE expendability model (USER
     10-28: "the discard heuristic should be useful for telling us which these are"): hold for an Eldrazi the walk can use
     soon (go-off this turn or next, a creature cycle payable, no piece missing: the SETUP put-back's own condition), or for
     any card at or above the working tier (`kCycOther`: a needed land, a cycler below quota, a missing Cyclone, selection,
     ...). A JUNK put-back (surplus lands, a surplus Song or cycler, a dead card, an Eldrazi with the go-off far away) is
     below it, so the fetch is cracked and the shuffle takes it away, which was the point of the put-back.
5. Otherwise `kEotCrack`: crack. WHICH land is still searched (`SearchFetchCrack(..., with_hold=false)`: SearchBoundary over
   the ruled targets; one target, cracked with no playout). The targets come from `OnPlayFetchCandidates` +
   `NarrowOnPlayFetch` off turn: RuledFetchPrune, basics first vs a nonbasic punisher. USER 12-28: "not a hard prune". So the
   ruled order breaks ties and does not decide alone. Logged as `end-of-turn hold fetch=N (rule: <why>)` or
   `end-of-turn crack keys fetch=N rule=crack ...` (the latter only when there is more than one target).

**1a. An end-step instant.** The crack runs at the start of our turn's iteration, AFTER the opponent's end-step window was
applied (unchanged ordering; comment at `kCrackTurns`). An end-step Brainstorm paid by OTHER mana therefore resolves first,
and its put-back cards are then the known top: a JUNK put-back cracks (the shuffle removes them), a SETUP put-back holds.
If the fetch's own mana pays for the Brainstorm, `FetchPayMenu` cracks it at payment, before the Brainstorm resolves (the
shuffle comes before the put-back, as it must).

**1b. The known top.** This was the question for the USER. The USER answered (12-31, quoted above) and it is implemented as
ruled: default ON, the cost kept down by the heuristic.

**Deleted (delete, don't lever).** `MTG_DUEL_EOT_KNOWN_SAMPLES` (s10fix-cyclone item 1: `duel::BoundaryBestOverSamples`,
`duel::LibraryOrderKnown`, `EotKnownSamples`, SearchBoundary's `all_keys`) is dead: with hold gone from the searched set,
every remaining candidate (each target) shuffles alike, and the known-top question is the heuristic exception. Also deleted:
`MTG_DUEL_EOT_HOLD_TIES` (`EotHoldTiesOn`, `duel::EotCrackTargetOf`, `duel::EotCrackPickOf`). The escape lever keeps hold
first, which was that lever's default. Tests: s10fix-cyclone's item-1 cases and duel-fetchhold's EotCrack asserts were
removed. duel-fetchhold keeps a BoundaryBest/BoundaryBetter case.

**Fetches and landfall in the small set** (decks/*/ lists + cards.json):

| deck | instant fetches (the rule's scope: zero-mana, 1 life, sac, find one) | other land search | landfall payoffs |
|---|---|---|---|
| Enchanted Evening | 4 Windswept Heath (Forest/Plains), 4 Wooded Foothills (Mountain/Forest) | - | none (Exploration is an extra drop, not landfall) |
| Unpredictable Cyclone | 4 Scalding Tarn (Island/Mountain) | 3 Myriad Landscape ({2},T: not in scope) | none |
| Midrange Burn | none | - | 4 Searing Blaze (landfall condition) -- inert here: no fetch |
| Merfolk | none | - | none |
| Stompy Surprise | none | - | none |

So the landfall exception never fires in the small set. The life and known-top exceptions apply to EE and Cyclone only.

**Stated gap (landfall decks, outside the small set).** A fetch held into our turn for a landfall payoff is cracked on
our turn by the search. But `DuelLandTimingFold` compares ACTION signatures, so a crack whose only gain is a landfall trigger
(a token, a pump, Searing Blaze's 3 instead of 1) matches its no-crack twin and is dropped. The fold needs a landfall term
before a landfall deck plays duels. Not done here (TurnSolver.cpp, outside this group's narrow change; no small-set deck
reaches it).

**Expected set10 changes** (the 29 `end-of-turn crack keys` decisions in set10's `batch.err`: 7 cracked, 22 held). Under
the rule:
- S10__MBurn__Cyclone__01 B r6 seq 92-94 (Cyclone at 4 vs Burn, Ulamog/Emrakul known on top): **HOLD, rule `life`**
  (3 <= Burn's board + 3). The known-top exception would also hold (Cyclone + Wraith in hand, five lands: k = 0). No
  `end-of-turn crack 39 -> Island`, and r7 opens with the Ulamog draw and Emrakul on top.
- S10__MBurn__EE__01 B r7 seq 92 (EE at 2 vs Burn, Enchanted Evening tutored to the top): **HOLD, rule `life`** (the
  known-top default would also hold: a nonland passes ScryKeepOnTop). No `-> Temple Garden`.
- S10__MBurn__Cyclone__01 B r5 (at 5): life rule iff Burn's board reach >= 1 at that point; otherwise known-top/crack.
- The early holds at 15-19 life (Stompy/Merfolk/EE/Cyclone r2-r6, e.g. S10__Cyclone__EE__00 A r2, R14__EE__Cyclone__02__s8
  r2-r5) become CRACKS at the end step unless a known top is cared about. This is the USER's rule ("crack it as late as we
  can prior to needing the mana") and it is the bulk of the play change: one life a held fetch earlier than before, the
  land in play (tapped) for our turn, and the library thinned and shuffled before our draw.
- S10__MBurn__EE__00 B r7-r9 (EE at 8/8/7 vs Burn): crack unless Burn's board reach >= 4/4/3.

**Repro (the parent's build).** S10__MBurn__Cyclone__01 (A = Burn seed 10510092, B = Cyclone seed 10500092, gi 9991),
`duel.stop_after_round` 7: B's r6 logs `end-of-turn hold fetch=39 (rule: life)` and no crack line. With
`MTG_DUEL_EOT_FETCH_RULE=0`, the old searched line `end-of-turn crack keys fetch=39 searched-hold=first ...` returns.
Known-top in isolation: the same job with Cyclone's life rule out of the way is not reachable by flags. The unit test pins the
seq 92 shape (`test_s10fix_cyc2.cpp`, "the known top"). A crack check: S10__Cyclone__EE__00 (A = Cyclone) stop round 2:
A's r2 shows `end-of-turn crack ... -> <target>` where set10 held at 19 life (no known top after that r2 unless a Ponder
keep is left).

**Unit tests** (`test/unit/test_s10fix_cyc2.cpp`, registered in CMakeLists.txt): default crack and the reason names; the
escape lever; landfall (Searing Blaze, Akoum Hellhound in hand and on the battlefield, not the opponent's); life (quiet vs
pressure, boundaries 2/3 and 5/6 vs a Swiftspear, 4/5 vs an empty board); Cyclone known top (the seq 92 shape holds; its
lever off cracks; a JUNK top cracks; an Eldrazi with no Cyclone cracks; a needed land holds); the generic default (tutored
enchantment holds, surplus land cracks) and the next-turn view.

---

## Item 2. Ponder keep / shuffle: the one-sample hint

**USER (verbatim).** "I would recommend pulling in heuristic hints on this as needed based on our discard heuristic needs
to help address one bad future cases. Unlike clairvoyant lookahead sometimes the heuristics will be smarter. Though this also
makes me think we might need more than 8 futures. Maybe 12 or something? I do want the lookahead to be relatively accurate."

**Where the discard heuristic lives.** Cyclone's ONE expendability model: `CycloneExpendability` / `CycNeedOfNew` over
`CycloneGoOff`'s readiness (DecisionProviders.cpp). It feeds the cleanup discard (the bucket model), the put-back JUNK plan
(`CycJunkPick`), the Ponder scorer (`ScoreTopDisposition`) and Ponder's situational layer (`CantripPlanOf`, under
`MTG_CYCLONE_CANTRIP_SITUATIONAL`, default OFF). Tiers: Cyclone (missing) 1000, needed land / Song 300, free cycler 250,
mana cycler 240, live Deluge 235, selection 60, other 50, Remand 30, Song 25, surplus land 20, surplus cycler 15, Eldrazi
10 (22 while a put-back is held), dead 0.

**The shape.** `AIEngine::BlindChooseDrawSpell` (K-sample path) still scores BOTH options on all K samples
(`nck::PickOverSamples`). Then, only when all of these hold:
- `MTG_DUEL_PONDER_HINT` is on (heurarm `DUEL_PONDER_HINT`; DEFAULT OFF);
- the fan is exactly {one keep order, the shuffle} (Cyclone's `ReorderKeepShuffleOnly` / Ponder plans);
- the searched preference **rests on one sample** (`nck::RestsOnOneSample`, NcK.h): the pick is not strictly Better than the
  other option on all K, or leaving out SOME single sample k (from both rows: common random numbers) leaves it no longer
  strictly Better by PickOverSamples' own order (samples won, then summed win turns). An unscored value (the sound bound cut
  the loser) counts as decisive;
- and the provider gives a verdict (`DecisionProvider::PonderHintVerdict`, default -1 = none);

the hinted option is played. Cyclone's verdict (`CycloneProvider::PonderHintVerdict`): KEEP when a looked card is needed
NOW (>= 100: a needed land or Song, a cycler below quota, a missing Cyclone, a live Deluge; or an Eldrazi usable soon).
SHUFFLE when every looked card is below the working tier (< `kCycOther`) and no Eldrazi is usable soon (the bottom buckets).
Otherwise no verdict (selection / Remand / "other" mixes), and the search stands.

**Against CLAUDE.md's no-greedy rule.** The heuristic lives in the provider. The search runs and scores both options on
every sample; nothing is pruned before the search and nothing is picked without it. The hint acts only where the search's
own evidence is a single outlier future (the USER's "one bad future case"). There, the provider RESTRICTS the two options to
its verdict. It is the same kind of thing as "candidate 0 keeps an exact tie" (the provider's order breaks ties), widened from
exact ties to one-sample margins. It is lossy: a real one-sample edge can be overruled. So it is default OFF until an A/B and
the USER's call (the "prunes may remove lines if the data shows them safe and the USER agrees" route). "Do nothing more" is
not involved (a resolution choice, not a phase root).

**Expected change on the seven set10 instances** (verdict from the deck lists in the reviews; "fragile" needs the chooser's
per-sample values, which set10 did not print, except where replayed):

| instance (review) | looked (top first) | Cyclone verdict | expected with the hint ON |
|---|---|---|---|
| Cyclone-Merfolk CM01 seq 18-19 | Island, Island, Ponder | KEEP (an Island is needed: under the land target) | keep, if the searched shuffle rested on one sample; else unchanged |
| Merfolk-Cyclone MC01 seq 24-25 | Steam Vents, Mountain, Brainsurge | KEEP (needed land) | keep, if the searched shuffle rested on one sample (no per-sample values: the replay did not run) |
| MBurn-Cyclone 01 seq 47 | Deluge, Long-Term Plans, Street Wraith | KEEP (Street Wraith = free cycler, 250) | keep, if fragile |
| Cyclone-MBurn 00 seq 15 | Emrakul, Brainstorm, Island | KEEP (Island needed) | keep, if fragile |
| Cyclone-MBurn 00 seq 32 | Mountain, Myriad Landscape, Ulamog | KEEP (a land needed at that count) | keep, if fragile |
| Cyclone-EE G1 seq 15-16 | Remand, Island, Island | KEEP (Island needed) | keep, if fragile |
| Cyclone-EE G4 seq 36 | Remand, Cyclone, Deluge (Cyclone already in hand) | SHUFFLE (Remand 30, duplicate Cyclone and Deluge below the working tier) | unchanged: set10 shuffled already |

Every row that matters needs the searched pick to have been SHUFFLE on a fragile margin: the reviews flagged six of them as
shuffles of a hand-needed card, and a one-sample margin is the reviewers' reading of most of them, not a measured fact (set10
printed no per-sample values). With the lever OFF (default) nothing changes.

**More futures (K 8 / 12 / 16).** The chooser's K is the side's NC K (`min(nck::t_k, 16)`), so the running K A/B
(build/scratch/duel/int/kab: 600 jobs, KAB8/12/16 x EE vs Stompy / Merfolk / Cyclone / Burn, 50 games each) changes Ponder's
K together with the vote's. For Ponder specifically it will tell little: only EE-vs-Cyclone has Ponder (Cyclone's side), 50
games per arm can show only a large win% shift, and the effect cannot be separated from the vote's K. What it does give:
the per-turn CPU at K 12/16 (the chooser costs 2 x K full-line searches per Ponder, so 12 adds 8 searches per Ponder). A
direct Ponder answer needs a fixed-state probe: replay the seven set10 Ponder states at K = 8 / 12 / 16 with
`MTG_BLIND_TRACE=1` and count (a) how often the pick flips and (b) how often `RestsOnOneSample` holds. With more samples, a
one-sample margin is a smaller share of the evidence, so the hint fires less and the search's pick is closer to the deck's
win probability. A separate chooser K (e.g. 12 for the resolution chooser only, the vote at 8) is a cheap lever if the probe
shows flips at 8 that settle by 12. Not built (the USER asked about it; it is a settings question).

**Unit tests:** `RestsOnOneSample` (decisive 4-0, one win vs none, the one-late-cell sum, a full turn better on every sample,
an exact tie, K=1 / unequal / unscored); Cyclone verdicts (CM01 shape KEEP, G4 seq 36 shape SHUFFLE, selection-only none,
generic none).

**Repro (the parent's build), with `MTG_DUEL_PONDER_HINT=1 MTG_BLIND_TRACE=1`:** see the table's per-row expectations. The
`[blind-choose] ... Ponder ... pick=P values=...` line gains ` hint=keep(one-sample)` / ` hint=shuffle(one-sample)` when
the hint changed the pick.

---

## USER questions (defaults taken; nothing blocked)

1. **The life exception's definition** (your addendum: "if we can't afford to pay the life we may also hold it"). I hold
   when `life - 1 <= the opponent's visible board reach + 3 against a life-pressure deck (Burn)`. Against Burn with an empty
   board that is 4 life or less; against a quiet deck, only when its board is lethal after the payment. Both set10
   game-deciding cracks (Cyclone at 4, EE at 2, vs Burn) fall under it. Default: this definition. Tell me if "can't afford"
   should be tighter (only when paying puts us exactly into lethal) or wider.
2. **Adopt the Ponder hint?** (`MTG_DUEL_PONDER_HINT`, default OFF). It needs an A/B: Cyclone's duels (vs all four) with the
   hint on/off, plus the d8 b0 check that the overruled one-sample picks do not hold the games' best lines. Default: OFF until
   that A/B. The ask is whether to run that A/B now, in the next combined build.
