# Spell copy (control-deck package P12)

Status: written ahead of compilation on `wip/ctl-p12` (base `wip/ctl-p13`). Nothing here has been built yet.
The engine has two copy concepts. They differ in exactly the way the rules do.

| | "Cast a copy" (CR 707.12) | "Copy a spell, new targets" (CR 707.10) |
|---|---|---|
| Cast? | Yes. It counts as a cast, fires cast triggers, spends the Irencrag budget. | No. No cast count, no cast triggers, no storm. |
| Stack flag | `StackEntry::cast_copy` | `StackEntry::is_copy` |
| Leaves the stack | Ceases to exist (CR 704.5e) | Ceases to exist |
| Choices | Its own: the hand cast's variant fan | The original's (modes, X, kicked). Targets may be new. |
| Producers | Isochron Scepter (P13 burn route + P12 generic route) | Replicate on a spell (Shattering Spree), demonstrate (Creative Technique). P19 Pyromancer Ascension and the Jaya −8 emblem hook in here. |

## 1. Cast a copy: the Isochron generic route

* **Enumeration.** `CollectActions`, in the "ISOCHRON SCEPTER" block. A burn imprint (`ImprintCopyCastBurnRoute` = `FixedTargetedBurn`) keeps P13's route: the `@burn` pin plus the scry twin. Every other instant or sorcery goes through `TurnSolver::CastCopyVariants(state, me, cd, is_pre_combat)`.
  * It runs `CollectActions` on a scratch board whose hand holds only the copy, with 8 floating mana of each colour so no affordability gate hides a variant.
  * A `thread_local` recursion guard keeps the nested call from re-entering the Scepter fan.
  * The results are filtered by `CastCopyVariantAdmissible`:
    * no alternative cost of any kind;
    * no zone cast;
    * no Remand rider and no splice;
    * no cost-reduction rider;
    * no same-plan hand target;
    * no sacrifice or discard additional cost;
    * X = 0 for an {X} card (CR 107.3b).
  * The results are then deduplicated by their encoding.
* **One activation per variant.** The variant goes into `tutor_target` as `"#CC " + <Chandra nested-cast serialization> + <copy riders>` (`TurnSolver::EncodeCastCopyOption` / `DecodeCastCopyOption` / `IsCastCopyOption`). The copy riders are scry_pin, player_target, draw_target, browbeat_flip, attach_equip_id, dies_tuck and legend_keep.
  * The activation cost is the {2} plus `CastCopyAdditionalManaCost`: kicker, K × multikicker, k × spell replicate, extra strive targets.
  * An activation is emitted only when that total is payable from the other sources.
* **Executor** (AIEngine, the ImprintCopyCast branch of the trailing activations). It decodes the variant and mints the copy (`MintImprintCopy`), then calls `CastSpellFromHand` with the variant's fields and `CastRiders::Of(variant)` plus `cast_copy = true`. That cast is free, its StackEntry has `cast_copy` set, and it logs "free copy". Then the stack resolves. If the cast is refused, the minted copy is scrubbed from the hand.
* **Rollout** (`ApplyPlanDirect`'s trailing pass). Same decode and mint. It then calls `apply_one` with `cascade_free`, `suppress_cast_record` and `ripple_cast_number = copy`, with the variant's riders armed, followed by `EraseCastCopy`.
* **Plan identity.** Both signature builders key `"#C" + tutor_target + "/" + scry_pin` for ImprintCopyCast. This also fixes P13: its burn-target and scry variants used to dedupe into one plan.

### Per-imprint coverage (Isochron and Boros Control lists)

| Imprint | Route | Status |
|---|---|---|
| Lightning Bolt, Lightning Helix, Magma Jet | P13 burn route (`@burn` pin; Jet's scry twin) | works on this branch |
| Boros Charm | generic (modes = `chosen_x` 1/2/3, targets) | works on this branch |
| Unexpectedly Absent | generic, X = 0 variants only | works on this branch |
| Enlightened Tutor | generic (its tutor pick) | works on this branch |
| Orim's Chant | generic, once P11 lands (kicker {W} joins the activation cost; `player_target` is serialized) | hook |
| Dawn Charm | generic, once P4 lands. **P4 must add `ModalPlan modal` to Encode/Decode**, otherwise a copy loses its mode and the variant dedup merges modes | hook |
| Boomerang | generic, once W1-1 lands (bounce target on the hand-cast fan) | hook |
| Counterspell, Memory Lapse, Muddle the Mixture | not offered on our own turn (`CastableOnItsOwn` is false). Opponent's-turn windows are W3. | gap (W3) |
| Everybody Lives! | card absent | — |

## 2. Copy a spell, new targets: replicate on a spell

* **Card data.** `CardParams::spell_replicate_cost`. The load validates instant or sorcery only and a flat cost.
* **Enumeration.** CollectActions "SPELL REPLICATE" post-pass. **It must run after P1a's typed-destroy fan.**
  * It groups the single-`FV<n>`-pin variants by (hand slot, kicked).
  * Each pinned target becomes a class via `ReplicateClassMembers`. The classes are made disjoint.
  * `ReplicateTargetSets(classes, K+1)` lists every set of 2..K+1 distinct targets. The first j members of a class are taken in order, which is an identity fold. Repeated targets are never listed, a dominance fold (see the USER questions).
  * K is an affordability bound only, from `OptimisticTurnMana`.
  * Each set becomes a variant: `tutor_target = DestroyUpToArtEnchPin(set)`, `replicate_count = |set| - 1`, `cost += k × replicate cost`.
* **Cost.** Both worlds add k × replicate cost into the cast's own bill (`effective` / `ec`), and so does the joint prepay bill. The creature replicate's line-hold term is skipped for a spell. `BuildReplicatePending` ignores spell replicate.
* **Executor.**
  1. `SplitReplicatePins` gives pins[0] to the original.
  2. `spell_copy_pins = pins[1..k]`.
  3. After the original is on the stack and before `PushCastTriggers`, `PushSpellCopies(state, idx, spell_copy_pins)` runs and "replicate ×k" is logged.
* **Rollout** (apply_one, after the ripple block). The same `spell_copy_pins`, resolved top first. For each pin it puts a copy card into the hand under the original's number, then calls `apply_one` with `ripple_precast`, `cascade_free`, `suppress_cast_record` and `ripple_cast_number`, carrying the original's choice riders and the copy's pin. Then `EraseCastCopy`.

## 3. Hooks for other packages

* **P1a** (`wip/ctl-p1a`). Shattering Spree carries `destroy_target_types: ["Artifact"]`.
  * Once P1a lands, its fan emits the single-target `FV<n>` variants. The P12 post-pass widens them to sets.
  * `ResolveDestroyTarget` resolves each copy's and the original's `FV<n>`.
  * Keep the P12 post-pass below P1a's fan.
  * P1a's `#DV` signature key already includes the full pin.
  * Add a both-worlds test that every pinned artifact dies (see the last P12 test).
* **P4.** Serialize `ModalPlan` in `EncodeCastCopyOption` / `DecodeCastCopyOption`.
* **P11 / W1-1.** `scry_pin` widens to `int16`; Encode and Decode cast through `decltype`. Orim's Chant's kicked face and Boomerang's bounce pin need nothing else.
* **P19 (Pyromancer Ascension) and the Jaya, Fiery Negotiator −8 emblem.** Append that producer's searched copy pins to `spell_copy_pins` in both worlds: `AIEngine::CastSpellFromHand` and the apply_one SPELL-COPY block, in the same order. The copies then resolve through the same machinery. The copy choice and its targets must be searched axes of the cast Action (no greedy).
* **P18 (Rings of Brighthearth: copy an activated ability).** Not a spell copy. Reuse the pattern only: a searched pin on the activation, and a second `ApplyPermAbility` / loyalty application in both worlds.

## 4. Known gaps

* No duel opponent's-turn window for Scepter copies (W3). Copies made by replicate skip the duel AfterCast window, so the opponent cannot respond to the copies separately.
* Cost reducers do not reduce a replicate or kicker additional cost on a copy, which is CR-correct for the copy's {2} activation. A cast copy logs 0 mana spent even when kicked.
* A cast copy of a cantrip draws inside the trailing activation pass. Its breakpoint arming follows the P13 burn route.
* `ReplicateClassMembers` uses the cast-trigger fold key. It assumes P1a's legality check already ran on the representative, and its twins share that legality.

## 5. USER questions (defaults taken)

1. **Repeated replicate targets are not offered.** The extra copy would fizzle and only spend {R}, so the set is dominated. This is a sound fold while no "becomes the target" payoff exists. Default: ON.
2. **No cap on the replicate set width.** Only the affordability bound applies. Under Mycosynth Lattice the width is large. A width cap would be a provider restriction, which needs an A/B and the USER. Default: no cap.
3. **P13's burn route stays separate** from the generic route for burn imprints. It keeps the `@burn` target fan and the scry twin, which `FixedBurnSearchEnabled` gates. Default: keep it.
