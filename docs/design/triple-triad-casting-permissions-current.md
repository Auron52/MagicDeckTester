## Next combat declaration implementation — 2026-12-12 19:28 UTC

The four-file combat-defender-primitive-v1 scratch is preserved in tracked WIP patch/JSON, unadopted and unbuilt while V43 remains frozen. It owns physical attacker/head declarations, validates once before triggers, captures source Card and annihilator/exile counts, then applies exact-head effects even when the source leaves. Captured head domains are checked before indexing/mutation. Head2 exile preserves origin; head-scoped annihilator and fairness preserve the other head, snapshot victims and repair physical attacker indices after callbacks. Simultaneous sacrifice/APNAP delivery remains open; preselection alone does not make sequential callbacks simultaneous.

Full integration must use a shared complete declaration node in BOTH actual and forecast combat, not an actual-only chooser plus forecast front(). It may avoid a capped packed Plan axis only if forecasts themselves score every permitted current declaration through the exact remaining suffix. Carry an explicit combat position: pre-regular additional combat, regular combat, or post-main2 additional combat. Titan's existing additional=true suffix assumes a later regular combat and M2 and cannot be reused for post-M2 extras. Carry the authoritative current turn_depth: SimulateToEnd derives it per turn after override/extra-round refund, and its pre-main solve frame has unwound before combat; an outer greedywindow depth is not authoritative there. Full-line/root hosts also need their correct owned context. InRolloutPlayout includes searched turns and is not a depth-zero certificate. Budget cuts must bind existing incompleteness and must not publish incomplete no-win results. Human/unpruned retain both heads; physical source and declaring-head labels/replay must remain explicit. Root bounded map receipts d1449b/5d1d1e/eed45d/7196f7/cd8814.

## Exact additional-cost survival map (unimplemented) — 2026-12-12 14:12 UTC

Presence-only draft remains separately archived and reviewed; no hard reservation is adopted. A Walk-only exact three-Island set can preserve established legacy Crop/Natural Order remap/fallback/Human semantics rather than pretending promotion hints identify their eventual sacrifices. Root read-only map found:

- ManaPayment PayContextDigest (~20618) feeds RefinePayment keys, but tier1 SpellEffects.cpp ManaCacheKey (~6548)/mc_shape (~7479) needs protected physical descriptors or a narrow nonempty-set bypass; digest alone is insufficient.
- TurnSolver paymemo::Ctx Capture/Same (~12200), AuraHoldProbe (~12421), UoTreeCtxSig (~15094) need reservation content or bypass. Deferred Oracle frontiers outlive cast TLS: Hook (~ManaOracle.h134), capture (~MP17720), FrontierRec/FrontKey (~MO4268/4294), table restore (~5456), PayTableCtx equality/hash/capture (~4630/4701/5481) must own and restore the exact context, even if refinement memo hits are bypassed.
- Guard destructive selection and replay: IsSacPayFodder, PaySacSpendableNow, OnDemandSacCrackableNow/SupplyNow, subtype-land sacrifice, actual ApplySacForMana, MP TapSourceIntoFloat pay-sac marking/CommitPaySacSacrifices, actual backtracking worker/selection (SpellEffects.cpp4340/5338), Oracle BuildSources and manual/replay MP19672/19705/19889/19897. Ordinary nondestructive taps must remain legal. Last depletion-counter tap only schedules later SBA and must not be blanket forbidden.
- Existing PaySacVictim/Spare scopes protect only outlet fodder; PlanSourceReserveScope is a soft hold, skips tapped/>64 and blocks tapping, so none proves hard cost survival. Lake destructive path is visible but no actual selected Walk bill forcing that crack has been demonstrated. Lotus Bloom + Thalia + stale Island pin is the concrete preflight counterexample; no Generator Servant automatic-payer claim.

Scratch AdditionalCostReserve.h exists only under PRIMARY scratch, with no adopted/wired guards, cache changes or runtime evidence. General remaining-cost/event-time-LKI/APNAP/deferred event closure remains open.

# Triple Triad and One with the Multiverse: current implementation contract

V4 sole integrator, 2026-12-12. Coin is parked at the user's explicit request; Triple is active now. These are current read-only research findings against f19b923741, not implementation or test claims. Root researched Triple Triad; v5 researched One with the Multiverse using fresh Scryfall Oracle/rulings. Prior scratch packages are not an overwrite recipe.

## Shared casting seam

Use the complete ordinary cast-variant emitter for hand, library top and an exact authorized exile source. A free permission replaces the base mana cost, preserves optional/mandatory additional costs and taxes, requires printed-mana X=0, and excludes another alternative cost. Adventure/prototype characteristics choices remain legal when appropriate. Generate free candidates before paid affordability pruning; cloning only surviving paid candidates loses unaffordable free casts. Never zero the final assembled bill. Both actual hosts, records, continuation scripts, signatures, copy folds and viewer tokens must carry the physical source and the selected permission.

A top card moves to the stack before paying costs. Keep the next top hidden until announcement completes (CR401.5). The current paid-top host leaves the source in the library during payment; this must be corrected coherently. Existing v6 drafts explicitly leave universal cost certificates, rollback, APNAP and LKI seams open; do not apply them wholesale or equate their helper fixtures to admission. Preserve the tested Athreos PayNoEvents correction through any port.

## One with the Multiverse

Live Oracle: {6}{U}{U}, Enchantment, MV8. Existing parsed fields already describe private look, play lands/cast spells from top and free_hand_or_top_cast_once_own_turn. Permanent.multiverse_free_cast_used, reset helpers and used-bit keys are already present. Missing: actual physical permission rider, complete free variant/cost host and card entry. Each physical copy grants one use per own turn, spent by a successful cast even if countered; failure does not consume it. Control/phasing retain use; a new battlefield object resets it. Permission source may leave as a cost after legal announcement. Do not require it still live afterward or spend a global free-cast bank. Staged pseudo-hand cards are not hand.

Ordinary timing and land quotas apply. Free printed X=0 does not erase an independent additional life-cost X (Deluge). Viewer must offer paid/free and which permission copy as existing main-phase subchoices, including normal target/kicker/mode choices. All copies must be visible as images. Current source already supports changed-top continuation; include newly available free source permissions too.

Primary corroboration: [Wizards Brothers' War release notes](https://media.wizards.com/2022/downloads/BRO_Release_Notes/EN_MTGBRO_ReleaseNotes_20221014_2Bg2YEfIsE.pdf), [Wizards CR401.5 update](https://magic.wizards.com/en/news/announcements/outlaws-of-thunder-junction-update-bulletin).

## Triple Triad

Live Oracle: {3}{R}{R}{R}, compulsory controller-upkeep trigger. Each player exiles their top. Own card always eligible; each opposing card independently only if its MV is strictly lower than the controller's exiled card. No own top means no foreign permissions, but opponents still exile their available tops. Empty libraries do not lose merely for this exile. Permissions expire EOT while cards remain exiled. Normal timing/drop quota and additional costs apply; no immediate forced free cast.

Queue an existing Triggered stack entry per eligible physical source at beginning of upkeep, snapshotting sources once. Triggers survive source departure. Use one shared resolver in both worlds. Do not use opponentdeck::TakeFromTop, which marks empty as decked. Store exact per-card permission {caster, original owner/head, physicalID, expiryTurnSeq, manaCostWaived}; exile has unique card identity. Add one explicit source adapter, never global Yusri/Archangel charges.

Priority is a repeated owned sequence: instant/tutor/ordered Congregation/held fetch/untapper/pass before each pending trigger, with live menus after every response. UpkeepTutorOptions already supplies ordered packages. Existing CastUpkeepTutor drains the entire stack and crosses a mana boundary; cannot reuse unchanged above pending Triad. Resolve only entries above the saved pending depth, return priority, keep mana until actual step boundary. A single scalar boundary pin cannot express repeated responses. Search generation must be lazy and budget-priced; viewer needs visible priority/pass. A newly exiled instant can respond before another pending copy; sorceries/lands wait for main phase.

Primary corroboration: [Wizards FINAL FANTASY release notes](https://magic.wizards.com/en/news/feature/final-fantasy-release-notes).

## Foreign ownership and head two

Keep owner_index as existing player/team0 or1; never index players[2]. Add explicit foreign physical origin/head metadata carried card→permission→stack→permanent→zones, plus opponent2_graveyard. Shared zone adapter maps head0 to players[0], head1 to players[1], head2 to opponent2 hand/library/graveyard and its existing shuffle ordinal/salt. Both opposing heads still use team/player1 for life/controller operations. Current EnterBattlefield assigns owner=controller and MoveToGraveyard routes several destinations by controller; migrate both plus the rollout mirrors.

Physical opponent IDs100000/110000 are genuine cards; a token counter can reach those bands too. Central bare-card token predicate must use explicit origin metadata while retaining legacy token rules; use Permanent.is_token at battlefield sites. Migrate bare-card readers SpellEffects PerformGraveyardShuffle, DescendedThisTurn, GyReanimateEligible; battlefield readers SelfSacHasDeathPayoff, TurnSolver PutWindowNumbers/CastPutACardPermanent/NoteArming. Preserve actual owner==controller checks. ManaPayment>=100000 is opponent-source detection, not a token test.

Dominance currently assumes head-two land-only and folds only library size/ordinal plus handIDs. Add gated exact ordered-content folding and head-two graveyard/permissions; staged folds currently use only name+expiry and must include origin/free/physical permission identity. Cover hand canonicalization and copy folding too.

## Required actual verification

Both hosts and production menus: paid/free hand/top/exile, two permission copies, source sacrificed as cost, failed announcement, control/phasing/blink/extra turn reset, additional mana/life costs and Emperion denial, printed X0/prototype/Adventure. Triad strict-less/equal/land0, empty own, both heads, two pending triggers with tutor/fetch between, mana retained across response, departed source, actual Emrakul cast trigger/extra turn, foreign ownership on death/bounce/land, expiry retaining exile, viewer and same-main changed-source continuation. Fresh builds and focused/routine/full tests remain required; no card-entry or simulation claim follows from this contract.
