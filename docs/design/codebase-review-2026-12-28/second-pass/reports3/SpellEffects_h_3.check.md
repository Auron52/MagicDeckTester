# Check of SpellEffects_h_3x.md and SpellEffects_h_3y.md

Read-only check against the snapshot. Lines are `src/core/SpellEffects.h` unless a file is named (TS = TurnSolver.cpp, GE = GameEngine.cpp,
DP = DecisionProviders.cpp, MP = ManaPayment.cpp). Nothing was compiled, run or timed. All 14 "x" and 13 "y" findings were read against the code.
None is refuted outright. Ten need a correction; **3x-8 is the one that would have added a bug if followed as written.**

## Corrections that change what to do

**3x-8 (hand-written leaves): do NOT call `SacrificePermanentAt` for the noncreature sites.**
- `SacrificePermanentAt` (24122) always calls `OnCreatureDies` (19673), which calls `FireCreatureDiesWatchers` (13006) without testing that the dead card was a creature.
  A sacrificed Saproling Burst, Slumber or Lotus Bloom would then trigger "a creature died: gain 1 life" (Daxos).
- The code says so itself: comment at 64995 ("routing an enchantment through it would be a separate bug") and 49262-49267.
- The right helper exists: `SacrificeSourceAsCost` (49268). It detaches attachments and fires the sacrifice and leave triggers for a noncreature. Before using it, add
  what it lacks: the unearth replacement and the pending death damage. The fading site already fires the leave trigger (36114), so do not fire it twice.
- `SacrificeSagaAt` (65000) is one more site with the same gap.
- A cleaner root fix: test `dead_card.IsCreature()` in front of the call in `OnCreatureDies`. Latent today: Daxos is only in Critter Lifegain.
- Reach is latent for every row. Sacrifice watcher (Slaughter-Priest): Minotaur only. Ravenous Chupacabra: Melira Pod only, which has no Massacre Wurm.

**3x-3 (madness): stop early through a parameter, not inside `MadnessOptionsNow` for everyone.**
- TS:49111 also calls `MadnessOptionsNow` (null payer) and needs the full list, to order and locate the covers. Only the call at 31074 may stop at the first.
- The saving exists only when a card has several costs or convoke arms. In Vampires that is mainly Markov Baron.

**3x-7 and 3y-10 (draw helper): one change, reported twice; and digests move.**
- Both list 32185, 32206, 32235 and 33016. Pick one helper. `TrickDraw` (39164) draws a batch; `DrawCardsLogged` (35797) draws one by one and stops at an empty library.
- 3x-7 says "logs gain lines". The comment in `TrickDraw` says `LogDraw` feeds the play digest, so digests of the affected decks change once (3y-10 has this right). Win turns do not.
- Yusri's loop (32175) must keep flipping after a failed draw. 33007 needs to know whether a card was drawn, for its stamp.
- I checked the outside loggers. The hand comparison at GE:2478-2502 covers draw spells and enter-draws only, so these sites are really unlogged.

**3y-4 (`AddManaCosts`): confirmed for hybrid pips; two statements are wrong.**
- "It only makes a cost look harder" is false for snow. `snow_pips` is a restriction (`Card.h:301-313`), so losing it makes a cost look EASIER. That is an over-credit in an estimate.
- Phyrexian and two-or-colour choices are resolved when actions are listed (`Card.h:270-296`), and `Card.h` says the payer never sees them. Losing them is mostly harmless.
- `CertAddCost` (DP 63147) is flat on purpose: `CertExoticCost` guards every call. Leave it out of the six.
- Already half covered: merged-refactor line 220 says "adding or scaling costs drops hybrid pips in several copies". File this as the main site of that item.
- Calls counted: 46.

**3x-14 (split two functions): one claim does not hold.**
- 35017-35023 does not repeat what `ChooseSacOutletVictimIndex` returns. That function (29008) returns -1 whenever no human chooser is installed, so the loop IS the autonomous path. Do not delete it.
- The other parts stand. The two suspend loops match, except that the first also sets `t_suspend_arrival_ctx`.

**3y-2 (doubler lever): confirmed as deletable; one site is missing.**
- `GameEngine.cpp:2093-2107` also reads the lever and has its own fallback on `dbl_defer_n`. It belongs in the change.
- Keep `dbl_defer_n` itself: the exact path uses it as the run length (40153-40169, `GameState.h:2237`).
- `analysis-Morph.md:1164-1193` confirms default ON, a correctness fix, a finished A/B (1,000 games, 0 slower; two-headed 1 slower in 300). It is not waiting for a user decision.

**3y-5 (mana source test): the pattern is real; the split is wider than stated.**
- My own pattern search finds 35 sites: SE.h 11, SpellEffects.cpp 4, DP 7, TS 6, MP 4, AIEngine.cpp 2, KeepModel.cpp 1.
- The `IsLand()` form is not only in the five refloat copies (42780, 42814, 42957, 43054, 54477). It is also at DP 13209, 13313, 20850, 27909, 49358, 54436, 76258, MP 1827 and TS 54516.
  So 14 of 35 use the wide form. Each needs a look before one helper replaces them.

**3y-3 (legend rule): confirmed; the cost is smaller than the title.**
- Strings and vectors are built only for permanents that ARE legendary and ours (38620-38630). A board with no legend pays only the scan. "At every combat" is true only for decks with legends on the board.
- The two duplicate tests agree. Put the exit after `EnforceWorldRule` and keep the `g_legend_keep_asked` reset (38675).
- `LegendKeepPick` (12354) takes a `std::string`, so grouping by `InternedName` also needs that signature, or a conversion only for real duplicates.

**3y-11 (land-mana bonuses): confirmed.** The double walk runs only when `deck_has_land_tap_bonus` is set. Point 3 needs care: with no memo bound there is no stored list
to refer to, so a `const&` return needs caller storage. A small "total only" reader is simpler for `LandAuraBonus`.

**3y-12 (small deletions): confirmed, one row corrected.** In `ScaledManaCreatureCount` the second search (42260-42272) is also reached when a source IS given but has no chosen
or printed type. Reuse the first result only when `source == nullptr`; the loop itself stays, so about -3 lines, not -10.
`MTG_REFLOAT_STATS` is named only in two design documents; no script or test uses it.

## Confirmed, with notes

| Id | Result | Note |
|---|---|---|
| 3x-1 | confirmed | Gods: 4 Grave-Troll, 4 Stinkweed Imp, 1 Klothys. Identical branches are real. Value is medium until counted: later searches may already share results through the state key. The label strings are built on every first main of a board with Klothys (35989). |
| 3x-2 | confirmed | `EotFaceUpPayAll` pays in a fixed order and stops at the first failure, so the subset skip is exact. It saves only where a smaller subset fails. 4 Den Protectors in Morph. |
| 3x-4 | confirmed | The named helpers have no deck test. Already-gated neighbours: Shrines, exchange, gods. Value low to medium until profiled. |
| 3x-5 | confirmed | `NoteEchoCover` has no gate; the twin at 36486 has one. No test reads the counters. |
| 3x-6 | confirmed | Latent: no current list holds The Mycotyrant. DP 68171, 68257 and 68264 read the same estimate. |
| 3x-9 | confirmed | `ApplyRadMill` fires no entry trigger. The two Phenax branches match `MillPlayerLibrary` outside owned-card (Triple Triad) games. |
| 3x-10 | confirmed | `source` is discarded at 31043. A scope object for the pay flag already exists for `true` (`CreatureAbilityPayScope`, 56454); generalise it instead of adding one. |
| 3x-11 | confirmed | Spot-checked: 31242, 31284, 36082, 36145, 37745, 37756, 31350/31386, 35326, 37015, 35769, 37418/38064. |
| 3x-12 | confirmed | Yusri's literals and the Boros Charm lookup and 4 damage read. |
| 3x-13 | confirmed | All 12 rows read. |
| 3y-1 | confirmed | Self is absent from the order at 9 life or less (42529), a human pick outside the order is rejected (42601), the search varies own creatures only (TS 53235). It is an engine rule, not a provider prune. The rule dates from 2026-06/07; I found no ruling in the Hinata or Soulfire documents. Ask the user before changing autonomous play; the human list can be fixed now. |
| 3y-6 | confirmed | Animating sets only `is_animated` (TS 97431). Latent: Mutavault is in Kithkin and Slivers, Three Tree City in Goblins and Merfolk Turns. |
| 3y-7 | confirmed | The human list at 18425 has no token test, and `ApplyBlink` pushes a permanent with `is_token` false. Displacer with a token target still not traced. |
| 3y-8 | confirmed | `dmgev::SbaCheckpoint` tests players only. The unarmed branch also skips `RecordNoncombatDamageToPlayer`, which 22245-22258 calls. |
| 3y-9 | confirmed | 42749-42761: no token test, no death event, no detaching. `ResolveExileAllModes` loops over `state.players` only; Panglacial Ramp is the one deck with the card. |
| 3y-13 | confirmed | All rows read. The rule numbers are right: world rule 704.5k, unattached Aura 704.5m. |

## Overlap with the merged pages
- 3x-8 and 3y-9 extend merged-bugs section "One leaves-the-battlefield helper" (lines 25 and 273). Add the creature test above to that item.
- 3x-7 and 3y-10 extend merged-bugs line 251. 3y-4 extends merged-refactor line 220. 3x-4 touches merged-refactor line 253 (deck trait table).
- The rest are not in the merged pages by name search.

## Not checked
- Speed of anything; whether Klothys or Morph duplicates are already absorbed by the search tables; each of the roughly 40 hand-written cost sums in 3y-4; the exact line savings.
