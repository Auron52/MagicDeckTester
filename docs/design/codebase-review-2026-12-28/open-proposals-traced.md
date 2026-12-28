# Cyclone proposals and payment cast-order proposals (a)-(e), traced

Traced 2026-12-28 by reading code, documents and git history only. Nothing was run, so every measurement below is quoted from
an earlier document. Card behaviour was read from `src/cards/data/cards.json`.

Average win turn: negative = faster. "d3" and "d5" are the search depths. "se" is the standard error.
"Ledger" = `docs/design/analysis-Unpredictable Cyclone.md`.

## Result

| Status | Cyclone | Payment (a)-(e) |
|---|---:|---:|
| Answered (by you, or by a standing rule of yours) | 5 | 0 |
| Superseded | 5 | 0 |
| Still needs measurement, so not a question yet | 2 | 5 |
| Genuine open question | 4 | 0 |

## The open questions

**1. Remand on your own spells (Cyclone).** With Remand in hand you can cast Ponder, Remand it back to hand and draw a card.
Today the deck may do this only with spells of mana value 1. Should it stay at 1, go higher, or never happen?
- Your idea, 2026-10-27: *"We may want to try allowing remands on other cheaper spells. (say on something MV 1) It isn't great, but
  sometimes replacing the card may be good enough, kind of like a cycle."* (ledger ~2404)
- **Recommendation: keep 1.** Higher limits measured slower and cost more search. "Never" looked slightly faster, but that gain
  vanished when the search could not see the cards after a shuffle. Details: item 13.

**2. Long-Term Plans fetching Seething Song (Cyclone).** Should Long-Term Plans be allowed to fetch Seething Song when we can
draw it back off the top?
- Your idea, 2026-10-27: *"Maybe even consider Seething Song if we have a way to pull it off the top."* (ledger ~376)
- **Recommendation: drop it.** It changed 2 of 200 games, one each way. Details: item 14.

**3. Three Cyclone limits that were switched on without a recorded approval from you.** Do you want to keep them?
- Brainstorm / Brainsurge consider at most two put-backs: the least useful cards, or an Eldrazi set-up.
- Ponder considers two choices: keep the best order, or shuffle.
- Curator of Mysteries' scry follows a rule and is not searched.
- **Recommendation: keep all three.** The rules are yours, and the package measured faster at both depths. Details: item 15.

**4. Three readings of your Cyclone rules (low priority).** Are these what you meant?
- "Missing pieces" means at least two turns away from going off.
- When going off next turn with two Eldrazi in hand, only one is set up on the library.
- For the cycling rule, a "spare" blue mana is a blue source left after this turn's casts and the cheapest put-back cantrip in
  hand. "Enough mana" means reaching {3}{R}{R} by turn 3 with red not short.
- **Recommendation: keep all three as built.** Details: item 16.

---

## Set 1: Cyclone

Code lines are in `src/ai/DecisionProviders.cpp` unless another file is named.

### Answered

**1. The drafted cast order, its use on draw turns, and ledger Q63 / Q64**
- **In play:** a fixed order: Long-Term Plans, Ponder, Brainstorm, Brainsurge, Remand, Seething Song, Unpredictable Cyclone, cyclers,
  Eldrazi. Q64 asked whether a hard-cast Curator should go before Seething Song.
- **Code:** `MTG_CYCLONE_CAST_ORDER` 51610 and `_ORDER_DRAW_TURNS` 51615, with the `CO_REV_*` test switches at 51652-51657. All off.
- **Measured:** d3 +0.060 (se 0.023), d5 -0.010 (ledger Q63). A later run gave +0.030 / -0.010. Both Q64 positions gave
  +0.010 / 0.000 (`cyclone-completion-review.md`).
- **Ruling:** `cyclone-cast-order.md:79`: **CLOSED as superseded (USER 2026-11-17, "Sounds good")**; "the drafted order is not
  adopted (measured worse at d3, clairvoyance)". The closing commit (3c60e91b1) names only the document's question B, but the text
  covers the whole draft.
- **Next:** close Q63 and Q64 and delete the code. Ledger Q63/Q64, the comment at 51604 and `cyclone-branches-and-next-steps.md`
  section 4 still show them as open.

**2. Ponder before Brainstorm on turn 2**
- **In play:** with one blue mana on turn 2 and both cards in hand, cast Ponder and save Brainstorm.
- **Code:** turn 1 is on (51520), with the related demotion rule (51552). The two turn-2 versions are off (51525, 51536).
- **Measured:** the turn-1 version was adopted 2026-11-18, 16 turns faster in total over 10,000 pairs. The turn-2 versions were 5 and 8
  turns slower.
- **Ruling, 2026-11-17:** *"I'll want whichever gets the best results."* (`handoff-mana-chain-to-claude-2026-11-17.md:5834`)
- **Next:** delete the turn-2 versions.

**3. Discard buckets, and shedding a second Eldrazi after Remand**
- **In play:** at cleanup, discard by your bucket list, letting Remand go before the second Eldrazi.
- **Code:** both on (52318, 52281). The comment at 52318 still says "PENDING the USER's adoption".
- **Measured:** d3 -0.180 (se 0.076), d5 -0.040 (se 0.038).
- **Ruling:** your own design. `cyclone-discard-buckets.md` records: "The coordinator relayed it to the USER, and adoption stands
  unless the USER objects." I found no objection, and no explicit yes.
- **Next:** correct the comment. Delete the variants and tell you: two never changed a game (52276, 52286), one failed at d5 with +0.060
  (52323), and one had no effect (52291).

**4. Which cycler to cycle first**
- **In play:** with Curator ({U}) and Street Wraith (2 life) in hand, which one to cycle.
- **Code:** `MTG_CYCLONE_CYCLE_ORDER` 50125, off. The main cycling rule, `CYCLER_RULE` (50082), is on.
- **Ruling, 2026-10-29:** *"Okay, then the other order is probably also fine. Realistically the order and what spells you cast are kind
  of different things anyway"* (`cyclone-cast-order.md:132`). You accepted the second draft, but it still ships off.
- **Measured:** only together with the rejected cast order. It changed no win turn in 300 pairs.
- **Next (agent work):** measure it alone at today's settings, then switch it on or report why not.

**5. Ledger Q54: skip a plan whose Brainstorm puts back the card it meant to cast next**
- **In play:** the plan is Seething Song, Brainstorm, Ponder, cycle Curator, and Brainstorm puts Ponder back. The switch treats this as
  the same plan without Ponder. It is not: the smaller plan can tap the Island that Curator's cycling needed.
- **Code:** `MTG_PB_STRAND_FOLD`, `src/ai/TurnSolver.cpp:38731-38756`, off.
- **Measured:** 613 of about 297,000 compared pairs played out differently.
- **Ruling:** your standing rule of 2026-10-06, *"I won't accept a lossy solution"* (CLAUDE.md).
- **Next:** delete it and tell you. Another document uses "Q54" for an unrelated Kitty cache item.

### Superseded

| # | Proposal | Default, code | Measured | Replaced by |
|---|---|---|---|---|
| 6 | One fixed put-back for Brainstorm / Brainsurge (Q33): `PUTBACK_RULE`, `PUTBACK_SINGLE` | off, 50730 / 50735 | -0.105 d3, -0.110 d5 at first; later +0.020 d5 | The two-choice put-back (item 15) |
| 7 | One fixed keep-or-shuffle for Ponder: `PONDER_KEEPSHUFFLE` | off, 50740 | +0.010 d3 | The two-choice Ponder (item 15) |
| 8 | Put back a card you could not cast before redrawing it (Q44 part 1, Q52): `PUTBACK_USABLE`. Also `PB_PLAIN_RANK`, a test handle | off, 50769 / 50802 | +0.015 / +0.045 | An agent's idea; the refined form is inside the "least useful" rule. Delete and tell you, but keep `CycUsableBeforeRedraw` |
| 9 | Search which lands pay a cycling cost (Q61): `MTG_CYCLE_SEED_PAY_SPLIT` | off, `ManaPayment.cpp:9802` | +0.055 / +0.050, 15% more search | Your rule of 2026-12-16 (below) |
| 10 | Count cyclers as early plays in the opening-hand check (QC1) | not built | 0.63 turns faster on 70 selected hands with a creature cycler | Probably the deck's own keep table, added 2026-11-05. I did not check that the old check is never reached |

Item 9: *"In general, my rule is that we should not be branching on mana. Handling any complexity this brings is the mana solver's
job."* The line Q61 found, two Cyclones from three Mountains and four Islands, is still a real gap. It belongs to the mana solver.

### Still needs measurement

**11. What to keep when putting cards back (QP3)**
- **In play:** Brainstorm on turn 1 with few lands. The last land you need counts as spare if later draws should find one, and an early
  Myriad Landscape is kept because it becomes two lands.
- **Code:** `KEEP_AMEND` 50808, `KEEP_MYRIAD` 50813. Both off.
- **Origin:** your review of one game (ledger ~1968, QP3 at 2708).
- **Measured:** first run d3 +0.0025 / +0.005, d5 -0.045 / -0.055. Later run -0.0125 / -0.035.
- **Why it is not ready:**
  - **The Myriad test is wrong.** It checks `land_search_activation_sacrifice_self` (50916, 50949, 51058), which `cards.json` also sets
    on Scalding Tarn. With the switch on, a Tarn is treated as a Myriad.
  - The measurements predate the Ponder and Curator limits, the keep table and the value leaf.
- **Next (agent work):** fix the test and measure again. It then becomes your decision.

**12. Different put-back and Ponder choices depending on the hand (QP5)**
- **In play:** with no Cyclone, put back junk and always shuffle with Ponder. When ready to go off, consider only set-up put-backs.
- **Code:** `CANTRIP_SITUATIONAL` 50818, off.
- **Your idea:** *"if we have no Cyclone we need to be aggressive about searching for it."* (ledger ~1668)
- **Measured:** slower, +0.048 / +0.020, then +0.010 / +0.025.
- **Next (agent work):** the slower games were classified and an amendment sketched (keep both put-back choices when ready), but it was
  never built. Your rule is that an order of yours that measures worse comes back with a fix, so the amended version is owed first.

### Genuine open questions: details

**13. Remand limit (Q47).** `REMAND_MAX_MV` 50339, default 1. `REMAND_INERT` 50365, off, also allows Remand on Toxic Deluge.
400 games at d3 and 200 at d5, compared with a limit of 1 (ledger ~1040-1091):

| Limit | d3 | d5 | Search work |
|---|---:|---:|---|
| Never | -0.0125 | -0.0100 | 5-8% less |
| 2 | +0.0075 | +0.0100 | 2-3% more |
| 3 | +0.0150 | +0.0350 | 4-5% more |
| 3, plus Toxic Deluge | +0.0100 | +0.0200 | 4-6% more |

Only the d5 result for a limit of 3 is larger than twice its standard error. "Never" is a reasonable alternative if you prefer less
search.

**14. Long-Term Plans targets (Q35).** `LTP_SONG` 50442 and `LTP_ULAMOG` 50437, both off. On 200 d3 games, Seething Song gave 0.000 with
one game slower and one faster. Ulamog changed nothing. Neither was measured at d5. The Ulamog version was an agent's idea, so it can be
deleted without a decision from you.

**15. The three limits.** `PB_PLANS` 50785, `PONDER_PLANS` 50790, `SEED_PLANS` 50795. All on since commit f3a77cdd9 (2026-10-31).
- **Your design:** *"We either choose the least useful from the discard heuristic or we set it up with Eldrazi."* (ledger ~1803)
- **What is missing:** `cyclone-completion-review.md:170-186` says you authorized the put-back limit only if it was no slower at each
  depth. Alone it was +0.005 at d5, so it failed. The same document calls the other settings user-owned. The next commit turned on all
  three, and I found no approval in the documents or commit messages I read.
- **In favour:** the package measured 4 turns faster in total over 800 d3 games and 6 over 200 d5 games. It brought the deck to 2.26x
  Hinata, inside the cost limit of that time (`cyclone-branches-and-next-steps.md:21-26`). The keep table and value leaf were built on
  it, so reversing it would mean reconsidering both.

**16. The readings.** Ledger Q43 (2592) and QP1 (2696) ask you to confirm them. I found no answer. All are live today.

---

## Set 2: payment cast-order proposals (a)-(e)

**Where they come from.** They are defined only in `logs/payer-strands/report.md`, section 1 (2026-12-27; also on branch
`origin/wip/payer-strands-20261227`). No page under `docs/design` described them.

**What they are.** A census found 27 flagged lines where the chosen spells could not all be paid for in the engine's order, but could
in another order, so a spell was dropped. **Nobody has measured whether any of these cost a turn.**

**Why they are not questions yet.** You have already ruled on the principle. On keeping the cast order unless it cannot pay for
everything, you said *"it really is just for the 'fail to pay' case"* and *"If we have mana for all of them, then there is no need to
change the order"* (`analysis-Pirates.md:240`). That fallback is on (`MTG_PAYABLE_ORDER`). What is left is agent work: find why it
misses these cases, extend it, and measure.

There is a recent precedent. Shrines had the same problem with Serra's Sanctum. `MTG_GROWING_LAND_ORDER` (`TurnSolver.cpp:17794`, on since
2026-12-28) fixed it by using the nearest order that pays. No approved order changed, and none of 128 held-out games moved.

The normal ranks below are in `GenericProvider::CastOrderRank` (`DecisionProviders.cpp:10835-11045`); a lower rank is cast earlier. The
fallback is in `src/ai/ManaPayment.cpp:7721-7990` and `8148-8207`.

| | Change in play | Example | Today | Flagged lines |
|---|---|---|---|---:|
| (a) | Cast the creatures a mana creature counts before tapping it | Priest of Titania in play, two Elves in hand: pay for the Elves with lands, then tap Priest for two more. Overgrown Battlement does the same with defenders | A creature that grows an untapped, usable one already goes ahead of other creatures (rank 9, not 10). I found no fallback case for it | 12 |
| (b) | Cast the cost reducer first | Urza's Incubator before the Beasts it makes {2} cheaper; Memory Crystal before a spell with buyback | Both get the general noncreature rank (20), after creatures | 4 |
| (c) | Cast the mana amplifier first | Gauntlet of Power (black) before other black spells, so each basic Swamp taps for two | Rank 20, after creatures. No fallback case found | 6 |
| (d) | Cast the ritual first | Mountain plus four lands, two of them Islands: Seething Song first leaves two lands and {R}{R}{R}{R}{R}, enough for Curator. Curator first leaves one land, and Song is dropped | Curator (10) goes before Song (15). The fallback already covers rituals, so this miss is unexplained | 4 |
| (e) | Cast the X spell after the hasty mana creatures | Concordant Crossroads in play: cast the mana Elves, tap them, then cast Genesis Wave for a larger X | Genesis Wave (20) already follows creatures (10) in the general order, so this miss is unexplained | 1 |

**Existing rulings and evidence for each**
- **(a)** For Elves you have stated the intent. 2026-08-20, quoted in the code at 11000: *"play every elf we can [without] tapping scaling
  dorks ... then play every elf remaining with scaled mana"*. 2026-12-06 (`analysis-Elves.md` ~857): *"we may want to play more scaling
  elves before we run out of mana."* I found no ruling for defenders in Walls.
- **(b)** For Beasts, an experimental rank casting Incubator first did not recover the one game it was tried on, and was removed
  (`analysis-Beasts.md:257`). In a Dragons case the fallback did put Incubator first (`dragons-incubator-drop-2026-11-18.md`), so the
  Beasts miss needs its own explanation. I found no ruling for Memory Crystal.
- **(c)** I found no cast-order ruling. Your Shades comments on Gauntlet are about which cards to keep.
- **(d)** Your reviewed Cyclone draft had Song before Curator, but that draft is closed (item 1). It does not settle this case.
- **(e)** Your Elves list puts Genesis Wave after the creatures. That list is off for the Elves deck because some slower games did not
  recover (`analysis-Elves.md` ~1102).

**What would make one a question.** If the extended fallback measures worse for a deck, or if someone wants to change the normal order
even when everything can be paid for, that is your decision.

---

## Corrections to the review documents

1. **`providers.md:149`** says several Cyclone cantrip proposals are waiting for you. Most are answered or superseded. Four questions
   remain, and two proposals need more work first.
2. **`mana.md:239`** says (a)-(e) are "already waiting for you" and that "no payment change here will fix" them. No effect on play was
   measured, and extending the existing fallback is the likely fix. `line-payer-plan-2026-12-24.md:46-49` also expects its step 2 to
   remove this kind of drop.
3. **`README.md` (~104)** says both sets still need tracing. This page does that.
4. **`second-pass/merged-dead-code.md:362`** lists Q54 as your decision. Your completeness rule settles it. Its recommendation to delete
   is right.
5. **`second-pass/merged-dead-code.md:338`** groups the Cyclone put-back and keep proposals as one question. Put-back is superseded, and
   keep has the Scalding Tarn bug.
6. **`second-pass/reports/DecisionProviders_cpp_4.md`** has a "do not delete without asking" list that is too broad, as its own check
   file says. The turn-2 Ponder versions and the bucket variants are settled.

`merged-dead-code.md:251`, which says the cast order was closed on 2026-11-17, is correct.

## Not checked

- Why the fallback misses each flagged line in (a)-(e). That needs engine runs.
- Conversations that were never written into the repository. "No approval found" means none in the documents and commits I read.
