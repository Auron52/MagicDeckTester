# P19: splice onto Arcane, the cross-card pack

Control-deck package P19 (`docs/design/control-decks-integration-plan.md` section 5). This note covers what it
models, how the search sees it, what stays the same, and what is left as a hook. Branch `wip/ctl-p19`, based on
`wip/ctl-p12` (I1 + P13 + P12). It does not hold P1 (`wip/ctl-p1a`) or W1-x.

## Rules modelled

* **CR 702.47, splice onto Arcane.** As an Arcane spell is cast, its controller may reveal any number of OTHER cards
  in hand that have splice onto Arcane, pay each one's splice cost, and add its rules text to the spell. The
  revealed cards stay in hand. A card can be spliced once per spell. Two copies of one card are two cards, so
  both can be spliced.
* **CR 601.2f.** Splice costs are additional costs. They join the raw cost before reductions
  (`EffectiveSpellCostImpl`'s `splice_extra`, via `EffectiveSpellCostSpliced`).
* **CR 702.47c.** The spell keeps the host's characteristics: name, mana value, colour and types. Triggers that read
  "cast an instant" read the host. Pyromancer Ascension's same-name counter is keyed on the host's name only.
* **CR 608.2b over host + parts.** If at least one target exists and every target is illegal at resolution, the spell
  does nothing at all (`SpliceWholeSpellFizzles`, checked in both worlds before anything resolves). Otherwise only
  the illegal parts do nothing.
* **Order of effects.** The host's text resolves first, then the spliced texts in canonical pack order. Canonical
  order is a sound identity fold for the modelled pool, because 2 damage, draw 1, and tap or untap one permanent
  commute (no part reads another's result).

## The SplicePack

`src/core/Splice.h`. A pack is a multiset of `SplicePart {name, target, mode}`:

* `target`: 0 = the opponent, -1 = self, >0 = a permanent number.
* `mode`: Psychic Puppetry only. 1 = untap, 2 = tap.

It is carried as an `InternedName` holding the canonical string `name|target|mode;...`, sorted.

* It rides `Action::splice_pack`, then `CastRiders::splice_pack` (consumed once in both cast paths), then
  `StackEntry::splice_pack`.
* One string means plan signatures, hashes, record/replay and the viewer emit all key on one field. Every site adds
  it only when it is non-empty, so no existing signature moves.

**Pack sources** (`IsPackSpliceSource`) are cards with `splice_onto_arcane` and no `ritual_floating_mana`. That
means Glacial Ray, Psychic Puppetry, Evermind and Wear Away. **Desperate Ritual is excluded**: it keeps the legacy
same-name `splice_count` route untouched (see the identity section below).

**Part kinds** (`SplicePartKindOf`):

| Kind     | Cards                | Resolution                                                        |
|----------|----------------------|-------------------------------------------------------------------|
| Damage   | Glacial Ray          | `DealPermanentAbilityDamage` with the source card's `damage`       |
| Draw     | Evermind             | `TrickDraw(n)`                                                    |
| TapUntap | Psychic Puppetry     | `ResolveTapOrUntapTarget` (float-first untap)                     |
| None     | Wear Away (on base)  | the P1 hook (below): castable, never offered as a splice part     |

## Search

All of this sits in `TurnSolver::CollectActions` post-passes, and the same code runs in executor and rollout.

* **Pack pass.** For every hand-cast variant of an Arcane host, it emits one variant per non-empty pack, sharing the
  host's hand slot. Variants are mutually exclusive, and the bare host means no splice. Building a pack:
  * Count each distinct pack-source NAME in hand. Choose 0..n copies of it, where n is the copies other than the
    host card. Identical copies are counted, never subset-enumerated, which is an identity fold.
  * Choose each chosen copy's target from that card's own target list (`SpliceTargetOptions`).
  * Take the product of these choices with an odometer.
  * Drop a pack when it is not cast-legal (reveal plus target legality) or not affordable against
    `OptimisticTurnMana`. Both checks are lossless.
  * Charge each emitted pack via `ChargeDecisionUnits` (a price). That is a no-op at unlimited budget, so nothing is
    ever unfindable.
* **Targets.**
  * Damage parts follow the card's own route. On the autonomous face-only route (`FixedBurnSearchEnabled` false) that
    is the opponent only, the same as a hard-cast Glacial Ray. Otherwise it is the full `FixedBurnCandidates` list.
  * TapUntap parts: own mana sources get UNTAP (tapped ones, or untapped live ones via float-first). Opposing untapped
    creatures get TAP. Interchangeable permanents fold to one option per (controller, name, tapped, yield).
  * An own untap's mana yield is credited to the variant's `ritual_float`. Without that credit, a line that spends
    the untapped mana would be rejected at every budget.
* **Psychic Puppetry hard cast.** One variant per TapUntap option, pinned `@pup/<target>/<mode>`, plus the unpinned
  cast (the "may" declined).
* **Pyromancer Ascension copies.** `asc_copies` is the number of copy triggers accepted.
  * When an Ascension can be live at the cast, the base variant accepts all copies and variants 0..live-1 decline
    some. Each is charged like a pack.
  * Accepted copies are appended to P12's `spell_copy_pins` in both `AIEngine::CastSpellFromHand` and `apply_one`, so
    they resolve through `PushSpellCopies` and the rollout's SPELL-COPY block.
* **Evermind** has no mana cost (CR 202.1b), so it is never cast from hand. `CardParams::no_mana_cost` is derived as
  empty `mana_cost` on a non-land. It also takes over the old Lotus Bloom / Profane Tutor suspend skip; those are the
  only other hand-reachable cards with an empty cost. `CastSpellFromHand` refuses such a cast unless it is free,
  suspended, or a copy.
* **Order walk.** The exact order walk checks the pack's reveals against the hand at the host's position: copies in
  hand, minus copies of that name cast earlier, minus the host itself when it has the same name. This is what stops
  a line that casts the second Glacial Ray before splicing it.

## Desperate Ritual identity (Dragonstorm)

* Desperate Ritual has `ritual_floating_mana > 0`, so it is not a pack source. Its legacy `splice_count` block in
  `CollectActions` runs unchanged (gated `&& !IsPackSpliceSource(def)`, which is always true for it). No Dragonstorm
  card is a pack source, so the pack pass finds none.
* Every new field defaults to empty / -1. Every signature and hash addition only applies when the field is set.
* The `no_mana_cost` skip covers exactly the two cards the suspend skip covered.
* The Puppetry pass is a def lookup per cast, and the Ascension pass needs an Ascension on the battlefield.
* The legacy predicates keyed on `splice_onto_arcane` (`SubsetHasIllegalSplice`, `BuildSpliceOdometerIndex`,
  `any_splice`) now also see the new sources, always with k = 0, which reduces to their existing behaviour.

So Dragonstorm's games should be byte-identical. The integrator confirms this with smoke at first compile.

## Hooks and gaps (disclosed)

* **P1 hook (Wear Away).** `SplicePartKindOf` returns None for Wear Away on base. With `wip/ctl-p1a`, add a
  `Destroy` kind:
  * resolution: P1's typed destroy-target resolver on `destroy_target_types` (["Artifact","Enchantment"])
  * targets: legal artifacts and enchantments, using P1's target list, folded by class
  * `SplicePartKindTargeted`: true
  The cards.json entry already carries P1a's key. Until then Wear Away can be cast through P1's route only.
* **Copy targets.** An Ascension copy keeps the original's targets. Choosing new targets for a copy is a hook: the
  same per-copy target axis P12's replicate uses (`ReplicateTargetSets`).
* **Unpinned copy count.** When the Ascension was not live at enumeration, `asc_copies = -1` accepts every copy.
* **Desperate Ritual spliced onto a different Arcane host** is not offered, because the legacy route is same-name
  only.
* **Utopia Sprawl / Wild Growth** add extra mana that the float-first tap does not model. This matches
  ApplyActivatedUntap.
* **Free cast + pack** (Maelstrom) would not pay splice costs. No such line can be built today.
* **Whole-spell fizzle in the rollout** can almost never happen, because the rollout resolves at once. Parts resolve
  before the graveyard move in the rollout and after it in the executor. For the modelled kinds the end state is the
  same.
* **Evermind in draw-engine censuses and the discard heuristic** is not handled. That is a follow-up for the Arcane
  provider.
* **Duel**: ArcaneOptions, the wire, and making reveals public are deferred to W3.

## Note for the Arcane provider: cast order

A spell carrying splices is cast BEFORE standalone casts of the cards it splices. Casting a Glacial Ray alone first
removes it from the hand it would have been revealed from. The order walk already refuses the wrong order. The
provider's cast order should rank pack hosts accordingly. P19 does not implement cast order.

## USER questions (defaults in force)

1. **One-sided Puppetry mode pin** (own permanents: untap only; opposing: tap only). This is a dominance claim.
   Default ON.
2. **An Ascension copy keeps the original's targets.** Default: keeps them, with new targets as a hook.
3. **An unpinned copy count accepts all copies.** Default: accept all.
4. **The pack price is charge-only** (ChargeDecisionUnits, no cut). Default: charge only.
5. **Wear Away's splice part** is pending P1. Default: castable, not a pack part, until P1 lands.
