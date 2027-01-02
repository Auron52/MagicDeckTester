# Duel: the next set of 5 decks, and the plan to a set of 10 (proposal, 2027-01-02)

Idea agent `nextset` (brief `logs/duel/ideas/IDEAS-BRIEF.md`). Branch `wip/idea-nextset`, base `wip/ctl-int13ke`
(9e201dfc89). **Inference only:** no build, no game. The only things run were `scripts/analyze_deck.py --coverage-only
--offline` over the candidate lists on the int13ke tree (a Python read of `cards.json`, no build) and small Python
reads of existing batch outputs. Scratch is in `build/scratch/idea-nextset/`.

Nothing here is adopted. Which decks join the set is the USER's choice. Section 11 asks it, and every other open
question, each with the default I would take.

## 0. Summary

**Recommended next 5** (two control decks, per the USER's "pull one or two of our new control decks into that group"):

| # | Deck | Archetype | Colour | What it adds to the set | Projected CPU factor f (current set: EE 3.2, Cyclone 1.4, Merfolk 0.9, Stompy 0.5, MBurn 0.5) |
|---|---|---|---|---|---|
| 1 | **Delver Counterspell** (control) | mono-U tempo-control | U | counter wars, hold-vs-deploy, end-step flash, opponent-split piles (FoF) | ~2.0 (1.2-3.5) |
| 2 | **8 Rack** (control) | mono-B discard prison | B | hidden-hand discard, hand-size clock, attack-restriction static (Bridge), symmetric-discard walker | ~2.5 (1.5-4) |
| 3 | **Dragonstorm** | mono-R ritual storm combo | R | storm (counting both players' spells), rituals/suspend, a combo for the control decks to stop | ~0.7 (0.5-1.2) |
| 4 | **Mill** | U/B mill | UB | the decking win, library/graveyard as a shared resource, instant removal + counter in one deck | ~1.0 (0.7-1.5) |
| 5 | **White Knights** | mono-W creature aggro | W | first/double strike, indestructible lord, protection-by-sacrifice, a walker; the white creature deck the set lacks | ~0.6 (0.4-1.0) |

**Alternates, in order:** Discard Land Destruction (control; swap for 8 Rack), Soldiers (swap for White Knights when
the aim is to test the control decks hardest), Counterspells (control; swap for Delver), Swamps (control),
Breaching Dragonstorm (swap for Dragonstorm), Goblins. Section 5 ranks 11 candidates with reasons.

**The set of 10 after the merge:** 3 creature decks (Stompy, Merfolk, White Knights), 2 burn/aggro-combo decks (MBurn,
Dragonstorm), 2 lock/engine combo decks (EE, Cyclone), 3 interactive decks (Delver, 8 Rack, Mill). Every colour
appears at least twice. **It adds capabilities the current 5 never reach:** hidden-hand discard, hard-counter wars,
storm, decking, attack statics keyed to hand size, and protection from colour.

**Cost (section 8).** Fitted to the set11 base games (76 games, 48.4 CPU-h). A pairing's mean CPU per game is about
1,506 x f_A x f_B CPU-s. The 45 pairings of the set of 10 then average **~2,950 CPU-s per game**, about the same as
the current 10 pairings (2,977 as a mean of pairing means; 2,294 per game, because EE-Cyclone had only 4 games). So a
full census at 10 deals per ordered pair (900 games) costs about **740 CPU-h (~37 h wall on 20 threads) plus a long
single-game tail**. The staged plan never needs that in one go: stage-2 sanity is ~57 CPU-h, a review round is ~29
CPU-h (intra) or ~100 CPU-h (cross), and the standing tier proposed in section 9 is ~13 CPU-h per landing plus ~150
CPU-h per occasional full run.

**Precondition.** This is CPU work for **after** the current 5 reach stage 3: the USER's 12-28 priority is the
5-deck set first, and the new decks come in gradually. Only the stage 1->2 work packages (section 6, inference
and code writing) start before then.

## 1. USER rulings that frame this (verbatim)

- 2027-01-02: *"Perhaps we can suggest the next set of 5 that we want to work on, ending with combining those with our
  current 5."* and *"If we do another set of 5 my recommendation would be to pull one or two of our new control decks
  into that group."*
- 2026-12-22 (the set rule): *"I would like to have all of them able to play against each other before adding any other
  decks to that set."*
- 2026-12-22 (the stage definitions): *"1. Implemented, for Goldfish but not 1v1 2. Implemented for 1v1, but not
  sufficiently tested 3. Validated for 1v1 by inference and tests and ready for user testing 4. User tested and accepted
  with sensible steps in between. 1 -> 2 is just you going through an implementing everything that is 1v1 specific 2 ->
  3 is additional inference to check for any missing possibilities and playing many test 1v1 games and perhaps even a
  agent play mode. (like the claude play) 3->4 requires the user review a number of games played by the program, play a
  number of games with and against the deck while creating references for future use."*
- 2026-12-22 (heuristics up front): *"Another step we will need for many decks in the process is a heuristic creating one
  to make performance more acceptable and address quality concerns. Ideally you would suggest some up front before I
  even begin to review and test 1v1 deck play"*.
- 2026-12-26 X-2: the control decks are duel-only (no goldfish suite); X-3: *"the first step is detecting a change in how
  the deck played. Then we want to determine if it is a good one or bad one, which we would primarily do by playing
  against an old version, mostly looking for regressions where the new version went win -> loss ... asking the user to
  weigh in is very very rare."*; X-3b: *"we should use inference to analyze any changes in behaviour and think about
  whether it is a potential regression or not even if there was no change in the win status."*
- 2026-12-28 (recorded in the agent's memory index): CPU priority is the 5-deck small set first; new control decks
  come in gradually afterwards. Deck agents spend inference, not CPU; CPU runs only on ONE combined branch, at the end.
- The speed and quality bars in `logs/duel/set10-review/FIX-BRIEF.md` and `set11-review/FIX-BRIEF.md` all bind:
  optimise win %, K >= 8, no fewer or shorter forecasts as a speed lever, median ~5 s per move and never more than 60 s,
  no greedy pick in the search window, and "do nothing more" is always offered.

## 2. What was checked, and how

- **Coverage on int13ke (9e201dfc89).** `analyze_deck.py --coverage-only --offline` over all 25 new control decks, the
  5 current decks and 6 goldfish candidates: **0 missing cards anywhere.** Four `partial` rows, all from the scanner's
  "dies" keyword heuristic and not real gaps: Boros Control's Jokulhaups / Wrath of God / Day of Judgment, and Discard
  Land Destruction's Victim of Night. (Batch 6 is also in: the 8 Rack, Delver, Discard LD, Gorgons and Indestructible
  cards landed at int11, with their unit tests.)
- **Duel providers on int13ke.** Of the 88 `src/ai/duel/*Duel.cpp`, **73 are 4-line stubs** that inherit the goldfish
  provider unchanged. That includes every control deck. The ones with real duel code: EnchantedEvening (2,232 lines),
  Cyclone (400), Merfolk (227), Stompy (157), CreatureGiving (71), Giants (62), MidrangeBurn (58), LandfallElementals
  (53), CritterLifegain (50), Mill (48), AntiLifegain (41), Spirits (36); FiveColour, PreventDamage, Dragons and
  BreachingDragonstorm have 12 lines each. The non-stubs outside the current 5 come from the EE-gauntlet round-2 audit
  (`duel-audit-round2.md`, WP11/WP16/WP18).
- **Goldfish-era duel notes per list.** A count of cards whose `oracle_text` bracket says a clause is inert against the
  passive opponent, or mentions the duel (`build/scratch/idea-nextset/inert.py`). Each such card is a stage 1->2 audit
  item, not necessarily a gap. Counts: Soldiers 15, Discard LD 14, Swamps 13, Counterspells 12, Angels 9, Boros
  Control 9, Vampires 9, Dragonstorm 8, Goblins 8, Indestructible 8, Delver 7, 8 Rack 7, Breaching 5, White Knights 4,
  Zombies 4, Kithkin 2, Mill 0. The control decks' notes are mostly duel-aware already ("DUEL: ..." clauses); the
  goldfish decks' notes are mostly "inert: no blockers", which is stale for a duel and needs checking.
- **Prior duel evidence of the candidates.** Control decks: only the pre-hidden-hand sanity at int10 (`build/scratch/
  hiddenhand/hh_base`: Swamps vs Stompy 156 CPU-s, vs EE 1,883, vs Cyclone 1,367; Crucible vs Merfolk 3,026). Prepared
  but never run: Delver vs all 5 in both seats (`build/scratch/delver/sanity1`, 10 jobs), Atemsis / RCI / AD / RLD vs
  three small-set decks each (`build/scratch/ctl-cards4/duel`, 12 jobs), and the hidden-hand A/B (`build/scratch/bigq/
  hiddenhand_{on,off}`, 120 jobs: Swamps, Crucible, RCS, Esper Curse x the 5, both seats). Goldfish decks: the EE
  gauntlet (Dec 6-8) played EE against Mill, Anti-Lifegain, Breaching, the 3 burns, Prevent Damage, Dragons, Creature
  Giving, Critter, Landfall Elementals, Giants and Spirits. It played only EE's seat, on a much older engine (by 12-26 the same
  census games cost 1.3-9.3x more, census-tier doc section 4).
- **Cost data.** `build/scratch/duel/set11/batch.out`, base jobs only (`S11__A__B__NN`, the lever arms left out): 76
  games, 48.4 CPU-h, median 504 CPU-s, mean 2,294, p90 10,040, max 22,370. `logs/duel/cost-ledger.md` explains where
  it goes. `test/suite_cost.json` gives goldfish ms/game (Stompy 200, Merfolk 194, MBurn 1,416, Cyclone 3,209; EE is
  goldfish-disabled).

## 3. The current 5: what the set already exercises

| Deck | Plan | Duel machinery it drives |
|---|---|---|
| EE | enchantress lock: Parallax Wave loop, Opalescence beaters, Evening + Calming Verse wipe | Wave exile windows, own-turn/off-turn Wave responses, the EE hand eval, lock-piece valuation, Force of Vigor pitch |
| Stompy | elf ramp into Natural Order / Craterhoof / Terastodon / Hornet Queen | wide boards, fight (Apex), opposing-target destroy (Terastodon), mana dorks as removal targets |
| Merfolk | lords + Vial + islandwalk (Spreading Seas, Tide Shaper), Hexcatcher tax, Image | instant-speed Vial puts, flash tax counters, lord-evasion crossing, land hate, copy effects |
| Cyclone | Cyclone + cyclers into free Emrakul / Ulamog; Brainstorm, Ponder, Remand, Toxic Deluge | annihilator (defender chooses), soft counter (Remand), cantrip put-backs, a sweeper with X, instant cycling |
| MBurn | burn + Chandra + Lavamancer + Price of Progress | burn target axis, walker (attacks on walkers, loyalty), life as resource, nonbasic punisher, suspend |

**Not exercised at all:** hidden-hand discard, hard counters and counter wars beyond Remand, land destruction, storm,
decking, graveyard casting beyond Lavamancer, reanimation, attack restrictions, protection from a colour, tax statics,
and "whenever an opponent casts" triggers. It has no black deck and only one white deck.

## 4. Candidate survey

Control decks (all duel-only by X-2, all with stub duel classes, all fully covered):

| Deck | Plan | New capability | Built / designed? | Stage 1->2 size | f guess |
|---|---|---|---|---|---|
| Delver Counterspell | Delver clock + Counterspell / Memory Lapse / Dismiss / Spell Pierce / Cryptic / Sublime / Gearhulk / FoF / Baral | counter wars, hold-vs-deploy, end-step flash, FoF split by the opponent | W3 exchange (R4, `DuelXOp`) built; hold-vs-deploy designed (`duel-hold-vs-deploy.md`), parts built; FoF P8 built; ledger `analysis-Delver Counterspell.md` | M | 2.0 |
| Counterspells | draw-go: + Force of Will, Snapcaster, Archmage's Charm, Miscalculation, Spell Snare | as Delver + flashback (Snapcaster), tax counter (R-2), steal (W3-CC) | as Delver; 7 open CS questions | M-L | 3.0 (no clock, long games) |
| 8 Rack | hellbent prison: The Rack, Shrieking Affliction, discard x14, Liliana of the Veil, Pack Rat, Ensnaring Bridge, Mutavault | hidden-hand discard, hand-size clock, Bridge static, owner-choice discard, edict | S1 cards (int11) + S2 hidden hand H1-H6 (default ON) built; S3 Bridge estimates, S4 Rack clock (FC-HAND), S5 Liliana leaf designed (`analysis-8 Rack.md` section 6) | M-L | 2.5 |
| Discard Land Destruction | T1 Ritual Specter, Hymn, Mind Twist, Sinkhole / Rain of Tears / Rancid Earth, Tourach, Helldozer, Liliana Vess | random discard, land destruction, Tourach grows on opponent discards | cards built (int11); hidden hand built; LD forecast (W3-LDF) built; gaps G2-G6 listed in its ledger | M | 1.5 |
| Swamps | discard + walkers (Sorin, Ob Nixilis) + instant removal + Korlash / Nightmare / Worldfire | instant removal windows (R-9), walkers, regeneration (P9) | built; only the int10 sanity ran | M-L | 2.0 |
| Crucible | Crucible + Strip Mine / Wasteland recursion, Field of the Dead, discard, Deluge, Maze / Karakas | LD lock, land replay from the graveyard | built; cast order CR-0 open | L | 2.5 (3,026 CPU-s vs Merfolk at int10) |
| Boros Control | sweepers (Wrath, DoJ, Farewell, Jokulhaups), Ajani / Elspeth, burn, Scepter + Orim's Chant | mass removal, walker control, imprint lock | built | M-L | 2.5 |
| Indestructible Control | asymmetric Armageddon / Ruination, Verdict / Austere / Farewell, Elspeth / Tezzeret, soft counters | LD + sweepers + walkers + counters in one | built; IC-0..IC-9 open | L | 3.0 |
| Esper Curse Control | curses (P26), Cruel Reality, Verdict, discard | cross-side upkeep curses | built | M | 2.0 |
| Isochron / Arcane / Artifact Destruction / Humility / Pinger / Wizards / Madness / Blue Lifegain / Grandeur / RCS / RCI / Braid / Confusion / Atemsis / Gorgons / RLD | - | narrower, overlapping, or weak vs the current 5 (AD has few targets; Humility and Wizards overlap EE and Merfolk) | built | - | - |

Goldfish decks (suite decks with GT, a keep table and mostly a value leaf; the provider is a stub unless noted):

| Deck | Plan | New capability | Duel history | Stage 1->2 size | goldfish ms | f guess |
|---|---|---|---|---|---|---|
| Dragonstorm | rituals + Lotus Bloom into Dragonstorm / Scourge of Valkas / haste Dragons | storm vs counters/discard, suspend, ETB Dragon pings (target axis) | none; 39 USER goldfish references | S-M | 157 | 0.7 |
| Breaching Dragonstorm | cascade / demonstrate into fatties, T3.0 goldfish | the opponent's demonstrate copy (a cross-side free cast from THEIR library) | EE gauntlet (G1), 12-line duel class | M | 23 | 0.6 |
| Mill | crabs + Archive Trap / Glimpse / Tasha's / Fractured Sanity, Counterspell, Drown, Fatal Push, Surgical | decking win, the opponent library as a resource | EE gauntlet (G1); WP8 Archive Trap, WP18b Surgical / NeverCast done | S | 683 | 1.0 |
| White Knights | lords (Benalish Marshal, Knight Exemplar), Adeline, Hero of Bladehold, Bodyguard, Basri, Swords | first/double strike, indestructible lord, protect-by-sacrifice, walker | none; 25 references | S | 56 | 0.6 |
| Soldiers | Thalia, Esper Sentinel, Ranger-Captain, Cavern of Souls, Cathar Commando, Brutal Cathar, lords, Vial | tax statics for both players, "whenever an opponent casts", uncounterable, noncreature lock, flash enchantment/artifact removal | none; 30 references | L (15 inert notes) | 154 | 0.8 |
| Goblins | Lackey, Piledriver (pro-blue), Matron, Siege-Gang, Chainwhirler, Stingscourger, Cavern | protection from blue, ping-sweep, sac-for-damage | none; 31 references | M | 1,667 | 0.8 |
| Angels | flyers + lifegain (Lyra, Resplendent, Thune), Serra walker, Swords / UA | evasion + lifelink race | none | M | 192 | 0.7 |
| Zombies / Vampires | black aggro with graveyard recursion / Vial | recursion, edict (Fleshbag), steal (Captivating Vampire) | none | M | 4,539 / 2,310 | 1.0+ |

## 5. Ranked shortlist

Ranking criteria, in order: (1) what the deck forces the duel engine to do that the set does not already do, and
whether that capability is built or at least designed; (2) archetype and colour diversity against the current 5;
(3) stage 1->2 work remaining; (4) expected CPU per game; (5) USER familiarity (references).

1. **Delver Counterspell (control).** The counter-war deck, with a clock. Of the counter decks it has the smallest
   surface (13 unique cards, all built: Delver, Baral and Spell Pierce on `wip/ctl-delver`, merged at int11). It is
   cheaper than Counterspells because four Delvers and two Barals end games, where Counterspells goes long (turn cap 15)
   with every turn an 8-world vote. It shares 10 cards with Counterspells, so Counterspells later costs little. Its
   ledger has matchup reasoning against all five current decks and names the engine needs: hold-vs-deploy (WP-C6), an
   opponent-end-step flash Gearhulk (WP-C4), Sublime countering an activated or triggered ability (X-11, partial), and
   counter wars deeper than one level.
2. **8 Rack (control).** The hidden-information deck. The expensive part, the hidden-hand route H1-H6, is built and
   default ON on int13ke (`MTG_DUEL_HIDDEN_HAND`, `MTG_DUEL_HAND_CF`, `MTG_DUEL_DISCARD_RESOLVE`), but **no game has
   validated it** (the 2050 A/B was never run). 8 Rack is the deck that makes it matter: 14 discard effects plus a clock
   that reads hand size. Ensnaring Bridge is the Bridge the USER deferred "until your Bridge deck arrives" (questions
   doc, Appendix B). It also brings black, which no current deck plays. The risks are long games (a slow Rack clock,
   Bridge stalls) and the K-sample hand cost.
3. **Dragonstorm.** The combo for the control decks to stop: rituals into a counterable tutor with uncounterable storm
   copies, and a discard target. It is cheap in goldfish (157 ms), familiar to the USER (39 references), and adds the
   storm rule as a cross-side check: every spell counts, including the opponent's responses during our turn.
   `spells_cast_this_turn` crosses the wire only at the turn boundary (`DuelWire.cpp:586`, `DuelProc.cpp:195`), so the
   mid-turn count after an opponent's counter needs a read.
4. **Mill.** A different way to win (decking, which the duel already scores: `player_lost_on_draw`,
   `DuelChannel.cpp:5737`). The opponent's library and graveyard become shared resources (Drown in the Loch's graveyard
   count, Surgical, Archive Trap off the opponent's fetch). It has had the most duel work of any goldfish candidate (EE
   gauntlet; WP8, WP18b). Counterspell and Fatal Push give it a second, lighter interactive profile next to Delver.
5. **White Knights.** The set has no white creature deck and only one white deck. White Knights adds first and double
   strike (Silverblade Paladin soulbond), an indestructible lord (Knight Exemplar, modelled since 12-19), protection by
   sacrifice (Dauntless Bodyguard: an instant-speed answer in the responder window), battle cry, tokens per attack
   (Adeline, Hero), Basri, Swords and Unexpectedly Absent. It has the fewest stage 1->2 items of any goldfish candidate
   (4 notes) and the cheapest goldfish (56 ms). Its CPU risk is the lookahead block search on wide boards (cost ledger:
   ~80% of Merfolk's own search).
6. **Discard Land Destruction (control; alternate for 8 Rack).** Random discard (Hymn, Mind Twist, Specter: no H5 pick
   search, so cheaper than 8 Rack) plus land destruction (the W3-LDF forecast, built), plus fast threats. As a swap it
   trades the hand-size clock and Bridge for LD. Its ledger lists G2 (fetch in response to LD) and G5 (Tourach
   projection) as gaps.
7. **Soldiers (alternate for White Knights).** The strongest test of the control decks: Thalia taxes every noncreature
   spell (Delver, 8 Rack, Dragonstorm, Cyclone, MBurn), Esper Sentinel punishes the first noncreature spell, Cavern of
   Souls makes Champion uncounterable, Ranger-Captain stops a counter or a Dragonstorm, and Cathar Commando kills Bridge,
   Rack, Medallion or a Wave at instant speed. But it has 15 goldfish-inert notes, each a new cross-side mechanism, so
   it is the largest stage 1->2 job on this list. It also shares Merfolk's Vial + tribal-land package.
8. **Counterspells (control; alternate for Delver).** The purer control deck, with Force of Will (pitch), Snapcaster
   (flashback: W3-ZN), Miscalculation (the R-2 tax-counter prune question) and Archmage's Charm (steal: W3-CC). Its
   costs are long games and more open USER questions (CS-0..CS-6).
9. **Swamps (control).** Discard, two walkers and instant removal (the R-9 window question). It is the only control
   deck with a duel run already, but it overlaps 8 Rack on discard, and Worldfire and Witch's Cottage add surface.
10. **Breaching Dragonstorm (alternate for Dragonstorm).** The cheapest deck there is (23 ms goldfish), and it already
   has EE-gauntlet duel work. But Creative Technique's demonstrate gives the OPPONENT a free cast off their own library,
   which is a new cross-side engine path ("the ENGINE boundary" in its card note), and a T3.0 goldfish clock may
   dominate the set until the control decks are strong.
11. **Goblins.** Protection from blue (Piledriver vs Delver and Merfolk), Chainwhirler's ping-sweep, Siege-Gang. But it
   is a third red deck and costs 1,667 ms in goldfish.

**If the USER wants only ONE control deck:** keep Delver Counterspell, and put Soldiers (or Goblins) in 8 Rack's place.
Hidden-hand discard then stays unvalidated until a later set. Discard-based 1v1 play is the largest built-but-untested
machinery on the branch, so I recommend two.

## 6. Stage 1->2 work packages per deck

Stage 2's exit test (`duel-small-set-stages.md`): no `unsupported:` duel lines, no aborts, and every card's cross-side
effect modelled (targets, answers, instant-speed windows) against every other deck in the set. Each package follows the
fix-brief rules: an `EnvOn` flag (default ON for a correctness fix or sound fold with a unit test, OFF for a prune), a
unit test, and a repro manifest. Per the 12-28 rule, agents write code by inference, and CPU runs on one combined
branch.

Generic package G0, for every new deck (about 1 agent-day each, mostly reading):
- **G0a audit.** Every bracket note in the list's `cards.json` entries, re-read for the duel (the "inert: no blockers /
  passive opponent" clauses above). Classify each as live, fixed since, or a gap. This is the round-2 audit shape
  (`duel-audit-round2.md` section 2) applied to one deck.
- **G0b provider.** Fill the stub `src/ai/duel/<Deck>Duel.{h,cpp}`. The likely hooks: `SearchesFixedBurnTargets` /
  `PrunesOwnFixedBurnTargets` (burn-target axis), `IsLockOrComboPiece`, `SearchesOpposingEtbTargets`, the land
  thresholds (`EarlyLandThresholds`, mana-counted per the 01-02 ruling), the basics-vs-punisher order, and the
  `DuelOpponent()` profile bits.
- **G0c USER-owned drafts, asked up front.** A cast order (full list, one item per position), the main-1/main-2 split
  under the X-1 "main 1 only when it impacts combat" ruling, the discard buckets (which are also the keep model, per the
  12-26 doctrine), and 2-4 heuristic proposals with the perf or quality reason for each (the stage-3 "heuristics up
  front" step).
- **G0d threat tiers.** The deck's row in the threat tiers and the per-deck owner valuation (the valuation design on
  `wip/duel-valuation`) for the other 9 decks' removal and discard.

Deck-specific packages:

**Delver Counterspell**
- D1 Counter targeting and hold-vs-deploy: the DC-5 per-opponent counter priority is an ORDER; the hold decision uses
  the `duel-hold-vs-deploy.md` H0-H6 fan, and its R-4 approximation question is open. Files: `src/duel/DuelHold.cpp`,
  `src/ai/duel/OpponentResponses.cpp`, `src/ai/duel/OwnInstantWindow.inc`.
- D2 Opponent-end-step flash (Gearhulk, with its graveyard recast) and Cryptic's tap mode at the opponent's beginning of
  combat. The ledger says the modal window exists (OpponentResponses ModalWindows); verify both in games.
- D3 Sublime Epiphany countering an activated or triggered ability (X-11): today this works only at Cyclone's cycling
  site. Extend it to Craterhoof's ETB, Vial activations and the Wave.
- D4 Delver's upkeep reveal is PUBLIC information for the opponent's NC model (`m_public_known`,
  `MTG_DUEL_NC_REVEALFIX`). Check that it crosses, and check Baral's loot trigger on a countered spell in both
  processes.
- D5 R5: the tax payment (Spell Pierce, Hexcatcher) as a searched choice node (R-2; the default keeps the USER's
  prune), with its A/B.

**8 Rack** (`analysis-8 Rack.md` section 6 numbering)
- R1 = S3, Bridge in the duel estimates: `BeginCombatProjectedDamage`, `OpponentVisibleDamageThisTurn`, the public hand
  count on the wire, and the forecast's projected attack honouring `cant_attack_mask`. `src/duel/DuelChannel.cpp`
  (DefenderLeaf already has the race-clock half).
- R2 = S4, the Rack clock: FC-HAND, i.e. the forecast records the opponent's hand size at each of its upkeeps and
  charges Σ max(0, 3 − hand) per Rack plus 3 per Affliction at ≤1 card. A forecast death is a win line in the
  existing currency. Files: the forecast record in `src/duel/DuelChannel.h`, `PlayForecast` in `src/duel/DuelRunner.cpp`.
- R3 = S5: Liliana in the leaf (gated on the USER-owned `MTG_DUEL_PW_LEAF`) and Pack Rat's end-step and after-attackers
  windows, plus the Mutavault block animation.
- R4: validate H1-H6 in games: the first reads of `[blind-outcome] ... duel_discard_pick` (`MTG_BLIND_TRACE=1`), then
  the prepared hidden-hand A/B (`build/scratch/bigq/hiddenhand_{on,off}`). Extend it with 8 Rack and DLD rows before
  running it.
- R5: 8R-6, game 1 only (no sideboarding route exists). Carried as the USER's question; the default is game 1.

**Dragonstorm**
- S1 Storm count across players: an opponent spell cast in a response window during our turn must raise our
  `spells_cast_this_turn` before Dragonstorm resolves. Its copies are not cast, so they are uncounterable. Check the
  exchange path (`src/duel/DuelXOp.cpp`) and the wire (`DuelWire.cpp:586`).
- S2 Scourge of Valkas's ETB ping "any target" collapses to the face in goldfish. In the duel, opt in to the target
  axis, as `DragonsDuel` does (`SearchesFixedBurnTargets` / `PrunesOwnFixedBurnTargets`).
- S3 Karrthus "gain control of all Dragons" is inert; it is live only against another Dragon deck. Record that none is
  in the set of 10, so no work is needed.
- S4 Lotus Bloom suspend must be public to the opponent's NC model (the replaylog agent flagged that suspend was
  missing from the trace JSON, a minor item).
- S5 Apex of Power and Irencrag Feat ("only one more spell this turn") with opponent responses in between: read-check
  the restriction's scope.

**Mill**
- M1 Recheck the EE-gauntlet items against the other 8 opponents: Archive Trap's free cost when ANY opponent searched
  (Stompy's Worldly Tutor, Cyclone's fetches); Drown in the Loch's count is the target controller's graveyard, with the
  opponent's graveyard growing mid-turn; Surgical ranks the real list (WP18b).
- M2 Decking must be visible in the opponent's forecast: its own library count, public, reaching 0 on its draw. The NC
  sampler must not invent library cards beyond the public count.
- M3 Hedron Crab / Ruin Crab landfall targeting (self vs opponent) is searched, not picked. Check it, with the no-greedy
  audit.

**White Knights**
- W1 Dauntless Bodyguard's sacrifice as a responder-window answer to removal or burn on the protected creature. This is
  new for the window menu (`OpponentResponses.cpp`).
- W2 Silverblade Paladin soulbond pairing, searched at ETB, and its double strike in the block search.
- W3 Adeline and Hero tokens, created attacking, inside the lookahead's projected attack and the forecast.
- W4 Basri as a walker: attacks on it, and blocks to defend it, under the existing walker machinery.

**Cross-set items** (they come from the merge, so they belong to no single deck):
- X1 Protection from a colour in the opponent's model (Tourach for DLD; Piledriver for Goblins). It is fixed in combat
  and O-Ring/Wave targeting by the DLD work (its ledger section 6); re-audit once the 10 are fixed.
- X2 Each new deck's row in the USER-ruled cross-deck rules: basics vs burn (fetch targets order basics first when
  MBurn is the opponent), EE attacking with its Wave, land-hate order vs Merfolk.
- X3 The viewer: stage 4 exposes all five current decks on the human side (`tools/play/duel.js`,
  `server.js::resolveDuelEe`, `index.html::duelCfg`). Generalise it to the deck list, not to 10 hard-coded names.
- X4 `scripts/verify_duel_small_set_census.py` asserts 20 ordered pairs: make N decks give N(N-1) ordered pairs (90
  for 10).

## 7. The staged plan

Phase numbering follows the USER's stages. **No CPU until the current 5 pass stage 3** (a review round with no
game-deciding defects, per the set11 landing rule). Phases N0 and N1 below are inference and code writing, so they can
start now.

- **N0 (now, inference).** The G0a-G0d packages for the 5 new decks, with their drafts and USER questions written up
  front. Output: one ledger per deck (Delver, 8 Rack and Discard LD already have one; Dragonstorm, Mill and White
  Knights need a duel section), plus the packages of section 6, written as code on `wip/` branches.
- **N1 (stage 1 -> 2, integration).** One combined branch adds the 5 packages to the then-current duel tip. One burst
  build. The first CPU is a **sanity census**: each new deck against the other 4 new decks AND the current 5, 1 deal
  x both seats. That is 10 intra + 25 cross pairings = 70 games, ~57 CPU-h (section 8), about 3 h wall on 20 threads
  plus tail. It gates stage 2 (no aborts, no `unsupported:`). The cross games are included here on purpose: a new deck
  against a mature deck has one unknown side, so defects attribute cleanly. This is a test input, not yet the set-of-5
  work the USER ordered.
- **N2 (stage 2 -> 3 within the new 5: the 10 intra pairings).** Review rounds shaped like set6-set11: 2 fresh deals x
  both seats = 4 games per pairing, so 40 games per round (~29 CPU-h at the projected intra mean of 2,570 CPU-s). One
  Opus reviewer per pairing, then fix agents, then the next round. The current 5 needed six rounds (set6-set11) before
  one came back clean, so plan for 4-6 rounds here: about 115-175 CPU-h in all, plus the fix-agent inference. In
  parallel: the claude-play duel sweep per new deck (15-20 games each, Opus drivers per the fan-out rule), and the
  up-front heuristics measured as held-out A/Bs sized to the effect. The USER decides each default.
  Exit: a round with no game-deciding defects on the 10 intra pairings, audits clean, USER levers decided.
- **N3 (combine: the 25 cross pairings).** The same loop on the 25 cross pairings. One round is 100 games, ~86 CPU-h at
  the projected cross mean of 3,080 CPU-s, and its reviews fan out to 25 reviewers (or 13 with two pairings each). Plan
  3-4 rounds, fewer than N2 because the current 5 are mature by then. The current 5's own 10 pairings re-run in the same
  pooled batch at 1 deal per round as a regression guard: 20 games, ~17 CPU-h.
- **N4 (the set of 10 at stage 3).** One pooled census of all 45 pairings (section 8 sizes it), then stage-4
  preparation: the curated review games per pairing, play-vs-deck for all 10 in the viewer (from the primary checkout
  only), and the standing tier (section 9) extended to the 10.

**Ordering within one pooled batch.** Every round runs as ONE `mtg --batch` (the "waves are a loop" rule), ordered by
expected cost so the dearest games (EE x 8 Rack, EE x Delver, Delver x 8 Rack) start first and the tail is as short as
it can be.

## 8. Census and review sizing, CPU projection

**Model.** On the set11 base games, a log-additive fit per pairing gives a mean CPU per game of about c · f_A · f_B,
with c = 1,506 CPU-s and f = EE 3.22, Cyclone 1.44, Merfolk 0.94, Stompy 0.48, MBurn 0.48. This is a factor-of-2 fit:
EE-Cyclone measures 15,954 against 7,008 predicted, a real interaction term (Cyclone's counterfactuals of EE, cost
ledger section 2f). For new decks, f is my estimate from the deck's shape, given as a range. For EE rows I add a x1.3
premium for EE's forecast and counterfactual cost. **Treat every projected number as ±2x.** The first sanity census
(N1) replaces the f guesses with measurements.

Projected mean CPU-s per game (measured for the 10 current pairings):

| Pairing | CPU-s | Pairing | CPU-s | Pairing | CPU-s |
|---|---|---|---|---|---|
| EE - Cyclone (m) | 15,954 | EE - 8 Rack | 15,760 | EE - Delver | 12,608 |
| Delver - 8 Rack | 7,530 | EE - Mill | 6,304 | Cyclone - 8 Rack | 5,422 |
| EE - Merfolk (m) | 5,031 | EE - Dragonstorm | 4,413 | Cyclone - Delver | 4,337 |
| EE - White Knights | 3,782 | 8 Rack - Mill | 3,765 | Merfolk - 8 Rack | 3,539 |
| Delver - Mill | 3,012 | Merfolk - Delver | 2,831 | 8 Rack - Dragonstorm | 2,636 |
| EE - Stompy (m) | 2,551 | 8 Rack - White Knights | 2,259 | Cyclone - Mill | 2,169 |
| Delver - Dragonstorm | 2,108 | Stompy - 8 Rack | 1,807 | MBurn - 8 Rack | 1,807 |
| Delver - White Knights | 1,807 | Cyclone - Dragonstorm | 1,518 | Stompy - Delver | 1,446 |
| MBurn - Delver | 1,446 | Cyclone - MBurn (m) | 1,427 | Merfolk - Mill | 1,416 |
| Cyclone - White Knights | 1,301 | Merfolk - MBurn (m) | 1,070 | Dragonstorm - Mill | 1,054 |
| Merfolk - Cyclone (m) | 1,051 | Merfolk - Dragonstorm | 991 | Mill - White Knights | 904 |
| Merfolk - White Knights | 849 | EE - MBurn (m) | 841 | Stompy - Merfolk (m) | 760 |
| Stompy - Mill | 723 | MBurn - Mill | 723 | Cyclone - Stompy (m) | 646 |
| Dragonstorm - White Knights | 633 | Stompy - Dragonstorm | 506 | MBurn - Dragonstorm | 506 |
| MBurn - Stompy (m) | 441 | Stompy - White Knights | 434 | MBurn - White Knights | 434 |

Totals over one game per pairing: current 10 = 29,772 CPU-s (mean 2,977), cross 25 = 77,072 (mean 3,083), intra 10 =
25,707 (mean 2,571); all 45 = mean **2,946 CPU-s**.

**Per-deck mean over its 9 opponents** (the census cost cap is 3x EE-vs-Stompy; at the set11 measurement of 2,551
CPU-s the cap is ~7,650): EE 7,472, 8 Rack 4,947, Delver 4,125, Cyclone 3,758, Mill 2,230, Merfolk 1,949, Dragonstorm
1,596, White Knights 1,378, Stompy 1,035, MBurn 966. **EE sits at the cap in a set of 10** because EE's pairings are
the dear ones. The pinned yardstick is the USER's, so this is information for now. It also says EE's cost work (the
cost ledger's P0-P7) pays off across the whole set of 10.

| Run | Games | CPU-h | Wall on 20 threads (+ tail) |
|---|---|---|---|
| N1 sanity: 35 new pairings x 1 deal x 2 seats | 70 | ~57 | ~3 h |
| N2 one review round: 10 intra x 4 games | 40 | ~29 | ~1.5 h (+ a 4-8 h single-game tail) |
| N3 one review round: 25 cross x 4 games + 10 current x 2 | 120 | ~102 | ~5 h |
| N4 census, 45 pairings x 2 deals x 2 seats | 180 | ~147 | ~7.4 h |
| N4 census, 4 deals | 360 | ~295 | ~15 h |
| N4 census, 10 deals (the census-tier default) | 900 | ~736 | ~37 h |

**The tail.** The wall limit is the slowest single game, not the sum: set11's max base game was 22,370 CPU-s (6.2 h
on one core), and lever arms reached 49,087. Expect 8 Rack and Delver games against EE in that range until their
prunes exist. So every round goes into the preemptible big-job queue (`bigq`, `mtg.kab`, `--resume`), and the
per-move 60 s cap (USER) is the real defence.

**Review sizing (inference).** One Opus reviewer per pairing per round, as in set11 (10 reviewers for 10 pairings).
N2: 10 reviewers a round. N3: 25 (or 13 with two pairings each). Each reviewer reads about 4 full traces. The
reviewers' findings come back through a FIX-QUEUE, as in set11.

## 9. A standing duel regression tier for the set of 10 (proposal)

This extends the X-3 census tier designed on `wip/duel-census-tier` (not yet integrated: `scripts/duel_census.py`,
`scripts/duel_census_triage.py`, `test/duel_census_tier.json`, the response digests `a_rdigest` / `b_rdigest`,
slot-keyed seeds `seed_base + 1000 * slot + d`, resumable and preemptible). As written, that design has every new
deck play only the five small-set decks. For the set of 10, I propose every pairing, in two levels, matching the
goldfish tiers' cadence (the USER, 2026-10-10: overnight is occasional, usually once a day, never between fixes):

- **Duel smoke (per landing of duel code).** 45 pairings x 1 deal, ONE seat per pairing (the seat alternates by pairing
  index, so each deck plays about half its games in each seat), truncated at round 4 with `stop_after_round`. The gate is
  the digest and the response digest per game: detect, do not judge. Cost: 45 games at ~35% of a full game's CPU (the
  early rounds are cheaper; an estimate, to measure), ~13 CPU-h, **~40 min wall on 20 threads**. A moved digest goes to
  the judge (below) only for the games it names.
- **Duel overnight (occasional, about once a day at most).** 45 pairings x 2 deals x both seats = 180 full games,
  ~147 CPU-h, **~7.4 h wall on 20 threads**, inside the goldfish overnight's 8 h envelope. Run it through `bigq` so a
  burst build pre-empts it. It accepts everything landed since the previous run in one pooled run.
- **Judge (X-3 / X-3b).** For every game whose digest moved: the same seeds, the new binary against the old
  (`opponent_bin`, split route; `route-check` says where the split is faithful). A win -> loss game gets a root-cause
  packet (`duel_census_triage.py packets`) and an Opus verdict. **Every behaviour-changed game** gets an inference verdict
  even when the result did not change (X-3b). The USER sees a question only for the rare case the verdicts cannot
  settle.
- **Cost cap per deck:** the census tier's rule, a deck's mean CPU per census game ≤ 3x the pinned EE-vs-Stompy
  yardstick, measured in the same pooled run. Section 8 projects EE itself at the cap in a set of 10, so measure that
  first.
- **Slots:** the current 5 keep their census-tier slots; the new 5 take the next five, and a slot is never renumbered.
  Adding a deck adds its games and moves none.
- **What the tier is not:** a quality A/B. A lever still earns adoption through a held-out A/B scoped to the decks it
  moves (the overnight rule), and a lossy prune still needs the USER's agreement.

**Dependency:** land `wip/duel-census-tier` (it waits on an integrated tip; its handoff is
`logs/duel/census-tier-handoff.md`), and generalise `verify_duel_small_set_census.py` to N decks (X4 above).

## 10. Engine capability map for the new 5

| Capability | Forced by | State on int13ke | Where |
|---|---|---|---|
| Hidden-hand targeted / random / owner-choice discard | 8 Rack (DLD, Swamps) | built H1-H6, default ON; no game read yet | `src/duel/DuelZoneWire.cpp` ZoneReadsOf, `src/core/OpponentDiscard.h`, `src/duel/DuelLandForecast.cpp`, `src/ai/NcK.h` RootKey, `logs/duel/duel-hiddenhand.md` |
| Hand-size clock in the forecast (FC-HAND) | 8 Rack | designed (S4), not built | forecast record in `src/duel/DuelChannel.h`; `PlayForecast` |
| Attack static keyed to hand size | 8 Rack | built in the executor and rollout (R8-E); duel estimates partial (S3) | `BridgeForbidsAttack`; DefenderLeaf |
| Counter wars (exchange) | Delver (Mill, Cyclone) | built R4 (`DuelXOp`), R5 tax payment not built (R-2) | `src/duel/DuelXOp.cpp`, `OpponentResponses.cpp` |
| Hold-vs-deploy | Delver | designed (`duel-hold-vs-deploy.md`), partly built | `src/duel/DuelHold.cpp` |
| Opponent splits piles (FoF) | Delver | built (P8) | X-10 opponent-choice model |
| Storm across players | Dragonstorm | wire sync at the turn boundary only; mid-turn to check | `DuelWire.cpp:586`, `DuelProc.cpp:195` |
| Decking win | Mill | built | `player_lost_on_draw`, `DuelChannel.cpp:5737` |
| Protect-by-sacrifice in a window | White Knights | not in the window menu | `OpponentResponses.cpp` |
| Walkers (attack, defend, loyalty) | 8 Rack, White Knights (and MBurn today) | built; `MTG_DUEL_PW_LEAF` OFF (USER-owned), `MTG_DUEL_PW_SPEC` ON | walker SBA / attacks |

## 11. Risks

- **The engine cost growth repeats.** Between a7036f46 and e01ddc579 the same census games got 1-7x dearer
  (census-tier doc section 4). Two new interactive decks put more weight on the responder windows and counterfactual
  replays, the costs no budget sees (cost ledger: 24% + 5% of set9). The cost ledger's P1-P3 prunes matter more with
  the new decks than without them.
- **Long games.** 8 Rack's slow clock and Bridge, and Delver against EE, can run to the 15-turn cap. Read the turn-cap
  hit rate in N1 before sizing N2. Under the win% objective a capped game is a non-win for both sides.
- **The K-sample hand cost.** H5 runs n searches per real Thoughtseize or Inquisition, plus hand-edit forecast replays.
  It is unmeasured.
- **Attribution during the merge.** The N1 cross games and the current-5 guard rows in N3 keep one mature side in
  most games.
- **The f guesses can be off by 2x.** N1 replaces them, and section 8's table is re-projected from N1 before N2 is
  sized.

## 12. Questions for the USER (each has a default; nothing waits on them)

1. **Which 5 decks?** Recommended: Delver Counterspell, 8 Rack, Dragonstorm, Mill, White Knights. Either choice changes
   every later run, so this is the USER's pick. Default: the recommended 5. Inference work (N0) starts on them, and no
   CPU is spent before the current 5 pass stage 3 anyway.
2. **One control deck or two?** Two gives both built-but-untested duel routes (counter wars and hidden-hand discard) a
   deck that depends on them. With one, I would keep Delver and add Soldiers (or Goblins) for 8 Rack. Default: two.
3. **Delver Counterspell or Counterspells as the counter deck?** Delver: 13 cards, a clock, cheaper games (f ~2.0 vs
   ~3.0), the newer list. Counterspells: Force of Will, Snapcaster, Miscalculation (your R-2 prune), Archmage's Charm,
   and 7 open CS questions. Default: Delver, with Counterspells next (10 shared cards).
4. **White Knights or Soldiers for the white creature slot?** White Knights: 4 stage-2 notes, 56 ms goldfish.
   Soldiers: 15 notes, each a real 1v1 mechanism (Thalia's tax on both players, Esper Sentinel, Cavern, Ranger-Captain,
   Cathar Commando). It is the best stress test for the control decks and about 3x the stage 1->2 work. Default:
   White Knights now, Soldiers in a later set.
5. **Order: the new 5 among themselves first, then the 25 cross pairings?** That is how I read "ending with combining
   those with our current 5", and the plan follows it (N2 then N3). The one departure: the stage-2 sanity census (N1)
   also plays each new deck against the current 5, one deal each, because a mature opponent makes defects attributable.
   Default: as written.
6. **The standing tier for the set of 10** (this extends the open census-tier sizing question): smoke = 45 truncated
   games per landing (~40 min), overnight = 180 full games, occasional (~7.4 h). Default: as proposed, once
   `wip/duel-census-tier` lands.
7. **The census cost cap with 10 decks.** EE's per-deck mean projects at ~7,470 CPU-s, about the 3x EE-vs-Stompy cap
   (~7,650), because its pairings with the new interactive decks are the dearest. The yardstick is yours. Default: keep
   the yardstick and the cap, and treat EE's pairings as the first cost target (cost ledger P0-P3) if N1 confirms the
   projection.
