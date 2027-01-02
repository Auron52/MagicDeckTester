# White Knights: duel stage 1 -> 2 (cards, pairings, provider, code, review prep)

Branch `wip/idea-s2-wknights`, based on `wip/ctl-int13ke` (9e201dfc89). Brief: `logs/duel/ideas/STAGE2-BRIEF.md` (and
`IDEAS-BRIEF.md`); the deck's row in `docs/design/duel-next-set-proposal.md` (on `wip/idea-nextset`, section 5 item 5,
work package W1-W4). Inference and code only: nothing here was built or played. Every changed file passed
`g++ -fsyntax-only` through the small-job lane (section 4).

Stage 2 (`duel-small-set-stages.md`): "every 1v1-specific card behaviour and decision is implemented, against EVERY other
deck in the set: no `unsupported:` duel lines, no aborts, every card's cross-side effect modelled (targets, answers,
instant-speed windows)". The set is the combined 10: EE, Stompy Surprise, Merfolk, Unpredictable Cyclone, Midrange Burn
+ Delver Counterspell, 8 Rack, Dragonstorm, Mill, White Knights.

## 0. Summary

**Verdict: White Knights is NOT at stage 2 yet.** Three of its sixteen cards are wrong or missing in a duel, and two of
those are exactly the cards that make the deck interactive:

1. **Dauntless Bodyguard is a vanilla 2/1** (`template: vanilla_creature`, `parameters: {}`). Its ETB choice and its
   "sacrifice: the chosen creature gains indestructible" do not exist anywhere in the engine. This is the proposal's W1,
   and it needs an engine owner (D1 below: a per-object field, an ETB choice axis, and the response menus).
2. **Swords to Plowshares is never cast by the autonomous search in a duel.** The goldfish gate "cast Swords only with a
   Tainted Remedy live or in hand" (`TurnSolver.cpp` ~49137, `RemedyActiveOrInHand`; plan validity ~19525;
   `FindLifegainRemovalTarget` returns -1 without Remedy, `SpellEffects.h` 8074) applies in the duel unchanged. On the
   other side's turn it was also "not offered" (`OffTurnResponses.inc` W1-3 note). I coded the off-turn half (C3,
   default OFF); the own-turn half is an engine change (D2).
3. **Unexpectedly Absent was never cast autonomously** (the goldfish doctrine "we can just not cast for now",
   `OffersTuckRemovalCast` default false). Fixed in the provider for real duels (C2, the USER's ruling on the same card
   for Critter Lifegain), plus the off-turn X = 0 cast (C3, default OFF).

Also **partial**: Silverblade Paladin's partner is a provider single pick among several (highest power), not searched
(D3; a no-greedy-rule question once the duel makes the choice matter); Venerable Knight's dies trigger is not modelled
(D4); Basri's Cat lifelink and the cycling grant are not modelled (D5).

**Two corrections to the proposal** (section 9): Basri in this list is *Basri, Tomorrow's Champion*, a 1-mana legendary
Knight creature, **not a planeswalker** (W4 "Basri as a walker" does not apply); and **no card in the list has
protection from a colour** (the brief's "protection from red vs burn targets" has nothing to act on here).

**Coded here** (section 4): the duel provider (own threat tiers, answer-first class, early-land thresholds, UA in a real
duel), the off-turn Swords / Unexpectedly Absent responder options, and 4 unit-test cases.

## 1. Card table

Read from `src/cards/data/cards.json` at 9e201dfc89 (the list: `decks/White Knights/White Knights.cod`). Status:
**modelled** / **partial** / **missing** / **wrong** in a duel.

| Card (n) | What a duel exercises that goldfish never did | Status | Code |
|---|---|---|---|
| Dauntless Bodyguard (4) | "As this creature enters, choose another creature you control. Sacrifice this creature: the chosen creature gains indestructible until end of turn." An instant-speed answer to destroy / damage on the chosen creature: the opponent's burn (MBurn Bolt, Chain, Searing Blaze, Skewer, Chandra -3, Incinerator), Fatal Push / Drown (Mill), Scourge of Valkas' enter ping, Terastodon's destroy (only with Evening: not a creature target otherwise), Calming Verse under Enchanted Evening, Apex Altisaur's fight, combat damage (our blocker on their turn, our blocked attacker on ours). **Useless against** exile (Wave, O-Ring, Swords), -X/-X (Toxic Deluge, Dismember, Darkblast), bounce (Sink, Cryptic, Sublime), sacrifice (Liliana's edict, annihilator). The opponent must see the choice (public) in its removal order and its forecasts. Also sacrifice fodder (edict, annihilator). | **missing** (vanilla 2/1) | cards.json template `vanilla_creature`; no param, no Permanent field. Design D1 |
| Basri, Tomorrow's Champion (1) | A 2/1 Knight; `{W},{T}`, exert: a 1/1 **lifelink** Cat (lifelink matters vs MBurn / Dragonstorm races); cycling `{2}{W}`: Cats gain hexproof and indestructible until end of turn (a response to a sweeper / burn on the Cats). Legendary. | **partial**: exert + token modelled; Cat lifelink NOT modelled (no `tap_token_keywords`); cycling grant NOT modelled; activation is a greedy spare-mana pass (`ActivateTapTokensShared`, beyond-horizon policy; in-window? see D5) | cards.json note; D5 |
| Venerable Knight (3) | "When this creature dies, put a +1/+1 counter on target Knight you control." Fires in every duel combat trade and to burn. | **missing** | vanilla; design D4 |
| Worthy Knight (4) | Knight cast trigger: a 1/1 Human. Tokens are chump blockers and edict fodder; a countered Knight spell still triggers (cast trigger) -- check vs Delver. | modelled (cast trigger). Check: the trigger on a countered cast (Delver / Mill Counterspell, Merfolk Hexcatcher tax) | `cast_trigger_*` params |
| Accorder Paladin (4) | Battle cry; a 3/1 that dies to every burn spell and trades down. | modelled (`battle_cry_power`, shared declare-attackers helper `SpellEffects.h` ~37604, both worlds) | USER-flagged goldfish inflation (analysis doc) |
| Knight Exemplar (4) | First strike; other Knights +1/+1 and **indestructible**: burn, destroy (Fatal Push, Drown), deathtouch (Hornet Queen) and combat damage kill only the Exemplar itself; exile, -X/-X, bounce, sacrifice ignore it. The opponent's removal must go through the Exemplar first. | modelled (2026-12-19 note: `lord_grants_indestructible`, live twin on projections, `ctrlblock::IsIndestructible`) | `PermanentIndestructible` (SpellEffects.h ~9121) |
| Benalish Marshal (4) | Anthem (WWW). A sweeper target. | modelled | lord_effect |
| Silverblade Paladin (3) | Soulbond double strike: WHICH partner (a first striker, an indestructible Knight under Exemplar, the biggest body, or decline and wait) matters against removal and blockers; the pair breaks when either leaves and the Paladin re-pairs with the next entrant. | **partial**: both triggers modelled; the partner is `DecisionProvider::SoulbondPartner` (highest power) -- one pick among several, only "pair vs decline" is searched (`AppendSoulbondDeclineVariants`); a Vial put keeps the pick. Projection bakes DS at snapshot (`DuelChannel.cpp` 770). | design D3 |
| Adeline (3) | Power = creature count; attack trigger: a 1/1 token tapped and attacking (the opponent can block it). Legendary. | modelled (shared attack-token helper, SpellEffects.h ~45862; `power_equals_creature_count` via `DynamicBasePower`) | a projection's power is BAKED at the turn boundary (check item) |
| Hero of Bladehold (2) | Battle cry + two attacking Soldiers each swing; the top removal target. | modelled (same helpers) | |
| Kinsbaile Cavalier (1) | Knights have double strike (static); with Exemplar: first + double strike = double strike. | modelled (`CreatureHasDoubleStrike`) | |
| Aether Vial (1) | Instant-speed puts on both turns: dodges counters (Delver, Mill, Cyclone's Remand, Merfolk's Hexcatcher), ambush blockers, a flash Bodyguard in response to removal (once D1 lands: Bodyguard's ETB choice then picks the threatened creature). | modelled: the shared card-driven put menus (`opresp::PutOptions`, `ActivePuts`), the Vial-window prune (MTG_DUEL_VIAL_WINDOWS, default OFF). Charge counters do not cross to a projection (Merfolk note). | OpponentResponses.cpp PutOptions |
| Sol Ring (1) | Artifact mana: a Force of Vigor / Terastodon / Spell Pierce target. | modelled | |
| Swords to Plowshares (1) | Instant exile of the opponent's best creature (Craterhoof, Ghalta, Emrakul NO -- protection from coloured spells, a Merfolk lord, Delver, Pack Rat, an animated Mutavault, a dragon, Chandra's Incinerator, Hedron Crab), on either turn. Its controller gains life = power. | **wrong** on our own turn (goldfish Remedy gate: never cast; target = `FindLifegainRemovalTarget`, -1 without Remedy); off-turn **coded here, default OFF** (C3) | TurnSolver.cpp 49137 / 19525 / 90477; design D2 |
| Unexpectedly Absent (1) | Instant tuck of any nonland permanent: THE answer to Parallax Wave, Opalescence, Enchanted Evening, The Rack, Ensnaring Bridge, Shrieking Affliction, Liliana of the Veil, Sapphire Medallion, Lotus Bloom (on the battlefield), a lord. X: 0 = top (they redraw it), deeper = longer. | own turn: **coded here** (C2, the provider widening, real duels only); off-turn X = 0 **coded here, default OFF** (C3); off-turn X > 0 owed (W3-X shape) | WhiteKnightsDuel.cpp; OffTurnResponses.inc |
| Plains (19), Remote Farm (4) | Remote Farm is NONBASIC: Price of Progress (MBurn) hits it for 2 each; Spreading Seas / Tide Shaper turn a land into an Island (Merfolk's islandwalk lords then walk through us); depletion counters. | modelled (Price of Progress counts nonbasics; islandize crosses the wire) | |

**What the OPPONENT must model about White Knights** (their forecasts and removal order):
- Our threat order (C1 declares it): Knight Exemplar first while it protects another Knight, then Kinsbaile, Hero,
  Marshal, a paired Silverblade, a wide Adeline.
- Indestructible Knights: a burn / destroy aimed at a Knight under Exemplar does nothing. Verified: the burn menu's
  "kill now" prune reads `opresp::Lethal`, which returns false for `PermanentIndestructible` (OpponentResponses.cpp 564),
  and Push / Drown go through `ResolveCreatureRemovalAt`'s indestructible branch.
- Bodyguard's protected creature (once D1 lands): the window search covers it automatically (their cast opens our
  AfterCast window); their removal ORDER should also know it (a ThreatTier tweak, D1 step 7).
- Vial counters (public) and the creature cards it can put: hidden (our hand), so only the forecast's sampled hand.
- Hidden hand: 1 Swords + 1 UA in 60 cards. The opponent's sampled hand (the K-world forecast) should occasionally hold
  them; with D2 unfixed the sampled Swords is never cast by our engine in their forecast either.

## 2. Pairing table (White Knights vs each of the 9)

| Opponent | Interactions that matter | Engine handles it? |
|---|---|---|
| **Enchanted Evening** | Their Wave exiles our attackers/blockers (Bodyguard and Exemplar useless vs exile); O-Ring; Force of Vigor on Vial / Sol Ring (and on anything under Evening); **Calming Verse under Enchanted Evening destroys our whole board, lands included** -- Exemplar's indestructible keeps our other Knights, a Bodyguard keeps one more; Opalescence bodies block; EE attacks with an animated Wave every turn (USER 12-24) -- our first strikers block it. Our UA on Wave / Opalescence / Evening; Swords on an animated enchantment (it is a creature). | Wave / O-Ring / Verse / Opalescence: yes (mature EE side). UA: now offered (C2); off-turn UA in response to a Wave activation or at end step: C3 (OFF). Swords: own turn NO (D2). Bodyguard vs Verse: NO (D1). |
| **Stompy Surprise** | Elf mana dorks (our Swords/first strikers), Craterhoof (a lethal swing through our blockers: first strike + indestructible blockers matter), Ghalta, Worldspine, Apex Altisaur's fight chain (indestructible Knights survive; its damage to itself), Terastodon on Vial / Sol Ring / lands, Hornet Queen deathtouch flyers (indestructible beats deathtouch; we have no flyers), Natural Order. | Combat keywords yes; Altisaur chain order reads AltisaurBurnReach (our deck has no burn: 0). Swords own-turn NO (D2). Stompy's ST3 contest reads `OpponentProfile::has_interaction`: TRUE for White Knights (Swords and UA are the Removal template, `IsInteraction`, DuelProviders.cpp 188), although until D2 our own-turn Swords is never cast -- a profile / play mismatch that makes Stompy more cautious than our real play warrants. |
| **Merfolk** | Islandwalk lords (Lord of Atlantis, Master of the Pearl Trident) are unblockable once Spreading Seas / kicked Tide Shaper islandizes one of our lands; Hexcatcher tax counter on our spells (Vial puts dodge it); Sink into Stupor bounce; Phantasmal Image copying Adeline / Hero (their copy; dies to targeting: our Swords / UA kill it by targeting); their Vial ambush blockers. Our first strikers and indestructible Knights win the ground combat; Swords their lord. | Yes for islandize / Hexcatcher / Image (mature). MER3 answer-first class now declared for our side (C1). Swords own-turn NO (D2). |
| **Unpredictable Cyclone** | Emrakul / Ulamog: annihilator (we sacrifice: Bodyguard and tokens are fodder), protection from coloured spells (Swords / UA cannot target Emrakul), 15/15 flying blocker; Toxic Deluge (-X/-X: indestructible and Bodyguard do nothing); Remand on our 3-4 drops (Vial dodges); cantrips. We race: T4-T5 kill. | Annihilator choice: the defender chooses (modelled). Emrakul protection: yes (`ProtectionFromColoredSpells` tag on projections, `AbilityCanTarget` in C3). Deluge X fold: yes. |
| **Midrange Burn** | Burn at our creatures vs face; Exemplar makes the other Knights burn-proof (burn must hit Exemplar first); Bodyguard saves the chosen creature from a Bolt; Searing Blaze; Chandra (walker: we attack it; -3 kills a creature); Chandra's Incinerator; Grim Lavamancer; **Price of Progress vs our 4 Remote Farms**; Swiftspear vs our first strikers; Basri's lifelink Cat in the race. | Burn targeting / walker attacks: yes (mature). Bodyguard: NO (D1). Cat lifelink: NO (D5). Price of Progress: yes. Basics-first fetch order is MBurn-side, n/a to us (we do not fetch). |
| **Delver Counterspell** | Counterspell / Memory Lapse / Dismiss / Spell Pierce (Swords, UA, Vial, Sol Ring) / Cryptic Command (tap all our creatures on our turn = a fog; bounce) / Sublime Epiphany / Gearhulk flash / Baral; Delver 3/2 flyer (Swords target). Vial puts are uncounterable. Worthy Knight's cast trigger resolves even if the Knight is countered. | Counters at levels 1-2 + W3 exchange: yes (Delver side, built). Cryptic tap-mode on our turn: check (P-DE2). Swords own-turn NO (D2). |
| **8 Rack** | **Ensnaring Bridge** (our creatures with power > cards in their controller's hand cannot attack: WK empties its hand fast, so Bridge stops almost everything; UA is the only out); The Rack and Shrieking Affliction punish our empty hand (dumping the hand now costs life later: a hold-vs-deploy question for the search); Liliana of the Veil's edict (Bodyguard / tokens as fodder) and +1 discard; Thoughtseize / Inquisition / Duress take Swords / UA / Vial / Sol Ring; Dismember -5/-5 (indestructible no help); Darkblast; Pack Rat tokens; Mutavault (Swords at instant speed on an animated Mutavault). | Bridge: implemented (`static_attack_max_power_hand_size`); whether our search values holding a card to keep a creature under Bridge is the open S3 Bridge-estimate design (8 Rack ledger). UA vs Bridge: C2 / C3. Edict victim: defender's choice (check P-8R2). Hidden-hand discard over our hand: built (H1-H6, default ON). |
| **Dragonstorm** | A race: their rituals into Dragonstorm (storm copies uncounterable) on T4-T5, or hard-cast dragons. Scourge of Valkas' enter ping kills one of our creatures per Dragon (Bodyguard answer); flyers we cannot block (no reach/flying): Swords a dragon; Karrthus steals dragons (none of ours). Lotus Bloom (suspend) is a UA target only on the battlefield. We win by T4-T5 or lose to the storm turn. | Dragonstorm side is the other agent's; our part is Swords (D2) and Bodyguard (D1). |
| **Mill** | Fatal Push (destroy MV <= 2, revolt 4; indestructible Knights survive, Bodyguard saves one), Drown in the Loch (counter or destroy), Counterspell, Tasha's Hideous Laughter, Archive Trap, Hedron / Ruin Crab (Swords targets), Surgical. Our clock vs their mill: we are much faster; their removal slows us. | Push / Drown destroy read `PermanentIndestructible` (yes, ResolveCreatureRemovalAt). Fatal Push OFF-TURN for Mill: still "not offered" (cross-deck item X2). Revolt source in a window is the active player's flag (X2). |

## 3. The duel provider (`src/ai/duel/WhiteKnightsDuel.{h,cpp}`)

Restrict / ORDER only. "Do nothing more" is never touched (no hook here can remove the idle pass). No greedy pick: every
hook either orders a list the search branches over, declares public facts for the opponent's order, or widens a
goldfish prune.

| Hook | What | Soundness / default |
|---|---|---|
| `ThreatTier` (WK1) | Our own threat tiers, read by the opponent's removal order (DuelBase ThreatKey / OrderByThreat, under `MTG_DUEL_THREAT_ORDER`, default ON since USER Q4). T1: Knight Exemplar with another Knight (+45), Kinsbaile with 2+ other Knights (+40), Hero (+38), Marshal (+30 +1 per other creature, max +9), a paired (double-striking) Silverblade (+25), Adeline at 4+ power (+20 + power, max +15). T2: every other body by combat power (double strike x2), +5 battle cry, +3 Worthy Knight, +10 for Exemplar / Kinsbaile / Adeline outside T1; Vial, Sol Ring. T3: lands (Remote Farm above Plains). | An ORDER (Stompy ST1 / Merfolk E1 precedent). `MTG_DUEL_WK_THREAT` **default ON**. |
| `ThreatAnswerFirst` (WK1) | Exemplar (with another Knight), Kinsbaile (with 2+), Hero, Marshal: read only by a remover running the MER3 rule (`MTG_DUEL_MER3`, default OFF, a lossy lever of the REMOVER). | Declaration only. |
| `EarlyLandThresholds` (WK2) | {always 3, ideal 4}: WWW Marshal and the 4-drops need sources 3-4. The thresholds become MANA when s12fix-manaland lands (USER 2027-01-02); Sol Ring and Remote Farm then count 2. | Read only under `MTG_DUEL_EARLY_LAND` (default OFF; a USER question for every deck). |
| `OffersTuckRemovalCast` + `TuckRemovalX` (WK3) | UA's opposing-target cast in a REAL duel (projection-numbered opposing permanents), X over {0, 1, the owner's library size} capped at what is payable. The self-target form and goldfish (incl. the mulligan rollouts against the goldfish pool) keep the prune. | A WIDENING (completeness), the Critter Lifegain R2-37 shape; `MTG_DUEL_WK_UA` **default ON**, per the USER's ruling on the same card in the same situation (Q3 2026-12-06, "Yes, enable it."). |

**Proposed next hooks (not coded; each needs its engine half first):**
- `DuelResponseWindows` / menus are card-driven in `opresp` (DuelBase), so Bodyguard's and Swords' windows belong in
  OpponentResponses / OffTurnResponses (shared by any deck with those cards), not in this class.
- A Bodyguard ETB-choice ORDER hook (D1 step 3: `EtbChoiceCandidates` order -- the creature the opponent's declared
  removal most wants first, i.e. our own ThreatTier order read on our side), an order only.
- A Silverblade partner ORDER (D3): Kinsbaile / Exemplar-protected Knights and first strikers before raw power when the
  opponent has burn; an order only, once the partner is a searched axis.
- The up-front heuristics the USER asked for (stage-2 "heuristics proposed up front", USER 2026-12-22), none coded,
  each default OFF until an A/B and the USER's call:
  - **H-WK1 Bodyguard hold**: on the opponent's turn, the sacrifice is offered only when the chosen creature would
    otherwise leave the battlefield (the RegenAnswerOptions dry-run prune) -- that one is a SOUND dominance (a needless
    sacrifice only loses a 2/1), so it would default ON with an identity test.
  - **H-WK2 Bridge discipline vs 8 Rack**: keep one card in hand per creature we want to attack with under Ensnaring
    Bridge (an ORDER of the hold line first, never a prune) -- depends on the 8 Rack S3 Bridge estimate.
  - **H-WK3 UA target order**: Bridge / Rack / Wave / Opalescence / Evening / Liliana before a creature; an ORDER of the
    tuck variants (the E1 machinery through the opponent's declared tiers already gives most of it).

## 4. What is coded (branch `wip/idea-s2-wknights`)

Commit hash: see `git log wip/idea-s2-wknights` (the commit that adds this document).

| Item | Files | Flag / default | Test |
|---|---|---|---|
| C1 WK1 threat tiers + answer-first class | `src/ai/duel/WhiteKnightsDuel.{h,cpp}` | `MTG_DUEL_WK_THREAT` ON (an order) | `test_duel_wknights.cpp` "WK1" |
| C1b WK2 early-land thresholds {3,4} | same | inert unless `MTG_DUEL_EARLY_LAND` (OFF) | -- |
| C2 WK3 Unexpectedly Absent in a real duel (own turn) | same | `MTG_DUEL_WK_UA` ON (USER Q3 on the same card) | "WK3" |
| C3 off-turn Swords to Plowshares + Unexpectedly Absent (X = 0), responder menus | `src/ai/duel/OffTurnResponses.inc` (SpellOptions + OffTurnWindows), `OpponentResponses.h` (test seam) | `MTG_DUEL_OFFTURN_EXILE_REMOVAL` **OFF** (a widening that opens windows every opposing turn: the parent's A/B, then the USER) | "WK-C3" x2 |

Details of C3. Swords: X's creatures a white spell may target (`SpellCanTargetPermanent` + `AbilityCanTarget` with the
spell's colours: shroud, hexproof, protection -- Emrakul's "protection from colored spells" excludes it), folded per
identity class, through THE REMOVAL WINDOW RULE (`AdmitTarget`; every legal target while that lever is off); resolve =
the shared `ResolveCreatureRemovalAt` (exile + its controller's life) after a CR 608.2b re-check. UA: X's nonland
permanents, same legality; resolve = `TuckPermanentIntoLibrary(g, bi, 0)` (a token ceases; a card goes on top; a tucked
Wave / O-Ring returns its exiles) after the Image-sacrifice and unearth checks, then `SweepOrphanedAuras` (the caller's
CR 704.5m sweep, per the helper's note). Both are spells (`spell_def` set by `PushSpell`): X's counters answer them. Both
resolve in X's own state against X's own permanents, so no channel message is needed. Not covered: UA's X > 0 in a window
(PushSpell prices a fixed cost; the W3-X XSpellWindow shape: GAP `ua_x_in_window`), Swords on our OWN turn at a blocker
after blocks (the 7c active route lists only Maze / pingers / Visara), Swords on our own creature (human only).

Syntax: `g++ -fsyntax-only` clean on `WhiteKnightsDuel.cpp`, `OpponentResponses.cpp` (includes the .inc) and
`test/unit/test_duel_wknights.cpp` (lane, 1 slot; script `build/scratch/idea-s2-wknights/syntax.py`, the int13ke
pattern). Anonymous-namespace scan: `wkduel::*` are in a named namespace (the test reads them);
`opresp::offturn::t_force_offturn_exile` is a namespace-scope definition in the .inc (included once) declared `extern` in
`OpponentResponses.h`; the WK tier helpers are file-local on purpose.

## 5. What remains, in order

**D1 Dauntless Bodyguard (the W1 package; engine owner; the largest item).**
1. cards.json: keep the template, add `etb_choose_other_creature_protect: true` (parsed in CardDatabase.h/.cpp; the
   `DuelCrossSideFromJson` classification: kInert -- the choice is ours; the sacrifice is our activation).
2. `Permanent::guard_chosen` (the chosen creature's card number; 0 = none). Put it in a pad slot (Dominance.h
   `static_assert(sizeof(Permanent) == 344)`; `-fsyntax-only` checks the assert). Fold it NONZERO-gated into every sim /
   dominance / dedup key the `chosen_player` field is folded into (Dominance.h ~1922, DecisionProviders.cpp ~50694,
   TurnSolver.cpp ~791 / ~48135 / ~83877 / ~125546 / ~128159). Reset on zone change (a new object).
3. The ETB choice as a SEARCHED axis (the no-greedy rule): `CastCarriesEtbChoice` (TurnSolver.cpp ~43907) gains the
   param; `EtbChoicePinsFor` returns every other creature of ours on the battlefield (identity-folded) plus the hand
   creatures the same plan may cast first (the `SoulbondPartnerPinCandidates` shape), the pin riding the cast's
   `chosen_x`; the enter cascade (EffectHandler and the rollout's apply_one, lockstep, like `SoulbondPinForCast`) writes
   `guard_chosen` from the pin, else the provider default (beyond the horizon only: our highest ThreatTier creature).
   Vial puts and other non-cast entries: the default (as Silverblade's put today) -- a disclosed partial, or widen the
   put menus with the pin.
4. The DUEL WIRE: `guard_chosen` crosses as a card number translated like `aura_attached_to` (DuelChannel.cpp Snapshot
   ~845 `cross`), and in `DuelWire.cpp`'s X-list (public information: the opponent sees the choice).
5. The RESPONDER options (OpponentResponses.cpp, beside `RegenOptions`): at `AfterCast` when the opponent's spell
   threatens the chosen creature (`SpellThreatens`, or a sweeper that deals damage / destroys -- `SpellDamagesOurCreatures`
   plus destroy-all), and at `AfterBlockers` when our blocker is the chosen creature and would die (the
   `KillsByDamage` / lethal-damage test `RegenOptions` already has). Cost: sacrifice the Bodyguard (`SacrificeOwn` in
   `pay`, `SacProjection` in `pay_active`); resolve: `temp_indestructible = true` on the chosen creature's projection;
   its own-state half in `resolve_own` (the flag lands in our state too; cleanup clears it). Windows: `Windows()` adds
   `AfterCast | AfterBlockers` while a Bodyguard with a live `guard_chosen` is ours. Fold: never while the chosen
   creature is already indestructible (printed, Exemplar, or a previous grant) -- sound.
6. The ACTIVE-SIDE answer (beside `RegenAnswerOptions`): the opponent's action on OUR turn (MBurn's instant burn,
   Lavamancer, Mill's Push) -- the same dry-run dominance: offered only when the action kills the chosen creature without
   the grant and not with it. And our own after-blockers priority (`ActiveAfterBlockersPut` -> `OffTurnActiveOptions`):
   our blocked attacker that is the chosen creature and would die.
7. The opponent's ORDER: a Bodyguard-protected creature ranks a step lower against destroy / damage removal while an
   untapped-irrelevant Bodyguard (it needs no mana) is ours (our ThreatTier, a `guard_chosen` read) -- the window
   search prices the response anyway; this is only the order.
8. Unit tests: the ETB axis lists every candidate + decline-free (the choice is mandatory "choose another creature" --
   if there is none, no choice); the responder option exists only for a threatening spell; the active answer's dry-run
   prune; a Bolt at the chosen creature with the grant leaves it alive, at another creature offers nothing.
   H-WK1 (section 3) IS the step-5/6 dry-run prune.

**D2 Swords to Plowshares on our own turn in a duel (engine; affects every duel deck with Swords).** In a real duel
(the opposing permanents are projections), drop the Remedy requirement in (a) the enumeration gate (TurnSolver.cpp
~49137), (b) the plan validity `SubsetHasUnbackedLifegainRemoval` (~19525); emit one CastFromHand per identity class of
legal opposing creature targets with `enchant_target` = its card number (the Mill-removal shape: `MillRemovalTargetIndex`
+ the #MR signature key), and resolve that target in the rollout (~90477) and the executor (EffectHandler
`ResolveRemoval` / AIEngine ~15411) through `ResolveCreatureRemovalAt`. Keep the goldfish gate untouched outside real
duels. A provider hook (`OffersLifegainRemovalCast(state)`, DuelBase answering "real duel") keeps the engine free of a
duel test. Flag `MTG_DUEL_SWORDS_CAST` default OFF until the A/B. This is the single most valuable engine item for the
deck after D1 (Swords answers Craterhoof, Ghalta, a Merfolk lord, Delver, Pack Rat, a dragon).

**D3 Silverblade Paladin's partner as a searched axis (engine).** Route `soulbond_grants_double_strike` casts onto the
ETB choice axis in a duel (`CastCarriesEtbChoice`, `EtbChoicePinsFor` -> `SoulbondPartnerPinCandidates`,
`SoulbondPinForCast` accepting it), and skip those casts in `AppendSoulbondDeclineVariants` (the axis includes the
decline, exactly as Galvanic Alchemist's). Trigger B (a creature entering while the Paladin is unpaired) keeps the twin.
Today's single pick is a provider narrowing (highest power) that a duel makes lossy: pairing with the Exemplar-protected
Knight vs the 3/1 Accorder that dies to every Bolt, or with a first striker for blocks. It is also a no-greedy-rule
question (a host taking the provider's top candidate of several without branching) -- a USER question (Q3).

**D4 Venerable Knight's dies trigger (engine).** Param `dies_plus_counter_on_own_subtype: "Knight"`, resolved in
`OnCreatureDies` beside Sin's `ResolveDiesCountersToOwnCreature` (SpellEffects.h ~22399 / ~22731), target = any Knight
we control. THE TARGET MUST BE SEARCHED (the no-greedy rule; Sin's front-of-order pick is PROVISIONAL only because Sin
cannot die in its deck -- Venerable dies every game). With one legal target there is no choice (exact); with two or more,
the Ilharg `dies_tuck` shape (the action that kills it carries the target rank). Until then it is better left missing
than modelled with an in-window pick. `scripts/audit_viewer_decisions.py` needs the param classified ("target").

**D5 Basri (engine, small).** `tap_token_keywords: ["Lifelink"]` for the Cat (the note names the missing param); the
cycling trigger's Cat hexproof + indestructible (`cycle_trigger_grant_subtype`). Also check whether
`ActivateTapTokensShared` (a greedy spare-mana pass) runs inside the search window in a duel; if it does, that is a
no-greedy-rule defect shared with every tap-token deck (cross-deck X4).

**D6 check items with no code expected** (the reviewer's first games will tell): Adeline's projected power is baked at
the turn boundary (a token dying mid-turn leaves the opponent's model of her power stale until the next snapshot);
Silverblade's partner keeps a baked double strike on its projection after the pair breaks mid-turn; the opponent's
`LifeDanger` / `DuelDefenderModel` damage estimates read `CombatPowerOf` only -- battle cry, Hero's tokens, Adeline's
token and double strike are not in a next-turn damage estimate (an under-estimate of our clock).

## 6. Cross-deck items (need a cross-deck owner)

| # | Item | Who else |
|---|---|---|
| X1 | D2: the goldfish Remedy gate on Swords in a duel | any duel deck with Swords (Angels, Soldiers lists, Critter?) |
| X2 | Fatal Push off-turn (Mill): still "not offered" in `OffTurnResponses.inc`; `MillRemovalTargetLegal`'s revolt reads the ACTIVE side's `permanent_left_under_control_this_turn`, wrong for a responder's Push (it needs the responder's own flag from its own state) | Mill agent |
| X3 | UA's X > 0 in a window (W3-X XSpellWindow shape) and Swords/UA at our own after-blockers priority (7c) | W3-X / W3-OFF owners |
| X4 | `ActivateTapTokensShared` greedy spare-mana pass: in-window or not? | every tap-token deck |
| X5 | Protection from a colour (proposal X1): White Knights has none; nothing to audit here | DLD / Goblins |
| X6 | A dies-trigger TARGET as a searched axis (D4) is the same engine shape Sin owes | Sea Creatures |
| X7 | The ETB choice axis for "choose another creature you control" (D1 step 3) is generic; any later "as enters, choose a creature" card reuses it | -- |

## 7. Review prep: per-pairing checklist (first games) and fixtures

Generic (every pairing): no `unsupported:` line; Swords / UA cast at all (with C2 ON and, when enabled, C3 / D2);
Bodyguard never "sacrificed for nothing"; the opponent's removal order follows our tiers (`[threat]` census);
Silverblade's partner; hand-dump vs hold under The Rack / Bridge.

| Pairing | Check in the first games |
|---|---|
| vs EE | P-EE1 UA on Wave (with fade counters) vs Opalescence vs Evening: which does the search pick, and does the tucked Wave return its exiles (TuckPermanentIntoLibrary's LTB path)? P-EE2 Calming Verse under Evening: do our Knights under Exemplar survive, and do our lands die? P-EE3 our first strikers blocking the animated Wave every turn. P-EE4 Force of Vigor on Vial / Sol Ring. |
| vs Stompy | P-ST1 Altisaur fighting an indestructible Knight: the chain keeps hurting the Altisaur. P-ST2 Craterhoof swing into first-strike / indestructible blockers: the block search. P-ST3 Stompy's `TutorKillContested` reads our `has_interaction` (true: Swords / UA): it contests Stompy's certain lethal reads, which is right once D2 lands. P-ST4 Hornet Queen deathtouch vs indestructible. |
| vs Merfolk | P-ME1 Spreading Seas / Tide Shaper on our Plains or Remote Farm, then islandwalk lords unblockable. P-ME2 Image copying Adeline / Hero dies to our targeting. P-ME3 Hexcatcher tax on our 3-drops vs a Vial put. P-ME4 Merfolk's removal order (Sink) follows our tiers. |
| vs Cyclone | P-CY1 annihilator sacrifice choice: Bodyguard / tokens first. P-CY2 Swords / UA never target Emrakul (protection). P-CY3 Toxic Deluge X choice vs our indestructible board (indestructible does not save from -X/-X). P-CY4 the race: do we hold back blockers vs a 15/15 flyer (we cannot block it). |
| vs MBurn | P-MB1 burn at Exemplar first (the only Knight it can kill). P-MB2 Bolt at an indestructible Knight is not offered as a kill (verified in code: `Lethal` reads indestructible); check the face/creature split when only Exemplar is killable. P-MB3 Price of Progress vs Remote Farms -- land choice (do we play Plains over Remote Farm vs MBurn? a land-order question for the USER, Q4). P-MB4 Chandra: do we attack the walker. P-MB5 (after D1) Bodyguard in response to a Bolt. |
| vs Delver | P-DE1 Vial puts to dodge counters; Worthy Knight's trigger on a countered Knight. P-DE2 Cryptic Command tap-all on our turn (a fog) in our forecast. P-DE3 Spell Pierce on Swords / UA / Vial. P-DE4 Swords on Delver (own turn needs D2; off-turn C3). |
| vs 8 Rack | P-8R1 Ensnaring Bridge: does the search keep cards in hand to attack, or dump and stall? UA on Bridge. P-8R2 Liliana edict: do we sacrifice a token / Bodyguard. P-8R3 The Rack / Shrieking Affliction damage vs hand size. P-8R4 Dismember on Exemplar. P-8R5 Swords on an animated Mutavault (off-turn, C3). |
| vs Dragonstorm | P-DS1 the race clock: do we deploy everything (yes: no counter-play to fear except Scourge pings). P-DS2 Scourge's enter ping targets (our Exemplar / Hero). P-DS3 Swords on a dragon. P-DS4 UA on a suspended Lotus Bloom? (only on the battlefield: no). |
| vs Mill | P-MI1 Fatal Push vs an Exemplar-protected Knight (no effect; should not be cast). P-MI2 Drown in the Loch counter vs destroy mode vs our Vial. P-MI3 Tasha's Hideous Laughter / Archive Trap irrelevance vs our clock. P-MI4 revolt Push reaching our 3-drops. |

**Fixture scenarios worth unit tests** (2-3 per pairing; the first of each group is the highest value):
- EE: (1) UA at EE's end step on a Parallax Wave holding two fade counters after it exiled our Hero -> Hero returns;
  (2) Calming Verse under Evening with Exemplar + 2 Knights + lands: the Knights survive, lands and Exemplar die;
  (3) Swords on an Opalescence-animated Wave.
- Stompy: (1) Apex Altisaur's ETB fight into an indestructible Knight (the chain ends with the Altisaur dead or
  stopped); (2) Craterhoof lethal check with two first-strike indestructible blockers; (3) Swords on Craterhoof after its
  trigger (D2).
- Merfolk: (1) Spreading Seas on our only Remote Farm -> Lord of Atlantis unblockable; (2) Swords at an Image copy of
  Hero: the Image is sacrificed on targeting (the becomes-the-target path in C3's resolve); (3) a Vial put dodging
  Hexcatcher.
- Cyclone: (1) annihilator 2 with Bodyguard + token + Hero: sacrifice choice; (2) C3 Swords never offered at Emrakul.
- MBurn: (1) Bolt menu against {Exemplar, Accorder under Exemplar}: only Exemplar is a kill target; (2) D1: Bolt at the
  chosen creature, the Bodyguard response keeps it; (3) Price of Progress with 2 Remote Farms.
- Delver: (1) Cryptic tap-mode on our attack step; (2) Worthy Knight token from a countered Knight.
- 8 Rack: (1) Bridge with 1 card in hand: only power <= 1 creatures attack; UA on Bridge then attack; (2) Liliana -2 with
  a token and Hero: we sacrifice the token.
- Dragonstorm: (1) Scourge of Valkas enter ping ordered by our tiers; (2) C3 Swords on a Dragonlord Kolaghan at end step.
- Mill: (1) Fatal Push at a Knight under Exemplar does nothing (ResolveCreatureRemovalAt's indestructible branch);
  (2) revolt Push in Mill's own turn on Benalish Marshal.

## 8. Questions for the USER (with the default taken)

1. **Off-turn Swords / Unexpectedly Absent (C3, `MTG_DUEL_OFFTURN_EXILE_REMOVAL`).** They were "not offered" on the
   other side's turn. It is a widening (the search still decides; pass wins ties), but it opens the after-attackers,
   after-blockers, end-step, draw-step, beginning-of-combat and after-cast windows every opposing turn while we hold
   either card, which costs search time. Default taken: **OFF** until the parent's A/B (the White Knights pairings, both
   seats) shows the cost; I recommend ON (Swords at an attacker after attackers is the card's main use).
2. **Swords on our own turn in a duel (D2).** The goldfish Remedy gate makes Swords uncastable in every duel. Fixing it
   is an engine change that moves play for every duel deck holding Swords. Default: not coded; proposed default ON once
   built (it removes a goldfish assumption, as Critter's UA widening did), measured by an A/B. Do you want it scoped to
   White Knights first, or engine-wide?
3. **Silverblade Paladin's partner (D3).** Today the partner is the provider's single pick (highest power), and the
   search only decides "pair vs decline". In a duel the choice matters (a burn-proof Knight vs a 3/1). Making it a
   searched axis widens the cast by up to (creatures + 1) variants. Default: keep the pick until D3 is built; recommend
   building it (the no-greedy rule reads the single pick as a greedy pick once it is lossy).
4. **Remote Farm vs Plains against Midrange Burn** (Price of Progress deals 2 per nonbasic land). A land-order rule like
   the "basics first vs Burn" fetch ruling (USER 12-28, an ORDER, not a prune)? Default: none (the search decides; the
   land-order hook stays the deck's goldfish order).
5. **Venerable Knight's dies trigger (D4)**: model it now with a provisional front-of-order target (Sin's precedent) or
   wait for the searched target? Default: wait (no new in-window pick).

## 9. Corrections to the next-set proposal

- W4 "Basri as a walker": the list plays **Basri, Tomorrow's Champion** (`{W}` legendary Human Knight 2/1, exert for a
  lifelink Cat, cycling). There is no planeswalker in White Knights. The walker machinery is exercised only by the
  OPPONENTS' walkers (Chandra in MBurn, Liliana in 8 Rack): we attack them.
- "Protection from colour": no card in the current list (nor v1 / v2) has protection. Proposal X1 does not apply here.
- W2 "double strike in the block search" is modelled (the shared `CreatureHasDoubleStrike` oracle, memoised in
  Blocking.cpp, baked onto projections); the open part is the partner CHOICE (D3).
- W3 "Adeline and Hero tokens inside the lookahead and forecast" is modelled (the shared declare-attackers helpers in
  SpellEffects.h run in both worlds); the open part is the opponent's damage ESTIMATES (D6).
