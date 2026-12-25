# Control-deck write-ahead text-level pre-merge (wip/ctl-premerge)

Base: c98c927db (wip/ctl-w1, W1-1 batch). No builds. rerere enabled (resolutions recorded).
Pick ranges: logs/control-decks/premerge-picklist.txt (verified with git merge-base 2026-12-25).

## Skipped picks (duplicates already picked on another branch)
- p1b 51a4c37c3 = p1a 499622b29 (CI fix cherry-pick)
- p10 0d321918d b3b7d1e0b d792d2590 5cbcba172 0c6319eb4 1e10188ed 4d178dc3f 4762dfa8f = P11's commits replayed onto P9
  (P11 picked directly from wip/ctl-p11; its P9 conflicts resolved per the p10 replay, see below)
- p5 2ae309e47 = p4 bc8d7816e
- p12 8506520b1 = p13 d080979c0
- p16 c29340474 = p15 6f2a4e033, e4e23b861 = p15 58f90c824; c02889c28 (revert of the P14 glue) skipped because P14
  is already stacked, so the glue 56d4efa4e stays
- p17-p2 1556ccc8a c04b60435 58c9af620 = P2's commits; 89a39bce3 = p17 a07ec2b16 (only the glue 13d50d605 picked)

## Resolutions (file / hunk / kept / why)
- I1 ad2b0ea62: `scripts/audit_viewer_decisions.py` INERT_PARAMS union (W1-1 Wizards rows + Counterspells rows).
  `src/ai/duel/DuelProviders.cpp` IsInteraction: kept W1-1's bounce_target_permanent / bounce_target_creatures AND
  I1's counters_target_spell_to_library_top / counter_unless_pays in one condition.
- CMakeLists.txt mtg-test list conflicts (every batch adds test/unit/test_ctl_*.cpp at the same spot): union, auto
  (logged [AUTO-UNION] in premerge-picks.log). Same for audit_viewer_decisions.py table-only conflicts.
- W1-3 b7de8a448 (Approach): DecisionProviders.cpp RouteSig: kept W1-3's named_recast_casts push AND W1-2's
  emblem_draw_life_loss line. Dominance.h: both comment histories kept; sizeof(Player) 224 and sizeof(GameState) 1920
  with `// PREMERGE: measure at first compile` (W1-2 and W1-3 each add one int to Player; true value likely 232 /
  1936).
- W1-4 3fdb5c3af (artifact activations): AIEngine.cpp TakeTurn + TurnSolver.cpp ApplyPlanDirect: CounterPingTargetPinScope
  takes W1-4's `|| IsW14TargetedMode(...)` AND W1-2's separate TapPingTargetPinScope follows. TurnSolver
  BpAvailablePermAbilityModes and CollectActivationKeys: both clauses kept (W1-2 tap ping first, then W1-4 loop). Act key
  enum: W1-4 kActW14* = 228..232 plus W1-2 kActTapPingLive = 240, kActTapPingChain = 241..254 (no collision).
- P1a e01542d84 (typed destroy route) vs W1-3 graveyard-cast pins:
  - AIEngine.cpp `cast_from_graveyard` lambda: W1-3's `gy_tutor_target` (default "") AND P1a's `pin` (now also
    defaulted) both kept; the call passes `TurnSolver::GyCastPackageTarget(a), a.tutor_target.str()`.
  - TurnSolver.cpp ApplyPlanDirect: W1-3 resolvers (Creeping Renaissance, Pack Hunt, Silundi dig, Approach) then P1a's
    ResolveDestroyTarget / destroy_fizzled. The three retrace/flashback apply_one calls pass
    `(GyCastPackageTarget(a).empty() ? TypedDestroyGyPin(a) : GyCastPackageTarget(a))` (W1-3 + P1a).
  - Signatures (PlanSignatureFast + the slow builder): P1a's `else if (CastCarriesDestroyTargetPin)` must stay directly
    after the Calming Verse #DV line (it chains off it), then W1-3's #CR / #PH lines. CastFromGraveyard: #IA (W1-3) and
    #DV (P1a) both, in that order, in both builders.
  - main.cpp SummarizePlan: both tag blocks (W1-3 chosen-type/package, then P1a destroy target).
- scryfall_reference.json / audit tables: union (auto from here on; JSON parse + duplicate-key check after each pick).
- P1b e4b7895ee (typed destroy ACTIVATIONS) vs W1-4 artifact activations + W1-2 tap ping, all unions:
  - Permanent.h PermAbilityMode: W1-4's five modes, THEN P1b's three (SacDestroyLand, SacDestroyTarget,
    DestroyArtifactMvX); P1b's IsTypedDestroyAbilityMode + PermAbilityTaps exclusions kept with W1-4's PayLifeDamage
    exclusion. Enum now 58 entries (DestroyArtifactMvX = 57); TurnSolver's `< 64` static_assert now names
    DestroyArtifactMvX. PlanDumpModeName kNames lists W1-4 then P1b names in the same order.
  - SpellEffects.h PermAbilityLabel + ApplyPermAbility cases: both.
  - **Act-key collision fixed:** P1b's kActSacDestroyLand/Target/DestroyArtMvX = 250/251/252 sat inside W1-2's
    kActTapPingChain range 241..254 -> renumbered 233/234/235 (after W1-4's 228..232).
  - TurnSolver Bp bits / CollectActivationKeys / Emit* / CollectActions / both plan signatures / PlanDomKey: both
    batches' clauses (W1-2, W1-4, then P1b); the `#P` / `|T` target predicates OR all of Karakas, IsW14TargetedMode and
    IsTypedDestroyAbilityMode.
  - main.cpp WriteDecisionJson: both target blocks (w14_target, destroy_target).
- P9 54fbfdcad: SpellEffects.h DealPermanentAbilityDamage lethal check = W1-2's deathtouch `dt_lethal` OR'ed into the
  damage test AND P9's `!SurvivesLethalDamage(...)` (shield / indestructible) replacing `!PermanentIndestructible`.
- P2 37a427283 (destroy all) vs P1a/P1b/W1-3:
  - TurnSolver ApplyPlanDirect: W1-3 + P1a resolvers, then P2 ResolveDestroyAll. Both plan-signature builders: the
    Calming Verse #DV line gains P2's `|| destroy_all_type_mask != 0`, and P1a's else-if + W1-3's #CR/#PH lines follow.
  - EffectHandler.cpp ResolveImpl: W1-3 resolvers, then P2's ResolveDestroyAll, then W1-3's Approach-gated
    MoveToGraveyard (P2's plain MoveToGraveyard dropped -- Approach's branch already moves it).
  - RevelationPackages.h CardCanEndOwnEnchantment: P1a's typed-destroy clause and P2's mask clause both.
  - GoldFishRunner.cpp DeckMayLockOpponent: P1a/P1b land clauses + P2's land destroy-all mask; comment blocks union.
  - CardDatabase.{h,cpp}, SpellEffects.h: P1a and P2 sections inserted at the same spot -> union (independent).
- P11 69ccbca67: SpellEffects.h resolved by rerere with the p10 agent's recorded replay resolution (checked: P9/E17's
  CombatDamagePreventedNow check first, then P11's CantAttackThisTurn, at all three sites). Dominance.h GameState size
  1920 kept with PREMERGE marker (P11 alone said 1904). `src/duel/FcDiagMembers.inc` (GENERATED X-macro list):
  merged by token (ours + the members theirs added; helper logs/control-decks/premerge_fcd.py) -- regenerate it at
  first compile anyway (several batches never regenerated it, e.g. W1-2's emblem_draw_life_loss is absent).
- P11 13bdea1d5 duel: OpponentResponses.cpp AnswerOptions -- I1 restructured the hand-counter option into a `base(how)`
  lambda (normal cast + Force of Will pitch); P11's `o.cast_def = d;` moved INTO that lambda, so both the paid and the
  pitch answers carry it (DropLockedCasts drops both while locked -- correct: the pitch is a cast). Windows(): P9's regen
  line then P11's Chant loop (per the p10 replay note).
- P10 dd197e082 (grandeur core):
  - **Duplicate implementation removed:** W1-4 (Nightmare) and P10 (Korlash) each added `pt_equals_lands_you_control_subtype`
    (CardParams field, its JSON read, and the DynamicBasePower/Toughness clause). Kept W1-4's; dropped P10's field
    declaration, parse line and both SpellEffects clauses (identical semantics: CountControlledLandsWithSubtype, no self
    count). TurnSolver greedy cast estimate: W1-4's identical clause kept.
  - PermAbilityMode now ends W1-4 (5), P1b (3), P10 (Grandeur, GrandeurLandSearch, TapBounceMvX = 60); 61 entries, the
    `< 64` assert names TapBounceMvX; kNames in the same order. **3 slots left before the uint64 availability bits
    overflow** (P13 ImprintCopyCast, P16, P18 TapDiscardAbility etc. still to come -- see the fix-up list).
  - **Act-key collision fixed:** P10's kActGrandeur / kActTapBounceMvX = 228 / 229 collided with W1-4's kActW14* ->
    renumbered 236 / 237.
  - Target predicates (#P sig in both builders, PlanDomKey |T): Karakas, Linessa TapBounceMvX, W1-4, P1b all OR'ed.
  - CardHasPostEntryActivation, Bp bits, CollectActivationKeys, Emit*, CollectActions, PermAbilitySourceLive, labels,
    ApplyPermAbility, PermAbilityTaps exclusions, main.cpp decision JSON: unions.
- P10 5754b84b1: audit DEFERRED_PARAMS -- kept P2's Porphyry row; P11's grandeur_cant_cast_and_attack deferral removed as P10 intended (it is now in MANIFEST). control_card_class.py / scryfall_divergences.json: union.
- P20 97aba52f7 / 1507dc35c: GoldFishRunner DeckMayLockOpponent clause list gains P20's discard params after P1a/P1b/P2; CollectActions: P11's Orim's Chant player-target post-pass, then P20's discard post-pass (independent).
- P3 f4a415ff7..e90af6925: Dominance GameState size marker updated (P3 alone 1896); BuildSimKey folds P11 masks + E18
  AND P3's turn_player_locks; GameEngine UpkeepStep: both the Visitor draw AND W1-4's Squee/Arena upkeep loss now call
  P3's MarkLostOnDraw (the game-end lock) instead of setting player_lost_on_draw directly; Everybody Lives!: P9
  SetRegenShields(0) and P3 temp_hexproof resets both kept at the cleanup / EOT-window reset sites; CardParams/parse/
  audit unions.
- W1-5 31d632fde: PermAbilityMode::TapGyToTop appended after P10's modes (62 entries, TapGyToTop = 61; the `< 64`
  assert renamed to it; kNames + both ModeSpec tables in the same order). SpellEffects.h: W1-2's DigFilterMatches and
  W1-5's CounterTargetTypeOk / GraveyardTypeNames (moved up by W1-5) / MoveGraveyardCardToLibraryTop both kept.
- P4 2e3e398b8: TurnSolver.h Action / CastRiders: W1-1's int16 scry_pin kept (P4's base still had int8) + P4's ModalPlan modal. EffectHandler / apply_one: P3 Everybody Lives! then P4 ResolveModalSpell; includes union (P20 OpponentDiscard.h + P4 ModalSpell.h).
- **P5 eb96b2321 (graveyard-cast fan) vs W1-3 + P1a (hard one):**
  - Both retrace/flashback emission sites: W1-3 called `PushGyCastWithVariants` (Ambition package / Creeping
    Renaissance type), P5 `EmitGyCastVariants` (modes / fixed-burn routing). Composed: P5's fan into a temp vector, then
    each variant through W1-3's PushGyCastWithVariants (disjoint card sets today -> each card gets exactly its own
    branch's fan; a future card with both axes gets the product).
  - The three retrace apply_one calls: took P5's `a.tutor_target` (subsumes W1-3's GyCastPackageTarget and P1a's
    TypedDestroyGyPin, which are both "a.tutor_target or empty"). VERIFY at compile/test: a graveyard cast whose
    tutor_target holds some OTHER pin that apply_one previously did not see (none known).
  - Burn post-pass: P5's graveyard rider-route clause + W1-3 E8's per-spell `FixedBurnSearchEnabled(state, def)`.
    Also changed EmitGyCastVariants' own `FixedBurnSearchEnabled(state)` to the per-spell form (E8: Skred-style
    creature-only dynamic burns are always searched).
  - Exile-on-leave block (auto-merged): P5's flashback/aftermath/Gearhulk exile first, then P1a's `destroy_fizzled`
    graveyard branch, then adventure / buyback -- check the P1a CR 702.34a comment still holds.
- P5 71cfc47e0: plan signatures. Fast builder CastFromGraveyard: #IA (W1-3), #DV (P1a), then P5's #GN/#MM/#T/#DL.
  Legacy builder: P5's block form `{ std::string gk ...; break; }` with W1-3's #IA and P1a's #DV folded in before P5's
  keys. Vial put (ActivateVial) keys: fast = W1-1 #SC, E5 #EC, E3b #CP, then P5 #SN; legacy = P5's separate `else if
  (#SN)` folded into the W1-1/E5 else-if branch (#SN appended after #SC/#CP/#EC) so a Snapcaster put with an own-ETB pin
  keeps every distinction.
- P8 20ddc978f: tools/play/DECISIONS.md dig-role row -- W1-1's Thassa dig row kept + P8's fof_pile role sentence inserted into the (W1-1-extended) role row; linebuild.js digPrompt roles union (dig_take_one + fof_pile).
- P13 173cfae74 (E10) vs P5: `EffectHandler::PushFreeCast` signature is now `(..., sac_victim_id, tutor_target,
  const ModalPlan& modal = {}, bool exile_if_to_graveyard = false, int scry_pin = -1)`. P13/P12 callers that passed
  scry_pin as the 7th argument get `ModalPlan{}, false,` inserted (done where they appear in later picks; CHECK every
  PushFreeCast call at compile). scry_pin stored as int16 (StackEntry widened by W1-1 E; P13 cast to int8).
- P13 f487723d1 (Isochron Scepter ImprintCopyCast): PushFreeCast gains `bool cast_copy = false` AFTER P5's modal/exile
  and E10's scry_pin; the AIEngine Scepter caller now passes `ModalPlan{}, false,` before `a.scry_pin`. MoveToGraveyard:
  the `cast_copy` return first, then P5's flashback/Gearhulk exile block. DuelWire SE bools: union (exile_if_gy +
  cast_copy). PermAbilityMode::ImprintCopyCast appended after W1-5's TapGyToTop (=62; 63 entries, fits uint64); the
  static_assert now names ImprintCopyCast; kNames order follows. kActImprintCopy renumbered 226 -> 238 (226 is W1-1's
  kActTapSubtypeDraw). SpellEffects.h / Permanent.h: pure-addition unions.
- P12 36aef7ca5 (spell copy / replicate): CastRiders keeps W1-1's int16 scry_pin + P4's `ModalPlan modal`, then P12's
  `cast_copy`; CardDatabase.h union (W1-? Archmage cast_copy_permanent_spell_subtypes + P12 spell_replicate_cost).
  Applied P12's own "INTEGRATOR (P4)" note: EncodeCastCopyOption / DecodeCastCopyOption now append/read the ModalPlan
  (mask + tgt[kMaxModalModes]) so a Dawn Charm copy keeps its searched modes. Also fixed (in this commit) the two
  test_ctl_p13.cpp PushFreeCast calls that passed `-1, copy` positionally: now `ModalPlan{}, false, -1, copy`.
- P14 a196c007d (enchant-player Auras): CollectActions post-passes are a union in the order Chant, P20 discard, P14
  enchant-player (disjoint card sets). ApplyPlanDirect's enchant_player block reads `edef` (W1-4 renamed the
  noncreature enter branch's definition to the entered-as-copy `edef`), matching EffectHandler::EnterBattlefield.
- P15 57232bd61 (layers engine): Permanent.h bitfield byte -- P9's regen_shield_b0/b1 then P15's coated_artifact_eot,
  mv_animated_p0/p1 (6+2+3 = 11 bits: a third byte opens; both `sizeof(Permanent) == 336` asserts (Dominance.h,
  DuelWire.cpp) got PREMERGE markers). ts_stamp/ts_anim_stamp placed before the (P13-reworded) imprint-slot comment.
  TypeStaticsSbaCheckpoint: P14's curse-aware body with P15's ScrubAbilityLossOffBattlefield first (same
  deck_has_type_statics gate). Cleanup reset, DuelChannel CrossSideCard / ArmCrossSide, DuelWire perm fields: unions.
- **P14 REPAIR (my error, fixed):** the first P14 resolution called premerge_set.py with `UNION` as an argv word and
  stdin from /dev/null, which replaced CollectActions hunk 1 with NOTHING -- dropping the Chant and P20 post-passes and
  never adding P14's enchant-player pass. Restored (Chant, P20, P14 in that order) by a fixup autosquashed into the P14
  commit (now 222a2a8d2; later P14/P15 hashes rewritten, see picks log). rerere still holds the bad TurnSolver.cpp
  record for that conflict -- if the integrator ever re-picks a196c007d onto the same base, `git rerere forget
  src/ai/TurnSolver.cpp` first. Audit (premerge_audit.py: lines a pick removes that the original did not, and original
  additions missing) over every pick through P15: every other flag is an intended reshape (lambda signature, act-key
  renumber, assert rename, P5 gy fan, P10 pt dedup -- W1-4's identical clause covers EvalCard), no other loss.
- P15 5277777ea (Liquimetal TapGrantArtifact): PermAbilityMode::TapGrantArtifact appended after P13's ImprintCopyCast
  = index 63, the **64th and LAST mode the uint64 availability bits can hold**; assert renamed to TapGrantArtifact,
  kNames follows. kActTapGrantArtifact renumbered 228 -> 239 (228 is W1-4's). Every target-mode list (pin scope,
  signature lists, SummarizePlan, the mana-hold `{C}` exclusion) gets P15's mode beside W1-4/P10/P1b's, with the
  closing paren moved to the new last line. Emission / availability / key clauses and SpellEffects resolver: unions.
- P16 d6738ea52 (ActivationBlocked): passive-opponent fetch-crack guards keep P3's CanPayLifeNow and add P16's FetchCrackBlocked; TurnSolver helper blocks (P5 gy fan vs P16 FindBattlefieldPermanent etc.): union.
- P16 83059cf2e (Karn): PlanOpensBreakpoint's hand-adding loyalty effect list = W1-2's (Ob +1, Narset -2, Sorin +1 take) + P16 Karn -2 (closing paren moved). LoyaltyAbilityText: union.
- P17 429906d04: GoldFishRunner own-death-live clause list = P4 modal_lose_life + P17 One Ring burden (paren moved).
- P7 7210a3d9c (reanimation core) vs W1-3/P1a/P5/P3:
  * AIEngine cast_from_graveyard keeps the 4-param lambda; its `pin` now serves P1a's "FV<n>" AND P7's "RA<n>"; the
    W1-3 package line and P7's `UsesReanimatePin -> ReanimatePinAtCast` line both stay (disjoint cards), then P1a's.
    Hand-cast P7 conversion and P5's flashback-exile flag: union.
  * Rollout graveyard apply_one (3 sites): kept ours (`a.tutor_target`, the full pin since P5), which covers P7's
    `ReanimateGyPin(a)` (that helper now has no caller: drop it or keep, first-compile -Wunused note).
  * GyCopyRun: ONE `pin` field (both branches added the same field); BuildGyCopyRuns keys it for P1a OR P7 cards.
  * Signatures: fast = #IA, #DV, #GN/#MM/#T/#DL, then P7 #RA; legacy gk gets #RA in the same position.
  * SpellEffects ApplyLoseLife: P3's header/body kept (checkpoint: "with P7, keep P3's ApplyLoseLife block").
  * GameState assert: P7 measured 1944 off 1920 -> 1944 kept (larger) with the PREMERGE marker; the true sum is larger.
  * GoldFishRunner own-death clause: + P7 reanimate_lose_life_mv.
- P18 3729686a2: Permanent bit-field run = P9 regen (2) + P15 (3) + P18 Monument (3) bits, 25 in the run by P15's count -> a 4th byte; sizeof(Permanent) asserts (344) stay PREMERGE-marked. DuelWire perm fields: union.
- P18 d4f7f9554 (madness instants / Monument folds): **key-bit collision fixed** -- FoldPhysicalCards' packed word had
  P15 on bits 50-52 and P18 wrote MonumentModesChosen() << 50; P18 moved to << 53 (bits 53-55, free). Every other
  Monument fold is its own Mix/Fold call (no collision with P9's regen Mix). LegendKeepOldDominates /
  LegendCopiesInterchangeable / HumanTwinPermanents: P9 + P18 conditions. SPSX_FIELDS: W1-? land_from_gy + P18
  madness_target. ResolvePendingMadness: P18's MadnessInstantSupported gate, then P11's cast-lock clear.
- **P18 c01a80de3: PermAbilityMode OVERFLOW (kept, flagged).** TapDiscardAbility appended after P15's TapGrantArtifact =
  index 64, the 65th mode: the uint64 availability bits cannot hold it. Per the brief the code is kept; the assert now
  names TapDiscardAbility with a PREMERGE "FIRST-COMPILE FIX-UP" block, so the first compile fails there until the
  bits are widened. kNames follows the enum. Pin scopes (AIEngine + ApplyPlanDirect): W1-4 counter-ping, W1-2 tap-ping
  and P18 tap-discard scopes all kept.
- P18 7f4f0cbbe (Chandra Ablaze loyalty): CollectActions loyalty effect branches = W1-2's (Ob Nixilis, Narset, Sorin, Ajani) + P18's (Chandra +1/-2/-7): union.
- P19 f94a25fe5 (splice pack core): rollout hand-cast price = P19's EffectiveSpellCostSpliced, then E21's entwined
  Tooth and Nail face cost (disjoint: splice targets Arcane). Draw-host breakpoint: P19's early ResolveSplicedParts then
  `cantrip_breakpoint(..., && !is_wheel)` (ours). apply_one tail: W1-3 / P1a / P2 resolvers, then P19 Puppetry +
  late spliced parts. EffectHandler: P19 Puppetry before the Approach-gated MoveToGraveyard (P19's bare move dropped).
  CastRiders::Of: P4 modal + P19 splice_pack / asc_copies.
- P19 782102f88 (splice enumeration): both plan signatures get P19's #SP/#AC/#PU after the #DV/#CR/#PH keys; SPSX_FIELDS
  + splice_pack/asc_copies after splice_count; the plan-dedup key string gets P4/P5's fields then P19's. **Also fixed my
  own P2-resolution typo** in the legacy signature: `|| d->params.destroy_all_type_mask` -> `cd->params...` (the block's
  variable is `cd`; P2's original used cd). Data files: unions.

## First-compile fix-up list (for the serial integrator)

Every `// PREMERGE` comment in the tree marks one of these: `git grep -n PREMERGE -- src test`.

### Will not compile / assert until fixed
1. **PermAbilityMode overflow (65 modes).** P18 TapDiscardAbility is index 64. The availability bits are uint64
   (`1ull << static_cast<int>(PermAbilityMode::X)`), and the static_assert in TurnSolver.cpp (names TapDiscardAbility,
   PREMERGE block) fails until they are widened at every producer and consumer: BpAvailablePermAbilityModes, the site-9
   bits, PlanDump, and any mask that stores mode bits. Do NOT renumber or drop a mode. Order after TeamBasePT: W1-1 (3),
   W1-4 (5), P1b (3), P10 (3), W1-5 TapGyToTop, P13 ImprintCopyCast, P15 TapGrantArtifact, P18 TapDiscardAbility.
   kNames follows the same order.
2. **sizeof asserts, all PREMERGE-marked (measure them; never add the deltas):**
   - Dominance.h `Player == 224`. W1-2 and W1-3 each grew Player; likely 232 or more.
   - Dominance.h `GameState == 1944`. Branch-alone values: W1-2 1920, W1-3 1912, P11 1904, P3 1896, P5 1920,
     P15/P16 +0, P17 +24 (estimated), P7 1944 (off 1920). The true sum is larger.
   - Dominance.h and DuelWire.cpp `Permanent == 344`. P15 measured 344. P9 (2 bits) and P18 (3 bits) join P15's
     bit-field run, 25 bits by P15's count, so a 4th byte.
   - DuelWire.cpp `StackEntry == 392` (GCC only). The figure is P19 alone. P4/P5 modal, P5 exile flag, P13 cast_copy
     and W1-1 int16 scry_pin are not counted.
   - `kPlanDomAssertedSize`: re-measure if Action changed. It grew modal, splice_pack, asc_copies, madness_target, etc.
3. **FcDiagMembers.inc**: regenerate (the token merges are text-only). Known gap: W1-2 emblem_draw_life_loss.
4. **StackEntry::modal (P4) is not on the duel wire** (MTG_SE_* / StackEntryToJson). Add it, or note it as a known gap.
5. **ReanimateGyPin (P7) has no caller.** The rollout graveyard apply_one passes the full `a.tutor_target` since P5.
   Delete it, or expect -Wunused-function.
6. Check every PushFreeCast caller's argument order. The signature is now
   `(..., sac_victim_id, tutor_target, const ModalPlan& modal, bool exile_if_to_graveyard, int scry_pin, bool cast_copy)`.
   Already fixed: the AIEngine Scepter caller and test_ctl_p13.cpp's two calls. Recheck any caller that arrives later
   (W1-1 #3 fixes, W3).
7. (checked: CollectActivationKeys has `d`, `ctrl`, `pp`, `p` in scope for P13/P15 key clauses -- no action.)

### Integration wiring owed (compiles, but intent is incomplete)
8. P2 -> P9 hook: pass `!cant_regenerate` as DestroyRemoveTogether's last argument (DestroyAllTogether).
9. P4: flip `kModalRegenerateWired` to true and fill `ModalGrantRegenShield` with P9's GrantRegenShield.
10. Keep ONE copy of Farewell's exile bodies (P2 ResolveExileAllModes vs P4 ModalExileAllOfType).
11. P4 ModalOptions should set `o.cast_def` so P11's DropLockedCasts applies to modal casts.
12. Parent rulings, ON at integration (sound dominance): drop the self-target variant in the Orim's Chant post-pass, and
    in P10 EmitGrandeurVariants (Oriss).
13. No-greedy items to close:
    - P1b: the second combat destroy trigger takes the provider's first option, and plans carrying a Harbinger dig or
      proliferate are not fanned for destroy.
    - P18: Chandra -2's second madness trigger, and the Monument cleanup mode (g_monument_unpinned_in_window).
      Watch the Jaya fan cost.
14. P17: the Well of Lost Dreams X menu cap (128/256) must become a ChargeDecisionUnits price. P14/P17: kDothPinMaxOrd
    (P17 removes the cap). Misfortunes needs a "find nothing" option.
15. P3's central LoseLife: migrate the sibling raw-loss sites: W1-2 DrawCap.h:100; W1-3; W1-4 eq_life and Aetherflux;
    P17 One Ring; P18; P4 ModalSpell.h:469; the duel pay_active lambdas; the I1 Force of Will pitch
    (`g.players[0].life -= life` in OpponentResponses); P7 Reanimate (calls ApplyLoseLife, so already central). Any raw
    `player_lost_on_draw = true` in sibling code -> MarkLostOnDraw.
16. P6 land_from_gy: thread it through new land-play code from other batches.
17. W1-3's revpkg usage (Increasing Ambition) vs P8's generalised RevelationPackages API: make one of them call the other.
18. New routing providers should opt in to SearchesWalkerCastActivation. Sea Gate Oracle etb_dig_count policy belongs
    in the Wizards provider.
19. P11 CI-fix AvailableManaPool skip calls: check they still cover the merged cast sites.
20. P20 duel W3 deferral, and P16/P15 EE duel byte-identity: verify at the first duel smoke.
21. rerere: this tree recorded a resolution for every conflict. The P14 TurnSolver.cpp record is BAD (it drops the
    Chant/P20/P14 post-passes; see the P14 REPAIR note). Forget it before reusing rerere on that conflict.
22. W3-OFF-style landed-branch macros (OffTurnLanded.h flips) apply only when W3 merges; that is not part of this
    pre-merge.
- Audit 2 (premerge_audit.py, threshold 2, P14 -> P19): every flag is an intended reshape (enum/kNames/assert renames, key renumbers, closing-paren moves, P14 edef, P18 bits 50->53, the d->cd fix); no lost content.

## First compile (2026-12-25, agent "premerge-compile")

Branch wip/ctl-premerge; commits on top of 67cd97047, in order:
- 50cfcab57 **Item 1 (PermAbilityMode overflow):** the only uint64 mode mask was BpAvailablePermAbilityModes (21 bit-sets)
  and its one consumer, TurnSolver::PrePlanAvailabilityKeys. Now `PermModeBits` (two uint64 words, `Set(mode)`), the
  consumer walks word 0 then word 1 (same ascending order; mode 0 still masked off). static_assert `< 128`. No mode
  renumbered. BpActivationKey stores the mode in 8 bits (fine to 255); no other mask stores mode bits (checked every
  `<< static_cast<int>(...mode...)`). **Item 5:** ReanimateGyPin (P7) AND TypedDestroyGyPin (P1a) deleted -- both dead
  since P5's `a.tutor_target` apply_one; the AIEngine "lockstep with ReanimateGyPin" comment updated.
- cb8ce7cd2 coordinator request: cherry-pick of w1-3 4d5a56779 (flashback-copy prefix fold per pin class). Conflict with
  P1a/P7's GyCopyRun::pin, resolved by COMPOSING: runs still key on (name, P1a/P7 pin); W1-3's `cls` (pin class by
  GyCastPackageTarget: Ambition package / Creeping Renaissance type) applies within each run. The two pin families are
  disjoint card sets (GyCastPackageTarget returns only revpkg packages and chosen-type pins), so each card gets exactly
  its own branch's behaviour.
- a3c2f3ea0 **Item 2 (sizes, MEASURED with a GCC 13 syntax-only probe of the integrated headers):** Player 224 (W1-2 +
  W1-3 ints both fit the tail), GameState 2000, Permanent 344 (both asserts), StackEntry 424 (DuelWire, GCC), Plan 872
  (kPlanDomAssertedSize unchanged). MSVC layouts are not measured locally: Windows CI is the check. **Item 4:**
  StackEntry::modal is on the duel wire (`"modal": [mask, tgt0..tgt5]`, sent when non-empty; modes and targets are
  announced at cast -- public, so ClearPrivateStackRiders leaves it). **Item 3 (FcDiagMembers.inc):** no generator was
  ever committed (6e1a5fa2b added the file by hand). Rule recovered from that tree: every GameState / Player data
  member except `players` and C arrays (bit-fields and containers included). Appended the merged members:
  turn_player_locks, flashback_grants, deck_has_player_auras, scripted_doth_put_ext, aura_host_links,
  deck_has_attack_alone, deck_ctl_layers, deck_act_statics; Player::emblem_draw_life_loss. **Left as feature/control-mode
  has them (base-era omissions, flagged for the integrator):** duel_hex_search, duel_fc_hex (per-process lookahead
  state -- probably right to omit), deck_has_etb_doubler, scripted_suspend_burn_targets / _cursor. Helper:
  build/scratch/pmc/fcd_members.py (lists struct members vs the .inc).
- Item 6 (PushFreeCast argument order): every caller audited by parsing the arguments -- all 10-arg calls pass
  `ModalPlan, bool, int scry_pin, bool cast_copy` in order; 6-arg calls end at tutor_target. No change needed.
- cb2a76e3e **GCC-only test defects (MSVC accepted them, so the branches' Windows CI passed):** doctest `CHECK(x)`
  forwards `x` as `bool&`, which GCC cannot bind to a bit-field: test_ctl_p14.cpp (3x deck_has_player_auras) and
  test_ctl_p15.cpp (coated_artifact_eot) now `static_cast<bool>(...)`. No other CHECK names a new bit-field.
  **Wiring owed (notes items 8-11) closed in the same commit:**
  - 8: DestroyAllTogether passes `may_regenerate = !cant_regenerate` into DestroyRemoveTogether. OWED (duel): the
    channel's Destroy message does not carry the flag; the owner's DoDestroy must honour it when W3 routes destroy-all.
  - 9: kModalRegenerateWired = true; ModalGrantRegenShield(bf_index) -> GrantRegenShield(card number). Dawn Charm's
    oracle bracket updated (no longer a provisional deferral). In the duel the mode resolves in the active state on the
    projection number, the same shape as P9's own regen answers (OpponentResponses GrantRegenShield(g, kProjBase+num)).
  - 10: ONE copy of Farewell's exile bodies: P2's ResolveExileAllModes. P4's ModalExileAllOfType /
    ModalExileAllGraveyards delegate one mode at a time (printed order kept). The predicates were identical
    (DestroyAllMatches == P4's inline tests).
  - 11: P4 ModalOptions sets `o.cast_def = d` (P11's DropLockedCasts drops modal casts while cast-locked).
- f7fb72252 / a0f9d4bd9 / 4b6dd4a90 / 3a72aa347: wip/ctl-w1's fixes for the base's 12 failing unit tests (c98c927db..
  3174e7653), picked cleanly. NOTE 4b6dd4a90 (a25c73517) is not test-only: it also prices AppendRaggaInstanceVariants'
  clones past 4,096 per list (a budget price; inert at b0) -- the seat-B Wizards vs Stompy memory blowup fix.

Syntax pass (GCC 13 -fsyntax-only, all 77 .cpp files the merge touched; tests with the mtg-test PCH headers forced, as the
real build does): all clean after the commits above. (Without the forced PCH, test_ctl_w1_2 / test_ctl_w1_4_perm fail on
DamageReflection.h / DamageEvents.h include order -- an artifact of the check, not a defect: the PCH puts SpellEffects.h
first. Worth a real include fix some day.)
- 2ae88fdb5 coordinator request: wip/ctl-p7 53670e280 (test-only: the P7 both-worlds helper gives the executor a real
  stack resolver), picked cleanly before burst pm1 started.

## No-greedy closures (wip/ctl-nogreedy)

Branch wip/ctl-nogreedy (pushed), base 2ae88fdb5, worktree .claude/worktrees/ctl-nogreedy. WRITTEN WITHOUT A BUILD (CPU
booked): every identifier was checked against its declaration, but the first compile is the integrator's. Cherry-pick in
order; each commit is self-contained:
- 5c7955b5a **P1b** (fix-up 13a, part b): the combat destroy axis now fans plans the Harbinger dig / Contaminator
  proliferate axes already pinned (the product; `CombatDestroyPinWith(carried, r)` keeps their halves). Menu unchanged
  (provider-ordered CombatDestroyMenu, as on every destroy route). Test "P1b no-greedy: ... the product".
- ca12c3dbc **P17** (fix-up 14): the Well X cap was a REPRESENTATION cut (one ordinal holds rank <= 127 / 255), not a
  search cut, so a price alone could not fix it. A Well menu wider than 128 is now decided as base-128 digits
  (`P17WellXDecide`, `WellXDigits`), each an ordinary upkeep-axis ordinal the boundary fan learns and pays for per
  crossing; `P17UpkeepDecisionBound` counts the digits. Menus of <= 128 entries (any library under 128 cards) are one
  ordinal exactly as before: byte-identical. **kDothPinMaxOrd: NOT a gate any more** (P17's scripted_doth_put_ext
  carries ordinals past the fourth; BoundaryFan fans when the bound exceeds the cover). Test "P17 no-greedy: a Well X
  menu past 128 ...".
- 004769440 **P17 / Misfortunes** (fix-up 14): "search and find nothing" (CR 701.19b) is the menu's last entry
  (`CursePutFailToFind()`, a sentinel never equal to a card name), after the provider's ordering, so entry 0 is
  unchanged; a library with no eligible Curse now has a real decline-vs-shuffle choice. P14 tests updated (menu 3 -> 4,
  boundary pins 3 -> 4). Human play keeps -1 = decline (no prompt entry for the fail-to-find). Test "P17 no-greedy:
  Curse of Misfortunes can search and find nothing" (in test_ctl_p14.cpp, where the Misfortunes helpers live).
- 544ecfce5 **P18** (fix-up 13b, Chandra): every later madness trigger of Chandra -2's wheel is crossed into the action as
  `TapDiscardPin::mad_extra` ("|"-joined "<choice>,<arm>,<target>,<name>"; encoded only when non-empty, so every
  existing pin string is byte-identical) and consumed by name in queue order (`ResolvePendingMadness`'s new defaulted
  `MadnessExtraPins* extra`). Later casts' mana joins madness_mv. Priced: ChargeDecisionUnits per extra variant.
  Disclosed: MadnessCoverInvalidAt checks only the first pin's convoke cover (a later unpayable cover resolves as a
  decline). Tests "P18 no-greedy: ..." x3. P18 doc deferral 8 marked closed.
- c22379553 **P9 wiring** (item 4, a rules fix): Pillage's `destroy_target_no_regenerate` (documented "inert until P9")
  now reaches DestroyRemoveTogether as may_regenerate = false. Test "P9 wiring: Pillage ...".

**Left (needs a new plan -> state pin; design and the full site list in logs/control-decks/nogreedy-handoff.md):**
- P1b fix-up 13a part a: the SECOND combat destroy trigger in one combat still takes the provider's front (the int32
  combat pin has no free bits: dig 0-11, destroy 12-15, proliferate 16-30).
- P18 fix-up 13b part 2: Monument's mode at the CLEANUP discard is still the provider default. Not in the checkpoint's
  open USER questions (the P18 doc's Q2 asks it; the no-greedy rule settles it). The two can share one new int.
- Rules gaps found: Jaya's "can't be regenerated this turn" (`ab.no_regen`, needs a Permanent bit); Terror's no-regen
  param is read by no resolver (conjure-only, inert). Pre-existing caps acting as gates, outside this brief: Defense of
  the Heart put menu 128 ranks; Harbinger kCombatDigProductCap 27; scripted_discard_choice pins only the first cleanup
  shed. P9 USER question unchanged (duel "never a second shield" prune).
- Item 4 otherwise: P2's DestroyAllTogether -> may_regenerate and P4/P9 Dawn Charm were closed by the compile agent
  (fix-up 8, 9); P4's residual random-reveal free-cast ModalDefaultPlan (P5 note) is not a P1b/P2/P9 item.

**Cherry-pick conflict notes** (wip/ctl-premerge had no commits past 2ae88fdb5 when this was written): hunks are in
TurnSolver.cpp (the "SEARCHED COMBAT DESTROY TRIGGER" fan's skip list; the Chandra `wheel_discard_hand_draw` loyalty
branch in CollectActions), SpellEffects.h (the ResolvePendingMadness forward declaration ~line 1030 and its definition;
P17UpkeepDecisionBound, P17AxisDecide/P17SanitizedOrder neighbourhood, P17ResolveWellTriggers; UpkeepCursePutMenu /
PerformUpkeepCursePuts; ResolveDestroyTargetSpec's destroy call; TapDiscardPin encode/decode and the wheel branch of
ApplyLoyaltyAbility), CardDatabase.h (one param comment), cards.json (Misfortunes, Chandra Ablaze, Pillage brackets),
docs/design/control-decks-p18.md, tests p1a/p1b/p14/p17/p18. If the compile fixes touched those regions, resolve by
keeping both (none of these commits renames anything). No sizeof change in any commit.
- ed7473bd2 kicker census 6 -> 7: P1a's census comment named Shattering Pulse as sixth; P11's Orim's Chant is a seventh.
- **pm1 result (tree 2ae88fdb5): COMPILED (GCC 13 Release, 606/606). Unit 5474/5477 pass.** Failures: kicker census
  (fixed in ed7473bd2), test_ctl_p11.cpp:232 (land drop missing for an unlocked player) and test_ctl_w1_2.cpp:352 (PG5
  deathtouch equip host set) -- both open, see logs/control-decks/premerge-compile-handoff.md.
- e869c4072 coordinator pick wip/ctl-p11 3dbb8f1e6 (P11 CI fix, test-only: land drop read off the plan menu; Orim's
  Chant in the kicker census). Census conflict with ed7473bd2 resolved to 7 (Shattering Pulse 6th, Orim's Chant 7th).

### Part 2 (2026-12-25, agent "nogreedy-2"): new pin field, gates to prices, Jaya / Terror
Same branch (wip/ctl-nogreedy, pushed), on top of c22379553. WRITTEN WITHOUT A BUILD (CPU booked); every identifier
checked against its declaration by grep; the first compile is the integrator's. Cherry-pick IN ORDER: b72ba4e2e calls
aa61295a2's `TriggerExtFanAdmit`; a3daa12e5 is independent of both.
- aa61295a2 **P1b + P18**: new plan -> state pin `Plan::trigger_ext_choice` / `GameState::scripted_trigger_ext` (int32,
  -1 = none). Bits 0-15 = destroy ordinals 1..4 (4 bits each, rank+1; ordinal 0 stays in the combat pin, so up to FIVE
  destroy triggers per combat are pinned); bits 16-30 = 3 bits per Monument slot (5 slots; 0 = unpinned, else
  1+2*r0+r1: the RANKS of the cleanup discard's first and second Monument triggers among the modes still unchosen,
  `MonumentModeOfRank`, so a pin can never strand). Spent at end of combat (destroy half, `SpendCombatDigPin`) and at
  the cleanup (Monument half, `MonumentCleanupPinScope` in CleanupStep and SimulateEndAndStartNextTurn), cleared at
  both turn starts. Fans: destroy = odometer over (1+n_ext) ordinals, base tuple skipped, variants past the old count
  priced; Monument = every materialised plan x every slot field, all priced (`TriggerExtFanAdmit`: one decision unit
  per clone, and past kInstanceFanFreeClones only while the budget lasts; never read at an unlimited budget). Every
  site: dominance fold (Dominance.h tag 0x7E1C0E0000000, value-gated), BuildDedupKey (unconditional, value-gated -- NOT
  in the MTG_DEDUP_KEY_COMBAT_PINS array, since the Monument half is not a combat pin), plan key / equality / census /
  dump / json / diff, the 11 base-plan skip lists, CarriesPostApplyPin / RecordReSolveRealized, WritePostApplyStatePins
  (write-when-set, both worlds), DuelRunner ClearPrivatePins, FcDiagMembers.inc. **Sizes: GameState PREMERGE-SIZE 2000
  (the int lands in the struct tail pad, computed), Plan PREMERGE-SIZE 872 (fills the 4-byte hole after dig_choice,
  computed) -- re-measure at the first compile.** The executor's searched-discard trial installs an EMPTY Monument scope
  so a trial playout cannot spend the real cleanup's ranks. Tests: P1b x4, P18 x4 (+ seam `GeCleanupStep`).
- b72ba4e2e **three gates -> prices / digits**: (a) Defense of the Heart put menu no longer cut at 128 entries:
  base-128 digits over consecutive boundary-fan ordinals (`DothUpkeepPutList` now takes the cursor and advances it;
  `DothPutMenuBound` feeds `UpkeepSacTutorsOnBattlefield`; `SacTutorPutOptions` drops its 128 break). (b) Harbinger dig
  product is the full width^ordinals; the first old-cap codes are byte-identical, the rest priced. (c) Cleanup discard
  pin is MULTI-DIGIT in the same int (radix 128: bits 0-6 first shed = the old value, bits 7-27 up to three later
  sheds, bits 28-29 their count); executor `ChooseDiscard` consumes digit 0 and shifts, `CleanupStep` drops unreached
  digits after a shed (`AIEngine::EndCleanupDiscard`), rollout `CleanupDiscardShed` re-asks the candidates per pinned
  later shed. Fan crosses later digits (L = min(hand_now - 7, 3)) priced. Disclosed: a 5th+ shed stays unpinned; the
  fan sizes L from the hand NOW (one card of slack), so a mid-turn flood is pinned only from the re-solve that sees it.
  `MTG_DISCARD_SHED_VERIFY` skips pins with later digits (the loop reference cannot express them). Tests: P17 (DotH
  digits), P1b (Harbinger 124 variants), P18 x3 (pack/shift, lockstep, no leak) + seams `SetDiscardPin`/`DiscardPin`.
- a3daa12e5 **P9 rules**: Jaya's `no_regen` -> new `Permanent::cant_regen_this_turn` (26th bit of the run after
  monument_b2, inside the fourth byte: **sizeof(Permanent) 344 unchanged, computed**), set when the damage is dealt,
  read by `RegenShieldUp` (`RegenerationBlockedFor`) and ctrlblock's paid regeneration, cleared at all five cleanup
  sites, folded set-gated at every RegenShields fold site + DuelWire. Terror: `destroy_target_no_regenerate: true` in
  its params; Garth's Terror copy destroys through `DestroyNumbersTogether(..., may_regenerate)` (new defaulted param;
  the defaulted declaration moved above ApplyGarthActivate) instead of a hand-rolled erase. Tests: P9 x4.

**Goldfish play that moves:** item 1 only for decks holding 2+ combat destroy sources (Trygon Predator / Deus of
Calamity / Sword of Sinew and Steel) or a Monument to Endurance (control decks); (a) only Creature Giving-style DotH
decks whose put menu exceeds 128 entries (a library with 6+ distinct creature names at 3 puts); (b) Beasts (Harbinger)
whenever width^ordinals > 27; (c) no shipped deck (the axis needs CleanupDiscardSearchWidth() > 1, i.e. Treasure Hunt
with MTG_TH_DISCARD_WIDTH set); P9: no goldfish deck (no regeneration is offered vs the passive opponent; Terror is
never enumerated). Duel play moves wherever Jaya hits a regenerator.

**Flags for the integrator / parent (outside this brief):** Elder Gargaroth's `attack_choose_mode` axis has its own
product cap of 27 (same gate shape as the Harbinger's); interchangeable Monuments are not folded (an identity fold is
owed); the lazy clone blocks are not crossed by the Monument fan; the cleanup-discard axis exists only for Treasure
Hunt under an env var, so every other deck's multi-card cleanup is the ranked default inside the window (the rollout's
`discard_width > 1` gate) -- a wider no-greedy item than "the first shed only"; `scripts/audit_viewer_decisions.py`
still calls `destroy_target_no_regenerate` inert until P9 (a doc string).

**Cherry-pick conflict notes:** hunks in TurnSolver.cpp (the combat destroy fan, a new Monument fan block before the
LEGEND-KEEP TURN FAN, the 11 skip lists, the cleanup discard fan, the Harbinger loop, SimulateEndAndStartNextTurn's
cleanup, the turn-start clear, FungibilityKey / PermIsPlainForFold / FoldPhysicalCards / Fold), SpellEffects.h (trigger
ext helpers after ProlifPinShift, the Monument helpers after TakeMonumentPinnedMode, the discard pin helpers before
"The WHOLE cleanup", CleanupDiscardShed, DothUpkeepPutList / DothPutMenuBound, the P9 block's RegenShieldUp,
ResolveTapDiscardEffect, the Garth Terror branch, DestroyNumbersTogether's declarations), GameEngine.cpp (CleanupStep),
AIEngine.cpp/.h, Combat.cpp, Blocking.cpp, Dominance.h, DecisionProviders.cpp, ManaPayment.cpp, DuelRunner.cpp,
DuelWire.cpp, FcDiagMembers.inc, Permanent.h, GameState.h, TurnSolver.h, cards.json (Trygon / Deus / Sword / Harbinger /
Jaya / Terror brackets, Terror params), docs/design/control-decks-p18.md, tests p1b / p9 / p17 / p18, mtg_test_seam.h.
Resolve by keeping both; nothing is renamed except `kCombatDigProductCap` -> `kCombatDigProductFree` (local constexpr)
and CleanupDiscardShed's `pinned_first` parameter -> `pin` (same position, same type).
