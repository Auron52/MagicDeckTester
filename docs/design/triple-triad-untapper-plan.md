# Arbor Elf / Voyaging Satyr: source-aware untapper implementation proposal

Read-only draft for root integration. Source inspected: `.claude/worktrees/triple-triad-codex`; no repository source edits, builds or simulations performed. This document is a design artifact, not an apply-ready patch. Root remains the sole integrator.

Live Scryfall checked 2026-12-10:
- Arbor Elf, {G}: `{T}: Untap target Forest.` https://scryfall.com/card/a25/160/arbor-elf
- Voyaging Satyr, {1}{G}: `{T}: Untap target land.` https://scryfall.com/card/cn2/195/voyaging-satyr

## Required result and representation

Use the existing `untap_target_land` boolean as the shared source discriminator. Set it for Arbor Elf as well as Satyr. Keep Arbor's `mana_requires_land_subtype = "Forest"`; remove that restriction from Satyr. Empty restriction means any land, not a non-untapper. Central predicate:

```cpp
inline bool IsUntapLandManaSource(const CardDefinition& d)
{
    // Retain compatibility with definitions not yet converted to the explicit flag.
    return d.params.untap_target_land || !d.params.mana_requires_land_subtype.empty();
}
```

Do not infer the source from `deck_has_land_aura`, the existence of an Aura, or a nonempty subtype restriction. Retaining a `produces: ["G"]` legacy HAND-estimate hint is possible, as for fetchlands, but it must never be a battlefield mana ability: every actual/projection consumer below must dispatch to full profiles BEFORE its printed-produces path. Removing the hint also requires checking hand-source/fixing policy changes. Do not let an empty `produces` fall through to an implicit `{C}` source.

Add `UntapLandTargetLegalFor(s, target, controller, source_def)` alongside the existing general `UntapLandTargetLegal`. It requires:
1. the existing live land/shroud/opponent-hexproof legality;
2. empty restriction OR `LandHasSubtypeNow(s, target, required_subtype)`.

Literal activation may target either player's land and may target an untapped land. Automatic mana profiles require a land controlled by the untapper's controller: one cannot activate an opposing land's mana abilities. Do not use printed `qd->card.m_subtypes`; Island replacement and current subtype changes matter.

A profile is one COMPLETE next land tap, not an Aura bonus:

```cpp
struct UntapLandProfile
{
    int host_number = 0;                 // physical permanent identity; resolve anew before mutation
    LandManaMode mode;                   // shared land-mode recipe, including its legal face/cost
    ManaPool output;                     // base + attached Auras + applicable global/Lens bonuses
    ManaRestriction restriction;         // output provenance/spending restrictions, not the untapper's
    bool state_preserving = false;       // no host cost/counters/life/energy/sacrifice/tap-trigger mutation
};
struct UntapLandHosts
{
    std::vector<UntapLandProfile> profiles;
};
```

`LandManaMode`/`ManaRestriction` above are proposed descriptors, not existing types. Factor the existing ordinary land mode logic into a shared visitor used by both the regular land payer and the untapper profile builder. Do not create another whitelist of land names or silently omit unsupported modes. Free basic/shock/triome modes are the small common case; costed/conversion/restricted modes retain their existing activation machinery through the recipe.

Do NOT call `HumanPreTapOfferFor` directly to obtain profiles. That UI offer rejects tapped lands, restricted mana, and currently unfed modes. A tapped host can be untapped, restricted mana can legally pay the appropriate bill, and another source may provide a feed later. Factor the underlying mode enumeration, with readiness/feed-affordability separate from intrinsic modes. The existing `HumanPreTapOffer::Route` and `ApplyPreTapImpl` show the available routes.

For each controlled target passing source-specific legality, enumerate every actual battlefield mana mode, even when it has no Aura and even when the land is tapped. Use live `EffectiveProducesFor(..., &host)` and the real mode amount/bundle behavior. A normal dual has two ALTERNATIVE one-unit profiles; a Karoo's `{U}{R}` is ONE bundled profile. Auras add their own output to EACH applicable base mode. Per-Aura any-color choices remain independent `wild` units in projection; exact commitment resolves their colors with the existing positional choices/payment allocator. Snow belongs to the land/Aura ability that produced the units, not Arbor/Satyr's printed card.

A fetchland's hand-fixing `produces` proxy gives NO profile on the battlefield (`EffectiveProducesFor` already removes it). A Wild Growth on a fetchland cannot create a mana ability; do not create an Aura-only profile. An islandized fetchland DOES have the replacement `{T}: Add {U}` and can have a profile. Check the replacement effect before rejecting a printed fetch.

No fixed scan/class cap. Iterate the battlefield directly; own profiles in a vector. Keep every legal host/mode initially. Cross-host output dominance is not generally sound when costs, restrictions, counters, snow, untap/tap triggers or life differ. An optional later exact fold must prove the whole transition equivalent, not only compare the `ManaPool` componentwise. Viewer targets are never folded by output.

Examples the shared visitor must return:
- Arbor + tapped bare Breeding Pool: `{G}` OR `{U}`.
- Arbor + tapped bare Jetmir's Garden: `{R}` OR `{G}` OR `{W}`.
- Arbor + Sacred Foundry alone: no automatic profile and no literal target.
- Satyr + Sacred Foundry alone: `{R}` OR `{W}`.
- Satyr + Sacred Foundry/Overgrowth: `{R}{G}{G}` OR `{W}{G}{G}`, never `{G}{G}{G}`.
- Satyr + only a held fetch, even enchanted: literal target exists, automatic mana output zero.

## Replace the existing bounded/raw memo safely

`SpellEffects.h:38968..39148` currently has `kMax=8`, a separate `kHostScan=16`, Aura-only selection and raw `memcpy` storage. Replace all of that selection with the full-profile visitor. Remove the trivially-copyable assertion.

Keep the existing memo *eligibility* limits if useful: `LandAuraMemo::kMax=48` and `kHostSlots=2` merely decide whether an answer is cached, and already fall back to the uncached answer. They are not legal-choice caps. Replace `hosts_raw` with ownership-aware storage, for example:

```cpp
std::array<std::optional<UntapLandHosts>, kHostSlots> hosts;
```

Read/write with normal copy/move assignment. `LandAuraMemoScope` initializes only its used slots/indices; its destructor destroys any vectors. No placement-lifetime tricks, `memcpy`, or borrowed references to vector-owned storage. Profile host identities are numbers; do not keep raw host pointers across real tap/trigger operations that may reallocate `battlefield`.

The existing scope may remain unbound for `!deck_has_land_aura` as a performance decision ONLY if every untapper query falls back to uncached full profiles. `UntapLandSourceDef` and actual output queries must lose their `deck_has_land_aura` early-out. The cache is valid only over the const board it already promises. Never reuse one cached profile list after a cost consumes host counters or a new Aura/type effect resolves.

## Consumers that must migrate together

1. **SpellEffects.h:38458 `ManaSubtypeGateLive`.** Use the new discriminator and source-aware live target scan. Separate literal target existence from automatic mana profile existence: a fetch is a legal Satyr target but supplies no mana. A target with shroud is unavailable. Automatic mana eligibility is separate from the literal rules ability.
2. **SpellEffects.h:38978 `UntapLandSourceDef`, `UntapLandHostsOf[Uncached]`, count/add helpers.** Return full profiles without Aura or Forest-only assumptions. Rename the old `bonus` concept; do not redefine an Aura helper as full output while leaving the printed base addition alive.
3. **SpellEffects.h:39169..39218 land-Aura readers.** Land readers remain unchanged. Untappers must use dedicated full-profile helpers. Return no independent Aura contribution on the full-output path, preventing base/Aura double credit. `AnyColorLandAuras(untapper)` must not silently select host zero for a human.
4. **SpellEffects.h:39271 `PermanentManaYield`.** For an untapper, return the maximum full profile total, zero if none. This is ranking/upper-bound output; never add `ManaProducedPerTap(untapper)`.
5. **SpellEffects.h:55520 `EffectiveProducesFor` and presence readers.** A battlefield untapper reports the union of live profile mana types, not printed G. A stable immutable 64-mask color-vector table can satisfy the existing reference-return API without exposing temporary profile vectors. This union is a projection only, not permission for an exact payer to manufacture arbitrary bundles.
6. **SpellEffects.h:5637x `AddSourceToPool`.** Dispatch before `SnowTag`, life-cost checks, Aura credit and printed source branches. Add the profile projection once and return. One exact fixed-output profile can add typed output; multiple alternatives can use a safe upper bound. Preserve `{C}` capability separately from colored wildcard and preserve snow/restriction provenance. A no-profile source contributes zero.
7. **ManaPayment.cpp:9138 `BuildColorFeasibility` (and `ComputeAvailableColors`).** Dispatch before printed source masks/base-vs-Aura splitting. For each color subset S, add `max_profile(units legally spendable in S)` to `cover[S]`; add `max_profile(total)` once to total. These are necessary upper bounds, not independent realizable color picks. Include source context/restrictions. Do not sum every alternative profile as separate sources.
8. **SpellEffects.cpp:3700ff flow oracle and color-cap/source-net prepasses (~3831/3920/4055).** Derive capacity and masks from profiles. A safe relaxation has one source capacity `max total`, union colors and per-color maximum capacities. A mode whose cost/state cannot be bounded declines the PRUNING oracle and falls through to exact payment. Never return infeasible from an unsupported profile. Remove implicit C/G fallbacks for no-mode untappers.
9. **ManaPayment.cpp:~740 `TapSourceIntoFloat`, ~2480 greedy `usable`/`tap_source`, source selection/ranking.** Choose one profile that actually supplies the requested color (host zero alone is insufficient), commit its COMPLETE output and retire exactly the projected share from available. Keep the existing fallback to exhaustive payment if a greedy profile strands another pip. Profile dispatch precedes the untapper-card snow/restriction tests; those properties come from the host mode. Do not add printed G or then call the old Aura bonus credit.
10. **SpellEffects.cpp:~5330..5667 backtracker.** Add a dedicated untapper/profile branch BEFORE the generic `produces` loop. Branch every profile, producing its WHOLE output; do not cross a separately chosen printed color with a different host bonus. Preserve existing pain/restriction/feed policies through the host recipe. The generic-surplus/identical-sibling/source-cap checks must treat these profiles as their actual multi-output source, not a plain G dork.
11. **Exact/sequential/order payers.** `SubsetPayableWithFilters`, `SeqWalkFixedOrder`, ordinary apply and rollout all reach the same shared source payment logic. Their live post-Aura scratch boards rebuild profiles after attachments. Verify the exact order walk / aggregate cast-order decider do not reconstruct an untapper as `produces + aura` independently. Any optimistic prefilter may over-admit, but must not under-credit a legal profile.

### Exact commitment and side effects

For the deck's basic/shock/Garden taps, the existing extra-tap abstraction can remain cheap: consume the untapper tap, add one selected host output, preserve the host's original tapped state. This is the actual sequence:
- Host originally tapped: activate untapper, then tap host for mana; it ends tapped.
- Host originally untapped: tap host for mana, then activate untapper; it ends untapped and can still supply its ordinary independent tap.

For a mode with costs/side effects, perform the equivalent REAL host-mode recipe and literal untap, rather than copying a numeric pool. Snapshot/undo every affected field on a failed assignment. A source requiring sacrifice may disappear and cannot simply have its tapped state restored; profile legality and ordering must follow the actual sequence. Life payments must consult the live Emperion payment helper, and damage taps remain distinct from paying life. Targeted untapping is not itself a mana ability; model these automatic sequences at pre-cast priority, rather than newly claiming they occur inside CR601.2g.

The ordinary host mechanism must record its own tap: pain/Manabarbs, Grove drip, Orchard tokens, counters, storage, energy, sacrifice and snow/restrictions. Capturing only the untapper's tapped flag loses these. Suppress viewer/log events during scratch trials with `RevealLogPause`; commit real events only once. Existing payment snapshots (`PermPaySnap`) and deferred Orchard commit currently observe final tapped transitions, so a host that starts/ends untapped needs an explicit recorded host-tap recipe; final-state comparison alone misses it.

### Cache audit required by full profiles

- `LandAuraMemo`: vector ownership/current board rule above.
- `SpellEffects.cpp:6518 ManaCacheKey` plus `ManaCacheEntry` replay (~7420/7860): the old per-source descriptor/replay sees the untapper's tap, not which host mode ran. Full host color/type/attachments/restrictions must influence the key. Pure state-preserving modes can store/replay the untapper tap plus concrete produced/leftover pools if the complete profile signature is keyed. For impure modes, either store/replay the concrete host activation recipe and all effects, or bypass this cache for that payment; exact execution still runs. Merely hashing a profile and replaying the old tap list is insufficient.
- Backtracker failure memo `(tapped mask, floating)` remains sufficient only for state-preserving profile transitions. Host counters/life/energy/other mutations distinguish otherwise equal nodes: extend the key or bypass that memo for those profile-capable payments. The same restriction applies to identical-sibling folding and static per-source color-cap subtraction.
- Per-enumeration `paymemo::Scope` / SPS cross-enumeration memo use original complete board+selected actions: full-profile answers are functions of those plus payment context. No new selected action pin is needed for autonomous payer-internal profile choice. Revalidate if adding profile choices to Actions.
- Source numbering/canonical descriptor replay cannot substitute a different host when costs/effects distinguish hosts. Preserve physical host identity in recipes.

## Manual viewer activation path

The existing consumers are already present: `Action::AbilityMode::UntapLand`, `PermAbilityMode::UntapLand`, apply wrappers in `TurnSolver.cpp:88250` and `AIEngine.cpp:8135`, label (~150038), target/subchoice normalization (~152299) and bound (~64132). The missing bridge is source/target emission.

In `CollectActions`' battlefield ability loop (near the tap-fight/tap-target-pump emissions, ~56500), for `HumanPlayActive()` and a ready own untapper emit one `ActivatePermAbility / UntapLand` action PER rules-legal target. Fill source `card_name`, `def`, `sac_source_id`, target `sac_victim_id`, zero mana cost and `is_noncreature=true`; use the same source identity grouping/reservation as existing tap abilities. Do not restrict to Forests for Satyr, own lands, tapped lands, enchanted lands, or the first eight targets.

Apply source-specific legality in BOTH `CanActivatePermAbility` (~45805) and `ResolvePermAbility` (~47622). Use the source definition available at resolution, not only the target's land type. A stale pinned illegal target cleanly fails; do not silently substitute a different land. Dynamic viewer target choice must reuse the same legal set when a land enters earlier in the committed line.

For human play, choose ONE accounting policy: expose literal untap actions and keep untappers out of AUTOMATIC mana payment until the human uses them. Gate pool/presence/color/flow/greedy/backtracker/manual-pre-tap through the same automatic-source predicate. Otherwise a literal action and automatic dork use can spend the same source twice, or silently choose a target. Rollouts under `HumanPlaySuppress` retain autonomous profile payment. The present comment near the Chord X ceiling claims untappers are absent from `AvailableManaPool`, but the actual pool loop has no such exclusion; do not trust the comment.

`UntapLandActionBoundCredit` must use the target's actual next mana-mode maximum, zero for a non-mana fetch even if enchanted, and source-specific legality. Existing label and target-selection buckets can be reused; no new viewer decision bucket is necessary. Inspect `tools/play/DECISIONS.md` and add a short entry stating the actual reachable target choice.

## Subtype-based recognizers to update in the same change

Every former “nonempty mana_requires_land_subtype means untapper” test needs `IsUntapLandManaSource` so Satyr remains recognized after its incorrect Forest field is removed. Do not replace genuine FILTER uses of that string with a boolean.

- TurnSolver.cpp:13491 `IsUntapperUnlockDef` (haste/tutored hosts).
- TurnSolver.cpp:22530 virtual hand/tutored untapper in `HasteUnlockedManaOf`.
- TurnSolver.cpp:48126 same-plan Aura X ceiling; ~64166 `LandAuraBoundCredit`.
- TurnSolver.cpp:76979 held land-Aura prepayment source reserve: replace the printed subtype loop with `UntapLandTargetLegalFor(state, held_host, active, *ud)`, including empty restriction. Preserve the rule reserving an untapper whose output grows when that held Aura resolves.
- TurnSolver.cpp:~94955 ready Aura untapper scan: use common discriminator.
- ManaPayment.cpp:10004 seed-source unsupported classification: Satyr must remain unsupported by the old plain-source seed recipe until that recipe handles profiles.
- SpellEffects.cpp:7827 tap-trim eligibility: Satyr must remain excluded from the old ordinary-dork trim; profile output/host effects cannot be reconstructed as its printed G.
- GoldFishRunner.cpp:2125 deck `mana_untapper` stamp.
- DecisionProviders.cpp:35478 provider routing; use the general discriminator only where the intent is “untapper,” with the new Triple provider taking precedence.
- DecisionProviders.cpp:61597/61770/61779/61871/62202/62244/62256/62529 are Alchemist-specific Arbor role/bucket tests. Review intent individually: genuine “Arbor Elf” identity/Forest role remains Arbor-specific; general mana-untapper role must accept Satyr. Do not blindly reroute every Satyr into a named Alchemist heuristic.
- DecisionProviders.h:4317 documentation of routing; CardDatabase.h:4343..4350 comments and both cards' stale bracket statements.

The current source contains 27 references to this field outside cards.json; rerun `rg -n mana_requires_land_subtype src --glob '!cards.json'` after integration and justify every remaining subtype/nonempty test.

## Focused test drafts and completion checks

Add focused tests using real card entries and shared production/payment APIs, with all host lands tapped unless testing host-state preservation:

1. Bare Breeding Pool + Arbor: AvailableManaPool/ComputeAvailableColors/BuildColorFeasibility/flow allow U; greedy and backtracker pay U; no Aura flag required. Both actual apply worlds produce the same board. Arbor ends tapped; host remains tapped.
2. Bare Jetmir's Garden + Arbor: R/G/W legal; U/B illegal. Untapped host + Arbor pays TWO U? No: Garden has no U. A separate Breeding Pool case pays UU and ends both host and Arbor tapped, proving ordinary host capacity was not consumed twice or lost.
3. Sacred Foundry + Satyr, with and without Overgrowth: R or W; RGG/WGG with Aura; GGG fails when the only available source is Satyr and the host starts tapped. Arbor has no target/profile on the same board.
4. Current subtype: an islandized Breeding Pool is not an Arbor Forest target; Satyr taps its replacement U. Target shroud prevents either untapper. Opponent hexproof prevents a foreign target; own hexproof does not.
5. Fetch proxy: held Heath/Foothills/Misty alone gives Satyr zero mana, with/without Growth; literal Satyr untap of the fetch is legal. Arbor cannot target them without a current Forest type. An islandized fetch supplies U for Satyr. This catches Aura-only phantom mana.
6. No cap: >16 lands and >8 incomparable full-output profiles. For example, Forest hosts with three locked Sprawls distributed among W/U/R give ten equal-total, mutually incomparable output vectors. With only the untapper ready, ask each exact four-pip vector in turn and require success; the tenth cannot disappear. Viewer target count includes every legal land even for output-equivalent hosts.
7. Haste/hand/same-plan Aura: preserve existing Greaves -> untapper and Overgrowth -> Finale/GSZ cases; repeat with Satyr's empty subtype restriction and a nonbasic host. Check pending Aura and stage-1 reserve helpers do not drop Satyr.
8. Viewer: both cards emit literal actions, Arbor only current Forests, Satyr all legal lands (including opponents and untapped). A committed untap followed by manual host tap pays the spell once; no automatic green tap bypasses the target choice. Source is unavailable when summoning sick and available under haste. Illegal stale target consumes no costs.
9. Host-recipe tests: snow host funds S through a nonsnow untapper; restricted mana remains restricted; life-payment host is forbidden under Emperion while a damage tap remains legal; counter/depletion/energy use changes once and rollback restores it. An Orchard host starting/ending untapped still creates exactly one Spirit for the extra tap. These validate the generic any-land rule rather than adding silent exclusions.
10. Cache mutation pairs: same source/bill before and after a locked Sprawl color change, Aura attach, type replacement, depletion use, Emperion arrival and host ordering. Fresh/cached payer verdict, leftover, board and side effects must match. Run the existing mana-cache / payment-memo verification instruments after integration.

Existing mono-Forest decks should retain the same simple output and stable profile ordering (descending total, then battlefield/mode order), but do not declare digest identity without testing. Build/checks and all simulations remain root's work after serial source integration.
