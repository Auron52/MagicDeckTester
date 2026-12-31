# E-addcf: what the addition-counterfactual forecast games cover, and which EE additions an opponent can see

Analyst note for prune-list item 1 (2026-12-31). Read-only: no code, no build, no runs. Source: the prunes-ee worktree at
240fc0995b (int13i). Card facts come from `build/scratch/duel/set10/cards.json`. Records used: `logs/duel/addcf-bound.md`,
`s9fix-cycgap.md`.

Item 1 as proposed: *"EE as forecast subject: one opponent forecast game per distinct set of added noncreature
permanents (~100/decision). Proposal: branch the opponent's forecast only on additions that touch the opponent's turn
(Parallax Wave, Opalescence, Enchanted Evening + Calming Verse, O-Ring, Force-relevant); mana auras, Sterling Grove,
Exploration, Presence fold into one game."*

USER (verbatim): *"I'm not entirely sure how this impacts things, so it is difficult to rule fully. The problem is that
they might not impact this turn, but would in a future turn?"*

---

## 1. Plain English: the short answer

**You are right to worry, and the proposal as worded would miss exactly that case.** Each addition game plays the
opponent's next **three** turns, not just the next one. An enchantment we add stays on the opponent's board in that game
from the round it entered until the end of round 3. So an addition that only matters on the opponent's second or third
turn IS seen today. Folding it into the base game would lose that.

Two more points make "it doesn't touch the opponent's turn" the wrong test:

* **The opponent plays its forecast turns with its own search, and that search looks ahead past the turn it is
  playing.** Its rollouts draw further into its library and play on. So the opponent can change its round-1 play because of
  something it expects to matter later. Example: it holds Terastodon back for the enchantment it wants to hit, or keeps its
  elves home in front of a Wave. A fold is only safe when nothing in the opponent's game can see the addition at any
  point. "Not this turn" is not enough.
* **Past round 3, nothing sees any addition, with or without the fold.** Beyond the forecast horizon the lookahead models
  no development for the opponent at all: only the creatures it already has attack. So the fold question is entirely
  about rounds 1-3.

**What the card data says.** Each of the three non-Burn small-set opponents holds a card that can hit ANY of our
noncreature permanents:

* Stompy: Terastodon.
* Merfolk: Sink into Stupor.
* Cyclone: Ulamog, the Ceaseless Hunger and Ulamog, the Infinite Gyre.

So against those three decks, Sterling Grove, Exploration, Enchantress's Presence and Oblivion Ring are all things the
opponent can see. Folding them is **lossy**. It would miss lines like "Stompy's Natural Order fetches Terastodon on turn 2
and destroys our Presence" (and we get an Elephant), "Merfolk bounces our Grove", and "Ulamog exiles our Exploration".

Against Midrange Burn those four really are invisible, and the existing sound fold (`MTG_DUEL_FC_ADD_BLIND`, default ON)
**already folds them**.

The mana Auras (Utopia Sprawl, Wild Growth) are **already "one game"**. The code never makes an addition game for an
Aura. That is itself a small model gap, because Merfolk's Spreading Seas and Stompy's Terastodon do care about a Sprawl.

**Bottom line:**
* The proposal contains no new sound fold.
* The sound part (Burn) is already shipped.
* For Stompy, Merfolk and Cyclone the fold would be a lossy prune. It would need an A/B, a large-budget check and your
  agreement.
* There is one narrower candidate that may be sound, an addition covered by our own Sterling Grove (section 5). It still
  needs a code review before anyone could call it sound.

---

## 2. What the addition-counterfactual games cover (from the code)

### 2.1 The forecast itself

* **When and for whom.** Before each of our real turns, the searching side gets a *development forecast* of the
  opponent: `ScratchForecast(..., X.st.turn_number + 1, X.cfg->develop_turns, ...)`, `src/duel/DuelRunner.cpp:7514`.
  * With NC on there is one forecast per joint sample, K of them (`nk = nc_k`, line 7513; K = 8 in set10).
  * Each forecast is one seeded determinisation of the opponent's hidden hand and library.
* **How many opponent turns: three.** `develop_turns = 3` (`src/duel/DuelRunner.h:104`, not overridden in set10's
  manifest). The forecast game loop plays `turns` rounds (`DuelRunner.cpp:4643`).
  * Extra turns taken inside a round (Emrakul's cast trigger) are kept with that round, up to 4 (`kMaxExtra`, line 4642).
  * Every counterfactual game of that forecast (land, removal, hand, addition) plays the same 3 rounds (`Forecast::horizon`,
    `DuelChannel.h` "FCOST S1").
* **Who plays it.** A copy of the opponent's own engine plays it, at the opponent's model settings:
  * `SetSearchSettings(ycfg.ModelDepth(), ycfg.ModelBudgetMs())` (`DuelRunner.cpp:4448`). That is the opponent's profile
    depth at `budget_ms`, which is 20 virtual ms in set10; its own real turns use 100.
  * It plays with the opponent's whole model switch set (`ScratchModelScope`, line 4508).
  * The game runs on a pooled scratch thread, from a copy of the opponent's state with our board projected in.
* **What our side does inside it: nothing.** "The copy's opponent (X) is passive: X's board as it stands"
  (`DuelRunner.cpp:4415`).
  * Our side does not untap, draw, cast, activate or attack at the forecast game's top level.
  * The one exception is inside the opponent's own search rollouts: there our creatures as they stand attack it (the
    race hook armed at `DuelRunner.cpp:4491-4508`), so its search can see itself die. No forecast of our development is
    made inside it.
* **Our turns are played in our own search, not in the forecast.** Our lookahead line plays our turns T, T+1, T+2:
  searched to the search depth, then the permitted greedy playout beyond the horizon. At each crossing into a notional
  opponent turn it reads one round of the forecast.

### 2.2 How a lookahead line reads the forecast

`LookaheadOpponentCombatImpl`, `src/duel/DuelChannel.cpp:4573` onwards.

* **Which round.** The round read is `k = s.turn_number - F.base_turn + 1` (line 4612): the k-th opponent turn after the
  real turn. Only `1 <= k <= horizon` reads anything (`inside`, line 4625).
* **Which game.** A line that removed something, changed the opponent's hand, or added an eligible permanent reads a
  counterfactual game instead of the main forecast (`RemovalCounterfactual`, line 4629).
* **What it takes from round k only** (`ft = &(*src)[k - 1]`, line 4682):
  * `burn`: non-combat life we lose (lines 4770-4778);
  * `hits`: what the opponent did to OUR permanents that turn, in order (destroyed, exiled, bounced, tucked,
    sacrificed), applied to the line's state (`apply_hits`, line 4780);
  * its combat board, plus the creatures it cast and attacked with (`DevelopTo`, line 4784);
  * its spells as events, for our reaction walk (counters, Force of Vigor windows);
  * its end-of-turn board (line 4990, and the previous-round board for the next crossing);
  * a deck-out or alternate loss;
  * its extra turns.
* **Combat is replayed in our own lookahead, not taken from the forecast.** Our lookahead then plays the combat itself on
  the line's real state, using our blocks, our Wave responses, the always-sweep, and annihilator (`SearchAnnihilator`,
  line 4288). So blockers and Wave exiles come from our real state. What only the forecast supplies is the opponent's
  **choices**: what it casts or holds, what its removal hits, what it attacks with.
* **Beyond round 3 there is no forecast turn** (`ft` stays null). The opponent's existing creatures attack under its
  hold-back rule, and with no attacker the turn is a no-op (line 4843).

### 2.3 How additions are projected (`MTG_DUEL_FC_ADD_CF`, default ON)

* **Eligible** (`FcAddEligible`, `DuelChannel.cpp:869-875`): ours, nontoken, nonland, not a projection, a PRINTED
  noncreature, **not an Aura**.
* **What counts as an addition.** It is not on the board the forecast was made against (`Forecast::start_ours`, recorded
  at `DuelRunner.cpp:5308-5313`).
* **When it enters.** Each one is entered at round `at` (`DuelLandForecast.cpp:263-285`): `at = k` if
  `entered_this_turn` at the crossing (added in our turn just played), else `at = 1`.
  * Stated approximation: an addition from our turn T+1, read at the k = 3 crossing, is dated to round 1 instead of 2.
* **The key.** It holds `at` and a 24-bit hash of the projection (`FcAddKey`, `DuelChannel.cpp:880-907`): name, types,
  keywords (baked hexproof included), tapped, fade, charge and loyalty counters, temporary P/T, Aura link, chosen player,
  copy name.
* **One cached game per distinct set.** The cache is per forecast, that is per world (`DuelLandForecast.cpp:400-445`). The
  set also carries the line's removals and hand edits.
* **Inside the game.** The addition is put on the opponent's board at the start of its round
  (`InsertForecastAdditions`, `DuelRunner.cpp:4657` and `DuelChannel.cpp:910-924`), with the type statics refreshed.
  Under Opalescence it is then a creature there.
  * It stays for every later round unless the opponent removes it.
  * Its hits reach the line like any forecast turn's.
* **No H5 counter replay.** A line whose set holds an addition reads no H5 counter replay (`csrc.ctr = nullptr`,
  line 4637).

**Direct answer to "would it impact a future turn":** within rounds 1-3, yes, and it is covered. An addition entered at
round r is present in rounds r..3 of its game. The opponent's search there sees it on every one of those turns, and its
rollouts see it beyond. Past round 3, no game is consulted at all, so the fold neither adds nor removes anything there.

### 2.4 What `MTG_DUEL_FC_ADD_BLIND` already folds (sound identity fold, default ON)

The code is in `DuelLandForecast.cpp:264-310`, `DuelChannel.cpp:926-1003` and `CardDatabase.cpp:236-275`; the premise is
computed at `DuelRunner.cpp:5327-5330`. An addition is dropped from the set (and the line reads the game without it) only
when ALL of these hold:

* **Forecast side, fixed per forecast (`FcAddBlindPremise`):**
  * every card of its main deck and sideboard is on a reviewed blind list (`FcAddBlindCard`). Today that is **Midrange
    Burn** and Merfolk Turns. Merfolk (`decks/Merfolk`), Stompy and Cyclone are not on it.
  * nothing of ours is lent to it;
  * its frozen board holds no type-static source (no Opalescence or Enchanted Evening of ours projected there);
  * every nonland permanent of ours there is a vanilla projection.
* **The addition (`FcAddInert`):**
  * its card is `duel_add_inert`: a custom template whose every parameter key is on a 16-key list. Exploration,
    Enchantress's Presence, Sterling Grove and Oblivion Ring qualify.
  * its projection is def-less, an artifact or enchantment only, not a creature now, and not a token;
  * it carries no public counters or links;
  * its name is not "Parallax Wave".
* **The set:** if any addition keeps a definition in the forecast state (Opalescence and Enchanted Evening are cross-side
  cards, `CrossSideCard`, `DuelChannel.cpp:425-437`), nothing is dropped.

**Net effect against EE's searches:**
* vs Midrange Burn: Grove, Presence, Exploration and O-Ring fold whenever EE has no Opalescence or Evening on board and
  none in the line.
* vs Stompy, Merfolk and Cyclone: it never fires.

That matches the measured record: in R13 EE vs Stompy the blind fold found nothing to fold (`addcf-bound.md` sections 1
and 4).

### 2.5 The re-prices (both default OFF, both inert at an unlimited budget)

* **`MTG_DUEL_FC_ADD_CF_CHARGE`** (`DuelLandForecast.cpp:100-104`, `187-192`). A read whose set holds an addition charges
  the game's units to the reading decision's budget, once per decision and game.
* **`MTG_DUEL_FC_ADD_CF_AFFORD`** (`DuelLandForecast.cpp:108-119`, `370-399`; `DuelChannel.h:1410-1434`). An addition set
  is read only if the decision can still pay the forecast's own game units (`base_units`); it is then charged.
  * Otherwise the additions leave the set, and the line reads what it would read with `ADD_CF=0`.
  * This is a budget-staged admission: more budget admits more games, and everything is read at an unlimited budget.

Both are the "a budget may re-price work" shape. Adopting either is your call after an A/B.

### 2.6 Where the "~100 games per decision" comes from

`addcf-bound.md` section 1, R13__EE__Stompy__01:
* EE's round-1 half-turn: 91 addition/counterfactual games over 8 worlds.
* EE's round-2 half-turn: 327 games, up to 66 in one world.
* About 85% repeat an earlier game of the same world, and about 45% reproduce the main forecast exactly.
* They are cheap Stompy games (~0.3 s each).

The set count multiplies because the key holds the entry round (and the round-1 dating approximation gives one addition
two keys across crossings), each Wave's current fade count, and every combination of the several enchantments EE adds per
line. The expensive direction is the reverse one: Stompy reading EE's forecast, about 25 s per game. Folding EE's own
additions does not touch that.

---

## 3. Which EE cards can be an addition at all

| EE card | Addition? | Why (code) | Inert byte | Def-keeping (blocks the fold for the whole set) |
|---|---|---|---|---|
| Enchanted Evening | yes | enchantment, printed noncreature, not an Aura | no | **yes** (cross-side type static) |
| Opalescence | yes | same | no | **yes** (cross-side type static) |
| Parallax Wave | yes | same | no (`fading_counters` key; name-prefix reader; fade counters) | no |
| Oblivion Ring | yes | same | **yes** (`etb_exile_nonland_until_leaves`) | no |
| Sterling Grove | yes | same | **yes** (shroud grant + sac tutor keys) | no |
| Enchantress's Presence | yes | same | **yes** (`draw_on_cast_types`) | no |
| Exploration | yes | same | **yes** (`static_extra_land_drops`) | no |
| Utopia Sprawl | **no** | Aura (`is_aura`): `FcAddEligible` rejects it | - | - |
| Wild Growth | **no** | Aura | - | - |
| Calming Verse, Force of Vigor, Idyllic Tutor | **no** | sorcery or instant, never a permanent | - | - |

Calming Verse and Force of Vigor act on the opponent's permanents. They reach the forecast through the removal and land
counterfactuals (`ForecastAlt` / `RemovalCounterfactual` removal sets), not through additions. Opponent enchantments they
can hit: Stompy's Call of the Wild and World War Hulk, Merfolk's Spreading Seas (an Aura Merfolk controls, even on our
land), and Cyclone's Unpredictable Cyclone. Burn has none.

Exploration and Presence are pure own-side engines. Their abilities never run in the forecast: our side is passive there
(no land drops, no casts), and the projection has no definition. So the only way the opponent's game can notice them is as
**objects**: something that can be targeted, counted, sacrificed or ranked by name. The same holds for Grove's tutor and
O-Ring's trigger.

---

## 4. The matrix: addition x opponent, over the forecast's three rounds

Legend:
* **reads**: some card or provider of that deck can see the addition in its forecast game.
* **blind**: proven invisible under the code's model.
* **[F]**: already folded by `ADD_BLIND` today.
* "Any round" means whichever of rounds 1-3 the opponent finds the card in, from its determinised hand, draws or tutors.

| Addition | Stompy Surprise | Merfolk | Unpredictable Cyclone | Midrange Burn |
|---|---|---|---|---|
| **Enchanted Evening** | reads: Terastodon target (lock piece, verdict 1, `DuelProviders.cpp:1348`). Under our Opalescence every land dies and Tera then has no noncreature targets. Def-keeping. | reads: Sink into Stupor bounce target (EE threat tier T1 by name, `EnchantedEveningDuel.cpp:221-226`). With Opal, everything animated. | reads: Ulamog (either) target. With Opal, Toxic Deluge and creature checks (`CycloneDuel.cpp:37`). | reads, formally: cross-side, so it keeps the whole set. No Burn card reads the enchantment type, so EE alone does not change Burn's game. With Opal, all lands die. |
| **Opalescence** | reads: our other enchantments become creatures. They are blockers for Stompy's attack and tutor reads (`StompyDuel.cpp:26-40`), Apex Altisaur fight targets, and no longer Terastodon targets. Lock piece. | reads: animated blockers vs its attacks; Phantasmal Image can copy an animated one; Sink target (tier 3-5). | reads: Toxic Deluge X; creature checks; Ulamog target. | reads: animated enchantments become burn, Searing Blaze and Chandra -3 targets, and Swiftspear's attack changes. The premise fails. |
| **Parallax Wave** | reads: `TutorKillContested` counts Waves with fade counters; the defender model; Stompy holds Mystic, Worldly Tutor and Sol Ring in front of it (`addcf-bound` r2 A). Tera lock target. Any round. | reads: defender model on its attacks; Sink's top target when it holds Merfolk cards (tier 4). | reads: Wave can exile Emrakul (protection from colored SPELLS only); Ulamog target. | reads: the name-prefix reader / defender model; Burn changes Swiftspear attacks (`addcf-bound` replay `burn`). Never folded. |
| **Oblivion Ring** | reads: Terastodon target (verdict 0). See gap G2: the card it exiled is not linked in the addition game, so "Tera the O-Ring to free our creature" is already unmodelled. | reads: Sink into Stupor target. | reads: Ulamog target. | **blind [F]** |
| **Sterling Grove** | reads: Terastodon target (verdict 0; EE tier T0, "the shield"). Its shroud reaches only additions snapshotted after it, not our start-board enchantments (gap G3). | reads: Sink into Stupor target. | reads: Ulamog target. | **blind [F]** |
| **Enchantress's Presence** | reads: Terastodon target (verdict 0, tier T2). | reads: Sink into Stupor target. | reads: Ulamog target. | **blind [F]** |
| **Exploration** | reads: Terastodon target (verdict 0, tier T3). | reads: Sink into Stupor target. | reads: Ulamog target. | **blind [F]** |
| Utopia Sprawl / Wild Growth (not additions) | would read: Terastodon on the Aura or its host (`TeraAuraHosted` / `TeraLandAura`). Invisible today (gap G1). | would read: MER4 orders Spreading Seas / Tide Shaper onto the Sprawl's Forest (`MerfolkDuel.cpp:146-172`), and an islandized Forest drops Sprawl. Invisible today (gap G1). | would read: Ulamog target. Invisible today (gap G1). | blind |

**How each opponent reaches its reader within the three rounds:**
* **Stompy:** Terastodon from hand, Natural Order (4 mana, sacrifice a green creature), Worldly Tutor, or a hard cast off
  the elves.
* **Merfolk:** Sink into Stupor, 2 copies, {1}{U}{U}.
* **Cyclone:** Ulamog via Unpredictable Cyclone's free cast, which is the deck's main plan.

**Annihilator** (Emrakul 6, Gyre 4) makes every permanent, Auras included, sacrifice fodder. Our own lookahead combat
resolves it on the line's real state (`DuelChannel.cpp:4288`), additions included, so that role is seen with or without the
forecast. I did not verify whether the edict hook is armed inside the forecast game.

**Cards checked and found not to read additions:**
* Stompy: Craterhoof, Hornet Queen, Ghalta, Vaultborn, World War Hulk, Worldspine, Call of the Wild (own side).
* Merfolk: Vodalian Hexcatcher (counters SPELLS, and we cast nothing in the forecast), Cosi's Trickster (our shuffles;
  none in the forecast), Aether Vial, Spreading Seas and Tide Shaper (lands only).
* Cyclone: Remand (spells), Brainstorm, Ponder, Brainsurge, Long-Term Plans, Seething Song, Street Wraith, Curator.
* Burn: Price of Progress counts nonbasic LANDS; all burn hits creatures, players or planeswalkers only.

---

## 5. Recommendation: which additions could share one game per opponent

### 5.1 The proposal's fold set {mana Auras, Sterling Grove, Exploration, Presence}

| Opponent | Status | What a fold would miss |
|---|---|---|
| Midrange Burn | **Already folded, soundly** (`ADD_BLIND`, default ON), together with O-Ring. Exception: while EE has an Opalescence or Evening on board or in the line, nothing folds. That is correct, because Opalescence makes them burnable creatures. | nothing |
| Stompy Surprise | **Lossy.** | A Terastodon (often via Natural Order on round 2-3) aimed at Presence, Grove or Exploration, and the 3/3 Elephant we would get. Also a different spread of Tera's three targets: with an extra legal target, Tera may spare a land. The base game shows Tera hitting other permanents and keeps the folded one alive in the line. |
| Merfolk | **Lossy.** | Sink into Stupor bouncing the folded permanent (a tempo line that matters most for Grove, whose loss unshrouds the rest), or Merfolk spending its Sink differently because a target exists. |
| Unpredictable Cyclone | **Lossy.** | Ulamog's cast trigger exiling the folded permanent (Ceaseless Hunger takes two) or destroying it (Gyre), and Cyclone's choice of Ulamog targets shifting. |

The mana Auras are not in any addition set today, so for them the proposal is the status quo, and a model gap rather
than a fold (G1).

None of the lossy folds may ship under your rules without:
1. a held-out A/B on the EE-Stompy, EE-Merfolk and EE-Cyclone pairings;
2. a d8 b0 / DPE check that the folded games never hold the best line;
3. your agreement.

Even then it should be built default OFF. My read is that the miss is **infrequent but real**. It needs the opponent to
find its one answer card within three rounds, and to prefer the folded permanent over Opalescence, Evening or Wave, which
outrank it (lock verdict 1, threat tiers T1-T5). When it does fire, it changes which of our permanents survives. I
recommend **not** folding these. If the cost must come down, use the re-prices and the sound reuse below first.

### 5.2 Additions that must keep their own games (genuine readers on every opponent)

* **Parallax Wave:** every opponent reads it, Burn included.
* **Opalescence and Enchanted Evening:** cross-side. They also correctly keep every other addition in the set, since they
  can animate it.
* **Oblivion Ring:** vs Stompy, Merfolk and Cyclone.

### 5.3 A narrower candidate that may be sound (not built; it needs a review before anyone may call it sound)

**"Grove-covered fold".** Against an opponent whose only readers of our noncreature permanents are TARGETED answers, an
otherwise inert addition (Presence, Exploration, O-Ring, a second Grove) that carries baked hexproof would be invisible
there. The hexproof comes from one of our Groves in the line's state (`SnapshotPerm`, `DuelChannel.cpp:785-792`).

* **Stompy: plausibly.** Terastodon and Altisaur are targeted. Tera's ranking only orders legal targets.
* **Merfolk: plausibly.** Sink into Stupor is targeted; Image copies creatures only; Seas and Tide Shaper hit lands.
* **Cyclone: no.** Annihilator is an untargeted sacrifice. It fails closed unless the forecast's edict handling is shown
  not to read the projection.
* **Conditions:**
  * no type static on either board or in the set (Opalescence would make it a creature, and Toxic Deluge or Image could
    then read it);
  * a review, per card, that the opponent's list holds no untargeted reader;
  * the Grove itself stays in the set.
* **Caveat: the baked hexproof outlives the Grove.** It is a static keyword on the projection, so a Grove the opponent
  destroys in round 1 still leaves its old charges hexproof in rounds 2-3 of the forecast. Under the code's model the fold
  is therefore an identity. Against real rules it inherits that approximation, which only bites when a second removal
  comes after the Grove died.

This is the only route I see to a sound fold of Grove-adjacent additions against Stompy and Merfolk. Its saving is
unmeasured.

### 5.4 Sound cost levers that drop nothing

* **Prefix resume** (`addcf-bound.md` section 6, not built). A set whose additions all enter at round r >= 2 is identical
  to the set without them for rounds 1..r-1. Resuming from that game's snapshot saves those rounds.
  * It cuts no game and no turn, so it fits your "don't cut forecast games or turns" ruling.
  * Its prerequisite, `MTG_DUEL_CTR_RESUME`'s per-turn cache scope, is itself a play change and is default OFF.
* **`ADD_CF_AFFORD` / `ADD_CF_CHARGE`** (section 2.5). These are re-prices, inert at an unlimited budget. Your call
  after an A/B.

---

## 6. Gaps found while answering (model issues, not part of the fold question)

* **G1. Auras are never additions.** A Utopia Sprawl or Wild Growth cast during the line is invisible to every opponent
  forecast.
  * What is missed: Merfolk's MER4 Seas / Tide Shaper ordering onto the Sprawl's Forest (which also knocks the Sprawl
    off), Stompy's Terastodon on the Aura or its host, and Cyclone's Ulamog.
  * Small, and it is the proposal's "mana auras fold into one game" made permanent.
* **G2. O-Ring's exile is not linked in the addition game.** The card our added O-Ring exiled enters the counterfactual
  as a plain removal: dest 2, or graveyard under the zone fold (`DuelLandForecast.cpp:331-358`, `ApplyForecastRemovals`
  lines 488-489). Nothing links it to the projected O-Ring.
  * So the opponent cannot free its permanent by destroying, bouncing or exiling the O-Ring in the forecast.
  * `TeraHoldsOurCard` and EE's "O-Ring holding a card of the remover's" tier never fire there.
  * This makes O-Ring look weaker to the opponent than it is. I am fairly sure, but it should be confirmed.
* **G3. An added Grove does not shroud the start-board enchantments.** Only the addition's own projection is
  inserted. The start-board projections keep the keywords they had when the forecast was made, so an added Grove leaves
  them targetable in the opponent's game.
* **G4. Entry-round dating at k = 3.** An addition made in our turn T+1 is dated to round 1 when read at the k = 3
  crossing (`at = 1`). That game then lets the opponent answer it a round early. The line applies only round 3's hits, so
  a removal the opponent made in round 1 never reaches the line, while the opponent's round-3 board assumes it happened.
  * This bears directly on your "future turn" concern, because it is the one place the timing of a later-turn addition
    is modelled wrong.
  * An exact entry round would need a per-permanent entered-round field; today only `entered_this_turn` exists
    (`Permanent.h:717`). Exact dating would also merge some keys (fewer games).

## 7. Reverse direction, for completeness

These are the opponents' additions read in EE's forecasts. EE is never blind: it holds Force of Vigor, O-Ring, Calming
Verse and Opalescence, so every eligible opponent addition is replayed:
* Stompy: Sol Ring, Call of the Wild, World War Hulk;
* Merfolk: Aether Vial (Spreading Seas is an Aura);
* Cyclone: Unpredictable Cyclone, the Gap B origin case;
* Burn: Chandra.

These games are the expensive ones (~25 s each vs Stompy, `addcf-bound` r2 B), and nothing in item 1 touches them.

## 8. For the USER

* **What item 1 would change:** nothing against Burn (already folded soundly). Against Stompy, Merfolk and Cyclone it
  would drop real opponent answers: Terastodon, Sink into Stupor and Ulamog aimed at Grove, Presence, Exploration or O-Ring.
* **My recommendation:** do not adopt the item as proposed. If you want, I can have the "Grove-covered fold" (5.3) reviewed
  as a candidate sound fold. Pursue the cost through the re-prices and the prefix resume instead.
* **Question, with the default taken:** should the lossy fold (5.1, Stompy / Merfolk / Cyclone) be built default OFF and
  A/B'd at all? Default taken: **no, not built**. The sound levers come first.
