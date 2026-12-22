# Duel review set 1: cast orders -- findings (2026-12-21)

Worktree `.claude/worktrees/duel-castorder`, branch `wip/duel-castorder` (base origin/feature/control-mode c40293560).
Cast order is USER-owned: everything below is a DRAFT plus measurements. Nothing is adopted. The draft runs only under
the duel switch `"a_ee_cast": "draft"` (`duelhook::t_ee_cast_draft`). With the switch off, the generic order runs
unchanged, byte for byte. Goldfish, control and mulligan threads always run with it off.

## Task 1: Enchanted Evening full order

### Commits
- `2f30049bd` first version (superseded).
- `c66d4fc9a` the USER's final fixed order (the table below): ranges for Idyllic Tutor and Presence, a battlefield
  Sterling Grove's tutor at position 8.
- `dd32c88a6` **a Grove CAST this turn also tutors at position 8**: the gap the parent asked me to close. Also: the
  Presence-range tests, the Grove test, and the lock-mana probe marked `may_fail`.

### The final EE table (USER, "final as last sent")
| pos | item | how it is realised |
|---|---|---|
| 1 | Land drop | the engine's land-first execution |
| 2 | Idyllic Tutor | rank 20; range {20, 44, 54, 64}: falls behind whichever of 4-6 pays for it |
| 3 | Enchantress's Presence | rank 30; range {30, 46, 56, 66}: falls behind Sprawl / Growth / Exploration when their mana or extra land pays for it |
| 4 | Utopia Sprawl | 40 |
| 5 | Wild Growth | 50 |
| 6 | Exploration | 60 |
| 7 | Sterling Grove (cast) | 70 |
| 8 | Sterling Grove: tutor (sacrifice) | 80, both for a Grove already out and for a Grove cast at 7 in the same line |
| 9 | Oblivion Ring | 90 |
| 10 | Parallax Wave (cast) | 100 |
| 11 | Enchanted Evening | 110 |
| 12 | Force of Vigor (hard cast) | 120 |
| 13 | Calming Verse | 130 |
| 14 | Opalescence | 140 |
| 15 | Parallax Wave: exile | 150 (label; Wave activations trail every cast) |
Unlisted cards rank after the list. Ties between unlisted cards are broken by name (`CastOrderTotalByName`).
Opaque sets are rank-sorted too (`OrderOpaqueCastsByRank`).

### Position 8 for a Grove cast this turn (closed)
USER: *"Grove in hand and immediately sacrificing it is a real play."* `EmitGroveHandLeads` (TurnSolver.cpp) emits
the Grove's LEAD tutor for each distinct Grove name in HAND as a hand-source activation:
- It is emitted only in the decision space and only under the draft switch. Elsewhere the pre-cast pass would run it
  before its own cast.
- It carries `needs_cast_mask` bit 0, and `chosen_x = 1`, with one variant per tutor candidate.
- `ApplySacTutorTopLeadActs` re-resolves the source by name (`ResolveHandSourceActivation`).
- `PlaceSacTutorTopLeads` puts the tutor at rank 80, right after the Grove's cast at 70. Both worlds use the same
  code path.
- Subset rule 6d is an identity fold: it drops any selection that carries the lead without the Grove cast. It is in
  both the slow and fast filters, plus the `vamp_outlet` scan.

The existing Grove-count admit prune (`cast + ours - sac >= 2`) already counts the hand lead as a sacrifice.

Unit test "a Grove cast this turn tutors at position 8": Presence is out, and the hand holds Grove + Opalescence.
In both worlds, the Grove's cast draws the old top, the Grove is sacrificed, and Opalescence's Presence draw takes the
tutored Enchanted Evening. With the switch off, no such plan exists.

**Seen in real play:** CO_draft__stompy__34 r3: Temple Garden, Sterling Grove (Presence draws Wild Growth), Grove
sacrificed (Parallax Wave to the top), Exploration, and Presence draws Parallax Wave. This deal is a draft-arm WIN
(generic lost it, round 5). In the final 320-game scan, 29 draft-arm mains cast a Grove and sacrificed it in the same main, against 20
in the generic arm.

### Presence-range tests (USER-required; switch ON; all pass in both worlds)
1. **Ideal end.** Four untapped lands, land already played, hand Presence + Wild Growth. Result: Presence first, and
   Wild Growth draws a card. Both orders are affordable with four lands, so this is the case where the ideal end
   applies. With three lands only the fallback order can pay for both (case 2).
2. **Fallback.** Two Forests + a Plains, hand Presence + Wild Growth (and the same with Utopia Sprawl). Result: the
   Aura goes first, Presence is paid off its mana, and nothing is drawn.
3. **Exploration.** Three lands, land already played, hand Exploration + Presence + Forest.
   - When the extra land is needed, the searched plan is `[Exploration]`. The extra drop and Presence come in the
     breakpoint continuation (site 10's extra-drop route): Exploration, then the Forest, then Presence. Nothing is
     drawn.
   - When it is not needed (a fourth land), the searched plan is `[Exploration; Presence]`. It executes Presence
     first, then Exploration (which draws), then the extra Forest.
   - **How the line is realised:** Exploration's extra drop is never inside the main plan's ladder projection. It is
     played at the site-10 continuation, so the "Exploration first" fallback comes from the search splitting the
     plan, not from the range ladder. The executor half of this test runs the AI's own uncommitted main phase. A
     single committed plan carries no continuation for the executor to replay.

**Seen in real play (step 5):** 15 draft-arm mains cast Presence and then a land Aura or Exploration, with Presence's
draw (7 in the generic arm). Examples:
- CO_draft__merfolk__17 r3: Temple Garden, Presence, Exploration, draw Parallax Wave.
- CO_draft__cyclone__34 r3: Presence, Exploration, draw Idyllic Tutor.
- CO_draft__stompy__33 r5: Presence, Wild Growth, draw Enchanted Evening.

### Land under the lock
Under Enchanted Evening + Opalescence, a land played from hand is a 0/0 enchantment creature. It dies to the SBA
before it can tap. This is covered by `test_enchanted_evening_lock1` and by the test "a land played from hand dies"
(the primitive, plus no searched line casts Exploration off that land, in both worlds). The land-drop handling is
unchanged on this branch. The land-hold prune P1 is measured separately.

### Lock mana
This is the probe only. Floating mana belongs to wip/duel-ee-lockmana. Setup: Opalescence out, nine lands, hand
Enchanted Evening + Calming Verse, switch on.
- **With an opposing enchantment** (Exploration on their side): the {Evening, Verse} plan is offered and executes
  in both worlds. Verse is paid, the opposing board is destroyed, and Evening + Opalescence stay.
- **With no opposing enchantment** (only Llanowar Elves): the plan is **not offered**. Before Evening, nothing on
  their side is an enchantment, and after Evening their whole board is. So the Calming Verse keep fold, or the
  enumeration-time target check, withdraws Verse because of the pre-Evening board. The test is kept as
  `doctest::may_fail()` with this note, for the lock-mana owner.

### A/B: generic vs draft (FINAL, 320/320 games, 160 pairs)
Shape: EE is side A, and the arms differ ONLY in `duel.a_ee_cast` (`generic` / `draft`). Deal i uses EE seed
8200001+e / game_index e (e = 300+i), and opponent seed 8100001+i / game_index i. K8 on both sides, a 100 ms turn
budget, a 30 ms response budget, and max 15 turns. Binary `build/scratch/duel/castorder/bin/mtg.co` (src tree
c4bc2120ad7e = `dd32c88a6`). 314 games ran in the pooled batch; the last 6 ran on the box with
`same_seed_inflight 0`. Budgets are deterministic work units, so every divergence below is caused by the switch, not
by run noise.

| opponent | n paired | EE wins generic | EE wins draft | delta | flips +EE/-EE | identical EE games | CPU draft/generic (EE side) |
|---|---|---|---|---|---|---|---|
| Stompy Surprise | 40 | 11 (27.5%) | 10 (25.0%) | -1 | 1/2 | 24/40 | 0.950 |
| Merfolk | 40 | 9 (22.5%) | 11 (27.5%) | +2 | 3/1 | 23/40 | 1.063 |
| Unpredictable Cyclone | 40 | 32 (80.0%) | 31 (77.5%) | -1 | 2/3 | 17/40 | 1.147 |
| Burn | 40 | 11 (27.5%) | 9 (22.5%) | -2 | 0/2 | 24/40 | 1.028 |
| all | 160 | 63 | 61 | -2 (-1.25pp, 95% CI [-5.84, +3.34]) | 6/8 | | 1.052 |

The difference is noise-sized: the CI spans 0, and the flips split 6 to 8.

Reproduce: `python3 build/scratch/duel/castorder/compare.py build/scratch/duel/castorder/ab`. The analysis scripts
are copied to `logs/duel/cast-order/analysis/` (`firstdiff.py`, `turndiff.py`, `setdelta.py`, `setcases.py`,
`grovepair.py`, `idle.py`, `steps.py`, `scan.py`).

### Where the order acts at all: every first-differing EE turn
`turndiff.py` walks each pair from the first turn and stops at the first turn whose start state differs (A's hand,
A's battlefield, both lives, B's battlefield). For each turn reached from an IDENTICAL state in both arms, it
classifies EE's actions:

| class | turns | games won, draft / generic |
|---|---|---|
| same actions | 544 | |
| **sequence only** (same cards, different order: the order's direct effect) | 7 (6 + 1 with a land difference) | 7 / 7 |
| different cast set | 52 | 25 / 26 |
| land or fetch choice only | 9 | 4 / 4 |

- **The order's own decisions changed no result.** The draft re-sequences a turn only 7 times: cyclone 02, cyclone
  21, cyclone 31 (four turns), and burn 01. Examples: Presence before Grove, Exploration before Force of Vigor,
  Grove before O-Ring or Wave, Sprawl before Growth. Both arms win every one of those 7 games.
- **Everything else is indirect.** The draft changes ranks, ranges and tie-breaks, adds the Grove lead options, and
  rank-sorts opaque sets. That changes how the search's 100 ms budget is spent and how it values lines, through the
  beyond-horizon playout and the plan order, so the search picks a different SET of spells or a different land.
  Those games split 29 / 30.

Asymmetries at the diverging turn (`setdelta.py`, `setcases.py`). They are reported as information; none drives the
losses:

| pattern at the first differing turn | draft only | generic only | games won in those pairs, draft / generic |
|---|---|---|---|
| Sterling Grove sacrificed (tutor) | 7 | 1 | 1 / 1 (draft-only cases) |
| Parallax Wave activation (turns; 6 activations) | 4 | 0 | 0 / 0 (all four pairs lost by both arms) |
| arm casts NOTHING while the other casts | 8 | 1 | 3 / 4 |

- **Grove: the position-8 hand-source lead puts "cast Grove and tutor now" into the root plan menu.** Same-main Grove
  cast + sacrifice happened in 29 draft mains vs 20 generic. On the 12 deals where the draft did it more often, the
  draft won 3 and the generic won 5. On the 4 deals where the generic did it more often, the draft won 3 and the
  generic won 2. These counts are small and not significant.
- **Draft passes on turn 1 with a one-mana mana piece in hand: 5 cases from 4 distinct EE hands.** On the play, the
  draft played a land and cast nothing, where the generic cast it:
  - merfolk 05 / burn 05 (the same EE hand): Plains vs Forest, Exploration, Plains.
  - burn 14: Foothills uncracked vs crack, Exploration, extra land.
  - cyclone 33: Plains vs Forest, Utopia Sprawl.
  - cyclone 17: Foothills uncracked vs Temple Garden, Wild Growth.

  **It is a valuation, not an infeasible plan.** The same EE hand as cyclone 17 (deal e=317) casts Temple Garden +
  Wild Growth in the draft arm against Stompy (stompy 17). None of the five games flipped (draft 2 wins, generic 2).
  The likely route is the beyond-horizon playout, which now follows the draft ranks: Idyllic Tutor 20 and Presence
  30 come ahead of Sprawl 40, Growth 50 and Exploration 60, against the generic's 5 / 5 / 20. This is NOT proven:
  confirming it needs a playout-order counterfactual. Merfolk 05 shows one side effect of holding the Exploration:
  it was pitched to Force of Vigor at the end step.

### The 8 draft-LOSES flips, past the first divergence
| flip | first divergence | what decided the game | class |
|---|---|---|---|
| stompy 02 (gen r7 W / draft r4 L) | r2: draft cracks Heath, casts Grove, and **sacrifices it at once** (Opalescence to the top). Generic casts Grove and holds it. | r3: the draft draws Opalescence instead of Idyllic Tutor, then casts Opalescence over Parallax Wave (4 mana, one or the other) with Call of the Wild + Craterhoof in B's hand. r4: 19 damage, dead. The generic draws Tutor, plays Presence, Grove-tutors on r3, and Waves on r4. | **rule-enabled option, then a search choice.** The Grove lead at 8 (`dd32c88a6`) made "tutor now" a root option. Nothing was cast after the tutor, so the order sequenced nothing; the generic reaches the same line via re-solve (it does so in merfolk 02 r2). The decisive error is the r3 Opalescence-over-Wave defence choice. The same rule WINS stompy 34 (tutor Wave, then Exploration draws it). |
| stompy 17 (r10 W / r3 L) | r1 land: draft Temple Garden untapped (2 life) + Wild Growth; generic cracks Foothills + Wild Growth | The fetch shuffles the library, so every later draw differs. The draft dies r3 to a fast Stompy draw while its r3 Grove/Exploration line draws Parallax Wave too late. | **churn** (land choice + shuffle) |
| merfolk 02 (r7 W / r4 L) | r1 fetch target: draft Temple Garden (2 life), generic Forest | r2: draft casts Presence, generic casts Grove + immediate tutor. r3: draft casts Grove + tutor (Presence draws a second Wave) instead of Parallax Wave. Dead r4 to Merfolk. | **churn** (fetch target, then set choices; the generic itself did the same Grove + immediate tutor on r2) |
| cyclone 04 (r6 W / r6 L) | r1 land: draft cracks Foothills, generic plays Forest (both Sprawl) | The fetch shuffles; different draws and Idyllic targets follow. | **churn** |
| cyclone 32 (r9 W / r8 L) | r3: the draft does nothing (holds Foothills, Forest, O-Ring; B has no nonland permanent). Generic plays Foothills and O-Rings its OWN Utopia Sprawl. | The games drift apart from there: Evening on r4 in both, then different draws and tempo. | **churn** (set choice; the draft's hold is not plainly worse) |
| cyclone 35 (r9 W / r5 L) | r2 land: draft Plains, generic Forest | r3: the draft plays Foothills uncracked and does not cast Parallax Wave (castable with the crack); the generic plays Garden + Wave. | **churn** (land choice, then set choice) |
| burn 03 (r7 W / r7 L) | r2 fetch target: draft Plains, generic Temple Garden (the draft saves 2 life) | r3/r4 land timing differs. r4: the draft casts two Groves and tutors Enchanted Evening; the generic tutors Opalescence. The draft dies r7 at -1 (B at 16); the generic wins r7. | **churn** (fetch target, then Grove tutor target) |
| burn 36 (r8 W / r6 L) | r2: the draft plays Heath, fetches Forest, and casts nothing (O-Ring castable off Sunpetal Grove, Goblin Guide attacking). Generic plays Sunpetal + O-Rings Goblin Guide. | 2-3 damage a turn from Guide; then r4 two Groves + tutor Evening. Dead r6 at 0. | **churn by class, but a clear misplay** (the draft-idle pattern above) |

Mirror check, the 6 draft-WINS flips:
- stompy 34: the same Grove lead rule, this time in the draft's favour.
- merfolk 22: r2 land and fetch sequencing around Presence and Exploration's extra drop.
- merfolk 35: the generic cracked a fetch at the end of B's turn.
- merfolk 37: the draft holds a land and casts Opalescence.
- cyclone 13: the opponent diverges first; B's forecast of A reads A's order.
- cyclone 28: the draft casts Presence with no land, the generic plays a land + Opalescence.

So 5 of the 6 wins are the same churn classes as the losses, and the one rule-enabled flip on each side (stompy 02 /
stompy 34) cancels.

### Verdict: no order sub-rule is implicated in 2+ losses, so there is no amended order
No loss comes from the order SEQUENCING two cards. Every turn where the order re-sequences cards ended in a game both
arms won. One loss (stompy 02) starts with the position-8 Grove lead option. It is offset by a win from the same rule
(stompy 34), and it was decided by a separate defence misjudgment (Opalescence over Parallax Wave facing lethal). The
other 7 losses start with a land, fetch-target or cast-set choice: search churn, mirrored in the wins. **I am not
proposing an amended order.** The USER decides on the current numbers: -1.25pp (95% CI [-5.84, +3.34]), 6/8 flips,
CPU 1.052.

Two observations for whoever works on EE duel play next. Neither is an order rule, so neither changes the order
question:
1. **Turn-1 passes.** The draft arm passed on turn 1 with a castable Exploration / Sprawl / Growth 5 times; the
   generic never did. The suspected cause is the beyond-horizon playout following the draft ranks. A cheap check: the
   draft arm on deals e=305/314/317/333 with the playout using the generic ranks.
2. **Defence misjudgments decide several losses whichever order runs:**
   - stompy 02 r3: Opalescence over Parallax Wave with Craterhoof coming.
   - merfolk 02 r3: Grove + tutor over Parallax Wave against Merfolk.
   - cyclone 35 r3: no Parallax Wave.
   - burn 36 r2: no O-Ring on Goblin Guide.

   These are evaluation issues at the 100 ms turn budget, not cast-order issues.

## Task 2: the four opponent drafts (verbatim from task2-drafts.md; USER review pending)

These are drafts for the USER to review. Cast order is USER-owned. Nothing here is built.
Source tree: `wip/duel-castorder` @ 2f30049bd. Current ranks come from `build/scratch/castorder_reports.txt` and were
checked against `src/ai/DecisionProviders.cpp`. Card text is from `src/cards/data/cards.json`.

USER rulings this follows (2026-12-20): *"For an order I want a full list with one item per position always."* /
*"Exactly, ties are broken my hand order or something that isn't useful. We should do the tie breaking."* / *"We
should include abilities in the list. (like Sterling Groves tutor and Parallax Wave)"*.

### Engine facts these drafts rely on (verified)

- **None of the four duel classes overrides `CastOrderRank`.** `StompyDuel` overrides only `TutorOffersRefillBody`.
  `MerfolkDuel` overrides only `KickedIslandizeTargets`. `CycloneDuel` overrides only `IsLockOrComboPiece`. `BurnDuel`
  overrides only the fixed-burn target axis. So the duel plays each deck's goldfish order.
- **The comparator is `CastOrderLessRanked`** (ManaPayment.cpp:5324). It sorts by rank. On a tie it uses the card name
  only if the provider sets `CastOrderTotalByName`; otherwise mana rituals go cheapest-first, then plan (hand) order. `CastOrderTiesByName`
  is a second name hook; none of these four decks sets it.
- **Opaque sets:** a cast set holding an `OrderingOpaque` card (ManaPayment.cpp:5533: `draw>0`, stages, cascade,
  retrace, ...) is rank-sorted only when `OrderOpaqueCastsByRank()` is true. Otherwise it keeps plan order (AIEngine.cpp
  ~9782).
- **Aether Vial puts (`ActivateVial`) ride the cast sequence** at the rank of the creature they put. This holds in both
  the clean branch (AIEngine.cpp ~9893) and the opaque branch. Other activations (Call of the Wild,
  Myriad Landscape, ...) run in the trailing pass after every cast. Cycling and sac-draw ("dig") are structurally last.
- **Land drop:** played before the casts at depth 0, and SEARCHED (folded into the plan) at depth > 0.

---

### 1. Stompy Surprise (provider `Stompy`)

- Order: **total.** `CastOrderTotalByName` = on (`MTG_STOMPY_ORDER`, default ON). This is the USER-approved order of
  2026-10-14 (docs/design/cast-order-rankings.md §StompySurprise). The four "either location" cards (Worldly
  Tutor, Turntimber Symbiosis, Natural Order, World War Hulk) take their slot from the plan (`ArrangeCastOrder`), and
  the other slot is SEARCHED (`CastOrderingCandidates`, `MTG_STOMPY_ORDER_SEARCH` default ON). Copies of one card with different
  choices are ordered by tutor target, then sacrificed card, then X (`StompyFixedKeyLess`).
- Opaque sets rank-sorted: no override, but **no card in this list is `OrderingOpaque`**: no `draw>0`. Vaultborn's draw is
  `own_creature_enters_draw`. So this does not matter.
- Ties today: **none between different cards.** The three 1-mana elves share rank 300 and have identical text, so they
  break by name.

| pos | item | rank | today | why |
|---|---|---|---|---|
| 1 | Land drop (Forest, or Turntimber, Serpentine Wood: pay 3 life or tapped) | land | same | No cantrip in the deck; mana first. |
| 2 | Elvish Mystic | 300 | name tie-break | 1-mana elf first: Sol Ring can't make {G}, and early elves feed Priest/Archdruid. |
| 3 | Fyndhorn Elves | 300 | name tie-break | Same text as 2. |
| 4 | Llanowar Elves | 300 | name tie-break | Same text as 2. |
| 5 | Sol Ring | 500 | same | {C}{C} funds almost everything after it. |
| 6 | Priest of Titania | 600 | same | Scaling elf, cheapest first, so later elves still get the discount. |
| 7 | Elvish Archdruid | 700 | same | Scaling elf / lord after the cheaper scaler. |
| 8 | Call of the Wild (cast) | 800 | same | Down before the cheat-outs. Its activations come at pos 25. |
| 9 | Turntimber Symbiosis, slot A (current top) | 1200 | same (default) | Look at 7 on the current top. SEARCHED against slot B. |
| 10 | Natural Order, EARLY slot | 1300 | same | Only before a mid Worldly Tutor, so its shuffle comes before the stacked top. SEARCHED against pos 21. |
| 11 | Worldly Tutor, MID slot | 1400 | same | Only when a Turntimber in the plan takes its card. SEARCHED against pos 24. |
| 12 | Turntimber Symbiosis, slot B (after the tutor) | 1500 | same | Consumes the card the tutor stacked. |
| 13 | Vaultborn Tyrant | 1600 | same | Draws off every later power-4+ entry. |
| 14 | Ghalta, Stampede Tyrant | 1700 | same | Puts every creature card in hand onto the battlefield; a put Craterhoof counts the team. |
| 15 | World War Hulk, EARLY slot | 1750 | same | With no Hoof/Ghalta in hand, chapter I frees the biggest body. SEARCHED against pos 22. |
| 16 | Hornet Queen | 1869 | same | Fatties cheapest first; a token maker first at equal cost. |
| 17 | Elderscale Wurm | 1870 | same | Same group. |
| 18 | Apex Altisaur | 1890 | same | Same group. |
| 19 | Worldspine Wurm | 1910 | same | Same group. |
| 20 | Terastodon | 1990 | same | Last of the group. Goldfish: it eats OUR tapped permanents. |
| 21 | Natural Order, LATE slot (default) | 2000 | same | Full board census; the fetch can be the Hoof. |
| 22 | World War Hulk, LATE slot | 2050 | same | A Craterhoof/Ghalta in hand: free it after every body. |
| 23 | Craterhoof Behemoth | 2100 | same | Last body, for maximum pump. |
| 24 | Worldly Tutor, LATE slot (default) | 2400 | same | Feeds next turn's draw, or the Call activations below. |
| 25 | Call of the Wild activation(s), K = 1..3 searched | trailing | same | Trails every cast, so a late Worldly Tutor's card is what it reveals. |

Not in the list: elf / Sol Ring mana abilities (the payment exemption). World War Hulk chapters II and III come after the
draw step on later turns, not in the main phase.

**Duel-role reasoning (vs Enchanted Evening).** The order is already total and matches the role: mana first, tutors
around their consumers, and pump last. EE has no creature removal except Parallax Wave and Oblivion Ring. Calming Verse
under Enchanted Evening hits our whole board. Cast order cannot dodge either, so **I propose no position change.**
Two duel facts bear on the slots:
- **Terastodon** in the duel should destroy EE's lock pieces (Opalescence, Wave, O-Ring, Enchanted Evening). The
  engine param is `etb_destroy_own_noncreature_max` and reads as own-side only. That is a card-model gap, not an
  order issue. Its slot (after Vaultborn, before Natural Order late and Craterhoof) is already right for the duel: a
  creature returned by a destroyed O-Ring or Wave is then Natural Order fodder, Hoof count and a Vaultborn trigger.
- **Apex Altisaur**'s fight is modelled as a no-op. Against Opalescence (EE's enchantments become creatures) the
  fight plus enrage is live removal. This is also a model gap; the slot is unaffected.

**Open questions (Stompy)**
- S1. Two Natural Orders with different targets are ordered by target NAME (Craterhoof < Ghalta), which is the wrong
  way round (stompy2hg gi160, 29 vs 30 trample). `MTG_STOMPY_NO_TARGET_RANK` orders them by the targets' own slots
  and is DEFAULT OFF, unmeasured. This is the tie-breaking the USER asked for. **Default: adopt it (rank by the
  target's slot, then name), measured first.**
- S2. Terastodon / Apex duel modelling (above): should either be implemented for the duel? **Default: flag it; no order
  change.**

---

### 2. Merfolk (provider `Merfolk`)

- Order: **NOT total.** No `CastOrderTotalByName`. Ranks: Silvergill 0 by name, Phantasmal Image 1000 by name
  (`MTG_MERFOLK_CAST_ORDER`, default ON), everything else generic.
- Opaque sets rank-sorted: yes (`OrderOpaqueCastsByRank` = the same flag). But **no card in the list is
  `OrderingOpaque`**: Silvergill and Spreading Seas carry `etb_self_draw`, not `draw`. The provider comment ("Silvergill
  and Spreading Seas draw, making their sets order-opaque") does not match `OrderingOpaque`, so that override looks
  inert. This should be checked.
- **Ties today: 7 creatures share rank 10** (Cosi's Trickster, Kumena's Speaker, Tide Shaper, Lord of Atlantis, Master
  of the Pearl Trident, Merfolk Mistbinder, Vodalian Hexcatcher), and **Aether Vial / Spreading Seas / Sink into
  Stupor share rank 20.** Both groups fall to hand order.

| pos | item | rank | today | why |
|---|---|---|---|---|
| 1 | Land drop (incl. Soporific Springs, Sink into Stupor's land face) | land | same | Nothing draws before it. |
| 2 | Aether Vial put (one per turn), any creature except Phantasmal Image | creature's rank (0/10) | **DIFFERS** (was at the creature's slot) | Free, no mana. A Vial put Silvergill draws first and skips the reveal. An Image put stays at pos 14. |
| 3 | Silvergill Adept | 0 | same | Its reveal needs another Merfolk still in hand. Draw first. |
| 4 | Spreading Seas | 20 (tie) | **DIFFERS** (was after every creature) | Draw first. It also turns an EE land into an Island (islandwalk for both walk lords), and it falls off as an Island on a Utopia Sprawl'd Forest. Before Tide Shaper, so Shaper's land choice sees it. |
| 5 | Sink into Stupor (main-phase cast, permanent mode) | 20 (tie) | **DIFFERS** (was after every creature) | Change the opposing board before committing creatures. A bounced O-Ring or Parallax Wave returns our exiled creature before the lords and Image. |
| 6 | Vodalian Hexcatcher | 10 (tie) | **DIFFERS** (hand order) | First lord: in the duel its tax counter is live as the active side (opresp::Answers). It covers a Force of Vigor pitched on our turn against Vial or Seas. |
| 7 | Lord of Atlantis | 10 (tie) | **DIFFERS** (hand order) | The islandwalk lords before the +1/+1-only lords (evasion against Opalescence blockers); then by name. |
| 8 | Master of the Pearl Trident | 10 (tie) | **DIFFERS** (hand order) | Same as 7. |
| 9 | Merfolk Mistbinder | 10 (tie) | **DIFFERS** (hand order) | +1/+1 lord. |
| 10 | Tide Shaper (kicked or not) | 10 (tie) | **DIFFERS** (hand order) | The 1-drop whose ETB has a choice. After Seas: islandize a land Seas did not take. |
| 11 | Cosi's Trickster | 10 (tie) | **DIFFERS** (hand order) | Plain 1-drop, by name. Its shuffle trigger would be live against EE (Idyllic Tutor, Sterling Grove's tutor), but it is not modelled (`parameters` empty). |
| 12 | Kumena's Speaker | 10 (tie) | **DIFFERS** (hand order) | Plain 1-drop, by name. |
| 13 | Aether Vial (cast) | 20 (tie) | same relative to the creatures | Enters with 0 counters, so nothing this turn reads it. |
| 14 | Phantasmal Image (cast, or a Vial put of it) | 1000 | same | Copies the best creature on the final board. |
| 15 | Waterlogged Grove sac-draw | dig | same | Structurally after every cast in its window. |

Today's effective order: land, Silvergill, then the seven creatures in hand order, then Vial/Seas/Sink in hand order,
then Image, then the dig. Vial puts sit at their creature's slot.

**Duel-role reasoning.** Lords "before attackers" carries no weight inside one main, because lord bonuses are
static and the creatures cast this turn are summoning-sick. The order matters in four places: (1) Silvergill's
reveal; (2) the two draws, which come first; (3) changing EE's board (Sink into Stupor, and Seas or Tide Shaper making an
Island) before deploying; (4) Image last. Among the lords, Hexcatcher goes first for its duel counter. The rest is a
stated rule (evasion, then name) so hand order never decides.

**Open questions (Merfolk)**
- M1. Spreading Seas and Sink into Stupor BEFORE the creatures (draw first / change their board first). **Default:
  yes.** Holding Sink or Hexcatcher for EE's turn is a separate hold-up decision, not cast order.
- M2. Vial put first (pos 2), with an Image put kept last. **Default: yes.**
- M3. Hexcatcher first among the lords for its counter. **Default: yes.** The alternative is all four lords by name.

---

### 3. Unpredictable Cyclone (provider `Cyclone`)

- Order today: **generic.** The drafted order (`MTG_CYCLONE_CAST_ORDER`) is DEFAULT OFF. It was drafted in
  docs/design/cyclone-cast-order.md, and the USER found it "reasonable" on 10-29. Measured (analysis Q63): raw d3
  +0.060 (se 0.023), with the slower games 8/9 clairvoyance; both arms blind gives +0.010 (0.040) d3 and +0.050
  (0.080) d5, which is noise. Q64 still open: the creature cyclers before Seething Song.
- `CastOrderTotalByName`: off today (it is on with the order). `OrderOpaqueCastsByRank`: off
  (`MTG_CYCLONE_ORDER_DRAW_TURNS`, OFF). The USER closed 11-17 that draw turns stay search-ordered.
- **OrderingOpaque cards:** Brainstorm, Ponder, Brainsurge, Remand (`draw>0`). Any set holding one keeps plan
  order. Long-Term Plans, Seething Song, Cyclone and the creatures are not opaque.
- **Ties today: rank 10** holds Curator, Street Wraith, Ulamog CH, Ulamog IG and Emrakul, in hand order, and all of them
  sit before Seething Song (15). **Rank 20** holds Brainstorm, Ponder, Remand, Brainsurge, Long-Term Plans, Toxic Deluge
  and Unpredictable Cyclone, also in hand order.
- List note: Architects of Will (3) and 2 more Long-Term Plans are SIDEBOARD; the main deck has 1 Long-Term Plans.

| pos | item | rank today | today | why |
|---|---|---|---|---|
| 1 | Long-Term Plans | 20 (tie) | **DIFFERS** | Its shuffle would erase a cantrip's setup. Its card lands 3rd from the top, where Ponder sees it and Brainstorm draws it. |
| 2 | Ponder | 20 (tie, opaque) | **DIFFERS** where the set is rank-sorted | Look before you put back. |
| 3 | Brainstorm | 20 (tie, opaque) | **DIFFERS** (same caveat) | The cheap put-back spends {U} first. |
| 4 | Brainsurge | 20 (tie, opaque) | **DIFFERS** (same caveat) | 3 mana stays uncommitted longer. |
| 5 | Remand (self-target, riding a spell) | 20 (tie, opaque) | **DIFFERS** (same caveat) | The dearest draw per card, so last among the draws. |
| 6 | Land drop (a Scalding Tarn cracks on play) | land | **DIFFERS** (today first at d0) | After the draws (draw first). SEARCHED fallback: before the draws when a draw needs its mana, or when a fetch shuffle must come before a SETUP put-back. |
| 7 | Seething Song | 15 | **DIFFERS** (today after every creature) | Red float, so after the {U} draws and before everything it pays for. |
| 8 | Toxic Deluge (duel only) | 20 (tie; `goldfish_inert`, never cast) | **NEW** | After Song (the float pays {2}), before Cyclone and every creature. Under EE's Opalescence our Cyclone is a 5/5 creature, and a creature cast after it is unaffected (CR 611.2c). |
| 9 | Unpredictable Cyclone | 20 (tie) | **DIFFERS** | After Song, which funds it, and before every cycle and payoff. |
| 10 | Curator of Mysteries (hard cast) | 10 (tie) | **DIFFERS** (today before Song) | After the draws (a put-back may keep or bottom it). See Q64 / C2. |
| 11 | Street Wraith (hard cast) | 10 (tie) | **DIFFERS** | Practically never; listed for totality. |
| 12 | Ulamog, the Ceaseless Hunger | 10 (tie) | **DIFFERS** (today before Song) | Payoffs after the Song that funds them. In the duel its cast trigger exiles EE permanents. |
| 13 | Ulamog, the Infinite Gyre | 10 (tie) | **DIFFERS** | Same; mana value order. |
| 14 | Emrakul, the Aeons Torn | 10 (tie) | **DIFFERS** | Same; the extra turn does not depend on position. |
| 15 | Cycle Curator of Mysteries ({U}, while a {U} is spare) | dig | same (CYCLER rule ON) | USER 10-28 rule: keep Street Wraith for Cyclone. |
| 16 | Cycle Street Wraith (2 life) | dig | same | Free walk. |
| 17 | Cycle Xander's Lounge ({3}) | dig | **DIFFERS** (today after Cyclone) | A land cycle draws normally, so it goes after the walks or it would draw the set-up Eldrazi. |
| 18 | Cycle a surplus Unpredictable Cyclone ({2}) | dig | **DIFFERS** | With one Cyclone out it walks to an enchantment and draws nothing. |
| 19 | Myriad Landscape activation ({2}, sac) | trailing | **CHECK** (today in the trailing pass; its order against the cycles is unverified) | It shuffles, so it goes after the walk. Before the walk it would destroy a SETUP top. |

**No Cyclone on the battlefield** (draft 2, USER 10-29 "probably also fine"): pos 15-18 become a surplus Cyclone
cycled BEFORE the other copy is cast, then Xander's Lounge, then Curator, then Street Wraith (kept for the Cyclone).

**Duel-role reasoning.** The ritual goes before the payoff (pos 7 before 9 and 12-14), which fixes the generic order's
stranding shape (a hard-cast Eldrazi ranked ahead of its Song). Cantrips go before the land (pos 1-6), Toxic Deluge
before our own bodies and Cyclone, and Remand is last among the draws. In the duel, Remand, Sink-style counters and
Hexcatcher are live on EE's turn (opresp). Holding Remand up for Opalescence, Wave or Enchanted Evening is a hold-up
decision, not this list. EE can pitch Force of Vigor on our turn against Cyclone, so casting Cyclone and cycling in the
same main (pos 9, then 15+) is already the best this list can do.

**Open questions (Cyclone)**
- C1. Use this full order in the duel (it is the 10-29 draft plus Deluge and Myriad Landscape), given Q63 measured it
  neutral without clairvoyance? **Default: yes.** It is total, and it fixes the Song-after-Eldrazi stranding.
- C2. Q64: hard-cast Curator / Street Wraith after the draws and BEFORE Song (pos 6.5) instead of after Cyclone? The
  one slower game the data names points earlier. **Default: keep after Cyclone until Q64 is measured.**
- C3. Draw turns stay search-ordered (no `OrderOpaqueCastsByRank`), so pos 2-5 apply only to the playout and to
  rank-sorted sets. **Default: keep (USER 11-17).**
- C4. Toxic Deluge: it is `goldfish_inert` and is never cast in the duel until WP13 implements it. Is pos 8 right
  once it is? **Default: yes.**

---

### 4. Burn (provider `Burn`)

- Order: **total.** This is the USER's order (2026-10-14, `MTG_BURN_ORDER` default ON; `CastOrderTotalByName` on).
  Shard Volley joins the burn (`SacLandCastsInOrder`). The land drop has two exceptions: `LandPlanTieKey` in the search and
  `LandDropAfterDrawEngine` at d0. Main-2 rule `MTG_BURN_M2_RULE` (ON).
- Opaque sets rank-sorted: **yes** (`OrderOpaqueCastsByRank`). **OrderingOpaque:** Light Up the Stage (`draw 2`,
  `stages_cards`).
- Ties today: rank 11 (Goblin Guide / Monastery Swiftspear), 22 (Bolt / Shard Volley) and 24 (Blaze / Blood /
  Skullcrack) all **break by name**. Hand order never decides.

| pos | item | rank | today | why |
|---|---|---|---|---|
| 1 | Land drop | land | same | Exceptions: it goes before Searing Blaze for landfall, and it is held past Light Up when the turn pays for Light Up without it (play the exiled land, keep the hand land). |
| 2 | Goblin Guide | 11 | name tie-break | Haste, so it attacks this turn. |
| 3 | Monastery Swiftspear | 11 | name tie-break | Haste; its prowess sees every later spell. |
| 4 | Lightning Bolt | 22 | name tie-break | Burn by mana value, then name. |
| 5 | Shard Volley | 22 | name tie-break | Joins the burn; the USER's hold rule (`HoldsSacLandBurn`) is unchanged. |
| 6 | Searing Blaze | 24 | name tie-break | After the land (landfall 3+3). Needs a target creature that player controls. |
| 7 | Searing Blood | 24 (23 under the Blood-first amendment) | name tie-break | Goes before Blaze only when Blood alone cannot kill its target (`MTG_BURN_BLOOD_FIRST`, ON pending the USER). |
| 8 | Skullcrack | 24 | name tie-break | Burn, by name. |
| 9 | Light Up the Stage | 30 | same | Spectacle {R} after the burn. It pumps Swiftspear. Its exiled cards are cast in the continuation at their own ranks. |
| 10 | Eidolon of the Great Revel | 40 | same | The main's last cast. Any spell after it costs us 2. |

No activated abilities in the deck.

**Duel-role reasoning.** Eidolon is symmetric. It goes last in our turn and then taxes EE's MV<=3 spells on EE's turn:
Utopia Sprawl, Wild Growth, Exploration, Sterling Grove, Enchantress's Presence, Idyllic Tutor and O-Ring. It also hits
us on our later turns, which is a cast/no-cast question for the search, not order. Swiftspear first means prowess counts
every spell. Light Up comes after damage for spectacle. Searing Blaze and Searing Blood need an opposing creature, so
against EE they are live only under Opalescence, which makes EE's non-Aura enchantments creatures. **I propose no
position change.** The order is already total and fits the matchup.

**Open questions (Burn)**
- B1. `MTG_BURN_BLOOD_FIRST`: conditional Searing Blood before Searing Blaze. Shipped ON, pending the USER since
  2026-10-15. **Default: keep ON.**
- B2. Main 2 with spectacle already live, no land entered this turn and no land in hand: Light Up before Searing
  Blaze, so a land it exiles turns on landfall (3+3 instead of 1+1). Today a set holding both sorts Blaze (24) first.
  The line exists only as "Light Up, then a continuation casts Blaze". **Default: propose the conditional; measure it.**
- B3. Duel only, rare: under Opalescence a burn spell that kills an animated O-Ring holding our hasty creature returns
  that creature. Cast it first, so the creature attacks and Swiftspear sees the rest. **Default: no change; it is
  left to the search.**

## T1-pass check (2026-12-21, agent 4)

Question: does the draft's T1 pass (a land, no cast, with a castable Exploration / Utopia Sprawl / Wild Growth) come
from the draft ranks reaching the T1 decision through the beyond-horizon playout?

### The run
- `MTG_EE_DRAFT_PLAYOUT_GENERIC=1` (`06668e87f`) on the 21 draft-arm T1-pass deals (`PG_draft__*`, 4 threads, rc=0).
  **The lever is live:** `[ee-draft-pg] draft reads: in the search window 44,433,455, diverted to generic inside playouts
  249,568,867`.
- Control: `CTL_draft__burn__05` (lever off, new binary) reproduces digest `0dd46536a787ba9d`, the recorded game.
- Turn 1 compared with `ab/out/trace/CO_*` (scripts in `logs/duel/cast-order/analysis/`: `t1agg2.py` rebuilds the K = 8
  aggregate of EE's first main from the trace's `[fd]` lines; the record counts match exactly, e.g. 72/72).

### Result: 4 of the 5 draft-only passes disappear; the 16 shared passes all stay
| deal | CO_draft T1 | PG_draft T1 (playout generic) | CO_generic T1 |
|---|---|---|---|
| burn 05 | Plains | Forest, Exploration, Plains | same as PG |
| merfolk 05 | Plains | Forest, Exploration, Plains | same as PG |
| burn 14 | Foothills (uncracked) | crack, Exploration, Foothills | same as PG |
| cyclone 33 | Plains | Forest, Utopia Sprawl | same as PG |
| cyclone 17 | Foothills (uncracked) | **Foothills (uncracked): stays** | Temple Garden, Wild Growth |

PG_draft passes on T1 in 17 of the 21: exactly the generic arm's 16 plus cyclone 17. So for the draft-only excess the
answer is **(a)**: the draft ranks reach the T1 decision through the playout (4 of 5; the 5th, cyclone 17, does not move
with the playout and is a window-side or sampling difference). The 16 passes both arms share are **not** order-related.

### The mechanism: K = 8 near-ties, decided by one sample-turn
EE decides its main on K = 8 joint samples (`AIEngine.cpp` K-sample block, `nck::Pick` in `src/ai/NcK.h`): each sample
proposes its best root plan; every proposal and the idle pass are scored on every sample; the pick is most samples won,
then the lowest SUMMED win turn, and an exact tie goes to the candidate order (sample 0's own answer first;
`LandTieKey` only orders "plays the land drop" vs "does not", and both candidates here play a land).

At T1 the ramp plan and the land-only plan are (near-)tied on that aggregate:
- burn 05 (draft): Exploration `[9,8,nw,8,9,nw,15,8]` = 89 vs Plains `[9,8,nw,8,8,nw,15,8]` = 88. The whole difference is
  ONE sample (k = 4), where the draft-ordered playout makes the Plains line win on T8 instead of T9. With the playout on
  the generic order, k = 4 proposes Exploration too, the 8 samples agree, and Exploration is cast.
- merfolk 05 (draft, the same EE hand): 87 vs 86, again one sample (k = 7) by one turn.
- cyclone 33 (draft): sample 0's own search prefers Plains (T7) over Sprawl (T8); the aggregate is an EXACT tie,
  Plains `[7,7,10,6,7,7,7,7]` = 58 = Sprawl `[8,7,10,6,7,6,7,7]` = 58 (also Sunpetal Grove 58, Sprawl-white 58), so
  sample 0's answer wins the tie. With the generic playout sample 0 proposes Sprawl and all 8 agree.

The shared passes have the same shape whichever order runs (generic arm, exact parses only):
- EXACT ties, resolved to sample 0's land-only answer: cyclone 30 (Temple Garden tapped 61 = shock + Sprawl 61),
  merfolk 33 (Plains 58 = Sprawl 58), stompy 30 (119 = 119), stompy 33 (Plains 56 = Sprawl 56).
- one summed turn: burn 33 (Sunpetal Grove 55 vs Sprawl 56), cyclone 05, merfolk 30. One more sample won: merfolk 35.
- unanimous pass: merfolk 14. The fetch + Aura deals (burn 03/14, cyclone 03/14/17/36, merfolk 03, stompy 03/35) cannot
  be parsed exactly from the trace (fetch-target copies fold into one key), so they are not classified here.

So the structural cause is general: **turn-to-win over K = 8 samples does not separate a T1 mana enchantment from a
land-only T1** (often identical win turns on 7-8 of 8 samples). The decision is then a coin flip settled by one
sample-turn of rollout noise or by sample 0's tie position. The draft order is one source of that noise; it is not an
order sub-rule that "wants" to pass.

**Why the draft's noise leans to passing (likely, not proven):** the handoff's guess was the range ladder not running
in the playout. It does run there: `ApplyPlanDirect` (TurnSolver.cpp ~83998 opaque, ~84067 clean) calls
`ApplyCastOrderRangeLadder` whenever `OrderOpaqueCastsByRank()` is on, and that is draft-live inside playouts. And the
burn 05 / merfolk 05 hand holds neither Idyllic Tutor nor Presence. What the draft does change in the playout is that a
drawn Presence ranks at 30, ahead of the mana enchantments (40-60), so a mana enchantment still in hand is cast AFTER
Presence and draws a card. Holding the T1 Exploration / Sprawl therefore gains a possible Presence draw in the
playout, which the generic playout (mana pieces at 5 / 5 / 20, first) never offers. **Tested (`vt/rl`, `MTG_EE_DRAFT_PG_RANGED_LAST=1`, the 5 draft-only deals, round 1):** burn 05, merfolk 05 and burn 14
now cast Exploration on T1 (exactly the generic arm's T1); cyclone 33 and cyclone 17 still pass. So for the three
one-sample-turn deals the lean is CONFIRMED: moving only Tutor / Presence behind the mana pieces inside playouts removes
the pass. cyclone 33 and cyclone 17 are the EXACT-tie cases instead (both fixed by fix 1 below).

### Proposed fixes (none adopted; the order question is unchanged)
1. **Exact ties keep the K = 1 tie order** -- lever `MTG_NCK_VALUE_TIE` (default OFF, `ea2a8852b`). One sample's search
   breaks an equal win turn by `Plan::value` (FSLineWin scores root options in that order; an equal win turn never
   replaces the incumbent), so the ramp line (v = 100) beats the land-only line (v = 0) there. The K aggregate lost that
   order, exactly as it had lost the land-drop order before `LandTieKey`. The lever restores it for EXACT ties only:
   samples won and summed win turn still decide first, and every candidate stays scored (ORDER, not a prune).
   **Measured (`vt/on`, round 1 of all 21 deals, both arms, lever ON):** T1 passes draft 21 -> 15, generic 16 -> 12.
   Every predicted deal moved: cyclone 30, merfolk 33, stompy 30, stompy 33 (both arms) and cyclone 33 (draft) now cast
   Utopia Sprawl on T1, and cyclone 17 (draft) too (Temple Garden + Wild Growth, the generic arm's T1; its K aggregate was
   an exact tie with 4 no-win scores). Nothing else moved: the other 15 / 12 passes are strict (one-sample) differences.
   The tie keys changed the pick in 11 of the 90 K decisions of that run (`[nc-k] ... landtie=1`, which also counts a
   land-key decision; 10 EE, 1 opponent T1), against 0 of 19 in the lever-off runs (`vt/off`, `vt/rl`). Identity control
   `vt/off` (4 deals, lever off, new binary): T1 identical to the recorded `CO_*` games. Game outcome is NOT measured
   (round 1 only): the held-out A/B is prepared (see "Value tie: status" below).
2. The one-sample-turn margins (burn 05 / merfolk 05 under the draft; burn 33, cyclone 05, merfolk 30 in both arms) are
   rollout noise at K = 8. No sound tie rule reaches them. The general remedy is a finer signal than the win turn
   (a graded resource key behind the win turn, or the value leaf), or a larger K. Both are budget / design questions for
   the USER, not order changes.
3. **Not proposed:** changing the USER's order to fix T1. The passes are not an order rule, and the generic order
   passes in the same spots.

### Does it change the USER's question?
No. Draft vs generic stays: -1.25pp (95% CI [-5.84, +3.34]), 6/8 flips, CPU 1.052x. None of the 5 draft-only T1 passes
flipped a game (draft 2 wins, generic 2, per the earlier scan), and the shared 16 are the same in both arms. The T1
item is an engine issue (the K aggregate's tie order and the metric's resolution) that both orders inherit.

New diagnostics on `wip/duel-castorder` (all default OFF): `MTG_DUEL_STOP_AFTER_ROUND=N` (ends a duel after round N;
the search horizon is unchanged, so the opening decisions are the full game's), `MTG_EE_DRAFT_PG_RANGED_LAST`
(Tutor / Presence as a point at their last rung inside playouts), `MTG_NCK_VALUE_TIE` (fix 1).

## Value tie (`MTG_NCK_VALUE_TIE`) and USER Q1 -- agent 5, 2026-12-22

### vt replay (round 1, `build/scratch/duel/castorder/vt/`, script `analysis/vt_t1.py`)
| arm | T1 passes (ramp piece castable, no spell) |
|---|---|
| recorded draft (`CO_draft`) | 21 / 21 |
| recorded generic (`CO_generic`) | 16 / 21 |
| draft + value tie (`VT_draft`) | 15 / 21 |
| generic + value tie (`VT_generic`) | 12 / 21 |
| identity control (`VC_*`, lever off) | 4 / 4 identical to `CO_*` |
| draft + Tutor/Presence last in playouts (`RL_draft`, 5 draft-only deals) | 2 / 5 (burn 05, merfolk 05, burn 14 cast) |

Of the 6 draft-only T1 passes, value tie removes 2 (cyclone 33, cyclone 17: exact ties), the playout lean (RL) removes 3
(burn 05, merfolk 05, burn 14: one-sample-turn margins); no single rule removes all of them. Observation, not order-related:
stompy 35 plays NO land on T1 in every arm (7-card hand with 5 lands, Utopia Sprawl, Wild Growth): a strict K pick with
36 no-win scores of 72 (`[nc-k] seed=8200336 ... nowin=36 pick=3`), i.e. the few-winners aggregate issue of duel-nc.md
6.10, not a tie.

### Is `MTG_NCK_VALUE_TIE` a sound tie-break or a USER-owned heuristic? Verdict: kept default OFF, USER's call
- **Provably a tie-break among exactly-equal aggregates:** it only re-ranks the `tie` keys inside an equal LandTieKey
  (land order still first), and `nck::Pick` reads `tie` only when samples won AND summed win turn are exactly equal
  (`Better` both ways false). Every candidate is still scored on every sample; no option is removed.
- **But the key it orders by is a quality judgement:** `Plan::value` is the sum of the cards' heuristic evals
  (TurnSolver.cpp `plan.value = total_eval`). That is the order ONE sample's search already applies to equal-win-turn
  root plans (FSLineWin `better = ... : plan.value > pass_best.value`; EE has no value leaf, so `tb` is never live), so
  the lever makes K = 8 agree with K = 1, exactly as `LandTieKey` (adopted default ON, duel-nc.md 6.10) restored the land
  order. The current tie order (sample 0's own answer first) is no less arbitrary; sample 0 has no special standing.
- The brief's bar for an agent flip was "a tie-break among exactly-equal aggregates with NO quality judgement". The first
  half holds, the second does not (Plan::value is a heuristic score), so I did NOT flip it. Recommendation: ON (the USER's
  "We should do the tie breaking", and the LandTieKey precedent), after the held-out A/B below shows no loss.
- It is engine-wide for duel K > 1 decisions (both sides). The prepared A/B sets it on EE (side A) only.

### USER Q1 applied (2026-12-22)
*"My order is probably good, but we do have a bit of an issue right now evaluating such changes in 1v1. I'm not sure of
the best way to address that problem."* -> the USER's EE cast order is the duel DEFAULT: `duel::SideConfig::ee_cast_draft
= true`, BatchRunner's `"ee_cast"` default `"draft"`; `"generic"` stays as the A/B control arm. Goldfish / control /
mulligan threads are unchanged (the thread flag is false there). Unit test "EE cast order: the USER's order is the duel
DEFAULT". Every duel A/B that does not set `"ee_cast"` now plays the draft for EE.

### Value tie: status
Held-out paired A/B prepared, NOT run (the big box is booked): `build/scratch/duel/castorder/vtab/` -- `manifest.json`
(320 jobs, VT0/VT1 x Merfolk/Stompy/Cyclone/Midrange Burn x 40 deals, A seed 15400001+1000m+i, B seed 15500001+1000m+i,
gi 5400+100m+i, same_seed_inflight 0, EE draft both arms), `queue_after_terastodon.sh` (marker-only: waits for
terastodon/r6/AB.DONE or AB.NOGO AND vtab/VT.GO; both box locks; $(nproc) threads, MTG_PGO=0, MTG_RSS_CAP_GB=20,
--resume), `compare.py` -> `ab_result.txt`, `VTAB.DONE`.
