# Narrow Cantrips Bolt-response proposal — read-only review

2026-12-22. Reviewer `cantrips_response_prune_review`; ROOT sole source/test/run
owner and same-type backup. Bounded goal active; status timer27 verified at18:35
UTC. This report is the ONLY owned file. No implementation, compilation,
simulation, commit, index operation, or remote write was performed.

Inputs: current canonical handoff18:32, previous response review and its ROOT
execution addendum, PRIVATE source5bc27e0e/test93adb83c (frozen), and ROOT's
qualified clone95e1cb464/source3efae329e/test2bb7b43d (capacity/joint-payment
repairs). Read current `Action`, `StackEntry`, priority menu, fixed-burn encoding,
Cantrips retention and HeuristicArm implementations. This report does not certify
ROOT's pending PGO/full-unit builds or adopt any policy.

## Verdict and a new obstruction

The proposed four-spell slice **still has a concrete source-derived coupling
counterexample with firm Sleight selection**. It does not need Brainstorm,
Manamorphose, Ring, unsafe draws, foreign cards, or an upkeep/combat window.

Postcombat main, older tapped Guttersnipe; own five lands are two Islands and
three Mountains. One Mountain already paid an earlier Bolt. Opponent13 before
announcing Sleight; hand Sleight plus BoltA. Library starts BoltB, Opt, BoltC,
then20 Islands. Cast Sleight normally for U, resolve its Gutter cast trigger:
Sleight alone remains pending, opponent11, available U+RR, hand BoltA. The
fourth Bolt is the earlier graveyard Bolt. This is a legal prefix from opponent
20: earlier Bolt+Gutter5, attack2, then Sleight's cast trigger2.

* **Sleight first under current firm rule:** fixed BoltA and offered BoltB form
  an affordable two-Bolt package. Rank75 (45+30) exceeds Opt60. Sleight keepsB;
  A andB deal10 including Gutter triggers, leaving opponent1 and no chain card.
* **BoltA response first:** A deals5, leaving6; now Sleight has no fixed Bolt.
  Its one selectable slot cannot form a pair, so Opt60 beats BoltB45. Opt's
  cast trigger leaves4, Opt drawsC, C deals5 for lethal using the remaining R.

This is **UNEXECUTED by this reviewer**. ROOT acknowledged it and owns an actual
ordinary `CastMainSpell` + owned-script fixture. The source ranks and combined
bill above come from the qualified source3ef, not its superseded pair bug.
Mountains belong to this constructed fixture; a strict production native-list
variant can use two Islands, two Steam Vents and one Sulfur Falls, with one
Steam Vents already tapped and no new ETB life payment. It must still test actual
equivalent payability. Source identities/prior damage do not require a fifth Bolt.

Preordain/Ponder ranking can likewise change when a fixed Bolt disappears or
opponent life falls; those are plausible interactions, not additional executed
losses. Keeping the original resolution state is not justified by saying a
different order was available before payment. ROOT's executed paid
Brainstorm/Opt counterexample already disproves broad response deferral.

**Smallest plausible first implementation: pending Opt ONLY**, with the native
pool and bucket policy guards below. Keep Ponder/Preordain/Sleight responses
until either full disposition menus remain open or their compound retention
policy is separately proved. Another very strict alternative permits all four
only when the held face Bolt itself is guaranteed lethal (opponent1–3, safe
resolution, native passive state); then different selected fuel cannot prevent
the delayed held Bolt's kill. Both still require actual quality/cost A/B.

## Actual targeting and ownership semantics

`Action::player_target` is NOT Bolt's face/self switch. Its normal value0 means
caster for other parameter-gated effects; ordinary autonomous Bolt with
`Targeting::Any` targets the opponent in `AIEngine.cpp:12354+` when fixed-target
search is disabled. Cantrips inherits the default false
`SearchesFixedBurnTargets()`.

When fixed-target search is enabled, `tutor_target` carries `FixedBurnPin`:
`@burn/first/second/paired_controller`. `first=0` is opponent, `-1` self,
positive a permanent; `second=-2` means absent. `-4` names the second HG head in
other burn routes. Use the existing `DecodeFixedBurnPin` and
`FixedBurnCostPrefix` in `SpellEffects.h:22210+`, not string suffix comparison
or `direct_damage`/`player_target` guesses. For the strict initial rule:

```cpp
// Eligibility helper only; no effect or payment occurs here.
bool NativeFaceBolt(const GameState& s, const Action& a)
{
    if (a.kind != Action::Kind::CastFromHand || a.card_name != "Lightning Bolt"
        || !a.def || a.def->card.m_name != "Lightning Bolt"
        || a.cast_from_top || a.free_cast || a.exile_cast_source_number > 0
        || a.gy_cast_source_id >= 0) { return false; }
    // Also require cast_card_number to identify an unstaged physical Bolt in
    // ActivePlayer().hand and the ordinary effective {R} cost/no extra riders.
    FixedBurnPin pin;
    if (DecodeFixedBurnPin(a.tutor_target.str(), pin))
    {
        return FixedBurnCostPrefix(a.tutor_target.str()).empty()
            && pin.first == 0 && pin.second == -2 && pin.paired_controller == -1;
    }
    return a.tutor_target.empty() && !FixedBurnSearchEnabled(s);
}
```

The physical-hand/canonical-cost checks in the comment are required, not optional
TODOs in an implementation. Nonempty undecodable tokens remain admitted. Do not
try to prune explicit self, creature, paired, alternate-cost, staged or unknown
targets. This helper deliberately declines ambiguous cases. Restrict to one
opponent head initially; expanding HG needs separate fixtures.

`StackEntry` has an absolute `controller_index`, `type`, `source`, `is_copy` and
`cast_from_hand`. Check `stack.size()==1`, own noncopy ordinary Opt spell and
actual definition. That proves no older Ring/Portent object is hidden underneath.
`GameState::stack_rules_observable` opens this host; it does NOT mean the current
phase is main, that the opponent is passive, or that the pool has no foreign
mechanics. Require phase PreCombatMain/PostCombatMain, false
`triad_rules_observable`/`compressed_opponent_upkeep`, empty
`waiting_declared_attack_triggers` and `declared_attack_priority_numbers`, and
no outstanding miracle. Require both players still alive under actual model.

## Exact smallest API and per-job wiring

At `DecisionProvider.h` beside the priority default API:

```cpp
// Provider-owned admission only; generic host keeps every admitted response.
virtual bool AllowPrioritySpellResponse(const GameState&, const Action&) const
{ return true; }
```

Declare the override in `CantripsProvider`. At `CollectUpkeepResponses`
(`UpkeepPriority.h:246`, AFTER resolution receipts and BEFORE final ranking):

```cpp
for (const Action& action : GameEngine::UpkeepSpellOptions(state))
{
    if (control == UpkeepResponseScript::Control::PaymentOwned
        && !HumanPlayActive() && !DecisionUnpruned()
        && !ResolveProvider(state).AllowPrioritySpellResponse(state, action))
    { continue; }
    Choice choice; choice.kind = Choice::Kind::Spell; choice.action = action;
    out.push_back(std::move(choice));
}
```

No change to `DefaultUpkeepResponse`: that API chooses only d0/playout defaults,
whereas searched nodes fan admitted menus. Do not add a solver early return,
choose receipt[0], narrow disposition pins, alter activation or mana menus, or
branch mana allocations. Generic/default provider stays allow-all.

Append BOTH enum/name entries immediately before COUNT/table end in
`HeuristicArm.h`, retaining the existing mapping static_assert:

```cpp
CANTRIPS_BOLT_RESPONSE_PRUNE, // UNADOPTED pending-Opt face-Bolt deferral; DEFAULT OFF
// kNames corresponding entry:
"MTG_CANTRIPS_BOLT_RESPONSE_PRUNE",
```

Provider reader (one provider callsite; no engine-specific duplicate reader):

```cpp
bool CantripsProvider::AllowPrioritySpellResponse(const GameState& s,
                                                const Action& a) const
{
    static const bool env = EnvOn("MTG_CANTRIPS_BOLT_RESPONSE_PRUNE"); // DEFAULT OFF
    const bool enabled = heurarm::Flag(heurarm::CANTRIPS_BOLT_RESPONSE_PRUNE, env);
    if (!enabled || HumanPlayActive() || DecisionUnpruned()) { return true; }
    return !cantripsresponse::EligibleOptFaceBolt(s, a);
}
```

`EligibleOptFaceBolt` is the named provider-owned policy described here; it must
be defined in `DecisionProviders.cpp`, not a generic engine helper with deck
knowledge. This sketch specifies interfaces/call order, not a compiling patch.
The new response lever is independent of `CANTRIPS_CANTRIP_PRUNE`; it must not
silently activate or disable existing flags. Require buckets ON for the initial
Opt proof below. OFF must be byte-identical; per-job ON/OFF/ON must restore it.
Existing BatchRunner installs the complete job `Arm`, parses names through the
slot table, and includes all arm values in its attribution hash. Solver arm
comparisons/folds already iterate the complete array. Thus append the mapping
once and rely on those full-array paths; do not add an unrelated GameState
policy bit or a second special batch parser. Verify those invariants after the
new slot changes the array size.

Menu construction must be deterministic from board and installed job arm:
search, drawn-choice application and validation all collect the same menu before
assigning `menu_rank`. Existing rank0 `first_only` remains valid because receipts
are emitted before this filter. Preserve exact mandatory SpellResolve/Pass/Ring
menus. Old scripts carrying an omitted response are rejected under a changed
arm, not reinterpreted as a new ordinal. Normal replay retains the original job
arm and source; do not change flags mid-prefix. Explicit/human/unpruned menus
remain complete; full payload validation, including physical card, stays intact.

## Opt policy assumptions and limited argument

Eligibility additionally requires native unmodified Cantrips effects: whitelist
the17 actual definitions for own zones, native land/Gutter/FI/Talrand and created
Drake permanents, reject foreign active effects on either battlefield, copies,
animation/foreign attachments and unsupported transient riders. Opponent-hand
identity is not an information input. Do not mistake provider routing for a pool
certificate. At minimum exclude `dmg_events_armed`, `deck_has_draw_cap`,
`deck_has_empty_hand_draw_replacement`, `deck_has_cycle_draw_replacement`, draw
ping/turn-god mechanics, pending draw loss and foreign draw replacements. Require
ordinary Opt draw1/scry1, own library nonempty, and payable ordinary Bolt at the
committed state. Neither Opt's resolution nor its scry can reduce nonempty
library size before its single draw, change mana, discard the held Bolt or alter
the native battlefield. Post-Opt Bolt therefore remains payable in the same
phase. An empty library must preserve the response even if Bolt wins first.

With bucket policy ON, Opt reveals only ONE card. In current `Retain`, removing
fixed BoltA changes fixed-Bolt count and its score, and dealing damage changes
immediate-lethal Bolt score. Neither changes whether that sole chain candidate
fits: it is kept either way. Threat/land quotas and second-payoff fallback see
the same board/fixed non-Bolt cards; an ordinary Bolt payment does not change
board source count, colors or held land/threat counts. Therefore the current
one-card keep/bottom decision is invariant in this narrow native state. There
is no order between two looked cards. Full Opt disposition menus also contain
the matching choice. This argument **does not extend to a two-card Sleight or
Preordain, or Ponder order ranking**.

Under those assumptions, taking the same Opt disposition first and then the
same physical face Bolt reproduces the response-first line's card/library result,
cast count, eventual native cast-trigger damage and Drake count within the same
main phase. If Bolt would kill first, safe Opt resolution leaves a delayed kill
available this turn. This is a conditional rules/resource argument, not a proof
of identical concrete engine search choices: native payer source selection can
react to the newly drawn hand, finite search budgets/leaf values can move, and
source changes could break singleton policy invariance. Test the actual payer,
full completed scripts and held-out quality, not just menu absence. No runtime
gain has been measured; the strict guards may make eligibility uncommon.

No concrete counterexample to this guarded pending-Opt slice was found in this
static review. That is not evidence that none exists. In particular do not
discard the Sleight witness merely because an Opt-only first rule avoids it.
The current branch models passive opponents; an active 1v1 opponent can respond
to the waiting spell/Bolt, so that scope needs an explicit future mode guard and
fresh analysis before reuse. No control-mode work is proposed here.

## Adversarial fixtures and opportunity measurement

ROOT should first execute the Sleight coupling construction above with full vs
firm disposition policies, both controllers and exact replay. For a new Opt
rule, test paid ordinary Opt with held physical Bolt, each possible revealed
role (land/threat/Bolt/free cantrip/other chain), enough vs empty library, open
and spent drop, multiple held Bolts, Gutter/FI/Talrand combinations, lethal and
nonlethal opponent life, and actual red-source payment before/after resolution.
Assert same selected physical draw under firm policy and existence of completed
same-turn winning lines where the OFF response wins; do not demand all engine
digests match before inspecting different but equally early lines.

Guard negatives must retain Bolt over Ponder/Preordain/Sleight, Brainstorm and
Manamorphose; upkeep, compressed upkeep, combat/declaration, Ring/Portent or a
second stack object; unsafe draw, foreign draw cap/pain/damage replacement;
self/creature/second-head/malformed targets; staged/copy/free casts; other
provider and human/Explicit/unpruned. Check pooled unset/0/1 plus ON/OFF/ON,
original unchanged Ring negative, and stale-script rejection with exact payloads.
For a lethal-only expansion of the four-card set, require the post-resolution
held Bolt really remains affordable and kills for opponent1–3 under every
admitted disposition, rather than assuming a projected trigger total.

Reuse existing `MTG_PREP_CENSUS>=1` for diagnostics; no extra env flag needed.
Cheap per-thread counters at the provider/menu boundary can record face-Bolt
offers, lone own pending spell by four names, rejected-context reason, eligible
Opt offers and actually filtered offers. In census mode, compute the same pure
eligibility in OFF as a shadow observation so opportunity has a control
denominator; never mutate/pay/reveal or change options. Most calls fail the
cheap name/stack/phase checks before zone scans or payment checks. Include
`heurarm::t_job_name` and the arm value in a per-job/game flush, reset counters
through the existing game lifecycle, and keep observation state out of game
keys/decisions. Avoid a mutex/print per candidate. If adding counters to existing
`prepcensus::Counts`, place fields before max_len and update Print/Merge together:
its prefix merge uses offsetof, not an automatically reflected schema.

Label these as **menu-offer evaluations**, not unique states/branches/saved work:
replay, validation and observer probes can recollect the same menu. Attribute
actual children/endpoints/work from isolated same-binary arms and existing
preparation census. Aggregate all-arm SpellResolve endpoints neither count
eligible Bolt responses nor predict saved nodes. First a small paired census;
then current-source PGO shipped d3/d5 per-game quality/work, held-out seeds and
unbounded d8 diagnosis of every slower game. Require real savings after guard
overhead. Shuffle ensembles matter only if later expanding to Ponder. No
adoption or cost claim follows from this report or a passing fixture alone.

ROOT owns implementation choice, fixture execution, commit and all followthrough.
PRIVATE builds remain frozen. Original Ring strict-floor four assertions remain
open/all_checks_passed=false; no USER lethal override or no-trade default changes.

Bounded review delivered at18:42UTC. Report whitespace/content checks passed;
no source/tests or runtime inputs were changed. Goal completed on delivery and
timer27 explicitly retired. ROOT continues the active overall analysis goal.

## ROOT execution status18:46UTC

Reviewer report preserved above; static Sleight construction is currently being
executed by ROOT in the isolated component lane, not accepted as proof yet.
First fixture had12overstrict assertions on deliberately losing fullOpt-scry
branches; preserved as *.first-overstrict-opt-branches-error. Corrected6d21bb48a
keeps real paidSleight/owned response/exact replay and requires existence of a
winning line. SOURCE3ef unchanged, private5bc/test93 frozen; corrected waiter1104
and separate2htimer1105 verified. No response prune implemented or adopted.

## ROOT actual execution18:46UTC — counterexample CONFIRMED

Corrected sparse clone6d21bb48a1bbc6c329ce7ba707bc01c7e04385b3,
SOURCE3efae329e762d8464a710fb4303e21a85798efb8,
TEST8f004880cc88b02b607fe72afcad47557e1ffa9a. Official optimized component
build normal0; wrapper191304/session2996 normal0. Immutable fixed binary
SHA256f6f99bc8e374983e54031e86ff00141350f4194c10f90c15acff9358bbd806c9.
OUTR/verification-sleight-response.json qualifies5/5expectedchecks: new witness
1case/1106assertions ALLPASS, fullfocused81/106664PASS flagsOFF; default81cases/
80pass and ONLYoriginalRing4assertfail. Human21/4625 and unpruned21/6169PASS.
Completion1104settled; separate2htimer1105explicitlyterminated.

Bothcontrollers matched allfour arms: fullselection retains winning lines
whether Bolt responds or waits; firmselection has zero winning delayed lines
but a winning response-first line. Every winning branch repeats actual paid
main Sleight prefix plus complete owned priority script and matches final
SimKeyDigest. Current real payer funds U+RR after Sleight trigger. Firm delay
keeps offered Bolt and finishes at1; firm response keepsOpt, cankeep/drawBoltC
and kills. FullOpt-scry still allows bottomingBoltC and finishing at4: those
are intentional losing alternatives, not counterevidence to existence of a kill.
The first12assertion harnesserror on those alternatives is preserved.

This rejects extending a blanket response deferral to Sleight while firm
selection is active, including after the two qualified Bolt-ranking repairs.
No new prune is implemented/adopted. PendingOpt-only proposal remains unexecuted/
unmeasured, with all narrow guards and payer/finitebudget caveats above. The
constructed five-land fixture is legal MTG; native-land equivalence is still
static, not an executed native-list game. This is bounded component evidence,
not fresh fullengine/PGO/profile/aggregate certification. Original strictfloor
Ring remains open; all_checks_passed=false. Private5bc/test93 unchanged.

Fresh full-core confirmation19:11UTC: official `./build.sh release` compiled
all current source3ef core files and the focused/regression targets. The paid
Sleight/Bolt response counterexample passes1case/1106assertions on that core,
matching the earlier component result. Full focused baseline81/106664 passes;
default has only the original Ring4assertions; human and unpruned surfaces pass.
`OUTR/verification-fresh-fixed-engine.json` attests all binaries/source/tests.
This strengthens the counterexample certificate, not a response-prune benefit
claim; no response prune is implemented.
