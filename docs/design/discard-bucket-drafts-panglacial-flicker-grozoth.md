# DRAFT cleanup-discard bucket policies: Panglacial Ramp, Flicker, Grozoth

**Status: DRAFT, 2026-12-31, for the USER's review. Panglacial Ramp and Flicker are built DEFAULT OFF and measured
(2027-01-01, last section); Grozoth is not built.** Every rule here is the agent's judgement unless
it is marked **USER** with a quote and its source.

Why now. USER 2026-12-31 (`docs/design/decks-landing-claude-20261231.md`): *"Maybe we should also try to enable the
discard heuristic bottoming for any tough decks like this in the meantime?"* None of these three decks has a keep table,
so every mulligan bottom plays each candidate out as a full game. One authored policy would serve both the cleanup
discard and the bottoming (`docs/design/bucket-bottoming-test-lever.md`). None of the three providers has a discard
policy today, so all three use the generic "most expensive card first" rule at cleanup.

What is expected of it. USER 2026-12-27: *"The purpose of doing this stage early is to cover us prior to having a mulligan
profile with a sensible set of rules. We don't expect it to be perfect."* The keep-or-mulligan decision is not touched.

## How to read each policy

* **Keep lines** decide. They are filled from the top, each with one card. A permanent already on our battlefield fills
  its line. A line whose condition fails, or that has no card, is skipped.
* **The first card to go** is a card no line wanted, taken in the **shed order**. When every card has a line, the card on
  the lowest filled line goes.
* **The shed order** also breaks ties inside a line: the card nearer the end of the list is kept. It has every mainboard
  card once, so nothing depends on hand order. The USER has said a discard policy may stay in buckets and *"it doesn't
  require one item per line"* (`docs/design/discard-bucket-drafts-curses-pw-triple.md:292-294`). The list is here to
  settle ties, and the keep lines are the part to review.
* **Lands are picked by colour first**, then by the shed order. A fetchland counts as every colour it can find.
* **Only visible cards are read:** our hand, our board, and the opponent's board and life. Never library order or the
  opponent's hand.
* **Bottoming is not discarding.** A bottomed card stays in the library, where any search can still find it. A discarded
  card is gone. This matters for Panglacial Wurm and for Grozoth's one-of creatures.
* Bottoming 1, 2 or 3 cards means keeping 6, 5 or 4 of the seven.

---

## Panglacial Ramp (SUPERSEDED: do not use)

**The USER had already written this deck's buckets (2026-12-27) and uses those instead (USER 2027-01-01: *"I would rather
you just use what I provided"*).** They are `panglacialshed` in DecisionProviders.cpp; rulings and measurement are in
`analysis-Panglacial Ramp.md`. The code for the draft below was removed; its text stays only as the record of what was
measured here.

**The plan.** Lands and Mirari's Wake into a lethal Debt to the Deathless, with Panglacial Wurms cast from the library
during a search. Seven lands and one Wake make 14 mana, which is Debt for X = 10: exactly 20 life. In Two-Headed Giant
(30 life) X = 8 is enough, so six lands and a Wake.

**Where it discards.** Almost never at cleanup: 2 real discards in 400 games at depth 3, both already best as played
(`docs/design/analysis-Panglacial Ramp.md:107`). The policy is in practice a bottoming policy.

**USER rulings used**
* Colours: *"I would generally aim for 2 of each black and white so you can guaranteed cast Debt, at the same time getting
  a good amount of green for Wums and other spells. At least 2 green is the priority early but you should usually get
  shocklands in goldfishing."* (`analysis-Panglacial Ramp.md:74`). It was given for land searches; using it to choose
  which lands stay in hand is the agent's extension.
* Burgeoning: *"it doesn't help cast anything this turn"* (same file, line 89). That was about cast order.

**Keep lines (filled from the top)**
1. First coloured land, making green.
2. Second coloured land.
3. Third land. Krosan Verge fits here: it needs two other mana to crack, and then it is a land ahead.
4. Mirari's Wake, the first one.
5. A ramp spell (Cultivate, else Kodama's Reach), while board and hand hold fewer than seven lands.
6. Fourth land.
7. One extra-land enchantment (Exploration, else Burgeoning), only if at least three lands are kept to feed it.
8. Debt to the Deathless, the first one.
9. Panglacial Wurm, one copy, **only when our board already makes six or more mana** (castable from hand next turn).
10. Fifth land.
11. A second ramp spell, under the same seven-land limit.
12. Sixth land.
13. Seventh land.

Colour order for the land lines: two green, one white, one black, second white, second black.

**Shed order (first to go at the top)**
<!-- order:Panglacial Ramp -->
1. Farewell
2. Panglacial Wurm
3. Burgeoning
4. Exploration
5. Swamp
6. Plains
7. Forest
8. Indatha Triome
9. Godless Shrine
10. Krosan Verge
11. Temple Garden
12. Overgrown Tomb
13. Windswept Heath
14. Verdant Catacombs
15. Debt to the Deathless
16. Kodama's Reach
17. Cultivate
18. Mirari's Wake
<!-- end -->

Reasons for the less obvious places:
* Farewell is first because the AI never casts it (`analysis-Panglacial Ramp.md:35`).
* The Wurm is second because the deck wants it in the library, where a search can cast it. In an opening hand it is a
  seven-drop. Bottoming it loses almost nothing.
* A second Exploration or Burgeoning runs out of lands to play.
* Cultivate and Kodama's Reach do the same thing here. Cultivate is kept only to match the approved cast order.
* The fetchlands are kept longest among lands: each finds a dual, and each is a search that can cast a Wurm.

**State rules**
* **Lethal Debt.** If next turn's mana from our board plus one held land pays a Debt that kills, one Debt goes to the top.
* **Second Wake.** With a Wake out, a second is worth keeping (three mana per land), so it stays last in the shed order.

**On an empty board (bottoming).** Line 9 and both state rules do nothing.
* Bottom 1: up to four lands, a Wake, a ramp spell, and an extra-land enchantment if there is room.
* Bottom 2: three lands, Wake and a ramp spell. With no Wake or no ramp spell, a fourth land.
* Bottom 3: three lands and a Wake (or a ramp spell).

**Worked hands**

| Seven cards | Bottom 1 | Bottom 2 |
|---|---|---|
| Forest, Windswept Heath, Krosan Verge, Exploration, Mirari's Wake, Cultivate, Panglacial Wurm | Panglacial Wurm | Panglacial Wurm, Exploration |
| Temple Garden, Verdant Catacombs, Swamp, Plains, Forest, Burgeoning, Debt to the Deathless | Plains | Plains, Debt to the Deathless |
| Overgrown Tomb, Forest, Cultivate, Kodama's Reach, Debt to the Deathless, Debt to the Deathless, Mirari's Wake | Debt to the Deathless | Debt to the Deathless, Kodama's Reach |

**Questions for the USER**
1. Is the first Debt less important than the fourth land? *Default: yes. There are four Debts, and the Wurms can also win.*
2. In an opening hand, is a second Mirari's Wake worth less than a fifth land? *Default: yes.*

---

## Flicker (REORDERED BY THE USER 2027-01-01; the built order)

USER: *"I would move Panharmonicon earlier. [...] In general we should try to do breakpoints by total mana, not what type of
source they are because that is too complex. [...] I might do 3 mana (with a bird preferably) -> cheap ETB creature ->
Blinker -> mana 4 -> second ETB creature -> Panharmonicon -> 5th mana -> 2nd Blinker or additional ETB. Arguably the blinker
could go before mana 5 if we have nothing in hand costing 5+."* Then: *"Well rather total mana, but also colour coverage.
Very occasionally we'll need to keep buckets open when we are missing important colours."*

Built order, first kept first:
1. Mana to three: a green land, a second land, a Birds, else a third land. Chancery counts two.
2. Any source of a colour we are still missing, even past three mana: with every source of ours, some creature in the deck could
   not have its coloured cost paid. In this list that means two green sources (Acidic Slime) and a white and a blue source at the
   same time (Soulherder, Reflector Mage).
3. Enter-effect creature costing three or less: castable first, then the cheapest (a two-mana Wall).
4. First blinker: Soulherder, Thassa, Teleportation Circle, Venser.
5. Mana to four.
6. Second enter-effect creature, the closest to castable.
7. First Panharmonicon.
8. Second blinker, if nothing in hand costs five or more.
9. Mana to five.
10. Second blinker otherwise.
11. Another enter-effect creature.

Past three mana a land comes before a second Birds (USER 2027-01-01: *"Yes, I would say past 3 mana a land is kept over a
birds. Usually we want to curve out. [...] When we are flooding I would probably keep the second birds over a 5th land. So we
would keep 2 birds and 4 lands, but that is only when we are missing a number of our pieces."*). Built as: a second Birds no
mana line needs is shed right after the surplus lands, before every piece. The USER on "missing" colours: *"It means we
are missing enough colours on the field to cast a creature in the deck even if we leverage all of our mana sources."* The shed order and both state rules below are otherwise unchanged ("Late Birds" now counts
mana). Both flags are DEFAULT ON. The keep lines,
worked hands and questions below are the superseded first draft, and the measurement at the end is of that draft.

**The plan.** Creatures with useful enter effects, plus something that blinks them every turn. Soulherder is the best of
those because it also grows. The deck wins by attacking, sometimes helped by Acidic Slime taking every opposing land.

**Where it discards.** The Stage 4 discard analysis ended "status quo OK"
(`docs/design/checkpoint-flicker-analysis.md:337`), so cleanup is not a known problem. Bottoming is the main use.

**USER rulings used.** All of these are about blink targets or fetching. Turning them into a hand ranking is the agent's
reading.
* *"Thragtusk should probably always be one of the options if it is out, but for the walls it depends a bit on how much we
  need cards."* (`docs/design/analysis-Flicker.md:2842`)
* *"we should prune less desirable options like Reflector Mage or Birds as flicker targets"* (line 903). Later, on the
  Mage: *"It is small value, but better than something with no value."* (line 1196)
* Acidic Slime: *"In a real game it is great, but it might be too weak here."* (line 905), then *"let's keep it normal for
  the time being"* (line 1197).
* Colours, from the fetch ranking: *"getting the first Green White Blue in that priority order and then the second green
  white blue"* (line 2777), and *"We don't particularly need more than 2 of each colour"* (line 2855).

**Keep lines (filled from the top)**
1. First land, making green, not Azorius Chancery (it must return a land).
2. Second land. Chancery is allowed here if nothing else is left.
3. One Birds of Paradise, if a kept or played land makes green, while we have fewer than five mana sources.
4. One blinker, net of our board: Soulherder, else Thassa, else Teleportation Circle, else Venser.
5. Third land, if line 3 did not keep a Birds.
6. First creature with an enter effect, three mana or less if possible. If the hand has fewer than three lands, a Wall we
   can cast comes first, because it digs for a land.
7. Birds of Paradise, if line 3 was skipped because we have no green yet.
8. Third land, if still missing.
9. Second creature with an enter effect. The one closest to castable, then Thragtusk, Aether Channeler, Acidic Slime,
   Reflector Mage, Wall of Blossoms, Wall of Omens.
10. Fourth land.
11. Fifth land.
12. A second Birds, while we have fewer than five mana sources.
13. A second blinker.
14. One Panharmonicon, net of our board.

"Closest to castable" counts missing colours plus mana short of our sources and one more land drop.

**Shed order (first to go at the top)**
<!-- order:Flicker -->
1. Island
2. Plains
3. Azorius Chancery
4. Forest
5. Sunpetal Grove
6. Hinterland Harbor
7. Spara's Headquarters
8. Temple Garden
9. Breeding Pool
10. Windswept Heath
11. Misty Rainforest
12. Panharmonicon
13. Venser, the Sojourner
14. Wall of Omens
15. Wall of Blossoms
16. Reflector Mage
17. Teleportation Circle
18. Acidic Slime
19. Aether Channeler
20. Thassa, Deep-Dwelling
21. Thragtusk
22. Birds of Paradise
23. Soulherder
<!-- end -->

Reasons for the less obvious places:
* Lands come first because only surplus lands reach this list. The first five are held by the keep lines.
* Panharmonicon does nothing alone: four mana, and it needs creatures to follow.
* Venser is a five-mana one-of whose useful ability needs a board.
* The two Walls do the same thing. Blossoms is kept because green is the colour we reach first.
* Misty Rainforest stays longest because it can also find the Island. Both fetchlands reach all three colours.

**State rules**
* **Late Birds.** Once our board has five mana sources, a Birds in hand is shed right after surplus lands.
* **Lock in reach.** If the opponent has one or two lands in play and we have a blinker out, one Acidic Slime moves to the
  top. If the opponent also has exactly one creature, one Reflector Mage joins it. This reads only their board.

**On an empty board (bottoming).** Both state rules do nothing.
* Bottom 1: two lands and a Birds (or three lands), a blinker, and two more cards from: a creature with an enter effect,
  the next land, a second such creature.
* Bottom 2: two lands and a Birds (or three lands), a blinker and one creature with an enter effect.
* Bottom 3: two lands, a Birds (or a third land) and a blinker.

**Worked hands.** The first two are real mulligan-to-five hands from the ledger. In each, the ledger compares two bottoms,
and this policy picks the one that won sooner (`analysis-Flicker.md:2035-2042`). That is two games, chosen by trial games
that saw the real library, so it is a sanity check and not evidence of strength.

| Seven cards | Bottom 1 | Bottom 2 |
|---|---|---|
| Island, Plains, Birds of Paradise, Soulherder, Panharmonicon, Wall of Omens, Wall of Blossoms | Panharmonicon | Panharmonicon, Wall of Blossoms |
| Misty Rainforest, Windswept Heath, Plains, Birds of Paradise, Wall of Blossoms, Teleportation Circle, Venser | Venser | Venser, Plains |
| Temple Garden, Breeding Pool, Forest, Azorius Chancery, Thragtusk, Reflector Mage, Acidic Slime | Acidic Slime | Acidic Slime, Forest |

In the third hand the Forest goes because Chancery returns a land, which supplies the fourth land drop.

**Questions for the USER**
1. Is the blinker order right: Soulherder, Thassa, Teleportation Circle, Venser? *Default: yes.*
2. Is Panharmonicon really this low in an opening hand, below a second blinker? *Default: yes.*

---

## Grozoth

**The plan.** Bounce lands with Amulet of Vigor and extra land drops make seven to nine mana early. Tooth and Nail then
puts two huge creatures into play, and they attack next turn. With entwine it finds them itself.

**Where it discards.** Not measured: the ledger records no cleanup study. The likely case is after Grozoth enters and takes every
nine-drop into hand. Bottoming was 74% of time at depth 5 (`docs/design/analysis-Grozoth.md:343`).

**USER rulings and clarifications used**
* The ledger's record of the USER's strategy note (`analysis-Grozoth.md:1998-2010`, paraphrased there, not verbatim): Void
  Winnower plus Apex Altisaur is 21 power; Myojin only gets its counter when cast from hand; putting creatures from hand
  alone is useful when it sets up a win.
* The USER stressed that Nullstone Gargoyle also counters our own noncreature spells (line 1893, paraphrased).
* This deck's discard buckets were listed as pending the USER (line 87). That earlier draft was not found in this
  checkout's logs, so this one was written fresh.

**Keep lines (filled from the top)**

A *starter land* is any land that is not a bounce land. All six kinds here make or find green.
1. One starter land.
2. One bounce land. With none, a second starter land. With only one land in hand, Ancient Stirrings stands in.
3. Sol Ring.
4. One Amulet of Vigor. With none, Trinket Mage stands in, because it finds one.
5. One Tooth and Nail.
6. Third land, a starter if possible.
7. One extra-land card (Fastbond, else Exploration, else Azusa), if at least two lands are kept.
8. Trinket Mage, if line 4 did not take one.
9. Fourth land, a bounce land if possible.
10. One big creature: the last one in the shed order.
11. A second Amulet.
12. Fifth land.
13. Ancient Stirrings.
14. Mana Reflection.
15. A second big creature, but not a second Grozoth.
16. A second extra-land card of a different name.

The land lines stop once the lands on our board make nine mana (a bounce land counts as two), but one land always stays
in hand for the next drop. A starter plus a bounce land is worth more than it looks: the returned land is the third
drop, so two cards give land drops on turns 1 to 3 and three mana on turn 3.

**Shed order (first to go at the top)**
<!-- order:Grozoth -->
1. Nullstone Gargoyle
2. Blazing Archon
3. Iona, Shield of Emeria
4. Myojin of Life's Web
5. Grozoth
6. Azusa, Lost but Seeking
7. Exploration
8. Ancient Stirrings
9. Forest
10. Gemstone Mine
11. Temple Garden
12. Wooded Foothills
13. Windswept Heath
14. Breeding Pool
15. Azorius Chancery
16. Selesnya Sanctuary
17. Simic Growth Chamber
18. Mana Reflection
19. Apex Altisaur
20. Void Winnower
21. Terastodon
22. Fastbond
23. Trinket Mage
24. Tooth and Nail
25. Amulet of Vigor
26. Sol Ring
<!-- end -->

Reasons for the less obvious places:
* The first Grozoth sits above the smaller nine-drops because three mana turns it into Void Winnower (transmute). A
  **second Grozoth** goes right after Nullstone Gargoyle: the first one already finds it.
* Terastodon is the best single creature: one mana cheaper, and with three Elephants up to 18 power. Grozoth cannot find
  it (mana value 8).
* Simic Growth Chamber outranks the other bounce lands because Trinket Mage and transmute need blue.
* Fastbond with an Amulet and a bounce land gives two mana per replay for 1 life.

**State rules**
* **Useless copies first.** With Fastbond out, Exploration adds nothing. With Azusa out, a second Azusa is dead. Both are
  shed before everything else.
* **Myojin next turn.** If next turn's mana from our board plus one held land reaches nine with three green, and we hold
  two or more other creatures, Myojin moves to the top and those creatures stay.
* **Tooth and Nail next turn.** If it reaches seven but not nine mana (no entwine) and we hold Tooth and Nail, our two best
  creatures join the top lines, because it can only put in creatures already in hand.

**On an empty board (bottoming).** All state rules do nothing.
* Bottom 1: up to three lands, a mana artifact or Trinket Mage, Tooth and Nail, and an extra-land card.
* Bottom 2: two or three lands, a mana artifact or Trinket Mage, Tooth and Nail; an extra-land card if only two lands.
* Bottom 3: a starter land, a bounce land, a mana artifact or Trinket Mage, and Tooth and Nail.
* Big creatures usually go to the bottom. That costs little: Tooth and Nail can still find them all, and Grozoth all but
  Terastodon.
* **A hand whose only lands are bounce lands cannot be rescued.** A lone bounce land returns itself and never makes mana,
  so not even an Amulet can be cast. That is a keep decision, already with the USER (`analysis-Grozoth.md:392-394`).

**Worked hands.** The third is a real hand of that kind. The game bottomed Terastodon and Nullstone Gargoyle and had not
won by turn eight (`analysis-Grozoth.md:2119-2128`). This policy would keep Terastodon over Mana Reflection, which would
not have fixed it.

| Seven cards | Bottom 1 | Bottom 2 |
|---|---|---|
| Breeding Pool, Simic Growth Chamber, Amulet of Vigor, Exploration, Tooth and Nail, Grozoth, Blazing Archon | Blazing Archon | Blazing Archon, Grozoth |
| Gemstone Mine, Windswept Heath, Selesnya Sanctuary, Trinket Mage, Azusa, Void Winnower, Tooth and Nail | Void Winnower | Void Winnower, Azusa |
| Selesnya Sanctuary, Simic Growth Chamber, Amulet of Vigor, Trinket Mage, Mana Reflection, Terastodon, Nullstone Gargoyle | Nullstone Gargoyle | Nullstone Gargoyle, Mana Reflection |

**The USER's answers (2027-01-02, verbatim)**
1. Which big creature to keep without Tooth and Nail: *"It's a bit diffucult to tell. Against actual opponents it would
   usually be Grozoth and would also be like that for goldfishing if we have a lot of mana in one turn, since with 18
   mana you could chain grozoth into Myojin in one turn. Otherwise I would keep something that can kill them in 2 turns
   like Terastodon. Note that Grozoth is still solid for killing them in 2 turns, Grozoth -> next turn Myojin -> next turn
   Attack for lethal so it isn't a bad keep even in that case."*
2. Extra-land card or Trinket Mage once an Amulet is held: *"I'm not sure entiirely, but Amulet is insane enough in the
   deck I wouldn't underestimate the power of multiples. Trinket mage is slightly less ideal because you need to pay the
   extra mana to search, though. I think a second amulet is going to be better than one extra land drop because our extra
   mana is <number of amulets> x <land drops>. We should probably keep these in a way that optimizes that equation."*

**Revision from those answers (agent's reading; the rest of the order was shown to the USER, who has not commented on it
yet). It replaces keep lines 4, 7, 8, 11 and 16 and the creature rows of the shed order.**
* **Amulets and land drops are chosen together.** A = Amulets, L = land drops a turn (1, +1 per Exploration, +2 per Azusa;
  Fastbond as many as our life allows), both counting our battlefield first. Each engine line keeps the card that raises
  A x L most. So from one Amulet and one drop the order is Fastbond, Azusa (+2), then a second Amulet (+1) ahead of
  Exploration (+1); with two Amulets and one drop, Exploration (+2) passes a third Amulet (+1).
* **Before any Amulet** every drop card scores 0, so the first Amulet always comes first.
* **Ties, in this order:** Amulet of Vigor, Fastbond, Exploration, Azusa (costs three), Trinket Mage.
* **Trinket Mage counts as an Amulet still to be paid for:** same gain, last in every tie. It stays the stand-in when no
  Amulet is held.
* **Big creature without Tooth and Nail (amended by the USER 2027-01-02, verbatim):** *"So, if we can pay 9 mana one turn and 9
  mana the next the Grozoth plan may be the best because of board lockdowns."* Grozoth finds Myojin, Iona, Apex Altisaur, Void
  Winnower and Blazing Archon; Myojin next turn puts the others in together. If that locks the opponent, their turn is a free
  turn and the attack comes in the same round as Myojin. Terastodon needs two attacks.
  So Grozoth is kept first when our board and held lands project to 9 mana with {U}{U}{U} and then 9 with {G}{G}{G} on
  the following turn, or 18 in one turn. Otherwise Terastodon (8 mana), then Grozoth, Void Winnower, Apex Altisaur. In the
  shed order the first Grozoth moves from row 5 to between Void Winnower and Terastodon. A second Grozoth still goes early.
* **The one-copy nine-drops stay in the library when Grozoth is the plan:** he finds them, so a held Iona or Altisaur is not
  needed for it. They matter in hand for Tooth and Nail without entwine, or for a Myojin already held.
* **18 mana in one turn is the best case (USER 2027-01-02, verbatim):** *"(and it is even better if done with 18 mana, because we
  can potentially land the lock immediately)"*. Grozoth, Myojin and the whole package land in one turn, the opponent never gets
  an unlocked turn, and the attack counts in that same round. Add a scenario for each: 18 mana in one turn must lock and win
  that round; 9 then 9 must lock and win in Myojin's round.
* **How 18 mana is reached (USER 2027-01-02, verbatim):** *"It might sound impractical, but the mana generating equation I mentioned
  above definitely makes this possible with a couple of amulets."* and *"And obviously this is also really easy with fastbond."*
  A bounce land makes 2 per Amulet untap and can return itself, so one turn makes about 2 x Amulets x land drops plus the
  other lands: 2 Amulets with Azusa and Exploration = 16; 1 Amulet with Fastbond = 18 for 8 life. The projection to 18, and
  to 9 then 9, must use this formula (Fastbond's drops limited by our life; Mana Reflection doubles), not a land count. The
  18-mana scenario reaches it by replaying bounce lands, one with Amulets and Azusa, one with Fastbond.
* **Bottoming and discarding need two orders (USER 2027-01-02, verbatim):** *"If possible I would try not to pitch Myojin in our hand
  as we have only the one copy, This is one of those cases where it actuallly matters how we are using it. If we are using it
  to decide bottoming Myojin is fine to bottom, but it isn't great to discard."* A bottomed card is still in the library, where
  Grozoth and an entwined Tooth and Nail find it; a discarded one is lost.
  * **Bottoming** keeps the order above: Myojin stays at row 4.
  * **Cleanup discard** gives Myojin its own keep line straight after Tooth and Nail (line 5), and the other one-copy lock pieces
    (Iona, Apex Altisaur, Void Winnower) move behind the spare lands and ramp. The keep lines still protect the lands and
    ramp we need, so only spares go early. A spare Grozoth goes right after Nullstone Gargoyle. Agent's proposal for the rest:
    1. Nullstone Gargoyle
    2. Blazing Archon
    3. Azusa, Lost but Seeking
    4. Exploration
    5. Ancient Stirrings
    6. Forest
    7. Gemstone Mine
    8. Temple Garden
    9. Wooded Foothills
    10. Windswept Heath
    11. Breeding Pool
    12. Azorius Chancery
    13. Selesnya Sanctuary
    14. Simic Growth Chamber
    15. Mana Reflection
    16. Iona, Shield of Emeria
    17. Apex Altisaur
    18. Void Winnower
    19. Grozoth
    20. Terastodon
    21. Myojin of Life's Web
    22. Fastbond
    23. Trinket Mage
    24. Tooth and Nail
    25. Amulet of Vigor
    26. Sol Ring
* **THE CURRENT BUCKETS (supersede every keep-line list above; USER 2027-01-02, verbatim):** *"Honestly we should value the second
  amulet pretty high as well. We need that more than extra lands beyond bounce + regular. Honestly, this is one of the few
  decks where a card is better for acceleration than Sol Ring. I would take the Amulet and even multiples above that."* The
  USER called the bucket list before this change "reasonable". One card each, filled from the top, our battlefield first:
    1. One regular (non-bounce) land
    2. One bounce land (else a second regular land; with only one land in hand, Ancient Stirrings)
    3. First Amulet of Vigor
    4. Second Amulet
    5. Multiplier card: of the Amulets, Fastbond, Azusa and Exploration left, the one that raises A x L most; with fewer than two Amulets kept or in play, a land-drop card waits for bucket 8
    6. Multiplier card, chosen again the same way
    7. Sol Ring
    8. Multiplier card, chosen again the same way (any land-drop card allowed from here)
    9. Trinket Mage, only when no Amulet is in hand or in play
    10. Tooth and Nail
    11. Myojin of Life's Web (cleanup discard only)
    12. Multiplier card, chosen again the same way
    13. Multiplier card, chosen again the same way
    14. Third land, a regular one if possible
    15. Trinket Mage, if bucket 9 did not take one
    16. Best big creature (Grozoth when 9 then 9, or 18, is projected; else Terastodon, Grozoth, Void Winnower, Apex Altisaur)
    17. Fourth land, a bounce land if possible
    18. Fifth land
    19. Ancient Stirrings
    20. Mana Reflection
    21. Second big creature, not a second Grozoth
  The multiplier is the aim (USER 2027-01-02, verbatim): *"Because, at the end of the day what you are looking for is to boost that
  multiplier I mentioned."* A = Amulets, L = land drops, hand and battlefield. Equal gains: Amulet, Fastbond, Exploration,
  Azusa. So from two Amulets and one drop, Azusa (6) and Exploration (4) pass a third Amulet (3). The second Amulet stays
  fixed at bucket 4. CONFIRMED (USER 2027-01-02, verbatim): *"Right, we should mix it up to maximize the multiplier. Only the
  first 2 amulets should start early."*
  Amulets and land drops come before any land past the minimum (USER 2027-01-02, verbatim): *"Aside from the minimum these are
  typically better than extra lands."* The minimum is buckets 1 and 2.
  Land drops moved up (USER 2027-01-02, verbatim): *"But essentially we need to value Amulets and extra land drops higher in this
  deck."* Agent's reading: a bounce land replays itself, so an extra drop beats a third land; with two Amulets a drop makes
  4 mana against Sol Ring's 2, with one Amulet they are level and Sol Ring needs no land.
  Trinket Mage below Sol Ring (USER, verbatim): *"Noting here that Trinket mage probably does not go above sol ring, because it is
  slower."* Amulet above it (USER, verbatim): *"But Amulet produces a minimum of 2 mana with our bounce land and probably
  more, so it is preferable to keep."*
  **No bounce land in hand or in play (USER 2027-01-02, verbatim: *"Unless perhaps we don't have a bounce land."*):** an Amulet has
  nothing to untap yet, so buckets 3 to 9 become Sol Ring, then the first Amulet (else Trinket Mage), then the best land-drop card. The other Amulets leave
  buckets 4 to 6 and fill the later multiplier buckets (12, 13) when those are empty, after Exploration, Azusa and Fastbond. One Amulet is still kept
  high: the deck has 10 bounce lands to draw.
  In both shed orders Sol Ring and Amulet of Vigor swap: Sol Ring is second to last, Amulet of Vigor last. Check when building
  that Trinket Mage's search prefers an Amulet to Sol Ring, or is searched.
* **Check after the lock is built:** how often this line really locks. Iona covers one colour and Winnower the even costs, so some
  opposing hands still hold a castable card, and in 2HG both opponents must be locked.

**Lockdown (USER 2027-01-02, verbatim):** *"As a side note, we should have lockdown cards like Iona considered. We probably
should have a way for her lockdown to be considered if it isn't already. Cards like Iona and Apex Altisaur are what make
this combination strong."*

What the engine does today. A locked opponent turn is a free turn for us (`MTG_FREE_TURNS`, default on;
`opponent-lockdown-free-turns.md`). It needs the opponent to have no lands or no castable nonland in hand, AND no creatures.
* **Iona: counted.** Cards of her colour in the opponent's hand don't count as castable. The colour is the one that blocks the most
  nonland cards in the opponent's list (USER 2026-12-25 ruling, on the card's note).
* **Apex Altisaur: NOT counted.** Both fights are no-ops. The card's note says killing creatures is worthless, which was
  written before free turns existed. Opposing creatures appear in about 8 of 10 games and each one breaks the lock, so
  Iona usually earns nothing here. TO BUILD: the enter fight and the enrage fights, damage on both bodies, offered where a
  lock is possible.
* **Void Winnower: NOT counted.** The opponent can't cast even mana values, so those cards should not count as castable either.
  TO BUILD: in the same hand count as Iona.
* **Check while there:** Terastodon's note says the opponent controls no noncreature permanents, but the opponent has
  had lands since 2026-11-17. Destroying them can meet the land half of the lock, at the price of 3/3 Elephants.

Order of work: these first, then the keep order, since Iona and Apex Altisaur should rank higher once their lock counts.

**Future list screen: Ghalta, Stampede Tyrant (USER 2027-01-02, verbatim):** *"As a side note, I am looking forward to adding Ghalta to
the list in future screening. It seems an obvious choice for when you have Tooth and Nail with entwine, where Ghalta can more
cheaply cover Myojin's role."* {5}{G}{G}{G}, 12/12 trample; her trigger puts any number of creatures from hand into play, however
she enters (Myojin's counter needs a cast from hand). Already implemented for Stompy Surprise.
* **Line to check first:** an entwined Tooth and Nail (9 mana) finds and puts in Grozoth and Ghalta together. With Grozoth's search
  resolved before Ghalta's trigger, every nine-drop he finds comes in the same turn: the whole lock for 9 mana. The search
  must be able to pick that pair and that trigger order.
* Mana value 8, so Grozoth can't find her. Screen after the lock pieces are built, or the screen can't see her value.

**Still open:** the USER's view of the remaining rows. Not built.

---

## If approved

Each deck needs its provider's cleanup-discard policy and the switch that ships it as bottoming, each behind its own
default-on flag, with unit tests that pin the shed order against the decklist and the worked hands above. Then the
measurement in `docs/design/bucket-bottoming-test-lever.md`: time saved beside the change in average win turn.

## Built and measured: Panglacial Ramp and Flicker (2027-01-01)

Code: `src/ai/DiscardKeepLines.cpp`; tests: `mtg-keepline-test`. Flags, all DEFAULT OFF and awaiting the USER:
`MTG_PANGLACIAL_BUCKET_DISCARD` / `MTG_FLICKER_BUCKET_DISCARD` (cleanup discard) and `MTG_PANGLACIAL_BUCKET_BOTTOM` /
`MTG_FLICKER_BUCKET_BOTTOM` (bottoming; needs the discard flag too). With all four off, the smoke d3 rows of both decks
match ground truth game for game.

**Sample.** Seeds 270110000+ (Flicker) and 270120000+ (Panglacial), offsets 0-1199, d5 b20 (the shipped play setting). A
no-search pass found the games that mulligan (541 and 534 of 1,200, the same in both formats). The first 100 of those per
deck are compared. Standard and 2HG use the same hands, so they are not independent. Unwon = turn 9.

**Bottoming: trial games (shipped) against the drafted rule, 100 mulligan games each.** "Reshuffled" repeats both arms with
`MTG_CONFOUND_BOTTOM3`: the library is reshuffled after the bottoms are chosen, so trial games gain nothing from having
seen the real order.

| Deck, format | Library | Faster | Slower | Net turns | Per game (se) | Seconds/game | Bottoming CPU s/game |
|---|---|---|---|---|---|---|---|
| Flicker Standard | real | 0 | 23 | +24 | +0.24 (0.05) | 45.9 -> 3.2 | 40.5 -> 0 |
| Flicker Standard | reshuffled | 11 | 7 | -5 | -0.05 (0.05) | 46.6 -> 2.7 | 40.4 -> 0 |
| Flicker 2HG | real | 0 | 19 | +20 | +0.20 (0.04) | 148.6 -> 10.6 | 130.3 -> 0 |
| Flicker 2HG | reshuffled | 7 | 4 | -3 | -0.03 (0.03) | 148.6 -> 7.1 | 130.6 -> 0 |
| Panglacial Standard | real | 0 | 36 | +39 | +0.39 (0.06) | 40.5 -> 3.3 | 36.0 -> 0 |
| Panglacial Standard | reshuffled | 20 | 9 | -14 | -0.14 (0.07) | 40.5 -> 2.8 | 36.1 -> 0 |
| Panglacial 2HG | real | 0 | 27 | +29 | +0.29 (0.05) | 42.5 -> 3.0 | 38.0 -> 0 |
| Panglacial 2HG | reshuffled | 27 | 14 | -19 | -0.19 (0.09) | 43.3 -> 2.9 | 37.9 -> 0 |

Over all games (45% mulligan) the real-library cost is about +0.11 / +0.09 turns (Flicker Standard / 2HG) and +0.17 /
+0.13 (Panglacial). Games where both arms chose the same bottoms never changed result.

**Cleanup discard alone, 200 kept-hand games each:** Flicker Standard 0 faster / 0 slower, 2HG 4 / 0; Panglacial Standard
0 / 0, 2HG 0 / 1.

**Cards behind the real-library losses** (a game counts under every card it bottomed differently). Panglacial: bottoming
Exploration (38 games, +23 turns), a Wurm (37, +18), a Debt (22, +16). Flicker: bottoming Thragtusk (12, +9), Acidic Slime
(18, +9), Panharmonicon (32, +8). After the reshuffle these are -1, -16, +3 and +3, -7, 0: only the first Debt and
Thragtusk still lean against the draft, on few games.

Data: `logs/flicker-buckets/`.

## Measurement of the USER's two orders (2027-01-01, engine mtg-next2)

One-option bottoming by the order versus trial-game bottoming, mulligan games, shipped play settings. "Hidden": neither side sees
the next draws. Negative = the order wins sooner.

| Deck | Format | Hidden: n, faster / slower, turns/game (se) | Library visible: turns/game (se) | CPU s/game |
|---|---|---|---|---|
| Flicker | standard | 200, 20 / 14, -0.035 (0.030) | +0.230 (0.045) | 39.5 -> 3.0 |
| Flicker | 2HG | 200, 14 / 16, +0.010 (0.027) | +0.150 (0.036) | 120.1 -> 8.2 |
| Panglacial | standard | 100, 21 / 5, -0.210 (0.062) | +0.270 (0.047) | 38.3 -> 2.4 |
| Panglacial | 2HG | 100, 28 / 9, -0.280 (0.085) | +0.280 (0.051) | 40.3 -> 2.6 |

Games kept at seven (Flicker, 200 per format, cleanup discard only): 0 / 0 standard, 4 faster / 0 slower 2HG. No significant
loss with the draws hidden, so both orders ship ON.
