#pragma once
// THE single-attempt mana payment (backlog C1, unification step 2). The executor and the rollout
// each carried a twin ~380-line copy of this function kept in sync by comment discipline -- and
// every historical
// divergence between them was a real bug (coloured-pip EffectiveProduces, Karoo two-colour
// credit, storage burst; see docs/design/rollout-executor-lockstep.md). Both now delegate here.
//
// What actually differed between the twins, now parameters:
//   available        - the executor's turn-scoped accounting pool, decremented as sources tap;
//                      nullptr for the rollout, which keeps no such pool. NOTE: accounting is
//                      deliberately NOT rolled back on a failed attempt (preserved executor
//                      behaviour -- the TapForCost wrapper snapshots/restores it around the
//                      reserved attempt instead).
//   honor_legacy_cco - the rollout passes true so the MTG_LEGACY_CCO_PAY measurement hatch can
//                      re-enable the old (rules-violating) EffectiveProduces payment in the
//                      scarcity path; the executor passes false (it never had that hatch).
//
// One former divergence was resolved rather than parameterized: in the legacy (MTG_TAP_LEGACY)
// step-1 path the executor still read EffectiveProduces where the rollout read the payment-legal
// ProducesForPayment -- the executor was the unfixed twin of the 6bb2791 coloured-pip fix,
// reachable only under that opt-in hatch. Unified on ProducesForPayment (default config
// byte-identical: the path never runs with MTG_TAP_LEGACY unset).
#include "../core/GameState.h"
#include "TurnSolver.h"   // Action
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// FORBIDDEN ORCHARD'S TRIGGER ON A COMMITTED PAYMENT. "Whenever you tap Forbidden Orchard for mana, target opponent
// creates a 1/1 Spirit" -- whichever payer did the tapping. Open one around any call that COMMITS mana taps to `state`
// (a spell's payment, the joint line prepay that floats a whole main phase's mana before its casts, an owed-activation
// joint prepay): on close it resolves the trigger once for every active-player Orchard that was untapped when it opened
// and is tapped now. Nested scopes on the same state defer to the outermost, a failed payment calls Dismiss() (its
// taps were rolled back), and a site that resolved the trigger itself (OrchardTapTrigger) is not counted twice.
// Before 2026-12-13 only TapForCostShared resolved it, so the joint prepay (BatchPrepayMainCasts, which pays through
// the backtracker directly) tapped Orchards for every multi-cast main phase and made no Spirit at all: Hinata s2002
// gi70 T2 paid Gamble's {R} from the Orchard with no Spirit, and 94 of 2,382 traced phases showed the same loss.
class OrchardPaymentTriggerScope
{
public:
    explicit OrchardPaymentTriggerScope(GameState& state);
    ~OrchardPaymentTriggerScope();
    void Dismiss() { m_dismissed = true; }
    OrchardPaymentTriggerScope(const OrchardPaymentTriggerScope&) = delete;
    OrchardPaymentTriggerScope& operator=(const OrchardPaymentTriggerScope&) = delete;
private:
    GameState&       m_state;
    bool             m_outer = false;
    bool             m_dismissed = false;
    std::vector<int> m_untapped;    // Orchards untapped at open (outermost scope only)
    std::vector<int> m_triggered;   // Orchards whose trigger a direct site already resolved
};

bool TapForCostSharedOnce(GameState& state, const ManaCost& cost_in, bool for_creature,
                          std::uint64_t reserved_mask, ManaPool* available,
                          bool honor_legacy_cco);

// The battlefield bit of the active player's UNTAPPED permanent numbered `card_number`, for a
// payment that must not tap the source of the very ability it is paying for -- that source owes its
// {T} to the ability's own cost (Haven of the Spirit Dragon's "{2}, {T}, sacrifice": tap it for the
// {2} and the rebuy is a no-op). Install with dmgev::PayHoldScope: every attempt of the payment,
// the unrestricted one and the backtracker included, then leaves it untapped. 0 when the source is
// absent, already tapped, or past the 64-slot mask (the hold then simply does nothing).
inline std::uint64_t SelfTapSourceHoldBit(const GameState& state, int card_number)
{
    const int n = static_cast<int>(state.battlefield.size());
    for (int i = 0; i < n && i < 64; ++i)
    {
        const Permanent& p = state.battlefield[static_cast<std::size_t>(i)];
        if (p.card.m_number != card_number) { continue; }
        if (p.controller_index != state.active_player_index || p.tapped) { return 0; }
        return 1ull << i;
    }
    return 0;
}

// The card number of the source a SelfTapSourceHoldBit hold is holding for the payment in progress (0 = none).
// Play never reads it -- the hold bit alone is what the payer honours. The mana oracle does: a payment frontier
// records it (ManaPayment.cpp's audit hook, Hook::f_self_tap_src) and the oracle's payment table leaves that source
// out, exactly as the payer does. Without it the table paid Haven of the Spirit Dragon's {2} with the Haven itself,
// a payment after which the rebuy is a no-op, and missed the engine's own outcome (Dragons gate
// claude-queue-20261125a: 3,433 of 3,747 ORACLE-GAPs). Install it with the hold, set only when the hold bit is.
inline thread_local int t_pay_self_tap_src = 0;
struct SelfTapSrcScope
{
    int prev;
    explicit SelfTapSrcScope(int card_number) : prev(t_pay_self_tap_src) { t_pay_self_tap_src = card_number; }
    ~SelfTapSrcScope() { t_pay_self_tap_src = prev; }
    SelfTapSrcScope(const SelfTapSrcScope&) = delete;
    SelfTapSrcScope& operator=(const SelfTapSrcScope&) = delete;
};

// THE effective spell cost (C1 unit 2): spectacle, splice-onto-Arcane combining, affinity,
// Medallion-style colour reduction, and Hinata's per-target discount (fixed-cost spells only --
// {X} spells apply the discount where the chosen X is known). Was a byte-identical twin pair
// (AIEngine::EffectiveCost / TurnSolver's file-static EffectiveCost); both now delegate here.
ManaCost EffectiveSpellCost(const CardDefinition& def, const GameState& state, int copies = 1);
ManaCost BuybackSpellCost(const CardDefinition& def, const GameState& state, int x = 0);
// DELVE (CR 702.66; Treasure Cruise / Dig Through Time). EffectiveSpellCost prices a delve card at its MAX delve
// (cheapest). DelveMaxExile = how many cards that max exiles on this state (min(eligible graveyard cards, the generic
// left after every other reduction)); DelveExileCount = the count a cast pinned to `pin` really exiles (-1 = the
// max; a stale pin larger than the live max clamps -- an earlier in-plan event can only have RAISED the max);
// DelveAddBack = the generic a pinned smaller count pays back in mana on top of EffectiveSpellCost. All 0 for a
// non-delve card.
int DelveMaxExile(const CardDefinition& def, const GameState& state);
int DelveExileCount(const CardDefinition& def, const GameState& state, int pin);
int DelveAddBack(const CardDefinition& def, const GameState& state, int pin);
// Soulfire's declared set, including the human's subset, determines Hinata's discount
// before mana is paid. Other reductions and the generic floor remain shared.
ManaCost SoulfireDeclaredSpellCost(const CardDefinition& def, const GameState& state, int targets);
// Splice reveals other cards still in the actual hand at cast time. Staged exile
// cards can be cast, but are not in hand and cannot be revealed for splice.
bool SpliceHandHasReveals(const GameState& state, const Card& base, int splice_count);
ManaCost EffectiveSpellCostWithBase(const CardDefinition& def, const GameState& state,
                                    const ManaCost& alternate_base);

// Selected additional mana is assembled before increases/reductions (CR 601.2f).
// Printed-mana X is zero under the waiver; additional-life X is a separate rider.
struct FreeCastAdditionalMana
{
    int announced_number = 0; // exact physical self; zero means it is already outside the hand
    int splice_count = 0;
    int replicate_count = 0;
    int strive_targets = 0;
    bool entwine = false;
};
ManaCost EffectiveFreeCastSpellCost(const CardDefinition& chosen_face, const GameState& state,
                                   const FreeCastAdditionalMana& selected = {});

// SURGE (CR 702.117; CardParams::surge_cost -- Fall of the Titans). Live once ANOTHER spell was cast this turn
// (spells_cast_this_turn > 0 when the cost is determined: every cast site counts its own cast AFTER paying).
// EffectiveSpellCost takes the surge cost as its alternate base whenever it is live (no card carries a surge
// rider, so it is strictly cheaper). CastXPips = the {X} count of the cost actually paid: the surge cost's when
// live or `surge_pending` (the enumerator's surge-priced variant, Action::surge_pending, whose subset gate
// guarantees an earlier cast), else the printed one; >= 1. CastBaseCost = the fixed part on the same terms.
// A card without surge_cost: the printed x_pips and EffectiveSpellCost, byte-identical.
bool SurgeCostLive(const CardDefinition& def, const GameState& state);
int  CastXPips(const CardDefinition& def, const GameState& state, bool surge_pending = false);
ManaCost CastBaseCost(const CardDefinition& def, const GameState& state, bool surge_pending);
// THE GRAVEYARD-CAST PRICE (Spirits integrator B, 2026-11-13): what a spell cast FROM THE GRAVEYARD costs --
// a flashback card (Lingering Souls, Faithless Looting) at its flashback_cost, a retrace card (Throes of
// Chaos) and a Lurrus permission cast at the printed cost -- through the same EffectiveSpellCost every
// cast uses. ONE definition for every graveyard-cast site: the enumeration (CollectActions' retrace /
// flashback block and the Lurrus block), the Lurrus site-9 key (CollectActivationKeys), the rollout's
// apply_one and the executor's cast_from_graveyard, so the two worlds cannot price it differently.
// A "spells you cast from your graveyard cost {N} less" effect (Patrician Geist, integrator B2) is applied
// HERE to the result (generic only, floored at 0); the executor's Lurrus cast (CastSpellFromHand with a
// gy_cast_source_id rider) reads this helper too. Byte-identical to the pre-helper sites (copy the definition, swap the
// printed cost for the flashback cost, price it).
ManaCost GraveyardCastSpellCost(const CardDefinition& def, const GameState& state, int copies = 1);
// The "{N} less from your graveyard" total (Patrician Geist's reduces_graveyard_cast_generic, summed over
// the permanents `controller` controls). GraveyardCastSpellCost applies it; exposed for the tests.
int GraveyardCastGenericDiscount(const GameState& state, int controller);
// HUMAN PLAY's graveyard-cast payment demand (MTG_HUMAN_GY_DEMAND, default ON; ManaPayment.cpp has the Spirits
// seed 9 story): adds to nc_pips / cre_pips (W,U,B,R,G) the coloured pips of every graveyard card castable now by
// flashback / retrace, and of the flashback of the spell being paid (PayingSpellCard) when `paying` is its hand
// cost. Uncapped by mana value (ManaPayment.cpp says why). Callers gate on HumanPlayActive(); exposed for the tests.
void HumanGraveyardCastDemand(const GameState& state, int active, const ManaCost& paying,
                              int* nc_pips, int* cre_pips);
bool HumanGyDemandEnabled();
// EMERGE (CR 702.119a + 601.2f; Decimator of the Provinces, Boars I4): the alternative cost
// CardParams::emerge_cost through every reducer (EffectiveSpellCostWithBase -- Herald's Horn applies),
// then reduced by the sacrificed creature's printed mana value off the GENERIC part only, floored at 0
// (the coloured pips are never reduced). `victim_mv` comes from EmergeVictimMv (SpellEffects.h). THE
// one bill every emerge site uses -- enumeration, the cost-recompute sites and both cast paths.
ManaCost EmergeCastCost(const CardDefinition& def, const GameState& state, int victim_mv);

// CR 601.2f FOR {X} SPELLS (Hydras / Gargos, 2026-11-11). EffectiveSpellCost prices the PRINTED cost,
// where X counts as 0, and floors every generic reduction at 0 -- so a reduction bigger than the printed
// generic ("Hydra spells you cast cost {4} less" on {X}{G}{G}) was thrown away, though by 601.2f it
// applies to the TOTAL cost once X is chosen. XSpellUnabsorbedReduction is that discarded part (0 for a
// non-X spell and for every board without a reducer). XCastGenericDiscount is THE ONE generic discount
// every X-cost site subtracts AFTER adding X * x_pips: the floored-away reduction plus Hinata's
// per-target discount (which EffectiveSpellCost already skips for X spells). A single floor at 0 over the
// sum is exact, because the printed generic is 0 whenever the excess is positive. Sites, both worlds:
// AIEngine::CastSpellFromHand, ApplyPlanDirect, SeqWalkFixedOrder, StampM1Hand and every CollectActions
// X branch (max X widens by the excess too). No shipped list before Hydras holds both an {X} spell and a
// generic reducer, so the excess is 0 for every other deck.
int XSpellUnabsorbedReduction(const CardDefinition& def, const GameState& state);
int XCastGenericDiscount(const CardDefinition& def, const GameState& state, int chosen_x,
                         int crackle_targets = -1);

// THE REMAND RIDER's share of a cast's bill (Action::remand_by -- "cast X, then Remand it", one
// combined action): the Remand's own EffectiveSpellCost on this board, so Hinata's per-target discount
// applies to it (it has one target). The enumeration stamps X's cost + this into Action::cost; every
// site that RE-derives a cast's bill from the definition (the rollout's apply_one, the executor's
// CastSpellFromHand, SubsetPayableSequential, BatchPrepayMainCasts, the condemn stamper) adds it here
// too, so all of them pay what the enumeration priced. No-op for an empty name (every other cast).
void AddRemandRiderCost(ManaCost& bill, const GameState& state, const std::string& remand_name,
                       int target_mv = 0, bool buyback = false);

// THE LIBRARY-SEARCH CASTS' share of a land search's bill (Action::library_casts; Panglacial Wurm): the live
// count (LibrarySearchCastCount clamps to the copies still in the library) times the card's EffectiveSpellCost.
// Added by the enumeration and by every site that re-derives a cast's bill, like the Remand rider above.
// No-op for k <= 0, i.e. for every other action.
void AddLibrarySearchCastCost(ManaCost& bill, const GameState& state, int k);
// The same clamp for a bill that is carried, not re-derived (an activation's Action::cost): takes the copies that
// are no longer there back off it.
ManaCost LiveLibrarySearchBill(const GameState& state, ManaCost bill, int k);
// HUMAN PLAY: a land search may be followed by a "cast the Wurm?" prompt the plan knows nothing about, so the search's
// own payment holds the Wurm's cost back like any other unpaid part of the line (best effort: the hold never makes a
// payment fail). A no-op outside human play, for any other card, and with no such card in the library.
class HumanSearchCastHold
{
public:
    HumanSearchCastHold(const GameState& state, const CardDefinition* source);
    ~HumanSearchCastHold();
    HumanSearchCastHold(const HumanSearchCastHold&) = delete;
    HumanSearchCastHold& operator=(const HumanSearchCastHold&) = delete;
private:
    ManaCost m_held;
    bool     m_on = false;
};
// An UPPER BOUND on the mana the active player can still make this turn, for the two gates of the library-search
// casts: which counts CollectActions emits, and whether a fetchland may stay uncracked (LibrarySearchFetchHold). It
// may over-state (the subset payability check is exact) and must never under-state, so anything that could add mana
// and is not modelled here (a ritual, a rock, an untapped land put, ...) returns kLibrarySearchNoBound.
// `playing` = a fetchland being played by the drop under decision: it uses that drop and makes nothing itself.
// `next_turn` = the same question for our next turn (everything untapped, a fresh drop, no float).
constexpr int kLibrarySearchNoBound = 1000000;
int LibrarySearchManaBound(const GameState& state, const CardDefinition* playing = nullptr, bool next_turn = false);

// THE REMAND RIDER's cast + resolution, ONE body for both worlds (the rollout's apply_one and the
// executor's CastSpellFromHand call it right after X's own cast-time block -- X paid with the Remand
// in its bill, X's FireOnCastTriggers / FireProwess done):
//   cast   -- the Remand copy leaves the hand (the cast-copy rule: earliest-expiring staged copy first,
//             else the first), counts as a spell cast (storm, the CFT accumulator, the Irencrag
//             budget, the main-2 stager stamp) and fires ITS cast triggers -- Niv-Mizzet, Parun draws
//             on the Remand exactly as on X;
//   resolve-- top of the stack (LIFO, and the passive opponent never responds): X is put into its
//             owner's hand when `countered` (ReturnCounteredSpellToHand -- the caller removes X from
//             wherever its world holds it; a can't-be-countered X stays and resolves after this),
//             then "Draw a card" through the draw-spell path (DrawIntoHand, HandEntryReason::Draw,
//             the per-turn count and CR 104.3c deck-out -- EffectHandler::ResolveDrawSpell's exact
//             draw), and the Remand goes to the graveyard.
// Returns the hand size just before the draw, so each world reports the drawn cards to its own
// sink (the rollout's viewer draw sink, the executor's game log). `remand_out` gets the Remand card.
std::size_t CastAndResolveRemand(GameState& state, int controller, const CardDefinition& remand_def,
                                 bool post_combat, bool countered, const Card& x_card,
                                 Card* remand_out, int target_mv = 0, bool buyback = false);

// REMAND-ON-REMAND (Action::remand_chain_by; the Cyclone remand ceiling >= 2, USER 2026-10-28), ONE body
// for both worlds, called at the same point as CastAndResolveRemand (X's cast-time block done, X paid
// with BOTH Remands in its bill): Remand A (`a_def`) is cast targeting X -- it leaves the hand (the
// cast-copy rule), counts as a spell cast and fires its cast triggers -- then Remand B (`b_def`) is cast
// targeting A, and B resolves first (CastAndResolveRemand with A as the countered spell): A returns to
// its owner's hand, B draws and goes to the graveyard. A is gone from the stack, so X -- never countered
// -- stays on the stack and resolves normally after this (the caller's normal resolution path, exactly
// the can't-be-countered shape). Returns the hand size just before B's draw. The caller has verified two
// copies in hand (A and B may share a name); `a_out` / `b_out` get the two cards.
// Is a Remand-on-Remand rider LIVE for this cast? `a_name` = the Remand that targets X (Action::remand_chain_by),
// `b_name` = the one that targets A (Action::remand_by); both must be Remand-type cards with a copy in hand other
// than X's own card (`x_number`) -- two copies when they share a name -- and a cast restrictor must leave three
// casts (X, A, B). Returns A's definition, or null (the whole rider is then void and X is cast plainly). The one
// predicate both worlds read (the rollout's apply_one, the executor's CastSpellFromHand).
const CardDefinition* RemandChainLive(const GameState& state, int controller, const InternedName& a_name,
                                      const InternedName& b_name, int x_number);

std::size_t CastAndResolveRemandChain(GameState& state, int controller, const CardDefinition& a_def,
                                      const CardDefinition& b_def, bool post_combat,
                                      Card* a_out, Card* b_out);

// Apply a Ragemonger-style COLOURED pip reduction to `cost`: one plain pip of each of the
// reduction's coloured pips comes off (floored at 0, generic untouched), consuming a PLAIN pip
// before retiring a hybrid entry (see the hybrid note at the EffectiveSpellCost call site). Shared
// by EffectiveSpellCost (reducer already on the battlefield), the enumerator's same-turn credit
// (reducer entering in the same subset, by cast or by Vial), and CheckLine's declared-order walk.
void ApplyColoredPipReduction(ManaCost& cost, const ManaCost& reduction);

// THE cast-order comparator and its opaque-set guard (C1 unit 3): provider RANK first, then
// cheapest-first among mana accelerants by the action's ACTUAL cost; the reorder is skipped
// entirely for sets containing a mid-turn re-solve breakpoint (OrderingOpaque -- the search owns
// that ordering). Was a byte-identical twin pair (TurnSolver statics / AIEngine's CastOrderLessAI
// and OrderingOpaqueAI kept in lockstep by comment); both now share these definitions.
bool CastOrderLess(const GameState& state, const Action& a, const Action& b);
// THE SCALED-LAND GROWER ORDER (Merfolk Turns ENUM-GAP, 2026-11-21): when the order holds a creature cast that grows an
// untapped scaled land (Three Tree City naming its type), put the creature casts cheapest-first among CastOrderLess
// TIES, every other position kept.
// The enumeration's rescue (SubsetPayableWithFilters) already walks growers this way. Returns true when `order` moved.
// Read by the apply decider's fallback (MTG_SCALED_GROWER_DECIDER).
bool ScaledLandGrowerOrder(const GameState& state, const std::vector<Action>& acts, std::vector<int>& order);
// The per-action key CastOrderLess ranks by: CastOrderLess(s, a, b) ==
// CastOrderLessRanked(s, a, CastOrderKeyOf(s, a), b, CastOrderKeyOf(s, b)), so a caller sorting many
// casts can compute each key once.
int  CastOrderKeyOf(const GameState& state, const Action& a);
bool OrderingOpaque(const std::string& name);

// GRAVEYARD CASTS RIDE THE CAST SEQUENCE (Spirits integrator E2, 2026-11-13;
// docs/design/graveyard-cast-search-holes-deferred.md section 3). A graveyard cast (flashback, a Lurrus
// permission cast) is sequenced at its card's CastOrderRank in every RANK-ORDERED cast section of BOTH
// apply worlds -- exactly as Aether Vial puts ride it (USER 2026-10-06) -- instead of trailing every hand
// cast. Before this, "flashback Lingering Souls (two Spirit tokens), then Millicent two cheaper by
// affinity" was unfindable at any budget: the plan menu offered both casts but both worlds realised
// Millicent first. It TRAILS still (the old pass, unchanged) when:
//   * the section is not rank-ordered (an explicit / searched order, or an opaque set without
//     OpaqueCastOrderActive -- callers gate that);
//   * the card is a breakpoint class (OrderingOpaque: retrace, draw, cascade...; or
//     TurnSolver::ParamKeyedDrawClass) -- its draw partitions the section, and at the end of the section
//     the partition drops nothing (Faithless Looting's flashback, Throes of Chaos's retrace);
//   * the card READS the graveyard (tutor_from_graveyard, Mystic Retrieval): a hand cast earlier in the
//     plan can only add targets, so the end of the section dominates.
// MTG_GY_CAST_IN_SEQUENCE=0 restores the trailing pass for every graveyard cast (A/B lever, default ON).
bool GyCastInSequenceEnabled();
bool GyCastRidesCastSequence(const GameState& state, const Action& a);
// Append every graveyard cast of `acts` that rides the sequence to `order` (the caller decides whether
// the section is rank-ordered). Shared by every ordered section in both worlds.
void AppendSequencedGyCasts(const GameState& state, const std::vector<Action>& acts, std::vector<int>& order);
// Is the action at `i` a graveyard cast this section sequences (a member of `order`)? The trailing
// graveyard pass of the same section skips exactly these.
bool OrderHoldsGyCast(const std::vector<Action>& acts, const std::vector<int>& order, std::size_t i);
// STRUCTURAL, last (inside ApplyPayableCastOrder / ApplyPayableCastOrderAt): a graveyard cast of a name
// with no copy in the graveyard yet at its position (integrator B's PENDING flashback of a card the plan
// casts from hand this main) moves to just after the hand cast that puts the copy there. The rank sort
// already does this (same card, same rank, plan order); this keeps it true under any later reorder.
void ApplyGraveyardCastDependencyOrder(const GameState& state, const std::vector<Action>& acts,
                                       std::vector<int>& order);

// The deck's SET-level arrangement of a comparator-sorted cast order (DecisionProvider::
// ArrangeCastOrder; a no-op for every provider that does not override it). Called right after the
// CastOrderLess sort at every site that realises or projects a cast order -- the executor
// (AIEngine::TakeTurn main plan + breakpoint continuation), the rollout apply (ApplyPlanDirect),
// the enumeration's sequential-payability walk and the canonical-order report -- so they agree.
void ApplyDeckCastArrangement(const GameState& state, const std::vector<Action>& actions,
                              std::vector<int>& order);

// Does this deck sequence its SACRIFICE-A-LAND casts (Shard Volley) inside the ordered cast sequence
// (DecisionProvider::SacLandCastsInOrder)? The one shared read for every site that builds a cast order
// -- both apply worlds and the projections -- so they cannot disagree. False for every deck but burn
// under MTG_BURN_ORDER.
bool SacLandCastsInOrder(const GameState& state);

// The spectacle-live cost of a spectacle card (CR 702.137a, an alternative cost, which still takes cost
// increases -- CR 118.9d): EffectiveSpellCost's own spectacle branch, without the "has an opponent lost
// life" test. Shared by the SPECTACLE PLAN CREDIT (MTG_SPECTACLE_PLAN_CREDIT, EngineFlags.h), so the
// two subset evaluators price the credited cast exactly as the payment will. Precondition: the card has
// a spectacle cost.
ManaCost SpectacleLiveCost(const CardDefinition& def, const GameState& state);

// The MAIN-2 STAGER stamp (GameState::m2_stage_turn): call at the CAST of a spell in the post-combat
// main, in both worlds (TurnSolver's apply_one, AIEngine::CastSpellFromHand). Records the first
// stages_cards cast of this turn's main 2 and the deck cards already staged at that moment, ONLY when
// the provider restricts main 2 (RestrictsMain2Casts) -- a no-op for every other deck and card.
void NoteMain2StagerCast(GameState& state, const CardDefinition& def);

// The same comparator with the two SORT KEYS supplied by the caller. CastOrderLess is this
// function with the keys read from the provider; the ladder below passes an EFFECTIVE key instead,
// so a spell walked down its range sorts at its new position without a second comparator to keep
// in lockstep with this one.
bool CastOrderLessRanked(const GameState& state, const Action& a, int key_a,
                                                 const Action& b, int key_b);

// The name tie-break of a TOTAL deck order (DecisionProvider::CastOrderTotalByName): a < b by the
// name of the card each cast's order derives from. Always false unless the provider opts in, so a
// site that sorts on the bare rank can call it as its tie-break and stay byte-identical elsewhere.
bool CastOrderNameTieLess(const GameState& state, const Action& a, const Action& b);

// THE cast sort key: the provider RANK, with the card's natural main PHASE folded in as the
// tie-break beneath it.
//
//   USER 2026-08-18: "Generally, m1 cards should be first in the order if there is no reason to
//   do it otherwise."
//
// The rank IS "a reason to do it otherwise", so it stays the primary key and the phase only
// separates cards the rank ties -- Ignoble Hierarch (m1) ahead of Birds of Paradise (m2), both
// rank-10 dorks. This is also the only way the m1/m2 classification reaches play at all today:
// the pre-combat Main2 FILTER is opt-in per provider (ClassifiesMainPhases) and no provider opts
// in, so without this the phase column is advisory. Gate: MTG_ORDER_M1_FIRST. Off -> the phase
// term is constant and the key is the rank scaled, which orders identically to the bare rank.
int  CastOrderKey(const GameState& state, const CardDefinition* def, int rank);
bool OrderM1FirstEnabled();   // MTG_ORDER_M1_FIRST

// ---- The cast-order RANGE and its fallback ladder (step 2 of the USER's design) ---------------
// docs/design/cast-order-ideal-with-ranges.md:
//
//   "We only search order in order to ensure our ideal order can be cast and choose a less ideal
//    order if not. ... It should be from ideal -> cost-efficient."
//
// A spell that affects affordability does not get a position, it gets a RANGE. `ideal` is where
// the ordering principles want it (draw first, reducer before the reduced, enabler before the
// payoff); `cost_efficient` is the un-promoted rank, which is the order that is known to pay
// because it is the order the engine has always used. ideal == cost_efficient for every card
// with no promotion, and that is every card when MTG_IDEAL_ORDER is off -> the ladder is inert.
struct CastOrderRange
{
    int  ideal          = 0;
    int  cost_efficient = 0;
    bool Ranged() const { return ideal < cost_efficient; }
};
CastOrderRange CastOrderRangeOf(const GameState& state, const CardDefinition& def);
bool           CastOrderRangeEnabled();   // MTG_ORDER_RANGE

// Step 3: does the OPAQUE apply path order its casts, instead of keeping plan order? This is what
// gives the range a domain -- every promoted card in the database is OrderingOpaque (verified over
// cards.json: 11 promoted cards, 0 of them clean), so with the opaque path in plan order the
// ladder above can never fire. Retiring the bail-out does NOT mean routing these sets down the
// clean branch: the breakpoint / staging machinery lives in the opaque one and must stay. Only the
// ORDER of the non-enabler casts changes. MTG_ORDER_OPAQUE, default off.
bool OpaqueCastOrderEnabled();

// The one gate BOTH apply paths (executor TakeTurn / rollout ApplyPlanDirect) read for the
// opaque rank-sort: the global measurement arm (MTG_ORDER_OPAQUE) or the state's provider having
// adopted the reviewed full order (DecisionProvider::OrderOpaqueCastsByRank -- Mirrorwing's
// MTG_MW_ORDERED). One shared reader so the two worlds cannot drift (the EngineFlags lockstep
// rule, applied to a provider hook).
bool OpaqueCastOrderActive(const GameState& state);

// THE fallback ladder. `order` holds indices into `actions` already sorted the way the caller
// sorts today; on return it is the IDEAL order, with each ranged spell walked toward its
// cost-efficient end only as far as paying for the line requires. Never reorders a spell that has
// no range, never makes a payable line unpayable (its terminal rung is the cost-efficient order),
// and returns `order` untouched when the lever is off, when no spell in the set has a range, or
// when the set's costs cannot be projected (see the definition).
void ApplyCastOrderRangeLadder(const GameState& state, const std::vector<Action>& actions,
                               std::vector<int>& order);

// MTG_MINT_CREDIT_EXACT -- does a Treasure MINTER in `actions` join the enabler HOIST, right after
// the copy magnets? The funding ladder (CastOrderFallbackRanks 15 -> 13 -> 6) walks a minter no
// earlier than the ordered set, which is AFTER every hoisted enabler (bodies, Heroism, Libation,
// Twinflame), so a mint could never pay for one of them at the base while the post-mint re-solve
// did it freely (mirrorwing seed 700693 T3: Gold Rush, then a second Frontline Heroism off its two
// Treasures). USER 2026-08-18: Gold Rush "should go after the Magnets at the earliest, but
// preferably you would be able to wait" -- so the earliest slot is taken ONLY when the late slots
// cannot pay: the base pool cannot cover every hoisted enabler PLUS the (cheapest) minter, but can
// cover the magnets plus that minter. Shared by ApplyPlanDirect and AIEngine::TakeTurn (lockstep);
// the enumerator's mint-credit precondition mirrors it. False with the lever off -> byte-identical.
bool MintHoistAfterMagnets(const GameState& state, const std::vector<Action>& actions);
// The hoist's sort key under that rule: a hoisted minter sits between the magnets (5) and every
// other enabler. rank*2 for enablers, 11 for the minter (magnets 10, Heroism 12, creatures 20 ...).
int  HoistSortKey(const GameState& state, const Action& a, bool minter_hoisted);
// MTG_MINT_CREDIT_EXACT -- WHERE A HOISTED MINTER GOES (2026-09-22). MintHoistAfterMagnets says
// whether the minter joins the hoist; this says where. "Right after the magnets" (HoistSortKey 11)
// was the EARLIEST legal slot, and it threw away every body the base pool could still have put
// down before the fan-out -- Frontline Heroism above all, whose Soldiers are copies AND Treasures
// under a magnet. Mirrorwing 2HG seed 1012 T4 (smoke d3 gi11): {Heroism, Gold Rush@Dragon,
// Hierarch, Fists} on five mana is Heroism, then Gold Rush minting FOUR, then Hierarch + Fists off
// three of them; hoisted to 11 the Rush preceded the Heroism, minted one, and once the mint credit
// had closed the Treasure breakpoint the T4 kill was unreachable at any budget. USER 2026-08-18:
// the minter "should go after the Magnets at the earliest, but preferably you would be able to
// wait" -- so it waits for the LONGEST PREFIX of the hoist (HoistSortKey order, magnets first) the
// base pool pays together with the minter itself, and stands down only before the enabler that
// would make it unpayable; that enabler is then funded by the mint, after it. `ena` = the hoist
// (indices into `acts`) already sorted by HoistSortKey(.., true); rewritten in place. A second
// minter walks the same prefix with the first already in it (its own mint is not credited to the
// prefix: the safe direction). Shared by ApplyPlanDirect and AIEngine::TakeTurn (lockstep); the
// enumerator's Heroism credit reads the same prefix (MintHoistPrefixHeroism). No-op without a
// hoisted minter -> byte-identical with the lever off.
void PlaceHoistedMinters(const GameState& state, const std::vector<Action>& acts, std::vector<int>& ena);
// The hoist's minter test (a paid, non-alternate hand cast whose card creates Treasures) -- the
// predicate PlaceHoistedMinters splits on, exported for the base-pool prefix prepay
// (TurnSolver::BatchPrepayMintPrefix) so both read the same set.
bool HoistedMinterCast(const Action& a);
// The pricing twins' read of PlaceHoistedMinters: of the subset's hoisted casts (`hoisted` =
// indices into `cands`, any order), which Frontline Heroisms PRECEDE the first minter. Every one
// of them when the base pool pays all of them plus the minter (the reviewed order: the minter sits
// in the late slot after the whole hoist), else those in the longest HoistSortKey-ordered prefix
// the pool pays with the minter. Out: their copy count (frontline_copy_tokens) and ETB bodies
// (etb_self_creates_tokens). Returns false when not even the magnets plus the minter are payable
// (the hoist would not fire and the late slot cannot pay either: nothing precedes, no credit).
bool MintHoistPrefixHeroism(const GameState& state, const std::vector<Action>& cands,
                            const std::vector<int>& hoisted, const ManaCost& first_mint,
                            const ManaPool& pool, int& copies, int& bodies);
// MTG_MINT_CREDIT_EXACT -- does this plan mint Treasures its own later casts can CRACK this turn?
// True when some cast carries a stamped mint (Action::mint_gain > 0) and the minted Treasures are
// same-turn mana under the fresh-hold doctrine (a magnet or Heroism live, a magnet in the plan, or
// the plan's fresh-spend tag). The whole-turn prepay reads it: its hold ladder judges "payable
// without the dork" against the turn's BOARD sources only, so a line the mint would fund past the
// hold releases every hold and taps the pump target -- the very body the trick lands on -- while
// the per-cast payer, meeting the Treasures once they exist, cracks one and keeps the body up
// (mirrorwing seed 701456 T3: {Forest, Gold Rush x2} tapped the Mystic for the second Gold Rush,
// 11 damage; Gold Rush then Mountain + Treasure is 20 and the kill). False with the lever off.
bool MintLineCanCrack(const GameState& state, const std::vector<Action>& actions);

// THE ENABLER/WIPE RECHECK -- the one line in the suite that a cast-ORDER cannot express.
//
//   USER 2026-08-18: "One tricky thing about this deck is that Tainted Remedy + Reverent Silence
//   + Tainted Remedy + Reverent Silence is an actual play that interferes with the order a bit."
//   ... "So essentially we are allowed to recheck Tainted Remedy + Reverent Silence at the end
//   of the list."
//
// Reverent Silence's alt cost gifts the opponent 6 life, which a Tainted Remedy flips into 6
// damage -- and its effect then DESTROYS that Remedy. So a second Silence needs a second Remedy
// resolved after the first wipe. A rank is a total order on card TYPES and cannot alternate two
// of them, so a rank sort emits Remedy, Remedy, Silence, Silence: the first wipe kills BOTH
// Remedies and the second Silence gifts 6 life UNBACKED (the guards then decline it, and the
// deck loses 6 damage it was entitled to).
//
// The USER's resolution is a second PASS rather than a cleverer rank: run the order once, then
// re-offer the enabler/wipe pair at the end for the copies that are left. It is a permutation of
// casts the plan already holds -- nothing is added, nothing is dropped. Gate: MTG_ORDER_RECHECK.
void ApplyEnablerWipeRecheck(const GameState& state, const std::vector<Action>& actions,
                             std::vector<int>& order);

// ETB-TREASURE FUNDING ORDER (MTG_ETB_TREASURE_SPEND). A cast of an enter-trigger Treasure maker
// (Corsair Captain -- Action::rock_mana stamped at enumeration) funds the casts AFTER it with a
// fresh-hold-exempt Treasure, and the enumerator credits exactly that. The generic rank puts the
// maker in the creature tier with no preference, so a plan priced "Corsair, then the 1-drop off its
// Treasure" could apply the 1-drop first and strand the Corsair. When -- and ONLY when -- the given
// order does not project payable (FirstUnpayablePos) while the order with every maker hoisted to
// the front (stable within each group) does, `order` becomes that order; otherwise it is untouched.
// Need-gated so the reviewed order survives every turn the Treasure is not needed (a Forerunner of
// the Coalition before a Pirate still drains). Called by BOTH apply worlds at every site that sorts a
// cast order (ApplyPlanDirect / AIEngine::TakeTurn, main plan and breakpoint continuation), and by
// the enumeration's sequential-payability rescue, so all three agree. No stamped maker -> a no-op.
void ApplyEtbTreasureFundingOrder(const GameState& state, const std::vector<Action>& actions,
                                  std::vector<int>& order);

// PAYABLE-ORDER FALLBACK (MTG_PAYABLE_ORDER, per-job heurarm; DEFAULT OFF). Generalises the maker
// hoist above to a reveal-aware projection (a "reveal a <subtype> card or pay" cast -- Daring
// Buccaneer -- is charged its surcharge once no other subtype card is left in hand at its position):
// the given order stands whenever it projects payable; otherwise the maker hoist, then the nearest
// permutation of the same casts that projects payable; none -> untouched. Lever OFF -> exactly
// ApplyEtbTreasureFundingOrder. The ONE decider for the realised hand-cast order: both apply worlds
// call ApplyPayableCastOrder at every cast-order sort site; the enumerator calls the ...At form
// (its node state still holds the cards Vial puts / suspend / channel remove first: `hand_exits`;
// a Vial-put ETB Treasure maker's Treasure: `extra_wild`) from SameSubsetRevealSurcharge and the
// sequential-payability retry, so the subset it prices is the order the apply realises.
// MTG_PAYABLE_ORDER_RITUALS (default ON): ApplyPayableCastOrder (the apply form ONLY) also takes an
// order holding a producing cast the walk credits (ritual / same-turn rock / spendable mint) -- an
// unpayable ritual chain or an opaque set cast in hand order is rescued; the enumerator's ...At form
// keeps the maker / reveal domain, so subset admission is unchanged.
// See ManaPayment.cpp for the search order. MTG_PAYABLE_ORDER_STATS prints fire counts at exit.
bool PayableOrderOn();
// ---- MTG_SAC_FODDER_MENU: sac-for-mana fodder an outlet CAST IN THE SAME PLAN makes available ----------------
// (docs/design/sac-fodder-menu-2026-11-18.md). The §2b payer eats a legal body through a LIVE outlet (Skirk
// Prospector, Utopia Mycon); these let the plan menu (EnumeratePlansCore) and the apply's payable-order walk
// (PayableCastOrderCore) see the outlet the plan itself puts in, and the bodies the plan itself adds.
bool SacFodderMenuOn();        // MTG_SAC_FODDER_MENU (ADOPTED 2026-11-23, default ON; =0 disables)
bool SacFodderMenuLeverOn();   // the lever itself, whatever the context (SacFodderMenuOn() also stands it down beyond the horizon)
bool SacFodderNeededOnlyOn();   // MTG_SAC_FODDER_NEEDED_ONLY (default ON under the lever)
bool SacFodderInertPruneOn();  // MTG_SAC_FODDER_INERT_PRUNE (default ON under the lever)
bool SacFodderWaveOn();        // MTG_SAC_FODDER_WAVE (default ON under the lever)
bool SacFodderStagePlayoutOn();   // MTG_SAC_FODDER_STAGE_PLAYOUT (default ON under the lever)
// Does this action put a permanent onto the battlefield (cast, Vial, Bronze put, retrace)?
bool SacFodderPutKind(const Action& a);
// The legal fodder bodies this action adds for an outlet with params `op`: its own body (a matching
// creature; not the outlet itself under "Sacrifice ANOTHER") plus its matching ETB tokens.
int  SacFodderBodies(const Action& a, const CardParams& op);
// The outlet a plan of `acts` would make live: the first outlet put among them, when NO outlet is live
// yet and the payer would eat through it (the LiveSacPayOutlet gates: lever on, not human play, no
// fodder-free scope, no death that pays). nullptr otherwise.
const CardDefinition* PlanSacOutletDef(const GameState& state, const std::vector<Action>& acts);
// The enumeration's FODDER WALK GATE (EnumeratePlansCore, a plan the board provably cannot pay without eating): does
// SOME order of the casts `order` (indices into `acts`) pay under the apply's own decider -- the board alone, then
// the fodder walk (PoSacFodderWalk), then the unlock-order fallback? true when not judged (fewer than 2 or more than
// 7 casts, no fodder model): only a subset the apply provably cannot realise in full is refused.
bool SacFodderSubsetOrderPays(const GameState& state, const std::vector<Action>& acts, const std::vector<int>& order);
// Both forms END with ApplyAttachSpellDependencyOrder (below), so every cast-order sort site in both
// apply worlds realises the attach-spell dependency whatever rank, arrangement or payable rescue
// produced the order.
void ApplyPayableCastOrder(const GameState& state, const std::vector<Action>& actions,
                           std::vector<int>& order);
void ApplyPayableCastOrderAt(const GameState& state, const std::vector<Action>& actions,
                             std::vector<int>& order, const std::vector<InternedName>& hand_exits,
                             int extra_wild);

// ---- ATTACH-SPELL DEPENDENCY ORDER (Magnetic Theft) -- STRUCTURAL, not a heuristic ---------------
// A Magnetic Theft whose Equipment target (Action::attach_equip_hand) or creature target
// (Action::trick_hand_target) is cast by the SAME plan must resolve AFTER that cast: before it, the
// target does not exist and the spell does nothing (CR 608.2b). So this is a legality constraint on
// the realised order, not a preference, and it must hold under ANY cast-order rank -- the deck's
// USER-reviewed order included (the IsAuraOnNewCreature precedent). Each such Theft is moved to just
// after the FIRST cast of every target it depends on (minimal displacement, stable otherwise -- a
// Theft that already follows its targets is untouched). Thefts never depend on each other, so one
// pass settles it. No dependent Theft in `order` (every deck without the card) -> a no-op.
void ApplyAttachSpellDependencyOrder(const std::vector<Action>& actions, std::vector<int>& order);
// True iff `acts`, IN THIS ORDER, cast a dependent Theft before every cast its target needs -- the
// check the human-play cast-ORDERING search uses to drop an ordering (OrderingPlacesAuraBeforeCreature's
// shape). The explicit route plays a searched order verbatim, so the fix above never reaches it.
bool OrderingPlacesAttachSpellBeforeTarget(const std::vector<Action>& acts);

// ---- CONVOKE ARRIVAL DEPENDENCY ORDER (Markov Baron; Vampires sweep item B) -- STRUCTURAL -----------
// A creature-spell convoke cast whose arm counts bodies the SAME plan puts onto the battlefield first
// (Action::convoke_plan_pip / convoke_plan_other: that many pip-coloured / other creature arrivals --
// hand casts and Vial puts of creatures) must be cast AFTER those arrivals, or its bodies do not exist
// and the cast taps fewer (pays more, or drops). A legality constraint on the realised order of that
// variant, the attach-spell precedent: each such cast moves to just after the earliest position where
// enough arrivals of each class precede it (minimal displacement, stable otherwise). Arms with no plan
// need -- every other deck, every other Baron arm -- are untouched (no-op). Both forms of
// ApplyPayableCastOrder end with it, after the attach dependency.
void ApplyConvokeArrivalDependencyOrder(const std::vector<Action>& actions, std::vector<int>& order);
// True iff `acts`, IN THIS ORDER, cast a plan-body convoke arm before the arrivals it counts on -- the
// human-play / searched cast-ORDERING expansion drops such an ordering (the explicit route plays it
// verbatim, so the fix above never reaches it).
bool OrderingPlacesConvokeBeforeArrivals(const std::vector<Action>& acts);

// ---- The EXACT order walk (docs/design/dragonstorm-user-cast-order.md) ------------------------
// FirstUnpayablePos's walk plus the four SAME-TURN terms a ritual-combo turn's order turns on, every
// one POSITIONAL (it depends on what was cast before it in this order, which a stamped Action::cost /
// ritual_float cannot carry):
//   * a colour cost reducer (reduces_spell_color: Ruby Medallion) cast EARLIER discounts each later
//     spell of its colour by 1 generic (floored at 0) -- the stamped cost only knows the reducers
//     already on the battlefield;
//   * a graveyard-escalating ritual (ritual_float_gy_self_bonus: Rite of Flame) floats +1 per
//     same-name copy cast EARLIER (stamped at the plan-start graveyard);
//   * an impulse-exile spell cast FROM HAND (Apex of Power) floats impulse_float_amount (the executor
//     casts an expiring STAGED copy first, and a cast off the exile floats nothing);
//   * a max_casts_after cast (Irencrag Feat) allows only that many casts after it, on top of any
//     restriction already live this turn (casts_remaining_this_turn); an impulse-exile cast under
//     that cap (Irencrag -> Apex, the trap the USER ruled out) is refused;
//   * a SPLICED cast needs its k revealed copies still in hand (same-name casts before it have left);
//   * the generic is paid line-aware: out of each colour's surplus over the pips still owed first.
// Returns the first ORDER POSITION that cannot be paid / cast, -1 when every cast pays. Same
// aggregate-pool colour semantics as FirstUnpayablePos (AvailableManaPool, which holds the float).
int ExactOrderFirstUnpayable(const GameState& state, const std::vector<Action>& actions,
                             const std::vector<int>& order);
// The same walk run the way the executor runs a list: a cast that cannot be made is SKIPPED (it stays
// in hand) and the walk goes on. `paid[k]` = 1 when order position k is made. Returns the first failure.
int ExactOrderPaidMask(const GameState& state, const std::vector<Action>& actions,
                       const std::vector<int>& order, std::vector<char>& paid);
// The same exact walk with LIFE-SCALED sources credited exactly whatever the provider says
// (DecisionProvider::LifeScaledManaInOrderWalk -- ExactOrderFirstUnpayable / ExactOrderPaidMask read the
// hook): every untapped mana_per_life_gained source (Accomplished Alchemist) is held out of the pool and
// tapped LATE, only when a cast cannot otherwise be paid, for max(1, life gained by then) of one colour,
// the walk adding each earlier cast's lifegain (storm copies included). `scaled_early` (may be null) is
// set when such a source had to tap at or before the order's LAST lifegain cast. Returns the first
// unpayable position, -1 when every cast pays.
int LifeScaledOrderWalk(const GameState& state, const std::vector<Action>& actions, const std::vector<int>& order,
                        bool* scaled_early);

// BREAKPOINT LEFTOVERS (DecisionProvider::MergesBreakpointLeftovers; docs/design/dragonstorm-user-cast-
// order.md). When a breakpoint fires in the middle of a cast list, the list's remaining casts (the
// `leftovers`) used to be cast AFTER the continuation the breakpoint re-solved -- after its Dragonstorm.
// This orders them TOGETHER with the continuation's casts by the deck's order (comparator, set
// arrangement, payable fallback) and, when that union costs no continuation cast its payment (judged
// with ExactOrderPaidMask against the continuation alone), rewrites `cont` to the union in that order.
// Otherwise the leftovers are CARRIED: appended after the continuation's own casts, so a later breakpoint
// inside the continuation (a second Apex) takes them as its own leftovers and orders them again with the
// mana its exile brings -- and with none they are cast after, as before. Either way cont_searched = true
// (both apply worlds replay the vector verbatim). A leftover the continuation already casts is matched
// by name and not added twice. Returns true when the caller must stop its own list (leftovers
// non-empty: they now live in the continuation); false when there were none.
bool MergeBreakpointLeftovers(const GameState& state, std::vector<Action>& cont, bool& cont_searched,
                              const std::vector<Action>& leftovers);

// MTG_USER_ORDER_TRACE (DIAGNOSTIC ONLY, default OFF, a cached static -> zero cost off): the audit
// instrument for the USER's Dragonstorm cast order. Prints one [uo-order] line per executor cast-order
// decision -- the order, whether it pays under the exact walk (and under FirstUnpayablePos), the first
// Ruby Medallion's position and the EARLIEST slot at which it keeps the whole order payable -- keyed
// by the game seed. AIEngine prints the matching [uo-cast] line per real cast. =2 adds a [uo-state]
// line per decision (hand with staged copies starred, the pool by colour, the cast cap). Read-only.
// The audit script that reads them: docs/design/dragonstorm-user-cast-order.md.
bool UserOrderTraceOn();
void TraceUserCastOrder(const GameState& state, const std::vector<Action>& actions,
                        const std::vector<int>& order, const char* route, bool pre_combat);

// MTG_ORDER_RECHECK. Shared with the ENUMERATION guard (SubsetHasUnbackedAltPayload), which may
// only admit a replacement-enabler subset when this ordering pass is there to alternate it.
bool OrderRecheckEnabled();

// THE accounting mana pool (C1 unit 4): everything the active player's untapped sources could
// produce this phase, plus the turn-scoped floating reserve. Was a byte-identical twin pair
// (TurnSolver's file-static BuildPool / AIEngine::BuildAvailableMana); both sides now call this.
// `skip`, when non-null, EXCLUDES that one permanent's contribution -- the "what would I still be
// able to pay if this source were tapped?" question. Used by the combat hold-back rule to tell a
// dork whose mana is actually funding a play from one whose tap nothing needs. nullptr (the default,
// and every pre-existing call site) is byte-identical to the original.
// (core/SpellEffects.h forward-declares this WITHOUT the default -- the default may be given only
// once, and this header is the canonical declaration everything else includes.)
ManaPool AvailableManaPool(const GameState& state, const Permanent* skip = nullptr);

// AvailableManaPool minus every untapped ATTACK-CAPABLE creature source with effective power > 0
// (lords/domain pump included) -- the "what can I pay WITHOUT costing an attack?" pool. Built for
// the FiveColour Unite-the-Coalition phase rule (USER 2026-08-19: first main is ideal only when
// it "won't tap a Faeburrow that could attack"); a 0-power Birds still counts as payable mana,
// matching the dork-attack doctrine that a 0-power no-trigger creature never attacks anyway.
ManaPool AvailableManaPoolNoAttackers(const GameState& state);

// THE public payment entry (C1 unit 5). Mana-source RESERVATION ("leaving sources up"): FIRST try
// to pay while HOLDING the special sources (dorks / {C}-manlands / depletion) untapped; only if the
// cost cannot be met without them fall through to the normal payment. Slack-only, so it is weakly
// dominant. MTG_NO_RESERVE -> mask 0 -> a single normal attempt. Was a twin pair
// (AIEngine::TapForCost / TurnSolver's TapForCostDirect) differing only in the `available`
// accounting snapshot; parameters as in TapForCostSharedOnce (executor: &pool,false;
// rollout: nullptr,true).
// MTG_AURA_HOST_LINE_KEEP: false when hiding a land Aura's declared host (`host_num`) while it pays `bill` strands the
// rest of the applying line (g_line_unpaid_cost net of `bill`) and paying it unheld would not -- every host-hold cast
// site (executor, rollout apply, both payability walks) consults it before reserving. True (hold) otherwise.
bool AuraHostHoldKeepsLine(const GameState& s, const Card& aura, int host_num, const ManaCost& bill, bool for_creature);
bool TapForCostShared(GameState& state, const ManaCost& cost_in, bool for_creature,
                      ManaPool* available, bool honor_legacy_cco);
// ---- THE ATTACK RELEASE'S HOLD (MTG_LINE_PAYER_ATTACK; TurnSolver.cpp, "THE ATTACK RELEASE") ----
// The release re-applies a pre-combat plan with a hold armed on the apply's own board: every OUTERMOST payment on that
// board (TapForCostShared, and the joint prepay TurnSolver::BatchPrepayMainCasts) first pays with the longest prefix of
// `order` (the intended attackers, most valuable first) held -- tapped for the span of the payment, as PayHoldingSet
// holds -- dropping the least valuable until it pays, and pays unheld when none does. That is the OFFER: what the payer
// can leave untapped while it pays the plan. The release then keeps the re-applied line only if it realises the plan
// identically and deals more damage (TurnSolver.cpp). Payments on any other board (walks, scratch copies) are untouched.
namespace atkpay
{
struct Hold
{
    const GameState* board = nullptr;
    std::vector<int> order;     // card numbers, most valuable first
    int depth = 0;              // the hold's own trial payments re-enter the payer unheld
    long long held_pays = 0;    // payments that paid with at least one creature held
};
inline thread_local Hold* t_hold = nullptr;
inline bool HoldHere(const GameState& s) { return t_hold != nullptr && t_hold->board == &s && t_hold->depth == 0; }
// `pay` makes the payment on the board it is given; a failed trial is rewound to the board as the payment found it.
bool HoldPay(GameState& state, const std::function<bool(GameState&)>& pay);
}   // namespace atkpay
// ---- THE LIFE RELEASE'S HOLD (MTG_LINE_PAYER_LIFE; TurnSolver.cpp, "THE LIFE RELEASE") ----
// The release re-applies a plan whose payments cost life (a painland's coloured mode, Ancient Tomb, City of Brass, a
// horizon land, Thran Portal) with the hold armed on this thread: the payer's per-pip greedy (TapForCostDirect) ranks
// every tap that costs life for THIS pip behind every tap that does not, in every band (a painless mana creature now
// outranks a painland's coloured mode, and Ancient Tomb's {C}{C} hurts for a generic pip too). An ORDER, never a filter:
// a pip only a painful source can pay is still paid, and the line payer's backtracker still repairs a cast the re-apply
// strands. The release keeps the re-applied line only if it realises the plan identically at less life (TurnSolver.cpp).
// Counters (this thread, never reset; the release reads deltas):
//   t_pain -- life paid by unarmed mana taps (ManaPayment.cpp tap_source; a greedy attempt it rolls back takes its bumps of
//             t_pain and t_alt back with the life);
//   t_alt  -- greedy picks, outside the hold, where the chosen tap cost life while a painless candidate for the same pip
//             existed. The hold changes the greedy's pick only at such a pip, so a line with none re-makes itself under
//             the hold: the release skips the re-apply (MTG_LINE_PAYER_LIFE_ALWAYS=1, diagnostic, re-applies anyway).
//             The joint solve (TapForCostBacktrack) bumps it too after a solve that cost life (SpellEffects.cpp).
//   t_nobatch -- the release's second held pass: the whole-turn joint prepay (BatchPrepayMainCasts) declines, so the
//             casts pay one at a time in the plan's order and a mana creature cast earlier in the line (or a scaled dork
//             grown by it) can pay a later cast -- the payer's own per-cast route, never a new order.
namespace lifepay
{
inline thread_local int t_hold = 0;
inline thread_local int t_nobatch = 0;
inline thread_local long long t_pain = 0;
inline thread_local long long t_alt = 0;
//   t_pass2 -- the release's third held pass (MTG_LINE_PAYER_LIFE_PASS2): the whole-turn prepay's scaler-grown decline is
//             skipped (TurnSolver.cpp PP_SCALER_GROWN), and on a generic pip a painland's painless {C} or a {C}-only
//             source ranks ahead of a painless coloured source (ManaPayment.cpp), keeping the colour for a later pip;
//   t_p2sig -- bumped under the hold (passes 0 and 1) where the third pass would act: a scaler-grown decline, or a
//             generic pip paid by a painless coloured source while such a {C} candidate existed.
inline thread_local int t_pass2 = 0;
inline thread_local long long t_p2sig = 0;
inline bool HoldOn() { return t_hold > 0; }
inline bool Pass2() { return t_pass2 > 0; }
inline bool NoBatch() { return t_nobatch > 0; }
}   // namespace lifepay
// MTG_POST_APPLY_ORACLE (PostApplyOracle.h): manaoracle::RefinePayment on a recorded real payment, under the refine's
// own scratch context. Diagnostic; copies only.
namespace manaoracle { struct PayOption; }
bool PostApplyRefineCheck(const GameState& pre, const GameState& post, const ManaCost& cost, bool for_creature,
                          bool creature_ability, manaoracle::PayOption& out);

// Every field of a ManaCost folded into one word (PayContextDigest's and the refine memo's bill).
std::uint64_t ManaCostDigest(const ManaCost& c);
// The payer's CONTEXT as one number: every thread-local a payment reads besides the board and its bill (the
// line it is paying in, the holds and budgets around it, the heuristic arm). Two payments of one bill on one
// board in equal contexts are the same payment -- the key manaoracle::RefinePayment's memo keeps.
std::uint64_t PayContextDigest();

// ---- COLOUR-EXACT SUBSET AFFORDABILITY (MTG_COLOR_EXACT) --------------------------------------
//
// The pool above is COLOUR-BLIND about its flexible sources: AddSourceToPool books every
// multi-colour source as one `ManaPool::wild`, and CanPayFlat lets one wild satisfy ANY pip. So the
// pool knows how MANY flexible sources there are but not WHICH colours they can actually make, and
// a {R}{G} dual counts as able to pay {W}. The enumerator therefore admits subsets the board cannot
// pay; the executor casts what it can and the rest is silently dropped, so WHICH spell is lost is
// decided by cast order rather than by the search (Anti-Lifegain gi=697 T5: Fiery Justice {R}{G}{W}
// + Enlightened Tutor {W} = two white off one Godless Shrine; the flat check reads deficit 3 <=
// wild 3 and admits it). Measured 12 drops / 832 attempts at d0, every one colour-short.
// See docs/design/colour-blind-subset-affordability.md.
//
// TurnSolver's SubsetPayable is the existing gate here and stops at PRESENCE ("does some untapped
// source make white at all"); its comment says outright that it does not model count/contention and
// leaves "needs 2 of a colour, only 1 source" to the real payment. This is that missing half: an
// exact feasibility test on the COUNTS, run as a SOUND post-filter after the flat CanPay so it can
// only ever reject a subset, never admit one.
//
// Exact via Hall's condition. Each coloured pip is a demand whose colour MASK is the set of colours
// that may pay it (a singleton, or the two halves of a hybrid pip un-baked as SubsetPayable does);
// each untapped source is a supply of `amt` units carrying the mask of colours it produces. A
// feasible assignment exists iff for every colour set S, the pips payable ONLY from colours in S do
// not outnumber the units touching S -- 31 subsets, over a demand list of at most nine distinct
// masks. Generic and {C} pips are deliberately not modelled: any unit pays them, and the flat
// CanPay that ran first already checked the total.
//
// Every source it cannot model exactly is OVER-approximated so the test stays a necessary
// condition: a Karoo's two fixed colours become two free choices, a domain source becomes any
// colour (a cast earlier in the same plan widens it), and same-turn credit (ritual float, rock
// production) enters as its pool colours with `wild` paying anything.
//
// CONVERSION sources -- Cascade Bluffs turning one {U} into {R}{R}, Izzet Signet / Ferrous Lake
// paying {1} for two -- are the shape the flat pool books as a NET (+1 wild, or {C} when unfed),
// which no colour set can express. But their COLOURS remain a hard bound: a Bluffs can never make
// white. So they are credited with their GROSS yield in their own colours and charged nothing for
// the feed -- strictly more supply than reality, so still permissive, while keeping the colour
// bound that is the whole point. The one shape with no bindable ceiling is a SCALED land (Three
// Tree City: N of a chosen colour, N = creatures you control), where under-crediting would turn
// into a false reject; a board holding one switches the test off (usable = false) and leaves
// SubsetPayableWithFilters as the only authority.
struct ColorFeasibility
{
    // cover[S] = mana units that can pay a coloured pip of SOME colour in the 5-bit mask S (WUBRG).
    int  cover[32] = {0};
    // Every board unit, colourless-only ones included -- they pay generic, and generic is what a
    // producer's own cost is made of. Needed by the SEQUENCED credit bound below.
    int  total     = 0;
    // False when the test must not run at all: the lever is off, the board holds a scaled land, or
    // no source is multi-colour (then the flat pool is already exact per colour and this adds
    // nothing). Callers MUST skip the check -- never prune -- when this is false.
    bool usable    = false;
    // ONE-COLOUR BURST sources (IsSingleColorBurstSource: Somberwald Sage "three mana of any ONE
    // color", Accomplished Alchemist): `amt` units that must ALL be one colour from `mask`. Hall's
    // condition over cover[] would let the three units split across colours (Sage paying {W}{W}{U}
    // of Bruna) -- impossible -- so they are kept OUT of cover[] (still in `total`) and Payable
    // brute-forces the colour choice per source (exact; k <= kMaxBurst, colours limited to the
    // subset's demanded ones). Overflow falls back to the free-choice credit (permissive).
    static constexpr int kMaxBurst = 6;
    int  nburst = 0;
    int  burst_mask[kMaxBurst] = {0};
    int  burst_amt[kMaxBurst]  = {0};

    // RAMP FILTERS (Izzet Signet / Ferrous Lake / Skycloud Expanse / Mossfire Valley: "{1}, {T}: Add
    // {X}{Y}"). Their GROSS output is in cover[] / total exactly as before; the FEED each one eats is
    // charged per colour set in HallFeasible (FilterFeedDeduction) -- so "Island + Island + Signet" no
    // longer reads as three blue (its real ceiling is {U}{U}{R}). The charge is a LOWER bound on the
    // S-units the feeds must consume, so the test stays a necessary condition: it can only reject a
    // subset no payment can pay. rf_count = filters on the board, rf_units = their output units,
    // rf_in[S] = their output units inside colour set S. All zero without a ramp filter.
    int  rf_count = 0;
    int  rf_units = 0;
    int  rf_in[32] = {0};
    int  FilterFeedDeduction(unsigned s, const ManaPool& credit) const;

    // DOMAIN SOURCES under MTG_DOMAIN_WIDEN (Faeburrow Elder / Bloom Tender: one mana of each colour among
    // your permanents). cover[] / total hold each one's bundle at the board's domain (`dom_mask`); the
    // colours a same-plan permanent cast adds are opened PER SUBSET in Payable (MTG_DOMAIN_OPEN_EXACT --
    // see DomainOpenFor). dom_src = the count; 0 = none (or the old open-to-all build), nothing to adjust.
    int  dom_src  = 0;
    int  dom_mask = 0;
    // The copy of this build with `dom_src` domain bundles opened by `pip_open` (coloured pips) and
    // `gen_open` (generic supply) beyond dom_mask.
    ColorFeasibility WithDomainOpen(int pip_open, int gen_open) const;

    // False only when NO assignment of the available mana to this subset's coloured pips exists.
    // `credit` is the same-turn mana the caller folded on top of the board pool (PoolCredit below).
    // `noncreature_only` scores just the subset's NONCREATURE casts, to pair with the pool built by
    // BuildColorFeasibility(state, /*noncreature=*/true).
    // `idx` is the optional per-candidate hoist below -- same verdict either way, see its note.
    bool Payable(const std::vector<Action>& cands, const std::vector<int>& sel,
                 const ManaPool& credit, bool noncreature_only = false,
                 const struct ColorDemandIndex* idx = nullptr) const;

    // The same exact test for a plain per-colour pip DEMAND (`pips` indexed W,U,B,R,G) rather than a
    // subset of candidate actions: can the sources this was built from, plus `credit`, be ASSIGNED to
    // those pips -- each unit paying one pip -- or does some colour set ask for more than the units
    // that can reach it? Unlike Payable there is no presence gate in front of it, so a single pip is
    // tested too. Generic is not modelled (the caller checks the total). The Prevent Damage payer's
    // rest-of-line check (TapForCostSharedOnce's `line_ok`, MTG_PD_LINE_OK_EXACT) is the caller.
    bool PayablePips(const int pips[5], const ManaPool& credit) const;

    // Hall's condition over a demand set keyed by colour MASK -- the shared tail of both entries
    // above (defined in ManaPayment.cpp, its only user).
    bool HallFeasible(const int* masks, const int* counts, int ndm, const ManaPool& credit,
                      int prod_cost) const;
};

// PER-CANDIDATE DEMAND HOIST (perf; byte-identical verdicts).
//
// Payable rebuilds its demand set by walking `cands[j]` for every j in every subset, and an Action
// is 384 bytes: the walk touches three cache lines per candidate at a random index, millions of
// times per game. Profiling Fungus put the single load of `a.kind` at 14% of the function -- a
// stall, not arithmetic.
//
// Everything Payable reads off an Action is FIXED for the whole enumeration, so it is lifted here
// once into parallel arrays of 4/4/1 bytes. The whole index for a 30-candidate board is ~270 bytes
// and stays resident.
//
// `uniform` is the case worth specialising: every candidate's coloured demand sits in ONE shared
// colour and nothing is hybrid -- every mono-colour deck, and the usual state of a two-colour one
// whose cheap half is on the board. Then the demand set is a single mask, the Hall scan is one
// comparison, and the per-candidate read is a single int. When it does not hold the index is left
// unset and Payable runs its general path unchanged.
struct ColorDemandIndex
{
    bool     uniform   = false;   // false -> Payable ignores this entirely
    unsigned mono_mask = 0;       // the one demanded colour bit (0 when nothing coloured is cast)
    std::vector<int>           pips;      // per candidate: pips of mono_mask's colour
    std::vector<int>           prod_mv;   // per candidate: cost.ManaValue() when it produces mana
    std::vector<unsigned char> flags;     // 1 = ActivateVial, 2 = is_noncreature, 4 = producer
};

// Built once per enumeration, alongside BuildColorFeasibility. Leaves `uniform` false -- which is
// simply the un-optimised path -- on any board it cannot represent exactly.
void BuildColorDemandIndex(const std::vector<Action>& cands, ColorDemandIndex& out);

// Built ONCE per enumeration from the board (state-only, exactly like ComputeAvailableColors) and
// reused for every subset; only the per-subset credit varies. `noncreature` builds the counterpart
// of BuildNonCreaturePool -- creature-only sources dropped -- because the flat pool runs that same
// narrower test (eff_nc.CanPay) and carries the same colour-blind phantom inside it.
// `pending_auras` = false drops the in-hand land-Aura credit (PendingLandAuraColorMask) -- the
// BOARD-ONLY gate Solve applies to a subset that casts no land Aura (MTG_SOLVE_PENDING_AURA_EXACT).
ColorFeasibility BuildColorFeasibility(const GameState& state, bool noncreature = false,
                                       const Permanent* skip = nullptr, bool pending_auras = true);

// The same-turn mana a subset credited on top of the board pool, i.e. `eff` minus `base` per colour
// (clamped at zero). The enumerators only ever ADD to their credited pool -- the sequenced-ritual
// correction hands back part of what the simultaneous credit added, never more -- so this is the
// exact extra supply the flat check was allowed to spend.
ManaPool PoolCredit(const ManaPool& base, const ManaPool& eff);

// PLAN-SCOPED source reservation -- the card numbers of battlefield sources the plan being applied
// must hold untapped for a LATER cast in the same plan. It rides the SAME reserve-then-fallback
// retry as ReservableSpecialMask (try holding them; if the cost cannot be met, pay normally), so it
// can only ever change WHICH sources pay, never whether a cost is payable.
//
// The one producer today is the same-turn mana-unlock equip (TurnSolver::ManaUnlockColorReserve):
// the plan casts a dork, equips haste onto it and spends its mana on a later cast -- but the dork's
// colours are not the later cast's colours, so the per-cast greedy would happily spend the line's
// ONLY red source on a generic pip of the ENABLERS and strand the payoff (FiveColour seed 3 turn 3:
// Bloom Tender makes {W}{B}{G}, Mana Cannons needs {R} off the lone Steam Vents). The whole-turn
// batch pre-pay cannot cover this: it declines, because before the unlock the turn's combined cost
// is unaffordable. See docs/design/mana-source-reservation.md.
//
// Empty for every other plan -> byte-identical. Set/cleared by PlanSourceReserveScope.
extern thread_local std::vector<int> g_plan_reserved_sources;

// LINE {C} HOLD mask (MTG_LINE_C_HOLD): the untapped {C} providers the current plan's own blink
// activation still needs beyond `cost`'s colourless pips (0 unless the lever is on, a plan apply is
// in scope and PlanTraits::act_c_pips > 0). Defined in ManaPayment.cpp; also a prepay-ladder rung.
std::uint64_t LineColorlessHoldMask(const GameState& state, const ManaCost& cost);

// ACTIVATION LINE HOLD mask (MTG_ACT_LINE_HOLD): the untapped {T} SOURCES and COLOURED providers the
// current plan's own trailing activations still need beyond `cost` and the float (0 unless the lever
// is on, a plan apply is in scope and PlanTraits carries an activation). Defined in ManaPayment.cpp;
// also a rung of the BatchPrepayMainCasts ladder, which is what makes it cover the whole-turn
// pre-payment as well as the per-cast greedy. See ActLineHoldEnabled for the measured drop rates.
std::uint64_t ActLineHoldMask(const GameState& state, const ManaCost& cost);

// The bits of an ActLineHoldMask that are COLOUR providers whose one tap adds SEVERAL mana (a Karoo's
// {R}{G}, a depletion land's two) -- never an activation's own {T} source. The mask counts one provider
// per owed pip, so it holds such a source whole; but tapping it for a cast's OTHER colour leaves the owed
// colour floating, and floating mana lasts the whole phase, so the activation can still spend it. Both
// payers try the hold without these bits once the full hold has failed (ManaPayment.cpp
// TapForCostSharedImpl, BatchPrepayMainCasts' ladder) before they fall to the unrestricted solve.
std::uint64_t ActLineHoldSurplusBits(const GameState& state, std::uint64_t act_mask);

// A DOOMED BODY (MTG_PAY_DOOMED_BODY_FIRST): a token whose fading maker the current plan's own activations
// empty and that no toughness lord keeps alive -- it dies inside this line, so its mana is free. Defined in
// ManaPayment.cpp; read by the per-pip payer and BatchPrepayMainCasts' doomed-first rungs.
bool IsDoomedPlanBody(const GameState& state, int active, const Permanent& p);

// DEPLETION HOLD set (MTG_PAY_DEPLETION_HOLD -- see PayDepletionHoldOn in EngineFlags.h): the largest set
// of the active player's untapped depletion lands (battlefield-index bits, restricted to `cand_mask`) that a
// demand of `need` coloured pips (W,U,B,R,G) and `need_tot` mana in all can still be paid WITHOUT, from
// `credit` plus the active player's other untapped mana sources outside `excluded`. Colour-exact: Hall's
// condition over the demanded colours, each source credited its colours and its per-tap yield (a Karoo one
// of each). Built in HOLD order -- fewest counters first (a last counter is the land), then the later
// battlefield slot -- the exact reverse of the greedy's spend order (more counters first, earlier slot), so
// the lands it leaves out are the ones the payment spends anyway. `plain_tier_only`: supply is only what
// the scarcity greedy ranks AHEAD of a held land (ManaSourceRank 0..59 -- lands, rocks, filters, a
// Treasure; never the creature band or the 60+ reserve tiers), and a depletion land outside that tier is
// no candidate; false for the whole-turn prepay, whose joint solve may tap anything its rung leaves
// unreserved. Returns 0 with more than 64 permanents.
std::uint64_t DepletionHoldMask(const GameState& state, std::uint64_t cand_mask, const int need[5],
                                int need_tot, const ManaPool& credit, std::uint64_t excluded,
                                bool for_creature, bool plain_tier_only);

// ACTIVATION LINE PAY STATE -- what ActLineHoldMask must NOT hold for. The mask's colour half is
// built from PlanTraits::act_pips, the SUMMED pips of every activation the plan carries, and that
// sum is static for the whole apply. Two things make it over-hold:
//   * the activation being paid RIGHT NOW: its pips are this payment's own, so holding a provider
//     back for them forces the pip onto a worse source while the held one sits untapped
//     (SelesnyaLifegain viewer seed 9 T5: Blighted Steppe's {3}{W} held the second Brushland for its
//     own {W}, paid the pip off the first and the last generic off the Archdruid -- the lord tapped
//     and a land left up; seed 12 T5: the Sanctuary held for the Steppe's {W}, the Alchemist paid
//     it instead. USER 2026-10-05: "It should tap all lands rather than the lord", "the Alchemist
//     should not be tapped");
//   * activations that have ALREADY fired this trailing pass: their {T} source is tapped and drops
//     out of the mask's (a) half by itself, but their pips stayed in the colour half.
// Both twins of the trailing pass (AIEngine executor, TurnSolver apply_one) bracket each activation's
// own payment in ActLinePayScope and the pass in ActLinePassScope, so the mask reads the PENDING
// demand only. Nested applies (a rollout inside an executor apply) restore the outer values.
void AddManaCost(ManaCost& dst, const ManaCost& add);   // declared again below; needed by Paid()
extern thread_local ManaCost g_act_line_paid;      // pips of this pass's activations already paid
extern thread_local ManaCost g_act_line_current;   // the activation whose own cost is being paid
class ActLinePassScope
{
public:
    ActLinePassScope() : m_paid(g_act_line_paid), m_cur(g_act_line_current)
    { g_act_line_paid = ManaCost{}; g_act_line_current = ManaCost{}; }
    ~ActLinePassScope() { g_act_line_paid = m_paid; g_act_line_current = m_cur; }
private:
    ManaCost m_paid, m_cur;
};
class ActLinePayScope
{
public:
    explicit ActLinePayScope(const ManaCost& c) : m_prev(g_act_line_current), m_cost(c)
    { g_act_line_current = c; }
    ~ActLinePayScope() { g_act_line_current = m_prev; }
    // The mana half landed: from here on this activation is PAID, not pending.
    void Paid() { AddManaCost(g_act_line_paid, m_cost); }
private:
    ManaCost m_prev, m_cost;
};

// CYCLE SEED PAYMENT (PlanTraits::cycle_seed_pips): set while the plan's cycle seed pays its OWN cycling
// cost, so ActLineHoldMask does not hold a provider back for the very pip being paid (with an Island and
// a Steam Vents up it would hold the Island and tap the dual). Set at all three cycle payment sites --
// the rollout's cycle_chain_step, human play's DigDraw pass and the executor's PerformDigFull -- in
// lockstep. It only zeroes the seed half of the hold, which is zero for every deck without seeds.
extern thread_local bool g_cycle_seed_paying;

// THE SEED PAYMENT SPLIT (MTG_CYCLE_SEED_PAY_SPLIT, DEFAULT OFF; ledger Q61). A cycle seed pays
// BEFORE its continuation exists; colours needed by that continuation must remain searchable.
// Source units occupy low three bytes; high byte is an ordinal of a <=3-unit concrete floating
// colour multiset (84 possibilities). SeedPaySplits covers one-unit unrestricted lands, including
// a filter's free-C tap, and the float possible before the seed from in-hand rituals/filter output.
// Dynamic/restricted/multi-unit sources and wild/provenance-bearing float use the ordinary payer.
// Plain colour-subset dominance is applied within a fixed float allocation; special lands keep
// their stable identity. This does not enumerate every possible filter output-colour production.
// Scope exposes only the selected floating units to the payer, holding the rest aside until the
// payment returns; a valid source/float pin is binding and a stale/unrealizable pin fails atomically.
bool SeedPaySplitOn();
std::vector<std::int32_t> SeedPaySplits(const GameState& state, int me, const ManaCost& cost,
                                        const CardDefinition& seed_def);
std::uint64_t SeedPaySplitHoldMask(const GameState& state, int me, std::int32_t split);
extern thread_local std::uint64_t g_seed_pay_hold;
extern thread_local std::int32_t g_seed_pay_split;
class SeedPaySplitScope
{
public:
    SeedPaySplitScope(GameState& state, int me, std::int32_t split);
    ~SeedPaySplitScope();
    bool Valid() const { return m_valid; }
    SeedPaySplitScope(const SeedPaySplitScope&)            = delete;
    SeedPaySplitScope& operator=(const SeedPaySplitScope&) = delete;
private:
    std::uint64_t m_prev;
    std::int32_t m_prev_split;
    GameState* m_state = nullptr;
    ManaPool m_held_float;
    bool m_valid = true;
};

class CycleSeedPayScope
{
public:
    CycleSeedPayScope() : m_prev(g_cycle_seed_paying) { g_cycle_seed_paying = true; }
    ~CycleSeedPayScope() { g_cycle_seed_paying = m_prev; }
    CycleSeedPayScope(const CycleSeedPayScope&)            = delete;
    CycleSeedPayScope& operator=(const CycleSeedPayScope&) = delete;
private:
    bool m_prev;
};

// A cycle that paid its cost no longer owes the plan's seed pips. Keep the other
// pending activation holds, but release this seed's hold through the rest of its
// resolution. A same-name Cyclone hit temporarily enters the rollout's hand before
// its free cast; counting it must not resurrect the paid seed (the executor puts
// that hit directly on the stack). A nested continuation installs its own traits
// above this scope, so its newly selected seed still receives its own hold.
class CycleSeedResolvedScope
{
public:
    explicit CycleSeedResolvedScope(const CardDefinition& seed)
    {
        const PlanTraits* pt = CurrentPlanTraits();
        if (pt == nullptr || pt->cycle_seed_def != &seed) { return; }
        m_traits.emplace(*pt);
        m_traits->cycle_seed_def = nullptr;
        m_traits->cycle_seed_hand_floor = 0;
        for (int& pip : m_traits->cycle_seed_pips) { pip = 0; }
        m_scope.emplace(&*m_traits);
    }
    CycleSeedResolvedScope(const CycleSeedResolvedScope&)            = delete;
    CycleSeedResolvedScope& operator=(const CycleSeedResolvedScope&) = delete;
private:
    std::optional<PlanTraits> m_traits;
    std::optional<PlanTraitsScope> m_scope;   // restored before m_traits is destroyed
};

// RAII for g_plan_reserved_sources: sets it for the plan's cast section and restores the previous
// value on scope exit (nested plan applications -- a rollout inside an apply -- restore correctly).
// Release() drops the reservation early, which the unlock hoist calls the moment the dork is hasted:
// from then on the reserved source is exactly what the payoff wants to tap.
class PlanSourceReserveScope
{
public:
    explicit PlanSourceReserveScope(std::vector<int> nums)
        : m_prev(std::move(g_plan_reserved_sources))
    { g_plan_reserved_sources = std::move(nums); }
    ~PlanSourceReserveScope() { g_plan_reserved_sources = std::move(m_prev); }
    static void Release() { g_plan_reserved_sources.clear(); }
    PlanSourceReserveScope(const PlanSourceReserveScope&)            = delete;
    PlanSourceReserveScope& operator=(const PlanSourceReserveScope&) = delete;
private:
    std::vector<int> m_prev;
};

// THE CAST SECTION'S UNLOCK HALF, as one object -- the lockstep helper for every apply of a list of
// casts, in both worlds. A cast section installs the list's reserve (TurnSolver::PlanReserveSources)
// and fires TurnSolver::ApplyManaUnlockEquips once before its first cast (the constructor) and again
// after each cast (Fire), so a planned Equip that unlocks a dork's mana (haste) or RELEASES an Aura's
// target (moves Lightning Greaves' shroud off the creature a pending Aura names, CR 303.4a / 702.18a)
// lands between the casts that need it instead of in the trailing pass.
//
// It used to be two statements repeated at each site, and the executor wrote them for the MAIN plan
// only. The rollout's apply runs EVERY breakpoint continuation through the same apply_plan_actions
// (so through this), but none of the executor's continuation appliers fired it -- replay_recorded,
// resolve_draw_breakpoint, the pod and site-9 passes. Bruna s5005 gi759 (2026-10-10): T4's Open the
// Armory finds Arcanum Wings, and the continuation the search scored is "Wings -> Somberwald Sage,
// move Greaves Sage -> Birds of Paradise". The rollout moved Greaves first and Wings landed on the
// Sage; the executor cast Wings at the still-shrouded Sage, the target was illegal on resolution, the
// fallback put it on Birds #9 -- and from there the committed T5 swap armed the creature that then
// paid the Wings recast, so the T6 kill slipped to T7. Every site now builds this object; the reserve
// lives exactly as long as it does, so a caller ends the cast section by destroying it.
//
// `record` (rollout only): the Equips that fire are appended there. The search's breakpoint sink uses
// it for an unbranched-canon continuation, whose board activations are otherwise neither applied nor
// recorded (Plan::cont_canon) -- yet an unlock/release inside its casts IS applied, so the committed
// line must carry it or the executor's replay cannot realise it.
class CastSectionUnlock
{
public:
    // `canon`: the section applies an UNBRANCHED-CANON continuation (Plan::cont_canon), whose board activations
    // never fire -- its reserve holds no {T} source for them (TurnSolver::PlanReserveSources, LOCKSTEP #19).
    CastSectionUnlock(GameState& state, const std::vector<Action>& acts,
                      std::vector<Action>* record = nullptr, bool canon = false)
        : m_state(state), m_acts(acts), m_reserve(TurnSolver::PlanReserveSources(state, acts, canon))
    { Fire(record); }
    // Fire every unlock / release whose pieces are on the battlefield now. Returns how many fired.
    int Fire(std::vector<Action>* record = nullptr)
    { return TurnSolver::ApplyManaUnlockEquips(m_state, m_acts, record); }
    CastSectionUnlock(const CastSectionUnlock&)            = delete;
    CastSectionUnlock& operator=(const CastSectionUnlock&) = delete;
private:
    GameState&                 m_state;
    const std::vector<Action>& m_acts;
    PlanSourceReserveScope     m_reserve;
};

// ---- LINE-SCOPED UNPAID COST ("what does the committed line still owe?") ----------------------
//
// A GREEDY mid-line mana sink -- today, exactly one: REPLICATE -- spends from
// `AvailableManaPool(state)`, i.e. every untapped source PLUS `state.floating_mana`. On a batch-
// prepaid turn that float is the mana already tapped for the plan's LATER casts, so a greedy
// replicate eats them and the later cast is then dropped ("a declared cast that can't be paid is
// dropped", ApplyPlanDirect). The search cannot price that away, because the replicate COUNT is not
// a plan dimension: every plan casting a replicable Sliver implicitly replicates maximally, so the
// line "cast the Sliver, replicate 0 times, cast Thrumming Hivepool" does not exist in the space at
// all. That is the user-reported "it replicates as much as possible even if that means you can't
// play a Thrumming Hivepool".
//
// MEASURED before fixing (MTG_REPLICATE_TRACE, slivers 200 games, seed 2002): replicate fires 50
// times and 34 of those 50 -- 68% -- squeeze at least one hand card out of affordability, 41 cards
// in total. This is not a rare corner; greedy-max is wrong about two thirds of the time it fires.
//
// The fix keeps greedy-max (with genuinely spare mana there is no reason not to replicate -- USER
// 2026-08-25) and corrects what "spare" MEANS: this holds the summed effective cost of the casts
// the applying line has NOT paid yet, and the sink must be able to afford ITS cost ON TOP of it.
// Zero for every plan without a mid-line sink -> byte-identical everywhere else.
extern thread_local ManaCost g_line_unpaid_cost;

// Sum `add` into `dst`, field by field ({X} and hybrids are already baked out by EffectiveCost).
void AddManaCost(ManaCost& dst, const ManaCost& add);
// Subtract `paid` from `dst`, clamped at zero per field (a cast paid via an alt cost / free cast
// may owe less than the sum assumed, and the hold must never go negative).
void SubManaCost(ManaCost& dst, const ManaCost& paid);

// RAII for g_line_unpaid_cost, same nesting contract as PlanSourceReserveScope: a nested apply (a
// breakpoint re-solve inside an apply) sets its own hold and restores the outer one on exit.
// THE HOLD CARRIES THE LINE'S ACTIVATIONS TOO (Morph INT-14): true while the hold bound at THIS level also holds
// the mana of the line's ActivatePermAbility steps, because a JOINT payment pre-loaded the float with them
// (TurnSolver::HumanLineJointPrepay). Every ActivatePermAbility pay site (both
// apply worlds, and ApplyFaceUpLeadActs) then takes its own cost back out of the hold once it is paid, exactly as
// each cast does. Without it the hold carried the casts only, so the line-aware float orders read the activations'
// pips as SURPLUS and settled a floating wild onto a cast's colour (Morph g0007: Might's {G} took the wild, the Den
// flip's generic then ate a {R}, and the Firecat's {R}{R} was one short). Cleared by every LineUnpaidCostScope (a
// nested apply binds its own casts-only hold) and restored with it.
extern thread_local bool g_line_hold_has_acts;

// THE LINE'S SAME-TURN REDUCER CREDIT (MTG_LINE_REDUCER_KEEP; LineReducerCreditScope below). The hold above sums each
// cast's Action::cost, the price at enumeration -- before a reducer cast EARLIER IN THE SAME LINE (Urza's Incubator,
// Goblin Warchief, Ruby Medallion) is on the battlefield. The subset math afforded the line with that discount
// (SameTurnReducerGenericCredit, TurnSolver.cpp), so the hold over-states what the rest of the line will really be
// charged by exactly this many generic units. Both are cleared by every LineUnpaidCostScope, so a nested apply or
// walk that binds its own hold never reads an outer line's credit (0 = inert: the line-keep rung does not fire).
extern thread_local int g_line_reducer_credit;
// ...and the mana value of the line's NONCREATURE casts, so the rung can tell when the rest of the line is creature
// casts only (a colored_creature_only land's colour pays them).
extern thread_local int g_line_noncreature_mv;
// ...and how many of the line's NONCREATURE casts are still to be paid (MTG_LINE_NC_LEFT, EngineFlags.h), -1 = not
// counted (the rung keeps the mana-value test alone). Only the two apply worlds count (ApplyPlanDirect's apply_one and
// AIEngine::CastSpellFromHand, through LineNoncreatureLeftScope + NoteLineNoncreatureCast at the cast site, before the
// cast's own payment); every LineUnpaidCostScope resets it to -1, so a walk or nested apply that binds its own hold
// never reads an outer line's count, and a walk (whose payments are not cast-site payments) keeps the old test.
extern thread_local int g_line_noncreature_left;
// The casts in `acts` the count starts from: every noncreature hand / graveyard cast (free or not -- the cast site
// counts each one down, so the two agree) and every paid suspend (no cast site counts it down: the rest stays
// noncreature, the old reading). -1 with the lever off.
int LineNoncreatureLeftCount(const std::vector<Action>& acts);
// A cast site's count-down: a noncreature `def` is being cast now (paid or dropped, it is no longer ahead of anything).
void NoteLineNoncreatureCast(const CardDefinition& def);
// ...and whether the line-keep rung reaches this line WITHOUT a reducer credit, bound by the same seeds (LineKeepBound):
// kLineKeepFull (1) for a line MTG_LINE_KEEP_ALL / MTG_LINE_KEEP_ROCK bind (every payment is tried), kLineKeepCrit (2)
// for a line of two or more held casts only MTG_LINE_KEEP_CRIT binds (a payment is tried only when LineKeepCritGate
// finds a last-source colour), 0 otherwise (inert). A `true` passed for it is kLineKeepFull, as before the crit mode.
constexpr int kLineKeepFull = 1;
constexpr int kLineKeepCrit = 2;
extern thread_local int g_line_keep_bound;

// THE LINE'S CASTS, IN ORDER (MTG_LINE_SEQ_REST, EngineFlags.h). The hold above is one summed bill, so a payer that
// asks "is the rest of the line still payable after this payment?" can credit neither the mana the rest's own rituals
// add nor the order they add it in: a second Apex of Power's ten pays the Kolaghan after it, and a Seething Song's five
// pay the next Song. Both apply worlds bind the plan's action list here beside the hold (LineSeqScope, ApplyPlanDirect
// and AIEngine::TakeTurn), and each cast site steps the cursor past the cast it is about to pay (NoteLineSeqCast, beside
// NoteLineNoncreatureCast). A cast that is not the line's next one (a reordered realisation, a cast the list does not
// hold) makes the sequence invalid for the rest of the apply; every LineUnpaidCostScope binds none, so a walk or nested
// apply that binds its own hold never reads an outer line's casts. Read by LineSeqRestPays (ManaPayment.cpp) only.
struct LineSeq
{
    const std::vector<Action>* acts = nullptr;
    int  next  = 0;       // index in *acts just past the cast being paid (0: no cast stepped yet)
    bool valid = false;
    // MTG_CONT_LINE_SEQ: a shared copy of *acts for the records stamped under this sequence (made on the first stamp,
    // LineSeqSharedActs), or the stamped copy a committed-line replay bound (then acts points into it).
    std::shared_ptr<const std::vector<Action>> shared;
    // MTG_LINE_SEQ_ORDER: the REALISED cast order as indices into *acts (LineSeqRealisedOrder; every index once), or
    // empty for the list order. Indices, not a copy: every reader goes through LineSeqActs.
    std::vector<int> order;
};
// The bound sequence's casts in the order the section casts them: *acts through LineSeq::order (or *acts itself).
struct LineSeqView
{
    const std::vector<Action>* base;
    const std::vector<int>*    order;
    std::size_t size() const { return order->empty() ? base->size() : order->size(); }
    const Action& operator[](std::size_t i) const
    { return order->empty() ? (*base)[i] : (*base)[static_cast<std::size_t>((*order)[i])]; }
    const Action* data() const { return base->data(); }   // identity numbering only (a scratch artifact's number)
};
inline LineSeqView LineSeqActs(const LineSeq& q) { return LineSeqView{ q.acts, &q.order }; }
extern thread_local LineSeq* g_line_seq;
// A cast site's step: `def` is being cast now (before its payment).
void NoteLineSeqCast(const CardDefinition& def);
// MTG_LINE_SEQ_ORDER (EngineFlags.h): a MAIN cast section's realised order. `order` holds indices into `acts` in the
// order the section casts them; when the bound sequence is `acts` itself, still valid and not stepped yet, it is re-bound
// to that order (its ordered entries first, then the rest in list order). Called by both apply worlds right before the
// main cast loop (ApplyPlanDirect's apply_plan_actions on plan.actions; AIEngine::TakeTurn), never for a continuation.
void LineSeqRealisedOrder(const std::vector<Action>& acts, const std::vector<int>& order);
// MTG_CONT_LINE_SEQ: the bound sequence's list as a shared copy (made once per sequence), for a record's stamp.
std::shared_ptr<const std::vector<Action>> LineSeqSharedActs();
class LineSeqScope
{
public:
    explicit LineSeqScope(const std::vector<Action>& acts);
    // MTG_CONT_LINE_SEQ: the committed-line replay's twin -- the sequence a recorded cast was paid under, as stamped on
    // its Action::rec_line_hold (the list, the cursor before the cast's own step, and whether it was still valid).
    LineSeqScope(std::shared_ptr<const std::vector<Action>> acts, int next, bool valid);
    ~LineSeqScope() { g_line_seq = m_prev; }
    LineSeqScope(const LineSeqScope&)            = delete;
    LineSeqScope& operator=(const LineSeqScope&) = delete;
private:
    LineSeq  m_seq;
    LineSeq* m_prev;
};

class LineUnpaidCostScope
{
public:
    explicit LineUnpaidCostScope(const ManaCost& c)
        : m_prev(g_line_unpaid_cost), m_prev_acts(g_line_hold_has_acts),
          m_prev_credit(g_line_reducer_credit), m_prev_nc(g_line_noncreature_mv), m_prev_bound(g_line_keep_bound),
          m_prev_nc_left(g_line_noncreature_left), m_prev_seq(g_line_seq)
    {
        g_line_unpaid_cost = c; g_line_hold_has_acts = false; g_line_reducer_credit = 0; g_line_noncreature_mv = 0;
        g_line_keep_bound = 0; g_line_noncreature_left = -1; g_line_seq = nullptr;
    }
    ~LineUnpaidCostScope()
    {
        g_line_unpaid_cost = m_prev; g_line_hold_has_acts = m_prev_acts;
        g_line_reducer_credit = m_prev_credit; g_line_noncreature_mv = m_prev_nc; g_line_keep_bound = m_prev_bound;
        g_line_noncreature_left = m_prev_nc_left; g_line_seq = m_prev_seq;
    }
    LineUnpaidCostScope(const LineUnpaidCostScope&)            = delete;
    LineUnpaidCostScope& operator=(const LineUnpaidCostScope&) = delete;
private:
    ManaCost m_prev;
    bool     m_prev_acts;
    int      m_prev_credit;
    int      m_prev_nc;
    int      m_prev_bound;
    int      m_prev_nc_left;
    LineSeq* m_prev_seq;
};

// THE HOST A LAND AURA'S PAYMENT RESERVES (MTG_LINE_SEQ_LAND_AURA). Both per-cast host holds mark the Aura's host tapped
// for the payment and untap it afterwards, so a payer rule judging the REST of the line from inside that payment (the
// line-keep rung's walk and its amount bound) would see the host tapped and lose the Aura's own bonus. While this scope
// is live the rest walk releases that host on its scratch board, as the real cast does once the Aura is paid. 0 = none.
extern thread_local int t_pay_reserved_host;
struct PayReservedHostScope
{
    int prev;
    explicit PayReservedHostScope(int host) : prev(t_pay_reserved_host) { if (host > 0) { t_pay_reserved_host = host; } }
    ~PayReservedHostScope() { t_pay_reserved_host = prev; }
    PayReservedHostScope(const PayReservedHostScope&)            = delete;
    PayReservedHostScope& operator=(const PayReservedHostScope&) = delete;
};

// The cost a mid-line greedy sink must clear: its own cost PLUS everything the line still owes.
// Off-switch MTG_NO_LINE_HOLD=1 drops the hold (the pre-fix greedy) for the standing A/B.
ManaCost SinkCostWithLineHold(const ManaCost& own);

// Summed mana the line's hand casts owe, for seeding the hold. Defined in TurnSolver.cpp (it reads
// Action::cost, the same effective cost the subset math afforded the plan with); both apply paths
// -- the rollout/human ApplyPlanDirect and the autonomous executor -- seed from this one function so
// their holds cannot drift apart.
ManaCost LineCastCostTotal(const std::vector<Action>& acts);

// MTG_LINE_FLOAT_UNSEEN_GUARD: true while the applying line casts a card whose resolution reveals NEW
// castables this turn -- TurnSolver::ParamKeyedDrawClass, the engine's own breakpoint-opener classifier
// (Apex of Power's impulse exile, a cantrip, a tutor to hand, cascade, ...). g_line_unpaid_cost holds
// only the casts the line already names, so while this is set it is a LOWER bound on what the rest of
// the turn will owe, and a payer that calls a source "spare" because no later pip in it wants that
// source's colours is reasoning from a list it knows is incomplete. Read by exactly one consumer, the
// MTG_LINE_FLOAT_TAP_FIRST rung (LineFloatTapFirstPlan): a creature-only-colour land is not spare then.
// Bound beside the line hold at every site that seeds that hold from an action list (both apply worlds
// and the payability walks), same nesting contract; false everywhere else.
extern thread_local bool g_line_opens_unseen;

// THE PAY-FIRST KEEP SET (Maze's End's Guild Summit, MTG_MAZE_SUMMIT_PAY_FIRST; definition in ManaPayment.cpp): of the
// candidate sources `cands` (card numbers, tap-first order), which ones a real, colour-aware payment of `bill` on `s`
// needs once every other source is spent. keep[i] = 1 for those; returns how many, or -1 when even all of them cannot
// pay `bill`. `unavailable` (card numbers) are treated as tapped.
int LinePayKeepSet(const GameState& s, const ManaCost& bill, const std::vector<int>& cands,
                   const std::vector<int>& unavailable, std::vector<char>& keep);
// Can `bill` be paid on `s` (the complete backtracker on a scratch copy; floating mana first)? The pay-first keep set's
// judge with no candidates. Used by the beyond-horizon pay-draw policy (PayDrawPlayoutSpare, SpellEffects.h).
bool LineBillPayableFor(const GameState& s, const ManaCost& bill, bool for_creature);

// ---- STORAGE ACTIVATION AMOUNT (DecisionProvider::StorageActivationAmount; definitions in ManaPayment.cpp) ----------
// True when the deck's provider says a storage activation removes only what the plan needs (StorageAmount::PlanExact).
bool StorageAmountExact(const GameState& s);
// (card number, storage counters) of every UNTAPPED charged storage land `active` controls in `bf`: the board a payment
// starts from, so StorageTrimToBill can tell which lands that payment activated and how many counters each removed.
std::vector<std::pair<int, int>> StorageChargedBefore(const std::vector<Permanent>& bf, int active);
// What the applying line still owes once `paid` is paid: the line hold (g_line_unpaid_cost) net of `paid` when the hold
// evidently carries it (a hand cast of the line), else the whole hold (an activation, a payment outside a line).
ManaCost StorageLineRestAfter(const ManaCost& paid);
// PlanExact's amount, settled by the payment that activated the land(s): every storage land of `before` that this
// payment tapped puts back the counters whose mana neither `keep` (the bill the float must still meet) nor anything
// else can use -- the floating units of its colour beyond `keep`'s demand for that colour, never more than the float in
// excess of `keep`'s whole mana value, never more than the land removed. Largest activation first, so the counters
// stay concentrated. Returns the counters put back. Touches only floating_mana's W/U/B/R/G and the lands' counters.
int StorageTrimToBill(GameState& s, const std::vector<std::pair<int, int>>& before, const ManaCost& keep);

// Does this line cast a breakpoint opener (see g_line_opens_unseen)? Defined in TurnSolver.cpp beside
// LineCastCostTotal. Returns false without looking unless MTG_LINE_FLOAT_UNSEEN_GUARD's rung is live
// (LineFloatUnseenGuardOn), so a flag-off binary never pays for the scan.
bool LineOpensUnseenCasts(const GameState& state, const std::vector<Action>& acts);
// The line a breakpoint CONTINUATION's cast section owes (cont_line_armed / ExecBindContinuationLine): what the
// invoking line still owes (`outer`, i.e. g_line_unpaid_cost) WITHOUT the casts the continuation takes over, plus
// the continuation's own casts. See the definition (TurnSolver.cpp).
ManaCost ContinuationLineOwed(const GameState& state, const ManaCost& outer,
                              const std::vector<Action>* invoker, const std::vector<Action>& cont);
// One action of it (a hand / graveyard cast of a ParamKeyedDrawClass card). No flag gate: callers gate.
bool CastOpensUnseen(const GameState& state, const Action& a);
// Whether the CURRENT section's g_line_opens_unseen was inherited from an outer line's still-pending opener (as
// opposed to read off the section's own casts). Bound only by the continuation bindings (ContinuationOpensUnseen),
// restored on exit; false elsewhere. Sticky: a section that inherited keeps passing it on.
extern thread_local bool g_line_unseen_carried;
// The opener flag a breakpoint CONTINUATION's cast section binds (cont_line_armed / ExecBindContinuationLine). The
// continuation's own casts count as before. The invoking line's flag is inherited only while one of ITS openers is
// still uncast (a copy in hand / graveyard: MTG_CONT_UNSEEN_PENDING), or when the invoker's flag was itself
// inherited; the opener that invoked this continuation has resolved, and its reveal is what the continuation was
// solved on. `carried` receives the inherited part, for the section's LineUnseenCarriedScope.
bool ContinuationOpensUnseen(const GameState& state, const std::vector<Action>* invoker,
                             const std::vector<Action>& cont, bool& carried);
struct LineUnseenCarriedScope
{
    bool prev;
    explicit LineUnseenCarriedScope(bool v) : prev(g_line_unseen_carried) { g_line_unseen_carried = v; }
    ~LineUnseenCarriedScope() { g_line_unseen_carried = prev; }
    LineUnseenCarriedScope(const LineUnseenCarriedScope&)            = delete;
    LineUnseenCarriedScope& operator=(const LineUnseenCarriedScope&) = delete;
};

// THE DIG CONTINUATION'S VISIBLE DEMAND (MTG_DIG_FLOAT_HAND_DEMAND, EngineFlags.h). Bound around a sacrifice-draw dig's
// payment in both apply worlds (TurnSolver's dig loop, AIEngine::PerformDigFull): per colour W,U,B,R,G, the most pips
// any one nonland card in the active player's hand carries. Read by exactly one consumer, the line-float rung
// (LineFloatTapFirstPlan), as later demand beside the line hold's; null everywhere else (and when the lever is off, a
// colour does not float, or the hand demands none). Folded into PayContextDigest while bound.
extern thread_local const int* g_dig_cont_demand;
struct DigContDemandScope
{
    int d[5] = { 0, 0, 0, 0, 0 };
    const int* prev;
    explicit DigContDemandScope(const GameState& state);
    ~DigContDemandScope() { g_dig_cont_demand = prev; }
    DigContDemandScope(const DigContDemandScope&)            = delete;
    DigContDemandScope& operator=(const DigContDemandScope&) = delete;
};

// RAII for g_line_opens_unseen, the LineUnpaidCostScope contract: a nested apply (a breakpoint
// continuation) binds its own value and restores the outer one on exit.
class LineOpensUnseenScope
{
public:
    explicit LineOpensUnseenScope(bool v) : m_prev(g_line_opens_unseen) { g_line_opens_unseen = v; }
    ~LineOpensUnseenScope() { g_line_opens_unseen = m_prev; }
    LineOpensUnseenScope(const LineOpensUnseenScope&)            = delete;
    LineOpensUnseenScope& operator=(const LineOpensUnseenScope&) = delete;
private:
    bool m_prev;
};

// ---- GENERATOR SERVANT'S HASTE GOES TO THE LINE'S CREATURE (MTG_SERVANT_HASTE_KEEP) -------------------------
// The Servant's two {C} are haste-tagged (GameState::floating_haste_c): "If any of that mana is spent on a
// creature spell, it gains haste." The payer drains floating mana before it taps anything, so a NONCREATURE
// cast ahead of the creature in the same line (Izzet Signet, then Niv-Mizzet, the Firemind) spent the tagged
// {C}{C} and the creature lost its haste -- the line "crack the Servant, Signet off two Islands, hasty
// Firemind attacks" was unrealisable at any budget, in the search, the executor and the viewer alike
// (NivMizzetCombo cast-order draft, probe p5; the USER hit it saving references). The fix is line-level and
// exact: while the applying line still holds a creature cast that would take a tagged unit
// (g_line_haste_takers), a noncreature payment that would spend one is tried with up to that many tagged
// units set aside; it is taken only if it pays AND the rest of the line (g_line_unpaid_cost net of this
// payment) is still payable on the board it leaves -- otherwise the plain payment stands. Both apply
// worlds seed the count from their action list beside the line hold (ApplyPlanDirect -- the rollout and
// human play -- and AIEngine::TakeTurn), and both cast sites count a creature cast down as it is paid
// (NoteLineHasteTakerCast), so the payer, which both worlds share, decides identically. Every walk that
// binds its own line hold binds 0 here (its payments are not cast-site payments), so a nested walk never
// reads an outer apply's count.
extern thread_local int g_line_haste_takers;
// The creature casts in `acts` that would take a tagged {C} (a non-bestowed creature hand cast whose bill
// has a {C} or non-snow generic pip -- TakeHasteFloatForCreatureSpell's condition). 0 with the lever off.
int LineHasteTakerCount(const std::vector<Action>& acts);
// A cast site's count-down: `def` is being cast now with bill `bill`; a creature that qualifies leaves the
// count (paid or dropped, it is no longer ahead of anything).
void NoteLineHasteTakerCast(const CardDefinition& def, bool bestow, const ManaCost& bill);
class LineHasteTakersScope
{
public:
    explicit LineHasteTakersScope(int n) : m_prev(g_line_haste_takers) { g_line_haste_takers = n; }
    ~LineHasteTakersScope() { g_line_haste_takers = m_prev; }
    LineHasteTakersScope(const LineHasteTakersScope&)            = delete;
    LineHasteTakersScope& operator=(const LineHasteTakersScope&) = delete;
private:
    int m_prev;
};

// THE LINE-KEEP RUNG'S SEED (MTG_LINE_REDUCER_KEEP, see LineReducerKeepHold in ManaPayment.cpp). Bound right AFTER
// the line's LineUnpaidCostScope (which clears it), from the same action list, at both apply worlds (ApplyPlanDirect
// and AIEngine::TakeTurn) and at every payer walk that binds the hold from an action list. `credit` is the generic
// the line's same-turn reducers take off its later casts (LineReducerCredit: the enumerator's own per-cast discount,
// SameTurnReducerDiscountFor, summed); `noncreature_mv` the line's noncreature cast bill. Both 0 with the lever off.
// `bound` (LineKeepBound: MTG_LINE_KEEP_ALL / _ROCK -> kLineKeepFull, MTG_LINE_KEEP_CRIT -> kLineKeepCrit, else 0): the
// rung reaches the line even with no credit.
int LineReducerCredit(const GameState& state, const std::vector<Action>& cands, const std::vector<int>& sel);
int LineKeepBound(const std::vector<Action>& cands, const std::vector<int>& sel);
int LineKeepBound(const std::vector<Action>& acts);
// THE STATE-AWARE BOUND (Wild Pair 2d round-2 RISK 4, B6c): LineKeepBound, raised to kLineKeepFull for a line of two or
// more held casts whose whole-turn joint prepay DamageTimingDeclinesPrepay declines -- its per-cast payments are then
// kept from stranding a later cast of the line, the joint allocation's guarantee. Identical to LineKeepBound(acts) on
// every deck without the damage-replacement / type-protection stamps. Used at both apply worlds and every payer walk
// that binds the hold from an action list.
int LineKeepBound(const GameState& state, const std::vector<Action>& acts);
int LineKeepBound(const GameState& state, const std::vector<Action>& cands, const std::vector<int>& sel);
// The joint prepay's DAMAGE-TIMING decline (Wild Pair B5, narrowed B6c; TurnSolver.cpp): on a deck stamped
// deck_has_damage_replacement or deck_has_type_protection, with an untapped source of ours that hurts now, a creature
// this line brings in (cast, Vial'd, graveyard cast, or a Wild Pair fetch candidate off a creature cast) can change
// that damage (a damage halver, a damage floor, a card-type protection choice).
bool DamageTimingDeclinesPrepay(const GameState& state, const std::vector<Action>& acts);
int LineReducerCredit(const GameState& state, const std::vector<Action>& acts);
int LineNoncreatureMv(const std::vector<Action>& cands, const std::vector<int>& sel);
int LineNoncreatureMv(const std::vector<Action>& acts);
class LineReducerCreditScope
{
public:
    LineReducerCreditScope(int credit, int noncreature_mv, int bound = 0)
        : m_prev(g_line_reducer_credit), m_prev_nc(g_line_noncreature_mv), m_prev_bound(g_line_keep_bound)
    { g_line_reducer_credit = credit; g_line_noncreature_mv = noncreature_mv; g_line_keep_bound = bound; }
    ~LineReducerCreditScope()
    { g_line_reducer_credit = m_prev; g_line_noncreature_mv = m_prev_nc; g_line_keep_bound = m_prev_bound; }
    LineReducerCreditScope(const LineReducerCreditScope&)            = delete;
    LineReducerCreditScope& operator=(const LineReducerCreditScope&) = delete;
private:
    int  m_prev;
    int  m_prev_nc;
    int  m_prev_bound;
};
// A continuation's cast section's line seeds beyond its hold, bound right after the section's LineUnpaidCostScope
// (which clears them), from the continuation's own casts -- each only with its lever on:
//  * MTG_CONT_LINE_KEEP: the line-keep rung's seed (LineReducerCreditScope), with the main plan's builders;
//  * MTG_CONT_LINE_SEQ: the casts in order (LineSeqScope), as the main plan binds plan.actions.
// Both apply worlds call it (ApplyPlanDirect's cont_line_armed binding; AIEngine's ExecBindContinuationLine).
void BindContinuationLineSeeds(const GameState& state, const std::vector<Action>& cont,
                               std::optional<LineReducerCreditScope>& lrc, std::optional<LineSeqScope>& lsq);

// MTG_LINE_NC_LEFT's seed (g_line_noncreature_left): bound by both apply worlds right after LineReducerCreditScope, from
// the same action list (LineNoncreatureLeftCount); restores the outer value.
class LineNoncreatureLeftScope
{
public:
    explicit LineNoncreatureLeftScope(int n) : m_prev(g_line_noncreature_left) { g_line_noncreature_left = n; }
    ~LineNoncreatureLeftScope() { g_line_noncreature_left = m_prev; }
    LineNoncreatureLeftScope(const LineNoncreatureLeftScope&)            = delete;
    LineNoncreatureLeftScope& operator=(const LineNoncreatureLeftScope&) = delete;
private:
    int m_prev;
};

// (The post-spell greedy mana sinks AnimateLandsShared / ActivateTapTokensShared were deleted
// 2026-09-30 -- see the note at their old definition in ManaPayment.cpp.)

// ---- THE tap mechanic, shared -----------------------------------------------------------------
// Tap ONE non-filter source for colour `col`, into `floating`, applying everything a real tap of
// that permanent does: depletion decrement, painland damage, Grove's opponent lifegain, Aether
// Hub's {E} spend, a storage land's full counter burst, a Karoo's two colours, a domain source's
// one-of-each, a scaled dork's live count, and the attached land Aura's bonus. Extracted from
// TapForCostSharedOnce's `tap_source` lambda so the payment and the human pre-tap below share one
// implementation -- see the definition's header for why a second copy is four rules bugs.
// `available` = the executor's turn-scoped accounting pool, decremented alongside; nullptr = none.
// `aura_colors` (default nullptr -> byte-identical for every payment caller) is the HUMAN's chosen
// colour per ANY-COLOUR land Aura on the host; only the pre-tap passes it. See LandAuraAddToPool.
void TapSourceIntoFloat(GameState& state, int active, Permanent& p, const CardDefinition& def,
                        Color col, ManaPool& floating, ManaPool* available, bool for_creature,
                        const std::vector<int>* aura_colors = nullptr);
bool ApplyKruphixBankTap(GameState& state, int source_id, char face);

// FORBIDDEN ORCHARD BEFORE A CREATURE-COUNT COST (MTG_ORCHARD_COST_PRETAP, DEFAULT ON; a rules-ordering fold,
// USER 2026-12-13: "The token should be created before we cast and pay for the costs" ... "(to pay the higher
// cost for Blasphemous Act)"). A spell whose total cost counts the creatures on the battlefield
// (cost_less_per_creature_on_battlefield: Blasphemous Act) locks that cost at CR 601.2f, before any mana is
// paid. A Forbidden Orchard tapped DURING that payment (601.2g) makes its Spirit too late to lower the cost; the
// same Orchard tapped for mana BEFORE the cast (a mana ability, priority held, the trigger resolves) makes the
// Spirit first and its mana floats into the payment. The before-tap line taps the SAME Orchards, makes the SAME
// Spirits and pays a cost that is lower or equal, so it dominates the during-payment line and the latter is
// folded away: called by both casters (CastSpellFromHand and the rollout's apply_one, lockstep) just before the
// payment, with `bill` the cost about to be paid (the printed-cost route only; the caller excludes free and
// alternative costs). It dry-runs the payment on a copy; the Orchards that payment would tap (all untapped ones
// when the bill is not payable as it stands) are tapped first for real, through the engine's pre-tap pipeline
// (ApplyKruphixBankTap: the Spirit is created there), with one face chosen so the discounted bill pays on a
// second copy -- otherwise nothing changes. Returns the generic reduction gained (0 = untouched); `bill`
// becomes the discounted bill. Human play keeps the human's own taps.
int OrchardPreTapForCreatureCost(GameState& state, const CardDefinition& def, ManaCost& bill, bool for_creature);

// ---- KEEP MANA: the BANK FOLD and the untap triggers it rides (2026-12-03; ManaPayment.cpp) ------------
// BankFoldTapAll taps every FREE mana source the active player controls into the floating pool, through the
// payer's own pre-tap route (ApplyEnginePreTap), when a retention permanent (Kruphix / Horizon Stone / Omnath)
// is ours and MTG_BANK_FOLD is on (EngineFlags.h BankFoldEnabled). USER ruling: bank "just before any untaps".
// `green_only`: only sources with a {G} face (forced when only Omnath retains: nothing else survives the next
// boundary). `skip_creatures`: leave creatures and animated permanents untapped (the pre-combat fold must not cost
// an attacker). Returns the number of sources tapped; 0 (nothing touched) for every deck without a retainer.
// `log` (executor only) gets one line per bank event with the amount.
class GameLogger;
// `hold_split_tap` (the pre-combat bank's split-tap rule, ManaPayment.cpp PreCombatHoldSplitTapLands): leave a land
// whose one tap makes 2+ mana with a non-{G} part that would empty (Simic Growth Chamber under Omnath alone) untapped.
int BankFoldTapAll(GameState& state, bool green_only, bool skip_creatures, GameLogger* log = nullptr,
                   const char* why = "bank", bool hold_split_tap = false);
// OUR end step: once per Wilderness Reclamation (`end_step_untap_lands`), bank, then "untap all lands you control".
void PerformEndStepUntapAndBank(GameState& state, GameLogger* log = nullptr);
// Awakening (`each_upkeep_untap_all`), "At the beginning of each upkeep, untap all creatures and lands": once per
// copy (either player's copies trigger at every upkeep), bank then untap. `opponent_upkeep` only labels the log.
void PerformUpkeepUntapAll(GameState& state, bool opponent_upkeep, GameLogger* log = nullptr);
// Just before OUR untap step (before its CrossManaBoundary), in both worlds.
void PerformPreUntapBank(GameState& state, GameLogger* log = nullptr);
// The main-1 -> combat boundary (no attack untap or attack dig) in which we control an Omnath-pump creature: bank
// the free GREEN non-creature sources BEFORE the boundary's CrossManaBoundary, so the green rides into combat as
// +1/+1 each (MTG_BANK_FOLD_PRECOMBAT, default ON). When a main 2 will be offered (uses_second_main, or human /
// claude-play) only the pure-{G} lands with no other ability are banked, so a dual keeps its other face for main 2.
// Call it only for the REGULAR combat.
void PerformPreCombatGreenBank(GameState& state, GameLogger* log = nullptr);
// The per-source BankManaTap menu (TurnSolver's Kruphix enumeration): offered only with MTG_BANK_FOLD=0 (USER
// 2026-12-03: no per-land prompt, not in the search and not in the viewer).
bool BankManaTapMenuOffered(const GameState& state);

// ---- The viewer's MANUAL TAP/PAY fallback (docs/design/viewer-manual-tap-pay.md) ---------------
// ONE token format -- `tap=<card name>#<m_number>:<FACE>[+<AURA>...]` -- and ONE parser for it,
// because the token appears in TWO places (a `--validate-line` spec token and a `--cast-order`
// full-order entry) and two parsers is two chances for validation and execution to read the same
// string differently. `#<m_number>` picks WHICH copy (0 = any untapped copy of that name); `<FACE>`
// is the face to tap for and is mandatory in practice -- an unstated colour parses to -1 and is
// REJECTED by ApplyHumanPreTap rather than guessed.
//
// `<FACE>` is ONE letter (W U B R G C) for every source that makes one kind of mana per tap -- a
// land, a rock, a dork, a filter's free {C}, a sacrifice source (Generator Servant `:C` adds its
// {C}{C}, a Treasure `:U` its one {U}), a one-colour fed mode (Capital City `:U`) -- and SEVERAL
// letters for a mana-CONVERSION source whose activation adds several units at once: Izzet Signet
// `:UR`, Cascade Bluffs `:UU` / `:UR` / `:RR` (PreTap::combo; matched as a multiset). Every token
// recorded before the multi-letter form existed has one letter, and parses and behaves exactly as
// it did.
//
// `+<AURA>` (zero or more, W|U|B|R|G only) is one colour per ANY-COLOUR land Aura attached to the
// host, in AnyColorLandAuras order: `tap=Brushland#7:W+U` is "tap Brushland for {W}, and take {U}
// off the Fertile Ground on it". OMITTING them is legal and keeps the old behaviour (the bonus
// credits as `wild`), which is exactly what makes every reference saved before this replay
// unchanged. `+` is parsed ONLY inside the colour field -- everything left of the final ':' is the
// name -- so a card whose NAME contains '+' ("+2 Mace") is unaffected, the same argument the '#'
// and ':' separators already rely on.
bool IsHumanPreTapToken(const std::string& tok);   // cheap discriminator: does it start "tap="?
bool ParseHumanPreTapToken(const std::string& tok, TurnSolver::PreTap& out);

// Perform one pre-tap on `state` (into state.floating_mana) through the mechanic the payer /
// executor uses for that source (see HumanPreTapOfferFor's routes). Returns "" on success, else a
// human-readable reason -- an impossible pre-tap is REPORTED, never quietly repaired, because a
// silently-fixed tap is exactly the mis-allocation this fallback exists to let the human correct.
// A filter whose feed the floating pool cannot pay is one such report ("tap a source for the Izzet
// Signet's {1} first"). MTG_PRE_TAP_TRACE (default off) prints one stderr line per tap and rejection.
std::string ApplyHumanPreTap(GameState& state, const TurnSolver::PreTap& t);
// Test seam (Beasts F, Nykthos): run the scaled land's fed-tap recolour (MTG_SCALED_FED_FLOAT's ScaledFedRecolourAfter)
// on `state` after a payment of `cost`, `pre_state` being the board before it.
void ScaledFedRecolourAfterForTest(GameState& state, const ManaCost& cost, const GameState& pre_state);
// Does a mana-oracle payment option consume the searched early-crack pin as the payer would (a land crack, no
// lump)? Read before the option's taps; see ManaPayment.cpp.
bool OracleOptionConsumesEarlyCrackPin(const GameState& state, const std::vector<TurnSolver::PreTap>& taps);
// The SAME mechanic for an ENGINE caller -- the mana oracle's scripted payments and scratch probes, the
// MTG_PAY_REFINE payment -- which is not a human's tap and therefore never prints the MTG_PRE_TAP_TRACE
// witness. That trace is read as "the taps the HUMAN forced" (test/manual_tap_check.py); routing engine taps
// through ApplyHumanPreTap made a commit with no pre-taps print hundreds of them once MTG_PAY_REFINE went
// default ON (c1d71aab0). Same legality, same taps, same return value: only the stderr line differs.
std::string ApplyEnginePreTap(GameState& state, const TurnSolver::PreTap& t);
// Upkeep mana expires before the main phase. Prefer a single Karoo tap for an exact {2}
// obligation when the ordinary payer taps that Karoo plus a basic land.
bool TapForExpiringUpkeepCost(GameState& state, const ManaCost& cost,
                             ManaPool* available, bool honor_legacy_cco);
// Searched Worldfire Brainstorm payment mode 2: bank Steam Vents's blue before the draw.
bool ApplyWorldfireBrainstormBlueBank(GameState& state);
// Searched Worldfire Ponder payment mode 3: burst Mercadian Bazaar's red before the draw.
bool ApplyWorldfirePonderBazaarBank(GameState& state);
struct WorldfirePonderDoubleBlueBankScope
{
    explicit WorldfirePonderDoubleBlueBankScope(bool enabled);
    ~WorldfirePonderDoubleBlueBankScope();
    WorldfirePonderDoubleBlueBankScope(const WorldfirePonderDoubleBlueBankScope&) = delete;
    WorldfirePonderDoubleBlueBankScope& operator=(const WorldfirePonderDoubleBlueBankScope&) = delete;
    bool saved;
};
// Searched mode 8: pay the first Ponder with a fetched Steam Vents so a second
// visible Ponder can still use Mistrise Village or Saprazzan Skerry.
struct WorldfirePonderFetchedVentsBlueScope
{
    explicit WorldfirePonderFetchedVentsBlueScope(bool enabled);
    ~WorldfirePonderFetchedVentsBlueScope();
    WorldfirePonderFetchedVentsBlueScope(const WorldfirePonderFetchedVentsBlueScope&) = delete;
    WorldfirePonderFetchedVentsBlueScope& operator=(const WorldfirePonderFetchedVentsBlueScope&) = delete;
private:
    bool saved;
};
bool ApplyWorldfireBloomRedBank(GameState& state);
bool WorldfireTripleSuspendBlueBankPlan(const GameState& state, const TurnSolver::Plan& plan);
bool WorldfireBazaarSuspendBlueBankPlan(const GameState& state, const TurnSolver::Plan& plan);
bool WorldfireDoubleSongIslandBankPlan(const GameState& state, const TurnSolver::Plan& plan);
struct WorldfireBazaarSuspendBankScope
{
    explicit WorldfireBazaarSuspendBankScope(bool enabled);
    ~WorldfireBazaarSuspendBankScope();
    WorldfireBazaarSuspendBankScope(const WorldfireBazaarSuspendBankScope&) = delete;
    WorldfireBazaarSuspendBankScope& operator=(const WorldfireBazaarSuspendBankScope&) = delete;
    bool saved;
};
struct WorldfireDoubleSongIslandBankScope
{
    explicit WorldfireDoubleSongIslandBankScope(bool enabled);
    ~WorldfireDoubleSongIslandBankScope();
    WorldfireDoubleSongIslandBankScope(const WorldfireDoubleSongIslandBankScope&) = delete;
    WorldfireDoubleSongIslandBankScope& operator=(const WorldfireDoubleSongIslandBankScope&) = delete;
    bool saved;
};

// "{U}" / "{U}{R}" -- the face a pre-tap names, for the play-history line ("manual tap: ... for").
std::string HumanPreTapFaceText(const TurnSolver::PreTap& t);

// THE legality function: may the human hand-tap `p`, for which faces, and through which mechanic.
// Everything else here -- the decision JSON's `taps` / `tap_fed` / `tap_feed` / `tap_sac` /
// `tap_note` / `tap_auras`, and the test ApplyHumanPreTap enforces -- is read off this one answer,
// so the viewer can never offer a tap the engine will refuse.
//
// USER 2026-10-22 (NivMizzetCombo): "Can you also change the Tap Mana feature to allow me to use
// artifact and creature sources?" That lifted the first version's exclusion of filters, feed-cost
// sources and one-shot sacrifice sources. Excluded now: tapped / foreign permanents, non-sources, a
// creature whose {T} is summoning sick, a source whose gate is dead, and RESTRICTED mana
// (creature_mana_only, big-spell-only, the coloured faces of colored_creature_only) -- the floating
// pool a hand tap fills carries no spending restriction, so tapping those into it would launder a
// restricted unit into a general one.
struct HumanPreTapOffer
{
    enum class Route
    {
        None,
        Plain,        // TapSourceIntoFloat: a land / dork / rock (and a scaled land's {C})
        Conversion,   // a filter: its free {C}, or its FED mode (feed from the float, then the tap)
        PaySac,       // TapSourceIntoFloat + CommitPaySacSacrifices: Treasure, Eldrazi Spawn
        SacAction,    // ApplySacForMana: Lotus Bloom, Black Lotus, Generator Servant (haste tag)
    };
    Route       route = Route::None;
    std::string free_faces;              // `taps`: faces needing no feed ("GW", "C"); one letter each
    std::vector<std::string> fed_faces;  // `tap_fed`: the FED mode's faces ("UR"; "UU","UR","RR"; "W".."G")
    std::string feed;                    // `tap_feed`: the fed mode's cost, paid from the pool ("{1}", "{U/R}")
    bool        sacrifice  = false;      // `tap_sac`: the tap sacrifices the permanent
    int         sac_amount = 0;          // mana one sacrifice adds (Generator Servant 2, Lotus 3)
    std::string note;                    // `tap_note`: what the tap does, in words (display only)
    std::string why_not;                 // when nothing is offered: the reason, for the rejection
};
HumanPreTapOffer HumanPreTapOfferFor(const GameState& state, const Permanent& p);

// An owned description of ONE ordinary land mana activation. This is a recipe,
// not a floating pool or permission to replace its costs/effects with arithmetic.
// Re-resolve host_number before commitment; no battlefield pointer survives here.
// Base alternatives stay separate; each additional output has independent
// provenance and choice, so snow/restrictions cannot leak between abilities.
struct LandManaOutput
{
    int producer_number = 0;
    ManaPool fixed;
    int choose_one_color_units = 0;
    unsigned choose_color_mask = 0;  // WUBRGC bits, for THIS independent output
    bool snow = false;
    bool creature_only = false;
    std::string required_subtype;
    bool subtype_abilities = false;
    int spell_min_mv = 0;
    bool spell_or_x = false;
    bool chosen_type_only = false;
    std::uint16_t chosen_type = SubtypeRegistry::kNone;
    bool chosen_type_abilities = false;

    int Total() const { return fixed.Total() + choose_one_color_units; }
};

struct LandManaModeRecipe
{
    int host_number = 0;
    HumanPreTapOffer::Route route = HumanPreTapOffer::Route::None;
    TurnSolver::PreTap tap;
    bool fed = false;
    ManaCost generic_feed;
    unsigned hybrid_feed_mask = 0;
    std::vector<LandManaOutput> outputs;
    // Costs are read before activation and cannot be replaced by a numerical pool.
    int pay_life = 0;
    int self_damage = 0;
    int energy = 0;
    int remove_charge = 0;
    int remove_storage = 0;
    bool remove_depletion = false;
    bool exile_graveyard_land = false;
    bool sacrifices_host = false;
    // A descriptor always commits through the ordinary activation machinery.
    // Counter/life/energy/tap-trigger/sacrifice effects are deliberately NOT
    // inferred absent by looking only at its numerical output.
    int Total() const
    {
        int n = 0;
        for (const auto& out : outputs) { n += out.Total(); }
        return n;
    }
};

// Intrinsic modes on the CURRENT board, independently of whether the host is
// tapped or a mana feed is floating already. Restrictions remain attached to the
// base output. Non-mana fetch proxies yield no recipe; island replacement is
// resolved first. No host or mode cap and no output-only dominance folding.
// These are ordinary land MANA abilities, not additional priority actions such as
// Wirewood Lodge's targeted creature untap or a fetch activation.
struct LandManaModeCatalog
{
    enum class Missing
    {
        UnknownLandDefinition,
        EffectiveDefinitionMismatch,
        SourceTemplate,
        SacrificeManaRoute,
        StorageAmountChoice,
        OnDemandSacrificeAbility,
        GrantedSwampManaAbility,
        GrantedLandManaAbility,
        AnyCombinationManaAbility,
        LandTapBonusChoice,
    };
    std::vector<LandManaModeRecipe> modes;
    std::vector<Missing> missing;
    bool Complete() const { return missing.empty(); }
};
// Missing is explicit. A pruning oracle must decline an incomplete catalog;
// treating it as zero or exhausting only its listed recipes is unsound.
LandManaModeCatalog LandManaModeRecipesFor(const GameState& state,
                                           const Permanent& land);

// Native preparation banks only a free land activation with one independent
// base pip and fixed Aura output. Its base colour remains the payer's decision;
// human pre-taps keep their concrete face. Refusal leaves the state untouched.
bool CanBankNativePreparationLand(const GameState& state, int source_number);
bool BankNativePreparationLand(GameState& state, int source_number, bool doomed = false);
// The autonomous preparation menu's test (CollectUpkeepResponses): the land's taps belong to the payer and are
// not offered as searched Mana choices. CanBankNativePreparationLand, plus counter-cost faces (Vivid lands,
// Remote Farm) outside the literal untap model -- the payer pays such a counter at its tap, and a doomed land
// (Terastodon's drain) banks it exactly.
bool NativePreparationLandPayerOwned(const GameState& state, int source_number);
// The same answer; `offer` receives HumanPreTapOfferFor(state, source) whenever the test computed it (`offer_set`), so a
// caller that falls back to the offer for a land that the payer does not own need not build it again.
bool NativePreparationLandPayerOwned(const GameState& state, int source_number, HumanPreTapOffer& offer, bool& offer_set);
// MTG_TRIAD_PREP_LAND_PAYER (DEFAULT ON): the wider payer-owned preparation land set above. Tests read it.
bool TriadPrepLandPayerEnabled();
// True while the stack holds a spell or ability whose source destroys our own permanents (Terastodon).
bool NativePreparationOwnDestroyPending(const GameState& state);


// Intrinsic host modes for a physical targeted land untapper. This is an owned
// choice catalog for pre-cast priority preparation, never a mana-payment activation.
// Readiness, feed funding and actual stack/host commitment are separate checks.
struct UntapLandManaModeCatalog
{
    struct Mode
    {
        int source_number = 0;
        LandManaModeRecipe land;
    };
    struct Missing
    {
        int host_number = 0;
        LandManaModeCatalog::Missing reason;
    };
    bool source_valid = false;
    std::vector<Mode> modes;
    std::vector<Missing> missing;
    bool Complete() const { return source_valid && missing.empty(); }
};
UntapLandManaModeCatalog UntapLandManaModesFor(const GameState& state,
                                               int controller, int source_number);

// The faces `p` may be pre-tapped for WITHOUT a feed, as the letters the token format uses ("GU"),
// or "" when there are none -- HumanPreTapOfferFor's `free_faces`, published as `taps`. Unchanged
// for every source the first version of the feature offered.
std::string HumanPreTapFaces(const GameState& state, const Permanent& p);
// ...and the faces of a conversion source's FED mode -- `fed_faces`, published as `tap_fed`.
std::vector<std::string> HumanPreTapFedFaces(const GameState& state, const Permanent& p);

// The ANY-COLOUR land Auras on `p` -- name, m_number and the letters its bonus may be taken as --
// in the order a `tap=` token's `+<AURA>` suffixes are matched against. Empty for every land with no
// such Aura, i.e. for every source in every deck but this one's Fertile Ground / Trace of Abundance.
// Same contract as HumanPreTapFaces: it is BOTH what the decision JSON publishes (`tap_auras`, the
// dialog the viewer builds) and what ApplyHumanPreTap enforces, so the offer and the rule are one
// function and cannot drift. `num` is carried so the viewer can make the AURA's own card route a
// click to its host -- "Tap mana doesn't work for Fertile Ground" was in part a player clicking the
// Aura, which is not a mana source and so had no affordance at all.
struct HumanPreTapAura
{
    std::string name;
    int         num = 0;      // the Aura permanent's Card::m_number
    std::string faces;        // "WUBRG" -- any COLOUR, and {C} is not one (CR 105.1)
};
std::vector<HumanPreTapAura>
HumanPreTapAuraFaces(const GameState& state, const Permanent& p);
// The same, for a caller already holding p's HumanPreTapOfferFor (it gates the list).
std::vector<HumanPreTapAura>
HumanPreTapAuraFaces(const GameState& state, const Permanent& p, const HumanPreTapOffer& offer);

// ---- The viewer's QUEUED-CONTINUATION untap demand (docs/design/viewer-line-macros.md) --------
// `need=<COLOURS>` -- e.g. `need=UC` -- declares the colours the human's REMAINING QUEUED LINE
// still wants, i.e. the part of their declared sequence that has not been committed yet. It rides
// the SAME `--cast-order` full-order list the `tap=` token does, for the same three reasons: that
// list is the human's declared sequence, it is passed on the COMMIT path (`--validate-line` is
// not), and it is recorded verbatim per main-phase decision in the reference trace and
// reconstructed verbatim by test/viewer_protocol_check.py -- so a macro'd line replays from a
// saved game with no new artifact field to keep in step.
//
// WHY IT HAS TO BE DECLARED RATHER THAN INFERRED. `g_line_unpaid_cost` already carries rest-of-LINE
// coloured demand, and the tap-ahead reads it -- but a macro's continuation lives in the NEXT
// committed segment, which is a different process invocation with a different plan. Nothing inside
// the engine can see it. The viewer knows it exactly (it is the rest of the queue), so it says so.
//
// Same lexical argument as the other tokens: '=' cannot occur in an MTG card name, so a `need=`
// entry can never be mistaken for one. Unknown letters are ignored (mask 0 == no demand == inert).
bool IsHumanUntapNeedToken(const std::string& tok);   // does it start "need="?
int  ParseHumanUntapNeedToken(const std::string& tok);// -> bitmask over static_cast<int>(Color)

// The demanded-colour mask the CURRENTLY APPLYING line declared, or 0 for every line that declared
// none (which is every autonomous apply, every rollout and every reference saved before this
// feature). Defined in ManaPayment.cpp, redeclared in SpellEffects.h for EtbUntapLands' reader --
// the same shape as g_line_unpaid_cost above, and for the same reason.
extern thread_local int g_human_untap_need;

// RAII for g_human_untap_need, same nesting contract as LineUnpaidCostScope: a nested apply sets
// its own demand and restores the outer one on exit.
class HumanUntapNeedScope
{
public:
    explicit HumanUntapNeedScope(int mask) : m_prev(g_human_untap_need)
    { g_human_untap_need = mask; }
    ~HumanUntapNeedScope() { g_human_untap_need = m_prev; }
    HumanUntapNeedScope(const HumanUntapNeedScope&)            = delete;
    HumanUntapNeedScope& operator=(const HumanUntapNeedScope&) = delete;
private:
    int m_prev;
};
