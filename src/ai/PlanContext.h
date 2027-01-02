#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct Action;

// PLAN CONTEXT: what else this turn's plan is going to do, visible to a DecisionProvider while it
// is being asked about ONE action inside that plan.
//
// Why it exists. A provider is handed a GameState, which describes everything that has ALREADY
// happened -- and for a decision made mid-plan that is only half the information. The other half is
// the plan itself: which land is being played, what else gets cast this turn, and how much mana is
// left afterwards. GoblinsProvider::TutorCandidates currently hand-rolls guesses at exactly that
// (entering_fodder, buff_targets' hand component, hand_has_play, haste_avail, mana_now/mana_next),
// and each of those is a tuned stand-in for something the plan already knows exactly.
//
// This also fixes the state mismatch documented at the tutor axis fan-out in TurnSolver.cpp: that
// fan-out ranks every plan against one shared turn-start state rather than the state its own plan
// creates. Correcting the state ALONE measured worse (+18 held-out, MTG_TUTOR_AXIS_POSTLAND), and
// the diagnosis was that it made one input accurate while every other input stayed calibrated to
// the old, wrong one. The point of a plan context is to let the whole cluster move together instead.
//
// Deliberately a raw view, not a copy: it is set on a hot enumeration path and must cost nothing.
// The pointers are owned by the caller and valid only for the duration of the Scope below.
struct PlanContext
{
    const std::vector<Action>* actions   = nullptr;  // the plan's action list
    std::size_t                index     = 0;        // which action is being decided
    const std::string*         land      = nullptr;  // land this plan plays (empty = holds it)
    bool                       land_done = false;    // true if `state` already has that land in play

    // Actions that come AFTER the one being decided -- "the rest of the plan". Defined out-of-line
    // in the provider TU (PlanContextRest, below) so this header stays free of TurnSolver.h.
};

// The rest of the plan as a [begin, end) range. Returns {nullptr, nullptr} when no plan is in scope.
// Declared here and defined in PlanContext.cpp so callers that DO include TurnSolver.h can walk it
// without this header pulling in the Action definition for everyone else.
std::pair<const Action*, const Action*> PlanContextRest(const PlanContext* pc);

// Null when no plan is in scope (real resolution, human play, or a provider call made outside plan
// enumeration). A provider MUST treat null as "no extra information" and behave exactly as before.
const PlanContext* CurrentPlanContext();

// RAII setter. Nests safely: restores whatever was in scope before.
class PlanContextScope
{
public:
    explicit PlanContextScope(const PlanContext* pc);
    ~PlanContextScope();
    PlanContextScope(const PlanContextScope&)            = delete;
    PlanContextScope& operator=(const PlanContextScope&) = delete;

private:
    const PlanContext* m_prev;
};

// PLAN TRAITS: what this turn's committed plan DOES, distilled for the mana payment layer
// (docs/design/mana-order-and-reserve-overhaul.md, layer 3). Where PlanContext above is a raw view
// for per-action decisions on the ENUMERATION path, PlanTraits is a one-shot summary computed at
// plan APPLICATION time (TurnSolver::ComputePlanTraits, called by both apply paths -- rollout
// ApplyPlanDirect and executor AIEngine::TakeTurn, through the one shared builder so the two cannot
// drift) and installed over the whole payment (prepay + casts) via PlanTraitsScope. Consumers:
// the prepay reserve ladder (BatchPrepayMainCasts), the per-payment one-shot hold, and
// ManaSourceRank's scaler bias. All consumers treat a null CurrentPlanTraits() as "no extra
// information" -- behave exactly as the static rules always did -- so real resolution, human play
// and every path outside a plan apply are byte-identical by construction.
struct PlanTraits
{
    bool main2                 = false;  // built in the POST-combat main: combat already happened,
                                         // so a body held back buys nothing this turn (goldfish)
    bool plan_has_own_pump     = false;  // a plan cast targets an OWN creature (target_own_creature
                                         // pump or a solo_target_trick)
    bool copy_magnet_live      = false;  // board has a copies_solo_targeted_spells permanent
                                         // (Zada / Mirrorwing): every own creature is a copy target
    bool bodies_are_multipliers= false;  // own-pump in plan AND magnet live -> the trick pays per
                                         // untapped body, so bodies out-value their mana this turn
    int  pump_target_card      = 0;      // projected pump target's card.m_number (0 = none): the
                                         // SAME picker the apply's auto-target uses, evaluated
                                         // pre-payment -- replaces the old every-turn greatest-
                                         // power-attacker proxy with a plan-gated exact hold
    bool casts_scaler_food     = false;  // plan casts a creature matching a board subtype-scaler's
                                         // subtype (Priest of Titania + Elves in the plan): the
                                         // scaler's burst GROWS if it taps after those casts
    // WHICH casts feed it (MTG_SCALER_LAST_FOOD): each fed name, its casts in the plan and its copies in hand when the
    // traits were built, so the payer can tell the LAST one's bill (ScalerFoodStillToCome). Mixed into the hash only
    // when present.
    static constexpr int kMaxScalerFood = 8;
    const std::string* scaler_food_name[kMaxScalerFood] = {};
    int  scaler_food_plan_n[kMaxScalerFood]              = {};
    int  scaler_food_hand0[kMaxScalerFood]               = {};
    int  scaler_food_count                               = 0;      // -1: more names than slots (never "last")
    bool casts_scaled_sink     = false;  // plan casts a SCALED count sink (a multikicker / squad cast with
                                         // K > 0, an X-put spell with X > 0: Joraga Warcaller, Galadhrim
                                         // Brigade, Genesis Wave). Read only by ElvesBaseProvider's
                                         // MTG_ELVES_TAP_ORDER rank (preserve attackers on a sink turn)
    // WHERE IN THE PLAN THE SINK IS (MTG_ELVES_TAP_ORDER): the printed name of each scaled-sink cast and the copies
    // of it in hand when the traits were built. A copy gone from hand = that sink has been cast, so the payments
    // from then on are past the sink; the sink's OWN bill is recognised through the paying-spell scope. Only set
    // when casts_scaled_sink; mixed into the hash only then (every other plan's hash is unchanged).
    static constexpr int kMaxScaledSinks = 2;
    const std::string* scaled_sink_name[kMaxScaledSinks] = {};
    int  scaled_sink_hand0[kMaxScaledSinks]              = {};
    int  scaled_sink_count                               = 0;
    bool attack_matters        = false;  // pre-combat main and an eligible attacker exists: a held
                                         // body converts to damage this turn
    int  mana_casts            = 0;      // plan casts that pay real mana (nonfree, ManaValue>0):
                                         // the PER-PAYMENT one-shot hold is only sound when this
                                         // is <=1 -- on a multi-cast turn the per-cast greedy
                                         // holding a one-shot strands the joint line (the retired
                                         // MTG_RESERVE failure mode; traced on MW gi75/gi141 at
                                         // UNBOUNDED budget), so multi-cast turns rely on the
                                         // whole-turn prepay ladder alone

    // --- M2-PAYLOAD RESERVE inputs (MTG_M2_PAYLOAD_RESERVE; overhaul ledger "fc96 s4") ---
    // The pre-combat payment is otherwise blind to the POST-combat payload sitting in hand
    // (fc96: DTL's lands-first Hellkite payment leaves 6 post-combat where Unite needs 7,
    // while an equally legal payment leaves 7 -- so the payment choice, not the plan, forecloses
    // the m2 kill). These three summaries let PayloadReserveMask (ManaPayment.cpp) see it.
    int  cast_color_mask       = 0;      // (1<<Color) bits of the plan's PERMANENT casts: they sit
                                         // on the battlefield by the m2, so a domain source's
                                         // post-cast yield/colours widen by exactly this set
                                         // (fc96: Hellkite's WUBRG lifts Faeburrow from 3 to 5)
    int  cast_mv_total         = 0;      // summed mana value of the real-mana casts: what the m1
                                         // will spend, for the payload-fits-the-pool precheck
    static constexpr int kMaxCastNames = 8;
    const std::string* cast_names[kMaxCastNames] = {};  // interned-name pointers of the plan's
    int  cast_name_count       = 0;      // casts (payload exclusion: a hand card the plan itself
                                         // casts is not an m2 payload; copies beyond the cast
                                         // count still qualify)

    // --- SCARCE-COLOR HOLD inputs (MTG_SCARCE_COLOR_HOLD; overhaul ledger "mw326 DTL") ---
    // Summed COLOURED cost pips of the real-mana casts, indexed by Color (W,U,B,R,G). When the
    // whole-turn prepay declines (e.g. the joint cost is only payable via a mid-turn Treasure
    // mint), the per-cast greedy pays each cast blind to the NEXT cast's colour needs -- mw326:
    // DTL's lands-first order paid Gold Rush {1}{G} with Gruul Turf, the board's ONLY {R} source,
    // stranding Mirrorwing's {R}{R}. ScarceColorHoldMask (ManaPayment.cpp) uses these totals to
    // hold scarce providers of colours the plan's OTHER casts still need.
    int  cast_pips[5]          = {};
    // --- DOOMED-BODY TAP ORDER input (MTG_PAY_DOOMED_BODY_FIRST; mana-clean item 6, Fungus) ---
    // The fading token makers (Saproling Burst) whose remaining fade counters the plan's own activations
    // spend to zero: every token such a maker created is 0/0 once they are gone (its P/T IS the counter
    // total), so -- barring a toughness lord -- it dies before combat and its body is worth nothing this
    // turn. The payer taps such a body before any other creature (ManaPayment.cpp, the creature band).
    static constexpr int kMaxFadeExhaust = 4;
    int  fade_exhaust_src[kMaxFadeExhaust] = {};
    int  fade_exhaust_count    = 0;
    // --- LINE {C} HOLD input (MTG_LINE_C_HOLD; EDF claude_s8_gi7 T3) ---
    // Colourless pips of ONE activation the plan itself carries (a hand go-off's ActivateBlink:
    // {2}{C}, the loop's first crank -- the loop funds the later ones). The casts' payer is
    // otherwise blind to it and spends the {C} sources on generic pips; LineColorlessHoldMask
    // (ManaPayment.cpp) holds that many {C} providers, narrowest first, while the casts pay.
    int  act_c_pips            = 0;
    // --- ACTIVATION LINE HOLD inputs (MTG_ACT_LINE_HOLD; SelesnyaLifegain seeds 77617/77513) ---
    // What the plan's own TRAILING ACTIVATIONS still need after the casts, which the casts' payer is
    // otherwise blind to. Two halves, because the defect has two manifestations and they fail
    // differently (see ActLineHoldEnabled in SpellEffects.h):
    //   act_pips     summed COLOURED pips of those activations, indexed by Color (W,U,B,R,G). The
    //                casts spend the last provider of one -> the {T} is paid, TapForCost fails, the
    //                tap rolls back, and the activation is lost with no disclosure.
    //   act_src_nums card numbers of the sources whose {T} those activations must pay. The casts tap
    //                one for MANA -> PermAbilitySourceLive fails and the branch no-ops silently.
    // Distinct from act_c_pips above, deliberately: that one is a blink LOOP's per-crank {C} and is
    // consumed by a different mask (LineColorlessHoldMask), on a lever with its own measurement.
    // The source list self-limits across a multi-activation trailing pass -- the {T} half is paid
    // before the mana half, so an activation that has already fired owns a TAPPED source and the
    // mask, which only holds untapped ones, then covers exactly the activations still to come.
    static constexpr int kMaxActSrcs = 8;
    int  act_pips[5]           = {};
    // ...and the coloured pips of the plan's CREATURE-ABILITY activations whose mana must be legal for
    // a creature ability (Vampires sweep F/L follow-up: Falkenrath Pit Fighter's {1}{R}, Bloodline
    // Keeper's {B} transform). Kept apart from act_pips because a colored_creature_only source without
    // colored_creature_ability_ok (Unclaimed Territory, Voldaren Estate) cannot pay them, so holding one
    // back protects nothing: ActLineHoldMask serves this demand from ability-legal providers only. Zero
    // on every plan without those two activations (every other deck).
    int  act_pips_cab[5]       = {};
    int  act_src_nums[kMaxActSrcs] = {};
    int  act_src_count         = 0;
    // Total MANA VALUE the plan's trailing activations owe (every IsTrailingActivation kind with a mana
    // cost: a Myriad Landscape crack's {2}, an Incandescent Soulstoke put's {1}{R}). The fallback input of
    // the restricted-first payer's line test (ManaPayment.cpp, RestrictedMayHoldForAttack) when no
    // subtype-restricted source was on the board at apply time.
    int  act_mana_total        = 0;
    // --- CYCLE SEED HOLD inputs (MTG_ACT_LINE_HOLD; Unpredictable Cyclone reference s8 gi7 T4) ---
    // The plan's searched cycle (a DigDraw cycle seed, CollectActions) is paid AFTER its casts and its
    // trailing activations, so it is a trailing activation to the casts' payer -- and was invisible to
    // it. Seething Song ({2}{R}) on Island, Island, Mountain, Mountain tapped both Islands and left a
    // Mountain, so the plan's "cycle Curator of Mysteries" ({U}) after Cyclone could not be paid and
    // the line was unreachable in every world (the human paid by hand: Mountain, Mountain, Island).
    // cycle_seed_pips = the seed's COLOURED cycling pips (EffectiveCyclingCostFor, from the CARD so a
    // recorded DigDraw, which carries no cost, yields the same traits as the plan's seed: executor /
    // rollout lockstep). The seed is OWED while the hand still holds at least
    // cycle_seed_hand_floor copies of the cycler (the copies at apply start minus the plan's casts of
    // the same name): once one copy is cycled the hold is released. Only for a provider that SEARCHES
    // its cycles (CyclesAreSearched), the only decks whose plans carry seeds -- zero everywhere else.
    int  cycle_seed_pips[5]    = {};
    const struct CardDefinition* cycle_seed_def = nullptr;
    int  cycle_seed_hand_floor = 0;
    // --- RESTRICTED-FIRST LINE TEST inputs (LandfallElementals sweep flags C/E, 2026-10-19) ---
    // What the plan owes that the board's SUBTYPE-restricted creature source (Smokebraider: Elemental
    // spells and abilities of Elementals; Giada: Angel spells) can NOT pay. Holding such a source back
    // for its attack is safe exactly when the general sources cover this payment plus THIS demand: the
    // demand it can pay (a later Elemental) it still can, so it competes for nothing the hold strands.
    // Casts are keyed by NAME with the hand's copy count at apply time (a hand index shifts once the
    // land drop leaves the hand); a cast is still owed while fewer copies than it casts have left.
    // restr_pp == nullptr -> no such source was up: the line test falls back to the whole line.
    static constexpr int kMaxRestrCasts = 8;
    bool restr_creature_up = false;   // ANY untapped creature_mana_only creature at apply time: the
                                      // payer's attack-exception line test runs only when this is set
    const struct CardParams*     restr_pp = nullptr;
    const struct CardDefinition* restr_inelig_def[kMaxRestrCasts] = {};
    int  restr_inelig_plan_n[kMaxRestrCasts]  = {};   // casts of that name in the plan
    int  restr_inelig_hand0[kMaxRestrCasts]   = {};   // copies in hand when the apply began
    int  restr_inelig_mv[kMaxRestrCasts]      = {};   // mana value of one such cast
    int  restr_inelig_count                   = 0;
    bool restr_inelig_overflow                = false;   // > kMaxRestrCasts names: fall back
    int  act_restr_elig_mana                  = 0;   // trailing activations it MAY pay (an Elemental's)
    int  act_restr_inelig_mana                = 0;   // ...and the rest (a land's crack, a Vial tick)
    // The plan casts something that can INTRODUCE a new cast mid-turn -- a Treasure mint
    // (creates_treasures opens the deferred breakpoint) or a flood-engine draw (DigDraw /
    // DrawUntilNonland, the batch-pay drawsafe class). Those follow-on casts are invisible to
    // every plan-scope reserve AND to the cast_pips totals above, so the sole-colour-provider
    // rank tier (ManaSourceRankBase) fires only under this flag: it must protect a colour no
    // list can name. Everywhere else the rank stays untouched -- the first build applied the
    // demotion unconditionally and churned slivers/antilife/dragonstorm trains wholesale
    // (uniform 4->5 blocks) by reordering every payment including rollout interiors.
    bool mid_turn_casts        = false;
    // The plan does something that can damage, destroy or sacrifice one of OUR permanents before the
    // end-of-main-1 sweep: any action that is not a plain cast / land / Vial put / pump (a Pyrohemia
    // ping, a sac outlet, ...), or a cast whose card hits the board (Rolling Earthquake's X, an ETB
    // destroy, a creature-sacrifice additional cost). Read by the Prevent Damage PAIN DEFERRAL
    // (PainDeferQuery, SpellEffects.h): it moves pain past the plan's casts on the premise that the
    // damage->lifegain->drain chain only GROWS until the sweep, and such an action could shrink it.
    bool own_board_hazard      = false;
    // --- PREVENT DAMAGE PAIN DEFERRAL inputs (MTG_PD_DEFER_LINE, dmgev::DeferLineEnabled; read by
    // PainDeferQuery, SpellEffects.h). Filled on dmg_events_armed boards only -- zero everywhere else.
    // What the line does to the damage->lifegain->drain chain between a payment and the end-of-main sweep:
    // the PERMANENTS it casts onto our battlefield (key == def; a tutor's fetch is not a plan fact here:
    // Green Sun's Zenith's target is picked at resolution), each still owed while fewer copies
    // of its key than the plan casts have left the hand (the restr_inelig_* convention), and the
    // creatures its sac outlets sacrifice. pd_hazard_other = an own-board hazard that is NOT a named
    // sac-outlet victim (a ping, a Rolling Earthquake...): what it removes is not a plan fact.
    static constexpr int kMaxPdAmps = 8;
    const struct CardDefinition* pd_amp_key[kMaxPdAmps] = {};
    const struct CardDefinition* pd_amp_def[kMaxPdAmps] = {};
    int  pd_amp_key_plan_n[kMaxPdAmps] = {};   // casts of pd_amp_key in the whole plan
    int  pd_amp_key_hand0[kMaxPdAmps]  = {};   // copies of pd_amp_key in hand when the apply began
    int  pd_amp_count          = 0;
    static constexpr int kMaxPdVictims = 4;
    int  pd_victims[kMaxPdVictims] = {};       // sac-outlet victims (card.m_number)
    int  pd_victim_count       = 0;
    bool pd_hazard_other       = false;
};

// Null when no plan apply is in scope (or every consumer lever is off -- the builder is not run).
const PlanTraits* CurrentPlanTraits();

// A CONTENT hash of the installed traits (0 when none): every field, so two applies whose traits are equal
// field for field hash equal whatever their addresses. Computed once per installed scope (the traits are
// immutable while installed). For the plan caches' keys (FoldPhysicalCards): a continuation derivation and
// an enumeration run INSIDE a plan apply read these traits through the payment holds, so a list derived
// under one plan's traits must not be served under another's.
std::uint64_t CurrentPlanTraitsHash();
std::uint64_t PlanTraitsContentHash(const PlanTraits& t);

// Immutable recorded-payment context. Reuse one lazy snapshot per live scope;
// callers may request an outer scope's saved pointer after entering a nested one.
// Only the snapshot escapes the scope; nullptr records an explicitly absent context.
std::shared_ptr<const PlanTraits> CapturePlanTraitsForRecord(const PlanTraits* pt);

// RAII setter, PlanContextScope's twin. Nests safely.
class PlanTraitsScope
{
public:
    explicit PlanTraitsScope(const PlanTraits* pt);
    ~PlanTraitsScope();
    PlanTraitsScope(const PlanTraitsScope&)            = delete;
    PlanTraitsScope& operator=(const PlanTraitsScope&) = delete;

private:
    friend std::shared_ptr<const PlanTraits> CapturePlanTraitsForRecord(const PlanTraits* pt);
    friend std::uint64_t CurrentPlanTraitsHash();
    const PlanTraits* m_prev;
    const PlanTraits* m_current;
    const PlanTraitsScope* m_prev_scope;
    mutable std::shared_ptr<const PlanTraits> m_record_snapshot;
    mutable std::uint64_t m_hash = 0;
    mutable bool          m_hash_valid = false;
};
