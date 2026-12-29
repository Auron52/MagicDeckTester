# s8fix-floor: set8 review fixes, group `floor` (Elderscale's life floor; the deploy counterfactual)

Branch `wip/s8fix-floor`, off `origin/wip/s8fix-leaf` 1ddbd97c9 (which is off `origin/wip/ctl-int12` f8d8f09d1; it carries
the leaf group's `MTG_DUEL_LA_OPP_HOLDBACK` and `MTG_DUEL_PROGRESS_TIE`). Inference only: nothing here was built or
unit-run. Every changed TU passes `g++ -fsyntax-only` with ctl-int11's flags (`logs/duel/s8fix-floor-syntax.sh`:
Combat.cpp, CardDatabase.cpp, DuelChannel.cpp, Blocking.cpp, test_s8fix_floor.cpp; the changed headers -- LifeFloor.h,
SpellEffects.h, DamageEvents.h, DamageReflection.h -- are reached through them). One replay was run (item 2), on the set8
binary `mtg.kab` (pre-fix); output in `build/scratch/s8fix-floor/r1/`.

New unit tests: `test/unit/test_s8fix_floor.cpp` (registered in CMakeLists.txt after test_s8fix_leaf.cpp).

---

## Item 1: Elderscale Wurm's damage floor in every projection (S8__MBurn__Stompy__02 seq 57; s8fix-pin item 3)

### The card (frozen set8 cards.json)

"Trample. When this creature enters, if your life total is less than 7, your life total becomes 7. As long as you have 7
or more life, damage that would reduce your life total to less than 7 reduces it to 7 instead." One param,
`etb_life_floor: 7`, names the floor of both halves. The ETB half was modelled (SpellEffects.h ~19920). The ongoing half
is a replacement on how DAMAGE changes a life total (CR 614.1a): it does not touch a "loses N life" effect or a payment,
and the damage is still dealt in full (lifelink, "deals combat damage to a player" triggers see the whole amount).

### Mechanism (the gap)

The floor was applied in exactly one place: `DuelChannel.cpp` ReplayLife, where the opponent's damage events reach a duel
side's REAL state. Every projection of damage to a player ignored it:

- **the development forecast's burn** in our lookahead (`LookaheadOpponentCombatImpl`, `s.players[0].life -= burn`);
- **the lookahead's combat**: the mirror state's `ResolveCombatDamage` (Combat.cpp `LoseLife(state, opp_idx, power)`),
  mapped back as our life;
- **the race leaf**: `DefenderLeaf` -> `ChumpAwareTurns` (turns for an attack + burn to take a life total to 0);
- **the clock projection** of the attack hold-back: `Blocking.cpp` ProjectCombat (`life -= through`), which since
  s8fix-leaf item 1 also decides the forecast side's notional attack;
- **the other side's own search**: it sees our Elderscale as the projection "Elderscale Wurm (opp)" (no definition) and
  its combat and burn damage to us went through the same raw subtraction (Combat.cpp; `DealPermanentAbilityDamage` for a
  fixed burn to the face; `dmgev::DealDamageEvent` on a damage-event-armed board; `dmgrx::ApplyDamageToPlayer`).

So a line that put Elderscale onto the battlefield at 6 life against Burn was valued as a vanilla 7/7: every world saw
Rift Bolt take the projected 7 to 4 and a burn topdeck finish it.

### Fix (rules-modelling fix, default ON, lever for the A/B)

- **`src/core/LifeFloor.h` (new), the one helper.**
  - `lifefloor::FloorOf(s, player)`: the largest `etb_life_floor` among the permanents `player` controls, its own and
    projections alike (a projection's printed card is read by name, memoised per thread by interned name).
  - `ApplyFloor(life, amount, floor)`: the rule.
  - `LifeAfterDamage(s, player, life, amount)`: the projection helper. Cheap exit first: when the result stays at or
    above `CardDatabase::MaxDamageLifeFloor()` (new; the largest floor of any loaded card, maintained by
    RebuildInternedIndex like MaxHandSizeAnthemMax) the floor cannot bind, so only near-lethal hits scan the board.
  - `LoseLifeToDamage(s, player, amount)`: LoseLife for damage (floor, then LoseLife's "can't lose life" lock).
- **Sites routed through it:** Combat.cpp (both combat-damage-to-player sites; the trigger life LOSS is untouched),
  SpellEffects.h `DealPermanentAbilityDamage` (the player branch every fixed burn reaches), DamageEvents.h
  `DealDamageEvent` (to_self and to_opp), DamageReflection.h `ApplyDamageToPlayer`, Blocking.cpp ProjectCombat,
  DuelChannel.cpp (the forecast burn; `ChumpAwareTurns` gains a `floor` argument and returns "never" for a defender at or
  above its floor; `DefenderLeaf` reads both sides' floors once per leaf). `DamageLifeFloor` / ReplayLife now call
  the same reader and `ApplyFloor` (same result as before for the real state).
- **One deliberate exclusion: the duel driver's real state, for the other side** (`&s == g_duel_life_real`, player 1).
  There every damage to the other side is recorded at its full amount (MarkPlayerDealtDamage -> NoteDuelLife) beside the
  net life change, and the owner replays each event through its own floor. Flooring the sender's projection too would
  hand the floor back to the owner as the message's raw remainder (10 damage at 12 would end at 7 + 5 = 12). The
  sender keeps the raw subtraction, exactly as before; the owner's replay is the real application. Unit-tested.
- **Lever:** `MTG_DUEL_LIFE_FLOOR_PROJ` (heurarm slot `DUEL_LIFE_FLOOR_PROJ`), DEFAULT ON; `=0` restores the old
  projections (ReplayLife keeps the floor either way). Classification: a rules-modelling fix (CR 614), so ON; the lever is
  only the A/B control arm.
- **Stated approximations:** the forecast's `burn` is its whole non-combat life loss, so a drain counted there is floored
  as if it were damage; the race leaf counts the burn lanes' non-damage parts (Shrieking Affliction) as damage and
  assumes the floor permanent stays, as it assumes every board stays; a forecast made while our Elderscale was already in
  play reports a burn already floored against our life at that time.
- **Not changed (USER-owned):** Stompy's Natural Order target list (the NO-DOCTRINE contenders) still does not offer
  Elderscale. See the open question.

### Which set8 seqs it should change

Elderscale never reached the battlefield in set8 (it was drawn in S8__Stompy__EE__01, S8__EE__Stompy__00 and
S8__EE__Stompy__01 and stayed in hand), and Natural Order does not offer it (S8__MBurn__Stompy__02 seq 57). So no set8
decision is known to flip. Digests can move in those three Stompy games wherever a searched line puts Elderscale onto
the battlefield (Ghalta's put from hand, a hard cast) and a projection then deals damage below 7. Every game without an
Elderscale on any board in its searches is byte-identical by construction (no floor anywhere).

### What the build must confirm

- Unit tests `test_s8fix_floor.cpp`: the rule table and the helper (own and projected Wurm; the lever off); engine combat
  (two 3/3s into 9 -> 7, total damage still 6) and Lightning Bolt to the face (9 -> 7); the real-state exclusion (sender
  raw 2, owner replays to 7 exactly once); the lookahead's forecast burn (12 at 10 -> 7, alive; 5 -> 7; 2 -> 8) and its
  combat (four 4/4s -> 7, alive), both dead / 5 with the lever off; the race leaf (a floor holder at 8 facing 15 power is
  strictly better off, and not on a death clock).
- Byte-identity of smoke/regression with no Elderscale on board (every goldfish deck; the duel suite where Stompy never
  lands one). Any digest move outside the three Stompy games named above is a defect in the cheap exit.

---

## Item 2: the deploy counterfactual (S8__Stompy__EE__01 seq 31-32): NOT a contained defect; design written

**Not implemented.** The design, the set8 evidence and the measured options are in
`docs/design/duel-forecast-deploy-counterfactual.md` section 7. The brief named `docs/design/duel-deploy-counterfactual.md`;
that design already existed under the longer name from set7 (fix group `tera` item 3), so I extended it rather than
start a second doc on the same mechanism.

### Mechanism (replay r1: `MTG_DUEL_FC_TRACE=1 MTG_NCK_TRACE=1 MTG_DUEL_STOP_AFTER_ROUND=3`, digest = set8's)

- **How the forecast chooses EE's plays.** `MakeForecast` (DuelRunner.cpp) plays EE's next three turns with EE's own
  engine, on one determinisation of EE's hidden hand per NC-K sample. It plays them against Stompy's board **as it was
  before Stompy's R3** (two lands, Mystic, Fyndhorn), once per round, before Stompy searches. Stompy's lookahead reads it
  through `LookaheadOpponentCombat` / `DevelopTo`.
- **Is Wave in the sampled hands?** Yes: in 2 of 8 (samples 2 and 7, the expected rate), and four more samples hold a
  tutor that finds one.
- **Does the forecast cast it?** Not on R3. Against two elves both Wave samples cast Enchanted Evening on R3. Sample 2
  casts the Wave on R4, after Stompy's R4 attack; sample 7 keeps it. That is the right play against the board EE was
  shown. In the real game EE saw the Worldspine and cast the Wave at once.
- **Why `dueldef::ApplyDefenderAttackerExile` did not apply.** It reads a Wave PROJECTION on the defender's board at our
  combat (search and rollout, TurnSolver SimulateCombat). No lookahead line had one: EE's board at Stompy's R4 is the
  forecast's k=1 end view, and no sample's k=1 holds a Wave. The rest of the chain is sound: had a forecast developed a
  Wave, DevelopTo copies its fade counters and Stompy's R4 rollout combat would have exiled the Wurm.
  `ApplyDefenderHandForce` reads the dealt hand, but only for a free instant in our attack window on the forecast's own
  turn. A sorcery-speed Wave cast INSTEAD of EE's development is a choice only EE's engine can make.

### Why no contained fix

A "removal in the sampled hand is cast at the creature we just deployed" rule would substitute a hand-written choice
for the opponent's search (the forbidden shape, doc section 4). It would also be wrong in samples where Enchanted
Evening is still EE's best R3. The sound route is to replay the defender's turn against the board our line leaves:
the deploy counterfactual.

### Cost (measured on r1)

- A forecast turn costs 0.4-4.8 s per sample (mean about 2.1 s). Stompy's whole R3 decision was 80.6 s CPU.
- Recommended first step: the root-turn DCF, replaying only k=1 per (sample, root-deploy key). It costs about 2.1 s per
  (sample, key), so +85 to +340 s per decision ungated (2-5x a Stompy turn).
- A card-param gate on the dealt hand (answers plus tutors) passes 6 of 8 samples here, so it barely helps against EE.
- Hence: re-priced into the decision's budget, so it is inert at unlimited budget and never makes a line unfindable.
  Folded keys. Measured by an A/B on win% and CPU before adoption (USER's call).

### Which set8 seqs it would change; repro

- **Which seqs.** S8__Stompy__EE__01 seq 31-32. In samples 2 and 7 the replayed R3 casts the Wave and NO -> Worldspine
  drops from 8/8 to at most 6/8. Also the set7 Image cases (S7__Stompy__Merfolk__01/02).
- **Repro for a future build.** Replay S8__Stompy__EE__01 to R3 with `MTG_DUEL_FC_TRACE=1`: the k=1 replay of samples 2
  and 7 should show Parallax Wave on EE's board.

---

## Files

- src/core/LifeFloor.h (new), src/cards/CardDatabase.{h,cpp}, src/ai/HeuristicArm.h, src/ai/Combat.cpp,
  src/ai/Blocking.cpp, src/core/SpellEffects.h, src/core/DamageEvents.h, src/core/DamageReflection.h,
  src/duel/DuelChannel.cpp, test/unit/test_s8fix_floor.cpp (new), CMakeLists.txt (item 1)
- docs/design/duel-forecast-deploy-counterfactual.md section 7 (item 2)
- logs/duel/s8fix-floor-syntax.sh (the syntax check)

Overlap notes for the parent's fold:
- SpellEffects.h gets one include line and one call line in DealPermanentAbilityDamage. wip/s8fix-burn2 may touch
  burn code nearby.
- HeuristicArm.h appends one slot after `DUEL_PROGRESS_TIE` (s8fix-leaf). Any other group appending a slot conflicts
  textually in both lists; keep both entries, in the same order in the enum and kNames.

## Open USER question

- **Natural Order's duel target list (carried from s8fix-pin; still open).** Should the Stompy duel provider offer
  Elderscale Wurm as a Natural Order contender when our life is below 7 against a damage-based opponent?
  - The current list is the goldfish NO-DOCTRINE prune, which you authored.
  - Default kept: unchanged, so Elderscale is not offered.
  - Item 1 now makes the search value Elderscale correctly once it is offered, so this decides whether the
    S8__MBurn__Stompy__02 seq 57 line is ever compared.
