# Curses -- per-deck analysis ledger

Deck: `decks/Curses/Curses.cod` -- the USER's PHYSICAL list of 2026-12-26 (it replaced the 2026-12-24 list, which the
USER found out of date; that one is `decks/Curses/Curses-old.cod` in the primary checkout and was never a shipped
version). 60 cards, Jund (B/R/G). Branch `wip/curses-20261224-claude` (worktree `.claude/worktrees/curses-20261224-claude`,
based on `6e02b7a85`). This is the deck's FIRST version; any later list change (e.g. a screen) is a new version (USER).

List (main, 60): Cruel Reality 1, Curse of Bloodletting 2, Curse of Fool's Wisdom 1, Curse of Misfortunes 4, Curse of
Thirst 4, Brainspoil 3, Kodama's Reach 4, Jokulhaups 4, Savage Lands 4, Wildfire 1, Lightning Bolt 3, Birds of Paradise
4, Utopia Sprawl 4, Toxic Deluge 1, Overgrown Tomb 3, Blood Crypt 1, Stomping Ground 2, Bloodstained Mire 2, Wooded
Foothills 4, Mountain 2, Swamp 2, Forest 4.

Change from the 2026-12-24 list (MAIN): Curse of Death's Hold 1 -> Curse of Fool's Wisdom 1 (NEW card); Curse of the
Pierced Heart 1 -> Cruel Reality 1 (NEW card); Brainspoil 2 -> 3; Diabolic Tutor 1 -> 0; Bloodstained Mire 3 -> 2;
Wooded Foothills 3 -> 4.

Sideboard: Diabolic Tutor 1 (`<zone name="side">`; the loader puts it in `deck.sideboard`, never the library; no wish
in the list, so it is unreachable) -- USER: it "will stay out for now". Oracle text: `logs/curses/scryfall_oracle.txt`
(Scryfall, 2026-12-24); Cruel Reality and Curse of Fool's Wisdom re-fetched from Scryfall 2026-12-26 (quoted in
test_curses.cpp's header).

Plan of the deck: ramp (Birds, Sprawl, Kodama's Reach), put Curses on the opponent (Misfortunes tutors another
differently-named Curse onto the battlefield each of our upkeeps; Thirst deals damage = Curses attached at the
opponent's upkeep; Bloodletting doubles damage to the cursed player), and Jokulhaups / Wildfire wipe lands while
the Curses (enchanting a PLAYER) survive.

## Stage status

| stage | status |
|---|---|
| 1 coverage | done: 10 missing (the 10 new cards above); sideboard none; fetch-hold review owed (Mire, Foothills) |
| 2a-2c research | done (6 research agents, drafts in `logs/curses/drafts/`, gitignored scaffolding) |
| 2 integrate | int-a1 done (bba93623e..819a5b7e6); int-b land wipes done on wip/curses-landwipe-20261224-claude 21a1f423b, cherry-picked as 6d99fd030; int-a2: land-wipe wiring ec3b1255a, Misfortunes + Bloodletting (see the per-card rows) |
| 2c-ter viewer / 2d review / 2d-bis audit | all 10 cards (table below); audit_viewer_decisions --no-sweep, provider_audit --check run by int-a2 |
| 3 coverage clean | done (int-a2): missing = [], every card `full`; audit_card_costs rc 0 (14/14 match) |
| 4 baseline profile / 4a provider | HISTORICAL DONE c8df4fc03 on 1e2d98227, analyzer seed20261228, completed12-28 19:01:30UTC; profile SHA2569315f25d89f85a44a7a17761094f501f636667033405f65f7120a4aa1fe40cd8. Cost diagnostic NO_COST_INTERACTIONS, flat discard STATUS_QUO_OK, provider policy PASS. FINAL canonical baseline regeneration is OWED after the later AI/bucket fixes, on final combined source with freshPGO; root owns it. Baseline card scores/static settings only, no keep/mulligan-profile generation or value leaf. |
| 4-bis / 5j suite | OWED: cost bar 0.65x Hinata excl. bottoming (USER 12-24). FIRST READ (5f, 2026-12-25, snapshot 2c46341d9, one pooled batch, d5 b20 = the no-profile play shape, seed 2002, **20 games per deck**, contended box): Curses excl. bottoming **4.48 s CPU/game vs Hinata 26.6 s (b20, same batch) = 0.17x** (wall 5.21 vs 31.5 s = 0.17x); bottoming = 86% of Curses' cost (4 mulligan games of 20). Small heavy-tailed sample: confirm on the suite's pooled cost run. Details `logs/curses/perf-5f.md` |
| 5 verify | See Codex landing verification below. Final label40/40 autonomous digest-identical; pre-bucket 5a80 games zero flags; 5b100 paired depth rows sane; external Claude-play16 games, both flags fixed. Full tie-break, final bucket verification and suite GT accept remain in progress. |
| NEW LIST (2026-12-26) | Cruel Reality + Curse of Fool's Wisdom implemented (cards.json, both worlds, tests -- per-card rows below); cast order re-ranked (below); audit_card_costs --deck rc 0 (14/14 match); audit_card_fields: the two missing Scryfall snapshot rows were refreshed12-28; static verify card_fields PASS. New-list Stage4 baseline completed as c8df4fc03 (row above). Historical tests below predate the landing verification and are retained as earlier evidence. TESTS (2026-12-26, new list, Release build in the lane): mtg-curses-test 51/51 (2464 assertions; 7 new cases), mtg-curses-landwipe-test 53/53 (7447); all 10 `test/scenarios/curses_*.json` PASS unchanged; FULL mtg-test 5577/5577 (4,071,325 assertions, 0 failed). Both patches applied without modification. analyze_deck --coverage-only on the new list: missing = [], 22/22 main-zone cards `full`; sideboard (Diabolic Tutor) unreachable and not scanned (no mainboard card fetches from outside the game). |
| CI (Windows) | runs 51711906989 / 51722739956 FAILED: 4 new assertions in test_landfall / test_cyclone_sound_folds (unstamped `deck_has_land_wipe` default TRUE) -- fixed a1ef0c560 (local 39/39); test_cantrips + test_pirates_provider failures are PRE-EXISTING on the base branch (run 51598822414). Verdict on a1ef0c560: run 51752443940, pending |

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

## Future screening candidates (not in the first version)

* **Grim Tutor in Diabolic Tutor's slot** (USER 2026-12-26: "Realistically Grim Tutor would probably be better in that
  place anyway."). Measuring a tutor fairly needs a better control model or the 1v1 duel mode: against the passive
  goldfish a tutor's value is mostly speed to the Curse lock, and the goldfish under-credits that lock (the Jokulhaups /
  Wildfire bracket notes below), so a goldfish screen would under-value it. Any list that comes out of a screen is a
  new version (`decks/Curses/v<N>-<slug>/` archiving, references moved with it).

## Cast order (USER 2026-12-26; one item per line, lowest rank first) -- APPROVED as is (USER 2026-12-26)

`CursesProvider::CastOrderRank` / `CursesListCastRank` / `CastOrderActionRank` (DecisionProviders.cpp). Every nonland
card of the main zone (13 names) has its own rank, asserted by test_curses.cpp ("every nonland card of the decklist has a
distinct explicit cast-order rank", which loads the decklist, checks the 60-card main and that Diabolic Tutor is not in
it). A card outside the list (the old list's Pierced Heart / Death's Hold: rank 17; Diabolic Tutor: Generic; another
wipe or mana card: `CursesWipeCastOrderRank`'s params-keyed fallback, unchanged) falls back, ties broken by name.

1. Jokulhaups (rank 1) -- USER: first; the Curses survive it and every later cast is paid from its float.
2. Wildfire (rank 2) -- USER 2026-12-26: "treat it the same as Jokulhaups". A land / Sprawl host put before it may be among its four sacrificed lands (the pick chooses); one put after it survives. (The old agent order put it after the land drop / Sprawl / Reach by weak dominance; superseded by the ruling.)
3. *[land drop]* -- USER: second if possible. Not a rank: the searched land-position axis (`Plan::land_slot`; Jokulhaups and Wildfire are both `PutsLandfallWatcher`s, `deck_has_land_wipe` opens `LandOrderMatters`, `LandSlotWatchersFirst` puts the watchers first) offers "land first", "land right after Jokulhaups" and "land right after Wildfire"; ordering only, all stay searchable.
4. Utopia Sprawl (rank 3) -- USER: right after those (mana-neutral early).
5. Brainspoil TRANSMUTE (action rank 4) -- USER: "transmute earlier". An activation, ranked through `CastOrderActionRank` and applied at this position inside a plan (`TransmuteInCastSequence`, below), so the found card is in hand before the plan casts its Curses.
6. Curse of Bloodletting (10) -- before every damage spell, so it doubles this main's Bolt.
7. Curse of Thirst (11) -- the Curses enchant a player and have no enter trigger, so order among them is free; fixed in the Misfortunes front order (USER-APPROVED 2026-12-26: "Yours is fine").
8. Cruel Reality (12) -- same reason, Misfortunes front order.
9. Curse of Fool's Wisdom (13) -- same reason, Misfortunes front order.
10. Curse of Misfortunes (14) -- last Curse (it adds nothing this turn).
11. Lightning Bolt (20) -- after Bloodletting (doubled); first targeted spell (cheapest).
12. Brainspoil CAST (21) -- targeted removal before mass removal. The cast is PRUNED by default (USER, below); the rank serves human play and the `=0` arm.
13. Toxic Deluge (22) -- mass removal after the targeted spells.
14. Kodama's Reach (45) -- after both wipes (its land survives them).
15. Birds of Paradise (55) -- after both wipes: cast this turn it is summoning-sick and would die.

**How the transmute is placed (ORDER only, no new branch).** Transmute is a from-hand Channel-kind activation, which the
engine used to apply in the TRAILING pass after every cast of a plan. New provider hook
`DecisionProvider::TransmuteInCastSequence` (default false: every other deck byte-identical; CursesProvider: true under
`MTG_CURSES_TRANSMUTE_IN_ORDER`, default ON, heurarm slot): the MAIN plan's transmute is inserted into the realised cast
order at its `CastOrderActionRank` (item 4) AFTER every cast decider has run (`InsertSequencedTransmutes`, ManaPayment.cpp
-- the casts keep exactly their order, payability walks and line sequence), dispatched through the existing trailing
dispatcher as a one-action slice (the human-order interleave's route), and dropped from the main trailing pass. Both
apply worlds do this at the same point (ApplyPlanDirect's two canonical sections; AIEngine::TakeTurn's twins), so the
rollout and the executor stay in lockstep. Not changed: a breakpoint continuation's transmute, a searched / human
(explicit) order and human play keep the trailing pass; a truncating breakpoint before it leaves it to the trailing pass.
WHAT IT DOES AND DOES NOT CHANGE: plans and their action sets are unchanged. The found card still opens the hand-entry
breakpoint (the section window), whose re-solve runs after the plan's casts with the mana they left, exactly as before --
so the outcome difference is the payment order (the transmute is paid before the Curses rather than after; the mana
solver's job) and the library shuffle's position. The line "transmute first, then decide the rest of the main with the
found card" was already reachable as the transmute-only plan plus that re-solve. A truncating breakpoint right after the
transmute (so a plan's other casts are always re-decided with the found card) would be a structural solver change and
lossy where a continuation cannot re-arm (a continuation's own hand entries are sink-gated, e.g. a Reach land fetched
inside it); not done.

Curse of Misfortunes' tutor ORDER (the beyond-horizon pick and the fan's first branch; the search decides in the window),
also full: Bloodletting > Thirst > Cruel Reality > Curse of Fool's Wisdom > Misfortunes (never legal while its own name
is attached). AGENT ORDER: Bloodletting doubles every later hit; beside it Thirst already deals 6+ a turn; Cruel Reality
is 5 life (or a spawn) a turn; Fool's Wisdom 2 a turn.


## The Curse clock and the situational Misfortunes order (USER 2026-12-26, third round)

**The clock (replaces "a qualifying Curse is on board" for BOTH Jokulhaups and Wildfire; LOSSY, USER-owned).**
`CursesWipeGateRefuses` opens the gate iff `CursesProjectedKillUpkeep(s, controller, N) > 0`: the Curses we control
already attached to the opposing heads kill within N opposing upkeeps after the wipe. N =
`MTG_CURSES_WIPE_KILL_TURNS` (an INTEGER heurarm slot; a manifest `flags` entry may now carry an integer 0..127),
default 4 (the USER's lean); **N = 0 restores the old on-board gate** (a temporary A/B selector until the USER
decides). Projection, per opposing upkeep k = 1, 2, ... from the shared current life, each head summed:
* Curse of Thirst deals the number of Curses attached to that head; Pierced Heart 1; both DAMAGE, times the
  Bloodletting multipliers;
* Cruel Reality 5 LIFE LOSS (no creatures after the wipe: Jokulhaups destroys them, Wildfire's gate still requires a
  full wipe); Fool's Wisdom 2 LIFE LOSS for the head's one draw; life loss is never doubled;
* Curse of Misfortunes adds one Curse at each of OUR upkeeps (so from k = 2): a legal name still in our library, by the
  situational order below with nothing castable (no mana after the wipe) and no creatures;
* Bolt after the wipe is ignored; scheduled spawns are not projected.
The Wildfire full-wipe condition, both per-card switches, and the human / `MTG_UNPRUNED` / `MTG_CURSES_PRUNE=0`
exemptions are unchanged. Unit tests (test_curses_landwipe.cpp, "Curse clock"): Thirst + Bloodletting + Fool's Wisdom
from 20 = upkeep 3; Thirst + Fool's Wisdom = 5; Cruel Reality alone = 4; Thirst alone = no kill within 8; a
Misfortunes fetch case; 2HG; the gate at N = 4 and N = 5. The W5 tests below now pin N = 0 (the old gate).

**The situational Misfortunes order** (`CursesSituationalTutorOrder`; `CursesProvider::CurseTutorOrder`;
`MTG_CURSES_TUTOR_SITUATIONAL`, default on, =0 the old fixed order). ORDER only: the search still branches over every
legal name; this is the first branch and the beyond-horizon pick. The same order drives the clock's projection. It is
computed once per head at the upkeep's first trigger (the same-upkeep order fold stays sound for any order), at
resolution, so the boundary fan's probe and the pinned resolution read the same state.
1. Curse of Bloodletting when it sets up lethal by the next opposing upkeep: a Lightning Bolt castable this turn
   (doubled: 6) plus that upkeep's loss with Bloodletting attached reaches the opponent's life, or (a Thirst attached)
   that upkeep's doubled damage plus other loss does on its own;
2. Curse of Thirst when we hold a Curse of Thirst castable this turn and none is attached (the "Thirst followup");
2a. (`MTG_CURSES_TUTOR_BLOOD_PROMOTE`, USER 2026-12-27, below) Thirst when no damage Curse (Thirst / Pierced Heart) is
   attached to that head and a Curse of Thirst is legal -- preceded by Cruel Reality when the head has no creatures (or
   we hold a castable sweeper) and there is no Thirst followup (the 2026-12-26 refinement keeps precedence);
2b. (same lever) otherwise Bloodletting when a damage Curse is attached to that head, or burn is castable this turn;
3. otherwise the Curse with the largest MARGINAL next-upkeep loss, Loss(attached + X) - Loss(attached): any added Curse
   raises each attached Thirst's count; Bloodletting doubles damage, not life loss; Cruel Reality counts 5 when the
   head has NO creatures OR we hold a castable sweeper (Jokulhaups, Toxic Deluge, a creature-clearing Wildfire), and 0
   otherwise (a creature is there to sacrifice);
4. ties and every remaining name in the order Thirst > Bloodletting > Cruel Reality > Fool's Wisdom (USER 2026-12-27;
   `MTG_CURSES_TUTOR_BLOOD_PROMOTE=0`: the old Cruel Reality > Thirst > Bloodletting > Fool's Wisdom) (then Misfortunes,
   Pierced Heart, the rest).
"Castable this turn" = in our hand and its cost payable from the mana available when the trigger resolves (our upkeep).

**The Cruel Reality restriction on the tutor** (`MTG_CURSES_TUTOR_CR_NEEDS_SWEEPER`, heurarm slot, LOSSY provider
restriction, DEFAULT ON; `DecisionProvider::CurseTutorExcludes`, read by `CurseTutorMenu`, so the boundary fan and the
unpinned pick agree). Onto a head with at least one creature and no castable sweeper, Cruel Reality is taken off the
Misfortunes menu; never the menu's last name; the decline stays pruned (Q11) while a Curse is addable. With a sweeper
it stays a branch (valued 5 for order); a head with no creatures is unchanged. Off in human play, under `MTG_UNPRUNED`
and `MTG_CURSES_PRUNE=0`. Casting Cruel Reality from hand is NOT restricted.
Q15 (USER 2026-12-27, VERBATIM): "15. Sure that makes sense. Naturally we should not skip it if we run out of other curses
to search. Any curse is better than no curse, but it should be skipped if we have options that help our clock." and, on
"helps our clock": "Helps our clock is entirely about a projection. If it doesn't speed it up then we don't need to
consider it. So this means that if we need the life loss now and will just have creatures sacrificed instead it doesn't
help our clock. However, if we are farther out from winning, it might help even with a creature that needs to be
sacrificed first." / "But either way, when no other curses remain you still would grab cruel reality." -> the
restriction stays DEFAULT ON (=0 offers Cruel Reality everywhere) and is now projection-based: a name HELPS THE CLOCK iff
fetching it onto that head makes the projected kill upkeep earlier than fetching nothing (`CursesProjectKill`, the
clock's projection generalised: live creatures and planeswalkers on each head, every Cruel Reality upkeep with one there
is a sacrifice instead of 5, counts carried across upkeeps; Misfortunes' later fetches included; a 12-upkeep window, no
kill = never). Cruel Reality (head with a creature, no castable sweeper) comes off ONLY when it does not help AND some
other legal Curse does; the only name left is always offered. Unit-tested: kill soon (life 2) -> off with Thirst
available; kill far (life 20) -> offered; Cruel Reality alone -> offered; only a non-helping Bloodletting -> offered.
The first build of Q15 (any other name adding next-upkeep loss) is superseded.
Checked: nothing attached, no creatures, no Thirst in hand -> Cruel Reality (5 vs Thirst 1, Fool's Wisdom 2); Thirst + 2
others attached, no creatures -> Cruel Reality (marginal 6) over Bloodletting (marginal 5); with one creature ->
Bloodletting; one creature and a castable Jokulhaups in hand -> Cruel Reality offered and first; one creature and no
sweeper -> Cruel Reality not offered. The second-round reading of "a bunch of critters" as two or more is superseded by the refinement: Cruel
Reality now scores only when the head has NO creatures.

**Measurement (2026-12-26; information for the USER's N decision and the Cruel Reality restriction).** One pooled
`mtg --batch`, box lane 2 slots / `--threads 2` on a contended box, Curses d5 b20 WITH the Stage 4 profile
(df58918ee), held-out seeds 7820001..7820200 (`seed = 7820001+k`, `game_index = k`), 200 PAIRED games, four arms
innermost per game via per-job heurarm `flags`: `k4` (the default: clock N = 4), `k5` (N = 5), `old` (N = 0, the
on-board gate), `crsw0` (N = 4 with `MTG_CURSES_TUTOR_CR_NEEDS_SWEEPER=0`). Every arm runs the situational Misfortunes
order. Binary = c0bda4f66 source. Scratch: `build/scratch/curses-order2/meas/` (manifest.json, ab.out, ab.err,
analyze.py).

| arm | wins | avg win turn | units | CPU s | CPU s excl. bottoming |
|---|---|---|---|---|---|
| k4 (default) | 197 | 6.0100 | 61.7M | 2,634 | 441 |
| k5 | 197 | 6.0100 | 61.7M | 2,758 | 459 |
| old (on-board gate) | 197 | 5.9800 | 64.5M | 2,649 | 460 |
| crsw0 (CR restriction off) | 197 | 5.9750 | 61.7M | 2,851 | 455 |

* **N = 4 vs N = 5: identical** (199 of 200 digests equal, the 200th the same turn). On this sample the 5th upkeep
  never decides a gate.
* **The clock (k4) vs the old gate: net +6 game-turns (worse)**: 11 slower (gi19 7/6, gi66 6/5, gi83 6/5, gi95 8/6,
  gi98 6/5, gi110 6/5, gi119 5/4, gi138 6/5, gi152 6/5, gi156 8/7, gi179 7/6), 5 faster (gi3 6/7, gi37 6/7, gi59
  6/7, gi123 5/6, gi169 5/7); units 0.96x. gi95 is the clean case: the old gate cast Jokulhaups and the lock gave the
  opponent no turns (free_avg 7), winning T6; the clock refused it (the attached Curses did not kill within four
  upkeeps) and the game went to T8.
* **The Cruel Reality restriction (k4) vs crsw0: net +7 game-turns (worse), 7 slower, 0 faster** (gi19 7/6, gi39 6/5,
  gi66 6/5, gi83 6/5, gi98 6/5, gi119 5/4, gi152 6/5); 190 of 200 digests equal.
* **POST-FIX re-run (the land-drop fix, a2a92b47e source; same seeds, arms and settings; `build/scratch/curses-order2/meas2/`)
  -- THESE are the current numbers:**

  | arm | wins | avg win turn | units | CPU s | CPU s excl. bottoming |
  |---|---|---|---|---|---|
  | k4 (default) | 197 | 5.9850 | 61.5M | 3,308 | 530 |
  | k5 | 197 | 5.9850 | 61.5M | 3,403 | 531 |
  | old (on-board gate) | 197 | 5.9850 | 64.8M | 3,302 | 540 |
  | crsw0 (CR restriction off) | 197 | 5.9800 | 61.6M | 3,364 | 533 |

  - N = 4 vs N = 5: identical again.
  - Clock (k4) vs old gate: **net 0 game-turns**, 6 slower (gi83 6/5, gi95 8/6, gi110 6/5, gi138 6/5, gi156 8/7,
    gi179 7/6), 6 faster (gi3 6/7, gi37 6/7, gi39 5/6, gi59 6/7, gi123 5/6, gi169 5/7); units 0.95x.
  - Cruel Reality restriction (k4) vs off (crsw0): **net +1 game-turn**, 1 slower (gi83 6/5), 0 faster.
  - (CPU seconds are higher than the pre-fix run for every arm alike: the box was more loaded; compare arms within a run.)
  - The pre-fix table above is kept as history.
  - Post-fix recovery ladder (`build/scratch/curses-order2/ladder/post/`, k4 arm, binary meas2/mtg): rung 1 (d6 b1000)
    gi95 6, gi110 5, gi179 6 RECOVER; gi83 6, gi138 6, gi156 8 do not. Rungs 2-3 for gi83 / gi138 / gi156 are the
    next step (pre-fix they gave gi83 5 and gi156 7 at rung 2 and gi138 6 even at rung 3).
  - Rungs 2-3 (parent, 2026-12-26): rung 2 (d7 b8000) gi83 5 and gi156 7 RECOVER; gi138 6. Rung 3 (d8 b4000) gi138 6,
    same digest 8dd7496cb092fbe6 at every rung: does NOT recover. Root cause (single-game logs,
    `build/scratch/curses-order2/g138/`): the old gate cast Jokulhaups on T5 with ONE Curse of Thirst attached (1 damage
    a turn) and won on T5 through 9 FREE turns (the opponent stayed locked while Thirst ticked 19 -> 7 and two more
    Thirsts landed). The clock (N=4) refused that cast, so the plan cast a second Thirst on T5 and Jokulhaups on T6, then
    won through 3 free turns. Same mechanism as gi95: under a lock the opponent's upkeeps cost no turns, so the clock
    undercounts a locked wipe. This is the evidence for the proposed amendment (do not count upkeeps while the wipe
    leaves the opponent locked); USER decision pending. Net after the ladder: clock vs old = 1 unrecovered slower game
    (gi138), explained; CR restriction (gi83) recovers.
* **Root causes read from replays (`build/scratch/curses-order2/spot/`).**
  - gi95 (clock vs old gate, 8 vs 6): the old gate admitted Jokulhaups with only Curse of Fool's Wisdom attached; the
    wipe LOCKED the opponent and the free-turn model gave seven free turns, so 2 a draw still won on T6. The clock
    counts opposing upkeeps, but under the lock those upkeeps cost no turns. **Proposed amendment (USER's call, not
    implemented):** do not count an opposing upkeep against N while the wipe leaves that head locked (HeadLocked: no
    land or no nonland card in hand), or open the gate whenever the attached Curses kill at all and the wipe locks.
  - gi119 (5 vs 4 in BOTH comparisons) was an AGENT defect, now FIXED: at our T4 upkeep Jokulhaups was castable
    only with the turn's land drop, so "castable this turn" (read before the drop) said no sweeper, the restriction
    pulled Cruel Reality, Misfortunes fetched another Curse, and the clock then refused the T4 Jokulhaups lock that the
    other two arms cast. `CursesTutorSituationOf` now credits an untapped-entering land in hand while the drop is open
    (+1 mana of any colour); unit-tested. The table above predates the fix; the four-arm batch is being re-run on it.
  - gi39 (restriction vs off, 6 vs 5): the arms diverge at the MULLIGAN BOTTOM (k4 bottomed Wooded Foothills +
    Jokulhaups, crsw0 Jokulhaups + Lightning Bolt): the restriction changes the unpinned Misfortunes pick inside the
    bottoming trials' playouts, which moved the bottom choice; no point of play differs before that.
* **Recovery ladder of the default arm's slower games** (the union of both comparisons, 12 games; rung 1 = d6 b1000,
  rung 2 = d7 b8000, rung 3 = d8 b4000; `build/scratch/curses-order2/ladder/`). Rung 1: gi19 6, gi95 6, gi98 5,
  gi110 5, gi152 5, gi179 6 RECOVER; gi39 6, gi66 6, gi83 6, gi119 5, gi138 6, gi156 8 do not. Rung 2: gi83 5 and
  gi156 7 RECOVER; gi39 6, gi66 6, gi119 5, gi138 6 do not. Rung 3 (d8 b4000): gi66 6, gi119 5, gi138 6 do NOT recover
  (same digests as rung 1: the line is fixed by the gate / the bottom, not by search depth); gi39 not run at rung 3.
  So 4 of the 12 games are unrecovered at the top rung on the pre-fix binary (gi119 explained above and fixed).

## The Curses-working gate on the land wipes (W5; int-a4, 2026-12-25)

A LOSSY narrowing, USER-ruled DEFAULT ON (rulings above). CursesProvider::OffersCastNow -> `CursesWipeGateRefuses`
(DecisionProviders.cpp, beside OffersCastNow), after the sound W1 fold:
* **Jokulhaups** (`MTG_CURSES_JOKULHAUPS_GATE`, default on; heurarm slot): offered only while a Curse of Thirst, a Curse
  of the Pierced Heart (the damage Curses), a Cruel Reality or a Curse of Fool's Wisdom (2026-12-26 list: they take the
  opponent's life every turn -- USER 2026-12-26: "Yes, Cruel Reality and Fool's wisdom both hurt the opponent") or a Curse of Misfortunes that we control
  enchants an opposing player (any 2HG head). Curse of Bloodletting does NOT count alone (it deals no damage; beside a damage Curse that Curse already opens
  the gate, and alone it doubles only a later Bolt, which after the wipe has lost our mana too); Death's Hold does not
  count. "Already on board": the Curse must be on the battlefield in the state the cast is collected from, so casting a
  Curse and then Jokulhaups in the SAME main is not offered (nine-plus mana).
* **Wildfire** (`MTG_CURSES_WILDFIRE_GATE`, default on; heurarm slot; independent of the Jokulhaups switch): the same
  Curse condition AND a full wipe of the opponent: every opposing head on four lands or fewer (exactly the
  `OpponentHeadsLandSacrificeVictims` set) and every opposing nonland creature dies to the 4 damage by the engine's live
  values (marked damage + 4 >= `LethalToughness`, which includes Death's Hold's -1/-1; not indestructible; not protected).
* Off in human play, under `MTG_UNPRUNED`, and under `MTG_CURSES_PRUNE=0`. The search still branches over every admitted
  option; the idle pass is untouched.
* **Every world consults it consistently:** OffersCastNow is read at TurnSolver's single CollectActions choke point
  (TurnSolver.cpp ~50341; the DecisionProvider.h contract: "search, breakpoint continuations, rollouts and d0 re-solves
  inherit them"), so the in-window search, the beyond-horizon playout, the d0 runner and the bottoming trials all see the
  same gate. No other cast enumerator reads NeverCast / OffersCastNow (grep, 2026-12-25).
* Bracket notes added to both cards' `oracle_text` (the goldfish undervalues them; offered only under the gate).

**Lock tests (test_curses_landwipe.cpp, through BOTH worlds' real opponent turn: TurnSolver's
SimulateEndAndStartNextTurn and GameEngine via AdvanceToFirstMainForTest; free turns forced on, hurdles off).** Both
behave as the USER described; no gap found:
* (a) after a Jokulhaups, an opponent holding a land replays it (leftmost land) and, holding a nonland, is NOT locked:
  the round advances (turn 3 -> 4), no free turn.
* (b) no land in hand and no creature: a FREE turn (turn_number stays 3, `in_free_turn`); a land drawn on top breaks it.
* Nuance (the USER's 2026-11-21 free-turn rule, not a gap): a LANDS-ONLY hand replays a land but holds no nonland, so it
  IS locked (HeadLocked = no land OR no nonland card). The flood hurdle deals >= 2 nonlands and the passive opponent never
  casts them, so in a real game this needs the cleanup to have shed them.
* Wildfire: a full wipe (4 lands, a 2/2) locks a land-less hand; a fifth land keeps the round moving.

**Unit / fixture results.** At 63a1fd86e (the binaries built before, never run): mtg-curses-test 40/40 cases (1842
assertions), mtg-curses-landwipe-test 43/43 (6312). At int-a4 (be1a8dea3 source): mtg-curses-test 40/40 (1842),
mtg-curses-landwipe-test 50/50 (7303; +4 lock, +3 gate cases); all 10 `test/scenarios/curses_*.json` fixtures pass.

**Information batch (the USER asked for it as information; the default stays ON, the USER's call).** One pooled
`mtg --batch`, box lane 2 slots / `--threads 2`, contended box; Curses d5 b20 (no profile), held-out seeds
7810001..7810100 (`seed = 7810001+k`, `game_index = k`), 100 PAIRED games, arms adjacent per game via per-job heurarm
`flags` (ON = both gates true, OFF = both `false`). Binary = be1a8dea3 source. Scratch:
`build/scratch/claude-curses/int-a4/ab/` (manifest.json, ab.out, ab.err, analyze.py).

| arm | wins | avg win turn | units | CPU s | CPU s excl. bottoming |
|---|---|---|---|---|---|
| gates ON (default) | 96 | 6.0600 | 32.6M | 2,641 | 474 |
| both gates =0 | 96 | 6.0900 | 70.9M | 4,611 | 674 |

* Net **-3 game-turns with the gate ON** (5 games faster: gi9 4 vs 5, gi27 6/7, gi35 7/8, gi49 6/7, gi56 6/7; 2 slower:
  gi6 6 vs 5, gi24 6 vs 5); win count equal. Units **0.46x**, CPU excluding bottoming **0.70x**; the biggest single saving
  is a mulligan game (gi29: 3.0M vs 31.8M units, 372 s vs 2,077 s wall) -- the no-Curse Jokulhaups lines the 5f perf
  read found at the overrun ceiling in bottoming trials.
* Slower games, read from replays (`spot/`): in BOTH, the OFF arm won by a Jokulhaups cast with Curse of Misfortunes
  already attached (gi6 T5: Misfortunes since T4; gi24 T5: Misfortunes + Thirst) -- a line the gate ADMITS. The arms
  diverge at TURN 1 (gi6: Foothills + Bolt vs Swamp; gi24: Mire + Sprawl vs Tomb + Sprawl), so a different fetch crack
  shuffles different draws. The only difference between the arms is the gate, so the T1 choice moved because the
  beyond-horizon playouts no longer score no-Curse Jokulhaups lines; neither slower game lost a line at the point of
  play. Not a loss of a real line in either game as far as these two replays show.

## Goldfish facts the models rest on

* Passive opponent, 20 life (2HG: 30 team life, 2 heads); real library + hand from the opponent-deck pool; its turn
  is simulated at the END of ours (`core/OpponentDeck.h`): draw + leftmost land + scheduled spawns. Precedent for
  an opponent-upkeep trigger: Mogis (`mogis_opponent_upkeep`).
* FREE TURNS (`MTG_FREE_TURNS`, DEFAULT ON since 2026-11-22; `docs/design/opponent-lockdown-free-turns.md`): an
  opponent with (no lands OR no nonland hand cards) AND no creatures at the end of its turn gives us a free turn;
  gated on the deck lock trait `GoldFishRunner::DeckMayLockOpponent`. Jokulhaups / Wildfire strip opponent lands,
  so a land wipe is NOT pure downside in goldfish here.
* Target / enchant player: USER rule -- enumerate BOTH players; a provider prunes "yourself" only where provably
  never right.

## Per-card status

| card | tier | status | notes |
|---|---|---|---|
| Curse of Thirst | 3 | done f3f5c0f6e | new player-Curse model: plain Enchantment (never is_aura) + `enchant_player`; `Permanent::enchanted_player` 0 us / 1 opp (2HG head 1) / 2 head 2; opponent-upkeep trigger after Mogis in both worlds; damage via `DealCurseDamage` |
| Curse of the Pierced Heart | 3 | done f3f5c0f6e; LEFT THE LIST 2026-12-26 (card model and tests kept) | "or a planeswalker" inert |
| Curse of Death's Hold | 3 | done f3f5c0f6e; LEFT THE LIST 2026-12-26 (card model and tests kept; `deck_has_curse_pt` now false for Curses) | static -1/-1 in lord bonus + the two SBA fast paths (gated `deck_has_curse_pt`) |
| Cruel Reality | 3 | done (new list, 2026-12-26) | `enchanted_upkeep_sac_creature_or_lose_life` 5: `CurseUpkeepSacOrLoseLife` from PerformCurseUpkeepTriggers (both worlds); the passive opponent sacrifices its OLDEST creature (Mogis / annihilator precedent, no decision of ours), per 2HG head (HeadControls; head 2 has none -> always 5); none -> LOSES 5 (life loss: Bloodletting does not double it; opponent_lost_life_this_turn). On us (human / unpruned): first creature = an identical Birds (identity fold, no prompt), else 5. Kill at the opponent's upkeep credited to turn N (rollout already does it for Curse decks). W5 gate, greedy value (5 units or half a unit per creature), Misfortunes order + fold proof |
| Curse of Fool's Wisdom | 3 | done (new list, 2026-12-26) | `enchanted_draw_life_drain` 2: `PerformCurseOpponentDrawTriggers` right after the opponent's draw step in both opponent_turn lambdas (library-size difference per head across EndOfTurnDraw + Howling Mine); opponent loses 2 (life loss), we GainLife 2; per 2HG head; a kill returns from opponent_turn (turn N credit). MADNESS {3}{B} (`madness_cost`): the existing madness model; the only discard in the list is the CLEANUP (cast = the stated dominance fold); `CastFromMadness` now attaches a player Curse via AttachCurseOnEnter (planned head 1: self weakly dominated, head 1 vs 2 an identity for this card; human play asked). W5 gate, greedy value (2 units), Misfortunes order + fold proof |
| Curse of Misfortunes | 3 | done (int-a2) | `upkeep_curse_tutor`: snapshot beside Emeria's, shared `PerformUpkeepCurseTutor` (UpkeepTail + SimulateEndAndStartNextTurn); WHICH Curse / decline searched on the EMERIA upkeep pin + BoundaryFan digit (ordinals after Emeria's; executor crossing node included); names legal on resolution; lowest-numbered copy; decline = no search, no shuffle; MTG_CURSE_TUTOR_FOLDS (default on) same-upkeep order fold proven by CursesProvider by name; provider ORDER only (Bloodletting > Thirst > Pierced > Death's Hold) |
| Curse of Bloodletting | 3 | done (int-a2) | `enchanted_player_damage_multiplier` 2: `dmgscale` (SpellEffects.h) at DealPermanentAbilityDamage's face branch (Bolt, every Curse upkeep hit), DealEachOpponentAbilityDamage, ResolveCombatDamage (both shapes); 2HG head 2 = `kXBurnHead2` (Bolt target, Curse damage); Bolt target searched (CursesProvider SearchesFixedBurnTargets + PrunesOwnFixedBurnTargets; PrunesPassiveBurnTargets NOT overridden -- free-turn lock); lethal projections / no-win certificate / no-win leaf grade read `dmgscale::LethalThreshold`; all gated on `deck_has_player_curses` |
| Brainspoil | 2 | done f3f5c0f6e | removal + `destroy_target_unenchanted`; transmute reused; own-creature prune in provider |
| Kodama's Reach | 1 | done bba93623e | Cultivate shape |
| Savage Lands | 1 | done bba93623e | Seaside Citadel shape |
| Jokulhaups | 2 | done 6d99fd030 | simultaneous destroy; doomed untapped lands float first (mana solver colour) |
| Wildfire | 3 | done 6d99fd030 | own-4 searched menu on chosen_x (`#WF`), opp heads sac oldest 4, 4 dmg sweep once; viewer `sacrifice` x4 |

Free turns: both wipes in `DeckMayLockOpponent`. Land drop after a wipe: `deck_has_land_wipe` in `LandOrderMatters`.

## Out-of-scope bugs found (not fixed here; other decks' play)

* Mogis / Klothys deal no damage in the Gods deck: `dmgev::DealDamageEvent` is a no-op unless the deck arms the
  damage-event model (Gods does not); `test_gods_timing.cpp` hides it by setting `dmg_events_armed = true`. Same
  class as the Keranos fix of 2026-12-23. Mogis kills are also credited a turn late in the rollout (kill-credit
  condition only covers cumulative-upkeep decks).

## Provisional deferrals / defaults (USER sign-off owed)

* Curse of the Pierced Heart: "or a planeswalker that player controls" -- inert. SIGNED OFF (USER 2026-12-26); MOOT since the
  card left the list (2026-12-26).
* Curse of Fool's Wisdom (NEW; SIGNED OFF, USER 2026-12-26: "4. Yes, those work."): (1) on US it is not modelled -- our draws do not trigger
  it. Inert in effect: we would lose 2 and gain 2 in one resolution (net 0) and the list has no life-gain / life-loss
  watcher; CursesProvider prunes the self cast anyway. (2) Only the opponent's draw step (and Howling Mine) is hooked;
  forced draws aimed at the opponent are not (no deck pairs one with this card). (3) The cleanup shed ORDER does not
  prefer discarding it to cast it for madness (the shed is the provider's; madness only fires if the shed picks it).
* Cruel Reality (NEW; SIGNED OFF, USER 2026-12-26: "4. Yes, those work."): the passive opponent's sacrifice is its OLDEST creature (a fixed rule, the Mogis /
  annihilator precedent); a real opponent would give up its worst one. On a self-curse our pick is an identity fold
  (every creature we can control is an identical Birds at our upkeep). "Or planeswalker": the opponent never has one.
* Brainspoil / Jokulhaups "can't be regenerated" -- inert (the engine has no regeneration). SIGNED OFF (USER 2026-12-26).
* Kodama's Reach "up to two" -- the search always takes the maximum, as Cultivate (human may stop early). SIGNED OFF
  (USER 2026-12-26).
* Jokulhaups/Wildfire: 2HG teammate's own sacrifices not modelled (SIGNED OFF 2026-12-26); sequential per-land
  sacrifice triggers inert. FLOAT (USER 2026-12-26, "We should float mana for our line for sure"): DONE -- every doomed
  untapped land floated already; now every doomed untapped, non-sick plain mana creature (Birds) floats too
  (`FloatManaCreatureBeforeDeath`, SpellEffects.h; Jokulhaups: all of them, Wildfire: those its 4 damage kills by
  PerformDamageAllCreatures' own lethality test). Colour = the mana solver's rule (the line's owed colour, else the
  payer's commit; a five-colour Birds floats one WILD unit) -- no search branch. Multi-mana or side-effect dorks keep
  the old behaviour (none in the list).
* CAST ORDER: RULED by the USER 2026-12-26 -- see "Cast order" above (full, one card per line).
* Curse of Misfortunes: DECLINE PRUNED while a Curse is addable (USER 2026-12-26). `CursesProvider::CurseTutorPrunesDecline`
  (MTG_CURSES_PRUNE, default on; off in human play / MTG_UNPRUNED; onto the opponent's heads only): the resolver asks it
  when the trigger's menu is non-empty, and the boundary fan then gets no decline digit. Under the same-upkeep order
  fold a trigger's menu also drops the names that would leave a later trigger on that player nothing (the fold offers
  only names after the pick, so "fetch the last name, then nothing" was a decline in disguise): two triggers and four
  names now give exactly the C(4,2) = 6 two-Curse outcomes. With nothing addable the trigger does nothing (no decline
  to keep). "Search, find nothing, shuffle" (CR 701.19b) is still not offered (equivalent to decline here except for the
  shuffle). (The 4th-simultaneous-trigger item is FIXED, int-a3.)
* Curse of Bloodletting -- the explanation the USER asked for: When one plan casts Curse of Bloodletting and then
  Lightning Bolt in the same turn, the real game deals 6 (doubled). The quick lethal check used to rank plans before
  searching them read the doubling from the board as it was at the start of the plan, so it counted that Bolt as 3; the
  searched playout gets 6, so the line was still found, just ranked lower. FIXED (USER 2026-12-26: "count bolt as 6 if
  we can land a Bloodletting"): `SelectionLethalThreshold` (TurnSolver.cpp) multiplies in every Bloodletting the plan
  casts at an opposing head, at both twin projection sites (Solve and EnumeratePlans); sound because the cast order puts
  Bloodletting before every damage spell (asserted in test_curses.cpp), so it only corrects an under-estimate. The
  x-waste no-win certificate now refuses to certify when a Bloodletting is castable at an opposing head (it compared
  against the board threshold; conservative). Damage sites this pool never reaches (other decks' burn) do not scale.
  2HG combat damage takes the attacker's best head (the engine does not model which head is attacked; Birds has 0
  power).
* 2HG Bolt head fold in CursesProvider (FoldsBurnHeadsByDamageMultiplier, under MTG_CURSES_PRUNE): only the head with
  more Bloodlettings (head 1 on a tie) -- an identity on a tie, a dominance otherwise (proof at the definition).
  Since int-a3 (2d review finding 1) it folds the ENUMERATION list only (the cast-time legality list keeps both
  heads) and is off while a Bloodletting in hand, or a tutor / transmute with one in the library, could change a
  head's multiplier within the turn.
* BRAINSPOIL'S CAST IS PRUNED (USER 2026-12-26: "Honestly casting brainspoil should probably be pruned in goldfishing").
  `CursesProvider::OffersCastNow` refuses the cast (`MTG_CURSES_BRAINSPOIL_CAST_PRUNE`, default ON, heurarm slot; also off
  under `MTG_CURSES_PRUNE=0`, in human play and under MTG_UNPRUNED, like the other Curses prunes). The transmute is a
  separate Channel-kind action and stays offered (asserted in test_curses.cpp). A LOSSY narrowing, not a proof. THE
  DISCLOSED TRADE: an opposing creature still matters here -- one alive at the end of the opponent's turn breaks the
  free-turn lock, and with a creature to sacrifice Cruel Reality takes a spawn instead of 5 life. Lightning Bolt (3),
  Wildfire's 4 and Toxic Deluge still kill spawns; a spawn only Brainspoil could have killed (toughness 4+ after Wildfire,
  Deluge unaffordable) now survives.
* Toxic Deluge: CursesProvider opts in only while an opponent creature is on the battlefield.
* Self-curse prune and Brainspoil own-creature prune: ON in CursesProvider (MTG_CURSES_PRUNE, default on), off in
  human / unpruned play.
* Free-turn rule: NO new wipe fairness veto added (USER's design).
* DISCLOSURE (bracket notes, 2026-12-25): the goldfish UNDERVALUES Jokulhaups and Wildfire. With Curse of Misfortunes out
  Jokulhaups usually ends a real game (USER), and Wildfire is a weaker version of it; the goldfish credits them only via
  the free-turn lock and the spawns they kill. CursesProvider offers them only under the USER-ruled gate (W5 above), so
  every Curses number understates both cards.

## Viewer decisions (2c-ter)

| card | choice | bucket | wiring |
|---|---|---|---|
| Curse of Thirst / Pierced Heart / Death's Hold / Misfortunes / Bloodletting / Cruel Reality / Fool's Wisdom | which player it enchants | A (`target`, players only) | `ResolveCurseEnchantedPlayer` at both cast resolutions and at a madness cast (`CastFromMadness`); legal = opponent, 2HG head 2, you |
| Cruel Reality | the upkeep sacrifice | none | the enchanted player's choice: the passive opponent's oldest creature (fixed rule); on us identical Birds (identity fold) |
| Curse of Fool's Wisdom | madness at the cleanup discard | A (`madness`, existing) | `ResolvePendingMadness` -> `g_play_madness_chooser`; then the enchant-player click |
| Curse of the Pierced Heart | "or a planeswalker" | none | no planeswalker in goldfish (PROVISIONAL inert) |
| Curse of Thirst / Death's Hold / Bloodletting | upkeep damage, -1/-1 static, doubling | none | no choice (Bloodletting: several doublers multiply in any order) |
| Curse of Misfortunes | upkeep: which legal Curse, or decline | A (`tutor_etb`) | `PerformUpkeepCurseTutor` -> `g_play_tutor_chooser`; every legal name, unfolded; -1 = decline |
| Lightning Bolt (2HG, Curses) | opposing head 2 as a face target | A (`target`) | `FixedBurnCandidates` adds `kXBurnHead2` <-> `ChosenTarget{0,2}`; label "Opponent head 2 (face)" |
| Brainspoil | destroy target unenchanted creature; transmute | A (`target`; transmute = the existing Channel/tutor route) | int-a1 |
| Kodama's Reach | which basics, which onto the battlefield | A (`tutor_etb`, sequential picks) | `PerformLandSearch` |
| Savage Lands | colour on tap | none (mana solver) | -- |
| Jokulhaups | none (untargeted; float automatic) | none | -- |
| Wildfire | our four lands | A (`sacrifice` x4) | `ChooseEachPlayerSacLandVictims` |

Registered in `tools/play/DECISIONS.md`; `scripts/audit_viewer_decisions.py` manifest: `upkeep_curse_tutor` -> `tutor`,
`enchanted_player_damage_multiplier` -> no choice beyond the cast; INERT_PARAMS `enchanted_upkeep_sac_creature_or_lose_life`
and `enchanted_draw_life_drain` (2026-12-26); `madness_cost` already maps to `madness`.

## Approved deferrals

USER 2026-12-26 (by not objecting when listed): Pierced Heart planeswalker clause inert; "can't be regenerated" inert;
Kodama's Reach always takes two; 2HG teammate's own sacrifices not modelled.
USER 2026-12-26 ("4. Yes, those work."): Curse of Fool's Wisdom on us not modelled; forced draws aimed at the opponent not
hooked; Cruel Reality's passive opponent sacrifices its oldest creature. The old cleanup-madness-order
deferral was superseded by the USER-approved revision1 bucket refinement on12-27; the provisional bucket code
prefers a payable Fool's Wisdom at real cleanup (never when bottoming).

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

## Codex landing verification — 2026-12-28

Worktree `.claude/worktrees/curses-land-20261228`, WIP branch only. Onboarding f4b5cd1b6 rebased onto c33d6c797, brace/suite fix85cd7071a and size fix0e26e5ead; sizeof(GameState)2056. PRIMARY's untracked authoritative Curses.cod is preserved and matches this list.

Stage4 baseline c8df4fc03 completed on1e2d98227, analyzer seed20261228. The cost diagnostic is NO_COST_INTERACTIONS; discard flat-order STATUS_QUO_OK; provider policy PASS. No exhaustive keep table/value leaf generated. Pre-bucket tests on1e2d98227: Curses56/56, landwipe62/62, scenarios870/870, full mtg-test5783/5783. The later final-source unit/scenario evidence is recorded below; these earlier counts are not claimed for the bucket code.

00:46UTC provenance clarification: the current owned and combined-candidate profile bytes exactly match c8df4fc037026b58b33818b30963f0e94327fbdb (committed12-28 19:32:22UTC), SHA2569315f25d89f85a44a7a17761094f501f636667033405f65f7120a4aa1fe40cd8. `$S/stage4.done` records `stage4 rc=0 end=19:01:30`; stage4.err confirms1000/1000depth5 card-score games and profile write. This run included the current22-card list, Cruel Reality/Fool's Wisdom and hold fixad693b036, with the amendment1e2d98227 defaultOFF; it predates the Codex bucket/forecast fixes and shared integration. Baselinev1/card_scores/static mulligan settings with no value_play is the expected baseline shape, rather than evidence that the file is still the old12-26 cost profile. Authoritative analyze-deck.md's convergence rule requires Stage4 regeneration after AI/search fixes. Final combined-source/freshPGO canonical baseline regeneration is therefore explicitly OWED and root-owned before final formal evidence. Root will account for PGO retraining if canonical training assets change after bootstrap. This is baseline generation only: no exhaustive keep/mulligan-profile generation or learned-value regeneration is authorized here.

Viewer-label fixfc4dedfbd: completed build6 snapshot under `build/scratch/claude-curses/land/bin-fc4dedfbd`. Forty autonomous d5b20 games seed7860001+gi,gi0..39 with the current Stage4 profile are **40/40 avg+digest identical** to inherited p4 on1e2d98227. Stage5a:40d3b10 and40d5b20 games seed2002,maxturns8, completed rc0 with zero nonconv/fd-diverge. Evidence `build/scratch/claude-curses/land/codex-verify/{manifest.json,out.txt,err.txt,DONE}`. These are pre-bucket measurements.

The attack hold switch is live: its unit test sets the per-job heurarm slot and flips AttackWith for Birds. The p4 sample remains200/200 digest-equal in each format. Autonomous seed8450003,gi0 was additionally replayed with env hold=0/1,d5b20,maxturns8: both winT5 and every turns JSON entry is identical. On that autonomous line Birds is sickT1, tapped for Reach/Misfortunes/transmute before combatT2/T3/T4, then destroyed by JokulhaupsT5. Thus this counterexample replay never offers an untapped attack-eligible Bird; the independent human line that found the bug did. The400-game wash does not show a broken flag. CLI logs `codex-verify/hold-cli{0,1}/`.

Cost gate (same pooled interleaved batch, old12-26 profile/pre-hold binary0e26e5ead): **PASS0.165x Hinata wall/game** excluding bottoming:4074.5ms Curses vs24679.1ms Hinata; units40122vs135954,0.295x. d3sanity units0.166x,wall0.077x. Curses bottoming consumed14789 of18864ms/game (78%). This is a wide-margin historical entry probe, not a final-bucket timing claim.

The inherited p4 multi-depth sample (100games/depth, seed9009+gi): d0avg7.650,72wins; d3b10avg5.980,96wins; d5b20avg5.960,96wins. d3 was two turns slower in aggregate (gi4,gi35), consistent with deeper search finding better lines.

Inherited paired200-game format measurements, d5b20,maxturns8, old profile: transmute prune1v1ON6.045/OFF6.040 (-1turn total OFF); 2HG clockN5=6.525,N4=6.545 (+4turns forN4); 2HG pruneOFF6.495 (-6turns vsON). Read of faster games: Misfortunes can fetch Thirst at upkeep, so transmuting for Bloodletting instead can set up doubled Thirst/Bolt; some other wins are tutor-shuffle draw-order artifacts. USER's exact transmute prune remains ON; no lock exception; N4standard,N5two-headed.

On the NEW profile, amendment1e2d98227 (`MTG_CURSES_TRANSMUTE_BLOOD_WITH_MIS`, defaultOFF) against shipped:1v1 -1turn,1faster/0slower;2HG -4turns,4faster/0slower across200pairedgames/format. Averages:standard6.045vs6.050;2HG6.500vs6.520. **USER decision remains open: adopt the Bloodletting second-target amendment? Default: exact USER prune, amendmentOFF.**

Discard policy: the previously omitted later draft and verbatim USER answers are restored at `docs/design/discard-bucket-drafts-curses-pw-triple.md`. Curses implementation follows revisions1–3: one Misfortunes plus one other, proxy/follow-up Brainspoil, first Brainspoil over sixthmana, public castability including held drops and creatureless CruelReality's extra held drop, Bloodletting-lethal and real-cleanup madness refinements. Provisional cleanup and pre-table bucket-bottom hooks defaultON under the standing direction. Full22-card distinct tie rank and focused tests are added. Paired Standard/2HG bottoming quality/cost measurements and actual-discard validation are in progress; no new mana-quota question is outstanding.

Remaining: final bucket build/tests and paired measurement; complete disjoint backstop selection (30301 is clean at bothdepths,2.7/8.6s for3games on old bottoming); full24K horizon tie-break (a small no-change probe would be NO SIGN, notPASS); runtime viewer/invariants and final verify_deck. Stage5e full-order/unpruned comparison and5g earliest-win mining are **UN-RUN**; historical USER-ruled lossy prunes are disclosed above, not claimed as zero-regret oracle matches. Suite rows exist in alltiers but GT is notyetaccepted; regression_tiers is correctly PARTIAL until the parent completes scoped acceptance at landing.

## Claude-play sweep

commit: fc4dedfbd
seeds:8450001–8450016
games:16
flags:0 unresolved

Actual driver: inherited Claude/Sonnet sweep, completed before Codex takeover (not relabelled Codex-play). Seeds1–8 used0e26e5ead;9–16 used1e2d98227; final repairs ad693b036 andfc4dedfbd. AI16/16wins,avg6.00;Claude15/16,avg6.07. Seed8450003 found zero-power Birds wasting main2mana (fixed hold);seed8450016 found the Jokulhaups→Sprawl order missing a drops label (fixed, plans0/4/8 now discloseSprawl). The final label was play-neutral40/40; unit/replay evidence above. Other notes: seed8450009 kept a different hand, seed8450007 did notwinby8; no legality flags remain. New bucket bottoms shift the opening-hand distribution after this sweep, so final mechanical invariants and actual-discard checks are still required.

Baseline keep settings from the generated profile: min_lands1,max_lands5,curve_checktwo_drop,stop_at4,min_playable0,required_piecesempty. The analyze-deck note recommends min_playable>=1 for multicolour decks, but changing it would change the USER-owned keep policy. This stream preserves the generator output and reports the discrepancy; no keep-policy tuning or generation is started.

The bucket forecast's first review found a real hand-order bug (Forest then Savage Lands tried, reverse order omitted). Fixed by trying legal current-turn land/source sequences and next-turn held drops, with hand-permutation regressions. Actually payable held Birds and Sprawl now count as next-turn sources; the cast uses the shared payer before the forecast untaps. Fetch/shock life costs are guarded. Reach remains a conservative limitation: no unseen basic lands are promised. The Bloodletting lethal promotion now checks a joint payable bill and retains only usable burn, rather than crediting arbitrary uncastable held Bolts. These changes await the current build/tests.

Viewer gate triage: the first 40-game audit's Misfortunes miss was a manifest error (`tutor` versus the shared emitter's `tutor_etb`). The Fool's Wisdom driver forced a hard cast, which cannot exercise madness; its targeted driver now develops only lands/holds spells and selects Wisdom at a real cleanup discard. Targeted checks require an actual discard route, and Misfortunes requires its own source attribution rather than Reach's tutor. Recheck is queued; no runtime pass claimed yet.

Viewer targeted checks on the final-label/pre-bucket snapshot are now **VERIFIED**: Misfortunes' own `tutor_etb` at base seed9001/gi1 (shuffle seed9002), with source attribution; Fool's Wisdom `madness` at base9001/gi4 (shuffle seed9005). The exact Wisdom prompt was captured atT8 with source `cleanup`, card `Curse of Fool's Wisdom`, and the legal `{3}{B}` cast option (index0; decline remains−1). Its initial `source_confirmed:false` was because source names the discard cause, while the card has a separate field; the auditor now reads that field. Artifacts: `$S/codex-verify/viewer-targeted.txt`, `wisdom-prompt.{txt,json}`. These close the two first-sweep misses; all other expected decisions surfaced in that40-game run.

Static verify rerun (`--no-sweep`) after the audit correction: coverage22/22, card costs, viewer manifest/wiring, recorded sweep, suite membership and provider policy PASS. Regression tiers remain blocking PARTIAL until parent accepts all three GT tiers. The parent’s data-only Panglacial Wurm snapshot b29ea65ec was cherry-picked as ed2e73b25; final global offline card-field audit now passes1124checked, with zero hard mismatches, unfetched rows or stale allowlist entries. Runtime mismatch/invariants were intentionally skipped in this static pass and remain due on the final bucket binary.

### Codex 21:10 verification continuation

Historical budget-0 screen completed all56jobs after the14-job tail (33/42 tailgames played;9cap abandonments). Candidate regression30301x3/overnight30381x2, bothd3/d5, await final-source replay;30381gi2 is excluded at43.236s. Final mechanical pool47jobs/350games includes100commonseed games perdepth0/3/5, plus40flag-OFF neutrality and10backstop games. Full verify_deck spine is queued behind finalbuild+units with verified2CPUaffinity, lane2/cap2 and unchanged required recipe counts; see logs/curses/landing-handoff.md for PID/markers. Mandatory Horizon-honest tie-break5c2 (leaf_tiebreak_check.py,12blocks×1000×2=24K/deck) is parent-owned after gates; pending, no pass claimed. Root first combines independently tested source and builds freshPGO before formal long A/B/cost/miner work. Full learned-value regeneration remains after the later keep-table stage. All-tier acceptedGT/sharedlanding also remain parent-owned.

5e/5g are now explicitly owned here and remain pending, not deferred: prepared400game order/unpruned comparisons reuse exact pairedbucket baselines.5g metadata review found capped label bounds were indistinguishable from losses in EWINS JSON. Diagnostic completeness fields are staged for final build, and miner now rejects truncated/optionally uncertified positions. A two-seed4game pilot will size honest complete-label mining; full manifest600games,d5b20,max8 is prepared. See handoff for exact deferred patch and recipes. No new ordinary-play heuristic is adopted from this mining without per-game validation.

### Current gate status — 2026-12-28 22:46 UTC

| Gate | Current evidence | Remaining action |
|---|---|---|
| Coverage/cost reality |Final spine22/22full; Scryfall deck cost audit passed |Complete |
| Global reference fields |Final spinePASS1124checked;24existingallowlists, no hard mismatch; data commitsfd60a2462+ed2e73b25 |Complete; earlier Panglacial skip superseded |
| Viewer/runtime |Final-source surface sweep/selfguard/wiring PASS;120nonconv+120FDgames clean;8protocolgames/302decisions PASS |Recorded inherited16game external sweep retained; formal policy evidence pending |
| Label-only change |fc4dedfbd and final newhooks-OFF are40/40play/digest neutral |Complete |
| Units/scenarios |FinalCurses67/67,landwipe62/62,full5794/5794 (4103335assertions),scenarios870/870PASS; source/binary identities rechecked |Formal gates remain pending |
| Final canonical baseline |Historical c8df4fc03/9315f25d profile completed on1e2d98227 before final bucket fixes |Root regenerates baseline on final combined source/freshPGO; no keep/mulligan generation |
| Backstop |Current-source10/10games complete,allunder6s;30301x3/30381x2 atd3/d5 |Four matrix rows added;root acceptsGT |
| Bucket cleanup/bottom |Authored from latest USER revisions,22distinct ranks, reviewed fixes compiled/unit-tested |2000game pairedquality/effort +200game searchedcleanup labels |
| Cost gate |Historical0.165xHinata excluding bottoming |Fresh270game samebinary/samepool probe prepared |
|5e order/unpruned |Prepared400matching games per oracle arm |Run and classify every turn difference |
|5g rule mining |Prepared two-seed bounded pilot/full manifests; completeness metadata fix compiled |Size labels, reject incomplete positions, mine/classify findings |
| Horizon-honest tie-break5c2 |Mandatory leaf_tiebreak_check.py12×1000×2=24K/deck, transferred to root |Pending after correctness/quality/cost gates; default8/unwon9; no pass claimed |
| Regression tiers |Rows in all3tiers, accepted GT pending |Root-owned all-tier acceptance and sharedlanding |

Current combined-source correctness update02:42UTC Dec29: linear source `4e60c49202a12901a51f7b82d4be8912ef720cee` closed verification at02:35, **5934/5934 tests and 4,109,020 assertions PASS**, wall523.45s/peak1,563,876KiB. `build/scratch/codex-decks-linear-20261229/BUILD.DONE` has release/tests/identity all0; `VALIDATE.DONE` has curses/landwipe/focused/positive/full/scenarios/identity/binaries all0. This includes67Curses,62landwipe,83merged, positive oracle1/123, all21positive scenarios and expected negative control, normal-default full suite, and unchanged source/five binary hashes. Exact old native-crash seed10510013 completed allzero. Current Congregation decision45 replay proves the reorder frame and six options with2/2/2 named-order multiplicity; physical-copy identity/prior-drop history remain NotAssessed and the old raw mechanical HARD_MISS is preserved. These receipts supersede older combined correctness snapshots without turning them into formal quality or cost evidence.

Current combined Windows update03:43UTC Dec29: [run52427856236](https://github.com/Auron52/MagicDeckTester/actions/runs/52427856236), head00c515c1973506dfe5e7b17058bc922dcd47a03f, actually completedGREEN03:39:03. Release, units, viewer line-build and reference-safety allPASS. Independent archived status/jobs read-back and Git tree comparison confirm CI src/test/scripts/decks exactly match current linearHEAD (source4e60). Windows CTest1/1 target took1350.38s; Linux5934/5934 remains its separately counted result. Receipt `build/scratch/codex-continuity-takeover-20261229/linear-00c-windows-success.json` SHA2560dcfa11d99c2e5ef0de09784515b7265aeb8f85d3d941b2e9c0016e82eb38fba. This closes current combined Windows correctness coverage; final baseline/PGO/formal quality/cost/miner/Codex-play/5c2/GT remain owed.

Bootstrap canonical PGO-r3 is frozen on source4e60 and pre-registration424jobs/11068games, with launcher1503183/native16275 and compiler1503322 actually started02:38:49, compile1. Phase watcher1502804/native42101 and exact-PID completion1502807/native87621 are live; `/root/curses_resume` explicitly covers coordinator `/root/continuity_backup` as same-Codex backup. Training remains unadmitted behind the zero-token FIFO until inherited PW738193/738218 naturally end, Stage4.done exists, all frozen receipts match and fresh>=14GiB admission succeeds. This is bootstrap lineage only. Final canonical Curses baseline regeneration and any post-baseline canonical PGO retraining remain owed before formal policy/quality/cost/miner, fresh Codex-play,5c2 and GT. No profile, engine, suite GT or cost file was changed by this ledger update; all prepared Curses formal stages remain UNRUN.

Combined-source correctness update01:22UTC Dec29: coordinator's frozen r7 candidateec9d/source037 validated at01:21:45,5932/5932tests and4108812assertions PASS, including67Curses/62landwipe/83focused and all scenarios. `build/scratch/codex-decks-candidate-20261229-r7/VALIDATE.DONE` records all seven bits0 (curses,landwipe,focused,full,scenarios,identity,binaries). Exact old Triple native-crash reproduction also completed allzero on this engine. Preserve this combined receipt separately from the owned272de Linux evidence. Final combined-source/freshPGO baseline regeneration, formal policy/quality/cost/miner, freshCodex-play,5c2 andGT remain owed. The coordinator now owns a later test-only PW oracle fixture and revalidation; this r7 pass does not certify that not-yet-tested addition.

The authoritative PRIMARY Curses list and this worktree remain byte-identical (SHA25630daf61cb700971cb883166c3d507000ab590ae37e64946429df404d44304ebc). Exact transmute pruning remains ON, Bloodletting amendment OFF, wipe clocks N4standard/N5two-headed. No source was silently changed to resolve an open USER question.

5e pooling correction: both boolean oracle switches are now staged as per-job HeuristicArm slots (defaults unchanged). The final2800-game queue pools2000quality jobs and800oracle jobs, sharing400baseline games. The earlier serial-arm plan is superseded. The final build will recompile dependent units after this header change; no final-source test pass is claimed before that rebuild.


Final source frozen21:34UTC after the reviewed deferred patch applied. The first480-target build was non-final; the current canonical staged4-worker build1281759 must pass source-before/after hash equality, focused/landwipe/full units, and runtime verification before these bucket/oracle changes are called verified. New per-job SEARCH_ORDER and UNPRUNED overrides allow the5e arms and quality arms in one2800-game pooled queue; earlier serial-oracle plans are superseded. Root owns a combined ready-source freshPGO build BEFORE formal long A/B/cost/miner work, then mandatory Horizon-honest tie-break5c2 AFTER those gates. This is not full learned-value regeneration before a keep table.


Formal horizon correction21:57UTC: shipped Curses defaults to max8 and unwon9; the profile does not override it. The unlaunched2800-game quality/order/unpruned pool,350-game mechanical pool,200-game searched-discard evidence and270-game Curses/Hinata cost pool are all explicitly pinned to max8. Prior12-turn recipes are preserved only as `manifest.max12-diagnostic.UNRUN.json`; none ran or supplies default-shipped evidence. Summary win counts and sentinel metadata now derive from the manifest horizon. Runtime viewer forcing may still use its prescribed longer diagnostic recipe to surface rare choices; it is not a quality average.


Canonical final bucket/oracle build completed22:09:32rc0, with exact source-before/after SHA2567cda1682f97ad69f22700b5f61e72570a2933fc2cf7cda0f1c6a17b525ddc0ea (599files). Unit/scenario/runtime results remain pending; pre-unit binary/source identities are captured and must match aftertests before certification. This build success is not a formal quality/landing pass.


Final-source focused tests nowPASS: Curses67/67 (3512assertions), landwipe62/62 (8227), started22:12:04 from the guarded canonical build. Full mtg-test and final scenario/runtime gates remain running/queued; do not inherit the old full-suite count.

Final-source full unit verification completed22:21:38UTC: **5794/5794 tests,4103335/4103335 assertions PASS**. Focused Curses67/67 and landwipe62/62 also passed. At22:22:17 all5binary SHA256s were rechecked unchanged, and the599-file source fingerprint still exactly matched both compilation and pre-unit captures (`7cda1682f97ad69f22700b5f61e72570a2933fc2cf7cda0f1c6a17b525ddc0ea`). Evidence is under `$S/FINAL_UNITS.{DONE,BIN.before.sha256,BIN.after.sha256,SOURCE.after.json,IDENTITY.PASS.json}`. This permits a tested WIP source checkpoint for root's combined candidate/freshPGO; it does **not** certify pending scenarios, runtime spine, formal quality/cost/oracle/miner,5c2 or acceptedGT.

The same frozen checkpoint272de0274 subsequently passed the full scenario corpus22:31:16: **870/870,0failed,0error**. Source and engine hashes were rechecked again22:32:01 (`FINAL_SCENARIOS.IDENTITY.PASS.json`) and still match compilation. Runtime spine, mechanical350, formal quality/cost/oracle/miner,5c2 and acceptedGT remain pending; the checkpoint is not landing-ready.

<!-- verify_deck:begin (generated -- do not edit inside) -->
## Last verification (2026-12-28)

`verify_deck.py decks/Curses/Curses.cod --json --write-ledger` -> **FAIL**

| Gate | Status | Blocking | Summary |
|---|---|---|---|
| coverage | PASS | yes | all 22 cards full (missing=0, partial=0) |
| card_costs | PASS | yes | all mana costs match Scryfall (cost/cmc only) |
| card_fields | PASS | yes | 1124 cards match snapshot (cost/PT/types/keywords); 24 allowlisted divergence(s) |
| clause_ledger | SKIP | no | covered by coverage+bracket-notes+oracle-diff |
| regression_tiers | FAIL | yes | PARTIAL suite addition (smoke: no GT, regression: no GT, overnight: no GT) |
| viewer | PASS | yes | self-guard + surface sweep clean |
| viewer_wiring | PASS | yes | 6 type(s) wired (emitter + GUI): choose_color, land_entry, madness, sacrifice, target, tutor_etb |
| mismatch | PASS | yes | no nonconv/fd-diverge across seeds [7001, 8001] x 60 games (both arms completed) |
| play_invariants | PASS | yes | 8 game(s)/302 decisions: determinism+integrity+progress hold |
| claude_sweep | PASS | yes | Claude-play sweep recorded, 0 unresolved flags |
| suite | PASS | yes | suite gate: Curses is regression key `curses` |
| provider_policy | PASS | yes | every expected provider policy is implemented (or none applies) |

### Pending user sign-off (block the gate until fixed OR approved below)
Add a key to `## Approved deferrals` to sign one off (only if it is a genuine, understood deferral -- not a bug):
- `regression_tiers:partial` -- smoke: no GT, regression: no GT, overnight: no GT -- all tiers or none; never sign this off. Add the missing rows and accept each tier's GT (`bash test/regression.sh --<tier> --deck=<key>`, inspect, `--<tier> --accept --deck=<key>`)

### Stage 6a disclosure (deferrals + not-yet-built checks)
- coverage deferral -- Cruel Reality: Every clause modelled. ENCHANT PLAYER: the shared Curse model (see Curse of Thirst's note; enchant_player). THE TRIGGER (enchanted_upkeep_sac_creature_or_lose_life 5): PerformCurseUpkeepTriggers at the enchanted player's upkeep, both worlds (the opponent's is the compressed upkeep at the end of our turn, both 2HG heads at once; ours GameEngine::UpkeepStep / the rollout's upkeep). Resolved by CurseUpkeepSacOrLoseLife (SpellEffects.h): if that player controls a creature or planeswalker it sacrifices one (SacrificePermanentAt: the shared death cascade), else it LOSES 5 life (life loss, NOT damage: Curse of Bloodletting does not double it; opponent_lost_life_this_turn is marked). THE OPPONENT'S CHOICE: the passive opponent sacrifices its OLDEST creature (battlefield order; the Mogis / annihilator precedent, a fixed rule -- no decision of ours). 2HG: the head it enchants; head 2 controls no creatures, so a Cruel Reality on head 2 always takes 5 off the shared team life. ON US (human / MTG_UNPRUNED only; CursesProvider prunes the self cast): we sacrifice our first creature -- in this list only Birds of Paradise, and at our upkeep every Birds is untapped, not summoning-sick and counter-free, so the copies are identical and the pick is an identity fold (no prompt) -- else we lose 5. The order among the enchanted player's upkeep triggers is inert (Thirst counts Curses, not creatures; no trigger here changes a creature count but this one). A kill at the opponent's upkeep is credited to OUR turn N, as for Thirst. It counts as a Curse for Curse of Thirst and opens the land-wipe gate (CursesWorkingOnOpponent). 'Or planeswalker': the passive opponent never controls one; a planeswalker of ours would be a legal sacrifice on a self-curse (none in the list).
- coverage deferral -- Curse of Bloodletting: Enchant player: the shared Curse model (see Curse of Thirst's note; enchant_player, Permanent::enchanted_player; the cast enumerates every player, CursesProvider prunes ourselves). DOUBLING = enchanted_player_damage_multiplier 2, a REPLACEMENT applied BEFORE the damage is dealt (CR 614.1a) by dmgscale (SpellEffects.h) at the damage-to-a-player sites both worlds share: DealPermanentAbilityDamage's face branch (every Lightning Bolt hit -- CursesProvider searches Bolt's target, so both worlds resolve it through ResolveFixedBurnPin -- and every Curse of Thirst / Pierced Heart upkeep hit via DealCurseDamage), DealEachOpponentAbilityDamage (per head) and ResolveCombatDamage (both shapes; the attacker's best head). N copies on one player multiply (x2^N, CR 616.1; order-independent). The DOUBLED amount is the damage dealt (dealt-damage marks, receipts, watchers). LIFE LOSS AND LIFE PAYMENT ARE NOT DAMAGE and are never doubled (fetch / shock / Toxic Deluge payments). Damage to the enchanted player's planeswalkers is not doubled (none exist in the goldfish). 2HG: only damage dealt to the ENCHANTED head is doubled, off the shared team life; Bolt can target either head (FixedBurnCandidates offers head 2 as kXBurnHead2) and CursesProvider folds to the head with more Bloodlettings (an identity on a tie, a dominance otherwise). Every this-turn lethal projection, the no-win certificate and the no-win leaf grade compare RAW damage to dmgscale::LethalThreshold = ceil(life / best head multiplier), so the search sees the doubling. Gated on the deck trait GameState::deck_has_player_curses: every other deck is byte-identical. [PARTIAL, PROVISIONAL: a same-turn Bloodletting cast before a Bolt in one plan is not credited by the plan-level lethal projection (the board multiplier cannot see a Curse still in hand); the rollout applies the real doubled damage, so the search scores the line correctly and only the greedy ordering under-ranks it. Card-specific damage sites this pool never reaches (other decks' burn) do not scale; a future deck pairing one with Bloodletting must route it through dmgscale.
- coverage deferral -- Curse of Fool's Wisdom: ENCHANT PLAYER: the shared Curse model (see Curse of Thirst's note; enchant_player). THE DRAW TRIGGER (enchanted_draw_life_drain 2): PerformCurseOpponentDrawTriggers (SpellEffects.h) after the opponent's draw step in both worlds' opponent_turn (GameEngine::RunTurnFrom / TurnSolver::SimulateEndAndStartNextTurn), once per card each head drew (the library-size difference across its draw and any Howling Mine draw): that player LOSES 2 (life loss, NOT damage: Bloodletting does not double it) and we GAIN 2 (GainLife). 2HG: only the enchanted head's draws count, off the shared team life. A kill there is credited to OUR turn N (the rollout's opponent_lost_in_own_turn, as for Thirst). MADNESS {3}{B} (madness_cost): the engine's madness model (CR 702.35; DiscardCardFromHand + ResolvePendingMadness in both worlds). In this list the only discard is the hand-size CLEANUP, where the cast is the stated dominance fold (DecisionProvider::MadnessCastDefault); CastFromMadness attaches a player Curse through AttachCurseOnEnter with the opponent's head 1 planned (autonomous: self is weakly dominated -- see below -- and head 1 vs head 2 is an identity for this card, both heads drawing one card a turn off one team life; human play: the players-only target click). It counts as a Curse for Curse of Thirst and opens the land-wipe gate (CursesWorkingOnOpponent). [PARTIAL, PROVISIONAL: (1) ON US it is NOT modelled -- our draws do not trigger it. Faithful in effect: we would lose 2 and gain 2 in one resolution (net 0, no state-based check in between), and the list holds no life-gain or life-loss watcher, so it is inert; CursesProvider prunes the self cast anyway. (2) Only the opponent's draw step (and Howling Mine) is hooked; forced draws aimed at the opponent (Stroke of Genius, Wheel) are not -- no deck pairs one with this card. (3) The cleanup shed ORDER does not prefer discarding this card to cast it for madness; the shed is the provider's.
- coverage deferral -- Curse of Misfortunes: Enchant player: the shared Curse model (see Curse of Thirst's note); the cast enumerates every player, CursesProvider prunes ourselves. UPKEEP TUTOR (upkeep_curse_tutor): the triggers are fixed as our upkeep begins (SnapshotUpkeepCurseTutor, beside the Emeria snapshot) and resolved by the shared PerformUpkeepCurseTutor in GameEngine::UpkeepTail and the rollout's SimulateEndAndStartNextTurn (lockstep). ON RESOLUTION the legal cards are the library's Curse cards whose NAME differs from every Curse attached to the enchanted player at that moment (Scryfall ruling 2011-01-22: an earlier trigger's put changes a later one's menu); the source is itself such a Curse, so another Curse of Misfortunes is never legal while it stays attached. The chosen Curse is put onto the battlefield attached to that player, neither cast nor targeted (CR 303.4f: the effect names the player; PutAuraAttachedToPlayer); the lowest-numbered library copy of the name is put (copies are identical). Then the library is shuffled (ShuffleAfterSearch). WHICH Curse, or declining ('you may': no search, no shuffle -- the engine's tutor_optional convention), is SEARCHED on the Emeria upkeep pin (Plan::upkeep_gy_reanimate_choice -> GameState::scripted_upkeep_gy_reanimate, a packed rank per trigger ordinal plus a decline code, ordinals after any Emeria's), decided where the search crosses into that upkeep (the boundary fan's Emeria digit, and the executor's crossing node). CursesProvider only ORDERS the menu (Bloodletting > Thirst > Pierced Heart > Death's Hold) and proves the same-upkeep order fold (MTG_CURSE_TUTOR_FOLDS, default on: several triggers fetching one SET of names in any order reach one state). Beyond the horizon the menu's front is taken (the permitted playout policy). With no legal Curse the trigger does nothing. 2HG: the trigger fetches onto the head this Misfortunes enchants, and the name test reads that head's Curses only. Human play: the `tutor` decision (every legal name; -1 = decline). [The pin (an int32) holds seven trigger ordinals, so every simultaneous trigger the list can produce (four Misfortunes, on one player or split across 2HG heads) is searched. PARTIAL, PROVISIONAL: 'Search, find nothing, then shuffle' while a legal Curse exists (CR 701.19b) is not offered; declining is (engine convention for 'you may search').
- coverage deferral -- Curse of Thirst: Every clause modelled. ENCHANT PLAYER (enchant_player; the shared Curse model, logs/curses/drafts/curse-infra.md): NOT an is_aura -- a plain Enchantment permanent whose per-object Permanent::enchanted_player names the player (0 us, 1 the opponent / 2HG head 1, 2 2HG head 2). The target is SEARCHED (Action::player_target: one cast per opposing head; every player is offered by the engine and the self cast is pruned by the deck's provider (CursesProvider::OffersCurseTarget -- weakly dominated in the goldfish, our life is never the clock; the USER's 'allow either and heuristically prune the target to be yourself'), re-opened by MTG_UNPRUNED). It stays under OUR control (CR 303.4e), so Jokulhaups / Wildfire / Toxic Deluge never touch it. Human play: the players-only `target` board click at resolution (every legal player, 2HG head 2 included; default the opponent). THE TRIGGER (enchanted_upkeep_damage_per_curse): PerformCurseUpkeepTriggers at the enchanted player's upkeep -- the opponent's is the compressed upkeep at the end of our turn (both opponent_turn lambdas, after Mogis; both 2HG heads at once), ours GameEngine::UpkeepStep / the rollout's upkeep -- in BOTH worlds. DAMAGE (not life loss) from a noncreature source through DealCurseDamage (Curse of Bloodletting's multiplier, then the DealPermanentAbilityDamage face primitive), counted at resolution: every Curse attached to that player, this one included (2HG: that HEAD's Curses only). A kill at the opponent's upkeep is credited to OUR turn N, as the executor does. Self-damage cannot kill us unless own_death_live (goldfish life model).
- coverage deferral -- Brainspoil: FULLY MODELLED. CAST: the shared targeted destroy (destroy_target, the Go for the Throat / Doom Blade path: MillRemovalTargetLegal / ResolveCreatureRemovalAt and the shared death cascade) plus destroy_target_unenchanted -- a creature some Aura is attached to (any permanent whose aura_attached_to names it) is not a legal target, tested when the cast is offered AND again at resolution (an Aura attached in between makes the spell do nothing, CR 608.2b). Legal targets are on BOTH sides, one searched cast per legal target class; no legal target -> never cast (CR 601.2c). NOT goldfish-inert: the passive opponent's spawned creatures never attack or block, but an opposing creature at the end of the opponent's turn breaks the FREE-TURN lock (core/FreeTurns.h, LockHolds), and Brainspoil is this list's only single-target answer to a body Wildfire's 4 damage leaves alive (the 6/6 spawn pattern). Our own creatures (Birds of Paradise only) are pruned by CursesProvider::OffersDestroyOwnTarget, a dominance prune (nothing in the list profits from our creature dying). 'It can't be regenerated': INERT -- the engine has no regeneration mechanic at all (Card.h Keyword::Regenerate is a tag no site reads). TRANSMUTE {1}{B}{B}: the Dimir House Guard shape (a from-hand activation riding Action::Kind::Channel, card discarded as part of the cost, ApplyTransmute -> PerformTutor, to hand, shuffle, EXACT mana value 5 via tutor_exact_mv): in this list Curse of Bloodletting, Curse of Death's Hold, Curse of Misfortunes, Curse of Thirst and Brainspoil. The found card is a SEARCHED axis, one variant per distinct legal library name; human play offers ONE transmute and the tutor chooser asks at resolution off the live library. Sorcery speed = the main-phase enumeration; like every trailing activation it resolves after the plan's casts, so the found card is castable from the next main.
- coverage deferral -- Kodama's Reach: Cultivate's exact effect and parameters; see Cultivate for the search, reveal and human-pick notes. Arcane matters only to splice.
- coverage deferral -- Jokulhaups: destroy_all_artifacts_creatures_lands: ONE shared resolver (ResolveDestroyAllArtifactsCreaturesLands, SpellEffects.h) at the instant/sorcery resolution site of both worlds (EffectHandler::ResolveImpl / TurnSolver apply_one, beside Worldfire), lockstep. ONE simultaneous destroy event (the Calming Verse halves DestroyRemoveTogether / DestroyFireTogether) covers every artifact, creature (an animated land counts) and land on BOTH sides: ours (Birds of Paradise, basics, shocklands, Savage Lands, an uncracked fetchland) and the opponent's lands and spawn bodies (a token ceases to exist). An indestructible permanent stays (CR 702.12b). Then each departure's cascade runs: a creature DIES (OnCreatureDies; FireOppCreatureDies for the opponent's), a land or artifact only leaves, and the CR 704.5m sweep puts an Aura whose host is gone into its owner's graveyard (Utopia Sprawl on a destroyed Forest). Enchantments and planeswalkers are untouched, so a Curse enchanting a PLAYER survives. TAP-FIRST: with the spell on the stack we hold priority and may activate mana abilities (CR 605.3a), and the mana floats until the phase ends (CR 106.4). So each of our untapped lands taps for mana first (FloatLandBeforeSacrifice, the Lotus Field / Karoo precedent: a multi-colour land floats the colour the rest of the line owes, and Utopia Sprawl's extra mana rides the tap). A sound fold: a doomed land's mana can only add to this phase, so a same-main Kodama's Reach or Birds after the wipe is payable. A land played AFTER Jokulhaups in the same main survives it: the cast is a position of the land-drop axis (Plan::land_slot; TurnSolver::PutsLandfallWatcher; GameState::deck_has_land_wipe in LandOrderMatters). FREE TURNS: in the lock trait (GoldFishRunner::DeckMayLockOpponent); it leaves the opponent no land and no creature, and an opponent turn that then ends without a land and without a creature is a free turn. Untargeted, so there is no viewer decision. [PARTIAL: 'They can't be regenerated' is NOT modelled. WHY provably inert: the engine has no regeneration mechanic (no shield, no replacement), so the clause can never change an outcome (the Saproling Burst precedent).
- coverage deferral -- Jokulhaups: PARTIAL, PROVISIONAL: an untapped mana CREATURE (Birds of Paradise) is not tapped first; FloatLandBeforeSacrifice floats lands only. WHY near-inert: a Birds cast this turn is summoning-sick, and an older one is normally tapped to pay Jokulhaups' own {4}{R}{R}.
- coverage deferral -- Jokulhaups: An uncracked fetchland is not cracked in response. Cracking it earlier in the line is the existing searched action and identical in a goldfish (the Calming Verse note).
- coverage deferral -- Jokulhaups: UNDERVALUED BY THE GOLDFISH (USER 2026-12-25): with Curse of Misfortunes out, Jokulhaups usually ENDS a real game (the opponent cannot rebuild while the Curses keep hitting), but the goldfish credits it only through the free-turn lock (an opponent holding a land replays it and is not locked) and the spawns it destroys, so it measures far weaker than it plays. CursesProvider offers it ONLY under the USER-ruled gate (MTG_CURSES_JOKULHAUPS_GATE, default on): while a Curse of Thirst, Curse of the Pierced Heart or Curse of Misfortunes enchants an opposing head (USER: 'it is fine to skip playing it' otherwise). A lossy narrowing, not a proof; human play and MTG_UNPRUNED see every cast.
- coverage deferral -- Utopia Sprawl: Land Aura (the Wild Growth shape) with TWO additions. (1) ENCHANT FOREST (land_aura_host_subtype "Forest"): only a land with the Forest subtype is a host -- enforced at every host-selection site (LegalEnchantTargets, so the searched host variants; a provider's narrowed host list is intersected with it; ResolveEnchantTarget's searched target AND fallback; the non-targeting attach; the in-loop land-Aura deploy; a same-turn karoo host). The Living Wish sideboard Island is never a host. (2) THE COLOUR IS LOCKED PER OBJECT as it enters (an as-enters REPLACEMENT, CR 614.12 -- etb_choose_color with land_aura_produces as the five-colour MENU) and afterwards the host's tap adds exactly ONE mana of THAT colour (LandAuraProducesFor), never a wild unit. The colour is a SEARCHED choice, not a provider pick: every cast is fanned into one plan variant per colour the provider admits (the ETB CHOICE AXIS; AccomplishedAlchemistProvider restricts it to G/U/W/B, the colours this list can spend -- red has no consumer), the pin rides the cast to resolution in both the executor and the rollout. In HUMAN PLAY the viewer asks (choose_color, the full five-colour list). A re-entering Sprawl is a new object and chooses afresh.
- coverage deferral -- Savage Lands: Tapped tri-land, the Seaside Citadel shape; both clauses modelled, nothing deferred. enters_tapped via the shared LandEntersTapped / LandWouldEnterTapped predicate; produces [B,R,G
- coverage deferral -- Bloodstained Mire: REAL battlefield fetchland for a HUMAN (Donate Stage 2, 2026-12-09; the Misty Rainforest / Windswept Heath shape): in the viewer its land drop offers every target to crack on play AND a hold, and a held Mire's activation pays 1 life and sacrifices it as costs, then searches a Swamp or Mountain card by CURRENT subtype (Watery Grave, a basic Swamp) and shuffles; it cannot tap for mana. AUTONOMOUS play has NO hold (USER 2026-11-14: 'Only very specific decks care about the hold'; the Misty ruling 2026-11-16): fetch_hold_human_only keeps the legacy immediate route at every life total (PerformFetch at the land drop: pulls the provider's FetchCandidates pick, that land enters resolving its own shock/tapped choice, pay 1 life, fetchland to graveyard), so Anti-Lifegain and Minotaur play exactly as before. Keeps a W/B/R/G `produces` ONLY so a copy in HAND counts as a flexible colour source for fixing heuristics (a global per-card hint: it omits U although in Donate it fetches Watery Grave -- left as is, changing it would move the other Mire decks); a fetchland on the battlefield has no mana ability (EffectiveProducesFor). 'Then shuffle' IS modelled (ShuffleAfterSearch, deterministic and lockstep), and a fail-to-find still shuffles (CR 701.19b, WhiffShuffle). Instant-speed activation is collapsed to the searched main-phase activation slots. A blocked or deferred activation leaves a real battlefield fetchland; its searched activation pays the life and sacrifices it only when those costs are legal.
- coverage deferral -- Wooded Foothills: REAL battlefield fetchland: its entry and searched activation are separate decisions; the activation pays 1 life and sacrifices this land as costs, then searches Mountain or Forest and shuffles. It cannot tap for mana. Native Triad priority offers the actual stacked activation in upkeep and both mains, with resolution-time target, entry and shock decisions. Its named provider retains held and crack-on-play land-drop choices; other decks retain their existing timing policies. Keeps a W/B/R/G `produces` ONLY so a copy in HAND counts as a flexible colour source for fixing heuristics (its pre-2026-11-06 legacy hint; its Mountain/Forest-typed targets reach those colours via duals); a fetchland on the battlefield has no mana ability (EffectiveProducesFor). Restored 2026-11-22 with Windswept Heath (docs/design/heath-produces-2026-11-22.md).
- coverage deferral -- Wildfire: each_player_sacrifices_lands 4 + damage_all_creatures 4: ONE shared resolver (ResolveEachPlayerSacrificesLands, SpellEffects.h) at the instant/sorcery resolution site of both worlds (EffectHandler::ResolveImpl / TurnSolver apply_one, beside Worldfire), lockstep, in the ORACLE ORDER: the sacrifices, then the damage. SweepDamageAmount returns 0 for this card so the generic Pyroclasm dispatch does not deal the damage a second time, ahead of the sacrifice. OUR FOUR (CR 101.4: chosen from one snapshot, then all leave): a SEARCHED axis. The menu (EachPlayerSacLandsPicks) is every distinct multiset of four of our lands over identity classes (SacLandTwins; F-L1, a tapped copy goes before an untapped twin; the Lotus Field menu), ordered by DecisionProvider::SpellLandSacrificeRanking and restricted only by a proven dominance (SpellLandSacrificeRestrict). The pick rides the cast's chosen_x (k+1; 0 = the provider's front), keyed #WF in both plan signatures. With four or fewer lands there is nothing to choose: all of them go. TAP-FIRST: each untapped victim taps for its mana in response first (FloatLandBeforeSacrifice, as Lotus Field's trigger does). Human play: four `sacrifice` board clicks, each over every remaining land of ours (unfolded; the menu's pick is the default; 'pick k of 4'). EACH OPPONENT (each 2HG head, on its own lands) sacrifices its OLDEST four lands in battlefield order, or all it has: the passive opponent's fixed rule (the annihilator precedent), not our choice, nothing surfaced. Each sacrificed land goes to its owner's graveyard through the land chokepoint SacrificeLandAt (attachments fall off; the CR 704.5m sweep then bins Utopia Sprawl). DAMAGE: the Pyroclasm resolver PerformDamageAllCreatures with 4 (real marked damage, both sides, indestructible respected, deaths resolved together): our Birds die, and an opponent spawn with toughness 4 or less dies. FREE TURNS: in the lock trait (GoldFishRunner::DeckMayLockOpponent); it strips an opponent head on four lands or fewer, while a spawn with toughness 5 or more, or a fifth land, keeps the lock off. A land played AFTER Wildfire in the same main is not sacrificed (the land-drop position axis, as Jokulhaups). [PARTIAL, inert: the sacrifices within the one event run one at a time with no trigger resolving in between; no card in the pool reads the board mid-event.
- coverage deferral -- Wildfire: PARTIAL: 2HG -- our teammate's own four lands are not modelled; the engine has no teammate board.
- coverage deferral -- Wildfire: UNDERVALUED BY THE GOLDFISH (USER 2026-12-25): 'a poor man's version of Jokulhaups' -- with Curses out it is a weaker version of the same real-game lock, which the goldfish credits only through the free-turn rule. CursesProvider offers it ONLY under the USER-ruled gate (MTG_CURSES_WILDFIRE_GATE, default on): the Jokulhaups Curse condition AND a full wipe of the opponent (every opposing head on four lands or fewer; every opposing creature dies to the 4 damage by its live toughness -- marked damage and Curse of Death's Hold's -1/-1 included). A lossy narrowing, not a proof; human play and MTG_UNPRUNED see every cast.
- coverage deferral -- Toxic Deluge: Goldfish-inert (USER ruling 2026-10-27: 'I wouldn't cast Toxic Deluge, personally. That is fine to prune, just like the do-nothing-in-goldfish cards'). The passive opponent's spawned tokens are never a threat, so the only real use is against our OWN creatures -- killing an Emrakul or an Ulamog, the Infinite Gyre to shuffle the graveyard back into the library -- and the USER rules that out: 'You can argue that getting the shuffle and card back in the library is useful, but it's not worth losing your threat on board.' So for Cyclone it is never cast (the Memory Lapse precedent: TurnSolver skips a goldfish_inert cast) -- a dead card in hand that can still be bottomed, discarded, put back by Brainstorm / Brainsurge, or walked past by a Cyclone (it is a sorcery, not a creature). MODELLED SINCE 2026-12-04 (pay_x_life_all_creatures_minus_x), cast ONLY by a provider that opts in (DecisionProvider::CastsModelledInertCard; every other provider, Cyclone included, still never casts it): the X life is an additional cost paid at the cast in both worlds (X <= life - 1: paying to 0 loses before it resolves), every creature gets -X/-X until end of turn (temporary P/T, cleared at cleanup), and the state-based deaths happen at once (owner's graveyard, undying / death triggers, Massacre Wurm's drain per opponent creature -- including a Wurm that dies in the same sweep, CR 603.10a look-back). X is SEARCHED: the smallest X per distinct death set (a sound dominance fold, MTG_TOXIC_DELUGE_X_FOLD, off when a later same-turn -N/-N or creature damage could use a survivor's lower toughness), never above the X that kills every creature; human play offers every X. BLACK DRAIN (USER 2026-12-04: 'Toxic Deluge could be worth it with Wurm and opponent creatures, but that is the only case I can think of.') opts in, and its removal prune (MTG_BLACKDRAIN_REMOVAL_PRUNE) offers the cast with Massacre Wurm on our battlefield AND an opponent creature, or (MTG_BLACKDRAIN_DELUGE_UNDYING, default ON pending the USER) with an own counterless undying creature (the USER's Geralf's Messenger exception: X=2 kills every counterless Messenger, each returns and drains 2), or (MTG_BLACKDRAIN_EDICT_SETUP) while a Consuming Vapors is pending with a payoff and the opponent has creatures of differing toughness. Donate (2026-12-09, PROVISIONAL ledger Q5): DonateProvider opts in and offers the cast only while we control an Abyssal Persecutor -- the sweep is a lock breaker (X=6 kills it, the opponent at <= 0 then loses); its only other goldfish effects (killing the opponent's spawns, Puca's Mischief's targets, or our stolen bodies) never help. REMAND-ONLY TARGET (2026-10-28, opt-in: DecisionProvider::AdmitRemandOnlyCast, keyed on goldfish_inert; Unpredictable Cyclone at ceiling >= 3 with MTG_CYCLONE_REMAND_INERT=1, default off): it may be cast ONLY with a Remand riding it -- it never resolves (back to hand), so X = 0 life is paid and the sweep is never realised.
- fetch hold review -- Bloodstained Mire (hold modelled), Wooded Foothills (hold modelled); record the provider timing policy in the deck analysis
- allowlisted divergence -- Wanderwine Prophets [keywords]: Champion is modeled by champion_merfolk with linked exile, return, sacrifice if no champion, and searched human choice. The engine has no generic cham
- allowlisted divergence -- Galerider Sliver [keywords]: Keyword-lord: 'Sliver creatures you control have flying' grants flying to your Slivers INCLUDING itself, so the card functionally has flying (modeled
- allowlisted divergence -- Striking Sliver [keywords]: Keyword-lord: grants first strike to your Slivers incl. itself (modeled self-innate). First strike is inert in goldfishing (no blockers). See oracle b
- allowlisted divergence -- Cloudshredder Sliver [keywords]: Keyword-lord: grants flying+haste to your Slivers incl. itself. Flying self-innate + inert in goldfishing; haste additionally granted to other Slivers
- allowlisted divergence -- Haytham Kenway [keywords]: 'Protection from Assassins' is a real keyword but inert in goldfishing (no Assassins in play); the protection-to-other-Knights is an anthem grant, not
- allowlisted divergence -- Goblin Piledriver [keywords]: 'Protection from blue' is a real keyword but inert in goldfishing (the passive opponent has no blue sources or blockers to target); the attack-trigger
- allowlisted divergence -- Progenitus [keywords]: 'Protection from everything' is a real keyword but inert in goldfishing (the passive opponent never targets, blocks, or damages); the graveyard shuffl
- allowlisted divergence -- Bloom Tender [keywords]: Scryfall lists 'vivid' in keywords -- a data quirk (no rules-meaningful innate keyword on this card); the each-color-among-permanents mana ability is
- allowlisted divergence -- Auriok Champion [keywords]: 'Protection from black and from red' is a real keyword but inert in goldfishing on all four DEBT axes (the passive opponent never damages, targets, bl
- allowlisted divergence -- Tourach, Dread Cantor [keywords]: 'Protection from white' is a real keyword but inert in goldfishing on all four DEBT axes (the passive opponent never casts, attacks or blocks; Black D
- allowlisted divergence -- Brightcap Badger [mana_cost]: ADVENTURE CARD (CR 715), authored as TWO entries -- 'Brightcap Badger' (the {3}{G} 3/4 creature face) and 'Fungus Frolic' (the {2}{G} instant half). S
- allowlisted divergence -- Fungus Frolic [mana_cost]: The ADVENTURE HALF of Brightcap Badger // Fungus Frolic -- see the Brightcap Badger entry. Scryfall's combined mana_cost is '{3}{G} // {2}{G}'; the in
- allowlisted divergence -- Fungus Frolic [P/T]: An Instant has no power or toughness. Scryfall reports 3/4 because it describes the COMBINED card, whose creature face is the 3/4 Brightcap Badger. Gi
- allowlisted divergence -- Mycoloth [keywords]: 'Devour 2' is a real keyword and is FULLY MODELLED -- but via the `devour` CardParam, not via Keyword::Devour. The engine's Keyword enum deliberately
- allowlisted divergence -- Brutal Cathar [keywords]: Transforming DFC (Brutal Cathar // Moonrage Brute): Scryfall reports CARD-LEVEL keywords for both faces. The front face's only keyword is Daybound, mo
- allowlisted divergence -- Moonrage Brute [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the front's Daybound and the layout's Transform; Nightbound is modelled structurall
- allowlisted divergence -- Bloodline Keeper [keywords]: Transforming DFC (Bloodline Keeper // Lord of Lineage): Scryfall reports CARD-LEVEL keywords for both faces (Flying, Transform). Transform is the layo
- allowlisted divergence -- Lord of Lineage [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the layout's Transform; the back face carries no transform of its own (transform_fr
- allowlisted divergence -- Emrakul, the Aeons Torn [keywords]: 'Protection from spells that are one or more colors' is a real keyword but INERT here (PROVISIONAL, ledger Q12): nothing in a goldfish game targets, d
- allowlisted divergence -- Garruk's Harbinger [keywords]: 'Hexproof from black' is a real keyword but INERT here (PROVISIONAL, user sign-off pending; disclosed in the card's bracket): the passive goldfish opp
- allowlisted divergence -- Bloated Contaminator [keywords]: Toxic and Proliferate are not engine keywords (the loader has no tag for either): toxic 1 is the toxic param (ApplyToxicPoison, both combat damage-ste
- allowlisted divergence -- Westvale Abbey [keywords]: Transforming DFC (Westvale Abbey // Ormendahl, Profane Prince): Scryfall reports CARD-LEVEL keywords for both faces (Flying, Lifelink, Indestructible,
- allowlisted divergence -- Ormendahl, Profane Prince [keywords]: Transforming DFC back face: Scryfall's card-level keywords include the layout's Transform; the back face carries no transform of its own (transform_fr
- allowlisted divergence -- Akroma, Angel of Fury [keywords]: Protection from white and blue is a printed keyword, but the passive opponent never targets, blocks, or damages Akroma. The engine has no generic Prot
- oracle_text advisory -- Dauntless Dourbark: oracle_text diverges (similarity 0.68); scryfall="Dauntless Dourbark's power and toughness are each equal to the number of Forests you control plus the number o
- oracle_text advisory -- Timber Protector: oracle_text diverges (similarity 0.46); scryfall='Other Treefolk creatures you control get +1/+1.\nOther Treefolk and Forests you control have indestructible.'
- oracle_text advisory -- Heartwood Storyteller: oracle_text diverges (similarity 0.66); scryfall="Whenever a player casts a noncreature spell, each of that player's opponents may draw a card."
- oracle_text advisory -- Great Oak Guardian: oracle_text diverges (similarity 0.58); scryfall='Flash (You may cast this spell any time you could cast an instant.)\nReach\nWhen this creature enters, creatur
- oracle_text advisory -- Lord of the Undead: oracle_text diverges (similarity 0.50); scryfall='Other Zombie creatures get +1/+1.\n{1}{B}, {T}: Return target Zombie card from your graveyard to your hand.'
- oracle_text advisory -- Lord of the Accursed: oracle_text diverges (similarity 0.48); scryfall='Other Zombies you control get +1/+1.\n{1}{B}, {T}: All Zombies gain menace until end of turn.'
- oracle_text advisory -- Gravecrawler: oracle_text diverges (similarity 0.57); scryfall="This creature can't block.\nYou may cast this card from your graveyard as long as you control a Zombie."
- oracle_text advisory -- Deeproot Pilgrimage: oracle_text diverges (similarity 0.55); scryfall='Whenever one or more nontoken Merfolk you control become tapped, create a 1/1 blue Merfolk creature token with
- oracle_text advisory -- Svyelun of Sea and Sky: oracle_text diverges (similarity 0.73); scryfall='Svyelun has indestructible as long as you control at least two other Merfolk.\nWhenever Svyelun attacks, draw
- oracle_text advisory -- Wanderwine Prophets: oracle_text diverges (similarity 0.11); scryfall='Champion a Merfolk (When this enters, sacrifice it unless you exile another Merfolk you control. When this lea
- oracle_text advisory -- Arid Mesa: oracle_text diverges (similarity 0.43); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Plains card, put it onto the battl
- oracle_text advisory -- Decimator of the Provinces: oracle_text diverges (similarity 0.22); scryfall="Emerge {6}{G}{G}{G} (You may cast this spell by sacrificing a creature and paying the emerge cost reduced by t
- oracle_text advisory -- End-Raze Forerunners: oracle_text diverges (similarity 0.15); scryfall='Vigilance, trample, haste\nWhen this creature enters, other creatures you control get +2/+2 and gain vigilance
- oracle_text advisory -- Flinthoof Boar: oracle_text diverges (similarity 0.17); scryfall='This creature gets +1/+1 as long as you control a Mountain.\n{R}: This creature gains haste until end of turn.
- oracle_text advisory -- Herald of Ilharg: oracle_text diverges (similarity 0.24); scryfall='Trample\nWhenever you cast a creature spell, put two +1/+1 counters on this creature. If that spell has mana v
- oracle_text advisory -- Herald's Horn: oracle_text diverges (similarity 0.26); scryfall="As this artifact enters, choose a creature type.\nCreature spells you cast of the chosen type cost {1} less to
- oracle_text advisory -- Ilharg, the Raze-Boar: oracle_text diverges (similarity 0.21); scryfall="Trample\nWhenever Ilharg attacks, you may put a creature card from your hand onto the battlefield tapped and a
- oracle_text advisory -- Raggadragga, Goreguts Boss: oracle_text diverges (similarity 0.23); scryfall='Each creature you control with a mana ability gets +2/+2.\nWhenever a creature you control with a mana ability
- oracle_text advisory -- Gideon, Ally of Zendikar: oracle_text diverges (similarity 0.10); scryfall='+1: Until end of turn, Gideon becomes a 5/5 Human Soldier Ally creature with indestructible that\'s still a pl
- oracle_text advisory -- Basri, Tomorrow's Champion: oracle_text diverges (similarity 0.15); scryfall="{W}, {T}, Exert Basri: Create a 1/1 white Cat creature token with lifelink. (An exerted creature won't untap d
- oracle_text advisory -- Incinerate: oracle_text diverges (similarity 0.47); scryfall="Incinerate deals 3 damage to any target. A creature dealt damage this way can't be regenerated this turn."
- oracle_text advisory -- Ensnaring Bridge: oracle_text diverges (similarity 0.43); scryfall="Creatures with power greater than the number of cards in your hand can't attack."
- oracle_text advisory -- Flamebreak: oracle_text diverges (similarity 0.53); scryfall="Flamebreak deals 3 damage to each creature without flying and each player. Creatures dealt damage this way can
- oracle_text advisory -- Pyromancer Ascension: oracle_text diverges (similarity 0.70); scryfall='Whenever you cast an instant or sorcery spell that has the same name as a card in your graveyard, you may put
- oracle_text advisory -- Goblin Guide: oracle_text diverges (similarity 0.60); scryfall="Haste\nWhenever this creature attacks, defending player reveals the top card of their library. If it's a land
- oracle_text advisory -- Light Up the Stage: oracle_text diverges (similarity 0.69); scryfall='Spectacle {R} (You may cast this spell for its spectacle cost rather than its mana cost if an opponent lost li
- oracle_text advisory -- Crystalline Sliver: oracle_text diverges (similarity 0.61); scryfall="All Slivers have shroud. (They can't be the targets of spells or abilities.)"
- oracle_text advisory -- Galerider Sliver: oracle_text diverges (similarity 0.41); scryfall='Sliver creatures you control have flying.'
- oracle_text advisory -- Striking Sliver: oracle_text diverges (similarity 0.31); scryfall='Sliver creatures you control have first strike. (They deal combat damage before creatures without first strike
- oracle_text advisory -- Cloudshredder Sliver: oracle_text diverges (similarity 0.48); scryfall='Sliver creatures you control have flying and haste.'
- oracle_text advisory -- Hibernation Sliver: oracle_text diverges (similarity 0.49); scryfall='All Slivers have "Pay 2 life: Return this permanent to its owner\'s hand."'
- oracle_text advisory -- Cavern of Souls: oracle_text diverges (similarity 0.23); scryfall="As this land enters, choose a creature type.\n{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Unclaimed Territory: oracle_text diverges (similarity 0.15); scryfall='As this land enters, choose a creature type.\n{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Secluded Courtyard: oracle_text diverges (similarity 0.21); scryfall='As this land enters, choose a creature type.\n{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana o
- oracle_text advisory -- Mutavault: oracle_text diverges (similarity 0.56); scryfall="{T}: Add {C}.\n{1}: This land becomes a 2/2 creature with all creature types until end of turn. It's still a l
- oracle_text advisory -- Aether Vial: oracle_text diverges (similarity 0.35); scryfall='At the beginning of your upkeep, you may put a charge counter on this artifact.\n{T}: You may put a creature c
- oracle_text advisory -- Reliquary Tower: oracle_text diverges (similarity 0.44); scryfall='You have no maximum hand size.\n{T}: Add {C}.'
- oracle_text advisory -- Dwarven Hold: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.\nYou may choose not to untap this land during your untap step.\nAt the beginning of y
- oracle_text advisory -- Mercadian Bazaar: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.\n{T}: Put a storage counter on this land.\n{T}, Remove any number of storage counters
- oracle_text advisory -- Rushwood Grove: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.\n{T}: Put a storage counter on this land.\n{T}, Remove any number of storage counters
- oracle_text advisory -- Hollow Trees: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.\nYou may choose not to untap this land during your untap step.\nAt the beginning of y
- oracle_text advisory -- Subterranean Hangar: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.\n{T}: Put a storage counter on this land.\n{T}, Remove any number of storage counters
- oracle_text advisory -- Tinder Farm: oracle_text diverges (similarity 0.16); scryfall='This land enters tapped.\n{T}: Add {G}.\n{T}, Sacrifice this land: Add {R}{W}.'
- oracle_text advisory -- Maze of Ith: oracle_text diverges (similarity 0.23); scryfall='{T}: Untap target attacking creature. Prevent all combat damage that would be dealt to and dealt by that creat
- oracle_text advisory -- Drop of Honey: oracle_text diverges (similarity 0.26); scryfall="At the beginning of your upkeep, destroy the creature with the least power. It can't be regenerated. If two or
- oracle_text advisory -- Fall of the Titans: oracle_text diverges (similarity 0.14); scryfall='Surge {X}{R} (You may cast this spell for its surge cost if you or a teammate has cast another spell this turn
- oracle_text advisory -- Temple of Epiphany: oracle_text diverges (similarity 0.60); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Thundering Falls: oracle_text diverges (similarity 0.63); scryfall='({T}: Add {U} or {R}.)\nThis land enters tapped.\nWhen this land enters, surveil 1. (Look at the top card of y
- oracle_text advisory -- Land's Edge: oracle_text diverges (similarity 0.51); scryfall='Discard a card: If the discarded card was a land card, this enchantment deals 2 damage to target player or pla
- oracle_text advisory -- Throes of Chaos: oracle_text diverges (similarity 0.06); scryfall='Cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland card tha
- oracle_text advisory -- Tournament Grounds: oracle_text diverges (similarity 0.37); scryfall='{T}: Add {C}.\n{T}: Add {R}, {W}, or {B}. Spend this mana only to cast a Knight or Equipment spell.'
- oracle_text advisory -- Dauntless Bodyguard: oracle_text diverges (similarity 0.55); scryfall='As this creature enters, choose another creature you control.\nSacrifice this creature: The chosen creature ga
- oracle_text advisory -- Venerable Knight: oracle_text diverges (similarity 0.52); scryfall='When this creature dies, put a +1/+1 counter on target Knight you control.'
- oracle_text advisory -- Acclaimed Contender: oracle_text diverges (similarity 0.45); scryfall='When this creature enters, if you control another Knight, look at the top five cards of your library. You may
- oracle_text advisory -- Knight Exemplar: oracle_text diverges (similarity 0.27); scryfall='First strike (This creature deals combat damage before creatures without first strike.)\nOther Knight creature
- oracle_text advisory -- Valiant Knight: oracle_text diverges (similarity 0.18); scryfall='Other Knights you control get +1/+1.\n{3}{W}{W}: Knights you control gain double strike until end of turn.'
- oracle_text advisory -- Kinsbaile Cavalier: oracle_text diverges (similarity 0.05); scryfall='Knight creatures you control have double strike.'
- oracle_text advisory -- Marshal of Zhalfir: oracle_text diverges (similarity 0.49); scryfall='Other Knights you control get +1/+1.\n{W}{U}, {T}: Tap another target creature.'
- oracle_text advisory -- Haytham Kenway: oracle_text diverges (similarity 0.53); scryfall='Protection from Assassins\nOther Knights you control get +2/+2 and have protection from Assassins.\nWhen Hayth
- oracle_text advisory -- Adeline, Resplendent Cathar: oracle_text diverges (similarity 0.76); scryfall="Vigilance\nAdeline's power is equal to the number of creatures you control.\nWhenever you attack, for each opp
- oracle_text advisory -- Accorder Paladin: oracle_text diverges (similarity 0.33); scryfall='Battle cry (Whenever this creature attacks, each other attacking creature gets +1/+0 until end of turn.)'
- oracle_text advisory -- Silverblade Paladin: oracle_text diverges (similarity 0.25); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Niv-Mizzet, the Firemind: oracle_text diverges (similarity 0.16); scryfall='Flying\nWhenever you draw a card, Niv-Mizzet deals 1 damage to any target.\n{T}: Draw a card.'
- oracle_text advisory -- Niv-Mizzet, Parun: oracle_text diverges (similarity 0.23); scryfall="This spell can't be countered.\nFlying\nWhenever you draw a card, Niv-Mizzet deals 1 damage to any target.\nWh
- oracle_text advisory -- Curiosity: oracle_text diverges (similarity 0.16); scryfall='Enchant creature\nWhenever enchanted creature deals damage to an opponent, you may draw a card.'
- oracle_text advisory -- Tandem Lookout: oracle_text diverges (similarity 0.38); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Hero of Bladehold: oracle_text diverges (similarity 0.50); scryfall='Battle cry (Whenever this creature attacks, each other attacking creature gets +1/+0 until end of turn.)\nWhen
- oracle_text advisory -- Silhana Ledgewalker: oracle_text diverges (similarity 0.61); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)\nThis creature can
- oracle_text advisory -- Keen Sense: oracle_text diverges (similarity 0.28); scryfall='Enchant creature\nWhenever enchanted creature deals damage to an opponent, you may draw a card.'
- oracle_text advisory -- Dryad Arbor: oracle_text diverges (similarity 0.49); scryfall='(This land isn\'t a spell, it\'s affected by summoning sickness, and it has "{T}: Add {G}.")'
- oracle_text advisory -- Windswept Heath: oracle_text diverges (similarity 0.16); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Plains card, put it onto the battlef
- oracle_text advisory -- Marsh Flats: oracle_text diverges (similarity 0.27); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Swamp card, put it onto the battlefi
- oracle_text advisory -- Bloodstained Mire: oracle_text diverges (similarity 0.14); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Mountain card, put it onto the battle
- oracle_text advisory -- Wooded Foothills: oracle_text diverges (similarity 0.23); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Mountain or Forest card, put it onto the battl
- oracle_text advisory -- Grove of the Burnwillows: oracle_text diverges (similarity 0.20); scryfall='{T}: Add {C}.\n{T}: Add {R} or {G}. Each opponent gains 1 life.'
- oracle_text advisory -- Ignoble Hierarch: oracle_text diverges (similarity 0.56); scryfall='Exalted (Whenever a creature you control attacks alone, that creature gets +1/+1 until end of turn.)\n{T}: Add
- oracle_text advisory -- Skyshroud Cutter: oracle_text diverges (similarity 0.38); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have each other player gain 5 life."
- oracle_text advisory -- Plague Drone: oracle_text diverges (similarity 0.70); scryfall='Flying\nRot Fly — If an opponent would gain life, that player loses that much life instead.'
- oracle_text advisory -- Aria of Flame: oracle_text diverges (similarity 0.78); scryfall='When this enchantment enters, each opponent gains 10 life.\nWhenever you cast an instant or sorcery spell, put
- oracle_text advisory -- Fiery Justice: oracle_text diverges (similarity 0.54); scryfall='Fiery Justice deals 5 damage divided as you choose among any number of targets. Target opponent gains 5 life.'
- oracle_text advisory -- Swords to Plowshares: oracle_text diverges (similarity 0.17); scryfall='Exile target creature. Its controller gains life equal to its power.'
- oracle_text advisory -- Invigorate: oracle_text diverges (similarity 0.52); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have an opponent gain 3 life.\nTarget
- oracle_text advisory -- Reverent Silence: oracle_text diverges (similarity 0.38); scryfall="If you control a Forest, rather than pay this spell's mana cost, you may have each other player gain 6 life.\n
- oracle_text advisory -- Idyllic Tutor: oracle_text diverges (similarity 0.30); scryfall='Search your library for an enchantment card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Enlightened Tutor: oracle_text diverges (similarity 0.32); scryfall='Search your library for an artifact or enchantment card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Forbidden Orchard: oracle_text diverges (similarity 0.33); scryfall='{T}: Add one mana of any color.\nWhenever you tap this land for mana, target opponent creates a 1/1 colorless
- oracle_text advisory -- Reflecting Pool: oracle_text diverges (similarity 0.26); scryfall='{T}: Add one mana of any type that a land you control could produce.'
- oracle_text advisory -- Izzet Signet: oracle_text diverges (similarity 0.05); scryfall='{1}, {T}: Add {U}{R}.'
- oracle_text advisory -- Ponder: oracle_text diverges (similarity 0.12); scryfall='Look at the top three cards of your library, then put them back in any order. You may shuffle.\nDraw a card.'
- oracle_text advisory -- Preordain: oracle_text diverges (similarity 0.27); scryfall='Scry 2, then draw a card. (To scry 2, look at the top two cards of your library, then put any number of them o
- oracle_text advisory -- Expressive Iteration: oracle_text diverges (similarity 0.45); scryfall='Look at the top three cards of your library. Put one of them into your hand, put one of them on the bottom of
- oracle_text advisory -- Crackle with Power: oracle_text diverges (similarity 0.17); scryfall='Crackle with Power deals five times X damage to each of up to X targets.'
- oracle_text advisory -- Remand: oracle_text diverges (similarity 0.12); scryfall="Counter target spell. If that spell is countered this way, put it into its owner's hand instead of into that p
- oracle_text advisory -- Memory Lapse: oracle_text diverges (similarity 0.40); scryfall="Counter target spell. If that spell is countered this way, put it on top of its owner's library instead of int
- oracle_text advisory -- Distorting Wake: oracle_text diverges (similarity 0.34); scryfall="Return X target nonland permanents to their owners' hands."
- oracle_text advisory -- Icy Blast: oracle_text diverges (similarity 0.64); scryfall="Tap X target creatures.\nFerocious — If you control a creature with power 4 or greater, those creatures don't
- oracle_text advisory -- Hinata, Dawn-Crowned: oracle_text diverges (similarity 0.31); scryfall='Flying, trample\nSpells you cast cost {1} less to cast for each target.\nSpells your opponents cast cost {1} m
- oracle_text advisory -- Izzet Boilerworks: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {U}{
- oracle_text advisory -- Orzhov Basilica: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {W}{
- oracle_text advisory -- Soulfire Eruption: oracle_text diverges (similarity 0.28); scryfall="Choose any number of target creatures, planeswalkers, and/or players. For each of them, exile the top card of
- oracle_text advisory -- Magma Opus: oracle_text diverges (similarity 0.46); scryfall='Magma Opus deals 4 damage divided as you choose among any number of targets. Tap two target permanents. Create
- oracle_text advisory -- Reality Spasm: oracle_text diverges (similarity 0.21); scryfall='Choose one —\n• Tap X target permanents.\n• Untap X target permanents.'
- oracle_text advisory -- Ornithopter of Paradise: oracle_text diverges (similarity 0.13); scryfall='Flying\n{T}: Add one mana of any color.'
- oracle_text advisory -- Gamble: oracle_text diverges (similarity 0.22); scryfall='Search your library for a card, put that card into your hand, discard a card at random, then shuffle.'
- oracle_text advisory -- Irencrag Feat: oracle_text diverges (similarity 0.10); scryfall='Add seven {R}. You can cast only one more spell this turn.'
- oracle_text advisory -- Pyretic Ritual: oracle_text diverges (similarity 0.05); scryfall='Add {R}{R}{R}.'
- oracle_text advisory -- Seething Song: oracle_text diverges (similarity 0.08); scryfall='Add {R}{R}{R}{R}{R}.'
- oracle_text advisory -- Desperate Ritual: oracle_text diverges (similarity 0.18); scryfall="Add {R}{R}{R}.\nSplice onto Arcane {1}{R} (As you cast an Arcane spell, you may reveal this card from your han
- oracle_text advisory -- Dragonlord Kolaghan: oracle_text diverges (similarity 0.53); scryfall='Flying, haste\nOther creatures you control have haste.\nWhenever an opponent casts a creature or planeswalker
- oracle_text advisory -- Karrthus, Tyrant of Jund: oracle_text diverges (similarity 0.37); scryfall='Flying, haste\nWhen Karrthus enters, gain control of all Dragons, then untap all Dragons.\nOther Dragon creatu
- oracle_text advisory -- Ruby Medallion: oracle_text diverges (similarity 0.17); scryfall='Red spells you cast cost {1} less to cast.'
- oracle_text advisory -- Lotus Bloom: oracle_text diverges (similarity 0.23); scryfall='Suspend 3—{0} (Rather than cast this card from your hand, pay {0} and exile it with three time counters on it.
- oracle_text advisory -- Rite of Flame: oracle_text diverges (similarity 0.21); scryfall='Add {R}{R}, then add {R} for each card named Rite of Flame in each graveyard.'
- oracle_text advisory -- Scourge of Valkas: oracle_text diverges (similarity 0.32); scryfall='Flying\nWhenever this creature or another Dragon you control enters, it deals X damage to any target, where X
- oracle_text advisory -- Lathliss, Dragon Queen: oracle_text diverges (similarity 0.31); scryfall='Flying\nWhenever another nontoken Dragon you control enters, create a 5/5 red Dragon creature token with flyin
- oracle_text advisory -- Utvara Hellkite: oracle_text diverges (similarity 0.24); scryfall='Flying\nWhenever a Dragon you control attacks, create a 6/6 red Dragon creature token with flying.'
- oracle_text advisory -- Dragonstorm: oracle_text diverges (similarity 0.16); scryfall='Search your library for a Dragon permanent card, put it onto the battlefield, then shuffle.\nStorm (When you c
- oracle_text advisory -- Apex of Power: oracle_text diverges (similarity 0.15); scryfall='Exile the top seven cards of your library. Until end of turn, you may cast spells from among them.\nIf this sp
- oracle_text advisory -- Slippery Bogle: oracle_text diverges (similarity 0.41); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)"
- oracle_text advisory -- Gladecover Scout: oracle_text diverges (similarity 0.76); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)"
- oracle_text advisory -- Kor Spiritdancer: oracle_text diverges (similarity 0.53); scryfall='This creature gets +2/+2 for each Aura attached to it.\nWhenever you cast an Aura spell, you may draw a card.'
- oracle_text advisory -- Light-Paws, Emperor's Voice: oracle_text diverges (similarity 0.74); scryfall='Whenever an Aura you control enters, if you cast it, you may search your library for an Aura card with mana va
- oracle_text advisory -- Ethereal Armor: oracle_text diverges (similarity 0.33); scryfall='Enchant creature\nEnchanted creature gets +1/+1 for each enchantment you control and has first strike.'
- oracle_text advisory -- Rancor: oracle_text diverges (similarity 0.29); scryfall="Enchant creature\nEnchanted creature gets +2/+0 and has trample.\nWhen this Aura is put into a graveyard from
- oracle_text advisory -- Daybreak Coronet: oracle_text diverges (similarity 0.31); scryfall='Enchant creature with another Aura attached to it\nEnchanted creature gets +3/+3 and has first strike, vigilan
- oracle_text advisory -- Armadillo Cloak: oracle_text diverges (similarity 0.56); scryfall='Enchant creature\nEnchanted creature gets +2/+2 and has trample.\nWhenever enchanted creature deals damage, yo
- oracle_text advisory -- Hyena Umbra: oracle_text diverges (similarity 0.52); scryfall='Enchant creature\nEnchanted creature gets +1/+1 and has first strike.\nUmbra armor (If enchanted creature woul
- oracle_text advisory -- Spirit Mantle: oracle_text diverges (similarity 0.66); scryfall='Enchant creature\nEnchanted creature gets +1/+1 and has protection from creatures.'
- oracle_text advisory -- Spider Umbra: oracle_text diverges (similarity 0.40); scryfall='Enchant creature\nEnchanted creature gets +1/+1 and has reach. (It can block creatures with flying.)\nUmbra ar
- oracle_text advisory -- Ancestral Mask: oracle_text diverges (similarity 0.59); scryfall='Enchant creature\nEnchanted creature gets +2/+2 for each other enchantment on the battlefield.'
- oracle_text advisory -- Alpha Authority: oracle_text diverges (similarity 0.54); scryfall="Enchant creature\nEnchanted creature has hexproof and can't be blocked by more than one creature."
- oracle_text advisory -- Gryff's Boon: oracle_text diverges (similarity 0.75); scryfall='Enchant creature\nEnchanted creature gets +1/+0 and has flying.\n{3}{W}: Return this card from your graveyard
- oracle_text advisory -- Audacity: oracle_text diverges (similarity 0.59); scryfall="Enchant creature\nEnchanted creature gets +2/+0 and has trample. (It can deal excess combat damage to the play
- oracle_text advisory -- All That Glitters: oracle_text diverges (similarity 0.57); scryfall='Enchant creature\nEnchanted creature gets +1/+1 for each artifact and/or enchantment you control.'
- oracle_text advisory -- Spirit Link: oracle_text diverges (similarity 0.32); scryfall='Enchant creature (Target a creature as you cast this. This card enters attached to that creature.)\nWhenever e
- oracle_text advisory -- Lion Umbra: oracle_text diverges (similarity 0.69); scryfall='Enchant modified creature (Equipment, Auras its controller controls, and counters are modifications.)\nEnchant
- oracle_text advisory -- Brushland: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{T}: Add {G} or {W}. This land deals 1 damage to you.'
- oracle_text advisory -- Branchloft Pathway: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {G}.'
- oracle_text advisory -- Darkbore Pathway: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {B}.'
- oracle_text advisory -- Goblin King: oracle_text diverges (similarity 0.31); scryfall='Other Goblins get +1/+1 and have mountainwalk.'
- oracle_text advisory -- Goblin Chieftain: oracle_text diverges (similarity 0.41); scryfall='Haste (This creature can attack and {T} as soon as it comes under your control.)\nOther Goblin creatures you c
- oracle_text advisory -- Goblin Warchief: oracle_text diverges (similarity 0.52); scryfall='Goblin spells you cast cost {1} less to cast.\nGoblins you control have haste.'
- oracle_text advisory -- Goblin Piledriver: oracle_text diverges (similarity 0.43); scryfall="Protection from blue (This creature can't be blocked, targeted, dealt damage, or enchanted by anything blue.)\
- oracle_text advisory -- Goblin Matron: oracle_text diverges (similarity 0.66); scryfall='When this creature enters, you may search your library for a Goblin card, reveal that card, put it into your h
- oracle_text advisory -- Mogg War Marshal: oracle_text diverges (similarity 0.56); scryfall='Echo {1}{R} (At the beginning of your upkeep, if this came under your control since the beginning of your last
- oracle_text advisory -- Siege-Gang Commander: oracle_text diverges (similarity 0.58); scryfall='When this creature enters, create three 1/1 red Goblin creature tokens.\n{1}{R}, Sacrifice a Goblin: This crea
- oracle_text advisory -- Skirk Prospector: oracle_text diverges (similarity 0.31); scryfall='Sacrifice a Goblin: Add {R}.'
- oracle_text advisory -- Krenko, Mob Boss: oracle_text diverges (similarity 0.43); scryfall='{T}: Create X 1/1 red Goblin creature tokens, where X is the number of Goblins you control.'
- oracle_text advisory -- Pashalik Mons: oracle_text diverges (similarity 0.52); scryfall='Whenever Pashalik Mons or another Goblin you control dies, Pashalik Mons deals 1 damage to any target.\n{3}{R}
- oracle_text advisory -- Rundvelt Hordemaster: oracle_text diverges (similarity 0.36); scryfall="Other Goblins you control get +1/+1.\nWhenever this creature or another Goblin you control dies, exile the top
- oracle_text advisory -- Goblin Lackey: oracle_text diverges (similarity 0.56); scryfall='Whenever this creature deals damage to a player, you may put a Goblin permanent card from your hand onto the b
- oracle_text advisory -- Muxus, Goblin Grandee: oracle_text diverges (similarity 0.46); scryfall='When Muxus enters, reveal the top six cards of your library. Put all Goblin creature cards with mana value 5 o
- oracle_text advisory -- Goblin Chainwhirler: oracle_text diverges (similarity 0.24); scryfall='First strike\nWhen this creature enters, it deals 1 damage to each opponent and each creature and planeswalker
- oracle_text advisory -- Twinshot Sniper: oracle_text diverges (similarity 0.50); scryfall='Reach\nWhen this creature enters, it deals 2 damage to any target.\nChannel — {1}{R}, Discard this card: It de
- oracle_text advisory -- Stingscourger: oracle_text diverges (similarity 0.71); scryfall="Echo {3}{R} (At the beginning of your upkeep, if this came under your control since the beginning of your last
- oracle_text advisory -- Hunted Phantasm: oracle_text diverges (similarity 0.34); scryfall="This creature can't be blocked.\nWhen this creature enters, target opponent creates five 1/1 red Goblin creatu
- oracle_text advisory -- Suture Priest: oracle_text diverges (similarity 0.49); scryfall='Whenever another creature you control enters, you may gain 1 life.\nWhenever a creature an opponent controls e
- oracle_text advisory -- Massacre Wurm: oracle_text diverges (similarity 0.38); scryfall='When this creature enters, creatures your opponents control get -2/-2 until end of turn.\nWhenever a creature
- oracle_text advisory -- Soul Warden: oracle_text diverges (similarity 0.15); scryfall='Whenever another creature enters, you gain 1 life.'
- oracle_text advisory -- Essence Warden: oracle_text diverges (similarity 0.24); scryfall='Whenever another creature enters, you gain 1 life.'
- oracle_text advisory -- City of Brass: oracle_text diverges (similarity 0.13); scryfall='Whenever this land becomes tapped, it deals 1 damage to you.\n{T}: Add one mana of any color.'
- oracle_text advisory -- Defense of the Heart: oracle_text diverges (similarity 0.43); scryfall='At the beginning of your upkeep, if an opponent controls three or more creatures, sacrifice this enchantment,
- oracle_text advisory -- Sylvan Scrying: oracle_text diverges (similarity 0.47); scryfall='Search your library for a land card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Crop Rotation: oracle_text diverges (similarity 0.42); scryfall='As an additional cost to cast this spell, sacrifice a land.\nSearch your library for a land card, put that car
- oracle_text advisory -- Varchild's War-Riders: oracle_text diverges (similarity 0.58); scryfall='Cumulative upkeep—Have an opponent create a 1/1 red Survivor creature token. (At the beginning of your upkeep,
- oracle_text advisory -- Azorius Chancery: oracle_text diverges (similarity 0.38); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {W}{
- oracle_text advisory -- Tree of Tales: oracle_text diverges (similarity 0.15); scryfall='{T}: Add {G}.'
- oracle_text advisory -- Misty Rainforest: oracle_text diverges (similarity 0.14); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Forest or Island card, put it onto the battlef
- oracle_text advisory -- Verdant Catacombs: oracle_text diverges (similarity 0.23); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Swamp or Forest card, put it onto the battlefi
- oracle_text advisory -- Scalding Tarn: oracle_text diverges (similarity 0.16); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for an Island or Mountain card, put it onto the batt
- oracle_text advisory -- Cosmic Spider-Man: oracle_text diverges (similarity 0.33); scryfall='Flying, first strike, trample, lifelink, haste\nAt the beginning of combat on your turn, other Spiders you con
- oracle_text advisory -- Mana Cannons: oracle_text diverges (similarity 0.44); scryfall='Whenever you cast a multicolored spell, this enchantment deals X damage to any target, where X is the number o
- oracle_text advisory -- Ancient Cornucopia: oracle_text diverges (similarity 0.43); scryfall="Whenever you cast a spell that's one or more colors, you may gain 1 life for each of that spell's colors. Do t
- oracle_text advisory -- Two-Headed Hellkite: oracle_text diverges (similarity 0.26); scryfall='Flying, menace, haste\nWhenever this creature attacks, draw two cards.'
- oracle_text advisory -- Progenitus: oracle_text diverges (similarity 0.28); scryfall="Protection from everything\nIf Progenitus would be put into a graveyard from anywhere, reveal Progenitus and s
- oracle_text advisory -- Faeburrow Elder: oracle_text diverges (similarity 0.36); scryfall='Vigilance\nThis creature gets +1/+1 for each color among permanents you control.\n{T}: For each color among pe
- oracle_text advisory -- Bloom Tender: oracle_text diverges (similarity 0.52); scryfall='Vivid — {T}: For each color among permanents you control, add one mana of that color.'
- oracle_text advisory -- Deathrite Shaman: oracle_text diverges (similarity 0.46); scryfall='{T}: Exile target land card from a graveyard. Add one mana of any color. (Activate only as an instant.)\n{B},
- oracle_text advisory -- Lightning Greaves: oracle_text diverges (similarity 0.18); scryfall="Equipped creature has haste and shroud. (It can't be the target of spells or abilities.)\nEquip {0}"
- oracle_text advisory -- Maelstrom Archangel: oracle_text diverges (similarity 0.31); scryfall='Flying\nWhenever this creature deals combat damage to a player, you may cast a spell from your hand without pa
- oracle_text advisory -- Jared Carthalion: oracle_text diverges (similarity 0.60); scryfall="+1: Create a 3/3 Kavu creature token with trample that's all colors.\n−3: Choose up to two target creatures. F
- oracle_text advisory -- Nicol Bolas, Planeswalker: oracle_text diverges (similarity 0.21); scryfall="+3: Destroy target noncreature permanent.\n−2: Gain control of target creature.\n−9: Nicol Bolas deals 7 damag
- oracle_text advisory -- Oko, Thief of Crowns: oracle_text diverges (similarity 0.42); scryfall='+2: Create a Food token. (It\'s an artifact with "{2}, {T}, Sacrifice this token: You gain 3 life.")\n+1: Targ
- oracle_text advisory -- Garth One-Eye: oracle_text diverges (similarity 0.34); scryfall="{T}: Choose a card name that hasn't been chosen from among Disenchant, Braingeyser, Terror, Shivan Dragon, Reg
- oracle_text advisory -- Black Lotus: oracle_text diverges (similarity 0.36); scryfall='{T}, Sacrifice this artifact: Add three mana of any one color.'
- oracle_text advisory -- Terror: oracle_text diverges (similarity 0.32); scryfall="Destroy target nonartifact, nonblack creature. It can't be regenerated."
- oracle_text advisory -- Shivan Dragon: oracle_text diverges (similarity 0.32); scryfall='Flying\n{R}: This creature gets +1/+0 until end of turn.'
- oracle_text advisory -- Regrowth: oracle_text diverges (similarity 0.46); scryfall='Return target card from your graveyard to your hand.'
- oracle_text advisory -- Unite the Coalition: oracle_text diverges (similarity 0.21); scryfall="Choose five. You may choose the same mode more than once.\n• Target permanent phases out.\n• Target player dra
- oracle_text advisory -- Disenchant: oracle_text diverges (similarity 0.21); scryfall='Destroy target artifact or enchantment.'
- oracle_text advisory -- Mirrorwing Dragon: oracle_text diverges (similarity 0.42); scryfall='Flying\nWhenever a player casts an instant or sorcery spell that targets only this creature, that player copie
- oracle_text advisory -- Zada, Hedron Grinder: oracle_text diverges (similarity 0.57); scryfall='Whenever you cast an instant or sorcery spell that targets only Zada, copy that spell for each other creature
- oracle_text advisory -- Goblin Instigator: oracle_text diverges (similarity 0.32); scryfall='When this creature enters, create a 1/1 red Goblin creature token.'
- oracle_text advisory -- Fists of Flame: oracle_text diverges (similarity 0.36); scryfall="Draw a card. Until end of turn, target creature gains trample and gets +1/+0 for each card you've drawn this t
- oracle_text advisory -- Luxurious Libation: oracle_text diverges (similarity 0.24); scryfall='Target creature gets +X/+X until end of turn. Create a 1/1 green and white Citizen creature token.'
- oracle_text advisory -- Fortifying Draught: oracle_text diverges (similarity 0.33); scryfall='You gain 2 life. Target creature gets +X/+X until end of turn, where X is the amount of life you gained this t
- oracle_text advisory -- Gold Rush: oracle_text diverges (similarity 0.36); scryfall='Create a Treasure token. Until end of turn, up to one target creature gets +2/+2 for each Treasure you control
- oracle_text advisory -- Ancestral Anger: oracle_text diverges (similarity 0.52); scryfall='Target creature gains trample and gets +X/+0 until end of turn, where X is 1 plus the number of cards named An
- oracle_text advisory -- Oracle's Restoration: oracle_text diverges (similarity 0.10); scryfall='Target creature you control gets +1/+1 until end of turn. You draw a card and gain 1 life.'
- oracle_text advisory -- Expedite: oracle_text diverges (similarity 0.29); scryfall='Target creature gains haste until end of turn.\nDraw a card.'
- oracle_text advisory -- Impolite Entrance: oracle_text diverges (similarity 0.18); scryfall='Target creature gains trample and haste until end of turn.\nDraw a card.'
- oracle_text advisory -- Scale the Heights: oracle_text diverges (similarity 0.49); scryfall='Put a +1/+1 counter on up to one target creature. You gain 2 life. You may play an additional land this turn.\
- oracle_text advisory -- Twinflame: oracle_text diverges (similarity 0.42); scryfall="Strive — This spell costs {2}{R} more to cast for each target beyond the first.\nChoose any number of target c
- oracle_text advisory -- Gruul Turf: oracle_text diverges (similarity 0.39); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {R}{
- oracle_text advisory -- Kazandu Refuge: oracle_text diverges (similarity 0.50); scryfall='This land enters tapped.\nWhen this land enters, you gain 1 life.\n{T}: Add {R} or {G}.'
- oracle_text advisory -- Rootbound Crag: oracle_text diverges (similarity 0.43); scryfall='This land enters tapped unless you control a Mountain or a Forest.\n{T}: Add {R} or {G}.'
- oracle_text advisory -- Colossus Hammer: oracle_text diverges (similarity 0.25); scryfall='Equipped creature gets +10/+10 and loses flying.\nEquip {8} ({8}: Attach to target creature you control. Equip
- oracle_text advisory -- Loxodon Warhammer: oracle_text diverges (similarity 0.36); scryfall='Equipped creature gets +3/+0 and has trample and lifelink.\nEquip {3}'
- oracle_text advisory -- Shadowspear: oracle_text diverges (similarity 0.54); scryfall='Equipped creature gets +1/+1 and has trample and lifelink.\n{1}: Permanents your opponents control lose hexpro
- oracle_text advisory -- Grafted Wargear: oracle_text diverges (similarity 0.52); scryfall='Equipped creature gets +3/+2.\nWhenever this Equipment becomes unattached from a permanent, sacrifice that per
- oracle_text advisory -- O-Naginata: oracle_text diverges (similarity 0.49); scryfall='This Equipment can be attached only to a creature with power 3 or greater.\nEquipped creature gets +3/+0 and h
- oracle_text advisory -- Ancient Den: oracle_text diverges (similarity 0.02); scryfall='{T}: Add {W}.'
- oracle_text advisory -- Bone Saw: oracle_text diverges (similarity 0.29); scryfall='Equipped creature gets +1/+0.\nEquip {1} ({1}: Attach to target creature you control. Equip only as a sorcery.
- oracle_text advisory -- Paradise Mantle: oracle_text diverges (similarity 0.10); scryfall='Equipped creature has "{T}: Add one mana of any color."\nEquip {1}'
- oracle_text advisory -- Cathar's Shield: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +0/+3 and has vigilance.\nEquip {3} ({3}: Attach to target creature you control. Equip
- oracle_text advisory -- Accorder's Shield: oracle_text diverges (similarity 0.23); scryfall="Equipped creature gets +0/+3 and has vigilance. (Attacking doesn't cause it to tap.)\nEquip {3} ({3}: Attach t
- oracle_text advisory -- Kite Shield: oracle_text diverges (similarity 0.52); scryfall='Equipped creature gets +0/+3.\nEquip {3} ({3}: Attach to target creature you control. Equip only as a sorcery.
- oracle_text advisory -- Spidersilk Net: oracle_text diverges (similarity 0.22); scryfall='Equipped creature gets +0/+2 and has reach. (It can block creatures with flying.)\nEquip {2} ({2}: Attach to t
- oracle_text advisory -- Golem-Skin Gauntlets: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +1/+0 for each Equipment attached to it.\nEquip {2} ({2}: Attach to target creature you
- oracle_text advisory -- Skateboard: oracle_text diverges (similarity 0.19); scryfall='When this Equipment enters, tap target permanent.\nEquipped creature gets +1/+0 and has haste.\nEquip {1} ({1}
- oracle_text advisory -- Dragonfire Blade: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +2/+2 and has hexproof from monocolored.\nEquip {4}. This ability costs {1} less to act
- oracle_text advisory -- Deconstruction Hammer: oracle_text diverges (similarity 0.17); scryfall='Equipped creature gets +1/+1 and has "{3}, {T}, Sacrifice Deconstruction Hammer: Destroy target artifact or en
- oracle_text advisory -- Sram, Senior Edificer: oracle_text diverges (similarity 0.08); scryfall='Whenever you cast an Aura, Equipment, or Vehicle spell, draw a card.'
- oracle_text advisory -- Cid, Freeflier Pilot: oracle_text diverges (similarity 0.13); scryfall='Equipment and Vehicle spells you cast cost {1} less to cast.\nJump — During your turn, Cid has flying.\n{2}, {
- oracle_text advisory -- Sigarda's Aid: oracle_text diverges (similarity 0.14); scryfall='You may cast Aura and Equipment spells as though they had flash.\nWhenever an Equipment you control enters, yo
- oracle_text advisory -- Dwalin, Weaponmaster: oracle_text diverges (similarity 0.12); scryfall='First strike\nWhenever Dwalin enters or attacks, put a hone counter on each Equipment you control. (Each hone
- oracle_text advisory -- Ardenn, Intrepid Archaeologist: oracle_text diverges (similarity 0.17); scryfall='At the beginning of combat on your turn, you may attach any number of Auras and Equipment you control to targe
- oracle_text advisory -- Umezawa's Jitte: oracle_text diverges (similarity 0.47); scryfall="Whenever equipped creature deals combat damage, put two charge counters on Umezawa's Jitte.\nRemove a charge c
- oracle_text advisory -- Kor Duelist: oracle_text diverges (similarity 0.43); scryfall='As long as this creature is equipped, it has double strike. (It deals both first-strike and regular combat dam
- oracle_text advisory -- Puresteel Paladin: oracle_text diverges (similarity 0.34); scryfall='Whenever an Equipment you control enters, you may draw a card.\nMetalcraft — Equipment you control have equip
- oracle_text advisory -- Balan, Wandering Knight: oracle_text diverges (similarity 0.30); scryfall='First strike\nBalan has double strike as long as two or more Equipment are attached to it.\n{1}{W}: Attach all
- oracle_text advisory -- Armored Skyhunter: oracle_text diverges (similarity 0.49); scryfall='Flying\nWhenever this creature attacks, look at the top six cards of your library. You may put an Aura or Equi
- oracle_text advisory -- Kemba, Kha Regent: oracle_text diverges (similarity 0.34); scryfall='At the beginning of your upkeep, create a 2/2 white Cat creature token for each Equipment attached to Kemba.'
- oracle_text advisory -- Stoneforge Mystic: oracle_text diverges (similarity 0.44); scryfall='When this creature enters, you may search your library for an Equipment card, reveal it, put it into your hand
- oracle_text advisory -- Unexpectedly Absent: oracle_text diverges (similarity 0.28); scryfall="Put target nonland permanent into its owner's library just beneath the top X cards of that library."
- oracle_text advisory -- Boros Garrison: oracle_text diverges (similarity 0.34); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {R}{
- oracle_text advisory -- Elvish Archdruid: oracle_text diverges (similarity 0.38); scryfall='Other Elf creatures you control get +1/+1.\n{T}: Add {G} for each Elf you control.'
- oracle_text advisory -- Priest of Titania: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {G} for each Elf on the battlefield.'
- oracle_text advisory -- Immaculate Magistrate: oracle_text diverges (similarity 0.16); scryfall='{T}: Put a +1/+1 counter on target creature for each Elf you control.'
- oracle_text advisory -- Joraga Warcaller: oracle_text diverges (similarity 0.31); scryfall='Multikicker {1}{G} (You may pay an additional {1}{G} any number of times as you cast this spell.)\nThis creatu
- oracle_text advisory -- Allosaurus Shepherd: oracle_text diverges (similarity 0.22); scryfall="This spell can't be countered.\nGreen spells you control can't be countered.\n{4}{G}{G}: Until end of turn, ea
- oracle_text advisory -- Taunting Elf: oracle_text diverges (similarity 0.13); scryfall='All creatures able to block this creature do so.'
- oracle_text advisory -- Elvish Clancaller: oracle_text diverges (similarity 0.33); scryfall='Other Elves you control get +1/+1.\n{4}{G}{G}, {T}: Search your library for a card named Elvish Clancaller, pu
- oracle_text advisory -- Imperious Perfect: oracle_text diverges (similarity 0.07); scryfall='Other Elves you control get +1/+1.\n{G}, {T}: Create a 1/1 green Elf Warrior creature token.'
- oracle_text advisory -- Dwynen, Gilt-Leaf Daen: oracle_text diverges (similarity 0.26); scryfall='Reach (This creature can block creatures with flying.)\nOther Elf creatures you control get +1/+1.\nWhenever D
- oracle_text advisory -- Pelt Collector: oracle_text diverges (similarity 0.21); scryfall="Whenever another creature you control enters or dies, if that creature's power is greater than this creature's
- oracle_text advisory -- Galadhrim Brigade: oracle_text diverges (similarity 0.32); scryfall='Squad {1}{G} (As an additional cost to cast this spell, you may pay {1}{G} any number of times. When this crea
- oracle_text advisory -- Leaf-Crowned Visionary: oracle_text diverges (similarity 0.22); scryfall='Other Elves you control get +1/+1.\nWhenever you cast an Elf spell, you may pay {G}. If you do, draw a card.'
- oracle_text advisory -- Marwyn, the Nurturer: oracle_text diverges (similarity 0.31); scryfall="Whenever another Elf you control enters, put a +1/+1 counter on Marwyn.\n{T}: Add an amount of {G} equal to Ma
- oracle_text advisory -- Arbor Elf: oracle_text diverges (similarity 0.08); scryfall='{T}: Untap target Forest.'
- oracle_text advisory -- Wirewood Lodge: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.\n{G}, {T}: Untap target Elf.'
- oracle_text advisory -- Worldly Tutor: oracle_text diverges (similarity 0.41); scryfall='Search your library for a creature card, reveal it, then shuffle and put the card on top.'
- oracle_text advisory -- Mirri's Guile: oracle_text diverges (similarity 0.44); scryfall='At the beginning of your upkeep, you may look at the top three cards of your library, then put them back in an
- oracle_text advisory -- Call of the Wild: oracle_text diverges (similarity 0.52); scryfall="{2}{G}{G}: Reveal the top card of your library. If it's a creature card, put it onto the battlefield. Otherwis
- oracle_text advisory -- Hornet Queen: oracle_text diverges (similarity 0.41); scryfall='Flying, deathtouch\nWhen this creature enters, create four 1/1 green Insect creature tokens with flying and de
- oracle_text advisory -- Terastodon: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, you may destroy up to three target noncreature permanents. For each permanent put i
- oracle_text advisory -- Elderscale Wurm: oracle_text diverges (similarity 0.28); scryfall='Trample\nWhen this creature enters, if your life total is less than 7, your life total becomes 7.\nAs long as
- oracle_text advisory -- Craterhoof Behemoth: oracle_text diverges (similarity 0.44); scryfall='Haste\nWhen this creature enters, creatures you control gain trample and get +X/+X until end of turn, where X
- oracle_text advisory -- Worldspine Wurm: oracle_text diverges (similarity 0.39); scryfall="Trample\nWhen this creature dies, create three 5/5 green Wurm creature tokens with trample.\nWhen Worldspine W
- oracle_text advisory -- Vaultborn Tyrant: oracle_text diverges (similarity 0.47); scryfall="Trample\nWhenever this creature or another creature you control with power 4 or greater enters, you gain 3 lif
- oracle_text advisory -- Natural Order: oracle_text diverges (similarity 0.38); scryfall='As an additional cost to cast this spell, sacrifice a green creature.\nSearch your library for a green creatur
- oracle_text advisory -- Turntimber Symbiosis: oracle_text diverges (similarity 0.45); scryfall='Look at the top seven cards of your library. You may put a creature card from among them onto the battlefield.
- oracle_text advisory -- Boros Reckoner: oracle_text diverges (similarity 0.12); scryfall='Whenever this creature is dealt damage, it deals that much damage to any target.\n{R/W}: This creature gains f
- oracle_text advisory -- Burning-Fist Minotaur: oracle_text diverges (similarity 0.12); scryfall='First strike\n{1}{R}, Discard a card: This creature gets +2/+0 until end of turn.'
- oracle_text advisory -- Deathbellow Raider: oracle_text diverges (similarity 0.16); scryfall='This creature attacks each combat if able.\n{2}{B}: Regenerate this creature.'
- oracle_text advisory -- Fanatic of Mogis: oracle_text diverges (similarity 0.39); scryfall='When this creature enters, it deals damage to each opponent equal to your devotion to red. (Each {R} in the ma
- oracle_text advisory -- Gnarled Scarhide: oracle_text diverges (similarity 0.34); scryfall="Bestow {3}{B} (If you cast this card for its bestow cost, it's an Aura spell with enchant creature. It becomes
- oracle_text advisory -- Kragma Warcaller: oracle_text diverges (similarity 0.33); scryfall='Minotaur creatures you control have haste.\nWhenever a Minotaur you control attacks, it gets +2/+0 until end o
- oracle_text advisory -- Neheb, the Worthy: oracle_text diverges (similarity 0.25); scryfall='First strike\nOther Minotaurs you control have first strike.\nAs long as you have one or fewer cards in hand,
- oracle_text advisory -- Rageblood Shaman: oracle_text diverges (similarity 0.35); scryfall='Trample\nOther Minotaur creatures you control get +1/+1 and have trample.'
- oracle_text advisory -- Ragemonger: oracle_text diverges (similarity 0.45); scryfall='Minotaur spells you cast cost {B}{R} less to cast. This effect reduces only the amount of colored mana you pay
- oracle_text advisory -- Rakdos Carnarium: oracle_text diverges (similarity 0.36); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {B}{
- oracle_text advisory -- Dimir Aqueduct: oracle_text diverges (similarity 0.20); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {U}{
- oracle_text advisory -- Treasure Cruise: oracle_text diverges (similarity 0.15); scryfall='Delve (Each card you exile from your graveyard while casting this spell pays for {1}.)\nDraw three cards.'
- oracle_text advisory -- Dig Through Time: oracle_text diverges (similarity 0.23); scryfall='Delve (Each card you exile from your graveyard while casting this spell pays for {1}.)\nLook at the top seven
- oracle_text advisory -- Sethron, Hurloon General: oracle_text diverges (similarity 0.34); scryfall='Whenever Sethron or another nontoken Minotaur you control enters, create a 2/3 red Minotaur creature token.\n{
- oracle_text advisory -- Slaughter-Priest of Mogis: oracle_text diverges (similarity 0.21); scryfall='Whenever you sacrifice a permanent, this creature gets +2/+0 until end of turn.\n{2}, Sacrifice another creatu
- oracle_text advisory -- Atsushi, the Blazing Sky: oracle_text diverges (similarity 0.43); scryfall='Flying, trample\nWhen Atsushi dies, choose one —\n• Exile the top two cards of your library. Until the end of
- oracle_text advisory -- Inferno of the Star Mounts: oracle_text diverges (similarity 0.34); scryfall="This spell can't be countered.\nFlying, haste\n{R}: Inferno of the Star Mounts gets +1/+0 until end of turn. W
- oracle_text advisory -- Dragon Tempest: oracle_text diverges (similarity 0.34); scryfall='Whenever a creature you control with flying enters, it gains haste until end of turn.\nWhenever a Dragon you c
- oracle_text advisory -- Urza's Incubator: oracle_text diverges (similarity 0.15); scryfall='As this artifact enters, choose a creature type.\nCreature spells of the chosen type cost {2} less to cast.'
- oracle_text advisory -- Mind Stone: oracle_text diverges (similarity 0.25); scryfall='{T}: Add {C}.\n{1}, {T}, Sacrifice this artifact: Draw a card.'
- oracle_text advisory -- Fire Diamond: oracle_text diverges (similarity 0.11); scryfall='This artifact enters tapped.\n{T}: Add {R}.'
- oracle_text advisory -- Dragonspeaker Shaman: oracle_text diverges (similarity 0.15); scryfall='Dragon spells you cast cost {2} less to cast.'
- oracle_text advisory -- Glorybringer: oracle_text diverges (similarity 0.46); scryfall="Flying, haste\nYou may exert this creature as it attacks. When you do, it deals 4 damage to target non-Dragon
- oracle_text advisory -- Haven of the Spirit Dragon: oracle_text diverges (similarity 0.32); scryfall='{T}: Add {C}.\n{T}: Add one mana of any color. Spend this mana only to cast a Dragon creature spell.\n{2}, {T}
- oracle_text advisory -- Nest Invader: oracle_text diverges (similarity 0.27); scryfall='When this creature enters, create a 0/1 colorless Eldrazi Spawn creature token. It has "Sacrifice this token:
- oracle_text advisory -- Young Pyromancer: oracle_text diverges (similarity 0.28); scryfall='Whenever you cast an instant or sorcery spell, create a 1/1 red Elemental creature token.'
- oracle_text advisory -- Undercellar Myconid: oracle_text diverges (similarity 0.39); scryfall='Whenever this creature enters or dies, create a 1/1 green Saproling creature token.\n{T}: Add one mana of any
- oracle_text advisory -- Frontline Heroism: oracle_text diverges (similarity 0.39); scryfall='When this enchantment enters, create a 1/1 red Soldier creature token with haste.\nWhenever you cast a spell t
- oracle_text advisory -- Adarkar Wastes: oracle_text diverges (similarity 0.29); scryfall='{T}: Add {C}.\n{T}: Add {W} or {U}. This land deals 1 damage to you.'
- oracle_text advisory -- Caves of Koilos: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.\n{T}: Add {W} or {B}. This land deals 1 damage to you.'
- oracle_text advisory -- Yavimaya Coast: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.\n{T}: Add {G} or {U}. This land deals 1 damage to you.'
- oracle_text advisory -- Llanowar Wastes: oracle_text diverges (similarity 0.68); scryfall='{T}: Add {C}.\n{T}: Add {B} or {G}. This land deals 1 damage to you.'
- oracle_text advisory -- Conservatory: oracle_text diverges (similarity 0.64); scryfall='This land enters tapped.\n{T}: Add {G} or {W}.\n{4}, {T}: Investigate. (Create a Clue token. It\'s an artifact
- oracle_text advisory -- Shivan Gorge: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{2}{R}, {T}: Shivan Gorge deals 1 damage to each opponent.'
- oracle_text advisory -- Mariposa Military Base: oracle_text diverges (similarity 0.26); scryfall='You may have this land enter tapped. If you do, you get two rad counters.\n{T}: Add {C}.\n{5}, {T}: Draw a car
- oracle_text advisory -- Eldrazi Displacer: oracle_text diverges (similarity 0.47); scryfall="Devoid (This card has no color.)\n{2}{C}: Exile another target creature, then return it to the battlefield tap
- oracle_text advisory -- Emiel the Blessed: oracle_text diverges (similarity 0.48); scryfall="{3}: Exile another target creature you control, then return it to the battlefield under its owner's control.\n
- oracle_text advisory -- Cloud of Faeries: oracle_text diverges (similarity 0.25); scryfall='Flying\nWhen this creature enters, untap up to two lands.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Peregrine Drake: oracle_text diverges (similarity 0.22); scryfall='Flying\nWhen this creature enters, untap up to five lands.'
- oracle_text advisory -- Wild Growth: oracle_text diverges (similarity 0.50); scryfall='Enchant land\nWhenever enchanted land is tapped for mana, its controller adds an additional {G}.'
- oracle_text advisory -- Cryptolith Rite: oracle_text diverges (similarity 0.05); scryfall='Creatures you control have "{T}: Add one mana of any color."'
- oracle_text advisory -- Overgrowth: oracle_text diverges (similarity 0.61); scryfall='Enchant land\nWhenever enchanted land is tapped for mana, its controller adds an additional {G}{G}.'
- oracle_text advisory -- Fertile Ground: oracle_text diverges (similarity 0.49); scryfall='Enchant land\nWhenever enchanted land is tapped for mana, its controller adds an additional one mana of any co
- oracle_text advisory -- Trace of Abundance: oracle_text diverges (similarity 0.34); scryfall="Enchant land\nEnchanted land has shroud. (It can't be the target of spells or abilities.)\nWhenever enchanted
- oracle_text advisory -- Training Grounds: oracle_text diverges (similarity 0.49); scryfall="Activated abilities of creatures you control cost {2} less to activate. This effect can't reduce the mana in t
- oracle_text advisory -- Eladamri's Call: oracle_text diverges (similarity 0.61); scryfall='Search your library for a creature card, reveal that card, put it into your hand, then shuffle.'
- oracle_text advisory -- Stroke of Genius: oracle_text diverges (similarity 0.04); scryfall='Target player draws X cards.'
- oracle_text advisory -- Vexing Shusher: oracle_text diverges (similarity 0.05); scryfall="This spell can't be countered.\n{R/G}: Target spell can't be countered."
- oracle_text advisory -- Essence Depleter: oracle_text diverges (similarity 0.13); scryfall='Devoid (This card has no color.)\n{1}{C}: Target opponent loses 1 life and you gain 1 life. ({C} represents co
- oracle_text advisory -- Dimensional Infiltrator: oracle_text diverges (similarity 0.14); scryfall="Devoid (This card has no color.)\nFlash\nFlying\n{1}{C}: Target opponent exiles the top card of their library.
- oracle_text advisory -- Living Wish: oracle_text diverges (similarity 0.08); scryfall='You may reveal a creature or land card you own from outside the game and put it into your hand. Exile Living W
- oracle_text advisory -- Aether Hub: oracle_text diverges (similarity 0.08); scryfall='When this land enters, you get {E} (an energy counter).\n{T}: Add {C}.\n{T}, Pay {E}: Add one mana of any colo
- oracle_text advisory -- Maelstrom Wanderer: oracle_text diverges (similarity 0.34); scryfall='Creatures you control have haste.\nCascade, cascade (When you cast this spell, exile cards from the top of you
- oracle_text advisory -- Annoyed Altisaur: oracle_text diverges (similarity 0.50); scryfall='Reach, trample\nCascade (When you cast this spell, exile cards from the top of your library until you exile a
- oracle_text advisory -- Sakashima's Protege: oracle_text diverges (similarity 0.28); scryfall='Flash\nCascade (When you cast this spell, exile cards from the top of your library until you exile a nonland c
- oracle_text advisory -- Boarding Party: oracle_text diverges (similarity 0.62); scryfall='Haste\nCascade (When you cast this spell, exile cards from the top of your library until you exile a nonland c
- oracle_text advisory -- Breaching Dragonstorm: oracle_text diverges (similarity 0.26); scryfall="When this enchantment enters, exile cards from the top of your library until you exile a nonland card. You may
- oracle_text advisory -- Call Forth the Tempest: oracle_text diverges (similarity 0.40); scryfall="Cascade, cascade (When you cast this spell, exile cards from the top of your library until you exile a nonland
- oracle_text advisory -- Creative Technique: oracle_text diverges (similarity 0.33); scryfall='Demonstrate (When you cast this spell, you may copy it. If you do, choose an opponent to also copy it.)\nShuff
- oracle_text advisory -- Dwarven Ruins: oracle_text diverges (similarity 0.09); scryfall='This land enters tapped.\n{T}: Add {R}.\n{T}, Sacrifice this land: Add {R}{R}.'
- oracle_text advisory -- Svyelunite Temple: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {U}.\n{T}, Sacrifice this land: Add {U}{U}.'
- oracle_text advisory -- Hickory Woodlot: oracle_text diverges (similarity 0.24); scryfall='This land enters tapped with two depletion counters on it.\n{T}, Remove a depletion counter from this land: Ad
- oracle_text advisory -- Melira, Sylvok Outcast: oracle_text diverges (similarity 0.34); scryfall="You can't get poison counters.\nCreatures you control can't have -1/-1 counters put on them.\nCreatures your o
- oracle_text advisory -- Vizier of Remedies: oracle_text diverges (similarity 0.55); scryfall='If one or more -1/-1 counters would be put on a creature you control, that many -1/-1 counters minus one are p
- oracle_text advisory -- Kitchen Finks: oracle_text diverges (similarity 0.33); scryfall="When this creature enters, you gain 2 life.\nPersist (When this creature dies, if it had no -1/-1 counters on
- oracle_text advisory -- Murderous Redcap: oracle_text diverges (similarity 0.51); scryfall="When this creature enters, it deals damage equal to its power to any target.\nPersist (When this creature dies
- oracle_text advisory -- Carrion Feeder: oracle_text diverges (similarity 0.28); scryfall="This creature can't block.\nSacrifice a creature: Put a +1/+1 counter on this creature."
- oracle_text advisory -- Bloodthrone Vampire: oracle_text diverges (similarity 0.26); scryfall='Sacrifice a creature: This creature gets +2/+2 until end of turn.'
- oracle_text advisory -- Recruiter of the Guard: oracle_text diverges (similarity 0.35); scryfall='When this creature enters, you may search your library for a creature card with toughness 2 or less, reveal it
- oracle_text advisory -- Ranger of Eos: oracle_text diverges (similarity 0.33); scryfall='When this creature enters, you may search your library for up to two creature cards with mana value 1 or less,
- oracle_text advisory -- Severance Priest: oracle_text diverges (similarity 0.40); scryfall="Deathtouch\nWhen this creature enters, target opponent reveals their hand. You may choose a nonland card from
- oracle_text advisory -- Birthing Pod: oracle_text diverges (similarity 0.25); scryfall="({G/P} can be paid with either {G} or 2 life.)\n{1}{G/P}, {T}, Sacrifice a creature: Search your library for a
- oracle_text advisory -- Chord of Calling: oracle_text diverges (similarity 0.25); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1}
- oracle_text advisory -- Reveillark: oracle_text diverges (similarity 0.22); scryfall="Flying\nWhen this creature leaves the battlefield, return up to two target creature cards with power 2 or less
- oracle_text advisory -- Felidar Guardian: oracle_text diverges (similarity 0.18); scryfall="When this creature enters, you may exile another target permanent you control, then return that card to the ba
- oracle_text advisory -- Voice of Resurgence: oracle_text diverges (similarity 0.32); scryfall='Whenever an opponent casts a spell during your turn and when this creature dies, create a green and white Elem
- oracle_text advisory -- Scavenging Ooze: oracle_text diverges (similarity 0.23); scryfall='{G}: Exile target card from a graveyard. If it was a creature card, put a +1/+1 counter on this creature and y
- oracle_text advisory -- Ravenous Chupacabra: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, destroy target creature an opponent controls.'
- oracle_text advisory -- Reclamation Sage: oracle_text diverges (similarity 0.16); scryfall='When this creature enters, you may destroy target artifact or enchantment.'
- oracle_text advisory -- Celes, Rune Knight: oracle_text diverges (similarity 0.25); scryfall='When Celes enters, discard any number of cards, then draw that many cards plus one.\nWhenever one or more othe
- oracle_text advisory -- Drifting Meadow: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.\n{T}: Add {W}.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Polluted Mire: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.\n{T}: Add {B}.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Smoldering Crater: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped.\n{T}: Add {R}.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Blasted Landscape: oracle_text diverges (similarity 0.30); scryfall='{T}: Add {C}.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Fetid Pools: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {U} or {B}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Irrigated Farmland: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {W} or {U}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Canyon Slough: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {B} or {R}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Sheltered Thicket: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {R} or {G}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Scattered Groves: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {G} or {W}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Glittering Massif: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {R} or {W}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Festering Thicket: oracle_text diverges (similarity 0.39); scryfall='({T}: Add {B} or {G}.)\nThis land enters tapped.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Capital City: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.\n{1}, {T}: Add one mana of any color.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Forsake the Worldly: oracle_text diverges (similarity 0.22); scryfall='Exile target artifact or enchantment.\nCycling {2} ({2}, Discard this card: Draw a card.)'
- oracle_text advisory -- Fluctuator: oracle_text diverges (similarity 0.17); scryfall='Cycling abilities you activate cost {2} less to activate.'
- oracle_text advisory -- Drannith Stinger: oracle_text diverges (similarity 0.26); scryfall='Whenever you cycle another card, this creature deals 1 damage to each opponent.\nCycling {1} ({1}, Discard thi
- oracle_text advisory -- Hollow One: oracle_text diverges (similarity 0.20); scryfall="This spell costs {2} less to cast for each card you've cycled or discarded this turn.\nCycling {2} ({2}, Disca
- oracle_text advisory -- Unearth: oracle_text diverges (similarity 0.24); scryfall='Return target creature card with mana value 3 or less from your graveyard to the battlefield.\nCycling {2} ({2
- oracle_text advisory -- Scrying Sheets: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{1}{S}, {T}: Look at the top card of your library. If that card is snow, you may reveal it and
- oracle_text advisory -- Skred: oracle_text diverges (similarity 0.23); scryfall='Skred deals damage to target creature equal to the number of snow permanents you control.'
- oracle_text advisory -- Coldsteel Heart: oracle_text diverges (similarity 0.11); scryfall='This artifact enters tapped.\nAs this artifact enters, choose a color.\n{T}: Add one mana of the chosen color.
- oracle_text advisory -- Abominable Treefolk: oracle_text diverges (similarity 0.35); scryfall="Trample\nAbominable Treefolk's power and toughness are each equal to the number of snow permanents you control
- oracle_text advisory -- Arcum's Astrolabe: oracle_text diverges (similarity 0.25); scryfall='({S} can be paid with one mana from a snow source.)\nWhen this artifact enters, draw a card.\n{1}, {T}: Add on
- oracle_text advisory -- Frost Augur: oracle_text diverges (similarity 0.39); scryfall="{S}, {T}: Look at the top card of your library. If it's a snow card, you may reveal it and put it into your ha
- oracle_text advisory -- Ice-Fang Coatl: oracle_text diverges (similarity 0.21); scryfall='Flash\nFlying\nWhen this creature enters, draw a card.\nThis creature has deathtouch as long as you control at
- oracle_text advisory -- Jorn, God of Winter: oracle_text diverges (similarity 0.10); scryfall='Whenever Jorn attacks, untap each snow permanent you control.'
- oracle_text advisory -- Kaldring, the Rimestaff: oracle_text diverges (similarity 0.17); scryfall='{T}: You may play target snow permanent card from your graveyard this turn. If you do, it enters tapped.'
- oracle_text advisory -- Marit Lage's Slumber: oracle_text diverges (similarity 0.35); scryfall="Whenever Marit Lage's Slumber or another snow permanent you control enters, scry 1.\nAt the beginning of your
- oracle_text advisory -- Rimefeather Owl: oracle_text diverges (similarity 0.26); scryfall="Flying\nRimefeather Owl's power and toughness are each equal to the number of snow permanents on the battlefie
- oracle_text advisory -- Rimescale Dragon: oracle_text diverges (similarity 0.29); scryfall="Flying\n{2}{S}: Tap target creature and put an ice counter on it. ({S} can be paid with one mana from a snow s
- oracle_text advisory -- Soul's Attendant: oracle_text diverges (similarity 0.12); scryfall='Whenever another creature enters, you may gain 1 life.'
- oracle_text advisory -- Auriok Champion: oracle_text diverges (similarity 0.11); scryfall='Protection from black and from red\nWhenever another creature enters, you may gain 1 life.'
- oracle_text advisory -- Ocelot Pride: oracle_text diverges (similarity 0.12); scryfall="First strike, lifelink\nAscend (If you control ten or more permanents, you get the city's blessing for the res
- oracle_text advisory -- Serra Ascendant: oracle_text diverges (similarity 0.21); scryfall='Lifelink (Damage dealt by this creature also causes you to gain that much life.)\nAs long as you have 30 or mo
- oracle_text advisory -- Divinity of Pride: oracle_text diverges (similarity 0.11); scryfall='Flying, lifelink\nThis creature gets +4/+4 as long as you have 25 or more life.'
- oracle_text advisory -- Vampire Nighthawk: oracle_text diverges (similarity 0.42); scryfall='Flying\nDeathtouch (Any amount of damage this deals to a creature is enough to destroy it.)\nLifelink (Damage
- oracle_text advisory -- Phyrexian Obliterator: oracle_text diverges (similarity 0.19); scryfall="Trample\nWhenever a source deals damage to this creature, that source's controller sacrifices that many perman
- oracle_text advisory -- Phyrexian Arena: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, you draw a card and lose 1 life.'
- oracle_text advisory -- Tourach, Dread Cantor: oracle_text diverges (similarity 0.27); scryfall='Kicker {B}{B} (You may pay an additional {B}{B} as you cast this spell.)\nProtection from white\nWhenever an o
- oracle_text advisory -- Thoughtseize: oracle_text diverges (similarity 0.16); scryfall='Target player reveals their hand. You choose a nonland card from it. That player discards that card. You lose
- oracle_text advisory -- Hymn to Tourach: oracle_text diverges (similarity 0.11); scryfall='Target player discards two cards at random.'
- oracle_text advisory -- Ajani's Pridemate: oracle_text diverges (similarity 0.09); scryfall='Whenever you gain life, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Voice of the Blessed: oracle_text diverges (similarity 0.26); scryfall='Whenever you gain life, put a +1/+1 counter on this creature.\nAs long as this creature has four or more +1/+1
- oracle_text advisory -- Daxos, Blessed by the Sun: oracle_text diverges (similarity 0.18); scryfall="Daxos's toughness is equal to your devotion to white. (Each {W} in the mana costs of permanents you control co
- oracle_text advisory -- Archangel of Thune: oracle_text diverges (similarity 0.24); scryfall='Flying\nLifelink (Damage dealt by this creature also causes you to gain that much life.)\nWhenever you gain li
- oracle_text advisory -- Heliod, Sun-Crowned: oracle_text diverges (similarity 0.13); scryfall="Indestructible\nAs long as your devotion to white is less than five, Heliod isn't a creature.\nWhenever you ga
- oracle_text advisory -- Ranger-Captain of Eos: oracle_text diverges (similarity 0.12); scryfall="When this creature enters, you may search your library for a creature card with mana value 1 or less, reveal i
- oracle_text advisory -- Ajani, Strength of the Pride: oracle_text diverges (similarity 0.27); scryfall='+1: You gain life equal to the number of creatures you control plus the number of planeswalkers you control.\n
- oracle_text advisory -- Apex Altisaur: oracle_text diverges (similarity 0.17); scryfall="When this creature enters, it fights up to one target creature you don't control.\nEnrage — Whenever this crea
- oracle_text advisory -- World War Hulk: oracle_text diverges (similarity 0.17); scryfall='(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)\nI — The next red or
- oracle_text advisory -- Ghalta, Stampede Tyrant: oracle_text diverges (similarity 0.17); scryfall='Trample\nWhen Ghalta enters, put any number of creature cards from your hand onto the battlefield.'
- oracle_text advisory -- Lyra Dawnbringer: oracle_text diverges (similarity 0.11); scryfall='Flying\nFirst strike (This creature deals combat damage before creatures without first strike.)\nLifelink (Dam
- oracle_text advisory -- Youthful Valkyrie: oracle_text diverges (similarity 0.08); scryfall='Flying\nWhenever another Angel you control enters, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Bishop of Wings: oracle_text diverges (similarity 0.10); scryfall='Whenever an Angel you control enters, you gain 4 life.\nWhenever an Angel you control dies, create a 1/1 white
- oracle_text advisory -- Righteous Valkyrie: oracle_text diverges (similarity 0.15); scryfall="Flying\nWhenever another Angel or Cleric you control enters, you gain life equal to that creature's toughness.
- oracle_text advisory -- Seraph Sanctuary: oracle_text diverges (similarity 0.12); scryfall='When this land enters, you gain 1 life.\nWhenever an Angel you control enters, you gain 1 life.\n{T}: Add {C}.
- oracle_text advisory -- Resplendent Angel: oracle_text diverges (similarity 0.11); scryfall='Flying\nAt the beginning of each end step, if you gained 5 or more life this turn, create a 4/4 white Angel cr
- oracle_text advisory -- Legion Angel: oracle_text diverges (similarity 0.07); scryfall='Flying\nWhen this creature enters, you may reveal a card you own named Legion Angel from outside the game and
- oracle_text advisory -- Serra the Benevolent: oracle_text diverges (similarity 0.16); scryfall='+2: Creatures you control with flying get +1/+1 until end of turn.\n−3: Create a 4/4 white Angel creature toke
- oracle_text advisory -- Giada, Font of Hope: oracle_text diverges (similarity 0.11); scryfall='Flying, vigilance\nEach other Angel you control enters with an additional +1/+1 counter on it for each Angel y
- oracle_text advisory -- Saproling Burst: oracle_text diverges (similarity 0.13); scryfall='Fading 7 (This enchantment enters with seven fade counters on it. At the beginning of your upkeep, remove a fa
- oracle_text advisory -- Shroofus Sproutsire: oracle_text diverges (similarity 0.06); scryfall='Trample\nWhenever a Saproling you control deals combat damage to a player, create that many 1/1 green Saprolin
- oracle_text advisory -- Slimefoot, the Stowaway: oracle_text diverges (similarity 0.05); scryfall='Whenever a Saproling you control dies, Slimefoot deals 1 damage to each opponent and you gain 1 life.\n{4}: Cr
- oracle_text advisory -- Vitaspore Thallid: oracle_text diverges (similarity 0.11); scryfall='At the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters from this
- oracle_text advisory -- Deathspore Thallid: oracle_text diverges (similarity 0.10); scryfall='At the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters from this
- oracle_text advisory -- Sporecrown Thallid: oracle_text diverges (similarity 0.22); scryfall="Each other creature you control that's a Fungus or Saproling gets +1/+1."
- oracle_text advisory -- Tukatongue Thallid: oracle_text diverges (similarity 0.13); scryfall='When this creature dies, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- Yavimaya Sapherd: oracle_text diverges (similarity 0.06); scryfall='When this creature enters, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- Deathbloom Thallid: oracle_text diverges (similarity 0.05); scryfall='When this creature dies, create a 1/1 green Saproling creature token.'
- oracle_text advisory -- The Mycotyrant: oracle_text diverges (similarity 0.18); scryfall='Trample\nThe Mycotyrant\'s power and toughness are each equal to the number of creatures you control that are
- oracle_text advisory -- Simic Growth Chamber: oracle_text diverges (similarity 0.21); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {G}{
- oracle_text advisory -- Psychotrope Thallid: oracle_text diverges (similarity 0.22); scryfall='At the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters from this
- oracle_text advisory -- Concordant Crossroads: oracle_text diverges (similarity 0.01); scryfall='All creatures have haste.'
- oracle_text advisory -- Brightcap Badger: oracle_text diverges (similarity 0.12); scryfall='Each Fungus and Saproling you control has "{T}: Add {G}."\nAt the beginning of your end step, create a 1/1 gre
- oracle_text advisory -- Fungus Frolic: oracle_text diverges (similarity 0.10); scryfall='Create two 1/1 green Saproling creature tokens. (Then exile this card. You may cast the creature later from ex
- oracle_text advisory -- Spore Swarm: oracle_text diverges (similarity 0.06); scryfall='Create three 1/1 green Saproling creature tokens.'
- oracle_text advisory -- Saproling Migration: oracle_text diverges (similarity 0.13); scryfall='Kicker {4} (You may pay an additional {4} as you cast this spell.)\nCreate two 1/1 green Saproling creature to
- oracle_text advisory -- Doubling Season: oracle_text diverges (similarity 0.28); scryfall='If an effect would create one or more tokens under your control, it creates twice that many of those tokens in
- oracle_text advisory -- Parallel Lives: oracle_text diverges (similarity 0.13); scryfall='If an effect would create one or more tokens under your control, it creates twice that many of those tokens in
- oracle_text advisory -- Primal Vigor: oracle_text diverges (similarity 0.15); scryfall='If one or more tokens would be created, twice that many of those tokens are created instead.\nIf one or more +
- oracle_text advisory -- Beastmaster Ascension: oracle_text diverges (similarity 0.17); scryfall='Whenever a creature you control attacks, you may put a quest counter on this enchantment.\nAs long as this enc
- oracle_text advisory -- Thallid: oracle_text diverges (similarity 0.17); scryfall='At the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters from this
- oracle_text advisory -- Thallid Shell-Dweller: oracle_text diverges (similarity 0.13); scryfall='Defender\nAt the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters
- oracle_text advisory -- Sporesower Thallid: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, put a spore counter on each Fungus you control.\nRemove three spore counters
- oracle_text advisory -- Utopia Mycon: oracle_text diverges (similarity 0.12); scryfall='At the beginning of your upkeep, put a spore counter on this creature.\nRemove three spore counters from this
- oracle_text advisory -- Mycoloth: oracle_text diverges (similarity 0.14); scryfall='Devour 2 (As this creature enters, you may sacrifice any number of creatures. It enters with twice that many +
- oracle_text advisory -- Lightstall Inquisitor: oracle_text diverges (similarity 0.17); scryfall='Vigilance\nWhen this creature enters, each opponent exiles a card from their hand and may play that card for a
- oracle_text advisory -- Lyra, Archangel of Dawn: oracle_text diverges (similarity 0.06); scryfall='Flying\nWhenever you gain life, put a +1/+1 counter on each Angel you control.'
- oracle_text advisory -- Sunrise Sovereign: oracle_text diverges (similarity 0.10); scryfall='Other Giant creatures you control get +2/+2 and have trample.'
- oracle_text advisory -- Stinkdrinker Daredevil: oracle_text diverges (similarity 0.11); scryfall='Giant spells you cast cost {2} less to cast.'
- oracle_text advisory -- Giant Harbinger: oracle_text diverges (similarity 0.14); scryfall='When this creature enters, you may search your library for a Giant card, reveal it, then shuffle and put that
- oracle_text advisory -- Risen Reef: oracle_text diverges (similarity 0.15); scryfall="Whenever this creature or another Elemental you control enters, look at the top card of your library. If it's
- oracle_text advisory -- Flamekin Harbinger: oracle_text diverges (similarity 0.15); scryfall='When this creature enters, you may search your library for an Elemental card, reveal it, then shuffle and put
- oracle_text advisory -- Foundation Breaker: oracle_text diverges (similarity 0.17); scryfall="When this creature enters, you may destroy target artifact or enchantment.\nEvoke {1}{G} (You may cast this sp
- oracle_text advisory -- Fulminator Mage: oracle_text diverges (similarity 0.07); scryfall='Sacrifice this creature: Destroy target nonbasic land.'
- oracle_text advisory -- Pyroclasm: oracle_text diverges (similarity 0.14); scryfall='Pyroclasm deals 2 damage to each creature.'
- oracle_text advisory -- Hamletback Goliath: oracle_text diverges (similarity 0.09); scryfall="Whenever another creature enters, you may put X +1/+1 counters on this creature, where X is that creature's po
- oracle_text advisory -- Borderland Behemoth: oracle_text diverges (similarity 0.06); scryfall='Trample\nThis creature gets +4/+4 for each other Giant you control.'
- oracle_text advisory -- Inferno Titan: oracle_text diverges (similarity 0.13); scryfall='{R}: This creature gets +1/+0 until end of turn.\nWhenever this creature enters or attacks, it deals 3 damage
- oracle_text advisory -- Surtland Flinger: oracle_text diverges (similarity 0.18); scryfall="Whenever this creature attacks, you may sacrifice another creature. When you do, this creature deals damage eq
- oracle_text advisory -- Tectonic Giant: oracle_text diverges (similarity 0.16); scryfall='Whenever this creature attacks or becomes the target of a spell an opponent controls, choose one —\n• This cre
- oracle_text advisory -- Metallic Mimic: oracle_text diverges (similarity 0.17); scryfall='As this creature enters, choose a creature type.\nThis creature is the chosen type in addition to its other ty
- oracle_text advisory -- Smokebraider: oracle_text diverges (similarity 0.12); scryfall='{T}: Add two mana in any combination of colors. Spend this mana only to cast Elemental spells or activate abil
- oracle_text advisory -- Incandescent Soulstoke: oracle_text diverges (similarity 0.10); scryfall='Other Elemental creatures you control get +1/+1.\n{1}{R}, {T}: You may put an Elemental creature card from you
- oracle_text advisory -- Fury: oracle_text diverges (similarity 0.13); scryfall='Double strike\nWhen this creature enters, it deals 4 damage divided as you choose among any number of target c
- oracle_text advisory -- Adaptive Automaton: oracle_text diverges (similarity 0.23); scryfall='As this creature enters, choose a creature type.\nThis creature is the chosen type in addition to its other ty
- oracle_text advisory -- Corsair Captain: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, create a Treasure token. (It\'s an artifact with "{T}, Sacrifice this token: Add on
- oracle_text advisory -- Dire Fleet Captain: oracle_text diverges (similarity 0.17); scryfall='Whenever this creature attacks, it gets +1/+1 until end of turn for each other attacking Pirate.'
- oracle_text advisory -- Goblin Tomb Raider: oracle_text diverges (similarity 0.09); scryfall='As long as you control an artifact, this creature gets +1/+0 and has haste.'
- oracle_text advisory -- Forerunner of the Coalition: oracle_text diverges (similarity 0.22); scryfall='When this creature enters, you may search your library for a Pirate card, reveal it, then shuffle and put that
- oracle_text advisory -- Staunch Crewmate: oracle_text diverges (similarity 0.33); scryfall='When this creature enters, look at the top four cards of your library. You may reveal an artifact or Pirate ca
- oracle_text advisory -- Malcolm, the Eyes: oracle_text diverges (similarity 0.26); scryfall='Flying, haste\nWhenever you cast your second spell each turn, investigate. (Create a Clue token. It\'s an arti
- oracle_text advisory -- Siren Stormtamer: oracle_text diverges (similarity 0.16); scryfall='Flying\n{U}, Sacrifice this creature: Counter target spell or ability that targets you or a creature you contr
- oracle_text advisory -- Daring Buccaneer: oracle_text diverges (similarity 0.09); scryfall='As an additional cost to cast this spell, reveal a Pirate card from your hand or pay {2}.'
- oracle_text advisory -- Kitesail Larcenist: oracle_text diverges (similarity 0.16); scryfall='Flying, ward {1}\nWhen this creature enters, for each player, choose up to one other target artifact or creatu
- oracle_text advisory -- Spirebluff Canal: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.\n{T}: Add {U} or {R}.'
- oracle_text advisory -- Blackcleave Cliffs: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.\n{T}: Add {B} or {R}.'
- oracle_text advisory -- Battlefield Forge: oracle_text diverges (similarity 0.18); scryfall='{T}: Add {C}.\n{T}: Add {R} or {W}. This land deals 1 damage to you.'
- oracle_text advisory -- Karplusan Forest: oracle_text diverges (similarity 0.43); scryfall='{T}: Add {C}.\n{T}: Add {R} or {G}. This land deals 1 damage to you.'
- oracle_text advisory -- Tarnished Citadel: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{T}: Add one mana of any color. This land deals 3 damage to you.'
- oracle_text advisory -- Grand Coliseum: oracle_text diverges (similarity 0.53); scryfall='This land enters tapped.\n{T}: Add {C}.\n{T}: Add one mana of any color. This land deals 1 damage to you.'
- oracle_text advisory -- Ancient Tomb: oracle_text diverges (similarity 0.10); scryfall='{T}: Add {C}{C}. This land deals 2 damage to you.'
- oracle_text advisory -- Manabarbs: oracle_text diverges (similarity 0.12); scryfall='Whenever a player taps a land for mana, this enchantment deals 1 damage to that player.'
- oracle_text advisory -- Tamanoa: oracle_text diverges (similarity 0.13); scryfall='Whenever a noncreature source you control deals damage, you gain that much life.'
- oracle_text advisory -- Rhox Faithmender: oracle_text diverges (similarity 0.37); scryfall='Lifelink (Damage dealt by this creature also causes you to gain that much life.)\nIf you would gain life, you
- oracle_text advisory -- Vito, Thorn of the Dusk Rose: oracle_text diverges (similarity 0.16); scryfall='Whenever you gain life, target opponent loses that much life.\n{3}{B}{B}: Creatures you control gain lifelink
- oracle_text advisory -- Sanguine Bond: oracle_text diverges (similarity 0.20); scryfall='Whenever you gain life, target opponent loses that much life.'
- oracle_text advisory -- Exquisite Blood: oracle_text diverges (similarity 0.06); scryfall='Whenever an opponent loses life, you gain that much life.'
- oracle_text advisory -- Geralf's Messenger: oracle_text diverges (similarity 0.31); scryfall="This creature enters tapped.\nWhen this creature enters, target opponent loses 2 life.\nUndying (When this cre
- oracle_text advisory -- Dina, Soul Steeper: oracle_text diverges (similarity 0.21); scryfall="Whenever you gain life, each opponent loses 1 life.\n{1}, Sacrifice another creature: Dina gets +X/+0 until en
- oracle_text advisory -- Bilbo, Birthday Celebrant: oracle_text diverges (similarity 0.24); scryfall='If you would gain life, you gain that much life plus 1 instead.\n{2}{W}{B}{G}, {T}, Exile Bilbo: Search your l
- oracle_text advisory -- Purity: oracle_text diverges (similarity 0.24); scryfall="Flying\nIf noncombat damage would be dealt to you, prevent that damage. You gain life equal to the damage prev
- oracle_text advisory -- Spellshock: oracle_text diverges (similarity 0.09); scryfall='Whenever a player casts a spell, this enchantment deals 2 damage to that player.'
- oracle_text advisory -- Pyrohemia: oracle_text diverges (similarity 0.11); scryfall='At the beginning of the end step, if no creatures are on the battlefield, sacrifice this enchantment.\n{R}: Th
- oracle_text advisory -- Rolling Earthquake: oracle_text diverges (similarity 0.08); scryfall='Rolling Earthquake deals X damage to each creature without horsemanship and each player.'
- oracle_text advisory -- Beseech the Queen: oracle_text diverges (similarity 0.20); scryfall="({2/B} can be paid with any two mana or with {B}. This card's mana value is 6.)\nSearch your library for a car
- oracle_text advisory -- Green Sun's Zenith: oracle_text diverges (similarity 0.17); scryfall="Search your library for a green creature card with mana value X or less, put it onto the battlefield, then shu
- oracle_text advisory -- Dimir House Guard: oracle_text diverges (similarity 0.25); scryfall="Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)\nSacrifice a creatu
- oracle_text advisory -- Shriekmaw: oracle_text diverges (similarity 0.26); scryfall="Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)\nWhen this creature
- oracle_text advisory -- Timeless Witness: oracle_text diverges (similarity 0.29); scryfall="When this creature enters, return target card from your graveyard to your hand.\nEternalize {5}{G}{G} ({5}{G}{
- oracle_text advisory -- Acidic Slime: oracle_text diverges (similarity 0.25); scryfall='Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)\nWhen this creature enters
- oracle_text advisory -- Ageless Entity: oracle_text diverges (similarity 0.03); scryfall='Whenever you gain life, put that many +1/+1 counters on this creature.'
- oracle_text advisory -- Selesnya Sanctuary: oracle_text diverges (similarity 0.06); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {G}{
- oracle_text advisory -- Blossoming Sands: oracle_text diverges (similarity 0.06); scryfall='This land enters tapped.\nWhen this land enters, you gain 1 life.\n{T}: Add {G} or {W}.'
- oracle_text advisory -- Verdant Sun's Avatar: oracle_text diverges (similarity 0.05); scryfall="Whenever this creature or another creature you control enters, you gain life equal to that creature's toughnes
- oracle_text advisory -- Feed the Clan: oracle_text diverges (similarity 0.04); scryfall='You gain 5 life.\nFerocious — You gain 10 life instead if you control a creature with power 4 or greater.'
- oracle_text advisory -- Nourish: oracle_text diverges (similarity 0.03); scryfall='You gain 6 life.'
- oracle_text advisory -- Eternal Witness: oracle_text diverges (similarity 0.13); scryfall='When this creature enters, you may return target card from your graveyard to your hand.'
- oracle_text advisory -- Elvish Harbinger: oracle_text diverges (similarity 0.20); scryfall='When this creature enters, you may search your library for an Elf card, reveal it, then shuffle and put that c
- oracle_text advisory -- Ezuri, Renegade Leader: oracle_text diverges (similarity 0.16); scryfall='{G}: Regenerate another target Elf.\n{2}{G}{G}{G}: Elf creatures you control get +3/+3 and gain trample until
- oracle_text advisory -- Scholar of Athreos: oracle_text diverges (similarity 0.13); scryfall='{2}{B}: Each opponent loses 1 life. You gain life equal to the life lost this way.'
- oracle_text advisory -- Brindle Boar: oracle_text diverges (similarity 0.05); scryfall='Sacrifice this creature: You gain 4 life.'
- oracle_text advisory -- Weather the Storm: oracle_text diverges (similarity 0.14); scryfall='You gain 3 life.\nStorm (When you cast this spell, copy it for each spell cast before it this turn.)'
- oracle_text advisory -- Utopia Sprawl: oracle_text diverges (similarity 0.21); scryfall='Enchant Forest\nAs this Aura enters, choose a color.\nWhenever enchanted Forest is tapped for mana, its contro
- oracle_text advisory -- Crab Umbra: oracle_text diverges (similarity 0.16); scryfall='Enchant creature\n{2}{U}: Untap enchanted creature.\nUmbra armor (If enchanted creature would be destroyed, in
- oracle_text advisory -- Staff of Domination: oracle_text diverges (similarity 0.09); scryfall='{1}: Untap this artifact.\n{2}, {T}: You gain 1 life.\n{3}, {T}: Untap target creature.\n{4}, {T}: Tap target
- oracle_text advisory -- Galvanic Alchemist: oracle_text diverges (similarity 0.18); scryfall='Soulbond (You may pair this creature with another unpaired creature when either enters. They remain paired for
- oracle_text advisory -- Seedcradle Witch: oracle_text diverges (similarity 0.08); scryfall='{2}{G}{W}: Target creature gets +3/+3 until end of turn. Untap that creature.'
- oracle_text advisory -- Trufflesnout: oracle_text diverges (similarity 0.15); scryfall='When this creature enters, choose one —\n• Put a +1/+1 counter on this creature.\n• You gain 4 life.'
- oracle_text advisory -- Heroes' Reunion: oracle_text diverges (similarity 0.01); scryfall='Target player gains 7 life.'
- oracle_text advisory -- Rest for the Weary: oracle_text diverges (similarity 0.05); scryfall='Target player gains 4 life.\nLandfall — If you had a land enter the battlefield under your control this turn,
- oracle_text advisory -- Accomplished Alchemist: oracle_text diverges (similarity 0.03); scryfall='{T}: Add one mana of any color.\n{T}: Add X mana of any one color, where X is the amount of life you gained th
- oracle_text advisory -- Blighted Steppe: oracle_text diverges (similarity 0.04); scryfall='{T}: Add {C}.\n{3}{W}, {T}, Sacrifice this land: You gain 2 life for each creature you control.'
- oracle_text advisory -- Wellwisher: oracle_text diverges (similarity 0.02); scryfall='{T}: You gain 1 life for each Elf on the battlefield.'
- oracle_text advisory -- Nykthos Paragon: oracle_text diverges (similarity 0.03); scryfall='Whenever you gain life, you may put that many +1/+1 counters on each creature you control. Do this only once e
- oracle_text advisory -- Blossoming Bogbeast: oracle_text diverges (similarity 0.05); scryfall='Whenever this creature attacks, you gain 2 life. Then creatures you control gain trample and get +X/+X until e
- oracle_text advisory -- Genesis Wave: oracle_text diverges (similarity 0.06); scryfall="Reveal the top X cards of your library. You may put any number of permanent cards with mana value X or less fr
- oracle_text advisory -- Champion of the Parish: oracle_text diverges (similarity 0.11); scryfall='Whenever another Human you control enters, put a +1/+1 counter on this creature.'
- oracle_text advisory -- Field Marshal: oracle_text diverges (similarity 0.12); scryfall='Other Soldier creatures get +1/+1 and have first strike. (They deal combat damage before creatures without fir
- oracle_text advisory -- Thalia, Guardian of Thraben: oracle_text diverges (similarity 0.06); scryfall='First strike\nNoncreature spells cost {1} more to cast.'
- oracle_text advisory -- Thalia's Lieutenant: oracle_text diverges (similarity 0.12); scryfall='When this creature enters, put a +1/+1 counter on each other Human you control.\nWhenever another Human you co
- oracle_text advisory -- Rick, Steadfast Leader: oracle_text diverges (similarity 0.16); scryfall="As Greymond, Avacyn's Stalwart enters, choose two abilities from among first strike, vigilance, and lifelink.\
- oracle_text advisory -- Esper Sentinel: oracle_text diverges (similarity 0.14); scryfall="Whenever an opponent casts their first noncreature spell each turn, draw a card unless that player pays {X}, w
- oracle_text advisory -- Coppercoat Vanguard: oracle_text diverges (similarity 0.17); scryfall='Each other Human you control gets +1/+0 and has ward {1}. (Whenever it becomes the target of a spell or abilit
- oracle_text advisory -- Recruitment Officer: oracle_text diverges (similarity 0.17); scryfall='{3}{W}: Look at the top four cards of your library. You may reveal a creature card with mana value 3 or less f
- oracle_text advisory -- Jirina, Dauntless General: oracle_text diverges (similarity 0.09); scryfall="When Jirina enters, exile target player's graveyard.\nSacrifice Jirina: Humans you control gain hexproof and i
- oracle_text advisory -- Harbin, Vanguard Aviator: oracle_text diverges (similarity 0.08); scryfall='Flying\nWhenever you attack with five or more Soldiers, creatures you control get +1/+1 and gain flying until
- oracle_text advisory -- General Kudro of Drannith: oracle_text diverges (similarity 0.19); scryfall="Other Humans you control get +1/+1.\nWhenever General Kudro or another Human you control enters, exile target
- oracle_text advisory -- Cathar Commando: oracle_text diverges (similarity 0.06); scryfall='Flash\n{1}, Sacrifice this creature: Destroy target artifact or enchantment.'
- oracle_text advisory -- Brutal Cathar: oracle_text diverges (similarity 0.10); scryfall='Whenever this creature enters or transforms into Brutal Cathar, exile target creature an opponent controls unt
- oracle_text advisory -- Moonrage Brute: oracle_text diverges (similarity 0.22); scryfall='First strike\nWard—Pay 3 life.\nNightbound (If a player casts at least two spells during their own turn, it be
- oracle_text advisory -- King Darien XLVIII: oracle_text diverges (similarity 0.17); scryfall='Other creatures you control get +1/+1.\n{3}{G}{W}: Put a +1/+1 counter on King Darien and create a 1/1 white S
- oracle_text advisory -- Fortified Beachhead: oracle_text diverges (similarity 0.26); scryfall='As this land enters, you may reveal a Soldier card from your hand. This land enters tapped unless you revealed
- oracle_text advisory -- Silent Clearing: oracle_text diverges (similarity 0.10); scryfall='{T}, Pay 1 life: Add {W} or {B}.\n{1}, {T}, Sacrifice this land: Draw a card.'
- oracle_text advisory -- Waterlogged Grove: oracle_text diverges (similarity 0.11); scryfall='{T}, Pay 1 life: Add {G} or {U}.\n{1}, {T}, Sacrifice this land: Draw a card.'
- oracle_text advisory -- Adelbert Steiner: oracle_text diverges (similarity 0.02); scryfall='Lifelink\nAdelbert Steiner gets +1/+1 for each Equipment you control.'
- oracle_text advisory -- Adaptive Omnitool: oracle_text diverges (similarity 0.07); scryfall='Equipped creature gets +1/+1 for each artifact you control.\nWhenever equipped creature attacks, look at the t
- oracle_text advisory -- Kíli the Resourceful: oracle_text diverges (similarity 0.07); scryfall='Storied (If you control three or more artifacts, legendaries, and/or Sagas, you have an enduring story for the
- oracle_text advisory -- Almost Perfect: oracle_text diverges (similarity 0.20); scryfall='Enchant creature\nEnchanted creature has base power and toughness 9/10 and has indestructible.'
- oracle_text advisory -- Arcanum Wings: oracle_text diverges (similarity 0.15); scryfall='Enchant creature\nEnchanted creature has flying.\nAura swap {2}{U} ({2}{U}: Exchange this Aura with an Aura ca
- oracle_text advisory -- Boseiju, Who Endures: oracle_text diverges (similarity 0.38); scryfall='{T}: Add {G}.\nChannel — {1}{G}, Discard this card: Destroy target artifact, enchantment, or nonbasic land an
- oracle_text advisory -- Botanical Sanctum: oracle_text diverges (similarity 0.29); scryfall='This land enters tapped unless you control two or fewer other lands.\n{T}: Add {G} or {U}.'
- oracle_text advisory -- Bruna, Light of Alabaster: oracle_text diverges (similarity 0.24); scryfall='Flying, vigilance\nWhenever Bruna attacks or blocks, you may attach to it any number of Auras on the battlefie
- oracle_text advisory -- Colossification: oracle_text diverges (similarity 0.14); scryfall='Enchant creature\nWhen this Aura enters, tap enchanted creature.\nEnchanted creature gets +20/+20.'
- oracle_text advisory -- Eldrazi Conscription: oracle_text diverges (similarity 0.39); scryfall='Enchant creature\nEnchanted creature gets +10/+10 and has trample and annihilator 2. (Whenever it attacks, def
- oracle_text advisory -- Glittering Wish: oracle_text diverges (similarity 0.06); scryfall='You may reveal a multicolored card you own from outside the game and put it into your hand. Exile Glittering W
- oracle_text advisory -- Indrik Umbra: oracle_text diverges (similarity 0.38); scryfall='Enchant creature\nEnchanted creature gets +4/+4 and has first strike, and all creatures able to block it do so
- oracle_text advisory -- Mother of Runes: oracle_text diverges (similarity 0.13); scryfall='{T}: Target creature you control gains protection from the color of your choice until end of turn.'
- oracle_text advisory -- Mythic Proportions: oracle_text diverges (similarity 0.40); scryfall='Enchant creature\nEnchanted creature gets +8/+8 and has trample.'
- oracle_text advisory -- Open the Armory: oracle_text diverges (similarity 0.21); scryfall='Search your library for an Aura or Equipment card, reveal it, put it into your hand, then shuffle.'
- oracle_text advisory -- Prodigious Growth: oracle_text diverges (similarity 0.26); scryfall='Enchant creature\nEnchanted creature gets +7/+7 and has trample.'
- oracle_text advisory -- Seaside Citadel: oracle_text diverges (similarity 0.15); scryfall='This land enters tapped.\n{T}: Add {G}, {W}, or {U}.'
- oracle_text advisory -- Savage Lands: oracle_text diverges (similarity 0.20); scryfall='This land enters tapped.\n{T}: Add {B}, {R}, or {G}.'
- oracle_text advisory -- Skycloud Expanse: oracle_text diverges (similarity 0.06); scryfall='{1}, {T}: Add {W}{U}.'
- oracle_text advisory -- Somberwald Sage: oracle_text diverges (similarity 0.12); scryfall='{T}: Add three mana of any one color. Spend this mana only to cast creature spells.'
- oracle_text advisory -- Unflinching Courage: oracle_text diverges (similarity 0.43); scryfall='Enchant creature\nEnchanted creature gets +2/+2 and has trample and lifelink. (Damage dealt by the creature al
- oracle_text advisory -- Linvala, Shield of Sea Gate: oracle_text diverges (similarity 0.31); scryfall="Flying\nAt the beginning of combat on your turn, if you have a full party, choose target nonland permanent an
- oracle_text advisory -- Troyan, Gutsy Explorer: oracle_text diverges (similarity 0.15); scryfall='{T}: Add {G}{U}. Spend this mana only to cast spells with mana value 5 or greater or spells with {X} in their
- oracle_text advisory -- Detention Sphere: oracle_text diverges (similarity 0.25); scryfall="When this enchantment enters, you may exile target nonland permanent not named Detention Sphere and all other
- oracle_text advisory -- Steel of the Godhead: oracle_text diverges (similarity 0.31); scryfall="Enchant creature\nAs long as enchanted creature is white, it gets +1/+1 and has lifelink. (Damage dealt by the
- oracle_text advisory -- Auroral Procession: oracle_text diverges (similarity 0.07); scryfall='Return target card from your graveyard to your hand.'
- oracle_text advisory -- Reborn Hope: oracle_text diverges (similarity 0.10); scryfall='Return target multicolored card from your graveyard to your hand.'
- oracle_text advisory -- Rampaging Baloths: oracle_text diverges (similarity 0.14); scryfall='Trample\nLandfall — Whenever a land you control enters, create a 4/4 green Beast creature token.'
- oracle_text advisory -- Mossborn Hydra: oracle_text diverges (similarity 0.13); scryfall="Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)\nThis crea
- oracle_text advisory -- Scythecat Cub: oracle_text diverges (similarity 0.16); scryfall='Trample\nLandfall — Whenever a land you control enters, put a +1/+1 counter on target creature you control. If
- oracle_text advisory -- Scute Swarm: oracle_text diverges (similarity 0.15); scryfall="Landfall — Whenever a land you control enters, create a 1/1 green Insect creature token. If you control six or
- oracle_text advisory -- Moraug, Fury of Akoum: oracle_text diverges (similarity 0.17); scryfall="Each creature you control gets +1/+0 for each time it has attacked this turn.\nLandfall — Whenever a land you
- oracle_text advisory -- Avenger of Zendikar: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, create a 0/1 green Plant creature token for each land you control.\nLandfall — When
- oracle_text advisory -- Omnath, Locus of Rage: oracle_text diverges (similarity 0.20); scryfall='Landfall — Whenever a land you control enters, create a 5/5 red and green Elemental creature token.\nWhenever
- oracle_text advisory -- Phylath, World Sculptor: oracle_text diverges (similarity 0.19); scryfall='When Phylath enters, create a 0/1 green Plant creature token for each basic land you control.\nLandfall — When
- oracle_text advisory -- Courser of Kruphix: oracle_text diverges (similarity 0.17); scryfall='Play with the top card of your library revealed.\nYou may play lands from the top of your library.\nLandfall —
- oracle_text advisory -- Khalni Heart Expedition: oracle_text diverges (similarity 0.19); scryfall='Landfall — Whenever a land you control enters, you may put a quest counter on this enchantment.\nRemove three
- oracle_text advisory -- Akoum Hellhound: oracle_text diverges (similarity 0.15); scryfall='Landfall — Whenever a land you control enters, this creature gets +2/+2 until end of turn.'
- oracle_text advisory -- Brushfire Elemental: oracle_text diverges (similarity 0.26); scryfall="Haste\nThis creature can't be blocked by creatures with power 2 or less.\nLandfall — Whenever a land you contr
- oracle_text advisory -- Rampant Growth: oracle_text diverges (similarity 0.16); scryfall='Search your library for a basic land card, put that card onto the battlefield tapped, then shuffle.'
- oracle_text advisory -- Search for Tomorrow: oracle_text diverges (similarity 0.26); scryfall='Search your library for a basic land card, put it onto the battlefield, then shuffle.\nSuspend 2—{G} (Rather t
- oracle_text advisory -- Cultivate: oracle_text diverges (similarity 0.24); scryfall='Search your library for up to two basic land cards, reveal those cards, put one onto the battlefield tapped an
- oracle_text advisory -- Kodama's Reach: oracle_text diverges (similarity 0.69); scryfall='Search your library for up to two basic land cards, reveal those cards, put one onto the battlefield tapped an
- oracle_text advisory -- Evolving Wilds: oracle_text diverges (similarity 0.11); scryfall='{T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield tapped, then
- oracle_text advisory -- Terramorphic Expanse: oracle_text diverges (similarity 0.11); scryfall='{T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield tapped, then
- oracle_text advisory -- Myriad Landscape: oracle_text diverges (similarity 0.25); scryfall='This land enters tapped.\n{T}: Add {C}.\n{2}, {T}, Sacrifice this land: Search your library for up to two basi
- oracle_text advisory -- Primeval Titan: oracle_text diverges (similarity 0.16); scryfall='Trample\nWhenever this creature enters or attacks, you may search your library for up to two land cards, put t
- oracle_text advisory -- Radiant Fountain: oracle_text diverges (similarity 0.12); scryfall='When this land enters, you gain 2 life.\n{T}: Add {C}.'
- oracle_text advisory -- Haunted Fengraf: oracle_text diverges (similarity 0.12); scryfall='{T}: Add {C}.\n{3}, {T}, Sacrifice this land: Return a creature card at random from your graveyard to your han
- oracle_text advisory -- Temple of Abandon: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Deceit: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Enlightenment: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Malady: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Malice: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Mystery: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Plenty: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Temple of Triumph: oracle_text diverges (similarity 0.52); scryfall='This land enters tapped.\nWhen this land enters, scry 1. (Look at the top card of your library. You may put th
- oracle_text advisory -- Zhalfirin Void: oracle_text diverges (similarity 0.74); scryfall='When this land enters, scry 1. (Look at the top card of your library. You may put that card on the bottom.)\n{
- oracle_text advisory -- Crystal Grotto: oracle_text diverges (similarity 0.39); scryfall='When this land enters, scry 1.\n{T}: Add {C}.\n{1}, {T}: Add one mana of any color.'
- oracle_text advisory -- Rumble Arena: oracle_text diverges (similarity 0.44); scryfall='Vigilance\nWhen this land enters, scry 1. (Look at the top card of your library. You may put it on the bottom.
- oracle_text advisory -- The Grey Havens: oracle_text diverges (similarity 0.24); scryfall='When The Grey Havens enters, scry 1.\n{T}: Add {C}.\n{T}: Add one mana of any color among legendary creature c
- oracle_text advisory -- Galadriel of Lothlórien: oracle_text diverges (similarity 0.25); scryfall='Whenever the Ring tempts you, if you chose a creature other than Galadriel as your Ring-bearer, scry 3.\nWhene
- oracle_text advisory -- Clifftop Retreat: oracle_text diverges (similarity 0.37); scryfall='This land enters tapped unless you control a Mountain or a Plains.\n{T}: Add {R} or {W}.'
- oracle_text advisory -- Furycalm Snarl: oracle_text diverges (similarity 0.31); scryfall="As this land enters, you may reveal a Mountain or Plains card from your hand. If you don't, this land enters t
- oracle_text advisory -- Steelshaper's Gift: oracle_text diverges (similarity 0.18); scryfall='Search your library for an Equipment card, reveal that card, put it into your hand, then shuffle.'
- oracle_text advisory -- Swiftblade Vindicator: oracle_text diverges (similarity 0.27); scryfall="Double strike (This creature deals both first-strike and regular combat damage.)\nVigilance (Attacking doesn't
- oracle_text advisory -- Lizard Blades: oracle_text diverges (similarity 0.11); scryfall="Double strike\nEquipped creature has double strike.\nReconfigure {2} ({2}: Attach to target creature you contr
- oracle_text advisory -- Magnetic Theft: oracle_text diverges (similarity 0.04); scryfall="Attach target Equipment to target creature. (Control of the Equipment doesn't change.)"
- oracle_text advisory -- Forge Anew: oracle_text diverges (similarity 0.09); scryfall='When this enchantment enters, return target Equipment card from your graveyard to the battlefield.\nDuring you
- oracle_text advisory -- Raubahn, Bull of Ala Mhigo: oracle_text diverges (similarity 0.07); scryfall="Ward—Pay life equal to Raubahn's power.\nWhenever Raubahn attacks, attach up to one target Equipment you contr
- oracle_text advisory -- Speaker of the Heavens: oracle_text diverges (similarity 0.13); scryfall="Vigilance, lifelink (Attacking doesn't cause this creature to tap. Damage dealt by this creature also causes y
- oracle_text advisory -- Path to Exile: oracle_text diverges (similarity 0.12); scryfall='Exile target creature. Its controller may search their library for a basic land card, put that card onto the b
- oracle_text advisory -- Sulfur Falls: oracle_text diverges (similarity 0.27); scryfall='This land enters tapped unless you control an Island or a Mountain.\n{T}: Add {U} or {R}.'
- oracle_text advisory -- Gitaxian Probe: oracle_text diverges (similarity 0.15); scryfall="({U/P} can be paid with either {U} or 2 life.)\nLook at target player's hand.\nDraw a card."
- oracle_text advisory -- Generator Servant: oracle_text diverges (similarity 0.15); scryfall='{T}, Sacrifice this creature: Add {C}{C}. If any of that mana is spent on a creature spell, it gains haste unt
- oracle_text advisory -- Brainstorm: oracle_text diverges (similarity 0.05); scryfall='Draw three cards, then put two cards from your hand on top of your library in any order.'
- oracle_text advisory -- Legion Lieutenant: oracle_text diverges (similarity 0.11); scryfall='Other Vampires you control get +1/+1.'
- oracle_text advisory -- Vampire of the Dire Moon: oracle_text diverges (similarity 0.37); scryfall='Deathtouch (Any amount of damage this deals to a creature is enough to destroy it.)\nLifelink (Damage dealt by
- oracle_text advisory -- Falkenrath Pit Fighter: oracle_text diverges (similarity 0.11); scryfall='{1}{R}, Discard a card, Sacrifice a Vampire: Draw two cards. Activate only if an opponent lost life this turn.
- oracle_text advisory -- Stromkirk Condemned: oracle_text diverges (similarity 0.15); scryfall='Discard a card: Vampires you control get +1/+1 until end of turn. Activate only once each turn.'
- oracle_text advisory -- Voldaren Estate: oracle_text diverges (similarity 0.35); scryfall='{T}: Add {C}.\n{T}, Pay 1 life: Add one mana of any color. Spend this mana only to cast a Vampire spell.\n{5},
- oracle_text advisory -- Bloodghast: oracle_text diverges (similarity 0.19); scryfall="This creature can't block.\nThis creature has haste as long as an opponent has 10 or less life.\nLandfall — Wh
- oracle_text advisory -- Stromkirk Captain: oracle_text diverges (similarity 0.11); scryfall='First strike\nOther Vampire creatures you control get +1/+1 and have first strike.'
- oracle_text advisory -- Drana, Liberator of Malakir: oracle_text diverges (similarity 0.14); scryfall='Flying, first strike\nWhenever Drana deals combat damage to a player, put a +1/+1 counter on each attacking cr
- oracle_text advisory -- Mavren Fein, Dusk Apostle: oracle_text diverges (similarity 0.14); scryfall='Whenever one or more nontoken Vampires you control attack, create a 1/1 white Vampire creature token with life
- oracle_text advisory -- Vampire Socialite: oracle_text diverges (similarity 0.26); scryfall="Menace (This creature can't be blocked except by two or more creatures.)\nWhen this creature enters, if an opp
- oracle_text advisory -- Falkenrath Gorger: oracle_text diverges (similarity 0.27); scryfall="Each Vampire creature card you own that isn't on the battlefield has madness. The madness cost is equal to its
- oracle_text advisory -- Markov Baron: oracle_text diverges (similarity 0.26); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1}
- oracle_text advisory -- Asylum Visitor: oracle_text diverges (similarity 0.33); scryfall="At the beginning of each player's upkeep, if that player has no cards in hand, you draw a card and you lose 1
- oracle_text advisory -- Captivating Vampire: oracle_text diverges (similarity 0.12); scryfall='Other Vampire creatures you control get +1/+1.\nTap five untapped Vampires you control: Gain control of target
- oracle_text advisory -- Bloodline Keeper: oracle_text diverges (similarity 0.12); scryfall='Flying\n{T}: Create a 2/2 black Vampire creature token with flying.\n{B}: Transform this creature. Activate on
- oracle_text advisory -- Lord of Lineage: oracle_text diverges (similarity 0.17); scryfall='Flying\nOther Vampire creatures you control get +2/+2.\n{T}: Create a 2/2 black Vampire creature token with fl
- oracle_text advisory -- Kessig Wolf Run: oracle_text diverges (similarity 0.07); scryfall='{T}: Add {C}.\n{X}{R}{G}, {T}: Target creature gets +X/+0 and gains trample until end of turn.'
- oracle_text advisory -- Harrow: oracle_text diverges (similarity 0.19); scryfall='As an additional cost to cast this spell, sacrifice a land.\nSearch your library for up to two basic land card
- oracle_text advisory -- Explosive Vegetation: oracle_text diverges (similarity 0.29); scryfall='Search your library for up to two basic land cards, put them onto the battlefield tapped, then shuffle.'
- oracle_text advisory -- Nature's Lore: oracle_text diverges (similarity 0.19); scryfall='Search your library for a Forest card, put that card onto the battlefield, then shuffle.'
- oracle_text advisory -- Three Visits: oracle_text diverges (similarity 0.18); scryfall='Search your library for a Forest card, put it onto the battlefield, then shuffle.'
- oracle_text advisory -- Vernal Bloom: oracle_text diverges (similarity 0.14); scryfall='Whenever a Forest is tapped for mana, its controller adds an additional {G}.'
- oracle_text advisory -- Gauntlet of Power: oracle_text diverges (similarity 0.19); scryfall='As this artifact enters, choose a color.\nCreatures of the chosen color get +1/+1.\nWhenever a basic land is t
- oracle_text advisory -- Nissa, Who Shakes the World: oracle_text diverges (similarity 0.25); scryfall='Whenever you tap a Forest for mana, add an additional {G}.\n+1: Put three +1/+1 counters on up to one target n
- oracle_text advisory -- Kalonian Hydra: oracle_text diverges (similarity 0.15); scryfall='Trample\nThis creature enters with four +1/+1 counters on it.\nWhenever this creature attacks, double the numb
- oracle_text advisory -- Garruk, Primal Hunter: oracle_text diverges (similarity 0.20); scryfall='+1: Create a 3/3 green Beast creature token.\n−3: Draw cards equal to the greatest power among creatures you c
- oracle_text advisory -- Garruk, Caller of Beasts: oracle_text diverges (similarity 0.16); scryfall='+1: Reveal the top five cards of your library. Put all creature cards revealed this way into your hand and the
- oracle_text advisory -- Liliana of the Dark Realms: oracle_text diverges (similarity 0.20); scryfall='+1: Search your library for a Swamp card, reveal it, put it into your hand, then shuffle.\n−3: Target creature
- oracle_text advisory -- Primordial Hydra: oracle_text diverges (similarity 0.24); scryfall='This creature enters with X +1/+1 counters on it.\nAt the beginning of your upkeep, double the number of +1/+1
- oracle_text advisory -- Voracious Hydra: oracle_text diverges (similarity 0.21); scryfall="Trample\nThis creature enters with X +1/+1 counters on it.\nWhen this creature enters, choose one —\n• Double
- oracle_text advisory -- Neverwinter Hydra: oracle_text diverges (similarity 0.29); scryfall='As this creature enters, roll X d6. It enters with a number of +1/+1 counters on it equal to the total of thos
- oracle_text advisory -- Steelbane Hydra: oracle_text diverges (similarity 0.16); scryfall='This creature enters with X +1/+1 counters on it.\n{2}{G}, Remove a +1/+1 counter from this creature: Destroy
- oracle_text advisory -- Gargos, Vicious Watcher: oracle_text diverges (similarity 0.23); scryfall="Vigilance\nHydra spells you cast cost {4} less to cast.\nWhenever a creature you control becomes the target of
- oracle_text advisory -- Skyshroud Claim: oracle_text diverges (similarity 0.26); scryfall='Search your library for up to two Forest cards, put them onto the battlefield, then shuffle.'
- oracle_text advisory -- Martyr of Sands: oracle_text diverges (similarity 0.06); scryfall='{1}, Reveal X white cards from your hand, Sacrifice this creature: You gain three times X life.'
- oracle_text advisory -- Walking Ballista: oracle_text diverges (similarity 0.06); scryfall='This creature enters with X +1/+1 counters on it.\n{4}: Put a +1/+1 counter on this creature.\nRemove a +1/+1
- oracle_text advisory -- Abiding Grace: oracle_text diverges (similarity 0.11); scryfall='At the beginning of your end step, choose one —\n• You gain 1 life.\n• Return target creature card with mana v
- oracle_text advisory -- Emeria, the Sky Ruin: oracle_text diverges (similarity 0.19); scryfall='This land enters tapped.\nAt the beginning of your upkeep, if you control seven or more Plains, you may return
- oracle_text advisory -- Brainsurge: oracle_text diverges (similarity 0.09); scryfall='Draw four cards, then put two cards from your hand on top of your library in any order.'
- oracle_text advisory -- Street Wraith: oracle_text diverges (similarity 0.26); scryfall="Swampwalk (This creature can't be blocked as long as defending player controls a Swamp.)\nCycling—Pay 2 life.
- oracle_text advisory -- Unpredictable Cyclone: oracle_text diverges (similarity 0.31); scryfall="If a cycling ability of another nonland card would cause you to draw a card, instead exile cards from the top
- oracle_text advisory -- Curator of Mysteries: oracle_text diverges (similarity 0.16); scryfall='Flying\nWhenever you cycle or discard another card, scry 1.\nCycling {U} ({U}, Discard this card: Draw a card.
- oracle_text advisory -- Emrakul, the Aeons Torn: oracle_text diverges (similarity 0.14); scryfall="This spell can't be countered.\nWhen you cast this spell, take an extra turn after this one.\nFlying, protecti
- oracle_text advisory -- Eye of Ugin: oracle_text diverges (similarity 0.17); scryfall='Colorless Eldrazi spells you cast cost {2} less to cast.\n{7}, {T}: Search your library for a colorless creatu
- oracle_text advisory -- Kozilek, Butcher of Truth: oracle_text diverges (similarity 0.32); scryfall='When you cast this spell, draw four cards.\nAnnihilator 4 (Whenever this creature attacks, defending player sa
- oracle_text advisory -- Ulamog, the Ceaseless Hunger: oracle_text diverges (similarity 0.15); scryfall='When you cast this spell, exile two target permanents.\nIndestructible\nWhenever Ulamog attacks, defending pla
- oracle_text advisory -- Ulamog, the Infinite Gyre: oracle_text diverges (similarity 0.31); scryfall='When you cast this spell, destroy target permanent.\nIndestructible\nAnnihilator 4 (Whenever this creature att
- oracle_text advisory -- Long-Term Plans: oracle_text diverges (similarity 0.09); scryfall='Search your library for a card, then shuffle and put that card third from the top.'
- oracle_text advisory -- Toxic Deluge: oracle_text diverges (similarity 0.06); scryfall='As an additional cost to cast this spell, pay X life.\nAll creatures get -X/-X until end of turn.'
- oracle_text advisory -- Lord of Atlantis: oracle_text diverges (similarity 0.47); scryfall="Other Merfolk get +1/+1 and have islandwalk. (They can't be blocked as long as defending player controls an Is
- oracle_text advisory -- Master of the Pearl Trident: oracle_text diverges (similarity 0.63); scryfall="Other Merfolk creatures you control get +1/+1 and have islandwalk. (They can't be blocked as long as defending
- oracle_text advisory -- Vodalian Hexcatcher: oracle_text diverges (similarity 0.39); scryfall='Flash\nOther Merfolk you control get +1/+1.\nSacrifice a Merfolk: Counter target noncreature spell unless its
- oracle_text advisory -- Phantasmal Image: oracle_text diverges (similarity 0.58); scryfall='You may have this creature enter as a copy of any creature on the battlefield, except it\'s an Illusion in add
- oracle_text advisory -- Cosi's Trickster: oracle_text diverges (similarity 0.38); scryfall='Whenever an opponent shuffles their library, you may put a +1/+1 counter on this creature.'
- oracle_text advisory -- Sink into Stupor: oracle_text diverges (similarity 0.58); scryfall="Return target spell or nonland permanent an opponent controls to its owner's hand."
- oracle_text advisory -- Dark Ritual: oracle_text diverges (similarity 0.04); scryfall='Add {B}{B}{B}.'
- oracle_text advisory -- Demonic Tutor: oracle_text diverges (similarity 0.21); scryfall='Search your library for a card, put that card into your hand, then shuffle.'
- oracle_text advisory -- Diabolic Intent: oracle_text diverges (similarity 0.25); scryfall='As an additional cost to cast this spell, sacrifice a creature.\nSearch your library for a card, put that card
- oracle_text advisory -- Culling the Weak: oracle_text diverges (similarity 0.13); scryfall='As an additional cost to cast this spell, sacrifice a creature.\nAdd {B}{B}{B}{B}.'
- oracle_text advisory -- Lake of the Dead: oracle_text diverges (similarity 0.14); scryfall="If this land would enter, sacrifice a Swamp instead. If you do, put this land onto the battlefield. If you don
- oracle_text advisory -- Profane Tutor: oracle_text diverges (similarity 0.27); scryfall='Suspend 2—{1}{B} (Rather than cast this card from your hand, pay {1}{B} and exile it with two time counters on
- oracle_text advisory -- Shadowborn Apostle: oracle_text diverges (similarity 0.17); scryfall='A deck can have any number of cards named Shadowborn Apostle.\n{B}, Sacrifice six creatures named Shadowborn A
- oracle_text advisory -- Abhorrent Overlord: oracle_text diverges (similarity 0.24); scryfall='Flying\nWhen this creature enters, create a number of 1/1 black Harpy creature tokens with flying equal to you
- oracle_text advisory -- Reaper from the Abyss: oracle_text diverges (similarity 0.15); scryfall='Flying\nMorbid — At the beginning of each end step, if a creature died this turn, destroy target non-Demon cre
- oracle_text advisory -- Sire of Insanity: oracle_text diverges (similarity 0.14); scryfall='At the beginning of each end step, each player discards their hand.'
- oracle_text advisory -- Jetmir, Nexus of Revels: oracle_text diverges (similarity 0.40); scryfall='Creatures you control get +1/+0 and have vigilance as long as you control three or more creatures.\nCreatures
- oracle_text advisory -- Thrumming Stone: oracle_text diverges (similarity 0.17); scryfall='Spells you cast have ripple 4. (Whenever you cast a spell, you may reveal the top four cards of your library.
- oracle_text advisory -- Chariot of Victory: oracle_text diverges (similarity 0.45); scryfall='Equipped creature has first strike, trample, and haste.\nEquip {1}'
- oracle_text advisory -- Voyaging Satyr: oracle_text diverges (similarity 0.09); scryfall='{T}: Untap target land.'
- oracle_text advisory -- Surrak and Goreclaw: oracle_text diverges (similarity 0.63); scryfall='Trample\nOther creatures you control have trample.\nWhenever another nontoken creature you control enters, put
- oracle_text advisory -- Nylea, God of the Hunt: oracle_text diverges (similarity 0.54); scryfall="Indestructible\nAs long as your devotion to green is less than five, Nylea isn't a creature. (Each {G} in the
- oracle_text advisory -- Extraplanar Lens: oracle_text diverges (similarity 0.51); scryfall='Imprint — When this artifact enters, you may exile target land you control.\nWhenever a land with the same nam
- oracle_text advisory -- Horn of Greed: oracle_text diverges (similarity 0.27); scryfall='Whenever a player plays a land, that player draws a card.'
- oracle_text advisory -- Howling Mine: oracle_text diverges (similarity 0.37); scryfall="At the beginning of each player's draw step, if this artifact is untapped, that player draws an additional car
- oracle_text advisory -- Thraben Inspector: oracle_text diverges (similarity 0.26); scryfall='When this creature enters, investigate. (Create a Clue token. It\'s an artifact with "{2}, Sacrifice this toke
- oracle_text advisory -- Squadron Hawk: oracle_text diverges (similarity 0.19); scryfall='Flying\nWhen this creature enters, you may search your library for up to three cards named Squadron Hawk, reve
- oracle_text advisory -- Curious Farm Animals: oracle_text diverges (similarity 0.10); scryfall='When this creature dies, you gain 3 life.\n{2}, Sacrifice this creature: Destroy up to one target artifact or
- oracle_text advisory -- Kami of False Hope: oracle_text diverges (similarity 0.09); scryfall='Sacrifice this creature: Prevent all combat damage that would be dealt this turn.'
- oracle_text advisory -- Enduring Innocence: oracle_text diverges (similarity 0.20); scryfall="Lifelink\nWhenever one or more other creatures you control with power 2 or less enter, draw a card. This abili
- oracle_text advisory -- Lurrus of the Dream-Den: oracle_text diverges (similarity 0.23); scryfall='Companion — Each permanent card in your starting deck has mana value 2 or less. (If this card is your chosen c
- oracle_text advisory -- Careful Study: oracle_text diverges (similarity 0.27); scryfall='Draw two cards, then discard two cards.'
- oracle_text advisory -- Faithless Looting: oracle_text diverges (similarity 0.59); scryfall='Draw two cards, then discard two cards.\nFlashback {2}{R} (You may cast this card from your graveyard for its
- oracle_text advisory -- Purphoros, God of the Forge: oracle_text diverges (similarity 0.60); scryfall="Indestructible\nAs long as your devotion to red is less than five, Purphoros isn't a creature.\nWhenever anoth
- oracle_text advisory -- Mystic Retrieval: oracle_text diverges (similarity 0.49); scryfall='Return target instant or sorcery card from your graveyard to your hand.\nFlashback {2}{R} (You may cast this c
- oracle_text advisory -- Magus of the Bazaar: oracle_text diverges (similarity 0.22); scryfall='{T}: Draw two cards, then discard three cards.'
- oracle_text advisory -- Cephalid Coliseum: oracle_text diverges (similarity 0.62); scryfall='{T}: Add {U}. This land deals 1 damage to you.\nThreshold — {U}, {T}, Sacrifice this land: Target player draws
- oracle_text advisory -- Golgari Grave-Troll: oracle_text diverges (similarity 0.53); scryfall='This creature enters with a +1/+1 counter on it for each creature card in your graveyard.\n{1}, Remove a +1/+1
- oracle_text advisory -- Stinkweed Imp: oracle_text diverges (similarity 0.64); scryfall='Flying\nWhenever this creature deals combat damage to a creature, destroy that creature.\nDredge 5 (If you wou
- oracle_text advisory -- Life from the Loam: oracle_text diverges (similarity 0.68); scryfall='Return up to three target land cards from your graveyard to your hand.\nDredge 3 (If you would draw a card, yo
- oracle_text advisory -- Keranos, God of Storms: oracle_text diverges (similarity 0.58); scryfall="Indestructible\nAs long as your devotion to blue and red is less than seven, Keranos isn't a creature.\nReveal
- oracle_text advisory -- Mogis, God of Slaughter: oracle_text diverges (similarity 0.58); scryfall="Indestructible\nAs long as your devotion to black and red is less than seven, Mogis isn't a creature.\nAt the
- oracle_text advisory -- Curse of Bloodletting: oracle_text diverges (similarity 0.10); scryfall='Enchant player\nIf a source would deal damage to enchanted player, it deals double that damage to that player
- oracle_text advisory -- Curse of Misfortunes: oracle_text diverges (similarity 0.17); scryfall="Enchant player\nAt the beginning of your upkeep, you may search your library for a Curse card that doesn't hav
- oracle_text advisory -- Curse of Thirst: oracle_text diverges (similarity 0.15); scryfall="Enchant player\nAt the beginning of enchanted player's upkeep, this Aura deals damage to that player equal to
- oracle_text advisory -- Curse of the Pierced Heart: oracle_text diverges (similarity 0.30); scryfall="Enchant player\nAt the beginning of enchanted player's upkeep, this Aura deals 1 damage to that player or a pl
- oracle_text advisory -- Curse of Death's Hold: oracle_text diverges (similarity 0.13); scryfall='Enchant player\nCreatures enchanted player controls get -1/-1.'
- oracle_text advisory -- Cruel Reality: oracle_text diverges (similarity 0.16); scryfall="Enchant player\nAt the beginning of enchanted player's upkeep, that player sacrifices a creature or planeswalk
- oracle_text advisory -- Curse of Fool's Wisdom: oracle_text diverges (similarity 0.19); scryfall='Enchant player\nWhenever enchanted player draws a card, they lose 2 life and you gain 2 life.\nMadness {3}{B}
- oracle_text advisory -- Klothys, God of Destiny: oracle_text diverges (similarity 0.65); scryfall="Indestructible\nAs long as your devotion to red and green is less than seven, Klothys isn't a creature.\nAt th
- oracle_text advisory -- Ephara, God of the Polis: oracle_text diverges (similarity 0.57); scryfall="Indestructible\nAs long as your devotion to white and blue is less than seven, Ephara isn't a creature.\nAt th
- oracle_text advisory -- Phenax, God of Deception: oracle_text diverges (similarity 0.65); scryfall='Indestructible\nAs long as your devotion to blue and black is less than seven, Phenax isn\'t a creature.\nCrea
- oracle_text advisory -- Wild Defiance: oracle_text diverges (similarity 0.21); scryfall='Whenever a creature you control becomes the target of an instant or sorcery spell, that creature gets +3/+3 un
- oracle_text advisory -- Berserk: oracle_text diverges (similarity 0.25); scryfall='Cast this spell only before the combat damage step.\nTarget creature gains trample and gets +X/+0 until end of
- oracle_text advisory -- Temur Battle Rage: oracle_text diverges (similarity 0.31); scryfall='Target creature gains double strike until end of turn.\nFerocious — That creature also gains trample until end
- oracle_text advisory -- Might of Old Krosa: oracle_text diverges (similarity 0.33); scryfall='Target creature gets +2/+2 until end of turn. If you cast this spell during your main phase, that creature get
- oracle_text advisory -- Vines of Vastwood: oracle_text diverges (similarity 0.44); scryfall="Kicker {G} (You may pay an additional {G} as you cast this spell.)\nTarget creature can't be the target of spe
- oracle_text advisory -- Legion Leadership: oracle_text diverges (similarity 0.11); scryfall="Until end of turn, double target creature's power and it gains first strike."
- oracle_text advisory -- Spellskite: oracle_text diverges (similarity 0.18); scryfall='{U/P}: Change a target of target spell or ability to this creature. ({U/P} can be paid with either {U} or 2 li
- oracle_text advisory -- Blistering Firecat: oracle_text diverges (similarity 0.21); scryfall='Trample, haste\nAt the beginning of the end step, sacrifice this creature.\nMorph {R}{R} (You may cast this ca
- oracle_text advisory -- Hystrodon: oracle_text diverges (similarity 0.31); scryfall='Trample\nWhenever this creature deals combat damage to a player, you may draw a card.\nMorph {1}{G}{G} (You ma
- oracle_text advisory -- Den Protector: oracle_text diverges (similarity 0.37); scryfall="Creatures with power less than this creature's power can't block it.\nMegamorph {1}{G} (You may cast this card
- oracle_text advisory -- Fire-Lit Thicket: oracle_text diverges (similarity 0.36); scryfall='{T}: Add {C}.\n{R/G}, {T}: Add {R}{R}, {R}{G}, or {G}{G}.'
- oracle_text advisory -- Drogskol Captain: oracle_text diverges (similarity 0.25); scryfall="Flying\nOther Spirit creatures you control get +1/+1 and have hexproof. (They can't be the targets of spells o
- oracle_text advisory -- Supreme Phantom: oracle_text diverges (similarity 0.17); scryfall='Flying\nOther Spirits you control get +1/+1.'
- oracle_text advisory -- Shacklegeist: oracle_text diverges (similarity 0.17); scryfall="Flying\nThis creature can block only creatures with flying.\nTap two untapped Spirits you control: Tap target
- oracle_text advisory -- Spirit of the Labyrinth: oracle_text diverges (similarity 0.08); scryfall="Each player can't draw more than one card each turn."
- oracle_text advisory -- Flooded Strand: oracle_text diverges (similarity 0.12); scryfall='{T}, Pay 1 life, Sacrifice this land: Search your library for a Plains or Island card, put it onto the battlef
- oracle_text advisory -- Geist of Saint Traft: oracle_text diverges (similarity 0.23); scryfall="Hexproof (This creature can't be the target of spells or abilities your opponents control.)\nWhenever Geist of
- oracle_text advisory -- Lingering Souls: oracle_text diverges (similarity 0.16); scryfall='Create two 1/1 white Spirit creature tokens with flying.\nFlashback {1}{B} (You may cast this card from your g
- oracle_text advisory -- Patrician Geist: oracle_text diverges (similarity 0.14); scryfall='Flying\nOther Spirits you control get +1/+1.\nSpells you cast from your graveyard cost {1} less to cast.'
- oracle_text advisory -- Mausoleum Wanderer: oracle_text diverges (similarity 0.19); scryfall="Flying\nWhenever another Spirit you control enters, this creature gets +1/+1 until end of turn.\nSacrifice thi
- oracle_text advisory -- Skyclave Apparition: oracle_text diverges (similarity 0.28); scryfall="When this creature enters, exile up to one target nonland, nontoken permanent you don't control with mana valu
- oracle_text advisory -- White Orchid Phantom: oracle_text diverges (similarity 0.21); scryfall='Flying, first strike\nWhen this creature enters, destroy up to one target nonbasic land. Its controller may se
- oracle_text advisory -- Usher of the Fallen: oracle_text diverges (similarity 0.09); scryfall='Boast — {1}{W}: Create a 1/1 white Human Warrior creature token. (Activate only if this creature attacked this
- oracle_text advisory -- Millicent, Restless Revenant: oracle_text diverges (similarity 0.16); scryfall='Affinity for Spirits (This spell costs {1} less to cast for each Spirit you control.)\nFlying\nWhenever Millic
- oracle_text advisory -- Go for the Throat: oracle_text diverges (similarity 0.07); scryfall='Destroy target nonartifact creature.'
- oracle_text advisory -- Brainspoil: oracle_text diverges (similarity 0.21); scryfall="Destroy target creature that isn't enchanted. It can't be regenerated.\nTransmute {1}{B}{B} ({1}{B}{B}, Discar
- oracle_text advisory -- Doom Blade: oracle_text diverges (similarity 0.10); scryfall='Destroy target nonblack creature.'
- oracle_text advisory -- Bloodchief's Thirst: oracle_text diverges (similarity 0.32); scryfall='Kicker {2}{B} (You may pay an additional {2}{B} as you cast this spell.)\nDestroy target creature or planeswal
- oracle_text advisory -- Consuming Vapors: oracle_text diverges (similarity 0.23); scryfall="Target player sacrifices a creature of their choice. You gain life equal to that creature's toughness.\nReboun
- oracle_text advisory -- Donate: oracle_text diverges (similarity 0.10); scryfall='Target player gains control of target permanent you control.'
- oracle_text advisory -- Illusions of Grandeur: oracle_text diverges (similarity 0.28); scryfall='Cumulative upkeep {2} (At the beginning of your upkeep, put an age counter on this permanent, then sacrifice i
- oracle_text advisory -- Abyssal Persecutor: oracle_text diverges (similarity 0.14); scryfall="Flying, trample\nYou can't win the game and your opponents can't lose the game."
- oracle_text advisory -- Innocent Blood: oracle_text diverges (similarity 0.10); scryfall='Each player sacrifices a creature of their choice.'
- oracle_text advisory -- Puca's Mischief: oracle_text diverges (similarity 0.21); scryfall='At the beginning of your upkeep, you may exchange control of target nonland permanent you control and target n
- oracle_text advisory -- Zhur-Taa Druid: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {G}.\nWhenever you tap this creature for mana, it deals 1 damage to each opponent.'
- oracle_text advisory -- Spark Elemental: oracle_text diverges (similarity 0.46); scryfall="Trample, haste (This creature can deal excess combat damage to the player or planeswalker it's attacking. This
- oracle_text advisory -- Ball Lightning: oracle_text diverges (similarity 0.53); scryfall="Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)\nHaste (Th
- oracle_text advisory -- Flamekin Bladewhirl: oracle_text diverges (similarity 0.12); scryfall='As an additional cost to cast this spell, reveal an Elemental card from your hand or pay {3}.'
- oracle_text advisory -- Sunspine Lynx: oracle_text diverges (similarity 0.19); scryfall="Players can't gain life.\nDamage can't be prevented.\nWhen this creature enters, it deals damage to each playe
- oracle_text advisory -- Hellspark Elemental: oracle_text diverges (similarity 0.13); scryfall='Trample, haste\nAt the beginning of the end step, sacrifice this creature.\nUnearth {1}{R} ({1}{R}: Return thi
- oracle_text advisory -- Nova Chaser: oracle_text diverges (similarity 0.12); scryfall='Trample\nChampion an Elemental (When this enters, sacrifice it unless you exile another Elemental you control.
- oracle_text advisory -- Thunderkin Awakener: oracle_text diverges (similarity 0.17); scryfall="Haste\nWhenever this creature attacks, choose target Elemental creature card in your graveyard with toughness
- oracle_text advisory -- Mogg Maniac: oracle_text diverges (similarity 0.31); scryfall='Whenever this creature is dealt damage, it deals that much damage to target opponent or planeswalker.'
- oracle_text advisory -- Spiteful Sliver: oracle_text diverges (similarity 0.17); scryfall='Sliver creatures you control have "Whenever this creature is dealt damage, it deals that much damage to target
- oracle_text advisory -- Nomads en-Kor: oracle_text diverges (similarity 0.11); scryfall='{0}: The next 1 damage that would be dealt to this creature this turn is dealt to target creature you control
- oracle_text advisory -- Shaman en-Kor: oracle_text diverges (similarity 0.13); scryfall='{0}: The next 1 damage that would be dealt to this creature this turn is dealt to target creature you control
- oracle_text advisory -- Stuffy Doll: oracle_text diverges (similarity 0.14); scryfall='Indestructible\nAs this creature enters, choose a player.\nWhenever this creature is dealt damage, it deals th
- oracle_text advisory -- Guilty Conscience: oracle_text diverges (similarity 0.13); scryfall='Enchant creature\nWhenever enchanted creature deals damage, this Aura deals that much damage to that creature.
- oracle_text advisory -- Screaming Nemesis: oracle_text diverges (similarity 0.27); scryfall="Haste\nWhenever this creature is dealt damage, it deals that much damage to any other target. If a player is d
- oracle_text advisory -- Blasphemous Act: oracle_text diverges (similarity 0.20); scryfall='This spell costs {1} less to cast for each creature on the battlefield.\nBlasphemous Act deals 13 damage to ea
- oracle_text advisory -- Chain Reaction: oracle_text diverges (similarity 0.41); scryfall='Chain Reaction deals X damage to each creature, where X is the number of creatures on the battlefield.'
- oracle_text advisory -- Loran's Escape: oracle_text diverges (similarity 0.10); scryfall='Target artifact or creature gains hexproof and indestructible until end of turn. Scry 1.'
- oracle_text advisory -- Worn Powerstone: oracle_text diverges (similarity 0.15); scryfall='This artifact enters tapped.\n{T}: Add {C}{C}.'
- oracle_text advisory -- Flooded Grove: oracle_text diverges (similarity 0.16); scryfall='{T}: Add {C}.\n{G/U}, {T}: Add {G}{G}, {G}{U}, or {U}{U}.'
- oracle_text advisory -- Hedge Maze: oracle_text diverges (similarity 0.22); scryfall='({T}: Add {G} or {U}.)\nThis land enters tapped.\nWhen this land enters, surveil 1. (Look at the top card of y
- oracle_text advisory -- Spawning Kraken: oracle_text diverges (similarity 0.20); scryfall='Whenever a Kraken, Leviathan, Octopus, or Serpent you control deals combat damage to a player, create a 9/9 bl
- oracle_text advisory -- Koma, World-Eater: oracle_text diverges (similarity 0.19); scryfall="This spell can't be countered.\nTrample, ward {4}\nWhenever Koma deals combat damage to a player, create four
- oracle_text advisory -- Serpent of Yawning Depths: oracle_text diverges (similarity 0.29); scryfall="Krakens, Leviathans, Octopuses, and Serpents you control can't be blocked except by Krakens, Leviathans, Octop
- oracle_text advisory -- Lorthos, the Tidemaker: oracle_text diverges (similarity 0.24); scryfall="Whenever Lorthos attacks, you may pay {8}. If you do, tap up to eight target permanents. Those permanents don'
- oracle_text advisory -- Whelming Wave: oracle_text diverges (similarity 0.13); scryfall="Return all creatures to their owners' hands except for Krakens, Leviathans, Octopuses, and Serpents."
- oracle_text advisory -- Kiora Bests the Sea God: oracle_text diverges (similarity 0.23); scryfall="(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)\nI — Create an 8/8 bl
- oracle_text advisory -- Summon: Leviathan: oracle_text diverges (similarity 0.22); scryfall="(As this Saga enters and after your draw step, add a lore counter. Sacrifice after III.)\nI — Return each crea
- oracle_text advisory -- Hullbreaker Horror: oracle_text diverges (similarity 0.12); scryfall="Flash\nThis spell can't be countered.\nWhenever you cast a spell, choose up to one —\n• Return target spell yo
- oracle_text advisory -- Brinelin, the Moon Kraken: oracle_text diverges (similarity 0.14); scryfall="When Brinelin enters and whenever you cast a spell with mana value 6 or greater, you may return target nonland
- oracle_text advisory -- Sin, Unending Cataclysm: oracle_text diverges (similarity 0.15); scryfall="Flying, trample\nAs Sin enters, remove all counters from any number of artifacts, creatures, and enchantments.
- oracle_text advisory -- Trench Gorger: oracle_text diverges (similarity 0.18); scryfall='Trample\nWhen this creature enters, you may search your library for any number of land cards, exile them, then
- oracle_text advisory -- Maze's End: oracle_text diverges (similarity 0.30); scryfall="This land enters tapped.\n{T}: Add {C}.\n{3}, {T}, Return this land to its owner's hand: Search your library f
- oracle_text advisory -- Azorius Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {W} or {U}.'
- oracle_text advisory -- Boros Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {R} or {W}.'
- oracle_text advisory -- Dimir Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {U} or {B}.'
- oracle_text advisory -- Golgari Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {B} or {G}.'
- oracle_text advisory -- Gruul Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {R} or {G}.'
- oracle_text advisory -- Izzet Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {U} or {R}.'
- oracle_text advisory -- Orzhov Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {W} or {B}.'
- oracle_text advisory -- Rakdos Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {B} or {R}.'
- oracle_text advisory -- Selesnya Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {G} or {W}.'
- oracle_text advisory -- Simic Guildgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\n{T}: Add {G} or {U}.'
- oracle_text advisory -- Planar Nexus: oracle_text diverges (similarity 0.39); scryfall="This land is every nonbasic land type. (Nonbasic land types include Cave, Desert, Gate, Lair, Locus, Mine, Pow
- oracle_text advisory -- Guild Summit: oracle_text diverges (similarity 0.35); scryfall='When this enchantment enters, you may tap any number of untapped Gates you control. Draw a card for each Gate
- oracle_text advisory -- Gates Ablaze: oracle_text diverges (similarity 0.28); scryfall='Gates Ablaze deals X damage to each creature, where X is the number of Gates you control.'
- oracle_text advisory -- Archdruid's Charm: oracle_text diverges (similarity 0.45); scryfall="Choose one —\n• Search your library for a creature or land card and reveal it. Put it onto the battlefield tap
- oracle_text advisory -- Gond Gate: oracle_text diverges (similarity 0.19); scryfall='Gates you control enter untapped.\n{T}: Add {C}.\n{T}: Add one mana of any color that a Gate you control could
- oracle_text advisory -- Exploration: oracle_text diverges (similarity 0.12); scryfall='You may play an additional land on each of your turns.'
- oracle_text advisory -- Burgeoning: oracle_text diverges (similarity 0.20); scryfall='Whenever an opponent plays a land, you may put a land card from your hand onto the battlefield.'
- oracle_text advisory -- Manabond: oracle_text diverges (similarity 0.32); scryfall='At the beginning of your end step, you may reveal your hand and put all land cards from it onto the battlefiel
- oracle_text advisory -- Amulet of Vigor: oracle_text diverges (similarity 0.10); scryfall='Whenever a permanent you control enters tapped, untap it.'
- oracle_text advisory -- Thran Portal: oracle_text diverges (similarity 0.33); scryfall='This land enters tapped unless you control two or fewer other lands.\nAs this land enters, choose a basic land
- oracle_text advisory -- Gateway Plaza: oracle_text diverges (similarity 0.24); scryfall='This land enters tapped.\nWhen this land enters, sacrifice it unless you pay {1}.\n{T}: Add one mana of any co
- oracle_text advisory -- Sea Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\nAs this land enters, choose a color other than blue.\n{T}: Add {U} or one mana of th
- oracle_text advisory -- Manor Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\nAs this land enters, choose a color other than green.\n{T}: Add {G} or one mana of t
- oracle_text advisory -- Cliffgate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\nAs this land enters, choose a color other than red.\n{T}: Add {R} or one mana of the
- oracle_text advisory -- Citadel Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\nAs this land enters, choose a color other than white.\n{T}: Add {W} or one mana of t
- oracle_text advisory -- Black Dragon Gate: oracle_text diverges (similarity 0.22); scryfall='This land enters tapped.\nAs this land enters, choose a color other than black.\n{T}: Add {B} or one mana of t
- oracle_text advisory -- The Black Gate: oracle_text diverges (similarity 0.37); scryfall="As The Black Gate enters, you may pay 3 life. If you don't, it enters tapped.\n{T}: Add {B}.\n{1}{B}, {T}: Cho
- oracle_text advisory -- Heap Gate: oracle_text diverges (similarity 0.29); scryfall='{T}: Add {C}.\n{1}, {T}: Add one mana of any color.\n{1}, {T}, Tap an untapped Gate you control: Create a Trea
- oracle_text advisory -- Baldur's Gate: oracle_text diverges (similarity 0.22); scryfall='{T}: Add {C}.\n{2}, {T}: Add X mana of any one color, where X is the number of other Gates you control.'
- oracle_text advisory -- Basilisk Gate: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{2}, {T}: Target creature gets +X/+X until end of turn, where X is the number of Gates you cont
- oracle_text advisory -- Talon Gates of Madara: oracle_text diverges (similarity 0.20); scryfall='When this land enters, up to one target creature phases out.\n{T}: Add {C}.\n{1}, {T}: Add one mana of any col
- oracle_text advisory -- Vexing Devil: oracle_text diverges (similarity 0.11); scryfall='When this creature enters, any opponent may have it deal 4 damage to them. If a player does, sacrifice this cr
- oracle_text advisory -- Golgari Rot Farm: oracle_text diverges (similarity 0.27); scryfall="This land enters tapped.\nWhen this land enters, return a land you control to its owner's hand.\n{T}: Add {B}{
- oracle_text advisory -- Copperline Gorge: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped unless you control two or fewer other lands.\n{T}: Add {R} or {G}.'
- oracle_text advisory -- Graven Cairns: oracle_text diverges (similarity 0.25); scryfall='{T}: Add {C}.\n{B/R}, {T}: Add {B}{B}, {B}{R}, or {R}{R}.'
- oracle_text advisory -- Lotus Vale: oracle_text diverges (similarity 0.25); scryfall="If this land would enter, sacrifice two untapped lands instead. If you do, put this land onto the battlefield.
- oracle_text advisory -- Scorched Ruins: oracle_text diverges (similarity 0.50); scryfall="If this land would enter, sacrifice two untapped lands instead. If you do, put this land onto the battlefield.
- oracle_text advisory -- Lotus Field: oracle_text diverges (similarity 0.14); scryfall='Hexproof\nThis land enters tapped.\nWhen this land enters, sacrifice two lands.\n{T}: Add three mana of any on
- oracle_text advisory -- Blood Sun: oracle_text diverges (similarity 0.09); scryfall='When this enchantment enters, draw a card.\nAll lands lose all abilities except mana abilities.'
- oracle_text advisory -- Fastbond: oracle_text diverges (similarity 0.19); scryfall="You may play any number of lands on each of your turns.\nWhenever you play a land, if it wasn't the first land
- oracle_text advisory -- Grim Tutor: oracle_text diverges (similarity 0.17); scryfall='Search your library for a card, put that card into your hand, then shuffle. You lose 3 life.'
- oracle_text advisory -- Diabolic Revelation: oracle_text diverges (similarity 0.16); scryfall='Search your library for up to X cards, put those cards into your hand, then shuffle.'
- oracle_text advisory -- Dimir Machinations: oracle_text diverges (similarity 0.33); scryfall="Look at the top three cards of target player's library. Exile any number of those cards, then put the rest bac
- oracle_text advisory -- Keldon Champion: oracle_text diverges (similarity 0.35); scryfall='Haste\nEcho {2}{R}{R} (At the beginning of your upkeep, if this came under your control since the beginning of
- oracle_text advisory -- Keldon Marauders: oracle_text diverges (similarity 0.26); scryfall='Vanishing 2 (This creature enters with two time counters on it. At the beginning of your upkeep, remove a time
- oracle_text advisory -- Flame Javelin: oracle_text diverges (similarity 0.18); scryfall="({2/R} can be paid with any two mana or with {R}. This card's mana value is 6.)\nFlame Javelin deals 4 damage
- oracle_text advisory -- Browbeat: oracle_text diverges (similarity 0.04); scryfall='Any player may have Browbeat deal 5 damage to them. If no one does, target player draws three cards.'
- oracle_text advisory -- Goblin Fireslinger: oracle_text diverges (similarity 0.07); scryfall='{T}: This creature deals 1 damage to target player or planeswalker.'
- oracle_text advisory -- Vulshok Sorcerer: oracle_text diverges (similarity 0.06); scryfall='Haste\n{T}: This creature deals 1 damage to any target.'
- oracle_text advisory -- Cinder Pyromancer: oracle_text diverges (similarity 0.10); scryfall='{T}: This creature deals 1 damage to target player or planeswalker.\nWhenever you cast a red spell, you may un
- oracle_text advisory -- Teetering Peaks: oracle_text diverges (similarity 0.11); scryfall='This land enters tapped.\nWhen this land enters, target creature gets +2/+0 until end of turn.\n{T}: Add {R}.'
- oracle_text advisory -- Worldfire: oracle_text diverges (similarity 0.09); scryfall="Exile all permanents. Exile all cards from all hands and graveyards. Each player's life total becomes 1."
- oracle_text advisory -- Jokulhaups: oracle_text diverges (similarity 0.04); scryfall="Destroy all artifacts, creatures, and lands. They can't be regenerated."
- oracle_text advisory -- Wildfire: oracle_text diverges (similarity 0.05); scryfall='Each player sacrifices four lands of their choice. Wildfire deals 4 damage to each creature.'
- oracle_text advisory -- Keldon Halberdier: oracle_text diverges (similarity 0.38); scryfall='First strike\nSuspend 4—{R} (Rather than cast this card from your hand, you may pay {R} and exile it with four
- oracle_text advisory -- Mystical Tutor: oracle_text diverges (similarity 0.31); scryfall='Search your library for an instant or sorcery card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Personal Tutor: oracle_text diverges (similarity 0.40); scryfall='Search your library for a sorcery card, reveal it, then shuffle and put that card on top.'
- oracle_text advisory -- Overmaster: oracle_text diverges (similarity 0.36); scryfall="The next instant or sorcery spell you cast this turn can't be countered.\nDraw a card."
- oracle_text advisory -- Mistrise Village: oracle_text diverges (similarity 0.40); scryfall="This land enters tapped unless you control a Mountain or a Forest.\n{T}: Add {U}.\n{U}, {T}: The next spell yo
- oracle_text advisory -- Garruk's Packleader: oracle_text diverges (similarity 0.12); scryfall='Whenever another creature you control with power 3 or greater enters, you may draw a card.'
- oracle_text advisory -- Krosan Warchief: oracle_text diverges (similarity 0.12); scryfall='Beast spells you cast cost {1} less to cast.\n{1}{G}: Regenerate target Beast.'
- oracle_text advisory -- Questing Beast: oracle_text diverges (similarity 0.34); scryfall="Vigilance, deathtouch, haste\nQuesting Beast can't be blocked by creatures with power 2 or less.\nCombat damag
- oracle_text advisory -- Thragtusk: oracle_text diverges (similarity 0.18); scryfall='When this creature enters, you gain 5 life.\nWhen this creature leaves the battlefield, create a 3/3 green Bea
- oracle_text advisory -- Cragplate Baloth: oracle_text diverges (similarity 0.15); scryfall="Kicker {2}{G}\nThis spell can't be countered.\nHexproof, haste\nIf this creature was kicked, it enters with fo
- oracle_text advisory -- Kaheera, the Orphanguard: oracle_text diverges (similarity 0.34); scryfall="Companion — Each creature card in your starting deck is a Cat, Elemental, Nightmare, Dinosaur, or Beast card.
- oracle_text advisory -- Contested Cliffs: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.\n{R}{G}, {T}: Target Beast creature you control fights target creature an opponent controls. (Ea
- oracle_text advisory -- Elder Gargaroth: oracle_text diverges (similarity 0.14); scryfall='Reach, vigilance, trample\nWhenever this creature attacks or blocks, choose one —\n• Create a 3/3 green Beast
- oracle_text advisory -- Garruk's Harbinger: oracle_text diverges (similarity 0.19); scryfall='Hexproof from black\nWhenever this creature deals combat damage to a player or planeswalker, look at that many
- oracle_text advisory -- Migloz, Maze Crusher: oracle_text diverges (similarity 0.18); scryfall='Migloz enters with five oil counters on it.\n{1}, Remove an oil counter from Migloz: It gains vigilance and me
- oracle_text advisory -- Nykthos, Shrine to Nyx: oracle_text diverges (similarity 0.28); scryfall='{T}: Add {C}.\n{2}, {T}: Choose a color. Add an amount of mana of that color equal to your devotion to that co
- oracle_text advisory -- Bloated Contaminator: oracle_text diverges (similarity 0.18); scryfall='Trample\nToxic 1 (Players dealt combat damage by this creature also get a poison counter.)\nWhenever this crea
- oracle_text advisory -- Woodland Bellower: oracle_text diverges (similarity 0.21); scryfall='When this creature enters, you may search your library for a nonlegendary green creature card with mana value
- oracle_text advisory -- Sunpetal Grove: oracle_text diverges (similarity 0.34); scryfall='This land enters tapped unless you control a Forest or a Plains.\n{T}: Add {G} or {W}.'
- oracle_text advisory -- Oblivion Ring: oracle_text diverges (similarity 0.17); scryfall="When this enchantment enters, exile another target nonland permanent.\nWhen this enchantment leaves the battle
- oracle_text advisory -- Enchantress's Presence: oracle_text diverges (similarity 0.10); scryfall='Whenever you cast an enchantment spell, draw a card.'
- oracle_text advisory -- Sterling Grove: oracle_text diverges (similarity 0.19); scryfall="Other enchantments you control have shroud. (They can't be the targets of spells or abilities.)\n{1}, Sacrific
- oracle_text advisory -- Enchanted Evening: oracle_text diverges (similarity 0.10); scryfall='All permanents are enchantments in addition to their other types.'
- oracle_text advisory -- Opalescence: oracle_text diverges (similarity 0.18); scryfall='Each other non-Aura enchantment is a creature in addition to its other types and has base power and base tough
- oracle_text advisory -- Calming Verse: oracle_text diverges (similarity 0.15); scryfall="Destroy all enchantments you don't control. Then if you control an untapped land, destroy all enchantments you
- oracle_text advisory -- Force of Vigor: oracle_text diverges (similarity 0.21); scryfall="If it's not your turn, you may exile a green card from your hand rather than pay this spell's mana cost.\nDest
- oracle_text advisory -- Parallax Wave: oracle_text diverges (similarity 0.21); scryfall="Fading 5 (This enchantment enters with five fade counters on it. At the beginning of your upkeep, remove a fad
- oracle_text advisory -- Scurry Oak: oracle_text diverges (similarity 0.52); scryfall='Evolve (Whenever a creature you control enters, if that creature has greater power or toughness than this crea
- oracle_text advisory -- Generous Ent: oracle_text diverges (similarity 0.46); scryfall='Reach\nWhen this creature enters, create a Food token. (It\'s an artifact with "{2}, {T}, Sacrifice this token
- oracle_text advisory -- Wall of Blossoms: oracle_text diverges (similarity 0.23); scryfall='Defender\nWhen this creature enters, draw a card.'
- oracle_text advisory -- Wall of Omens: oracle_text diverges (similarity 0.23); scryfall='Defender\nWhen this creature enters, draw a card.'
- oracle_text advisory -- Wall of Denial: oracle_text diverges (similarity 0.39); scryfall="Defender, flying\nShroud (This creature can't be the target of spells or abilities.)"
- oracle_text advisory -- Shield Sphere: oracle_text diverges (similarity 0.29); scryfall='Defender\nWhenever this creature blocks, put a -0/-1 counter on it.'
- oracle_text advisory -- Perimeter Captain: oracle_text diverges (similarity 0.37); scryfall='Defender\nWhenever a creature you control with defender blocks, you may gain 2 life.'
- oracle_text advisory -- Assault Formation: oracle_text diverges (similarity 0.31); scryfall="Each creature you control assigns combat damage equal to its toughness rather than its power.\n{G}: Target cre
- oracle_text advisory -- Arcades, the Strategist: oracle_text diverges (similarity 0.53); scryfall="Flying, vigilance\nWhenever a creature you control with defender enters, draw a card.\nEach creature you contr
- oracle_text advisory -- Overgrown Battlement: oracle_text diverges (similarity 0.20); scryfall='Defender\n{T}: Add {G} for each creature you control with defender.'
- oracle_text advisory -- Tree of Redemption: oracle_text diverges (similarity 0.15); scryfall="Defender\n{T}: Exchange your life total with this creature's toughness."
- oracle_text advisory -- Jaddi Offshoot: oracle_text diverges (similarity 0.33); scryfall='Defender\nLandfall — Whenever a land you control enters, you gain 1 life.'
- oracle_text advisory -- Spara's Headquarters: oracle_text diverges (similarity 0.50); scryfall='({T}: Add {G}, {W}, or {U}.)\nThis land enters tapped.\nCycling {3} ({3}, Discard this card: Draw a card.)'
- oracle_text advisory -- Master Apothecary: oracle_text diverges (similarity 0.17); scryfall='Tap an untapped Cleric you control: Prevent the next 2 damage that would be dealt to any target this turn.'
- oracle_text advisory -- Battletide Alchemist: oracle_text diverges (similarity 0.34); scryfall='If a source would deal damage to a player, you may prevent X of that damage, where X is the number of Clerics
- oracle_text advisory -- Soltari Visionary: oracle_text diverges (similarity 0.28); scryfall='Shadow (This creature can block or be blocked by only creatures with shadow.)\nWhenever this creature deals da
- oracle_text advisory -- Glowrider: oracle_text diverges (similarity 0.10); scryfall='Noncreature spells cost {1} more to cast.'
- oracle_text advisory -- Fiend Hunter: oracle_text diverges (similarity 0.14); scryfall="When this creature enters, you may exile another target creature.\nWhen this creature leaves the battlefield,
- oracle_text advisory -- Leonin Relic-Warder: oracle_text diverges (similarity 0.22); scryfall="When this creature enters, you may exile target artifact or enchantment.\nWhen this creature leaves the battle
- oracle_text advisory -- Ancestor's Prophet: oracle_text diverges (similarity 0.06); scryfall='Tap five untapped Clerics you control: You gain 10 life.'
- oracle_text advisory -- Westvale Abbey: oracle_text diverges (similarity 0.11); scryfall='{T}: Add {C}.\n{5}, {T}, Pay 1 life: Create a 1/1 white and black Human Cleric creature token.\n{5}, {T}, Sacr
- oracle_text advisory -- Ormendahl, Profane Prince: oracle_text diverges (similarity 0.07); scryfall='Flying, lifelink, indestructible, haste'
- oracle_text advisory -- Tavern Scoundrel: oracle_text diverges (similarity 0.73); scryfall='Whenever you win a coin flip, create two Treasure tokens. (They\'re artifacts with "{T}, Sacrifice this token:
- oracle_text advisory -- Frenetic Efreet: oracle_text diverges (similarity 0.59); scryfall="Flying\n{0}: Flip a coin. If you win the flip, this creature phases out. If you lose the flip, sacrifice this
- oracle_text advisory -- Well of Lost Dreams: oracle_text diverges (similarity 0.15); scryfall='Whenever you gain life, you may pay {X}, where X is less than or equal to the amount of life you gained. If yo
- oracle_text advisory -- Horizon Stone: oracle_text diverges (similarity 0.16); scryfall='If you would lose unspent mana, that mana becomes colorless instead.'
- oracle_text advisory -- Omnath, Locus of Mana: oracle_text diverges (similarity 0.22); scryfall="You don't lose unspent green mana as steps and phases end.\nOmnath gets +1/+1 for each unspent green mana you
- oracle_text advisory -- Wilderness Reclamation: oracle_text diverges (similarity 0.17); scryfall='At the beginning of your end step, untap all lands you control.'
- oracle_text advisory -- Autochthon Wurm: oracle_text diverges (similarity 0.69); scryfall="Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for {1}
- oracle_text advisory -- Shadow of Mortality: oracle_text diverges (similarity 0.63); scryfall='If your life total is less than your starting life total, this spell costs {X} less to cast, where X is the di
- oracle_text advisory -- Kaboom!: oracle_text diverges (similarity 0.64); scryfall="Choose any number of target players or planeswalkers. For each of them, reveal cards from the top of your libr
- oracle_text advisory -- Calibrated Blast: oracle_text diverges (similarity 0.68); scryfall="Reveal cards from the top of your library until you reveal a nonland card. Put the revealed cards on the botto
- oracle_text advisory -- Krosan Verge: oracle_text diverges (similarity 0.48); scryfall='This land enters tapped.\n{T}: Add {C}.\n{2}, {T}, Sacrifice this land: Search your library for a Forest card
- oracle_text advisory -- Blast of Genius: oracle_text diverges (similarity 0.54); scryfall="Choose any target. Draw three cards, then discard a card. Blast of Genius deals damage equal to the discarded
- oracle_text advisory -- Draco: oracle_text diverges (similarity 0.66); scryfall='Domain — This spell costs {2} less to cast for each basic land type among lands you control.\nFlying\nDomain —
- oracle_text advisory -- Earthquake Dragon: oracle_text diverges (similarity 0.53); scryfall='This spell costs {X} less to cast, where X is the total mana value of Dragons you control.\nFlying, trample\n{
- oracle_text advisory -- Awakening: oracle_text diverges (similarity 0.18); scryfall='At the beginning of each upkeep, untap all creatures and lands.'
- oracle_text advisory -- Capsize: oracle_text diverges (similarity 0.65); scryfall="Buyback {3} (You may pay an additional {3} as you cast this spell. If you do, put this card into your hand as
- oracle_text advisory -- Spell Burst: oracle_text diverges (similarity 0.73); scryfall='Buyback {3} (You may pay an additional {3} as you cast this spell. If you do, put this card into your hand as
- oracle_text advisory -- Memory Crystal: oracle_text diverges (similarity 0.32); scryfall='Buyback costs cost {2} less.'
- oracle_text advisory -- Semblance Anvil: oracle_text diverges (similarity 0.74); scryfall='Imprint — When this artifact enters, you may exile a nonland card from your hand.\nSpells you cast that share
- oracle_text advisory -- Whispers of the Muse: oracle_text diverges (similarity 0.66); scryfall='Buyback {5} (You may pay an additional {5} as you cast this spell. If you do, put this card into your hand as
- oracle_text advisory -- Nirkana Revenant: oracle_text diverges (similarity 0.11); scryfall='Whenever you tap a Swamp for mana, add an additional {B}.\n{B}: This creature gets +1/+1 until end of turn.'
- oracle_text advisory -- Crypt Ghast: oracle_text diverges (similarity 0.17); scryfall='Extort (Whenever you cast a spell, you may pay {W/B}. If you do, each opponent loses 1 life and you gain that
- oracle_text advisory -- Exsanguinate: oracle_text diverges (similarity 0.14); scryfall='Each opponent loses X life. You gain life equal to the life lost this way.'
- oracle_text advisory -- Debt to the Deathless: oracle_text diverges (similarity 0.29); scryfall='Each opponent loses two times X life. You gain life equal to the life lost this way.'
- oracle_text advisory -- Mirari's Wake: oracle_text diverges (similarity 0.49); scryfall='Creatures you control get +1/+1.\nWhenever you tap a land for mana, add one mana of any type that land produce
- oracle_text advisory -- Farewell: oracle_text diverges (similarity 0.51); scryfall='Choose one or more —\n• Exile all artifacts.\n• Exile all creatures.\n• Exile all enchantments.\n• Exile all g
- oracle_text advisory -- Merciless Eviction: oracle_text diverges (similarity 0.68); scryfall='Choose one —\n• Exile all artifacts.\n• Exile all creatures.\n• Exile all enchantments.\n• Exile all planeswal
- oracle_text advisory -- Diabolic Tutor: oracle_text diverges (similarity 0.25); scryfall='Search your library for a card, put that card into your hand, then shuffle.'
- oracle_text advisory -- Increasing Ambition: oracle_text diverges (similarity 0.31); scryfall='Search your library for a card and put that card into your hand. If this spell was cast from a graveyard, inst
- oracle_text advisory -- Wayfarer's Bauble: oracle_text diverges (similarity 0.17); scryfall='{2}, {T}, Sacrifice this artifact: Search your library for a basic land card, put that card onto the battlefie
- oracle_text advisory -- In Garruk's Wake: oracle_text diverges (similarity 0.16); scryfall="Destroy all creatures you don't control and all planeswalkers you don't control."
- oracle_text advisory -- Platinum Emperion: oracle_text diverges (similarity 0.44); scryfall="Your life total can't change. (You can't gain or lose life. You can't pay any amount of life except 0.)"
- oracle_text advisory -- Silvos, Rogue Elemental: oracle_text diverges (similarity 0.05); scryfall='Trample\n{G}: Regenerate Silvos.'
- oracle_text advisory -- Thrun, the Last Troll: oracle_text diverges (similarity 0.16); scryfall="This spell can't be countered.\nHexproof (This creature can't be the target of spells or abilities your oppone
- oracle_text advisory -- Primalcrux: oracle_text diverges (similarity 0.21); scryfall="Trample\nChroma — This creature's power and toughness are each equal to the number of green mana symbols in th
- oracle_text advisory -- Overwhelming Stampede: oracle_text diverges (similarity 0.15); scryfall='Until end of turn, creatures you control gain trample and get +X/+X, where X is the greatest power among creat
- oracle_text advisory -- Indrik Stomphowler: oracle_text diverges (similarity 0.06); scryfall='When this creature enters, destroy target artifact or enchantment.'
- oracle_text advisory -- Forgotten Ancient: oracle_text diverges (similarity 0.14); scryfall='Whenever a player casts a spell, you may put a +1/+1 counter on this creature.\nAt the beginning of your upkee
- oracle_text advisory -- Mosswort Bridge: oracle_text diverges (similarity 0.15); scryfall='Hideaway 4 (When this land enters, look at the top four cards of your library, exile one face down, then put t
- oracle_text advisory -- Akroma, Angel of Fury: oracle_text diverges (similarity 0.55); scryfall="This spell can't be countered.\nFlying, trample, protection from white and from blue\n{R}: Akroma gets +1/+0 u
- oracle_text advisory -- Skyship Stalker: oracle_text diverges (similarity 0.50); scryfall='Flying\n{R}: This creature gets +1/+0 until end of turn.\n{R}: This creature gains first strike until end of t
- oracle_text advisory -- Moltensteel Dragon: oracle_text diverges (similarity 0.29); scryfall='({R/P} can be paid with either {R} or 2 life.)\nFlying\n{R/P}: This creature gets +1/+0 until end of turn.'
- oracle_text advisory -- Comet Storm: oracle_text diverges (similarity 0.55); scryfall='Multikicker {1} (You may pay an additional {1} any number of times as you cast this spell.)\nChoose any target
- oracle_text advisory -- Braid of Fire: oracle_text diverges (similarity 0.42); scryfall='Cumulative upkeep—Add {R}. (At the beginning of your upkeep, put an age counter on this permanent, then sacrif
- oracle_text advisory -- Hidden Strings: oracle_text diverges (similarity 0.51); scryfall='You may tap or untap target permanent, then you may tap or untap another target permanent.\nCipher (Then you m
- oracle_text advisory -- Stolen Identity: oracle_text diverges (similarity 0.43); scryfall="Create a token that's a copy of target artifact or creature.\nCipher (Then you may exile this spell card encod
- oracle_text advisory -- Hands of Binding: oracle_text diverges (similarity 0.52); scryfall="Tap target creature an opponent controls. That creature doesn't untap during its controller's next untap step.
- oracle_text advisory -- Last Thoughts: oracle_text diverges (similarity 0.53); scryfall='Draw a card.\nCipher (Then you may exile this spell card encoded on a creature you control. Whenever that crea
- oracle_text advisory -- Venomthrope: oracle_text diverges (similarity 0.43); scryfall='Flying, deathtouch, hexproof'
- oracle_text advisory -- Sentinel Tower: oracle_text diverges (similarity 0.77); scryfall='Whenever an instant or sorcery spell is cast during your turn, this artifact deals damage to any target equal
- oracle_text advisory -- Aetherflux Reservoir: oracle_text diverges (similarity 0.66); scryfall="Whenever you cast a spell, you gain 1 life for each spell you've cast this turn.\nPay 50 life: This artifact d
- oracle_text advisory -- Panglacial Wurm: oracle_text diverges (similarity 0.22); scryfall="Trample\nWhile you're searching your library, you may cast this card from your library."
- oracle_text advisory -- Wild Pair: oracle_text diverges (similarity 0.17); scryfall='Whenever a creature enters, if you cast it from your hand, you may search your library for a creature card wit
- oracle_text advisory -- Phyrexian Dreadnought: oracle_text diverges (similarity 0.14); scryfall='Trample\nWhen this creature enters, sacrifice it unless you sacrifice any number of creatures with total power
- oracle_text advisory -- Hunted Horror: oracle_text diverges (similarity 0.15); scryfall='Trample\nWhen this creature enters, target opponent creates two 3/3 green Centaur creature tokens with protect
- oracle_text advisory -- Rhonas the Indomitable: oracle_text diverges (similarity 0.16); scryfall="Deathtouch, indestructible\nRhonas can't attack or block unless you control another creature with power 4 or g
- oracle_text advisory -- Ashen Rider: oracle_text diverges (similarity 0.07); scryfall='Flying\nWhen this creature enters or dies, exile target permanent.'
- oracle_text advisory -- Griselbrand: oracle_text diverges (similarity 0.06); scryfall='Flying, lifelink\nPay 7 life: Draw seven cards.'
- oracle_text advisory -- Iona, Shield of Emeria: oracle_text diverges (similarity 0.11); scryfall="Flying\nAs Iona enters, choose a color.\nYour opponents can't cast spells of the chosen color."
- oracle_text advisory -- Gisela, Blade of Goldnight: oracle_text diverges (similarity 0.30); scryfall='Flying, first strike\nIf a source would deal damage to an opponent or a permanent an opponent controls, that s
- oracle_text advisory -- Arbiter of Knollridge: oracle_text diverges (similarity 0.22); scryfall="Vigilance\nWhen this creature enters, each player's life total becomes the highest life total among all player
- oracle_text advisory -- Serra's Emissary: oracle_text diverges (similarity 0.15); scryfall='Flying\nAs this creature enters, choose a card type.\nYou and creatures you control have protection from the c
- clause_ledger: no dedicated per-clause artifact. Its function -- every oracle clause modeled/inert/deferred -- is covered by coverage(partial hard-stop) + bracket-note deferrals + viewer oracle cross-check + audit_card_fields oracle-diff. A dedicated ledger is deferred (high per-card cost, marginal added rigor).
- claude_sweep recorded at commit fc4dedfbd (HEAD 272de0274ee5); re-run if play changed since (play_invariants + smoke digests track play live).

<!-- verify_deck:end -->


### Final Release mechanical convergence — 22:46 UTC

The full runtime spine finishedrc1 at22:36:10 solely because acceptedGT is absent in all3tiers; it is **not** an overall pass. Ten gatesPASS, clause_ledger is a disclosed nonblockingSKIP, regression_tiersFAIL/PARTIAL remains root-owned. Final-source viewer selfguard/surface,6wireddecision types,120nonconv d3games+120FD d5games, and8protocolgames/302decisions allPASS with no runtime/viewer finding. Source/engine identities remained unchanged after the spine.

The47-job350-game mechanical pool completed all requested games with exact manifest keys/per-game records. Final hooksOFF are40/40avg+digest neutral to the verified fc4 snapshot. At100commonseed games/depth,max8: d0avg7.74/69wins,d3b10avg6.27/96wins,d5b20avg6.28/96wins. The sole d5worse case(seed2045,gi43,T6→T7) is recoverable budget churn: logged d5b80T7,d5b320T6,d8b0T6; unlimitedd8 reproduces d3 actions exactly. All5recovery arms kept the identical7-card hand and made no cleanup discard, so no bucket selection caused the difference. The first land/fetch choice changes future draws; d3/unlimited develop3Birds andThirst/Misfortunes while low-budgetd5 playsBloodletting first. No heuristic/budget default changed.

Disjoint unbudgeted rows now screened on the tested bucket source: regression30301x3atd3/d5 takes3.395/8.486s,maxgame5.952s; overnight30381x2takes6.738/7.450s,maxgame5.435s. All10games completed,noneabandoned. Four rows are added only to regression/overnight; smoke stays budgeted. Formal2800quality+5e,200searched-discard evidence,270cost,5gminer and parent5c2 remain **UN-RUN**, waiting for root combinedPGO; these Release checks do not substitute for them.


### Final-bucket Codex-play plan — UNRUN

The inherited16game Claude/Sonnet sweep remains historical. Parent requires a fresh final-bucket judgment sample and will assign fresh same-type Codex agents after the final source/profile/PGO prerequisites. Prepared16distinct seeds:8standard99240001..8 and8two-headed99241001..8, all outside known Curses samples. Benchmarks use shipped d5b20/max8; explicit life/heads preserve20/1versus30/2. No games have started and no final5d pass is claimed. The schedule, scoped22-card definitions and per-game template are in `$S/codex-play-final-prepared/`; source/binary/input identities and every legality/invariant flag must be verified before the final ledger record.

Windows completion01:35UTC Dec29: actual run [52412770672](https://github.com/Auron52/MagicDeckTester/actions/runs/52412770672), head87ee0ebd95d60dc5253c28e64c770ef2a0d588e9, completedFAILURE01:34:08. All73 compiler errors are inherited Wild Pair fixture Windows macro collisions, already repaired in the combined candidate; both Curses translation units compile with zero Curses errors after87ee. Unit/viewer checks wereSKIPPED, so no full Windows/runtime pass is inferred. No further Curses source repair is needed; combined Windows verification remains coordinator-owned. Native watcher1455617/completion564 ended1; notifier639 delivered exactDONE. Failed log SHA256b2483fde64c5595330dc7e5b0a4e0a91d8e82b6f1c48e2b25e65961777075879 and actual run/classification JSON are retained under `$S/windows-ci-87ee.*`.
