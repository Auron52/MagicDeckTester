# Payment-owned mana preparation: narrow source4030 review

Read-only review by `/root/coin_final_gate_review`; root is reciprocal standby.
Frozen worktree `.claude/worktrees/triple-triad-codex`; source
4030ae94203cc511537025efaf89959e366d53dc. File hashes in adjacent review.json.
No source writes, engines, builds, viewer or reference changes.

## Recommended boundary

Do not make a game-search child for each colour, or replace those with a child
for each mana source. The game search chooses real spells, targets, and untap
timing. The payer solves the mana activation schedule and colour allocation for
that selected action/continuation and returns ONE owned executable witness.
Mana-side internal matching/backtracking is not a TurnSolver game-search axis.

Preserve non-mana consequences as game actions: Forbidden Orchard makes a
creature at a particular time; tapping a lethal pain source can end the game.
Those cannot be erased by saying every tap is just numerical supply.

For the immediate Triple hotspot, automatic bank-before-selected-untap is a
useful special case: if a controlled land is untapped just before a selected
literal UntapLand resolves, a free, consequence-free tap followed by the untap
leaves the same permanent untapped plus additional legal mana. The no-bank case
is dominated (extra mana may go unused). Bank only that target; leave other
sources ready for payment of the selected consumer. This removes both colour
and standalone-source permutations for the common Arbor/Satyr bank operation.

The actual current list supports that special case: Forest, Temple Garden,
Breeding Pool, Stomping Ground, Sacred Foundry, Jetmir's Garden have free one-unit
base mana modes. Wild Growth adds fixedG, Overgrowth fixedGG, and an attached
Utopia Sprawl adds its ALREADY chosen fixed colour. Shock-life choices are
entry choices, not tap costs. Fetches have no ordinary mana recipe. No filter,
Omnath, pain tap, snow, same-colour multiunit base or restricted producer is in
this list. Check current recipes/state rather than hardcoding these names.

## Minimal shared data and APIs

Use the existing `LandManaModeRecipesFor` catalog (ManaPayment.cpp19528+) and
output provenance from ManaPayment.h1577+. It already retains physical host,
route, base mode, each Aura/bonus producer, costs and restrictions. It is not
permission to replace an activation with arithmetic.

Suggested owned records:

```
ManaBankLot {
  activation_id; host_object_id; controller; turn_phase;
  recipe_alternatives;                 // one whole legal activation, not unit unions
  fixed_outputs; flexible_outputs;
  availability_epoch; committed_choice_or_domain;
}
ManaPreparationReceipt {
  before_key; trigger_action_or_stack_entry;
  ordered_real_activation_receipts; resulting_lots; after_key;
}
PaymentWitness {
  cost_context; existing_bank_units_used; ordinary_source_activations;
  selected_whole_recipe_per_activation; remaining_bank; final_state_key;
}
```

For current Triple each lot needs just one flexible base unit with the actual
W/G, G/U, R/G, R/W or R/G/W mask plus literal fixed Aura outputs. Each tap/untap/
retap creates a DISTINCT activation lot. Do not overwrite a prior lot by source
card number, and do not re-read its old Aura yield from the later battlefield.
Capture producer/restriction/snow provenance at that activation. A source leaving
does not erase mana it already produced; its re-entry does not create a free
second activation of the old object.

Suggested payer entry points, shared by executor/rollout:

```
DescribeBankableLand(state, source_id) -> EligibleRecipeDomain | UnsupportedReason
PrepareBeforeUntap(state, exact_top_entry, control_mode) -> receipt
PrepareBeforeSourceLeaves(state, already_selected_victim_ids, control_mode) -> receipt
SolvePayment(state, cost, spell_or_ability_context, known_line) -> witness | failure
CommitPreparation(state, receipt) -> bool
CommitPayment(state, witness) -> bool
```

Describe must require a COMPLETE catalog. For this first implementation require
plain, free, zero feed/life/damage/energy/counter/sacrifice/graveyard effects;
one base unit; fixed independent Aura extras; no mode-dependent external bonus;
no typed-pool observer. Different colour alternatives may share a domain only
when every non-colour cost/effect/output annotation is identical. The actual
commit still runs the real activation mechanic and validates its captured
transition. A canonical concrete face can be used as an INTERNAL scratch witness
only when that independence has been established; never expose it as the human's
choice or convert its fixed Aura bonuses into flexibility.

`PrepayWildTrue` is useful matching precedent, not a sufficient bank format. Its
8 packed slots /32 working-unit capacity, WUBRG-only masks, overflow release,
per-phase stamps, pool-total generic credits and lack of activation coupling are
not an exact unbounded recipe ledger. Do not put a new bridge through its lossy
overflow path. Use owned unbounded records (or proved lossless packed runs) and
fail unsupported explicitly; never release restrictions on overflow.

Root native-capacity follow-up, 2026-12-16: the general unbounded warning must
not force a new ledger for the fixed current list without checking its bound.
It has eight nonbasic mana lands (one Temple Garden, two Breeding Pool, three
Stomping Ground, one Sacred Foundry, one Jetmir's Garden), one Forest, and eight
literal once-per-turn untappers (four Arbor Elf/four Voyaging Satyr). No native
haste, creature-untap, blink or land animation resets those activations within
a phase. Therefore at most16 flexible base units can be produced in a phase,
over at most five distinct base masks; a Forest's base is literalG. The existing
DEFAULT-ON literal tracker packs up to eight units of one mask per slot. Six
slots suffice for16 units spread over five masks, below its eight-slot limit;
the working32-unit buffer also suffices. Fixed Aura extras remain literal and
do not consume mask slots. Its existing masked-pip drain already uses maximum
bipartite matching, rather than choosing the first compatible colour.

Investigate reusing that existing exact masked-float path for a CHECKED native
bridge before building an unbounded subsystem. Require TRUE/LITERAL tracking,
complete free single-base-unit recipes with fixed independent Aura outputs,
and verify append/pack round-trip without any dropped unit. Prove the bounds
and payment/replay/rollback in focused native fixtures before adoption. Foreign
objects, extra untap effects, typed pool readers or disabled tracking are outside
this native proof. This is a scoped implementation route, not a delivered fix;
no overflow fallback, fabricated wild colour or new mana search is authorized.

## Where to wire the current operation

* Keep human `CollectUpkeepResponses`, mana faces, ranks and manual
  ApplyHumanPreTap unchanged. Humans may untap a land without first tapping it.
* Give autonomous preparation a separate collector/control domain. It emits
  non-mana game choices and obtains preparation/payment receipts from the payer;
  it does not descend through raw `Kind::Mana` choices.
* The engine-only selected Pass which is about to resolve the exact top
  UntapLand entry calls PrepareBeforeUntap. Revalidate source/target/controller/
  readiness against the CURRENT board, then real tap, then ordinary stack
  resolution. Never bank at untap announcement: other responses may change the
  target, attachments or source legality before resolution.
* Do NOT put unconditional banking into ResolveLiteralUntapLand
  (SpellEffects.h39783 / EffectHandler.cpp356): that would silently tap a human's
  target. Use an explicit control mode/owned receipt; no inferred global flag.
* Validate and replay autonomous scripts through their own collector. Current
  ApplyUpkeepResponsePrefix validates ranks against the human/raw collector, so
  filtering enumeration alone leaves scripts invalid. Include control-domain
  identity and receipts in default equality and UpkeepResponseScriptKeyOf.

## Current Triple windows that must not disappear

Pre-untap banking ALONE is not a complete replacement for every mana step in this
deck. Terastodon is present and destroys own noncreature permanents. Existing
SpellEffects.h17102+ doomed-source dry run only collects BasicLand victims with
produces.size()==1. TeraDrainInstaller (ManaPayment.cpp20380+) also rejects duals.

Reuse the shared bank helper for already selected doomed dual victims before
their destruction. Freeze their exact IDs/order BEFORE tapping: the destruction
policy itself prefers tapped permanents, so a fresh selection after auto-tapping
would destroy different cards. Bank all relevant doomed lands before the
simultaneous departure of their Auras. Never mutate a human's chosen victims.

Root source review, 2026-12-16 10:23 UTC: the additional Aura-destroyed/host-
survives window is NOT reachable through current native Triple's autonomous
victim policy. TripleTriadProvider inherits DefaultEtbDestroyVictimClass:
all own Forests are class0, other own lands class1, Auras class3. A selected
Aura therefore implies every eligible own land was selected earlier. Current
native lands have no shroud/indestructibility/animation effect, and Wild Growth,
Overgrowth and Utopia Sprawl have land_aura_can_target_opponent unset; their
automatic host emitter admits only own lands. Thus the Aura's host cannot
survive this native autonomous victim selection. Tapped-first ordering changes
only order WITHIN a class and does not invalidate this argument.

Do not add an optional old-Aura-output scheduling subsystem for that unreachable
native case. Banking all selected doomed hosts before their captured outputs
depart is the current required window. Human explicit victims and foreign
effects can create an Aura-only loss; preserve those existing explicit paths
and decline the native bridge outside its proven domain. This is static scope
evidence, not an implemented bridge or a completed profile.

General bounce/sacrifice/output-change windows use the same temporal recipe
interface later; do not report them implemented because pre-untap works. Pure
numerical supply must not be recomputed from a host after it loses its Aura.

## Consumer integration and exactness

Prefer a separate bank ledger over unrecorded `floating_mana.wild` substitution.
Projected affordability can add a conservative domain upper bound, but every
successful cost must pass the exact bank-aware payer. Do not double-count a lot
in both the ordinary pool and ledger. If numerical totals include lots, all real
spenders must be routed through the same bank-aware API before deployment.

Required shared consumers: TapForCostSharedOnceImpl (ManaPayment.cpp1973+),
PayCostFromFloat (SpellEffects.h11018+), all payment retry snapshots/restores,
ordinary batch prepay/rebooking, AvailableManaPool/source projections and
preparation pool-total/accounting readers. Restricted spell/ability context,
hybrid, colourlessC, snow and creature-only provenance belong in the exact solve.
Generic-source reassignment needs activation/time constraints: a unit produced
LATER cannot retroactively fund an earlier cost. Existing generic-credit logic
illustrates augmenting matching, but its `gtot` invalidation is not a general
temporal ledger. A payment may optimize a known continuation's full bill without
branching game search on colours.

Typed readers make raw wild invalid generally. ConsumeFloating only accepts
literal bucket values (SpellEffects.h58162); a filter's feed path uses it directly.
Omnath reads literal green (UnspentGreenMana9528), and CrossManaBoundary36164
retains/converts colours. Before such a reader, the payer must select a legal
concrete whole-activation witness or the bridge must decline that capability.
It cannot report arbitrary wild as green/colourless or split one same-colour
two-unit choice into two independently assignable units. A later recipe domain
may retain whole-mode coupling and solve internally; unit-wise flow alone is
valid only for genuinely independent one-unit choices such as current dual bases.

Keep legacy native-untapper exclusion. In source4030:
NativeUntapPreparationRequired39803 -> ManaSubtypeGateLive39808 returns false;
UntapLandSourceDef40317 returns nullptr; AddSourceToPool57957 returns;
ManaPayment gates1138/1436/1867/2497 honor this. Thus native Arbor/Satyr provides
no synthetic G or Aura projection. Preserve these while spending only real
banked outputs and real current land taps. Tests must catch a tapped untapper
being spent again after its literal activation.

All memo/TT/equality/dominance/rollback paths must include live bank state:
BuildBreakpointKey/BuildSimKeyBase, BoardIdentity full equality/hash, main prep
visited/completed keys, pool domination, payment caches and snapshots, phase
clear/retention, observer copies. Numeric pool dominance is insufficient across
different colour domains/restrictions. In the minimal version disable that fold
when unmatched bank domains differ; never equate equal totals with equal supply.

Replay consumes the exact physical preparation receipt and payment witness,
including activation sequence and domain restrictions. It must fail on stale
source/stack/attachment/key instead of selecting a new first-colour fallback.
No viewer protocol should ever display an invented wild pool; human taps remain
concrete and human-controlled. Autonomous allocation-at-spend is the existing
user-approved abstraction, with deterministic legal concrete witness on commit.

## Small decisive fixtures, not a new broad study

1. Temple Garden + each fixed Aura bank/Arbor resolution/retap pays a mixed
   colour bill; fixedG cannot becomeW. Two activations of one dual remain distinct.
2. Breeding Pool's base U plus SprawlW/OvergrowthGG pays exactly its legal bill;
   no R/C from that bank. Dynamic attachment changed before the untap resolves
   yields CURRENT effects; already produced lots retain OLD captured output.
3. Multiple Satyrs activate/tap once each, selected target legal, no syntheticG
   or reused untapper in payer; cast is offered/projected then exactly payable.
4. Generic then coloured costs preserve a legal joint matching; later-produced
   mana cannot be reassigned into an earlier cost. Failed attempt restores lots,
   assignment credits, tapped flags, counters, life and available accounting.
5. Terastodon destroys a selected own dual with Aura: bank old full yield first,
   preserve exact victims/order. Pin the native land-before-Aura victim rule;
   human/foreign Aura-only loss stays outside this automatic bridge.
6. No bank through filters, same-colour multiunit, restricted/snow/Omnath routes
   until explicitly supported; no mask/cap overflow ever becomes unrestricted.
7. Human tap/untap menu and saved prefix unchanged; autonomous receipt exact
   replay, stale recipe rejected, keys distinguish domains and rollback matches.

This is a design verdict, not implementation or performance evidence. The
current frozen4030 gates remain evidence for4030 only. Any source implementation
requires fresh build/units/PGO/runtime gates; no old result may be relabeled.
