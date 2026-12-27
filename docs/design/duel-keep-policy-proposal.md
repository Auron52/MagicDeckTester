# Duel keep / bottom / discard from ONE bucket value system (Enchanted Evening first)

Branch `wip/duel-keeppolicy` (off `origin/wip/ctl-int9` 5ee326efe). Status: EE implemented and unit-tested, build and
re-run pending (Status at the end). The buckets, the curves and the keep policy are **USER-owned: PENDING USER REVIEW.**

**What lasts and what is a stopgap.** The DISCARD / BOTTOM part (the EE bucket policy with its curves and the opponent
term) is the lasting part: USER *"Editing that heuristic is useful in general."* The KEEP built on it (bucket fill
against the expected fill of a mulligan) is a **STOPGAP** until the eventual approach of section 9: USER *"I don't think
this is what we want to do in general necessarily, but it could be used as a stopgap in the meantime."* So the keep code
is kept small, with one clean seam (`src/ai/duel/BucketKeep.h`) and no generalisation beyond it.

## 0. The USER rulings this follows (verbatim, 2026-12-26)

- "what we are optimizing for here is not the same as goldfishing. We should be optimizing for win% not win turn."
- "I don't want to waste time on hand written rules unless they also help with something else like the discard
  heuristic."
- "Editing that heuristic is useful in general. Having rules just for mulligans is not."
- "No, what I mean is that we use the discard heuristic to help us decide on mulligans."
- "To start I would fix the discard heuristic for EE and have it take over from the default keep and bottoming."
- "Note that having the discard heuristic be flexible based on your opponent is also helpful. So it should keep removal
  when removal is really good and toss it when it is bad."
- "So what I'm getting at with the discard heuristic is that we would come up with a value system that allows us to: 1.
  Determine what to bottom (this is probably easier, since the discard heuristic itself usually encodes this) 2.
  Determine what to keep based on how well our buckets are filled."
- "I don't think this is what we want to do in general necessarily, but it could be used as a stopgap in the meantime."
- "I'm not entirely sure how we want to score the bucketed cards but, for example, the 4th mana source would be of
  notably lower value than the 1st or 2nd. A good chunk of the time you may be able to manage without the 4th, losing
  the 3rd is getting dicey (decent chance this is already a Mulligan) and going down to 1 would be . Essentially there
  are diminishing returns as you add more in any one bucket. Certain cards would drop off quickly like combo pieces
  where duplicates are not all that important (although they are redundancy in 1v1), but for lands it would be more
  gradual. Other cards that don't fit in our buckets are useful, but score lower. Either way, this won't be perfect,
  but it is just a stopgap so it doesn't have to be."
- "Though, to be fair, we should also scale control cards against types of opponents where they would be particularly
  effective. We don't need to make this complicated for now, but removal in particular should weigh higher and
  counterspells and discard are good additions in most cases." -- clarified: "I meant that removal is easy to
  distinguish where it is good and bad, but counterspells and discard are almost generically useful."
- "Similarily other control cards like counterspells or discard may be especially effective or less effective against a
  particular opponent. We would also take that into account. Obviously it would be more accurate to have a mulligan
  profile that works against each category of deck, but I don't think that's realistic to generate, so we'll focus more
  on how certain cards differ from the average effectiveness and use that to make adjustments."
- "There are still decks where [counters] and discard are better than others. I would say the best distinguishing
  characteristic would be small buckets that imply reliance on a specific card or set of cards. Typically these decks
  are combo or heavily reliant on certain synergy. Those decks tend to be weaker against targeted discard and the ones
  where these cards cannot be cast early are weak to counterspells. So, for example, Fluctuator is weak to targeted
  discard and okay, but not amazing vs counterspells. The reason it is okay against counterspells is that landing
  Fluctuator before the counterspells can land is quite possible and it becomes difficult to stop once Fluctuator has
  landed. On the other hand counterspells are great against decks like Hinata or Cyclone where stopping Hinata/Cyclone
  makes it difficult for the deck to go off and the cards cost 4 and 5, so you cannot drop them earlier than turn 3.
  Discard is also very good against those decks, but I would prefer counterspells because of all of the cantrips. A
  deck like Treasure Hunt is probably weak against either because they don't have many non-lands in the deck so either
  discarding or countering them causes major issues for the deck."
- "A deck like burn or creature decks would be more resilient against counters and discard. Some of the creature decks
  run Cavern of Souls and Aether Vial which would help a great deal against counters and dumping your hand early helps
  against discard."
- "All that said, an early targeted discard spell is almost never bad." / "(though for Inquisition there are rare decks
  that will often cause us to whiff. CMC burn (on the shared branch) could be one such example."
- "Thoughtseize is pretty much only relatively poor against burn where your spell does 2 and often only reduces their
  damage in hand by something like 3."
- "It might also be nice to use related logic to inform the general mulligan profile against certain opponents once we
  have one such a profile. The reason being that whatever profile we get will not have any idea of the effectiveness of
  certain cards against certain decks. For example if we have 2 removal spells in our hand and the hand is somewhat
  marginal it should be possible to use the effectiveness against our opponent to decide whether to keep or pitch it."
- "I would like an eventual approach as well, which is tricky at the moment. That was one of the purposes of the original
  control-mode idea where we would value each set of control cards by the amount they slow down the opponent, but it has
  problems for sure."
- Standing bucket doctrine (2026-08-21): cleanup discard is BUCKET-shaped; "we prioritize filling in our buckets first"
  (quotas first, only overflow is sheddable); quotas are NET OF BOARD; within an over-full bucket shed by
  distance-to-playable. The EE buckets and their USER rulings of 2026-11-26 are in
  `docs/design/enchanted-evening-discard-buckets.md` and are followed here (section 4 notes where the curves reorder).

## 1. What the duel does today (code read on 5ee326efe)

**The mulligan in a duel is the goldfish mulligan.** `DuelRunner` (`setup` / `ComputeMulligan`, DuelRunner.cpp ~5940 and
~3855) builds the goldfish setup, stamps the side's DUEL provider on the state, and calls `AIEngine::HandleMulligan`:

1. `DecisionProvider::KeepFloor(hand, m, on_play)` (ForceKeep / ForceMulligan / Undecided; no duel class overrides it);
2. else `KeepHand`: the exhaustive keep table when present (Stompy, Merfolk, Cyclone, Midrange Burn: fitted on goldfish
   WIN TURN, so interaction is a blank card), else the profile's static rule. All five profiles share `min_lands 1,
   max_lands 5, curve_check two_drop, bottom_order count_first, stop_at 4`; EE's `card_scores` threshold is -1e18
   (inert), so EE's keep was: 1-5 lands, a spell, and (at 7 and 6 cards) >= 2 lands plus a spell of mana value <= 2.
3. Bottoming (`AIEngine::BottomCards`): the exhaustive table's bottom where present; else CLAIRVOYANT bottoming: every
   candidate removal is played out as a full GOLDFISH game against the passive opponent at play settings, the fastest
   win turn kept, `HeuristicBottomPick` (count_first: excess lands by colour deficit, else the spell with the largest
   land deficit, then card_scores, then MV) as the tie-break. In a duel these rollouts are still goldfish games.

**Every discard / bottom ordering in the engine** (how duel reaches each):

| site | rule | provider hook | duel |
|---|---|---|---|
| London bottom | exhaustive table / clairvoyant rollouts / `HeuristicBottomPick` | none until now | goldfish path, duel provider on the state |
| cleanup discard (hand > 7) | `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` (front = the shed, width 1) | yes | the side's duel provider |
| search rollout cleanup | the same provider ranking (`s.m_required_pieces`) | yes | same |
| Brainstorm-style put-back | `PutBackRanking`, default = the cleanup shed order | yes | same |
| activation discards (cycling costs etc.) | `ActivationDiscardCandidates` | yes | same |
| forced discard from an opponent's effect | `OrderHandDiscardPicks` (the caster orders our hand) | yes | the OPPONENT's provider picks |
| retrace / Land's Edge pitches | `RetraceDiscardCandidates`, provider-internal full rankings | yes | n/a for these decks |

**How the existing discard heuristics are represented.** All are ORDER-only (a ranking of hand indices). Four of the five
small-set decks have an authored one, each the same shape: fill role QUOTAS from the hand (Stompy: 4 mana / 2 threats /
1 enabler; Merfolk: one 1-drop, 3 lords, 3-4 sources; Midrange Burn: 2 lands then damage to put the opponent at <= 3
within two turns; Cyclone: tiered buckets with per-tier keep-need SCALARS, `CycloneBucketKeepNeed`), then reverse the
keep order into a shed order. Enchanted Evening had NONE: it fell to the generic rule, which sheds the HIGHEST mana value
first (Enchanted Evening, then the 4-drops Opalescence / Parallax Wave / Force of Vigor / Calming Verse) -- exactly
backwards for this deck. All four authored ones were written for the goldfish: Merfolk sheds Sink into Stupor and
Spreading Seas first, Cyclone ranks Toxic Deluge dead (a duel tier exists behind `MTG_DUEL_DELUGE_RANKS`), Burn calls
Searing Blaze / Price of Progress dead when the opposing board has no creature / nonbasic -- which at an opening hand
is always.

**What an order cannot do:** compare two hands of different composition (keep this 7 or take a 6?). That needs a
scalar. Of the existing heuristics only Cyclone's keep-need tiers carry one.

## 2. The design: one bucket assignment, three uses

`src/ai/duel/EeHandEval.{h,cpp}` (EE's buckets) and `src/ai/duel/BucketKeep.{h,cpp}` (the stopgap keep driver).

1. **Assignment.** Every hand card is assigned to a slot of a bucket, quota first, **net of board** (a land or an
   enchantment already on our battlefield fills its slot, so the hand has room for lower buckets). Its VALUE is that
   slot's place on the bucket's **marginal-value curve** (USER: diminishing returns per bucket; steep for combo / lock
   pieces, gradual for lands; off-bucket cards useful but lower). Section 4 lists the buckets and curves.
2. **Discard (cleanup, put-back default) and BOTTOM.** Shed = repeatedly remove the card whose removal costs the hand
   the least value (the assignment is recomputed after each removal, so a tutor moves into a slot a removed lock piece
   left, the next land moves up the curve, etc.); ties by the static `TieLadder`. The London bottom is that shed applied
   to the dealt 7 (`BottomKeep`). Under the LOCK (Evening + Opalescence ours) the 11-26 LOCKED order is used instead.
3. **Keep (STOPGAP).** How well the hand fills the buckets, against the expected fill after a mulligan computed by the
   same machinery (section 5). No hand-written keep rule, no free threshold.

What it replaced: the predecessor's scalar "effective cards" evaluator (a per-card utility table with a hand-tuned
0.6-card mulligan cost, not built on the EE buckets) -- commits 6501c854f / 7eb229c23 on this branch, now reworked.

## 3. The opponent term

### 3a. Removal and type hate (implemented; what EE needs)

`AnswerHitsOf(params)` reads what an answer can legally hit from card data (`etb_exile_nonland_until_leaves` -> any
nonland permanent; `fade_exile_target_creature` -> creatures; `destroy_up_to_artifacts_enchantments` -> artifacts and
enchantments; `destroy_opp_enchantments_then_own_if_untapped_land` -> enchantments). `AnswerDensity(opp, hits)` counts
the opposing DECKLIST copies it can hit, threat-weighted (a lock / combo piece the opponent's duel class names 4,
creature 1, planeswalker 1.5, other artifact / enchantment 0.75; lands never): `T = min(1, D/20)`. In game (`TermsNow`)
an opposing permanent the answer can hit right now makes `T = 1`. The keep uses the decklist only (duel ruling Q-B5-6).
`CardAnswerTerm(params, opp)` is the per-card form, callable on any card of any deck, independent of EE's buckets (the
seam the opponent-adjustment layer of section 9 reuses).

**Interaction value = class BASE x opponent FACTOR**, `FACTOR = clamp(T / 0.5, lo, hi)` (`T = 0.5` is an "average"
opponent, factor 1). USER: removal is "easy to distinguish where it is good and bad", counters and discard are "almost
generically useful", so removal gets the wide clamp and counters / discard a narrow one.

| class | base | factor clamp | EE cards |
|---|---|---|---|
| removal (creature / any permanent) | 0.40 | 0.1 .. 2.0 | Oblivion Ring, a spare Parallax Wave |
| type hate (artifact / enchantment) | 0.40 | 0.1 .. 2.0 | Force of Vigor, Calming Verse |
| counterspell | 0.40 | 0.8 .. 1.2 (section 3b refines) | -- |
| discard | 0.35 | 0.8 .. 1.2 (section 3b refines) | -- |

Resolved against the small set (T from the decklists; value of the FIRST interaction card, before the bucket's curve):

| opponent | O-Ring T / value | spare Wave T / value | Force of Vigor T / value | Calming Verse T / value |
|---|---|---|---|---|
| Stompy | 1.00 / 0.80 | 1.00 / 0.80 | 0.19 / 0.15 | 0.15 / 0.12 |
| Merfolk | 1.00 / 0.80 | 1.00 / 0.80 | 0.23 / 0.18 | 0.08 / 0.06 |
| Cyclone | 1.00 / 0.80 | 0.70 / 0.56 | 0.80 / 0.64 | 0.80 / 0.64 |
| Midrange Burn | 0.58 / 0.46 | 0.35 / 0.28 | 0.00 / 0.04 | 0.00 / 0.04 |

Calming Verse with Enchanted Evening held (or ours) and 4+ mana sources counts `T = 1` (0.80): under Evening every
opposing permanent is an enchantment, so Verse is a one-sided wipe.

### 3b. Counterspells and discard (DESIGN ONLY: EE has neither; for the 20 duel-only control decks)

The general shape, each factor computed from card data against the opponent's decklist (and, in game, its board and
known cards). Sketch with the sanity table: `scripts/duel_control_factor_sketch.py` (prints the table below).

- **DEPENDENCY `dep`** -- how much the opponent relies on a few specific cards: small buckets / one-item combo-piece
  buckets. Source: the opponent deck's OWN bucket policy where one exists (its provider's buckets,
  `docs/design/*-discard-*.md`), else card data (its duel class's lock / combo pieces; few distinct key nonlands).
  One-item key buckets -> `dep = 0.8`; **a LOW NONLAND COUNT** (<= 20 nonlands, e.g. Treasure Hunt) -> `dep = 0.9`
  (every spell matters); otherwise a redundant threat pool, `dep = clamp(0.5 - 0.03 * distinct_nonland_names, 0.1,
  0.5)` (burn and creature decks: many interchangeable threats, so low). High dependency makes both counters and
  discard better.
- **COUNTERSPELLS** additionally scale with how LATE the key cards come down: `late = clamp((key_MV - 2) / 2, 0, 1)`
  (Hinata at 4, Cyclone at 5: cannot land before turn 3, a counter is up -> great; Fluctuator at 2 lands before the
  counter and is hard to stop afterwards -> only OK). RESILIENCE lowers it: **uncounterable routes** (Cavern of Souls --
  a `colored_creature_only` producer; Aether Vial -- `upkeep_adds_charge`, creatures enter without being cast) cut it
  sharply; a cheap redundant curve trims it.
  `counter = clamp(0.8 + 0.6*dep*late + 0.4*lowN - 0.6*uncounterable - 0.2*cheap*(1-dep), 0.3, 1.4)`, with
  `lowN = clamp((24 - nonlands)/12, 0, 1)`, `cheap` = share of nonlands with MV <= 2, `uncounterable` = Cavern/Vial
  copies / 4.
- **DISCARD (targeted, we choose)** has a HIGH FLOOR: USER *"an early targeted discard spell is almost never bad"*.
  It rises with dependency (more for a cheap key piece it takes before it lands: `early = clamp((4 - key_MV)/2, 0,
  1)`), falls with the opponent's **dig / cantrip density** (they redraw a replacement: why counters beat discard vs
  Hinata / Cyclone) and with a **low curve** (the hand empties early).
  `discard = clamp(legal * (0.75 + 0.4*dep + 0.2*dep*early - 0.2*dig - 0.25*cheap*(1-dep)), 0.75*legal, 1.4)`.
  - **Restricted discard** scales the whole thing, floor included, by `legal` = the share of the opponent's nonland
    cards it can legally take (read from params: Inquisition of Kozilek `reveal_hand_choose_max_mv: 3`; Thoughtseize
    unrestricted, `legal = 1`). USER: Inquisition can whiff against e.g. CMC Burn.
  - **Life cost vs a damage plan:** a card that costs life (`lose_life_on_resolve`) against an opponent whose nonlands
    are mostly damage (burn share >= 50%) is multiplied by `(avg_damage_taken - life_paid) / avg_damage_taken`
    (Thoughtseize vs Midrange Burn: (3 - 2)/3 -- USER: "your spell does 2 and often only reduces their damage in hand
    by something like 3"). Against other opponents the life cost is minor and ignored.
  - Random or opponent-chosen discard and expensive discard: weaker floors (0.5 and 0.6 x the targeted floor; to be set
    when such a card is in a duel deck).

Sanity table (`python3 scripts/duel_control_factor_sketch.py`; the key pieces are listed in the script from the decks'
bucket policies / duel classes):

| opponent | nonland cards | distinct nonland | avg nonland MV | share MV<=2 | dig | uncounterable | dependency | key MV | COUNTER factor | THOUGHTSEIZE factor | INQUISITION factor |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Fluctuator | 18 | 6 | 2.44 | 0.72 | 0.00 | 0.00 | 0.90 | 2.0 | 0.99 | 1.27 | 0.99 |
| Hinata | 40 | 16 | 2.88 | 0.70 | 1.00 | 0.00 | 0.80 | 4.0 | 1.25 | 0.84 | 0.63 |
| Cyclone | 39 | 13 | 4.62 | 0.31 | 1.00 | 0.00 | 0.80 | 5.0 | 1.27 | 0.85 | 0.46 |
| Treasure Hunt | 7 | 3 | 2.57 | 0.57 | 0.00 | 0.00 | 0.90 | 2.0 | 1.19 | 1.28 | 1.09 |
| Stompy | 47 | 19 | 3.83 | 0.45 | 0.00 | 0.00 | 0.10 | 3.8 | 0.77 | 0.75 | 0.40 |
| Merfolk | 41 | 12 | 1.73 | 0.95 | 0.00 | 1.00 | 0.14 | 1.7 | 0.30 | 0.75 | 0.75 |
| Midrange Burn | 38 | 13 | 2.50 | 0.55 | 0.00 | 0.00 | 0.11 | 2.5 | 0.72 | 0.19 | 0.61 |
| CMC Burn | 32 | 9 | 11.12 | 0.00 | 0.00 | 0.00 | 0.23 | 11.1 | 0.94 | 0.84 | 0.11 |

field mean counter = 0.93; deviation: Fluctuator +0.06, Hinata +0.32, Cyclone +0.34, Treasure Hunt +0.26, Stompy -0.15, Merfolk -0.63, Midrange Burn -0.21, CMC Burn +0.01
field mean thoughtseize = 0.85; deviation: Fluctuator +0.43, Hinata -0.01, Cyclone +0.01, Treasure Hunt +0.43, Stompy -0.10, Merfolk -0.10, Midrange Burn -0.66, CMC Burn -0.00
field mean inquisition = 0.63; deviation: Fluctuator +0.36, Hinata -0.00, Cyclone -0.17, Treasure Hunt +0.46, Stompy -0.23, Merfolk +0.12, Midrange Burn -0.02, CMC Burn -0.52

Against the USER's examples: Fluctuator weak to targeted discard (1.27) and "okay, not amazing" vs counters (0.99);
Hinata / Cyclone great for counters (1.25 / 1.27) and good but lower for discard (0.84 / 0.85, the cantrips);
Treasure Hunt weak to both (1.19 / 1.28: seven nonlands); burn and creature decks resilient (Stompy 0.77 / 0.75;
Merfolk's 4 Cavern + 4 Vial put counters at the 0.30 floor); Thoughtseize's one poor case is Midrange Burn (0.19);
Inquisition whiffs against CMC Burn (0.11: average nonland MV 11).

### 3c. Absolute term now, deviation form later

The EE stopgap uses the ABSOLUTE factor (an interaction card's bucket value is base x factor). A future general
(matchup-agnostic) keep profile already prices each card at its AVERAGE effectiveness over the field, so the
opponent-adjustment layer of section 9 uses only the DEVIATION: `adj(card, opp) = value(card, opp) - mean over the
field of value(card, .)`. The two agree up to a per-card constant: `value = base * factor`, so
`adj = base * (factor(opp) - mean_field factor)`; the sketch prints those deviations (field = the rows of the table).
USER: per-deck-category profiles would be more accurate but are "not realistic to generate".

## 4. The EE buckets and curves (PENDING USER REVIEW)

List (60): 4 Enchanted Evening, 4 Opalescence, 4 Parallax Wave, 3 Calming Verse, 4 Force of Vigor, 4 Sterling Grove,
2 Idyllic Tutor, 4 Enchantress's Presence, 1 Exploration, 1 Oblivion Ring, 4 Wild Growth, 4 Utopia Sprawl, 21 lands
(6 Forest, 2 Plains, 4 Temple Garden, 1 Sunpetal Grove, 4 Windswept Heath, 4 Wooded Foothills). (The 11-26 doc lists an
older list with 1 Wave / 4 Idyllic / 2 O-Ring; the buckets do not depend on the counts.)

Every quota counts the battlefield as well as the hand. PRE-LOCK buckets (the LOCKED regime is the 11-26 order):

**LOCK** -- one-item buckets for Enchanted Evening, Opalescence, Parallax Wave (steep: "duplicates are not all that
important (although they are redundancy in 1v1)"):

| copy | Enchanted Evening | Opalescence | Parallax Wave |
|---|---|---|---|
| #1 | 1.00 | 1.00 | 1.00 |
| #2 | 0.20 (redundancy) | 0.30 (redundancy + a beater: 11-26 BEATDOWN) | 0.20, or its removal value if higher (3a) |
| #3+ | 0.05 | 0.05 | 0.05 |

**Stand-ins (11-26: "Tutors should fill in spaces ... that are empty rather than having their own buckets").** Tutors in
the order Grove on the battlefield, Idyllic Tutor, Grove in hand fill: empty LOCK slots (Evening, Opalescence, Wave),
then one mana slot while mana is short, then the Presence slot if no Presence is ours; value = the slot's value x 0.75
(`kTutorStandIn`: a tutor costs a card and a turn). One Enchantress's Presence fills one slot still empty after the
tutors (LOCK first, then MANA) at x 0.5 (`kPresenceStandIn`), or is the card engine (0.35); a 2nd Presence 0.15. A
tutor that fills nothing 0.15 (off-bucket); a spare Grove while Evening is not ours and Opalescence is: 0.20 (11-26
BEATDOWN).

**MANA** -- lands + Wild Growth + Utopia Sprawl, quota 5 with 2 white sources ("gradual"): fill order white sources while
white < 2, a Forest host, lands up to 3, then the usable Auras (Sprawl needs a Forest host), then the other lands.

| mana source | #1 | #2 | #3 | #4 | #5 | beyond the quota |
|---|---|---|---|---|---|---|
| value | 1.00 | 1.00 | 0.85 ("dicey" without it) | 0.50 ("notably lower") | 0.30 | land 0.10; Aura 0.10 (0.15 while a Presence is ours: it draws) |

**INTERACTION** (duel; replaces 11-26's ANSWER and LOW) -- best card first down `{1.0, 0.6, 0.25}` x its value from 3a.
11-26's "I would only keep 1 of Calming Verse or Force of Vigor": a 2nd type-hate card is x 0.25 and does not take a
place on the curve.

| interaction card # | 1st | 2nd | 3rd+ |
|---|---|---|---|
| multiplier | 1.0 | 0.6 | 0.25 |

**EXPLORATION** -- 0.40 with 3+ kept lands (11-26: "only if we happen to be land-heavy"), else 0.10.

**Off-bucket** -- 0.15.

**Where the curves reorder the 11-26 ladder** (the USER's scoring guidance is the later ruling; listed for review):
(1) a strong interaction card (O-Ring vs Stompy / Merfolk, 0.80) is kept over the 4th and 5th mana source (0.50 / 0.30)
-- 11-26 kept MANA within quota above ANSWER; (2) a tutor standing in for a lock piece (0.75) sheds before the 1st-3rd
land, where 11-26 put it "just before the real piece" above MANA; (3) a Presence filling a LOCK slot (0.50) likewise.
The rest of the 11-26 order holds (dead copies and overflow first, Exploration only land-heavy, lock pieces last).

**Resolved shed order, full list one card per position**, for a hand holding every card type (2 Evening, 3
Opalescence, 2 Wave, 2 Idyllic, 2 Grove, 2 Presence, Exploration, O-Ring, 2 FoV, 2 Verse, 2 Wild Growth, 2 Sprawl, 7
lands), no board; the marginal value lost at each removal in brackets. Most expendable first.

List A (Evening held, so Calming Verse is the Evening wipe):

| # | Stompy | Merfolk | Cyclone | Midrange Burn |
|---|---|---|---|---|
| 1 | Force of Vigor (0.04) | Force of Vigor (0.04) | Opalescence (0.05) | Force of Vigor (0.01) |
| 2 | Force of Vigor (0.04) | Force of Vigor (0.04) | Sunpetal Grove (0.10) | Force of Vigor (0.01) |
| 3 | Opalescence (0.05) | Opalescence (0.05) | Plains (0.10) | Opalescence (0.05) |
| 4 | Sunpetal Grove (0.10) | Sunpetal Grove (0.10) | Forest (0.10) | Sunpetal Grove (0.10) |
| 5 | Plains (0.10) | Plains (0.10) | Forest (0.10) | Plains (0.10) |
| 6 | Forest (0.10) | Forest (0.10) | Idyllic Tutor (0.15) | Forest (0.10) |
| 7 | Forest (0.10) | Forest (0.10) | Idyllic Tutor (0.15) | Forest (0.10) |
| 8 | Idyllic Tutor (0.15) | Idyllic Tutor (0.15) | Sterling Grove (0.15) | Idyllic Tutor (0.15) |
| 9 | Idyllic Tutor (0.15) | Idyllic Tutor (0.15) | Sterling Grove (0.15) | Idyllic Tutor (0.15) |
| 10 | Sterling Grove (0.15) | Sterling Grove (0.15) | Wild Growth (0.15) | Sterling Grove (0.15) |
| 11 | Sterling Grove (0.15) | Sterling Grove (0.15) | Wild Growth (0.15) | Sterling Grove (0.15) |
| 12 | Wild Growth (0.15) | Wild Growth (0.15) | Enchantress's Presence (0.15) | Wild Growth (0.15) |
| 13 | Wild Growth (0.15) | Wild Growth (0.15) | Force of Vigor (0.16) | Wild Growth (0.15) |
| 14 | Enchantress's Presence (0.15) | Enchantress's Presence (0.15) | Force of Vigor (0.16) | Enchantress's Presence (0.15) |
| 15 | Calming Verse (0.20) | Calming Verse (0.20) | Calming Verse (0.20) | Calming Verse (0.20) |
| 16 | Calming Verse (0.20) | Calming Verse (0.20) | Enchanted Evening (0.20) | Enchanted Evening (0.20) |
| 17 | Enchanted Evening (0.20) | Enchanted Evening (0.20) | Parallax Wave (0.20) | Parallax Wave (0.20) |
| 18 | Utopia Sprawl (0.30) | Utopia Sprawl (0.30) | Utopia Sprawl (0.30) | Oblivion Ring (0.28) |
| 19 | Opalescence (0.30) | Opalescence (0.30) | Opalescence (0.30) | Utopia Sprawl (0.30) |
| 20 | Enchantress's Presence (0.35) | Enchantress's Presence (0.35) | Enchantress's Presence (0.35) | Opalescence (0.30) |
| 21 | Exploration (0.40) | Exploration (0.40) | Exploration (0.40) | Enchantress's Presence (0.35) |
| 22 | Oblivion Ring (0.48) | Oblivion Ring (0.48) | Calming Verse (0.48) | Exploration (0.40) |
| 23 | Utopia Sprawl (0.50) | Utopia Sprawl (0.50) | Utopia Sprawl (0.50) | Calming Verse (0.80) |
| 24 | Parallax Wave (0.80) | Parallax Wave (0.80) | Oblivion Ring (0.80) | Utopia Sprawl (0.50) |
| 25 | Wooded Foothills (0.85) | Wooded Foothills (0.85) | Wooded Foothills (0.85) | Wooded Foothills (0.85) |
| 26 | Enchanted Evening (1.00) | Enchanted Evening (1.00) | Enchanted Evening (1.00) | Enchanted Evening (1.00) |
| 27 | Parallax Wave (1.00) | Parallax Wave (1.00) | Parallax Wave (1.00) | Parallax Wave (1.00) |
| 28 | Opalescence (1.00) | Opalescence (1.00) | Opalescence (1.00) | Opalescence (1.00) |
| 29 | Windswept Heath (1.00) | Windswept Heath (1.00) | Windswept Heath (1.00) | Windswept Heath (1.00) |
| 30 | Temple Garden (1.00) | Temple Garden (1.00) | Temple Garden (1.00) | Temple Garden (1.00) |

List B (the same hand without Evening: a tutor stands in for it, Verse is plain enchantment hate):

| # | Stompy | Merfolk | Cyclone | Midrange Burn |
|---|---|---|---|---|
| 1 | Calming Verse (0.03) | Calming Verse (0.02) | Opalescence (0.05) | Force of Vigor (0.01) |
| 2 | Calming Verse (0.03) | Calming Verse (0.01) | Sunpetal Grove (0.10) | Force of Vigor (0.01) |
| 3 | Force of Vigor (0.04) | Force of Vigor (0.04) | Plains (0.10) | Calming Verse (0.01) |
| 4 | Force of Vigor (0.04) | Force of Vigor (0.04) | Forest (0.10) | Calming Verse (0.01) |
| 5 | Opalescence (0.05) | Opalescence (0.05) | Forest (0.10) | Opalescence (0.05) |
| 6 | Sunpetal Grove (0.10) | Sunpetal Grove (0.10) | Idyllic Tutor (0.15) | Sunpetal Grove (0.10) |
| 7 | Plains (0.10) | Plains (0.10) | Idyllic Tutor (0.15) | Plains (0.10) |
| 8 | Forest (0.10) | Forest (0.10) | Wild Growth (0.15) | Forest (0.10) |
| 9 | Forest (0.10) | Forest (0.10) | Wild Growth (0.15) | Forest (0.10) |
| 10 | Idyllic Tutor (0.15) | Idyllic Tutor (0.15) | Enchantress's Presence (0.15) | Idyllic Tutor (0.15) |
| 11 | Idyllic Tutor (0.15) | Idyllic Tutor (0.15) | Force of Vigor (0.16) | Idyllic Tutor (0.15) |
| 12 | Wild Growth (0.15) | Wild Growth (0.15) | Force of Vigor (0.16) | Wild Growth (0.15) |
| 13 | Wild Growth (0.15) | Wild Growth (0.15) | Calming Verse (0.16) | Wild Growth (0.15) |
| 14 | Enchantress's Presence (0.15) | Enchantress's Presence (0.15) | Sterling Grove (0.20) | Enchantress's Presence (0.15) |
| 15 | Sterling Grove (0.20) | Sterling Grove (0.20) | Parallax Wave (0.20) | Sterling Grove (0.20) |
| 16 | Utopia Sprawl (0.30) | Utopia Sprawl (0.30) | Utopia Sprawl (0.30) | Parallax Wave (0.20) |
| 17 | Opalescence (0.30) | Opalescence (0.30) | Opalescence (0.30) | Utopia Sprawl (0.30) |
| 18 | Enchantress's Presence (0.35) | Enchantress's Presence (0.35) | Enchantress's Presence (0.35) | Opalescence (0.30) |
| 19 | Exploration (0.40) | Exploration (0.40) | Calming Verse (0.38) | Enchantress's Presence (0.35) |
| 20 | Oblivion Ring (0.48) | Oblivion Ring (0.48) | Exploration (0.40) | Exploration (0.40) |
| 21 | Utopia Sprawl (0.50) | Utopia Sprawl (0.50) | Utopia Sprawl (0.50) | Oblivion Ring (0.46) |
| 22 | Sterling Grove (0.75) | Sterling Grove (0.75) | Sterling Grove (0.75) | Utopia Sprawl (0.50) |
| 23 | Parallax Wave (0.80) | Parallax Wave (0.80) | Oblivion Ring (0.80) | Sterling Grove (0.75) |
| 24 | Wooded Foothills (0.85) | Wooded Foothills (0.85) | Wooded Foothills (0.85) | Wooded Foothills (0.85) |
| 25 | Parallax Wave (1.00) | Parallax Wave (1.00) | Parallax Wave (1.00) | Parallax Wave (1.00) |
| 26 | Opalescence (1.00) | Opalescence (1.00) | Opalescence (1.00) | Opalescence (1.00) |
| 27 | Windswept Heath (1.00) | Windswept Heath (1.00) | Windswept Heath (1.00) | Windswept Heath (1.00) |
| 28 | Temple Garden (1.00) | Temple Garden (1.00) | Temple Garden (1.00) | Temple Garden (1.00) |

## 5. The keep criterion (STOPGAP) and the fill measure

**Fill on a turn.** `Fill(cards, t)`: the cards seen by the end of turn `t` (no board), each counting its bucket value
from the assignment above if it is a land or a spell castable on turn `t` (mana = `min(lands, t)` + the mana Auras
cast on earlier turns; white pips need as many white sources, a Sprawl on a Forest host and a Wild Growth on a white
land count; green needs a green source; Force of Vigor is castable by pitching another green card). **usable** = the
number of such cards.

**The hand's keep value.**
`value(hand) = E_draws[ (1/4) * sum_{t=1..4} Fill(hand + draws by turn t, t) ] + r * E_draws[ usable at turn 4 ]`.
- The opening horizon is turns 1-4 (`kHorizonTurn = 4`): the turn a 4-mana lock piece is due on curve. **Play/draw
  aware:** 3 draws on the play, 4 on the draw, and turn `t` sees `t-1` / `t` of them.
- Averaging over the turns prices TEMPO: a hand that casts nothing until turn 4 scores below one that develops from
  turn 1-2 (a 1-lander full of lock pieces is not rescued by the draws in which its lands arrive late).
- **`r`, the value of a card beyond the horizon, is derived, not tuned:** `r = E[Fill at turn 4] / E[usable at turn 4]`
  over fresh 7s of the deck -- the mean value of a usable card. It prices the card a mulligan loses (an opening-only
  measure saturates: by turn 4 the quotas are mostly filled either way, so without `r` a 6 looked as good as most 7s
  and the keep rate fell to ~56%). Counting only USABLE cards keeps a stuck hand from claiming card value it cannot
  spend. Measured `r`: 0.69 - 0.74 by opponent and seat.

**The keep criterion.** After `m` mulligans the dealt 7 is reduced by the shed (`m` cards bottomed) and
`keep iff value(kept) >= W[m+1]`, `W[m] = E over fresh 7s [ max(value(shed m of the 7), W[m+1]) ]`, a forced keep at
4 cards. Monte Carlo: 4,000 fresh 7s x 8 draw samples per table (cached per opponent terms x deck composition x
play/draw), 256 draw samples for the hand being decided, fixed seeds (a decision is a pure function of the hand, the
deck, the opponent and the seat).

**Named constants (no free keep threshold):** the curves of section 4 (USER-owned), `kHorizonTurn = 4` (the deck's
curve turn), the stand-in discounts 0.75 / 0.5. Calibration plan: the paired disagreement A/B (section 8) gives the
win% of NEW vs OLD on exactly the hands where they differ, split by kind (NEW keeps / OLD mulligans, the reverse, and
bottom changes); a kind that loses points at the constant that drives it (horizon / `r` for keep-vs-mulligan, the curves
for bottoms). Never tuned by keep rate.

**Seam for other decks.** A deck with a bucket discard policy (Cyclone, Midrange Burn, Stompy, Merfolk) opts in by
implementing `bucketkeep::Model` (`Kept(hand, k)` = its shed applied; `Fill(cards, turn)` = its curves + castability).
Nothing else is generalised (stopgap).

## 6. Engine change (duel-only, opt-in)

- `DecisionProvider::KeepFloorState(state, hand, m, on_play)` (default: forwards to `KeepFloor`) -- what
  `HandleMulligan` asks, so a provider can see the whole deck (hand + library).
- `DecisionProvider::BottomByProvider(state, count, bottom)` (default false) -- consulted first in `BottomCards`, after a
  forced replay and an external chooser (which keep control).
- `EnchantedEveningDuel` overrides both plus `CleanupDiscardCandidates` / `CleanupDiscardShedOrder` (the put-back
  default follows) and `DuelMulliganKey` (adds the opponent terms: the keep depends on the opponent).
- Lever `MTG_DUEL_EE_HANDEVAL` (heurarm `DUEL_EE_HANDEVAL`), **DEFAULT ON** (the USER's decision); `=0` is the A/B
  control arm (goldfish discard, profile keep, clairvoyant bottom).
- **Scope.** Goldfish and control games keep the goldfish provider (DuelRunner stamps the duel class only on duel
  sides); EE is goldfish-disabled (`Enchanted Evening.modes.json`). Every other provider inherits the byte-identical
  defaults. The regression suite should not move.
- **No greedy in the search window:** the mulligan and bottom happen before turn 1, outside any search; the cleanup
  discard already took the provider's front (width 1) for every deck.
- **nckeep (duel-nc.md 7.9):** for an EE opponent call `eehand::Decide(deck, dealt7, m, on_play, TermsFor(<EE's view of
  us>))` then `BottomKeep`. Owed in that branch.

## 7. Offline numbers (20,000 random 7s; `scripts/duel_ee_handeval_offline.py`, output `logs/duel/ee-handeval-offline.txt`)

"Old" = EE's profile rule (1-5 lands, a spell, and at 7 / 6 cards >= 2 lands plus a spell of MV <= 2; the clairvoyant
old bottom cannot be evaluated offline). The 6-card columns compare the keep decision on a fresh 7 after the bottom.

| opponent | seat | W1 / W2 / W3 | r | 7s keep new | 7s keep old | 7s disagree (new keep & old mull / new mull & old keep) | 6s keep new | 6s keep old | 6s disagree |
|---|---|---|---|---|---|---|---|---|---|
| Stompy | play | 9.882 / 8.816 / 7.338 | 0.719 | 68.1% | 63.6% | 22.8% (13.6 / 9.2) | 77.9% | 63.3% | 22.7% |
| Stompy | draw | 10.727 / 9.800 / 8.484 | 0.708 | 69.0% | 63.6% | 24.2% (14.8 / 9.4) | 80.3% | 63.3% | 24.7% |
| Merfolk | play | 9.863 / 8.787 / 7.306 | 0.716 | 68.6% | 63.6% | 23.0% (14.0 / 9.0) | 78.5% | 63.3% | 22.9% |
| Merfolk | draw | 10.710 / 9.770 / 8.450 | 0.703 | 69.9% | 63.6% | 24.7% (15.5 / 9.2) | 81.3% | 63.3% | 24.9% |
| Cyclone | play | 10.002 / 8.848 / 7.366 | 0.711 | 75.2% | 63.6% | 22.9% (17.2 / 5.7) | 80.2% | 63.3% | 23.7% |
| Cyclone | draw | 10.895 / 9.868 / 8.529 | 0.692 | 78.2% | 63.6% | 25.1% (19.8 / 5.2) | 83.6% | 63.3% | 25.9% |
| MBurn | play | 9.815 / 8.772 / 7.293 | 0.737 | 62.4% | 63.6% | 24.6% (11.7 / 12.9) | 76.8% | 63.3% | 22.8% |
| MBurn | draw | 10.589 / 9.672 / 8.355 | 0.719 | 63.6% | 63.6% | 26.7% (13.3 / 13.4) | 79.5% | 63.3% | 24.8% |

Examples vs Stompy on the play (value; sorted hand):

- NEW keeps, OLD mulligans:
  - `(10.55, ['Forest', 'Forest', 'Idyllic Tutor', 'Opalescence', 'Windswept Heath', 'Windswept Heath', 'Wooded Foothills'])`
  - `(10.0, ['Calming Verse', 'Force of Vigor', 'Forest', 'Idyllic Tutor', 'Temple Garden', 'Windswept Heath', 'Wooded Foothills'])`
  - `(11.01, ["Enchantress's Presence", 'Force of Vigor', 'Forest', 'Forest', 'Parallax Wave', 'Temple Garden', 'Wooded Foothills'])`
  - `(10.75, ['Force of Vigor', 'Forest', 'Forest', 'Opalescence', 'Opalescence', 'Windswept Heath', 'Wooded Foothills'])`
  - `(10.41, ["Enchantress's Presence", 'Forest', 'Opalescence', 'Plains', 'Sunpetal Grove', 'Temple Garden', 'Wooded Foothills'])`
- NEW mulligans, OLD keeps:
  - `(8.35, ['Enchanted Evening', 'Exploration', 'Forest', 'Idyllic Tutor', 'Parallax Wave', 'Parallax Wave', 'Windswept Heath'])`
  - `(8.09, ['Calming Verse', 'Enchanted Evening', "Enchantress's Presence", 'Opalescence', 'Plains', 'Sterling Grove', 'Windswept Heath'])`
  - `(9.47, ['Enchanted Evening', 'Force of Vigor', 'Forest', 'Forest', 'Forest', 'Forest', 'Sterling Grove'])`
  - `(9.56, ["Enchantress's Presence", 'Force of Vigor', 'Parallax Wave', 'Parallax Wave', 'Utopia Sprawl', 'Wooded Foothills', 'Wooded Foothills'])`
  - `(9.14, ['Calming Verse', "Enchantress's Presence", 'Force of Vigor', 'Forest', 'Idyllic Tutor', 'Sterling Grove', 'Temple Garden'])`

Examples vs MBurn on the play (value; sorted hand):

- NEW keeps, OLD mulligans:
  - `(10.6, ['Forest', 'Forest', 'Idyllic Tutor', 'Opalescence', 'Windswept Heath', 'Windswept Heath', 'Wooded Foothills'])`
  - `(10.4, ["Enchantress's Presence", 'Force of Vigor', 'Forest', 'Forest', 'Parallax Wave', 'Temple Garden', 'Wooded Foothills'])`
  - `(10.2, ['Force of Vigor', 'Forest', 'Forest', 'Opalescence', 'Opalescence', 'Windswept Heath', 'Wooded Foothills'])`
  - `(10.36, ["Enchantress's Presence", 'Forest', 'Opalescence', 'Plains', 'Sunpetal Grove', 'Temple Garden', 'Wooded Foothills'])`
  - `(10.54, ['Calming Verse', 'Forest', 'Forest', 'Idyllic Tutor', 'Parallax Wave', 'Plains', 'Wooded Foothills'])`
- NEW mulligans, OLD keeps:
  - `(8.36, ['Enchanted Evening', 'Exploration', 'Forest', 'Idyllic Tutor', 'Parallax Wave', 'Parallax Wave', 'Windswept Heath'])`
  - `(8.11, ['Calming Verse', 'Enchanted Evening', "Enchantress's Presence", 'Opalescence', 'Plains', 'Sterling Grove', 'Windswept Heath'])`
  - `(8.85, ['Enchanted Evening', 'Force of Vigor', 'Forest', 'Forest', 'Forest', 'Forest', 'Sterling Grove'])`
  - `(9.45, ["Enchantress's Presence", 'Force of Vigor', 'Parallax Wave', 'Parallax Wave', 'Utopia Sprawl', 'Wooded Foothills', 'Wooded Foothills'])`
  - `(8.51, ['Calming Verse', "Enchantress's Presence", 'Force of Vigor', 'Forest', 'Idyllic Tutor', 'Sterling Grove', 'Temple Garden'])`

Reading: NEW keeps more 7s than OLD (62-78% vs 64%) except against Midrange Burn, where the interaction cards are worth
little and the rate matches OLD; it keeps most vs Cyclone (Force of Vigor and Calming Verse are live). It keeps many more
6s (77-84% vs 63%) because the bottom removes the hand's least valuable card first. About a quarter of hands disagree, in
both directions: NEW keeps the 4-5-land hands with one or two lock pieces that OLD's "a spell of MV <= 2" clause refuses,
and mulligans the 2-land hands of uncastable 4-5 drops (and a 4-Forest hand without a white source) that OLD keeps.

## 8. The set6 instances and validation

The 16 EE openings of the set6 probe (`build/scratch/ctl-integrated/probe_ctlint5/trace`), old decision vs the new
policy (offline mirror; `value` vs `W`):

| game | EE seat, opp | m | dealt 7 | old | new (value vs W) | |
|---|---|---|---|---|---|---|
| CEN__Cyclone__EE__00 | B, vs Cyclone, play | 0 | Sunpetal Grove, Parallax Wave, Enchanted Evening, Wild Growth, Idyllic Tutor, Opalescence, Utopia Sprawl | mull | mull 9.40 vs W1 10.00 |  |
| CEN__Cyclone__EE__00 | B, vs Cyclone, play | 1 | Opalescence, Parallax Wave, Sterling Grove, Utopia Sprawl, Enchanted Evening, Plains, Calming Verse | mull | mull 6.46 vs W2 8.85, bottom Sterling Grove |  |
| CEN__Cyclone__EE__00 | B, vs Cyclone, play | 2 | Oblivion Ring, Wooded Foothills, Enchantress's Presence, Force of Vigor, Utopia Sprawl, Temple Garden, Wild Growth | KEEP, bottom Force of Vigor, Wild Growth | KEEP 9.86 vs W3 7.37, bottom Force of Vigor, Wild Growth |  |
| CEN__Cyclone__EE__01 | B, vs Cyclone, draw | 0 | Wild Growth, Temple Garden, Wild Growth, Forest, Utopia Sprawl, Opalescence, Plains | KEEP | KEEP 11.17 vs W1 10.90 |  |
| CEN__EE__Cyclone__00 | A, vs Cyclone, draw | 0 | Sunpetal Grove, Parallax Wave, Enchanted Evening, Wild Growth, Idyllic Tutor, Opalescence, Utopia Sprawl | mull | mull 10.85 vs W1 10.90 |  |
| CEN__EE__Cyclone__00 | A, vs Cyclone, draw | 1 | Opalescence, Parallax Wave, Sterling Grove, Utopia Sprawl, Enchanted Evening, Plains, Calming Verse | mull | mull 8.51 vs W2 9.87, bottom Sterling Grove |  |
| CEN__EE__Cyclone__00 | A, vs Cyclone, draw | 2 | Oblivion Ring, Wooded Foothills, Enchantress's Presence, Force of Vigor, Utopia Sprawl, Temple Garden, Wild Growth | KEEP, bottom Force of Vigor, Wild Growth | KEEP 10.67 vs W3 8.53, bottom Force of Vigor, Wild Growth |  |
| CEN__EE__Cyclone__01 | A, vs Cyclone, play | 0 | Wild Growth, Temple Garden, Wild Growth, Forest, Utopia Sprawl, Opalescence, Plains | KEEP | KEEP 10.57 vs W1 10.00 |  |
| CEN__EE__MBurn__00 | A, vs MBurn, draw | 0 | Force of Vigor, Windswept Heath, Opalescence, Opalescence, Sterling Grove, Forest, Forest | KEEP | KEEP 10.85 vs W1 10.59 |  |
| CEN__EE__MBurn__01 | A, vs MBurn, play | 0 | Temple Garden, Windswept Heath, Wild Growth, Opalescence, Sterling Grove, Wild Growth, Enchantress's Presence | KEEP | KEEP 11.99 vs W1 9.82 |  |
| CEN__EE__Merfolk__00 | A, vs Merfolk, draw | 0 | Idyllic Tutor, Opalescence, Windswept Heath, Plains, Temple Garden, Plains, Parallax Wave | mull | KEEP 11.67 vs W1 10.71 | **changed** |
| CEN__EE__Merfolk__00 | A, vs Merfolk, draw | 1 | Opalescence, Wild Growth, Forest, Temple Garden, Sunpetal Grove, Opalescence, Opalescence | KEEP, bottom Forest | KEEP 10.93 vs W2 9.77, bottom Opalescence | **changed** |
| CEN__EE__Merfolk__01 | A, vs Merfolk, play | 0 | Calming Verse, Idyllic Tutor, Windswept Heath, Windswept Heath, Force of Vigor, Utopia Sprawl, Opalescence | KEEP | KEEP 10.49 vs W1 9.86 |  |
| CEN__EE__Stompy__00 | A, vs Stompy, draw | 0 | Temple Garden, Enchanted Evening, Sterling Grove, Parallax Wave, Idyllic Tutor, Opalescence, Utopia Sprawl | mull | mull 10.52 vs W1 10.73 |  |
| CEN__EE__Stompy__00 | A, vs Stompy, draw | 1 | Windswept Heath, Calming Verse, Wooded Foothills, Sterling Grove, Enchanted Evening, Force of Vigor, Parallax Wave | KEEP, bottom Enchanted Evening | mull 9.54 vs W2 9.80, bottom Calming Verse | **changed** |
| CEN__EE__Stompy__01 | A, vs Stompy, play | 0 | Temple Garden, Windswept Heath, Wild Growth, Windswept Heath, Oblivion Ring, Plains, Wooded Foothills | KEEP | KEEP 10.15 vs W1 9.88 |  |
| CEN__MBurn__EE__00 | B, vs MBurn, play | 0 | Force of Vigor, Windswept Heath, Opalescence, Opalescence, Sterling Grove, Forest, Forest | KEEP | KEEP 10.10 vs W1 9.82 |  |
| CEN__MBurn__EE__01 | B, vs MBurn, draw | 0 | Temple Garden, Windswept Heath, Wild Growth, Opalescence, Sterling Grove, Wild Growth, Enchantress's Presence | KEEP | KEEP 12.48 vs W1 10.59 |  |
| CEN__Merfolk__EE__00 | B, vs Merfolk, play | 0 | Idyllic Tutor, Opalescence, Windswept Heath, Plains, Temple Garden, Plains, Parallax Wave | mull | KEEP 11.20 vs W1 9.86 | **changed** |
| CEN__Merfolk__EE__00 | B, vs Merfolk, play | 1 | Opalescence, Wild Growth, Forest, Temple Garden, Sunpetal Grove, Opalescence, Opalescence | KEEP, bottom Forest | KEEP 10.36 vs W2 8.79, bottom Opalescence | **changed** |
| CEN__Merfolk__EE__01 | B, vs Merfolk, draw | 0 | Calming Verse, Idyllic Tutor, Windswept Heath, Windswept Heath, Force of Vigor, Utopia Sprawl, Opalescence | KEEP | KEEP 11.38 vs W1 10.71 |  |
| CEN__Stompy__EE__00 | B, vs Stompy, play | 0 | Temple Garden, Enchanted Evening, Sterling Grove, Parallax Wave, Idyllic Tutor, Opalescence, Utopia Sprawl | mull | mull 8.91 vs W1 9.88 |  |
| CEN__Stompy__EE__00 | B, vs Stompy, play | 1 | Windswept Heath, Calming Verse, Wooded Foothills, Sterling Grove, Enchanted Evening, Force of Vigor, Parallax Wave | KEEP, bottom Calming Verse | mull 8.30 vs W2 8.82, bottom Calming Verse | **changed** |
| CEN__Stompy__EE__01 | B, vs Stompy, draw | 0 | Temple Garden, Windswept Heath, Wild Growth, Windswept Heath, Oblivion Ring, Plains, Wooded Foothills | KEEP | mull 10.63 vs W1 10.73 | **changed** |

(Seats are read from the duel record, `sides.<seat>.onPlay`: in these games seat A was on the draw in gi7000 / gi7010.)
Changed decisions (a row after a changed m0 KEEP is moot in that game; it is listed because the hand is dealt again
under the other seat or arm):
- **EE-Merfolk g1, both seats (the review's complaint):** the Opalescence + Wave + Idyllic Tutor 4-lander is a KEEP
  (margin +0.96 on the draw, +1.34 on the play); OLD's profile rule mulliganed it. If it were mulliganed, the six bottoms
  the third Opalescence, not the Forest.
- **EE-Stompy g1 seq 3, both seats: the 2-fetch six goes to five** (-0.26 on the draw, -0.52 on the play; OLD kept it and
  bottomed Evening in one seat, Calming Verse in the other). If it were kept, the bottom is Calming Verse in both seats
  (Evening fills its lock slot, Verse is a 0.12 enchantment answer against Stompy).
- **Stompy-EE g2 (EE on the draw): five lands + Wild Growth + O-Ring is a mulligan (-0.10, borderline;** a keep on the
  play, +0.3). Six mana sources (one beyond the quota, which carries no residual), no lock piece, no tutor, one answer.

The margins come from the offline mirror (256 draw samples, other seeds than the C++ Monte Carlo; the sample-to-sample
spread is about +-0.1, so a margin under ~0.1 is a coin flip).

**Engine re-run (the built binary, `build/scratch/keeppolicy/`, 5 games x both arms, probe settings).** The engine made
the decisions the mirror predicts in every game.

| game (EE seat) | NEW opening | OLD opening | NEW result | OLD result |
|---|---|---|---|---|
| EE-Merfolk 00 (draw) | kept the 4-lander | mulled to 6, bottomed a Forest | lost, round 4 | lost, round 4 |
| Merfolk-EE 00 (play) | kept the 4-lander | mulled to 6, bottomed a Forest | **WON, round 8** | lost, round 5 |
| EE-Stompy 00 (draw) | mulled the 7 (1 land), the six and the 5-card hand (Opalescence, Sprawl, 3 Presence, Sunpetal Grove, Wave: one land and no Forest for the Sprawl); kept 4: Sunpetal Grove, Wooded Foothills, Utopia Sprawl, Parallax Wave | kept the six, bottomed Evening | lost, round 8 | lost, round 5 |
| Stompy-EE 00 (play) | the same sequence (same EE seed), kept 4 | kept the six, bottomed Calming Verse | lost, round 6 | lost, round 4 |
| Stompy-EE 01 (draw) | mulled the 5-land hand; kept 6 (2 Forest, Foothills, Force of Vigor, Presence, Wave; bottomed the second Force of Vigor) | kept the 5-land hand | lost, round 4 | lost, round 5 |

Verdicts: the Merfolk keep is right (it is the review's hand, and it won once in two seats where OLD's six lost both).
The EE-Stompy six -> five is the policy's call in both seats; its cost was a 4-card keep after a genuinely unkeepable
5-card hand, and OLD's six lost both games anyway, so one game settles nothing: it is the case for the A/B. The 5-land
mulligan on the draw is a coin flip by the measure (-0.10) and lost one round sooner; also for the A/B. The bottoms
(third Opalescence over a land, the second Force of Vigor, the four-card keep) follow the shed.

- **Unit tests** `test/unit/test_duel_ee_handeval.cpp`: opponent terms and interaction values, the curves on fixed
  hands (lock duplicates, the tutor stand-in, interaction ranking per opponent), quotas net of board, the LOCKED order,
  the per-turn fill, the mulligan tables vs the offline mirror (tolerance), the set6 keep (both seats, every opponent)
  and both set6 bottoms, the opponent-dependent shed, the forced keep at 4 and the 7-land mulligan, the in-game board
  term, and the duel class hooks with the lever off.
- **Build / re-run:** see Status.
- **Paired disagreement A/B** (`scripts/duel_ee_keep_ab.py`, job files `build/scratch/bigq/jobs/NN-ee_keep_*.job`):
  arms NEW / OLD differ only in `MTG_DUEL_EE_HANDEVAL` on EE's side; EE vs Stompy / Merfolk / Cyclone / Midrange Burn,
  both seats, probe settings (b20, turn budget 100 ms, NC K=8). Stage 1 **screen**: every seed in both arms at
  `max_turns 1` (NEW's keep and bottom and OLD's keep do not depend on max_turns; OLD's clairvoyant bottom does, so any
  seed where OLD mulligans is selected). Stage 2 **select + play**: full games, both arms, only for seeds whose EE kept
  hand differs (or OLD mulliganed). 60 seeds x 4 opponents x 2 seats = 480 screen games per arm; ~180 selected pairs =
  ~360 full games at ~0.36 core-h per EE game = ~130 core-h. Paired SE ~5pp on the pooled win%. The report prints per
  cell and pooled NEW-OLD win% and every pair's openings for reading the changed decisions (FIX-COMMON: judge each
  change). Split the result by disagreement kind for the calibration of section 5.

## 9. Eventual approach

**Target: a learned opening-hand win% model** (per deck, against the opponent). win% ~ hand features (this policy's
bucket fills per bucket, lands, white sources, the lock pair, interaction x opponent factor, play/draw, mulligan
count), trained on the duel games played anyway (A/Bs, review sets, census). Keep iff predicted win%(hand) >= predicted
win% of a mulligan (the same `W` recursion with the model in place of the bucket value). Refreshes as play improves
(retrain on recent games). **Selection bias:** mulliganed 7s are never played; fix with an EXPLORATION rate in non-test
runs (never in a measured A/B arm): with probability 10% flip the decision on hands within a margin of the boundary.
Data need ~400-800 games per deck. A duel keep TABLE on win% is the exact but expensive alternative (~10^4 duel games
per deck; only for contested buckets). **The control-mode delay measure** (how much an answer slows the opponent's
goldfish kill, `docs/design/control-scoring-mode.md`) is a PRIOR for the interaction factors, not a foundation (it is
timing-dependent, non-additive, ignores the opponent's interaction and measures delay, not win%).

**The bridge: a `[duel-keep]` log line (proposed, not implemented).** One machine-readable stderr line per side at the
end of DuelRunner `begin()`: every 7 seen (names), the bottom, the policy's value and `W[m+1]` at each decision, play /
draw, the opponent deck, and (joined by job + gi with the `[duel]` line) the result. That is the training row of the
learned model, and the exploration margin is `value - W`.

**The OPPONENT ADJUSTMENT LAYER over a future general keep profile** (USER: "whatever profile we get will not have any
idea of the effectiveness of certain cards against certain decks"). Whatever general (matchup-agnostic) duel keep
profile or table we get prices each card at its average effectiveness over the field. The layer shifts its decision on
marginal hands by the opponent:
- **What the profile must expose:** a keep MARGIN per hand (keep value minus mulligan value, in the profile's units)
  with a confidence (its standard error), not just keep / mulligan.
- **The shift:** `margin' = margin + k * sum over the hand's control cards of adj(card, opp)`, with
  `adj(card, opp) = value(card, opp) - mean over the field of value(card, .)` (section 3c: removal from what it can hit,
  counters / discard from dependency, lateness, dig, resilience, life cost). Only the DEVIATION enters, because the
  general profile already counts the average. Applied only where it can change the decision (|margin| below ~2 SE).
- **Sizing `k`:** in the margin's units, calibrated from duel results of DISAGREEMENT hands (the layer's decision vs the
  profile's), the same paired design as section 8; until calibrated, `k` = the profile's value of one card x the
  interaction curve.
- **Code seam:** the opponent term is callable on any card (`eehand::CardAnswerTerm`, `InteractionValue`), independent of
  EE's buckets; the layer needs only that and the profile's margin.
- Per-deck-category profiles would be more accurate but are not realistic to generate (USER); the deviation layer is
  the substitute.

**Staged path:** now = this bucket policy per deck (EE; the next deck when the A/B is read); mid = the learned model
(trigger: ~500 logged duel games per deck with the `[duel-keep]` line and exploration on), with the opponent layer
when a general profile exists; end = a contested-bucket duel table only where the model's margin is thin.

## 10. The other four decks (short)

- **Stompy:** the USER bucket policy (4 mana / 2 threats / 1 enabler) has an explicit keep set; its utility form is the
  quota position (in-quota 1, surplus small). The goldfish keep table mulligans strong 7s to 4-5 (set6 Stompy-MBurn,
  Stompy-Merfolk): the table should yield to the evaluator in duels.
- **Merfolk:** the USER quota policy (one 1-drop, 3 lords/Image, 3-4 sources) sheds Sink into Stupor / Spreading Seas
  FIRST (goldfish). In a duel both are interaction: they need opponent terms (Sink: any nonland permanent bounce; Seas:
  land hate vs colour need).
- **Cyclone:** already scalar (keep-need tiers); `MTG_DUEL_DELUGE_RANKS` gives Toxic Deluge duel tiers. The set6 binning
  of Deluge hands is the goldfish keep table, so the fix is the table yielding to the tiers' value, with Deluge's term
  from the opponent's creature density (the same `AnswerDensity`).
- **Midrange Burn:** the duel class keeps the goldfish policy; at an opening hand Searing Blaze / Price read "dead"
  (empty board). Opponent terms from the decklist (creatures; nonbasic lands) fix that. Beyond lands, little matters
  for Burn's keep: 2-4 lands with any 1-drop or burn is a keep; the set6 mulligans to 3 are the goldfish table
  (built at d1, 1 ms, 30 games).

## 11. Open questions for the USER (each with the default taken)

1. **The curves and quotas of section 4** (USER-owned; implemented as PENDING USER REVIEW). Default: as tabled -- mana
   1.00 / 1.00 / 0.85 / 0.50 / 0.30 (quota 5, 2 white), lock duplicates 0.20 / 0.30 (Opalescence) / 0.20 then 0.05,
   interaction {1.0, 0.6, 0.25} x the class value, Exploration 0.40 land-heavy / 0.10, off-bucket 0.15.
2. **Two reorderings of the 11-26 ladder that the curves imply** (section 4, "Where the curves reorder"): (a) a strong
   interaction card (O-Ring vs Stompy / Merfolk, 0.80) is kept over the 4th and 5th mana source; (b) a tutor or a
   Presence standing in for a missing lock piece (0.75 / 0.50) is shed before lands 1-3, where 11-26 put it just below the
   real piece. Default: the curves (the later ruling) win.
3. **The keep's named constants:** `kHorizonTurn = 4` (the turn a 4-mana lock piece is due), the stand-in discounts 0.75
   (tutor) / 0.5 (Presence). Default: as stated, to be checked against the A/B split by disagreement kind; never tuned
   by keep rate.
4. **The changed set6 Stompy decisions (section 8).** (a) The EE-Stompy 2-fetch six now goes to five in both seats
   (-0.26 draw / -0.52 play; OLD kept it); in the engine re-run that led to a 4-card keep after an unkeepable 5-card hand
   (both arms lost). (b) Stompy-EE g2 (draw): five lands + Wild Growth + O-Ring is now a mulligan (-0.10, a coin flip).
   Default: follow the policy and let the A/B judge; a loss pattern on (a) points at the tempo weighting
   (`kHorizonTurn`, the turn average), on (b) at the overflow residual.
5. **The interaction class values** (section 3b): removal / type hate base 0.4 with a 0.1 - 2.0 opponent clamp; counters
   0.4 and discard 0.35 with a weak 0.8 - 1.2 clamp ("counterspells and discard are almost generically useful").
   Default: as stated; only removal and type hate are live in EE.
6. **The counter / discard factor model (section 3c, doc only).** The sanity table's outliers to check: Merfolk's counter
   factor floors at 0.30 (Cavern of Souls + Aether Vial), Midrange Burn's Thoughtseize at 0.19 (the life cost), CMC
   Burn's Inquisition at 0.11 (MV <= 3 legal share). Default: as sketched; nothing in play reads it yet.
7. **Field weighting for the deviation form** (section 3c / 9): a plain mean over the small set, or weighted by how often
   each deck is met. Default: plain mean over the small set.
8. **Exploration rate for the eventual learned model** (section 9): 10% flips within a margin of the boundary, non-test
   runs only. Default: as stated, when the model is built.
9. **Next deck to opt in to the bucket seam** (section 10). Default: none until the EE A/B is read; then Merfolk (its
   goldfish shed throws away Sink into Stupor and Spreading Seas first, which in a duel are interaction).

## Status (2026-12-27)

- **Code:** `wip/duel-keeppolicy` (tip in the commit log). `src/ai/duel/BucketKeep.{h,cpp}` (stopgap keep driver, the
  seam), `src/ai/duel/EeHandEval.{h,cpp}` (EE buckets + general opponent term), `EnchantedEveningDuel.cpp` hooks, the
  predecessor's engine hooks unchanged (`KeepFloorState`, `BottomByProvider`), lever `MTG_DUEL_EE_HANDEVAL` default ON.
- **Offline mirror:** `scripts/duel_ee_handeval_offline.py` (`--selftest` prints the pinned hands), output
  `logs/duel/ee-handeval-offline.txt` (20,000 random 7s and 6s per opponent and seat, tables 4,000 x 8).
- **Build + unit tests:** burst `keeppolicy` on d09f5a605: build OK; unit tests 5894 / 5895 -- the one failure was WP22 X1 expecting the old EE mulligan key without the `|eeh=` suffix; fixed in the test (20539049c), to be confirmed by the next burst.
- **Set6 re-run** (`build/scratch/keeppolicy/run.sh`, box lane): done (section 8): the engine matches the mirror in every game; NEW won one game OLD lost (Merfolk-EE 00), no game the other way.
- **A/B:** job files `build/scratch/bigq/jobs/44-ee_keep_screen.job` / `45-ee_keep_ab.job` (binary
  `build/scratch/bigq/ee_keep_ab/mtg.kab`): binary copied (sha256 e0e76b21f3ef06f9..., the d09f5a605 build); job files refreshed and held as `.pending` for the coordinator to enable.
