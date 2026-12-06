# Open questions for the USER: 1v1 duels and control mode (compiled 2026-12-06)

What this file covers: every USER question the parent session still had open on 2026-12-06. Each one was checked
against `logs/duel/audit2/RULINGS.md` (all rulings, verbatim) and the session's dated log of USER rulings. Each item
says where it came from.

Three parts:
* **Part A, open questions (17).** These need your decision. Each has a recommended default; work goes ahead on that
  default until you answer.
* **Part B, not questions yet (8).** Each is still waiting on a measurement or a build. It becomes a question when the
  numbers are in.
* **Part C, already answered or settled (16).** Each is listed with your words, so you can see why it was dropped.

Branches named below are on origin. Read a doc with `git show <branch>:<path>`. "EE" = Enchanted Evening. "Pairs" are
paired duels: the same seeds, with one setting changed. "Pairs to A / to C" = how many pairs changed winner toward each
arm.

Current level, for context: in the latest full baseline (base8, 2,350 duels), EE wins **34.1% over all 16 opponents
and 43.9% over the 11 creature decks**. Your anchor is EE above 50% overall and about 60% against creature decks.
Every comparison carries one asymmetry: every opponent ships a goldfish keep table, and EE has none.

---

## Part A: open questions

### A1. Vexing Devil in duels: the definitions of "spare" and "soon"

**Background.** Vexing Devil ({R}, 4/3) says: "When this creature enters, any opponent may have it deal 4 damage to
them. If a player does, sacrifice this creature." In a duel the choice belongs to the DEFENDER (EE against One-Drop
Burn and Modern RW Burn). Your rule (12-05): *"The general rule is if you have a blocker that can kill it or removal
you can spare or will go off soon. In those cases the Devil should resolve."* Your amendment: *"a 5-toughness creature
that we can spare to block is decent against devil. If anything it just buys a little time for us to go off, so it
isn't useless."* An agent turned "spare" and "soon" into exact tests. They are in `DuelDefenderLetsDevilThrough`
(`src/core/SpellEffects.h:16956` on `origin/wip/duel-s1`; write-up in `docs/design/duel-s1-results.md` section 12).

**What is in force now.** EE lets the Devil resolve (keeps its life) if ANY of these holds. Otherwise EE takes the 4:
* (a) **Kill blocker:** EE has a creature with power >= the Devil's toughness (3).
* (a2) **Spare wall (your amendment):** EE has a creature with toughness > the Devil's power (4), AND EE has more
  creatures than the Burn player has OTHER creatures with power >= 3.
* (b) **Spare removal:** EE's Parallax Wave fade counters plus the Oblivion-Ring-type cards in its hand that it can
  cast with next turn's mana outnumber the Burn player's other 3-power creatures.
* (c) **Goes off soon:** Enchanted Evening and Opalescence are each either on the battlefield or in hand, and the
  ones in hand fit next turn's mana. Next turn's mana = lands + land-aura mana, +1 if a land is in hand.
* (L) **Forced:** taking 4 would kill EE. This is not in your list.

The hand-based parts, (b) and (c), count only at the real decision. The Burn player's own forecasts see only the
public part.

**Numbers.**
* Only the agent's EARLIER rule has been measured on its own. That rule let the Devil through at round >= 4, at life
  <= 8, or with any 3-power / 5-toughness creature or a Wave. Against "always take 4" (exp4, 100 duels per deck) it
  moved One-Drop Burn **+3.0 pp (se 1.7)** and Modern RW Burn 0.
* The current rule was measured only bundled with the shock/fetch timing model and a Force of Vigor fix (exp7, set-1
  pairs, n = 100 per deck). One-Drop Burn moved -1.0 pp (se 1.0; 0 pairs to the new model, 1 away). Modern RW Burn
  moved 0.0 (1 pair each way).
* EE wins only 4.7% (One-Drop) and 2.7% (Modern RW) of these matchups, so the rule has little room to show.
* Source: `docs/design/duel-s1-results.md` sections 8b and 12 on `origin/wip/duel-s1`; data in
  `build/scratch/duel/exp4/summary.md` and `build/scratch/duel/exp7/batch.err`.

**Options.**
1. Accept the definitions as above. *Recommended.*
2. Change any threshold. For example: count a creature as "spare" only if EE has another blocker; or make "soon" mean
   ONE of the two enchantments, not both.
3. Make it a SEARCHED defender choice. The planned defender-choice callback, which also gives annihilator sacrifices
   to the defender, is the natural home. Your rule would then only ORDER or prune the two options.

**If you pick another option:** only the two burn matchups change. Option 3 adds a small search per Devil cast.

### A2. Block prune for obvious blocks in duels: keep it OFF?

**Background.** Your ruling (12-04): *"We should probably search blocks to an extent, but heuristically prune obvious
cases."*, amended: *"There are some cases where blocking is obvious and we should prune the no block case as well ...
Cases that make it trickier are when you have pumps and such. In those cases no block should always be available, but
if the opponent has none of those and the block is safe we should do it."* The prune was built as manifest key
`block_prune`.
* It applies only when neither side could have a combat trick, judged from each decklist's instant / flash combat
  cards and the attacker's untapped lands.
* It then removes every block declaration that leaves an attacker with a safe single block unblocked. A safe block is
  one where the blocker survives: no deathtouch and not a reflector.

It is LOSSY, which you asked about on 12-05. One blocker can be the "safe block" for two attackers, so forcing it
against one can be wrong. The trick test can also miss a trick, for example one that is not in the decklist's flagged
set.

**What is in force now.** OFF, because it is lossy and showed no gain. Blocks are fully searched.

**Numbers.** exp4, arm RP (prune on) vs R (off), 100 duels per deck, 16 decks:
* **net -0.3 pp**;
* Prevent Damage -3 (se 1.7);
* Cyclone +2 (se 1.4);
* every other deck within 1;
* defending-side CPU unchanged (within 1-2%), so it saves no time either.

Source: `docs/design/duel-s1-results.md` section 8b; `build/scratch/duel/exp4/summary.md`.

**Options.**
1. Keep it OFF. *Recommended:* it removes options and buys neither win rate nor CPU.
2. Turn it ON as your rule asked. It would then need the `budget_ms 0` completeness check on the duels it changes.

**If you pick ON:** every creature matchup's blocks change slightly (measured: Prevent Damage worse).

### A3. The opponent-forecast lookahead (`race`, `develop`, `develop_alt`): make them the duel defaults?

**Background.** Three duel settings model what the OTHER player will do:
* `race`: our lookahead plays the opponent's attacks.
* `develop`: before each turn, the other side's next 3 turns are played by its own engine on ONE reshuffle of its
  hidden cards (not its real hand), and our lookahead adds what it developed.
* `develop_alt`: also plays that forecast without each of the opponent's noncreature permanents, so that removing an
  ENGINE (Defense of the Heart, Tainted Remedy) gets valued, not only removing creatures.

You said (12-05): *"If this is clairvoyant the answer is no. If it is non-clairvoyant then perhaps."* It was checked
in code and is NOT clairvoyant. The forecast pools the side's hand into its library, reshuffles with a seed from the
game seed and round, and redraws. The other side's real hidden zones are never read (results section 11).

**What is in force now.**
* In code: `race` off, `develop` off, `develop_alt` on (`src/runner/BatchRunner.cpp:242-250`).
* In practice: every experiment since exp5 (including exp7 and base8) has turned `race` and `develop` ON in its
  manifest. So the question is whether to make that official.

**Numbers.**
* exp5, 1,600 pairs per arm, 16 decks, budget b20:
  * respond-only 37.4%; respond + race + develop **43.1%**;
  * develop alone vs none: +2.6 pp (126 pairs to / 85 away);
  * all on vs all off: +13.9 pp (284 / 62).
* exp6b, same 1,600 pairs: `develop_alt` on **44.0%** vs off **42.6%**: +1.4 pp, 47 pairs to / 24 away, sign test
  p ~ 0.007. Biggest gains: Creature Giving +11 (14/3), Anti-Lifegain +5 (5/0).
* Cost:
  * Forecasts add 2-8% of duel CPU.
  * The opponents' forecast of EE was 3.0x larger with `develop_alt` (134,913 vs 44,853 CPU-s over 1,600 duels).
    A later "lazy" version of the extra forecasts cut that 58%, with byte-identical games (48/48).
* Sources: `docs/design/duel-s1-results.md` sections 9-11; `docs/design/duel-perf-results.md` section 2;
  `build/scratch/duel/exp5/summary.md`; `build/scratch/duel/exp6b/merged.err`.

**Options.**
1. Make `race` + `develop` + `develop_alt` the duel defaults in code. *Recommended:* it is what every measurement
   already uses, and it is the largest model gain after the response window.
2. Keep them as manifest options only.
3. Drop `develop` because of its cost.

**If you pick 2 or 3:** with option 3, EE loses about 6-14 pp of measured win share. Every later A/B would then need
a new baseline.

### A4. Duel provider Q1: should the opponents also play through their duel classes? (confirm only)

**Background.** Ruling 1 (12-06) created a "duel provider" per deck: a duel class that inherits the deck's goldfish
provider and overrides the prunes that assume a passive opponent. Q1 asked whether the 16 gauntlet decks also use
theirs (stronger opponents, lower EE share), or only EE. Doc: `docs/design/duel-provider.md` section B.5 on
`origin/wip/duel-wp11`.

**What is in force now.** Both sides, already built: all 17 decks have a duel class, and the manifest key `provider`
defaults to `"duel"` for both sides. The empty classes played byte-identically to the goldfish providers (32 base8
duels plus the goldfish/control job set). The widening packages now being built change the opponents' play too.

**Numbers.** None yet. Each deck package carries its own A/B against `"provider": "goldfish"`.

**Options.**
1. Both sides. *Recommended; this is what is built.*
2. EE only.

**If you pick EE only:** the opponents' widenings (Mill casting its spells, Creature Giving's gift rules, the burn
decks' target choices, Stompy's Natural Order contenders, and so on) would be switched off for the gauntlet.

### A5. EE's duel tutor list: where do Oblivion Ring and a second Parallax Wave go?

**Background.**
* EE's tutors (Idyllic Tutor, Sterling Grove's sacrifice tutor) take their candidates from your goldfish rulings 15/16:
  missing lock pieces, one mana Aura, Enchantress's Presence.
* **Oblivion Ring is never a candidate**, and a Wave only while none is held. So against a lethal board the answer
  cannot be tutored.
* The design appends O-Ring (and a second Wave) whenever the opponent has a nonland permanent. Appending only widens
  the list, so it needs no ruling. The question is the ORDER.

**What is in force now.** Nothing is built yet. The plan's default: append after your goldfish list, and move ahead of
it only when a lethal opposing board is visible.

**Numbers.** None. Context: 14 of 40 sampled EE losses were "an answer was there and went unused" (results section
3b). That is mostly the lookahead, not the tutor.

**Options.**
1. Append after; ahead only under visible lethal. *Recommended.*
2. Always append after.
3. Always ahead when the opponent has a creature.

**If you pick 2:** EE may tutor a lock piece while dying to the board. **If you pick 3:** EE may delay its lock in
games it would have won.

### A6. Duel cast orders and main-phase splits

**Background.** Every deck's cast order and main-1 / main-2 split is yours to set. 13 of 17 decks have a goldfish
order; EE uses the generic one. The goldfish orders were proven "never worse in a goldfish". In a duel a few
combat-dependent cases differ: burn a blocker first, hold creatures back from a sweeper. Doc: `duel-provider.md`
section B.5 Q4.

**What is in force now.** The goldfish orders, unchanged, in every duel class. EE keeps the generic order. No new
main-2 rules. (You already ruled one case: Anti-Lifegain's Reverent Silence stays main 2, *"I can't think of a reason
to change that."*)

**Numbers.** None. The cast order ORDERS a searched set, so it matters mainly where the budget binds. Raising EE's
budget from b20 to b100 moved only +1.3 pp.

**Options.**
1. Keep the goldfish orders. *Recommended.*
2. Draft duel orders per deck (EE first) for you to review.

**If you pick 2:** each deck gets a drafted order to review, plus an A/B.

### A7. Duel discard buckets

**Background.** Discard buckets (which card goes first when discarding to hand size or to an effect) are yours to set.
13 of 17 decks have goldfish buckets. Duel hands empty early, so these rarely act. You already ruled the one known duel
case: Giants keeps Pyroclasm when the opponent has small creatures (board or profile). Doc: `duel-provider.md` B.5 Q5.

**What is in force now.** The goldfish buckets, unchanged, apart from that Giants ruling.

**Numbers.** None.

**Options.**
1. Unchanged. *Recommended.*
2. Review buckets per deck for duels.

**If you pick 2:** each deck gets a per-deck review, as in A6.

### A8. Keep tables in 1v1, including EE having none

**Background.**
* A goldfish keep table answers "does this hand kill fastest against a passive opponent". In a duel the right question
  is "does this hand win this matchup", which favours answers in hand for EE and early pressure for aggro.
* EE has NO keep table, because it is goldfish-disabled; every opponent has one. You said (12-04): *"without a
  mulligan profile it is somewhat expected that the other decks would win out more often. So EE will be punished by
  its lack of a profile."*
* Doc: `duel-provider.md` sections B.5 Q8 and B.6.

**What is in force now.** The opponents keep their goldfish tables. EE plays its generic mulligan. Nothing is
regenerated, and the asymmetry is stated beside every anchor number.

**Numbers.**
* Opponents' tables switched off (arm Bnk, exp4, 4 decks): **EE +3.5 pp** (25.8% vs 22.0%).
* Cost of one exhaustive DUEL keep table for a median deck: ~5 M rollouts x 35-59 CPU-s per duel = 49-82 k core-h,
  **about 85-140 days on 24 threads**. It would also be per matchup.
* Source: `duel-provider.md` B.6; results section 8b.

**Options.**
1. Keep the goldfish tables and build no duel tables. Optionally add a small duel keep FLOOR for EE as a measured arm,
   for example "EE keeps no 7 without an answer or a mana Aura". *Recommended* (the floor is your keep-policy call).
2. Switch the opponents' tables off in duels, which removes the asymmetry the other way.
3. Build EE a keep table of some kind. A goldfish table is meaningless for EE; a duel table costs the above.

**If you pick 2:** EE measures a few points higher. **If you pick 3:** it is a multi-month compute project.

### A9. Creative Technique (Breaching Dragonstorm): the demonstrate copy in duels

**Background.**
* Creative Technique ({4}{R}, sorcery): *"Demonstrate (When you cast this spell, you may copy it. If you do, choose an
  opponent to also copy it.) Shuffle your library, then reveal cards from the top of it until you reveal a nonland
  card. Exile that card ... You may cast the exiled card without paying its mana cost."*
* In the goldfish, copying was free because the passive opponent got nothing.
* In a duel, copying also gives EE a free spell from its own library. That is NOT modelled yet: EE's library is not in
  Breaching's state, so EE never gets its spell.
* Doc: `docs/design/duel-deferral-audit.md`, Creative Technique row, on `origin/wip/duel-audit2`.

**What is in force now.** Breaching always copies (the provider's goldfish default), and EE receives nothing. This is
in Breaching's favour.

**Numbers.** None. Rated LOW: EE wins 0% of the Breaching matchup (exp7, 150 pairs). One free spell for EE rarely
changes that.

**Options.**
1. Once EE's copy is modelled (a "free walk" message resolved in EE's own state), make copy-or-not a SEARCHED choice
   for Breaching, with "copy" first. *Recommended.*
2. Always copy (today's rule, but with EE then getting its spell).
3. Never copy in duels.

**If you pick 3:** Breaching casts one spell instead of two from each Technique.

### A10. Duel references: landing the duel code on the shared branch

**Background.** Your goal (12-05): the user plays EE in the viewer against an engine opponent whose engine version is
LOCKED. Later, the newest engine replays the same seeds against that locked opponent and should win where you won; a
review explains any mismatch. Design: `docs/design/duel-references.md` on `origin/wip/duel-s1` (section 9 holds A10 to
A16).
* The viewer may run ONLY from the primary checkout. So you can record duel references only once the duel runner and
  viewer duel mode are on `phase-1-2-deck-analyzer`.
* That pulls against your 12-04 ruling that this work stays OFF the shared branch: *"we shouldn't be using the shared
  branch for this work"*.

**What is in force now.** Everything stays on `wip/*` branches. The doc's default: land when stage 1 passes its gates.
The goldfish and control identity gates show the duel code is inert outside duels: 12/12 jobs identical at every gate
so far.

**Numbers.** None.

**Options.**
1. Land the duel code (runner plus viewer duel mode) on the shared branch once stage 1 passes, through the push queue.
   *Recommended.*
2. Keep it off the shared branch and record no duel references yet.
3. Land only the viewer duel mode and the recording path.

**If you pick 2:** no duel references can be recorded until you change it.

### A11. Duel references: undo and replayed seeds

**Background.** Two things would give you knowledge of the opponent's hidden hand: undoing past anything the opponent
revealed, and replaying a seed pair you have already played.

**Default (nothing built).**
* Undo is free within your own half-turn until the opponent reveals anything, then disabled. Every undo is logged.
* A replayed seed pair is marked `seed_seen_before` and left out of the agreement rate.
* The exception is a regeneration ordered under "verdict 3" (the opponent played irrationally; see C14). It is marked
  `regenerated_from: <old file>`.

**Options.**
1. The default. *Recommended.*
2. Undo always free, but any game with an undo excluded.
3. No undo at all in duel mode.

**If you pick another option:** this changes only the viewer's duel mode and the bench's counting.

### A12. Duel references: what you are shown of the opponent

**Background.** The engine sees only the opponent's permanents, life and poison; the channel carries nothing else.
Real MTG also makes public the graveyard, exile, hand size and library size.

**Default.** Show you everything that is public in real MTG. That is a known asymmetry in your favour. Where it matters,
the review explains it ("the engine could not see the opponent had 1 card in hand").

**Options.**
1. The default. *Recommended.*
2. Show you only what the engine sees, which matches the engine but is less like real play.

**If you pick 2:** the viewer hides the graveyard, exile and hand/library sizes in duel mode.

### A13. Duel references: an interim, non-frozen bench

**Background.** Before "stage 2" (two engine versions over a channel) exists, the newest binary could play BOTH sides,
with the opponent's recorded settings. That is not a locked opponent.

**Default.** No interim bench: stage 2 comes before any outcome is reported. The same-binary mode is used only inside
stage-1 testing.

**Options.**
1. The default. *Recommended.*
2. Report an interim same-binary agreement rate, clearly labelled.

**If you pick 2:** you get early numbers, but they move every time the opponent's engine changes.

### A14. Duel references: a rules fix that makes your recorded line illegal

**Background.** A genuine rules or card-data fix to an EE card can show that your recorded line was illegal or modelled
wrongly, so that no repair can replay it as played.

**Default.**
* The file is untouched. Your line is replayed by intent up to the first affected decision.
* The reference is marked `RULES-INVALIDATED <commit>` in the verdict file and left out of the agreement rate.
* It is listed in every bench report, so you can choose to replay that seed pair.

**Options.**
1. The default. *Recommended.*
2. Keep it in the rate up to the invalidated decision.
3. Drop it entirely.

### A15. Duel references: re-freezing an opponent onto a newer engine

**Background.** A reference's frozen opponent engine may later fail to build or verify. A newer engine might reproduce
every recorded opponent decision and digest on your line.

**Default.** Move to the newer engine only as a fallback, when the original frozen engine cannot be rebuilt or
verified. The original stays the reference's identity while it works.

**Options.**
1. The default. *Recommended.*
2. Re-freeze opportunistically whenever a newer engine reproduces the line, which would let opponent fixes reach old
   references.

### A16. Duel references: which matchups to record first

**Background.** The doc's default (written at exp3) picked the opponents where EE was closest to your anchor. The
numbers have moved since:
* exp7 (b100, 150 pairs per deck): Cyclone 79.3%, Giants 70.0%, Dragons 69.3%, Creature Giving 67.3%, Prevent Damage
  62.0%, Merfolk and Spirits 55.3%.
* base8, the newer model with gap fixes, on the same pairs: Cyclone 49.3%, Merfolk 33.3%; Elementals, Stompy, Critter
  and Giants each down 10-11 pp.

**Default.** Giants, Prevent Damage, Creature Giving and Unpredictable Cyclone first, then the losing creature matchups
(Merfolk, Spirits, Dragons). About 10 games per opponent, on the play and on the draw.

**Options.**
1. The default. *Recommended.*
2. Start with the matchups where engine and anchor disagree most (Merfolk, Stompy, Elementals). These are the most
   informative for finding engine defects.
3. Your own picks.

### A17. Force of Vigor windows: should the searched pitch be budget-priced?

**Background.**
* Force of Vigor can be cast for free by exiling ("pitching") a green card. On the opponent's turn EE now has FoV
  windows: at declare attackers and at the end step.
* Inside a window, choosing which card to pitch is its own search, run at EE's full turn budget and not priced
  against the window.
* In the worst sampled window (a Mill duel), that pitch search was 10 of the window's 14 CPU-s.
* Doc: `docs/design/duel-fov-audit.md` section 7.5 item 2, on `origin/wip/duel-fov`.

**What is in force now.** Unchanged: the pitch search keeps its own budget.

**Numbers.** 48-duel sample: the windows cost +3.1% duel CPU in total (mean 4.0 s per window, max 16.7 s).

**Options.**
1. Unchanged. *Recommended:* the cost is small.
2. Price the pitch inside the window budget. This changes the existing pitch decision whenever a window computed it.

---

## Part B: not questions yet (waiting on a measurement or a build)

* **B1. Force of Vigor window cost: closing on the opponent's turn and K reshuffles.**
  * Today each window scores every candidate on ONE reshuffle of EE's library. In the Cyclone e104 duel that meant
    EE's forecast "drew" Oblivion Ring, and FoV hit two Steam Vents instead of the Cyclone.
  * Two sound fixes are built as keys: `fov_window_close=opp` (play the opponent's next turn before scoring, about
    +25-50% window CPU) and `fov_window_k` (K reshuffles shared by all candidates, about K x window CPU).
  * The cost/benefit A/B is finishing now. It becomes a cost question with numbers (doc section 9 on
    `origin/wip/duel-fov`).
* **B2. Forecast reshuffles K > 1, and a cheaper model of EE inside the opponents' forecasts.**
  * You said (12-05): *"Yes, I think they might need to forecast non-clairvoyantly to a degree. We'll have to see
    whether the cost is untenable."*
  * Not built. The forecast uses one reshuffle per round. A K > 1 average is a design option with no code yet. The
    opponents' forecast of EE (3 full-budget EE turns per round) is still the largest forecast cost (~1,750 CPU-s
    per 46 duels after the lazy fix).
  * Needs a build and a cost measurement before it is a decision.
* **B3. Attack-hold naming rule** (`duel-provider.md` B.5 Q2): let each untapped creature that could block a projected
  attacker stay home as a searched option. Its default is "ON in duel, numbers to follow". Not built yet.
* **B4. EE bottoming protects one answer** (B.5 Q6): when mulliganing, never bottom the hand's only answer. Its default
  is "OFF until measured, then numbers to you". Not built.
* **B5. Opponents' value sidecars in the duel leaf** (B.5 Q7): the opponents' learned goldfish evaluators price no
  opponent. Default: keep them, and measure a no-sidecar arm for the opponents. That arm has not been run.
* **B6. Opponent-profile thresholds.** You chose "from the decklist" (C5). The agent's cut-offs:
  * `small_creatures` = at least 1/3 of the creature cards have toughness <= 2;
  * `relies_on_art_ench` = at least 8 nonland artifacts/enchantments, or a named lock/combo piece;
  * `has_sweepers` / `exile_removal` = any card carrying such a parameter.

  They get reported with the first provider-package A/Bs (Giants / Stompy / Landfall, Creature Giving and the others,
  now running).
* **B7. Terastodon's target count against EE.** Terastodon (Stompy, via Natural Order) can destroy up to three
  noncreature permanents on EITHER side, but is modelled against its own permanents only. How many to hit, and whose,
  uses your goldfish K rule (`MTG_TERA_K`). That rule has to be re-judged once the either-side mode exists. No work
  package owns that build yet, so the question has no data.
* **B8. Control mode's budget-overrun allowances.**
  * Three allowances stack: 25x the budget per search pass, nested rollout lookahead scored to completion, and 100x
    priced work per decision.
  * Together they let 83-92% of a slow game's work happen after the budget is spent: Snow 92%, Alchemist 88%,
    Hinata 83%. The largest blocks left in the stopped control replay were Hinata 25 core-h, Hydras 17, Alchemist 15,
    Melira 11.
  * Proposed first step: measure capping the nested rollout lookahead. Not run. The control replay that needed it is
    stopped (your 12-04 call), so this is dormant.
  * Doc: `docs/design/control-replay-cost.md` section 4.2 on `origin/wip/ctrl-perf`.

---

## Part C: already answered or settled (dropped from the question list)

* **C1. Fetch default in duels.** You, 12-06: *"Fetch-land should be possible to prune in most cases. We only need to
  worry about life if we need the mana this turn, need more colours and are against a deck that threatens our life
  total in the early-mid game."* Being built (fetch prune, with the common-random-numbers fix to the fetch-crack
  search). For the record, exp7 found searched / shock-only / basic-only fetch arms equal: 41.7 / 41.6 / 41.7%.
* **C2. Shock pay off the search, and its timing.** 12-05: *"No, we should not search that choice"*, and *"play the
  land or crack the fetch at the earliest legal time prior to when we need it."* Built as the timing model.
* **C3. Toxic Deluge in Cyclone duels** (ruling 2, including the X rule). Ruled. The card is implemented first.
* **C4. Annihilator choice** (ruling 3: *"the opponent must choose"*). Ruled.
* **C5. Opponent profile source.** Audit Q1: *"Yes, the decklist."* Built.
* **C6. Audit questions Q2-Q7.** Answered in full (`RULINGS.md`): the EE sweep at both end steps; Unexpectedly Absent
  enabled; Creature Giving gift rules and Forbidden Orchard tapping; Deluge in Long-Term Plans only with draw;
  Pyroclasm cast only if it kills; Reverent Silence stays main 2.
* **C7. Duel provider Q9 (Stompy Natural Order contenders).** Answered by ruling 7 (Vaultborn against removal-heavy
  opponents).
* **C8. Hexcatcher's counter first?** Your 12-06 directive covers it: *"I suspect there are a lot of these kind of
  limitations in the engine or in card implementations that do not work well in 1v1. We should analyze and fix all of
  them."*
  * The round-2 plan models Vodalian Hexcatcher's tax counter in its counterspell package, after the general
    response-window infrastructure (`docs/design/duel-audit-round2.md` section 5).
  * Your 12-05 words already define EE's side of it: *"sometimes you want to play it before because your opponent has a
    counterspell with a mana cost to avoid it."*
  * Package order is the agent's to pick.
* **C9. Cross-side effects, the general fix** (Enchanted Evening / Opalescence applying in the opponent's state, and
  the opponents' triggers seeing EE's actions). Covered by the same "fix all of them" directive. Planned as two work
  packages in the round-2 plan.
* **C10. Fluctuator in the gauntlet.** You, 12-06: *"We should add as many decks as we can to 1v1, but perhaps focus on
  only a few at a time, so we increase our confidence in those decks."* Fluctuator joins through that onboarding plan
  (being drafted). Its batch is the plan's choice, not a separate question.
* **C11. Data-path defect (`HeuristicDefaults.h` walking up from the executable).**
  * Approved 11-29: *"I guess it makes sense. I would rather not be bitten later."*
  * **Already landed on the shared branch** as `6529abb4a` (12-02, Windows CI green). Data paths now resolve from the
    source tree baked in at configure time, before the executable walk; unit tests' `cards.json` lookups take the same
    route.
  * The defect seen on 12-05 is only on branches cut before `6529abb4a`: `feature/control-mode`, `wip/duel-s1` and
    every `wip/duel-*` branch. They need that commit cherry-picked or rebased in. This is own-branch work, so no
    question.
* **C12. Gang-block questions** (gang threat only if lossless; hold back only what the first combat really kills;
  Umbra armor / Regenerate / Fear).
  * Covered by your 12-04 delegation: *"Please try your best to come up with good defaults. I'm not so set on any
    particular idea at this time. I'm treating this more as a prototype..."*
  * The threat is now "what the defender's one block declaration actually kills". The lossless lever was deleted. The
    keyword audit fixed Umbra armor, Regenerate and Fear. All of this is in control-mode v5 (`ad0f13ef3`).
* **C13. Control-mode v5 follow-ups**, under the same delegation:
  * A single block where both creatures die does not count as a threat. It moved nothing measurable (7 Minotaur
    cells; E 0 on every deck).
  * Artifact/enchantment removal now hits EE's enchantments: mean kill round 8.410 -> 8.352 over 210 cells. The cost
    is +59% replay cells and Beasts at 2.2x CPU. The replay is stopped, so the cost does not bite now.
  * Removal targets EE's permanents in this order: lock/loop pieces, then a live Wave or O-Ring, then the Grove, then
    mana value.

  Answer only if you disagree; the control replay is paused.
* **C14. Duel references design.**
  * The win/loss metric: *"The main thing is whether the line wins or loses."*
  * Discard and regenerate on an opponent bug: *"we don't want our search or user to need to find where the opponent
    engine has a bug. Instead we should just fix those cases."*
  * Numbers for opponent moves, and a deeper rollout for the luck check.

  All ruled 12-05 and in the doc.
* **C15. Earlier duel settings** (12-04/12-05):
  * responses stay on (*"Yes, it should stay on."*);
  * pitch_res off;
  * blocks searched rather than rule-played;
  * duel budget higher than goldfish (*"I'll leave testing this out to you"*, then b100 measured);
  * the EE anchor (>50%, ~60% vs creature decks);
  * the Devil choice is the defender's.
* **C16. Unexpectedly Absent and Heliod's counter target.** Unexpectedly Absent was answered in C6. Heliod's counter
  target was assigned to the same package.
