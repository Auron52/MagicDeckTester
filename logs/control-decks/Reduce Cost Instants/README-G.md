# Reduce Cost Instants: agent G (spells), Stage-2 research summary

Cards: Cunning Wish, Mystical Teachings, Whir of Invention, Waterlogged Teachings, Sprout Swarm, Curtains' Call,
Frantic Search, Veil of Summer. All 8 are drafted, none deferred. Code was read on `wip/ctl-premerge` (e869c4072).
Oracle text was fetched from Scryfall, one request per card.
Agent F (counters: Rewind, Unwind, Perplex, Arcane Denial, Exclude, Snap, Evacuation) drafted into this same directory.

## Tiers

| Card | Tier | What it needs |
|---|---|---|
| Cunning Wish | 1 | Data only: Living Wish with `tutor_types [Instant]`. Works as-is in goldfish and in the duel's existing end-step window (`IsInstantTutor` keys on `tutor_to_hand`; the wish pool is on the wire). |
| Waterlogged Teachings // Inundated Archive | 1 (+ the shared Flash filter) | Mystical Teachings' tutor with no flashback, on the Legion Leadership MDFC shape (`mdfc_back_enters_tapped`). Hybrid `{U/B}` front pip. |
| Mystical Teachings | 2 | One-line `"Flash"` pseudo type name in `CardMatchesTypeName`. Flashback already exists. Duel gap: flashback at the end step needs package R7. |
| Frantic Search | 2 | Careful Study (`draw 2`, `post_draw_discard 2`) plus `untap_lands_on_resolve 3` (core C1, shared with F). Duel: the discard pair must be searched in `CastOwnInstant`. |
| Curtains' Call | 2 | Typed destroy route with a new Creature bit and an exact count of 2. Reuses Force of Vigor's pair enumeration and the `FV<a>,<b>` pin, plus per-target 608.2b. **Undaunted** is new: a `OpponentHeads()` generic self-reducer. |
| Veil of Summer | 3 | Three per-turn statics: a per-player "can't be countered" lock read through ONE predicate (~12 raw `cant_be_countered` reads today); hexproof from colours for the player and for the permanents present at resolution; a record of the colours each player cast this turn. |
| Whir of Invention | 3 | The Chord X put-tutor branch generalised past its creature hard-code. **Improvise** is new (convoke's sibling, generic only, artifacts). The put Anvil's imprint needs a pin (see E1). |
| Sprout Swarm | 3 | Existing token + buyback face (inherits convoke). New: a generic noncreature convoke cast branch, and the unbounded buyback loop driver (CR 732 shortcut). |

## Shared cores (new unless marked)

- **S-FLASH:** `CardMatchesTypeName("Flash")` returns `HasKeyword(Keyword::Flash)`. Used by Mystical and Waterlogged Teachings. Byte-identical elsewhere.
- **S-IMPROVISE:** `improvise`, `ClassifyImproviseBodies`, `Action::improvise_taps`. Modelled exactly like convoke. Used by Whir.
- **S-CONVOKE-GENERIC:** convoke enumeration for any noncreature, non-X spell and its kicked/buyback face. Used by Sprout Swarm. The maths is the existing `ApplyConvokeReduction`.
- **S-LOOP:** `ApplyBuybackTokenLoop` plus `Action::loop_count`, following the `ApplyBlinkLoop` precedent. Used by Sprout Swarm.
- **S-UNDAUNTED:** generic reduction of `gamesetup::OpponentHeads()` inside `EffectiveSpellCostImpl`. Used by Curtains' Call.
- **S-DESTROY-N:** `kDestroyTypeCreature` plus `destroy_target_count`, built on the existing P1a typed destroy route and the Force of Vigor pairs. Used by Curtains' Call.
- **C1 (shared with F):** `untap_lands_on_resolve` and the single predicate `LandUntapRefund`. Used by Frantic Search, Rewind, Unwind and Snap. `rewind.json` holds the full site list. We picked the same param name independently.
- **Veil locks:** `colors_cast_this_turn[2]`, `turn_player_locks2`, `Permanent::temp_hexproof_from_colors`, and the `SpellUncounterableNow` predicate.
- **Existing, reused:**
  - the wish route (Living Wish);
  - mana buyback (Shattering Pulse, P1a);
  - `cast_creates_tokens` (Spore Swarm);
  - the MDFC back trick;
  - flashback;
  - the Semblance Anvil imprint and discount (premerge P13, already applied in the caster-keyed reducer walk);
  - the duel end-step own-instant window (`OwnActionOptions`, priced with `EffectiveSpellCostFor(caster)`).

**Cost reducers in the engine.** Convoke exists (Chord shape and creatures only). Affinity exists (`affinity_for_subtype`). The Medallions, Warchief, Ragemonger and Semblance Anvil exist in the reducer walk. Improvise and undaunted are new.

## Engine-fix items (ordered by impact on this deck)

- **E1. A Semblance Anvil put by Whir imprints nothing.** `SpellEffects.h` ~20139 says "a put ... declines", because the imprint pin rides the Anvil's own cast. The Anvil is Whir's only target in this list, so Whir is useless until its variants carry an imprint axis and the put passes `etb_kx`.
- **E2. No convoke route for a plain noncreature spell.** Without S-CONVOKE-GENERIC, Sprout Swarm is cast only with full mana.
- **E3. The free loop cannot be found.** Two Anvils make buyback Sprout Swarm cost `{G}`, which a convoked green Saproling pays. The search cannot unroll that, so it needs S-LOOP. Taking the largest iteration count is a sound dominance (each free iteration only adds a 1/1); the cap is a representation bound sized above lethal plus blockers.
- **E4. The Chord put-tutor branch hard-codes creatures.** `TurnSolver.cpp` ~47921 has `if (!lcard.IsCreature()) continue;`. It should read `tutor_types` (byte-identical for Chord and Green Sun's Zenith).
- **E5. Same-turn reducer credit misses some Anvils.** It must cover an Anvil put by Whir (pinned imprint) and must let the loop's precondition become true later in the same plan.
- **E6. Duel end-step coverage.**
  - Already covered: hand tutors (Cunning Wish, Mystical Teachings, Waterlogged Teachings).
  - Missing: an instant put-tutor family (Whir; it also closes Chord's off-turn gap); an instant token-maker family at EndStep and AfterAttackers (Sprout Swarm, including flash chump blockers); flashback at the end step (R7, Mystical Teachings); a searched post-draw discard pair (Frantic Search); re-priority after a resolved own option (Frantic Search chaining).
- **E7. Veil's one predicate.** Every counter-legality read must go through `SpellUncounterableNow`; the list is in `veil-of-summer.json`. Its targeting sites also need the source's colours threaded through.
- **E8. Exact-2 destroy with one enemy creature.** The S13 own-target prune would make Curtains' Call uncastable against a single threat at every budget. See Q3.
- **E9. Off-turn instant removal.** Curtains' Call during the other side's combat or end step waits on the W3 §9 family, the same as Shattering Pulse and Go for the Throat.
- **E10. Skill text fix.** `.claude/skills/mtg-rules.md` says undaunted is "{1} less for each opponent **beyond the first**". That is wrong: CR 702.125a and the reminder text say each opponent.

## Goldfish off-turn: a note, not a separate defect

Goldfish has no opponent-turn priority. Against a passive opponent, a spell cast at the opponent's end step uses the same mana as our own main 2, and convoke bodies are tapped (attackers) or untapped the same way in both. Second main is auto-enabled because the deck runs convoke (`DeckUsesSecondMain`). The only observable difference is cleanup timing: cards drawn at the opponent's end step are not discarded to hand size before our next turn. This is the same deferral the USER approved for Chord of Calling on 2026-10-04. Each card's bracket note discloses it as a PARTIAL (see Q2).

## USER questions (each has a default; nothing waits on them)

- **Q1. Is the 15-card side zone the Cunning Wish toolbox, reachable as singletons in every game, or a real games-2/3 sideboard?**
  - Default: the wish toolbox. Every side card is an instant, matching the Living Wish precedent and the Karn Q4 default.
- **Q2. In goldfish, may "cast at the opponent's end step" collapse to our main 2, disclosed as a PARTIAL as with Chord (2026-10-04)?**
  - The only difference is cleanup-discard timing for draw spells cast at the end step.
  - Default: yes, disclosed. The duel gets the real end-step windows (E6).
- **Q3. Curtains' Call against a single opposing creature: may the search pair it with one of our own creatures (a Saproling) as the second, required target?**
  - Your S13 own-target prune was approved for single-target destroys. For an exact two-target spell it makes the card uncastable here at any budget.
  - Default: for exact multi-target specs only, admit our own creatures as filler when there are fewer than 2 opposing classes. Which own creature is still searched, ordered cheapest first.
- **Q4. Deck fact: is the intended kill two Semblance Anvils imprinting instants plus buyback Sprout Swarm (unbounded Saprolings, ideally at the opponent's end step or in our main 2), with Nexus of Fate re-found by Teachings for extra turns?**
  - Default: yes. Build the loop driver (E3) and the Anvil put-imprint (E1) first.
  - Also: should anything else be imprinted on the Anvil than a dead counter? The search decides; no provider rule is proposed.
- **Q5. Discard buckets for this deck (Frantic Search, and cleanup) are USER-owned and not drafted yet.** Batch 5 came after the 16-deck bucket drafts.
  - Default draft for the next step: goldfish-dead counters and Veil first, then excess lands, keeping Anvils, Sprout Swarm, Whir, Teachings and Cunning Wish.

## How the deck wins

- **Engine.** Semblance Anvil imprinting an instant makes every instant cost `{2}` less. Two Anvils make buyback Sprout Swarm (`{4}{G}`) cost `{G}`. A green Saproling convoked pays that `{G}`, so the loop is free and unbounded: as many 1/1s as needed in one instant-speed action. They attack the next turn. Goldfish: about 20 Saprolings kill on the following turn. Duel: life plus chump blockers, made at the opponent's end step so the tokens untap with us.
- **Assembly.**
  - Anvils: 4 copies, plus Whir of Invention (2 main + 1 side, X=3, improvise taps an existing Anvil) and Enlightened Tutor (4, Anvil to top; the existing upkeep tutor window draws it the same turn).
  - Sprout Swarm (1 main + 1 side): Cunning Wish (4) reaches the side copy; Mystical Teachings (4) and Waterlogged Teachings (4, also lands) find the main copy, Whir and Enlightened Tutor.
  - Digging: Dig Through Time, Sphinx's Revelation, Fact or Fiction.
- **Mana.** Under an Anvil, the land-untapping instants are mana-positive: Frantic Search (+2), Rewind (+2), Unwind (+1), and Snap on our own Saproling (+1). They fuel the turn the combo comes together.
- **Backup.**
  - With one Anvil: a buyback Sprout Swarm army each turn.
  - Nexus of Fate (wished from the side): an extra turn that shuffles itself back into the library, where the Teachings re-find it (`{3}{U}{U}` under one Anvil, `{1}{U}{U}` under two). An extra turn also lets freshly made Saprolings attack.
- **Control shell.** Memory Lapse, Rewind, Unwind, Perplex, Arcane Denial, Exclude, Cyclonic Rift, Evacuation and Curtains' Call (all F's except Curtains' Call). Veil of Summer pushes the combo through blue counters.
- **Goldfish expectation.** The counters, Exclude, Evacuation, Curtains' Call and Veil are dead. The clock depends on assembling two Anvils plus Sprout Swarm, so many games may run past the horizon without the loop. It is a duel-first deck; whether it is duel-only is the integration plan's Q2.

## Draft paths

`logs/control-decks/Reduce Cost Instants/`:
- `cunning-wish.json`
- `mystical-teachings.json`
- `waterlogged-teachings.json`
- `whir-of-invention.json`
- `sprout-swarm.json`
- `curtains-call.json`
- `frantic-search.json`
- `veil-of-summer.json`
