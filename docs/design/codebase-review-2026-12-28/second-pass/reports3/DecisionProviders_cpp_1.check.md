# Check of DecisionProviders_cpp_1x.md and DecisionProviders_cpp_1y.md

Everything below was read or counted in the snapshot; nothing was built or run. `DP` = `src/ai/DecisionProviders.cpp`, `SE.h` = `src/core/SpellEffects.h`,
`TS` = `src/ai/TurnSolver.cpp`. The snapshot has no `decks/`, so deck lists were read from the primary checkout.

**Result.** No finding is refuted. 1x-1, 1x-2 and 1x-3 are real bugs, and 1x-3 is worse than reported. Twelve findings need a correction before
anyone acts on them. No finding is already in `merged-*.md`: the three bugs belong to its pattern 1, but their sites are not in its table.

## Corrections that change what to do

**1x-1 (burn scry): confirmed, two corrections.**
- "Offers only Mountain on top" holds for the choice that keeps both cards. Keeping Bolt alone is still offered. What is lost at every budget is Bolt first, Mountain second.
- `MTG_BURN_SCRY_FIRM` was not turned off for a budgeted result. `creature-burn-codex-handoff.md` (15:20 UTC update) calls it "genuinely lossy": seeds 251 and 436
  stayed T6 at depth 8 with no budget. After the fix `x.lands` is larger, so the land half (DP 3363) sends lands away MORE often. A new measurement is unlikely to save it. Under the
  completeness rule those two games decide: replay just them, and delete FIRM if they still lose.

**1x-3 (Stuffy Doll): confirmed, and worse than stated.** The part marked INFERRED is true.
- `GrantCovers` (`DamageReflection.h:206`) returns false when `!q.card.IsCreature()`, so a bare hand card never counts as granted.
- `CardHasSubtype` (SE.h:13766) reads only the card's own subtypes, so the test at DP 4058 also fails.
- Spiteful Sliver has no printed reflection of its own (cards.json: only `grants_reflect_to_subtype`). So a Spiteful Sliver in hand, a 4-of in the deck, is never seen as a reflector at all.
- Boros Reckoner, Screaming Nemesis and Mogg Maniac in hand are seen, but with printed power 0 instead of 3, 3 and 1.
- The proposed `probe.card = d->card` plus the subtype read from `d->card` fixes all of it.

**1x-7 (shared ranking code): the fix as written has a trap.** `LandfallCounterTargetOrder` is virtual (`DecisionProvider.h:1444`). If `DiesCountersTargetOrder` calls it, a provider that
overrides the landfall order would silently change the dies-trigger order. Call a shared non-virtual helper from both.

**1x-8 (second legend): the two board loops are not the same test.** DP 4938-4939 also requires `PermanentIsLegendary(p)`; DP 4950 does not. One shared `copy` pointer must keep that extra test for the
fold. The library walk also stops at the first card that is not `watch_free`, and never starts unless the card is `dup_legend_inert`. The saving is therefore small.

**1x-11 (Ardenn): right on the rules, unreachable today.** The only list with Ardenn is Colossus Hammer. It has no Lightning Greaves and no Aura. Lowest priority.

**1y-1 (Karoo bounce cut to three): confirmed, and the USER's words are on record.** `test/unit/test_burn_scry.cpp:3-4` quotes: "I don't like widths period ... My preference is to fully open it up
and prune with a heuristic as needed."
- **The suggested census cannot answer the question.** `bouncestats::Record` is called with `cands.size()` after the cut (`SpellEffects.cpp:3657`), so it never sees more than three. A counter before DP 9531 is needed.
- The recorded table (`karoo-tap-in-response.md`, candidate-count distribution) gives an upper bound: width 3 was 1.8% of real bounces and 13.6% inside the search. That mixes "exactly three" with "cut to three".
- `MTG_UNPRUNE=karoobounce` is not a clean comparison either, because it lifts every other rule too.
- Part (b) holds: the replay fold (DP 9507) tests only `hand_land`, never the remaining land drops.

**1y-3 (attack decision): confirmed, but not byte-identical with a single "first reason".**
- The source counts run only for untapped, 0-power mana creatures that can tap, under the collapsed main (gates at DP 10278-10294), not "for each creature".
- `DorkAtkContestedKindBase` tests the mana hold and the provider hold separately from why `AttackWith` said no. A creature refused earlier (the ping hold at DP 10570, or `dmgrx::AttackHeld`
  at 10576) can still be counted as held today. With a first-reason verdict it would not be. Return a set of reasons, or keep those two cases apart.
- A mana-held creature also needs `ShouldAttackWith` (DP 10740), which the reason alone does not give.
- Part (a), the shared mana count, is safe as written.

**1y-6 (levers): `MTG_ET_FINISHER_VALUE` does have a recorded A/B.** `analysis-Extra Turns.md`, section "missing finisher and Lens lines (2026-11-07)", does not name the flag, which is why the count missed it.
On 10,000 held depth-0 games: 6.2552 with it, 6.9413 without. The switch can go on that evidence. For the other four I also found no record. The first two rows of the table are confirmed.

**1y-9 (largest X only): the open question is answered.** Nothing lowers X later. I read every `chosen_x` assignment in TS; the only later change is `FillScaledXTrick` (TS 31872), which
RAISES it. So the comment at DP 11097 is right: a plan with the {X} spell and a second spell the leftover mana cannot pay is not offered.
- **Reach is smaller than it looks.** Drain, Ballista-type and draw spells have the full range or their own hook. Libation has X = 0 plus Mirrorwing's own rule. Genesis Wave has an Elves override.
  What is left is mainly Comet Storm (Firebreathing, Storage Lands), Fall of the Titans (Storage Lands), Icy Blast and Distorting Wake (Hinata), and Genesis Wave in Landfall and Selesnya Lifegain.
- Six providers override the hook, not seven (Hinata, Prevent Damage, Mirrorwing, Hydras, Panglacial Ramp, Elves).
- It is a documented provider prune, so opening it is a play change with an A/B, one deck at a time.

**1y-12 (vigilance): confirmed, with a cost note.** `CreatureHasVigilance` scans the battlefield when the creature lacks the keyword. At DP 10282 the test runs before the cheap "is it a 0-power mana
creature" gates, so move it below them. DP 26900 also says "never hold it back", so it is the same intent.

**1y-13 (Modern Auras ties): only one tie is real.** The main deck list has every Aura and every land named in the two functions. No unlisted card can reach the defaults. Forest against Plains is the whole
finding, one line plus the USER's choice.

## Verdicts

| Finding | Verdict | What was checked |
|---|---|---|
| 1x-1 | corrected | All six sites, `MakePlaceholder`, `ScryTopForPlayer`, the order prune at SE.h:61974, the test helper |
| 1x-2 | confirmed | DP 6101-6117, the USER ranking in the header, the test at 323-326. `HandHasLand` sits in an anonymous namespace (DP 6635-7055); move it as advised |
| 1x-3 | corrected | Worse than reported, see above |
| 1x-4 | corrected | The three test helpers do copy the definition card. But `DeckLoader::MakePlaceholder` is PRIVATE (`DeckLoader.h:20-25`), so a test cannot call it: make it public, or build the card with `m_name` and `RehashName()`. It sets no card number either |
| 1x-5 | confirmed | `land_value` and the policy text; the four pairs are in the Landfall list. Evolving Wilds and Terramorphic Expanse tie as well |
| 1x-6 | unclear | A matter of taste; size and double ordering not re-measured |
| 1x-7 | corrected | Virtual-call trap |
| 1x-8 | corrected | The two loops differ |
| 1x-9 | confirmed | Every row of the table read, except the A/B note for 6266, which rests on 1x-10 |
| 1x-10 | confirmed | Flag off, ledger numbers as quoted (+4, -18, -6), root cause still owed |
| 1x-11 | corrected | Unreachable in today's lists |
| 1y-1 | corrected | The census cannot measure it |
| 1y-2 | confirmed | All six comments read. `MTG_NO_DORK_TAP_LAST` appears once in the snapshot |
| 1y-3 | corrected | Reason set, not first reason |
| 1y-4 | confirmed | The loops are identical, including the gates |
| 1y-5 | confirmed | The hold set does not depend on `p`; `Combat.cpp:155-161` collects attackers before tapping any, so one result per declaration is sound |
| 1y-6 | corrected | One A/B record exists |
| 1y-7 | confirmed | 15 flags counted between 14168 and 14542, all default true; the six named in tests match |
| 1y-8 | confirmed | DP 11173 against 11221. Only Five Colour holds these cards. `DecisionProvider.h:2489` still says "else nothing" for the first rule and is stale too |
| 1y-9 | corrected | Open question answered |
| 1y-10 | confirmed | The mixed `?:` does copy the vector; one such site in `src/`; the two counters always equal `src_cnt` |
| 1y-11 | confirmed | Constants, repeated tests and the state copy at DP 10017 |
| 1y-12 | corrected | Cost note |
| 1y-13 | corrected | One real tie |
| 1y-14 | confirmed | Items at 9533, 11955/12001, 11137, 14822 and 10319 read. The bounce string-key and dork-release items are judgement, not defects |

## Not checked
How much play moves for any fix, run time of anything, and git history for the Extra Turns switches (the search was too slow on the busy machine and was stopped).
