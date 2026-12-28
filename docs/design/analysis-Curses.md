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
| 4 baseline profile / 4a provider | DONE c8df4fc03 on 1e2d98227, analyzer seed20261228, completed12-28 19:01 UTC. Cost diagnostic NO_COST_INTERACTIONS, flat discard STATUS_QUO_OK, provider policy PASS. Baseline static keep only, no keep table or value leaf. |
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

Stage4 baseline c8df4fc03 completed on1e2d98227, analyzer seed20261228. The cost diagnostic is NO_COST_INTERACTIONS; discard flat-order STATUS_QUO_OK; provider policy PASS. No exhaustive keep table/value leaf generated. Pre-bucket tests on1e2d98227: Curses56/56, landwipe62/62, scenarios870/870, full mtg-test5783/5783. The new bucket code is awaiting a canonical rebuild and new tests; these earlier counts are not claimed for it.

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

### Current gate status — 2026-12-28 21:15 UTC

| Gate | Current evidence | Remaining action |
|---|---|---|
| Coverage/cost reality |22/22full; Scryfall deck cost audit passed |Final spine repeats |
| Global reference fields |PASS1124checked, no mismatch/unfetched/staleallowlist; data commitsfd60a2462+ed2e73b25 |Final spine repeats; earlier Panglacial skip superseded |
| Viewer |40game snapshot sweep plus source-attributed Misfortunes and real Wisdom-madness repro; auditor corrected |Final-source full sweep/invariants queued |
| Label-only change |fc4dedfbd is40/40play/digest neutral |Final newflags-OFF40game check prepared |
| Units |Historical56/56Curses,62/62landwipe,5783/5783full |Final canonical build + focused/full units queued |
| Backstop |All56historicalscreen jobs complete; cheap30301x3/30381x2 selected |Final rescreen then add disjoint d3/d5rows |
| Bucket cleanup/bottom |Authored from latest USER revisions,22distinct ranks, reviewed fixes staged |2000game pairedquality/effort +200game searchedcleanup labels |
| Cost gate |Historical0.165xHinata excluding bottoming |Fresh270game samebinary/samepool probe prepared |
|5e order/unpruned |Prepared400matching games per oracle arm |Run and classify every turn difference |
|5g rule mining |Prepared two-seed bounded pilot/full manifests; completeness metadata fix staged |Size labels, reject incomplete positions, mine/classify findings |
| Horizon-honest tie-break5c2 |Mandatory leaf_tiebreak_check.py12×1000×2=24K/deck, transferred to root |Pending after correctness/quality/cost gates; default8/unwon9; no pass claimed |
| Regression tiers |Rows in all3tiers, accepted GT pending |Root-owned all-tier acceptance and sharedlanding |

The authoritative PRIMARY Curses list and this worktree remain byte-identical (SHA25630daf61cb700971cb883166c3d507000ab590ae37e64946429df404d44304ebc). Exact transmute pruning remains ON, Bloodletting amendment OFF, wipe clocks N4standard/N5two-headed. No source was silently changed to resolve an open USER question.

5e pooling correction: both boolean oracle switches are now staged as per-job HeuristicArm slots (defaults unchanged). The final2800-game queue pools2000quality jobs and800oracle jobs, sharing400baseline games. The earlier serial-arm plan is superseded. The final build will recompile dependent units after this header change; no final-source test pass is claimed before that rebuild.


Final source frozen21:34UTC after the reviewed deferred patch applied. The first480-target build was non-final; the current canonical staged4-worker build1281759 must pass source-before/after hash equality, focused/landwipe/full units, and runtime verification before these bucket/oracle changes are called verified. New per-job SEARCH_ORDER and UNPRUNED overrides allow the5e arms and quality arms in one2800-game pooled queue; earlier serial-oracle plans are superseded. Root owns a combined ready-source freshPGO build BEFORE formal long A/B/cost/miner work, then mandatory Horizon-honest tie-break5c2 AFTER those gates. This is not full learned-value regeneration before a keep table.


Formal horizon correction21:57UTC: shipped Curses defaults to max8 and unwon9; the profile does not override it. The unlaunched2800-game quality/order/unpruned pool,350-game mechanical pool,200-game searched-discard evidence and270-game Curses/Hinata cost pool are all explicitly pinned to max8. Prior12-turn recipes are preserved only as `manifest.max12-diagnostic.UNRUN.json`; none ran or supplies default-shipped evidence. Summary win counts and sentinel metadata now derive from the manifest horizon. Runtime viewer forcing may still use its prescribed longer diagnostic recipe to surface rare choices; it is not a quality average.


Canonical final bucket/oracle build completed22:09:32rc0, with exact source-before/after SHA2567cda1682f97ad69f22700b5f61e72570a2933fc2cf7cda0f1c6a17b525ddc0ea (599files). Unit/scenario/runtime results remain pending; pre-unit binary/source identities are captured and must match aftertests before certification. This build success is not a formal quality/landing pass.


Final-source focused tests nowPASS: Curses67/67 (3512assertions), landwipe62/62 (8227), started22:12:04 from the guarded canonical build. Full mtg-test and final scenario/runtime gates remain running/queued; do not inherit the old full-suite count.

Final-source full unit verification completed22:21:38UTC: **5794/5794 tests,4103335/4103335 assertions PASS**. Focused Curses67/67 and landwipe62/62 also passed. At22:22:17 all5binary SHA256s were rechecked unchanged, and the599-file source fingerprint still exactly matched both compilation and pre-unit captures (`7cda1682f97ad69f22700b5f61e72570a2933fc2cf7cda0f1c6a17b525ddc0ea`). Evidence is under `$S/FINAL_UNITS.{DONE,BIN.before.sha256,BIN.after.sha256,SOURCE.after.json,IDENTITY.PASS.json}`. This permits a tested WIP source checkpoint for root's combined candidate/freshPGO; it does **not** certify pending scenarios, runtime spine, formal quality/cost/oracle/miner,5c2 or acceptedGT.
