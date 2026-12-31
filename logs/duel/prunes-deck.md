# prunes-deck: the USER's 12-31 evening prune rulings, items 7-11 (Merfolk, Stompy, ranking, Midrange Burn)

Branch `wip/prunes-deck` off `origin/wip/ctl-int13i` (240fc0995b). Inference only: no build, no unit-test run, no replay.
The changed translation units were syntax-checked with `g++ -fsyntax-only` (`logs/duel/prunes-deck-syntax.sh`, flags from
int13i-heldup's compile_commands.json): MerfolkDuel, StompyDuel, MidrangeBurnDuel, DuelProviders, SpellEffects and test_prunes_deck all pass with 0 errors and 0 warnings. The parent's combined build (int13j) runs `test/unit/test_prunes_deck.cpp`.

Every rule is a PROVIDER restriction or order. The engine stays heuristic-free. The search still branches over what
remains, and nothing touches "do nothing" or human play (each call site checks HumanPlayActive / MenuCtx::human / the
unpruned gate). Items 7-10 are LOSSY: each has its own lever, DEFAULT OFF, and a per-job heurarm slot so one pooled batch
can A/B them. Item 11 is the USER's own play rule: DEFAULT ON, with an escape lever.

| item | lever (heurarm slot) | default | where |
|---|---|---|---|
| 7 Vial windows | `MTG_DUEL_VIAL_WINDOWS` (`DUEL_VIAL_WINDOWS`) | OFF | `src/ai/duel/DeckPrunes.h` (rules), `MerfolkDuel.{h,cpp}` (opt-in) |
| 8 Stompy tutor shortlist | `MTG_DUEL_STOMPY_TUTOR_SHORTLIST` | OFF | `DeckPrunes.h` `StompyTutorShortlist`, `StompyDuel::TutorCandidates` |
| 9 permanent ranking | `MTG_DUEL_PERM_RANK` | OFF | `DeckPrunes.h` `PermanentRankKey` / `ComboWithinLandReach`, `DuelProviders.cpp` Terastodon |
| 10 Burn must-kill | `MTG_DUEL_MBURN_MUSTKILL` | OFF | `DeckPrunes.h` `BurnMustKillName`; new hook in `DecisionProvider.h`, applied in `FixedBurnCandidates` (`SpellEffects.h`) |
| 11 Burn T1 land | `MTG_DUEL_MBURN_T1_MOUNTAIN` | **ON** | `DeckPrunes.h` `FirstLandOffered`, `MidrangeBurnDuel::LandPlayOffered` / `GreedyLandHonoursOffer` |

## Item 7: Aether Vial windows by purpose (Merfolk)

USER (verbatim): "We should also do our own attack phase for surprise pumps if we have a lord or equivalent. But overall
the choice should be generally fixed except for responding to what the opponent does. So, if the creature helps with ETB
value we should do it then. If it helps with the attack or blocking we should do it in our or their attack phase. If it
doesn't help until our next turn then wait until the end of the opponents turn. I would reuse the rules we already have
for adding counters for the most part. Maybe a few tweaks if needed."

**What existed.** On our own turn a Vial put is a main-phase `ActivateVial` action in either main (TurnSolver
CollectActions). At our after-blockers step, `opresp::ActivePuts` offers lord puts only. On the opponent's turn
(`opresp::PutOptions`): after attackers any creature (a flash blocker); after blockers a lord only; at the end step any
creature; after a cast only when the spell threatens the Vial, or a Cosi's Trickster against a searching spell. Also the
Vial -> Hexcatcher counter. The forecasts model none of the instant windows (duel-vial-instant-speed.md section 5), so the
main-phase search sees a held creature as "stuck in hand" and puts it in main (set10: Merfolk-Stompy seq 33 and 57/65,
EE-Merfolk theme D).

**Classification (cards.json params, `deckprune::VialPutPurpose`; read through `CardRolesOf`, below).**

| Vial level | card | params that decide | purpose | windows under the lever |
|---|---|---|---|---|
| 1 | Tide Shaper | kicker only (a put never kicks), `self_pump_if_opponent_island` | NextTurn | opponent's end step |
| 1 | Kumena's Speaker | `self_pump_if_other_subtype_or_land` | NextTurn | opponent's end step |
| 1 | Cosi's Trickster | none (shuffle trigger) | NextTurn | opponent's end step; vs a searching spell (unchanged) |
| 2 | Silvergill Adept | `etb_self_draw` | Etb | our main (either) |
| 2 | Phantasmal Image | `enter_as_copy_of_creature` | Etb | our main; at the end step only as a copy of a non-ETB creature (a lord) |
| 2 | Lord of Atlantis, Master of the Pearl Trident | `subtypes_affected` + `lord_grants_evasion` Islandwalk | Combat | both attack phases, the opponent's end step; our pre-combat main while the defender controls an Island and we hold an untapped, non-sick Merfolk |
| 2 | Merfolk Mistbinder, Vodalian Hexcatcher | `subtypes_affected` (lord) | Combat | both attack phases, the opponent's end step |

Every creature stays puttable after the opponent attacks (a flash blocker is a response to the attack), and the after-cast
threat and shuffle puts are unchanged ("respond to removal/counters as now").

**The rules.**
* Own main (`MerfolkDuel::CollectedActionAllowed`, via `RestrictsCollectedActions`): an ActivateVial survives only for an
  Etb creature, or pre-combat for a hasty creature or a landwalk lord whose walk is live (the walk must exist BEFORE
  blocks, so an after-blockers put cannot do that job). Applied only while `g_search_candidate_enum` is set: the
  beyond-horizon playout models no instant window, so it keeps its main-phase put as the stand-in (the permitted greedy).
  Without this, every leaf would see lords stranded in hand and the search would prefer hard-casting them.
* Opponent's end step (`MerfolkDuel::DuelResponseMenu`): drops the Etb puts (Silvergill, an Image copying Silvergill, a
  declined-copy Image). The put is identified from opresp's label (`deckprune::ParseVialPutLabel`; the format is pinned by
  the unit test). An unknown face is kept.
* Tick-up: the shared `WantVialCharge` is REUSED unchanged. It holds the counter while a creature at the current level is
  in hand, whichever window that creature waits for, and climbs otherwise. No tweak needed.

**Expected effect on set10.** Merfolk-Stompy seq 33 (Vial cast main 1: the Vial itself is a cast, not a put, so it is
unchanged; that is X-1's business). Merfolk-Stompy 57/65 (Lord held with the Vial on 2, hard-cast later): the lever
does not add a window. It removes the main-phase put that competes with the end-step put. Whether the end step then
offers the Lord depends on the "options=1" puzzle the reviewer left unexplained (the window offered pass only). That is
the first repro for the combined build to check. Cyclone-Merfolk seq 36-38 (Silvergill vialed in main + Speaker): Silvergill
stays a main put; a Speaker would move to the end step.

**Repro (combined build).** `S10__Merfolk__Stompy__00` (manifest in build/scratch/duel/set10), `MTG_DUEL_VIAL_WINDOWS=1`,
stop after r5: no `vial:` entry for a lord / Speaker in Merfolk's main-phase plans; at Stompy's r4 end step the
`[duel-resp]` window lists `Aether Vial -> Lord of Atlantis`.

## Item 8: Stompy tutor shortlist

USER (verbatim, 12-31): "Altisaur is just generally good against creatures and should be considered there. It is not
useful if they don't have significant creature value on their board. Terastodon should also be considered if it stops the
opponent from going off. So for example, you might even consider it against Cyclone destroying their lands so they cannot
land Cyclone at all."

Tutors in `decks/Stompy Surprise`: Natural Order (`tutor_to_battlefield_single`) and Worldly Tutor (`tutor_to_top`).
Turntimber Symbiosis and Call of the Wild are top-of-library diggers, not tutors, and are untouched.

`StompyDuel::TutorCandidates` = the deck's existing contender list (earliest-lethal ranking, top 3 threats, the refill
body vs exile removal, ST3's contest) followed by `deckprune::StompyTutorShortlist`:
* **Craterhoof** (`etb_team_pump_per_creature`) is kept only when lethal: attackers' power + attackers x X + 5 + X >=
  opponent life, X = our creatures + 1. Natural Order counts this turn's untapped, non-sick attackers. Worldly Tutor counts
  every creature (the Hoof comes later). Blockers are ignored, which is optimistic, so the rule errs toward keeping it.
* **Hornet Queen** (`etb_self_creates_tokens` >= 2) is kept when the opponent shows a flyer, or we are on defence
  (opponent power >= half our life, or > our power with >= 3), or a team pump waits in hand (the existing goldfish rule).
* **Apex Altisaur** (`etb_fight_up_to_one_opp_creature`) is kept against "significant creature value": >= 2 opposing
  creatures, or their total power + toughness >= 8.
* **Terastodon** (`etb_destroy_own_noncreature_max`) is kept when the opponent controls a lock / combo piece, an Aura (EE's
  Utopia Sprawl / Wild Growth on a land counts), or an owner-declared T1+ threat (a charged Vial). It is also kept when
  `ComboWithinLandReach`: a printed combo piece is not on the battlefield and the opponent's lands + 2 >= its mana value.
  Unpredictable Cyclone is MV 5, so 3+ lands qualify.
* A conditional card whose condition holds is ADDED if the contender list left it out. Every other card the contender list
  offered stays, since no condition can rule it out. At least two targets survive (refilled in contender order). A
  one-name list (the USER-approved robust-lethal collapse) is untouched.

Set10: Cyclone-Stompy seq 25-26 (NO -> Ghalta -> Terastodon on both Cyclone lands) is the USER's example. The lever makes
Terastodon a direct NO target there. EE-Stompy R2 (Worldly Tutor for Vaultborn) and R3 (NO -> Terastodon on the doubly
Wild-Growthed Temple Garden) stay offered (EE has exile removal; the Auras keep Terastodon). Cyclone-Stompy seq 23-24
(Worldly -> Elderscale vs Emrakul) is unaffected (no condition).

Note: the shortlist also changes what the beyond-horizon playout picks. The playout takes the FRONT of the
`TutorCandidates` list, so with the lever on a non-lethal Hoof that used to lead the list is cut, and the playout fetches
the next kept name instead. That is intended (same rule in and beyond the window), but the A/B measures both effects together.

## Item 9: the shared permanent ranking (design + Terastodon use)

USER (verbatim): "Yes, that is probably the case. As I mentioned before we need a good ranking here of the opponents and
our permanents so we should work on that."

**Design (`deckprune::PermanentRankKey`).** One key per permanent, larger = more valuable to remove, read from the
remover's state (public information):
1. **Owner-declared tier** (the E1 `ThreatTier` interface via `OpponentProfile::threat_owner`): EE's lock tiers (the
   live-combo Opalescence at 5xT), Merfolk's lords / charged Vial / Island-maker. A deck that declares nothing falls to 2.
2. **Role class**: lock / combo piece or a linked exile holding our card (6) > other nonland noncreature (5) > a land
   with an Aura, or a bounceland (4) > land Aura (3) > nonbasic land (2) > basic (1). These are the classes Terastodon's
   order already had (`TeraOrderScore`), now under one key.
3. **Tie-break** inside a class: mana yield, colour breadth, mana value, untapped.
Our own permanents keep Terastodon's own-victim class order (`TeraOwnVictimClass`: plain Forests first; boosted / fixing
lands and engines last), and the own count stays searched ("our own lands only when that's the point").

**The card-role interface (coordinator note: the per-card classification table on wip/prunes-ee).** Every rule here asks
its card facts through `deckprune::CardRolesOf(def)`, which returns `CardRoles {lord, etb_value, combat, haste, mana,
lock_or_combo}`. A table plugs in with `deckprune::SetCardRoleTable(bool (*)(const std::string& name, CardRoles& out))`,
set once at startup. Returning false for an unknown card falls back to the card-data derivation. When the table lands,
extend `CardRoles` with its fields (cost reduction, removal / counter kinds, punisher tags) and point the lookup at it.
The Vial purposes and the tutor roles then come from the table without touching a rule.

**Terastodon use (`MTG_DUEL_PERM_RANK`).** `TeraOpposingOrder` sorts by `PermanentRankKey`. `TeraMenuPrune` marks a
nonland permanent its owner declares T1+ as clearly worth an Elephant (+1, like a lock piece). While the combo is within
land reach, an opposing land is never collapsed out (-1 -> 0, searched). Without the latter, the default-ON
MTG_DUEL_TERA_PRUNE removes basic Islands from a Terastodon menu against a developing Cyclone on 4+ lands, and the
USER's Cyclone example would be unreachable even with the tutor fetching Terastodon. Planned consumers (not wired): O-Ring,
Force of Vigor and Parallax Wave target orders, which read `DuelBase::ThreatKey` today (the same layer 1).

## Item 10: Midrange Burn targets (must-kill list)

USER (verbatim): "That kind of makes sense, though some of your examples are dubious. Hitting a creature like Curator
rather than face is usually a very bad idea. It's a different story if casting Searing Blaze, though. There we need a
target and may take advantage of a poor target to get the face damage through."

New hook pair `DecisionProvider::RestrictsFixedBurnCreatureTargets` / `FixedBurnCreatureTargetAdmitted`, appended at the
end of the class. It is applied in `FixedBurnCandidates` to single-target "any target" burn on our own turn (Bolt, Chain
Lightning, Skewer, Rift Bolt, Magma Jet, Fireblast): a pin at an OPPOSING CREATURE survives only when admitted. Face and
planeswalkers stay (face is first in the list already). Searing Blaze (Multi) and creature-only burns are not touched.
Not applied to: the opponent's-turn instant burn menus (those already allow a creature only when the damage kills it
now), Grim Lavamancer's ability, or Chandra's -3. The proposed list is below (question 1). Set10: MBurn-Merfolk seq 63
(Bolt on Master) and MBurn-Stompy seq 81 (Chain on Archdruid) and 24 (Skewer on the lone Llanowar) stay. Chandra-vs-creature
lines are not affected.

## Item 11: Burn's turn-1 land

USER (verbatim): "For a turn 1 land I would always play mountain over a land like Fiery Islet unless I need the other
colour. (we don't in burn)"

`deckprune::FirstLandOffered`: on our FIRST land drop (we control no land), a nonbasic land is not offered while the hand
holds a basic, unless it makes a colour that a nonland card in hand needs and no basic in hand makes. The searched land
menu (`LandPlayOffered`) and the beyond-horizon greedy drop (`GreedyLandHonoursOffer`) both honour it. It never strands a
drop: an Islet-only hand still plays the Islet. DEFAULT ON. `MTG_DUEL_MBURN_T1_MOUNTAIN=0` restores every land. The
LTP_LAND ruling (Cyclone's Long-Term Plans) does not interact with it (different deck, different decision). Set10:
Cyclone-MBurn seq 4-8 and EE-MBurn already played the Mountain. The rule removes a 5.7M-unit T1 decision of the set9
kind (duel-heuristic-prunes.md, 12-31 proposals).

## A/B plan (items 7-10; item 11 is ruled)

Per the 12-22 prune rule: a held-out A/B on the decks a lever touches, plus a large-budget check that the removed lines
are not the games' best.
1. **One pooled batch** (`mtg --batch`, the set10 manifest shape, fresh seeds disjoint from set8-set10). Each job carries
   its arm through the heurarm slots, with all four arms OFF/ON per deal:
   * item 7: Merfolk vs {EE, Stompy, Cyclone, MBurn}, both seats;
   * item 8 + item 9 together (they share the Cyclone/EE Terastodon case) and separately: Stompy vs {EE, Cyclone,
     Merfolk, MBurn};
   * item 10: MBurn vs {Stompy, Merfolk, EE, Burn mirror, Cyclone}.
   About 40 deals per pairing per arm (sized to see +-10 points of win% at the duel's variance; widen where it is close).
   The metric is WIN PROBABILITY (USER 12-26), paired per deal, plus per-decision CPU from `[duel-turn] cpu_ms` (the
   speed goal: median 5-10 s, never > 60 s).
2. **Large-budget check**: every deal the arm LOSES and the baseline wins is replayed at a large budget (DPE in 1v1 /
   b0 with the lever off and on) to see whether the removed line was the winner. A removed winner a non-clairvoyant
   player would play is a defect to root-cause (the prune is wrong, or the opponent misplays in response). Confirm any
   loss on a second seed set before calling it real (USER 12-22 cautions).
3. The verdicts go to the USER with the numbers. No agent adopts a default.

## USER questions

1. **Midrange Burn must-kill list** (item 10). Built behind `MTG_DUEL_MBURN_MUSTKILL` with this list. Please confirm or
   edit it per opponent:
   * Stompy: **Elvish Archdruid**, **Priest of Titania** (the mana engines behind T3 Natural Order / Hoof). Plus, my
     addition: **a 1-mana elf (Llanowar / Fyndhorn / Elvish Mystic) while it is Stompy's ONLY mana creature and Stompy
     has <= 2 lands** (set10 MBurn-Stompy seq 24, the r2 Skewer on the lone Llanowar, which the reviewer called "the
     textbook elf kill").
   * Merfolk: **Lord of Atlantis, Master of the Pearl Trident, Merfolk Mistbinder, Vodalian Hexcatcher** (each pumps
     every other Merfolk; Hexcatcher also taxes our burn), and a **Phantasmal Image copying one of them**. Not Silvergill,
     Speaker, Tide Shaper or Trickster.
   * EE: an **animated Parallax Wave** (the exile lock; 4/4 under Opalescence, so it needs 4 damage) and an **animated
     Enchantress's Presence** (the draw engine, 3/3).
   * Burn mirror: **Grim Lavamancer** (repeatable 2 damage). Not Swiftspear; the Incinerator is 6/6.
   * Cyclone: **none**. Curator of Mysteries is your "very bad idea" example, Street Wraith cycles, and the Eldrazi can't
     die to burn.
   * The list does not require the damage to kill (a plan can aim two burn spells at one lord). Should it?
2. **Vial: lords at the opponent's end step** (item 7). I also offer a lord at the opponent's end step, not only in the
   attack phases. Otherwise a Merfolk with no attacker, facing a deck that never attacks (Cyclone), would never Vial a lord
   in. Default taken: offered.
3. **Vial: Silvergill / ETB creatures at the opponent's end step** (item 7). Your "if the creature helps with ETB value we
   should do it then" reads as "in our main", so the end-step Silvergill put is dropped. An end-step Silvergill draws before
   our turn and untaps ready to attack, which is often at least as good. Default taken: dropped (the literal reading).
4. **Vial: islandwalk lords in main 1** (item 7). A lord vialed after blockers cannot make anyone unblockable, so an
   islandwalk lord stays puttable pre-combat while the defender has an Island and we have an attacker. Default taken: allowed.
5. **Altisaur's "significant creature value"** (item 8): >= 2 opposing creatures, or total power + toughness >= 8. Default
   taken: that threshold.
6. **Hornet Queen "on defence"** (item 8): opponent's board power >= half our life, or > ours (with >= 3). Default taken.
7. **Terastodon "stops them going off"** (items 8 and 9): their combo piece (the owner's lock / combo list) is not down
   and their lands are within two drops of its mana value. Default taken.
