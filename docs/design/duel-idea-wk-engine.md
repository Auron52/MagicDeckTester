# Duel idea: the White Knights engine items (WK-D1, WK-D2, WK-D3)

Branch `wip/idea-wk-engine` (from `wip/ctl-int13ke` 9e201dfc89). Source audit: `docs/design/duel-stage2-wknights.md`
(branch `wip/idea-s2-wknights` f356975c4c), designs D1-D3. Written 2027-01-02 under the ideas-stage rules: code and
unit tests written and syntax-checked through the lane only. **Nothing was built and no game was run.** Every
effect below is a prediction until the validation plan has run.

## 0. Summary and ranking

| Rank (current 5) | Item | What it is | Flag (default) | Soundness class | Code |
|---|---|---|---|---|---|
| 1 | WK-D2 | Swords to Plowshares on our own turn in a duel: a plain creature removal with a searched target | `MTG_DUEL_SWORDS_CAST` (ON) | completeness fix (the goldfish premise does not hold in a duel) | written |
| 2 | WK-D1 | Dauntless Bodyguard: the "as enters, choose" is a searched ETB axis; the sacrifice is a response on both turns | `MTG_DUEL_BODYGUARD` (ON) | completeness fix (the card was a vanilla 2/1) | written, minus step 7 (a heuristic order) |
| 3 | WK-D3 | Silverblade Paladin's soulbond partner: a searched axis plus the decline | `MTG_SOULBOND_DS_SEARCH` (ON) | no-greedy-rule fix (a provider pick inside the search window) | written |

**None of the current five decks is affected.** Enchanted Evening, Stompy Surprise, Merfolk, Unpredictable Cyclone and
Midrange Burn hold no Swords to Plowshares, no Dauntless Bodyguard and no Silverblade Paladin (grep of the five `.cod`
lists: 0 hits each). What reaches those games:
- **D1:** only when the OTHER side holds a Bodyguard. The menus check `ControlsLiveGuard` (a `guard_chosen` read), and
  nothing sets that field without the card. The new `Permanent` field and its key folds are nonzero-gated, so every
  key is unchanged while the field is 0. The field also goes on the duel wire (`MTG_PERM_FIELDS`): a JSON key with
  value 0.
- **D2:** a Swords-only emission and gate; the provider hook answers false for every provider that is not a duel class.
  Inside a duel class it only acts when the card is in hand.
- **D3:** only `soulbond` cards.

So for the small set, all three are **0 value now**. They come first on the deck set that holds the cards:
- White Knights: all three.
- Knights: D2 and D3.
- Soldiers: D1 and D2.
- Angels, Anti-Lifegain, Esper Curse Control, Martyr Lifegain: D2 only.

For White Knights, D2 comes before D1 because Swords answers Craterhoof, Ghalta, a Merfolk lord, Delver and a dragon on
our own turn, where today it is never cast. D1's value is concentrated against burn and combat (Midrange Burn, Stompy).

**Goldfish.** D2 and D1 leave goldfish unchanged by construction:
- D2: the provider hook is false outside a duel class, and false on a duel class's own goldfish rollouts (no opposing
  projection).
- D1: `GuardChoiceLive` needs `GameState::duel_hex_search`, which only `duel::PrepareDuelState` sets. In goldfish the
  choice is not made, not fanned and not folded.

**D3 is engine-wide. It moves goldfish play for White Knights and Knights** (see section 3 and USER question Q1).

## 1. WK-D2: Swords to Plowshares in a duel

**Mechanism.** The goldfish engine only casts Swords when a Tainted Remedy flips the gift: a passive opponent's creature
is worth nothing, so handing it life is pure loss. Two rules enforce that, and both leaked into duels, where the
premise is false:
- the enumeration gate (TurnSolver.cpp `CollectActions`, the `controller_lifegain_equals_power` gate);
- the plan validity check (`SubsetHasUnbackedLifegainRemoval`).

In a real duel our own-turn Swords was never cast. The target picker `FindLifegainRemovalTarget` also returns -1 with
no Remedy.

The fix:
- A provider hook, `DecisionProvider::OffersLifegainRemovalCast(state)`. Default false. `DuelBase` answers true when
  `MTG_DUEL_SWORDS_CAST` is on and the state is a REAL duel state (`duelprov::RealDuelState`: the side opposing the
  active player holds projections). The engine itself carries no duel test.
- When the hook is true, both goldfish rules step aside. The cast then needs a legal opposing target
  (`HasLifegainRemovalDuelTarget`).
- The TARGET is a searched axis, in the Fatal Push shape:
  - one `CastFromHand` per identity class of legal opposing creatures (`FoldedTargetNumbers` + `HandFamilyRank`);
  - the target pinned on `Action::enchant_target`;
  - the plan signature key `#SW` + the target number (`PlanTargetSigTag`);
  - the provider's threat order (`ThreatOrderTargets`) ORDERS the variants and never picks one.
- A legal target (`LifegainRemovalTargetLegal`) is an opposing creature or animated permanent that is:
  - not untargetable (`OpposingUntargetable`: hexproof, shroud);
  - not protected from the spell's colour or from coloured spells (`ProtectedFromSource`);
  - not hexproof from white (`HexproofFromColorsBlocks`).
- Resolution goes through the pinned target in lockstep:
  - the rollout's Removal branch, and the pre-pay legality check in `apply_one` (a target gone before the cast means
    the cast is not made);
  - the executor (`AIEngine::CastSpellFromHand`);
  - both through `LifegainRemovalPinnedIndex`. A pin that is no longer legal at resolution does nothing (CR 608.2b).
- The printed rider (its controller gains life equal to its power) is unchanged (`ResolveCreatureRemovalAt`), so the
  search prices the life it hands over.
- `eval` / `direct_damage` are 0 on these variants: the card's `damage: 1` only selects the exile branch.

**What is NOT changed.**
- Goldfish (the Remedy rule stands, and it is correct there).
- Human play (its own escape: one cast, the board click).
- The off-turn Swords: it lives in the responder menus, where stage-2's C3 already put it, default OFF, not this
  branch's.
- The self-target line (`allow_self_target`) stays the human's line: the autonomous search never aims Swords at its
  own creature.

**Expected effect.** White Knights and every other duel deck with Swords can remove the opponent's best creature on its
own turn. Today the card is dead in hand on our turn. The magnitude depends on the matchup:
- large vs Stompy (Craterhoof, Ghalta, Elf dorks) and Merfolk (lords);
- small vs Enchanted Evening (only an animated enchantment is a creature).

This also fixes a profile/play mismatch noted in the audit: Stompy's ST3 contest reads `has_interaction` = true for
White Knights, although the search never cast the Swords.

**Soundness class.** A completeness fix: it adds searched options that the goldfish premise removed. It removes no
option anywhere. The identity fold over targets is a sound identity fold (interchangeable targets by
`TargetIdentityFoldKey`).

**Files / functions.**
- `src/ai/DecisionProvider.h`: `OffersLifegainRemovalCast`.
- `src/ai/duel/DuelBase.h`: `duelprov::RealDuelState`, `duelprov::DuelSwordsCastOn`, and the `DuelBase` override.
- `src/core/SpellEffects.h`: `LifegainRemovalTargetLegal`, `HasLifegainRemovalDuelTarget`,
  `LifegainRemovalPinnedIndex`.
- `src/ai/TurnSolver.cpp`:
  - the enumeration gate and the new emission block before the Fatal Push block;
  - `SubsetHasUnbackedLifegainRemoval`;
  - `PlanTargetSigTag` (`#SW`);
  - the rollout Removal branch and the `apply_one` pre-pay legality check.
- `src/ai/AIEngine.cpp`: `CastSpellFromHand` (the Swords target).

**Validation plan.**
1. Unit tests (`test/unit/test_duel_wk_engine.cpp`, D2 cases):
   - the hook is false in goldfish and true on a real duel state;
   - target legality covers own creatures, hexproof and protection from coloured spells;
   - the pinned index returns -1 for a gone or illegal target;
   - a duel main phase fans one cast per legal target, and the rollout exiles the pinned one and gives its controller
     life;
   - goldfish with no Remedy offers no cast.
2. Digest identity: the five small-set decks' duel GT, and every goldfish tier, byte-identical with the flag at its
   default (none of them holds the card). The mechanical check is the smoke/regression digest.
3. Repro games: a White Knights vs Stompy game where Stompy lands Craterhoof or Ghalta on an earlier turn and we hold
   Swords with W open. Today we pass; with D2 we exile it.
4. A/B (USER bar, section 0 of CLAUDE.md): White Knights vs each of the five decks, held-out seeds, arms
   `MTG_DUEL_SWORDS_CAST=0` vs default. Measure win% (the duel objective). Recovery check at d8 b0 on any game that gets
   worse.

**Risks.**
- The life rider makes some Swords casts worse than holding. The search scores that, so it is a search-quality question,
  not a soundness one.
- Under-protection on projections. `ProtectedFromSource` needs the definition, so a `def_absent` projection shows
  protection only through the keyword `ProtectionFromColoredSpells`. A projection with printed protection from white
  (Black Knight style) reads as targetable. No such card is in the current opposing decks. It is a disclosed gap shared
  with every other targeted removal.
- More branching on a Swords turn: one variant per legal target class. It is bounded by the board and folded.

## 2. WK-D1: Dauntless Bodyguard

**Mechanism.** The card was a vanilla 2/1 (no params).
1. **Data.** cards.json param `as_enters_choose_guarded_creature: true`. It is NOT named `etb_*`, because
   `CardDatabase.cpp` auto-classifies `etb_*` params as self enter triggers, and this is a replacement (CR 614.12). It is
   parsed into `CardParams` and listed in `DuelCrossSideFromJson`'s `kInert` (the choice and the sacrifice are ours).
2. **Per-object state.** `Permanent::guard_chosen` holds the chosen creature's card number (0 = none).
   - **READ-TIME VERIFIED** by `GuardChosenIndex`: the creature must still be on the battlefield, under the Bodyguard's
     controller, and a creature. Otherwise the grant lands on nothing. This is the `paired_with` pattern (zero detach
     sites).
   - Folded NONZERO-gated, as an exact-match link, into every key `paired_with` reaches:
     - Dominance `mfold`, the DecisionProviders key vector;
     - TurnSolver: `FungibilityKey`, `BoardSignature`, `PermIsPlainForFoldImpl`, the equip-host fold key,
       `LegendKeepOldDominates`, the human twin check, the hash mixes at the state key and the transposition key;
     - ManaOracle's canonical renumbering (the reference and the renumber);
     - the ManaPayment identity checker;
     - SpellEffects: the interchangeability tests, `LandfallTargetLinks`-style link lists and `TargetIdentityFoldKey`
       (both halves: its own link and "is referenced by").
   - It is NOT until-EOT (it survives cleanup), so it is absent from the cleanup resets and from `AtCleanBoundary`, as
     `paired_with` is.
3. **The searched choice (the no-greedy rule).**
   - `CastCarriesEtbChoice` gains the param. `EtbChoicePinsFor` and the `CollectActions` ETB-axis post-pass route it to
     `GuardChoicePinCandidates`: every own creature on the battlefield (identity-folded), plus each creature card in
     hand (one per name; the plan may cast it first). The card being cast is excluded (it cannot choose itself), but a
     second copy in hand is kept. There is no decline: the choice is mandatory.
   - The pin rides the cast's `chosen_x` into the enter cascade (`FireOwnEtbTriggers`' `etb_kx`; lockstep in the
     executor through `EffectHandler`'s `entry.chosen_x` and in the rollout's `apply_one`). Vial puts (main phase and
     duel windows: `VialPutEtbKxs` calls `EtbChoicePinsFor`) fan the same list.
   - `EtbChooseGuardedCreature` writes the pin when it is legal. Otherwise, or with no pin, it takes the provider's
     `OwnPumpTargetCandidates` front. That is the sanctioned beyond-the-horizon default (rollout leaves, the depth-0
     runner).
   - Human play in a duel is asked through the existing `attach_host` board click.
   - The fold-naming step that keeps fungible hand copies apart names `chosen_x` for this card, as for soulbond.
4. **Duel only.** `GuardChoiceLive` = `MTG_DUEL_BODYGUARD` and `GameState::duel_hex_search`. In goldfish nothing can
   destroy our creature, so the choice is inert. It is not made, not fanned and not folded, and White Knights / Soldiers
   goldfish and their references stay byte-identical. Those references also never see a new prompt.
5. **The duel wire.** `guard_chosen` is on `MTG_PERM_FIELDS` (`DuelWire.cpp`).
   - `Snapshot` carries it to our projection in the other side's state, crossed like an Aura host. That is public
     information, and the other side's keys then tell which body the sacrifice can save.
   - Also covered: the snapshot hash, the inert-projection check, the steal crossing (`TakeStolen`), and the reset on a
     stolen entry (`StealEnter`: a new object chooses anew).
   - Not crossed in `LaMirrorRelink`: the mirror's copies never act on it (disclosed).
6. **The responder (the other side's turn; `GuardOptions`, in `MenuCore` beside `RegenOptions`).**
   - AFTER A CAST: for a chosen creature the spell threatens (`SpellThreatens`: it targets it or destroys permanents;
     `SpellDamagesOurCreatures`: it damages every creature).
   - AFTER BLOCKERS: for our chosen blocker that an attacker can kill this combat (lethal damage or `KillsByDamage`).
   - The option:
     - `pay` sacrifices the Bodyguard in our state;
     - `pay_active` sacrifices its projection (`SacProjection`);
     - `resolve` sets `temp_indestructible` on the chosen creature's projection;
     - `remap_spell_targets` + `drop_spell_targets`, because the sacrifice moves indices.
   - `Windows()` adds AfterCast | AfterBlockers while a live Bodyguard is ours.
7. **The active side answering the responder on our turn (`GuardAnswerOptions`, in `Answers`).** The
   `RegenAnswerOptions` dry run: offered only when the action kills the chosen creature without the grant and not with
   it. The dry run runs with the Bodyguard sacrificed and quiet (`TapSpeculationScope`, `RevealLogPause`).
8. **Our own after-blockers priority (`GuardActiveOptions`, from `DuelRunner`'s `ActiveAfterBlockersPut`).** Offered for
   our attacking chosen creature whose blockers' total power reaches its remaining toughness, or deathtouch. A human
   active side is asked too. `ActiveWindows` names the bit.

**The prunes (each stated; all sound dominance).**
- Never when the chosen creature is already indestructible (printed, Knight Exemplar, an earlier grant): the grant
  changes nothing, and the sacrifice only costs a body.
- Only against a threat as defined above: an unused grant costs the Bodyguard, and pass keeps it.
- One option per (chosen creature, source identity class): interchangeable sources.

The threat tests over-approximate (a targeted exile such as Swords or Wave also passes `SpellThreatens`, and first
strike and later pumps are ignored). The search scores those options, and pass, always offered, wins ties.

**NOT built (disclosed).**
- The enter-trigger window (Scourge of Valkas' ping, Terastodon's destroy): Bodyguard is not in an `EtbTrigger` menu.
- A planeswalker ability (Chandra's -3) has no response window in the current model.
- Design step 7, the opponent's removal ORDER reading the protection (a ThreatTier tweak). It is a heuristic order and
  would default OFF. It was not written: the window search already prices the response. See Q3.
- The engine's card numbers persist across zone changes, so a chosen creature that left and was recast reads as chosen
  again (CR 400.7 makes it a new object). This is the same disclosed gap as soulbond's pair.
- `scripts/audit_viewer_decisions.py` classifies the param as `attach_host` (surfaced to a human in duels only).

**Expected effect.** White Knights saves a key creature from a Bolt, Chain, Searing Blaze, Skewer, Fatal Push or Drown,
from Calming Verse under Enchanted Evening, and from a lethal block, on either turn. This matters most vs Midrange Burn
and Stompy (Altisaur's fight, Craterhoof swings into first strikers). It gives nothing vs exile, -X/-X, bounce or
edicts. Soldiers gains the same.

**Soundness class.** A completeness fix: it models a printed ability that was missing. Its choice is a searched axis,
and its prunes are sound dominance folds.

**Files / functions.**
- `src/cards/data/cards.json` (Dauntless Bodyguard).
- `src/cards/CardDatabase.h/.cpp`.
- `src/core/Permanent.h` (`guard_chosen`; size note in `src/ai/Dominance.h` and `src/duel/DuelWire.cpp`).
- `src/core/SpellEffects.h`: `GuardChoiceLive`, `GuardChosenIndex`, `EtbChooseGuardedCreature`, the
  `FireOwnEtbTriggersBody` call, and the key folds listed in item 2.
- `src/ai/TurnSolver.cpp`: `CastCarriesEtbChoice`, `GuardChoicePinCandidates`, `EtbChoicePinsFor`, the post-pass, the
  fold naming, and the key folds.
- `src/ai/Dominance.h`, `src/ai/DecisionProviders.cpp`, `src/ai/ManaOracle.cpp`, `src/ai/ManaPayment.cpp`.
- `src/ai/duel/OpponentResponses.cpp` (section 4c, `Windows`, `MenuCore`, `Answers`, `ActiveWindows`,
  `GuardActiveOptions`) and `.h`.
- `src/duel/DuelRunner.cpp` (`ActiveAfterBlockersPut`).
- `src/duel/DuelChannel.cpp`, `src/duel/DuelWire.cpp`.
- `scripts/audit_viewer_decisions.py`.

**Validation plan.**
1. Unit tests (D1 cases):
   - goldfish makes no choice and offers no pins;
   - the duel pin list is identity-folded, includes hand creatures and excludes the card itself;
   - a legal pin is honoured, an illegal one falls back to the default, and there is none with no other creature;
   - the enter cascade reaches the choice;
   - `GuardChosenIndex` is read-time verified;
   - a Bolt at the chosen creature offers the sacrifice (cost paid in both states, the grant on the projection), and a
     Bolt at the face offers nothing;
   - our blocked attacker is offered the sacrifice against a killer, not against a 0-power wall or when already
     indestructible.
2. Digest identity: every goldfish tier byte-identical (`GuardChoiceLive` false), and the five small-set decks' duel GT
   byte-identical (no Bodyguard).
3. Repro games: White Knights vs Midrange Burn, a Bolt at Adeline or the Exemplar with a Bodyguard guarding it. White
   Knights vs Stompy, Altisaur's fight chain.
4. A/B: White Knights vs the five decks, `MTG_DUEL_BODYGUARD=0` vs default, held-out seeds, win%. Recovery at d8 b0 for
   any worse game.

**Risks.**
- **The Permanent size.** No 4-byte pad was free, so `sizeof(Permanent)` grew 344 -> 352: +8 bytes per permanent copy,
  for every deck (section 4, Q4). A small, global perf cost. Measure it on the next wall-clock A/B, with `MTG_PGO=0` on
  both arms.
- **Branching on a Bodyguard cast in a duel.** One variant per own creature class plus hand creatures. The fold keeps it
  small.
- **Menu cost.** `ControlsLiveGuard` is a linear scan per window while any Bodyguard is ours.

## 3. WK-D3: Silverblade Paladin's partner

**Mechanism.** Silverblade's Trigger-A partner was `DecisionProvider::SoulbondPartner`, a single pick (highest power)
among several legal partners. Only "pair vs decline" was searched, through `AppendSoulbondDeclineVariants`' twin. That
is a provider pick inside the search window (CLAUDE.md, the no-greedy rule). It also matters:
- against removal: the Exemplar-protected Knight vs a 3/1 that dies to every Bolt;
- in combat: a first striker for blocks;
- for timing: a body that can attack this turn.

The fix:
- `SoulbondPartnerSearched(params)` = Galvanic's ability-granting soulbond (always) OR the double-strike soulbond under
  `MTG_SOULBOND_DS_SEARCH` (default ON).
- `CastCarriesEtbChoice`, `EtbChoicePinsFor` / the post-pass (-> `SoulbondPartnerPinCandidates`: every unpaired,
  unclaimed own creature, the hand creatures, and `kSoulbondDeclinePin`) and `SoulbondPinForCast` use it.
  `AppendSoulbondDeclineVariants` skips those casts: the axis includes the decline.
- The cast itself is excluded from the hand candidates (it cannot pair with itself). That change also removes a
  duplicate variant.
- Trigger B (a creature entering while a Paladin is unpaired) is unchanged: it offers only the entrant, with its twin.

**Scope: engine-wide, goldfish included.** The partner choice changes goldfish damage too (which body double-strikes),
and the no-greedy rule is not duel-specific ("scope a change by where it is VALID"). So **this moves White Knights' and
Knights' goldfish play and GT.** The existing unit test that asserted Silverblade was NOT fanned
(`test_accomplished_alchemist.cpp`) now asserts the fan.

**Expected effect.** Small but positive in expectation: the search can now pick the partner that wins. Against a duel
opponent's removal the right partner matters more than in goldfish.

**Soundness class.** A no-greedy-rule fix: it replaces a provider pick among several options with a searched axis.
That widens the search, and any option left after the fold is still branched.

**Files / functions.**
- `src/core/SpellEffects.h`: `SoulbondDsSearchOn`, `SoulbondPartnerSearched`, `SoulbondPinForCast`.
- `src/ai/TurnSolver.cpp`: `CastCarriesEtbChoice`, `SoulbondPartnerPinCandidates` (self-exclusion), `EtbChoicePinsFor`,
  the post-pass, `AppendSoulbondDeclineVariants`.

**Validation plan.**
1. Unit tests (D3 cases): the pin list is every partner plus the decline, with the cast excluded and a second copy
   included. A pinned cast pairs with the pinned creature (not the highest power), and the decline leaves it unpaired.
2. Goldfish: White Knights and Knights smoke/regression digests MOVE. Per the adoption bar:
   - run a held-out A/B on both decks, `MTG_SOULBOND_DS_SEARCH=0` vs default;
   - every deck's aggregate must be net <= 0;
   - every slower game must recover at `--depth 8 --budget-ms 0`;
   - then accept the GT.
3. Duel: the White Knights vs the five decks A/B (win%).

**Risks.**
- Goldfish GT movement on two decks, described above.
- More branching per Silverblade cast: (partners + 1) variants instead of 1-2.

## 4. Implementation state and checks

- **Permanent size: 344 -> 352.** The layout has no pad left. Accounting against the recorded offsets:
  - Card 136;
  - ints, bools and the 40-bit run packed to 204;
  - CounterList 52 bytes;
  - 15 ints, then the two uint16 stamps;
  - `must_block_source` at 324 (the last pad, taken by Gorgons);
  - the two `InternedName`s at 328 / 336.

  `guard_chosen` sits at 328, followed by 4 bytes of pad (free for the next int member); the names move to 336 / 344.
  MEASURED at **352** with a `sizeof` probe (clang `-fsyntax-only`). The updated asserts (`Dominance.h`, `DuelWire.cpp`)
  pass under the build's own flags. Packing into 16 bits is impossible: projection numbers are >= 700000 (Q4).
- **Syntax check: 13 of 13 OK.** Every edited translation unit plus the two unit tests (`DuelWire`, `CardDatabase`,
  `WhiteKnightsDuel` (DuelBase.h), `test_duel_wk_engine`, `OpponentResponses`, `DuelChannel`, `DuelRunner`,
  `ManaPayment`, `ManaOracle`, `AIEngine`, `DecisionProviders`, `test_accomplished_alchemist`, `TurnSolver`) passed
  `-fsyntax-only` with the flags from `build/wt/ctl-int13k/compile_commands.json`, through `scripts/box_lane.sh --slots
  1 --cap-gb 4`. 0 errors, and no new warnings in the edited code. Anonymous-namespace definitions were scanned by
  hand:
  - `GuardOptions` / `GuardAnswerOptions` / `LiveGuards` / `ControlsLiveGuard` are in `OpponentResponses.cpp`'s
    anonymous namespace and used only there;
  - `GuardActiveOptions` is in `opresp` proper (declared in the header, called from `DuelRunner.cpp`);
  - `GuardChoicePinCandidates` / `HandCountByName` are file-static in `TurnSolver.cpp`;
  - the SpellEffects helpers are `inline` in the header.
- **Disclosed gaps not listed above.**
  - A copy effect that copies a Bodyguard's whole `Permanent` would carry the original's choice instead of choosing
    anew. No copy effect is in a deck with the Bodyguard.
  - A Bodyguard flickered in place (same `Permanent`) keeps its choice. No flicker is in those decks either.
- **Not run (ideas-stage rule):** no build, no unit-test run, no game.

## 5. USER questions

**Q1. D3 is engine-wide and moves White Knights' and Knights' goldfish ground truth. Keep it engine-wide (default ON
everywhere), or limit it to duels?**
- The no-greedy rule says a provider pick among several legal options inside the search window is a defect wherever it
  happens. The partner choice matters in goldfish (which body double-strikes this turn).
- CLAUDE.md also says to scope by validity, never by GT stillness.
- Cost: two decks' smoke/regression digests move and need the A/B + d8 b0 recovery check before acceptance.
- **Recommended default: engine-wide, ON** (as coded). The alternative is a `RealDuelState` gate in
  `SoulbondPartnerSearched`, keeping goldfish at the old pick, which is the "unbudgeted-only"-style cop-out the rules
  warn against.

**Q2. D2's default.** The stage-2 audit proposed `MTG_DUEL_SWORDS_CAST` default OFF until an A/B. The parent brief
classes it as a correctness/completeness fix, default ON, and it is coded ON:
- in a duel the goldfish premise is false;
- the fix adds searched options and removes none;
- the life rider is priced by the search.

**Recommended default: ON**, with the White Knights vs five A/B as confirmation rather than as the gate.

**Q3. D1 step 7 (the opponent's removal order reading a Bodyguard's protection) was not built.**
- It would rank a Bodyguard-protected creature one step lower in the OPPONENT's ThreatTier order against destroy/damage
  removal while our Bodyguard is live.
- It is a heuristic ORDER (a provider tweak, default OFF until measured). The opponent's window search already prices
  our sacrifice response, so the order only changes which target the opponent's search tries first under a budget.
- **Recommended default: leave it unbuilt** until the White Knights duel games show the opponent wasting removal into a
  guarded creature.

**Q4. The Permanent size grew 344 -> 352 (measured; no pad was left).**
- One int per permanent is +8 bytes on every GameState copy for every deck.
- The alternative is packing `guard_chosen` into a narrower type. That is not possible without a side table: card
  numbers reach the duel projection range (700000+), which needs more than 16 bits.
- **Recommended default: accept the growth.** The USER has accepted 328 -> 336 -> 344 before for per-object fields of
  this kind.
