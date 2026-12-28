# CARDS4 -- the last four unimplemented control-deck cards

Branch `wip/ctl-cards4`, made from `origin/wip/ctl-int10` (d49baa564). Each card below was the only missing card
of its deck at int10:

| Card | Deck(s) | Before (int10) | After |
|---|---|---|---|
| Dig Through Time | Atemsis, Reduce Cost Instants | missing | covered, status full |
| Embereth Shieldbreaker // Battle Display | Artifact Destruction | missing (the decklist NAME only) | covered |
| Jaya, Fiery Negotiator | Red Land Destruction | missing | covered |

`python3 scripts/analyze_deck.py --coverage-only "decks/<Deck>/<Deck>.cod"` now reports `missing []` for all four
decks.

The oracle text was verified against `logs/control-decks/scryfall-oracle.json` (primary checkout), not from memory.
No wip branch held prior work on Jaya or Dig. I searched wip/ctl-p1a, p1b, castorder-c, w3-ldf and every
`wip/ctl-*`, and the only hits were the Embereth / Battle Display entries.

Cast orders: `docs/design/control-decks-user-questions.md` lists each card's position (Dig #18 in Atemsis; Jaya
#4 in RLD-0, and RLD-2 says "Pyroclasm first"; Battle Display 16 and Embereth 20 in Artifact Destruction). Every
one of those entries reads "Default: the generic order", so no cast-order code was added. Those USER questions
stay open, and their documented default stands.

---

## 1. Dig Through Time

Oracle: *Delve. Look at the top seven cards of your library. Put two of them into your hand and the rest on the
bottom of your library in any order.* ({6}{U}{U} instant.)

### What was built
- **Delve reuses the shared P5 route unchanged.** It covers DelveClasses, DelveMaxFor, DelveReducedCost,
  DelvePicks and ApplyDelveExile, plus the TurnSolver delve post-pass (count x pick) and the executor. All of
  them key on `params.delve`, so Dig only needed `"delve": true`.
- **A multi-card cast look-take.** This is a new `CardParams::cast_dig_take` (default 1; validated at load: a
  value above 1 needs `cast_dig_mandatory` and `cast_dig_count >= take`).
  - `PerformCastDig(state, controller, def)` (SpellEffects.h) is the ONE dispatcher. Both worlds' cast-dig sites
    call it: `EffectHandler` and TurnSolver `apply_one`. When `cast_dig_take == 1` it makes the exact old
    `PerformLookTakeDig` call, so every existing cast dig (Impulse, Peer Through Depths, ...) is unchanged.
  - `LookTakeMultiCandidates`: every distinct pick of `min(take, legal)` looked cards.
    - The picks are k-combinations over the provider's ranking (EtbDigCandidates, then any legal card it left
      out, since the take is mandatory), in lexicographic order of rank positions. Candidate 0 is therefore the
      provider's top two.
    - **Folded by the sorted NAME multiset.** This is the sound identity fold that Sea Gate Oracle's single take
      already uses: the same names give the same hand and the same library contents.
    - It is never capped: C(7,2) = 21 at most.
  - `PerformLookTakeDigMulti`: the resolution.
    - **The pick is SEARCHED.** It reads the rank pin `g_scripted_etbdig_choice` (Plan::etbdig_choice, consumed
      exactly like the single take's pin).
    - The TurnSolver cast-dig axis is sized by `LookTakeMultiCandidates(...).size()` when `cast_dig_take > 1`,
      so the search branches over every distinct pair.
    - Under the blind search, the pick is re-decided after the look (AskBlindOutcome over every candidate).
    - A human picks card by card: the dig chooser, role `dig_take_one`, with the AI's candidate preselected.
    - Unpinned (beyond the horizon, or the d0 runner) the pick is candidate 0. That is the permitted playout
      policy.
  - The two cards ENTER HAND (`HandEntryReason::Dig`). They are not draws: no draw triggers, no draw cap, and
    `cards_drawn_this_turn` is unchanged.
  - The other five go to the bottom in look order. The printed "any order" cannot be observed until the library
    is drawn through, so this is an identity fold. See open question Q6.
  - A short library: look at what is there, and take `min(2, it)`.
  - The put-back window now counts `max(1, cast_dig_take)` cards.
- **Duel end-step cast with delve** (`OpponentResponses.cpp`):
  - The own-instant end-step option (b) is now offered once per delve count k = 0..DelveMaxFor. Each is priced at
    `DelveReducedCost(cost, k)` and labelled `Dig Through Time (delve k)`.
  - `CastOwnInstantPay(..., delve_k)` exiles k graveyard cards at casting, after the card has left the hand
    (CR 601.2h). Which cards are exiled is an `OwnerChoose` over `DelvePicks`, searched by the driver.
  - Every non-delve card gets k = 0 only, which is the old option exactly.
  - The duel `OwnInstantWindow.inc` already classified cast-dig cards as `Resolve` (it names Dig in a comment), so
    the resolution goes through `PerformCastDig`.

### INTEGRATION NOTE: a second Dig Through Time already exists on the shared branch
`origin/phase-1-2-deck-analyzer` already carries its own Dig Through Time, for the Donate deck. It was squashed
there from commits 8bb40c064 and 1d27c3bfe on `wip/donate-*` (2026-12-09) and is not on feature/control-mode.

That implementation differs from this one in three ways:
- It uses a draw_spell with `dig_look 7` / `dig_take 2` through `ResolveLookTakeN`.
- The pick has its own searched axis, `Plan::looktake_choice`.
- Delve is a different route: `CardParams::delve` priced in EffectiveSpellCost, with the count on
  `Action::delve_exile`, `PayDelve` and `MTG_DELVE_MAX_FOLD`.

feature/control-mode's P5 delve (Treasure Cruise) was already a parallel route to the shared branch's delve before
this work. Dig only adds a second card to that existing divergence. When feature/control-mode and the shared
branch are integrated, cards.json will hold two Dig entries and the code two delve routes and two look-take-N
routes. One of each has to be chosen then. I followed the brief, which says to reuse the delve that exists on this
branch. This is an integration item for whoever merges the two branches, not a play question.

### Design choices
- I extended the cast-dig family rather than writing a bespoke Dig effect. It shares the pin, the axis, the
  human chooser and the reveal logging with Impulse.
- The search axis is the whole pair, not two sequential picks. One axis value per distinct resulting hand is the
  fold-correct shape: two sequential picks would enumerate {A,B} and {B,A} separately.

### Tests (`test/unit/test_ctl_cards4.cpp`)
- data: delve, count 7, take 2, mandatory, instant; Impulse keeps take 1.
- Resolution: two into hand, library 10 -> 8, `cards_drawn_this_turn` unchanged, the five on the bottom in look
  order, the three unlooked cards on top.
- 21 candidates for 7 distinct names; the unpinned pick = candidate 0; pin 1 = candidate 1, a different pair.
- Fold: 4 Island + 3 Mountain = 3 picks; a 1-card library takes 1; an empty library takes nothing.
- Delve: DelveReducedCost removes generic only ({U}{U} kept); DelveMaxFor with six graveyard cards = 6.

### mtg-rules self-review
- Delve (CR 702.66): exiling cards pays for generic mana only, during casting (cost payment), and the card cannot
  exile itself (it is on the stack). Both the goldfish route (shared P5) and the new duel route exile after the
  card has left the hand. PASS.
- "Look at ... put two into your hand" is not a draw (CR 121.1: drawing is a distinct action). It enters hand
  with `HandEntryReason::Dig`, so no draw count, triggers or replacement. PASS.
- "The rest on the bottom in any order": the order is the controller's choice. Look order is a fold, because the
  order is hidden until those cards are reached. Disclosed as Q6.
- No targets, so no fizzle check is needed. Instant timing: the goldfish engine casts it in its main phase (no
  goldfish opponent end step: Q5). The duel offers it at the opponent's end step, the typical play.
- No greedy pick in the window: the pair is a searched axis. Candidate 0 is used only beyond the horizon. PASS.

### Sanity evidence
DEFERRED to the parent's pooled integration run (USER direction relayed 2026-12-28: no further deck-agent duel or goldfish games). Prepared, not run: `build/scratch/ctl-cards4/duel/manifest.json` (12 duel jobs; Atemsis and Reduce Cost Instants each vs three small-set decks) and `build/scratch/ctl-cards4/run_duel.sh`. What to read in the logs: a `Dig Through Time` cast with `(delve k)` in the end-step option label or a `delve` reduced bill on our turn, the look reveal of seven and two cards entering hand, and the hand size +2 with no draw count.

---

## 2. Embereth Shieldbreaker // Battle Display

Oracle: *2/1 Human Knight {1}{R} // Battle Display {R}, Sorcery -- Adventure: Destroy target artifact. (Then exile
this card. You may cast the creature later from exile.)*

### What was built
- The card was **already fully implemented at int10** (P1a: the typed destroy route, the adventure, and its tests in
  `test_ctl_p1a.cpp`). The coverage gap was only the decklist NAME, `Embereth Shieldbreaker // Battle Display`.
- The fix is `"scryfall_name": "Embereth Shieldbreaker // Battle Display"` on the existing entry. Both
  `CardDatabase::CanonicalName` (the engine's deck loader) and `analyze_deck.py`'s `CanonicalCardName` honour that
  alias. No engine change was needed.

### Tests
- `CanonicalName("Embereth Shieldbreaker // Battle Display") == "Embereth Shieldbreaker"`, and the canonical name
  resolves to a definition.
- The behaviour itself is covered by the existing P1a tests (unchanged, still passing).

### mtg-rules self-review
- Adventure (CR 715): cast as Battle Display, then exiled and castable later as the creature; the "target artifact"
  is checked at cast and at resolution. Reviewed in P1a; this change touches nothing beyond the name. PASS.

### Sanity evidence
DEFERRED, same reason. Prepared: the Artifact Destruction jobs in the same manifest (vs Cyclone, EE, Merfolk). What to read: the deck now LOADS (the alias), and Battle Display targets an artifact, then the creature is cast from exile.

---

## 3. Jaya, Fiery Negotiator

Oracle: *{2}{R}{R} Legendary Planeswalker -- Jaya, loyalty 4.*
- *+1: Create a 1/1 red Monk creature token with prowess.*
- *-1: Exile the top two cards of your library. Choose one of them. You may play that card this turn.*
- *-2: Choose target creature an opponent controls. Whenever you attack this turn, Jaya deals damage equal to the
  number of attacking creatures to that creature.*
- *-8: You get an emblem with "Whenever you cast a red instant or sorcery spell, copy it twice. You may choose new
  targets for the copies."*

### What was built
All four abilities go through the shared `ApplyLoyaltyAbility`, so both worlds use them. Planeswalker plumbing
(one activation per turn, sorcery speed, loyalty death) is existing code.

- **+1** `monk_token_11_prowess`:
  - It calls the shared `CreateToken(state, c, 1, 1, {"Monk"}, "R", {"Prowess"})`. Prowess is read off the
    token's own keyword by `FireProwessFor`.
  - `BuildTokenProto` learned the `Prowess` keyword.
  - Search value: DMG x (ExpectedAttacks - 1), floor 1. The cast-turn table gives extra = DMG.
- **-1** `impulse_exile_choose_one` (`ResolveJayaImpulse`):
  - The keep is SEARCHED. The search emits one ActivateLoyalty variant per keep rank (`ponder_keep` 0/1, mapped
    to `cast_take`). Rank order comes from the provider's `SituationalCardRank` (a stable sort, look order within
    a tier).
  - Under the blind search, the keep is re-decided after the look. A human picks with the dig chooser (role
    `impulse_keep`).
  - The kept card is STAGED, playable this turn only (`m_staged_expiry = TurnSeq()`). A land uses the land drop,
    since the card says "play". The other card stays exiled.
  - Breakpoint site 10 recognises the effect, so the search re-solves after the reveal.
- **-2** `attack_trigger_damage_target_creature`:
  - Legality: there must be an opposing, targetable creature, and it must equal the searched `enchant_target`
    unless a human chooser is set. With none, the ability is not activatable and no loyalty is paid.
  - The search emits one action per opposing targetable creature.
  - The activation stores the target's card number in the new `GameState::jaya_attack_mark`. The untap step
    clears it in both worlds.
  - The delayed trigger, `FireJayaAttackMark`, fires at each declare-attackers step of that turn in which the
    controller attacks with one or more creatures. It runs right after the existing attack triggers, in both
    `GameEngine::CombatPhase` and `SimulateOneCombat`, so it lands before blockers.
  - It deals damage equal to the number of attackers through `DealPermanentAbilityDamage`, with Jaya as the
    source (red, noncombat).
  - It does nothing once the creature has left the battlefield or is no longer a creature.
  - The attacker index list is repaired by card number afterwards, because the damage may kill the creature and
    shift indices.
- **-8** `emblem_copy_red_instant_sorcery`:
  - The emblem is stored as `Player::emblem_copy_red_is` (a count; each emblem copies twice).
  - At each cast, `JayaEmblemCopies` adds 2 x emblems copies of a red instant or sorcery. They go to P12's
    `spell_copy_pins`, in both `AIEngine::CastSpellFromHand` and `apply_one`, beside the Pyromancer Ascension
    copies.
  - Search value: amount x 3 x DMG.
- **State plumbing:**
  - Both new fields sit in existing padding, so the layout tripwires stay `sizeof(GameState) == 2256` and
    `sizeof(Player) == 256`. A `-Wpadded` probe found a 4-byte hole before `players` and a 1-byte pad after
    `nc_landmiss`.
  - Both fields are folded into the Dominance key and the TurnSolver sim key, value-gated, so every existing
    state hashes as before.

### Design choices
- One mark per turn (a second -2 is impossible anyway: one loyalty activation per walker per turn). With two
  Jayas (legendary, so only one can stay on the battlefield), a second mark would overwrite the first. Q2.
- The -2 delayed trigger resolves immediately at declare attackers and opens no duel response window. Q3.
- Emblem copies keep the original's target (the Ascension precedent, CR 707.10c "you MAY choose new targets").
  The per-copy new-target axis is deferred (`docs/design/spell-copy-p12.md` section 3). Q1.

### Tests
- +1: loyalty 4 -> 5; the token is a red 1/1 creature with prowess; `FireProwessFor` on Lightning Bolt gives it
  +1/+1.
- -1: loyalty 4 -> 3; rank 0 and rank 1 keep DIFFERENT cards; the kept card is staged with expiry TurnSeq; the
  other card is in exile; the third library card is untouched.
- -2: with only an own creature as a target, no activation and no loyalty paid. With an opposing 4/4: marked,
  loyalty 4 -> 2. Two attackers deal 2 damage, and the attacker indices are repaired. A second attack that turn
  deals 2 more, which is lethal: the creature is gone and the indices are still repaired. No attackers, no
  damage.
- -8: no emblem means 0 copies. After -8: Bolt 2, Pyroclasm 2, Counterspell 0 (blue), Llanowar Elves 0
  (creature), the opponent 0; two emblems give 4.
- Enumeration (`CollectActionsForTest`): one +1 action, two -1 keep variants, and one -2 per opposing creature
  (targets {81, 82}).

### mtg-rules self-review
- Loyalty abilities (CR 606): one per walker per turn, sorcery speed, cost paid first. Existing shared code. A -2
  with no legal target cannot be activated (CR 602.2b / 601.2c); the pre-check returns before the loyalty is
  paid. PASS.
- +1 token: the token is red and has prowess. Prowess (CR 702.108) triggers on a noncreature spell, through the
  shared `FireProwessFor`. PASS.
- -1: "exile ... choose one ... you may play that card this turn". The choice is made on resolution. The unchosen
  card stays in exile. "Play" includes a land, which uses the land drop. The window ends at the end of the turn
  (staged expiry). PASS.
- -2: "Choose target creature an opponent controls" is targeted at activation and re-checked on resolution (the
  engine resolves the activation at once, with the same predicate). "Whenever you attack this turn" is a delayed
  triggered ability (CR 603.7) that triggers when attackers are declared (CR 508.3a). "That creature" is not
  re-targeted, so later hexproof does not stop it. If the creature has left, it is a new object and nothing
  happens (CR 400.7). PARTIAL: the trigger does not use the stack in the duel (no response window, Q3). The
  damage is otherwise rules-correct (noncombat, from Jaya, last-known info if she has left).
- -8: the emblem lives in the command zone and cannot be removed; it is modelled as a counter on the player.
  "Whenever you cast" is a cast trigger, so the copies are not cast (no prowess, no storm count) and resolve
  before the original: P12's machinery. PARTIAL: copies keep the original target (Q1).
- No greedy pick in the window: the -1 keep and the -2 target are both searched axes, one action per option.
  "Do nothing more" is unaffected. PASS.

### Sanity evidence
DEFERRED, same reason. Prepared: the Red Land Destruction jobs (vs Stompy, Merfolk, Burn). What to read: `Jaya, Fiery Negotiator +1` with a Monk token, `-1: exiled 2, may play X this turn`, `-2: marks <creature>`, then `-2 trigger: N damage to <creature>` at our attack.

---

## Goldfish byte-identity

Only the BEFORE arm ran. The coordinator relayed a USER direction on 2026-12-28 that deck agents run no further
goldfish or duel games: the parent covers them in one pooled run at integration. So this check is DEFERRED to the
parent.

- **Before arm.** int10 binary `build/wt/ctl-int10/Release/mtg` on d49baa564. Manifest
  `build/scratch/ctl-cards4/gf/manifest.json`: Five Colour (Jared / Oko / Nissa walkers, Impulse) and Midrange
  Burn, 4 games each, seed 424201, d3, b10, `ignore_play_profile`. Output `build/scratch/ctl-cards4/gf/base/`:
  - `GF__FiveColour: played=4 avg=5.5000 digest=a30ca402a13935a3`
  - `GF__MidrangeBurn: played=4 avg=4.0000 digest=ddd5b30f18c9ea3c`
- **After arm (deferred).** `bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- bash
  build/scratch/ctl-cards4/run_gf.sh after <cards4 binary> <cards4 worktree>`, then compare the two digests above.
- **Expected: byte-identical.**
  - Every new state field is 0 without the cards, and its key folds are value-gated.
  - `PerformCastDig` with `cast_dig_take == 1` makes the exact old call.
  - `FireJayaAttackMark` returns at once on a 0 mark.
  - The emblem copies are 0 without an emblem.
  - The duel delve loop is k = 0 only for a non-delve card.
  - The put-back window adds `max(1, 1) = 1` exactly as before.
  - The one goldfish-reachable change for other decks is NONE. The new loyalty enumeration rows only match Jaya's
    effect names, and the breakpoint row only matches `impulse_exile_choose_one`.

## Unit suite

**NOT RUN. Build state: not verified.** Two builds ran (the cap the coordinator set):

1. **cards4a (build=1).**
   - Every touched translation unit compiled cleanly. That covers TurnSolver.cpp, SpellEffects.cpp,
     OpponentResponses.cpp, AIEngine.cpp, GameEngine.cpp, EffectHandler.cpp, CardDatabase.cpp and the new
     test_ctl_cards4.cpp, at 478 of 654 steps.
   - One unrelated test translation unit (test_combat_staged_out.cpp) failed with SpellEffects.h "redefinition"
     errors. The cause was my own comment-only edit to SpellEffects.h, saved while that build was compiling (a
     PCH/header race). It was not a code error.
2. **cards4b (build=1).**
   - It failed on my review-time edit to the Jaya -1 enumeration: I had bound the library as
     `const std::vector<Card>&`, but it is a `Library`.
   - Fixed to `const auto& jlib = ap.library;`. This is the same access shape as the `ap.library[...]` reads
     elsewhere in TurnSolver.cpp and as the code that compiled in cards4a. The edit also keeps the same-name
     identity fold.
   - The fixed tree has NOT been built: no build was left under the cap.

**Owed to the parent, in this order:**
1. One build of the branch tip.
2. The unit suite (`mtg-test`, which includes the 10 new `CARDS4` cases).
3. Coverage. It was already confirmed clean by `analyze_deck.py --coverage-only`, which does not need the binary.

## Open questions (each with the default taken)

1. **Jaya -8 copies keep the original target.** The rules allow a new target for each copy (CR 707.10c).
   Default: keep the original (the Pyromancer Ascension precedent; the per-copy new-target axis is deferred in
   docs/design/spell-copy-p12.md section 3). This matters only after a -8, which needs loyalty 8.
2. **One Jaya attack mark per turn.** Default: a second mark in the same turn overwrites the first. It can happen
   only with a second Jaya, which the legend rule removes.
3. **The -2 delayed trigger opens no duel response window.** The opponent cannot respond to it on the stack (for
   example, pump the creature in response). Default: it resolves at declare attackers, before blockers, in both
   worlds.
4. **The emblem is not on the duel wire** (the duel protocol's state export). Default: it is not exported. Each
   side's engine reads its own player's field.
5. **No goldfish opponent end step for Dig.** In goldfish, Dig is cast in our main phase like every other
   goldfish instant. The duel offers it at the opponent's end step. Default: unchanged.
6. **The bottom order of the five unchosen looked cards** is look order (an identity fold, since the order is
   hidden until those cards are reached). Default: look order.
7. **The cast-order positions** of Dig (Atemsis #18), Jaya (RLD-0 #4; RLD-2 "Pyroclasm first"), Battle Display
   (16) and Embereth (20) are still open USER questions in `docs/design/control-decks-user-questions.md`.
   Default: the generic order, as documented there.
