#pragma once

// Per-deck/archetype heuristic interface.
//
// GUIDING PRINCIPLE: the generic search/decision tree (TurnSolver / AIEngine) must
// contain NO deck/archetype/card-specific DECISION logic. Every such heuristic --
// which card to fetch, whether to dig, how many lands to discard to Land's Edge,
// whether a risky payload is worth casting -- is asked of the deck's DecisionProvider.
// The engine keeps only rules-mechanic EXECUTION (how an effect resolves).
//
// The decisions follow the heuristic-then-search pattern: a candidate-set hook returns
// 1 candidate (heuristic decided -> no search) or >1 (search picks among the narrowed
// set). Other hooks return a gate bool / fire count / policy bit.
//
// Providers are STATELESS and read-only over (GameState, CardDatabase). One shared
// const instance per archetype lives for the whole process (see DecisionProviders.h),
// and GameState carries a non-owning `const DecisionProvider* m_provider` that
// propagates through every search deep-copy. Call sites read state.m_provider; a null
// pointer falls back to DefaultProvider().
//
// The interface grows one hook at a time as decisions migrate out of the engine (see
// the staged plan). Some signatures are deliberately card-specific for now and may be
// generalized once the cross-archetype patterns settle.
//
// ---------------------------------------------------------------------------------------------
// LEGACY "Hook N" DECODER -- do NOT add new numbers.
//
// Hooks used to be identified by number ("Hook 26 force-keep", "Hook 30 splice collapse") in code
// comments, commit messages, and docs/design/. The numbers COLLIDED -- 30, 22 and 16 each named
// two or three unrelated hooks -- which made the historical record ambiguous and had already
// produced a wrong cross-reference (ScaledCastVariants was labelled "Hook 28", which is really
// WantsCastOrderingSearch). Numbering is therefore retired: hooks are referred to by METHOD NAME,
// which is unique and greppable. This table decodes every legacy number so old commits and design
// docs stay readable. Where a number is listed twice, BOTH readings existed -- disambiguate by the
// surrounding text.
//
//    1  TutorCandidates                 16  ShouldAttackWith  |  OpponentPlaysLands (retired)
//   1b  TutorToBattlefieldPutOrder      17  CastOrderRank
//    2  FetchCandidates                 18  XCandidates
//    3  ShouldEmitRiskyAltPayload       19  SituationalCardRank
//    4  CanAutoFireAltPayload           20  PreferHoldLandDrop  |  ShouldEmitUntapRitual
//    5  CastEnablerFirst                21  HoldDeferredDropForLethal  |  BranchSoulfireOwnTargets
//    6  HasAnyDigSource /               22  HoldDeferredDropForFurtherDig  |  NcLandDropTempoBonus
//       ShouldConsiderDig /                 |  EnumGroupCap
//       SelectDigSource                23  FetchSearchCap
//    7  LandsEdgeFireCount              24  ManaSourceRank
//    8  WantVialCharge                  25  OpponentLifegainUseful
//    9  ScryKeepOnTop                   26  KeepFloor
//   9b  KeepReorderTop                  27  UseAccelPrefixCollapse
//   10  DiscardLandsFirst               28  WantsCastOrderingSearch
//   11  ShouldStageSpectacleDraw        29  PrunesAcceleratorWithoutPayoff
//   12  ShouldCastDrawEngine            30  UseSpliceCollapse  |  CastCheapestFirstWithinTier
//   13  PostDrawKeepLandName                |  ScaledCastVariants
//   14  HasExtraLethalModel /
//       ExtraLethalDamage
//   15  ArchetypeCardValue  |  ComboCardValue
//
// Never assigned: no hook was ever numbered above 30. ImpulseFloatColorRedOnly /
// RestrictSacColorsToHasteAndRed were added unnumbered.
// ---------------------------------------------------------------------------------------------

#include "../core/EnvFlags.h"   // EnvOn: SearchesWalkerCastActivation's lever
#include "../core/GameState.h"
#include "../core/CtrlPerms.h"   // control-mode v5 Q5: the opponent-target value order (inert at ctrl_perms == 0)
#include "../core/ManaPool.h"
#include "../cards/CardDatabase.h"
#include "../core/LandAbilityLoss.h"   // Blood Sun: LandNonManaAbilitiesSuppressed
#include "../core/DuelHooks.h"   // duelhook::t_land_life (LandTimingRuleLive; false outside a duel side)
#include "KeepModel.h"    // KeepGuard (Undecided / ForceKeep / ForceMulligan) for the keep-floor hook
#include "PlanContext.h"  // PlanTraits for the reserve-override hooks (Action-free header)
#include "ProviderHeuristicRequired.h"   // RequiredHeuristic (ImplementsRequiredHeuristic)
#include "../core/MadnessTypes.h"   // MadnessOption / MadnessWindow (MadnessCastDefault)
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <tuple>
#include <string>

struct TopDisposition;   // core/GameLogger.h
enum class LookKind;     // core/GameLogger.h
#include <vector>

struct Action;
namespace duelprov { struct OpponentProfile; }   // ai/duel/OpponentProfile.h (the duel hooks below)
class DecisionProvider;
// THE READ CONTEXT OF A DUEL THREAT-TIER READ (DecisionProvider::ThreatTier; duel-threat-tiers-draft.md E1 and the USER's
// Q4 amendments, 2026-12-22). The REMOVER fills it: what kind of answer it is ordering targets for, and itself (the
// owner's declaration may weigh what a permanent threatens of the remover's: the Parallax Wave value).
struct ThreatCtx
{
    // A TEMPORARY answer: the permanent comes back (Sink into Stupor's bounce). Default: a permanent answer (destroy,
    // exile, a Wave exile while it lasts, damage).
    bool temporary = false;
    // The remover's own duel class (its own tier declaration rates its permanents). Null: no such read.
    const DecisionProvider* remover = nullptr;
};

// Mechanics supplied to a provider that ranks an emerge victim for depth-0 play.
// The solver computes payment and combat; the provider owns the judgement weights.
struct EmergeVictimRankMetrics
{
    int hard_cost_value = 0;
    int emerge_cost_value = 0;
    int lost_attack_now = 0;
    int lost_attack_later = 0;
    bool hard_without_attackers = false;
    bool lethal_attack = false;
};

// THE SCORED CANTRIP ORDER's inputs (DecisionProvider::CantripReadinessOf / ScoreTopDisposition; design:
// docs/design/cantrip-search-optimization.md §3.3). Computed ONCE per resolution, before the candidates
// are scored.
// ONE BATCH of DecisionProvider::CantripPlanOf calls: the engine's plan-admission loops (PutBackPickAt's derivation,
// PutBackCandidates) ask the plan of every candidate of ONE resolution with the SAME state and the SAME readiness
// object. A provider may memoise per-resolution facts its plan hook derives from those two alone for the lifetime of
// the batch (t_id != 0; ids are per-thread, unique per batch). Outside a batch t_id is 0 and nothing may be reused.
namespace cantripbatch
{
inline thread_local unsigned long long t_id   = 0;
inline thread_local unsigned long long t_next = 0;
struct Scope
{
    unsigned long long prev;
    Scope() : prev(t_id) { t_id = ++t_next; }
    ~Scope() { t_id = prev; }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};
}   // namespace cantripbatch

struct CantripReadiness
{
    int  k = -1;                 // our draw steps before the payoff turn (0 = this turn); -1 = unknown
    int  c = 0;                  // payoff actions payable on that turn (Cyclone: creature cycles)
    bool missing_piece = false;  // a piece the payoff needs is not in hand / on the battlefield
    bool shuffle_after = false;  // a library shuffle is available AFTER the cantrip this turn
    int  dead_in_hand  = 0;      // hand cards the provider rates as dead (keep need 0)
    std::vector<int> keep_need;  // per HAND index: the provider's cost of removing that card (its scale)
    int  aux[20] = {};           // provider-private context computed with the readiness (read by its scorer)
};
// ONE candidate of a put-back / reorder resolution, as its RESULT. The pointers live for the duration of the
// ScoreTopDisposition call only.
// One Apex Altisaur fight chain (DecisionProvider::AltisaurFightChainOrder): the opposing creatures fought, in order
// (card numbers), and its outcome off the board it was computed on.
struct AltisaurChain
{
    std::vector<int> targets;     // card numbers, fought in order (the ETB fight, then each enrage fight)
    int  killed       = 0;        // opposing creatures that die
    int  killed_value = 0;        // sum over them of mana value + power (the agent's threat proxy)
    int  self_damage  = 0;        // damage marked on the Altisaur at the end
    int  self_left    = 0;        // its lethal toughness minus that damage (0 when it dies)
    bool self_dies    = false;
};

struct TopDispositionView
{
    bool putback  = false;       // Brainstorm-style: cards leave the hand for the library top
    bool shuffle  = false;       // the candidate shuffles the library (Ponder's "you may shuffle")
    int  draw_now = 0;           // how many of `top` the resolving spell itself draws right after (Ponder: 1)
    const Card* top[8] = {};     // the KNOWN top-of-library sequence after the candidate, top first
    int  n_top = 0;
    int  removed[2] = { -1, -1 };   // put-back: the HAND indices that leave the hand, top first
    int  n_removed = 0;
};

// A "scaled cast" variant of a spell whose mana cost depends on how much OUTPUT it commits -- the
// divided-damage analogue of an {X} value. `face` damage reaches the opponent; the total `cost` is
// what committing that much face costs (all discounts already applied). An archetype's
// ScaledCastVariants() hook returns the sensible levels; the engine emits one mutually-exclusive cast
// per variant and the plan enumerator + search pick among them. See DecisionProvider::ScaledCastVariants.
struct ScaledCastVariant
{
    int      face = 0;   // damage dealt to the opponent's face at resolution
    ManaCost cost;       // finalized total cost for committing that much face
};

// --- EOT dominance axis directions (docs/design/eot-dominance-pruning.md) -------------------------
// Which way is a resource axis MONOTONE for this deck? With everything else equal, does MORE of it
// dominate, does FEWER, or is neither true? EqualRequired is the FAIL-CLOSED default: an axis with
// no declared direction stops being a comparable axis and becomes an exact-match field, so an
// undeclared (or newly added) resource can only cost the prune reach, never soundness. That rule is
// the 2026-08-14 storage-counter key-hole lesson applied preemptively: BuildSimKey omitted
// `storage_counters` and canon exposed it on dragonstorm, so here every counter type is enumerated
// and anything unenumerated fails closed.
enum class DomDir : std::uint8_t { EqualRequired, MoreDominates, FewerDominates };

// The per-permanent resource axes that carry a direction. Everything NOT listed here (name,
// controller, owner, token-ness, attachment wiring, once-per-turn flags) is an exact-match field.
enum class DomAxis : std::uint8_t
{
    ChargeCounters,      // Permanent::charge_counters   -- Aether Vial
    StorageCounters,     // Permanent::storage_counters  -- Dwarven Hold / Mercadian Bazaar
    VerseCounters,       // Permanent::verse_counters    -- Aria of Flame
    AgeCounters,         // Permanent::age_counters      -- cumulative upkeep (Varchild's)
    SporeCounters,       // Permanent::spore_counters    -- the Thallid family
    QuestCounters,       // Permanent::quest_counters    -- Beastmaster Ascension
    Loyalty,             // Permanent::loyalty           -- planeswalkers
    PlusOnePlusOne,      // Counter::Type::PlusOnePlusOne
    MinusOneMinusOne,    // Counter::Type::MinusOneMinusOne
    LoyaltyCounter,      // Counter::Type::Loyalty       -- viewer mirror of Permanent::loyalty
    PoisonCounter,       // Counter::Type::Poison
    DepletionCounter,    // Counter::Type::Depletion     -- Sandstone Needle / Saprazzan Skerry
    // Appended LAST deliberately: the raw array is indexed by this enum, so a new axis inserted
    // mid-list would renumber every existing one. Zero on every permanent that is not a Saga, so
    // adding it changes nothing for any other deck.
    LoreCounters,        // Permanent::lore_counters     -- Sagas (CR 714)
    // Appended after LoreCounters for the same reason it was appended: the raw array is indexed
    // by this enum. Zero on every permanent that is not a fading one, so no other deck moves.
    FadeCounters,        // Permanent::fade_counters     -- Saproling Burst (CR 702.32)
    // Appended LAST, same reason as the two above: the raw array is indexed by this enum, so an
    // axis inserted mid-list renumbers every existing one. Zero on every permanent that is not an
    // Equipment a hone source has touched, so no other deck moves.
    HoneCounters,        // Permanent::hone_counters     -- Dwalin, Weaponmaster
    // Appended LAST, same reason. Zero on every permanent but Migloz, Maze Crusher, so no other deck moves.
    OilCounters,         // Permanent::oil_counters      -- Migloz, Maze Crusher (Beasts E)
    _Count
};

// The dig worlds a candidate plan is offered BESIDES itself (DecisionProvider::DigOfferAt). The plan's own
// dig, if any, is the provider's ShouldConsiderDig at the end of its apply; these are its siblings.
struct DigOffer
{
    bool no_dig           = false;   // a NO-DIG twin (Plan::dig_choice 0)
    bool while_affordable = false;   // a DIG-WHILE-AFFORDABLE variant (Plan::dig_choice 1)
    // Which plans get them: every plan (a dig source exists now), or only a plan whose OWN land drop is a
    // sac-draw land (the source arrives with the drop).
    enum class Plans { None, All, SacDrawDrop };
    Plans plans = Plans::None;
    bool Any() const { return (no_dig || while_affordable) && plans != Plans::None; }
};

// The Lotus lands' sacrifice-menu width for a land not yet played (LotusSacrificePickCount, core/SpellEffects.h --
// defined in SpellEffects.cpp: this header cannot include SpellEffects.h). Read by LandEntryPinCandidates.
int LotusSacrificePickCountFor(const GameState& s, int controller, const CardDefinition& def);
// Mystic Sanctuary's entry pins (RecurToTopNames / ResolveRecurToTopTrigger, core/SpellEffects.h; defined in
// SpellEffects.cpp for the same reason): {} when the land would enter tapped (no trigger) or the graveyard holds no
// eligible card; else every distinct eligible name 1..n in graveyard order, then 0 (decline) -- "do nothing" is
// always offered. Read by LandEntryPinCandidates.
std::vector<int> RecurToTopPinsFor(const GameState& s, int controller, const CardDefinition& def);

// THE RANKED OBJECT (MTG_RANK_OBJECT_COLORS, heurarm RANK_OBJECT_COLORS; default ON). ManaSourceRank is keyed on the
// DEFINITION, but some sources' colours are a property of the OBJECT: an etb_choose_color permanent locks its colour
// as it enters (CR 614.12), so a CLB Gate makes its printed colour or the chosen one (a dual), and Thran Portal /
// Coldsteel Heart the chosen one (mono). Read off the definition, every one of them carried the five-colour menu
// and ranked "rainbow" (50) -- spent LAST, after the board's genuinely flexible sources. Maze's End, gate
// claude-queue-20261121a s30006540 T3: Gond Gate ({C} + the Gates' R/G/B, ranked 40) paid Sylvan Scrying's {G}
// ahead of a Cliffgate locked to G, and the continuation's Guild Summit -- whose {U} only Gond makes, once the
// fetched Heap Gate is in -- was dropped. A rank site that holds the permanent opens a RankObjectScope; the colour
// ladder (ManaSourceRankBase) then reads EffectiveProducesFor for that object when it is colour-locked.
// ORDER ONLY: the payer still taps any source a cost needs, and the complete backtracker is unchanged.
inline thread_local const Permanent* g_rank_object = nullptr;
struct RankObjectScope
{
    const Permanent* prev;
    explicit RankObjectScope(const Permanent* p) : prev(g_rank_object) { g_rank_object = p; }
    ~RankObjectScope() { g_rank_object = prev; }
    RankObjectScope(const RankObjectScope&) = delete;
    RankObjectScope& operator=(const RankObjectScope&) = delete;
};

class DecisionProvider
{
public:
    virtual ~DecisionProvider() = default;

    // A provider may omit an early on-demand land-payment policy only when its
    // deck's remaining decisions cannot benefit from that policy this turn.
    virtual bool SearchEarlySacLandPolicy(const GameState&, const std::vector<Action>&) const
    { return true; }

    // Which archetype provider a deck routed to -- OBSERVABILITY, not a decision input. Archetype
    // detection is by card params (SelectDecisionProvider), and it has silently MISROUTED decks three
    // times (Goblins -> AntiLifegain via Goblin Matron's tutor_to_hand; Mirrorwing -> Goblins via
    // Goblin Instigator's etb_self_creates_tokens; FiveColour -> AntiLifegain via its fetchlands),
    // each caught only after a deck had been measured under another archetype's heuristics. Nothing
    // printed which provider was in force, so nothing could have caught them earlier. Pure reporting:
    // no engine path branches on this.
    virtual const char* Name() const { return "Generic"; }
    // "A PROVIDER HEURISTIC IS REQUIRED" (ProviderHeuristicRequired.h, docs/design/provider-heuristic-required.md):
    // does this provider implement the deck-specific policy for `h`? A deck holding a card that carries a registered
    // decision is REFUSED at setup under a provider that answers false (USER 2026-11-18: "fully searched and what you
    // mentioned are both unacceptable for normal usage"). The root / generic answer is false. A provider answers true
    // only for a policy it really implements in the named hook.
    virtual bool ImplementsRequiredHeuristic(RequiredHeuristic h) const { (void)h; return false; }
    // A deck-specific searched periodic target sequence for Hedron Crab. Zero
    // means no narrowing policy has been supplied; the solver must not silently
    // use a bounded sequence for such a deck.
    virtual int HedronMillTargetPolicyPeriod() const { return 0; }
    // A deck provider may fold Hedron policies for a plan proven to cause no
    // landfall before the scoped policy expires. The solver proves that narrow
    // case from the plan shape; the default keeps every policy.
    virtual bool FoldsZeroTriggerHedronPolicies() const { return false; }
    // A provider may fold policy bits that no trigger in a bounded plan can
    // read. The solver retains all masks for any unclassified action or land.
    virtual bool FoldsUnusedHedronPolicyBits() const { return false; }
    // Surgical Extraction's optional-copy subsets are exhaustive by default.
    // A deck may supply an explicit large-copy search narrowing.
    virtual bool NarrowsSurgicalSubset(int) const { return false; }
    struct SurgicalTargetOption
    {
        int owner = 0;
        std::string name;
        int graveyard_copies = 0;
        int hand_copies = 0;
        int library_copies = 0;
        int library_mana_value = 0;
        bool graveyard_shuffle = false;
    };
    // The generic search retains every possible target, including names a
    // preceding same-plan mill could put into a graveyard. A deck provider may
    // shortlist those speculative names; live human play keeps the full menu.
    virtual void SurgicalTargetCandidates(const GameState&,
                                          std::vector<SurgicalTargetOption>&) const {}
    // A deck may defer the autonomous target choice until the cast, after an
    // earlier same-plan mill has revealed which names are actually in a graveyard.
    virtual bool DefersSurgicalTarget() const { return false; }
    virtual std::string SurgicalCastTarget(const GameState&, const std::string& pin) const
    { return pin; }
    // A deck may use the life-paid Phyrexian cast as its sole autonomous
    // candidate when that payment is legal. Human play keeps both costs.
    virtual bool LifeOnlyPhyrexianCast(const GameState&, const CardDefinition&) const
    { return false; }
    // The provider chooses a creature type for an entering permanent. The shared enter
    // cascade applies the choice; deck-specific preferences belong in provider overrides.
    virtual uint16_t ChosenCreatureSubtypeId(const GameState& state, int controller,
                                              const CardDefinition& entering) const;
    // P16 Pithing Needle's name menu (SpellEffects.h NeedleNameMenu builds `menu` from the state: the inert class "" and
    // every distinct name with a non-mana activated ability among the opponent's cards the state holds). A provider may
    // ORDER the menu or RESTRICT it (a lossy restriction ships default off and is a USER question); the engine re-adds
    // the inert class if a provider dropped it (naming nothing is always available). The front is the unpinned pick
    // (a put, the playout beyond the horizon). The duel's DuelBase override APPENDS the matchup names (the opponent's
    // printed list, OpponentProfile::decklist) -- knowledge the engine's state cannot see, not a narrowing.
    virtual std::vector<std::string> NeedleNameCandidates(const GameState&, int /*controller*/,
                                                          std::vector<std::string> menu) const
    { return menu; }
    // W1-8 The Stone Brain's name menu (SpellEffects.h StoneBrainNameMenu builds `menu` from the state: every distinct
    // name in the target opponent's graveyard, hand and library as the state holds them). A provider may ORDER it or
    // RESTRICT it (a lossy restriction ships default off and is a USER question: e.g. the proposed "Stone Brain is dead
    // in goldfish" prune); the engine appends the inert class "" after the provider (re-added if dropped). The duel's
    // matchup names (OpponentProfile::decklist, plan Q-B5-6) are W3-ZN's override -- not built here.
    virtual std::vector<std::string> StoneBrainNameCandidates(const GameState&, int /*controller*/,
                                                              std::vector<std::string> menu) const
    { return menu; }
    // Upper bound on freshly entered Wanderwine Prophets that can deal combat
    // damage this turn. The generic search keeps every entrant; a deck provider
    // may prove a lower bound from its available haste sources.
    virtual int ProphetsFreshCombatEventCap(const GameState&, const std::vector<Action>&,
                                             const std::vector<int>&) const
    { return std::numeric_limits<int>::max(); }
    // Upper bound on controlled Merfolk that can be legal champion or combat
    // sacrifice victims anywhere in this plan. Generic search retains its
    // broad action allowance; a provider may prove a tighter deck bound.
    virtual int ProphetsMerfolkVictimWidth(const GameState&, const std::vector<Action>& actions,
                                           int board_merfolk, int added_merfolk) const;
    // Historical burn target policy: Any targets opponent face; Multi chooses the
    // opponent creature or the existing surviving-own-creature prowess fallback.
    // Decks may opt into the complete target axis; human/unpruned always see it.
    // This is a provider-owned narrowing, not a legality restriction.
    virtual bool SearchesFixedBurnTargets() const { return false; }
    // A goldfish deck may prove that spending targeted burn on its own life or
    // permanents cannot improve its clock. Human and unpruned play retain every
    // legal target; the provider only narrows autonomous plan enumeration.
    virtual bool PrunesOwnFixedBurnTargets() const { return false; }
    virtual bool PrunesPassiveBurnTargets() const { return false; }

    // Cost-choice candidates. The generic provider preserves every legal pair; an archetype may
    // return a smaller set when its lands/fuel are interchangeable. The caller opens the full set
    // for human play and the matching unpruned audit gate. Fireblast's paid cast remains separate.
    virtual void FireblastMountainPairCandidates(
        const GameState&, std::vector<std::pair<int, int>>&) const {}
    virtual void GraveyardDamageFuelCandidates(
        const GameState&, std::vector<std::string>&) const {}
    // Grim Lavamancer's ping TARGETS (opponent 0, kAbilitySelfTarget, creature / planeswalker card numbers).
    // The generic provider keeps every legal target; a deck may RESTRICT them. The caller keeps every target
    // for human play and under MTG_UNPRUNE=fixedburntarget (the fixed direct-damage target axis).
    virtual void GraveyardDamageTargetCandidates(const GameState&, std::vector<int>&) const {}
    // W1-2 E1: a TAP PINGER's searched ping TARGETS (CollectTapPingTargets: 0 = the opponent's face, else a creature /
    // planeswalker card number, after the engine's SOUND folds). The generic provider keeps every one; a deck may
    // RESTRICT or ORDER them (a removal is a 6a prune and must be disclosed / A/B'd; anything added is dropped). The
    // caller never consults it in human play or under MTG_UNPRUNE=fixedburntarget.
    virtual void TapPingTargetCandidates(const GameState&, const Permanent& /*pinger*/, std::vector<int>& /*targets*/) const {}
    virtual bool OffersPaidFireblastCast(const GameState&) const { return true; }

    // TutorCandidates -- tutor priority: ordered library card-name candidates for a tutor
    // (Idyllic / Enlightened). 1 = decided, >1 = search picks, {} = whiff.
    virtual std::vector<std::string>
    TutorCandidates(const GameState& s, int controller, const CardParams& pp) const = 0;

    // Tooth and Nail's searched compound axis. The two library picks enter the
    // hand before the two hand-put picks are made, so a provider may narrow a
    // COMPLETE legal tuple. The engine resolves the pinned tuple verbatim.
    // Human play and MTG_UNPRUNED(Tutor) bypass this hook.
    virtual bool ToothAndNailCandidateOk(const GameState&, int, int,
                                         const std::vector<std::string>&,
                                         const std::vector<std::string>&) const { return true; }

    // TutorMarksSuggested -- HUMAN PLAY only: should the tutor chooser MARK the provider's narrowed
    // candidate set (its pruned TutorCandidates) among the full legal list it offers? The menu is never
    // narrowed and never reordered (reference replays index into it) -- the marked names get a
    // "suggested" badge, like the Aura host ranking's pick (USER 2026-10-06). Default false: every
    // other tutor's decision payload stays byte-identical. BrunaProvider marks Glittering Wish.
    virtual bool TutorMarksSuggested(const CardParams& /*pp*/) const { return false; }

    // TutorToBattlefieldPutOrder -- tutor-TO-BATTLEFIELD put ORDER + SELECTION (Dragonstorm). Returns the
    // ordered list of card NAMES to put onto the battlefield for a `tutor_to_battlefield` resolution that
    // puts up to `max_puts` (= the storm total, already capped at library Dragons by the caller). Names may
    // REPEAT to honour multiplicity (two "Scourge of Valkas" entries == put 2 Scourges); the returned length
    // is <= max_puts. Unlike TutorCandidates (which the engine expands to every library copy of each listed
    // name in library order), this is an EXACT max_puts-aware SUBSET selection PLUS a single deterministic
    // put-order -- so when N is small the provider can reserve a slot for a same-turn-relevant Dragon (the
    // haste-Dragon) instead of letting a run of Scourges crowd it out. The engine keeps the PUT mechanism
    // (find/remove/enter + FireEtbWatchers cascade + reshuffle); only the which-and-in-what-order decision is
    // provider-owned. Default {} (empty) -> the engine falls back to TutorCandidates' library-order
    // enumeration exactly as before, so every non-Dragonstorm deck (and Dragonstorm under MTG_UNPRUNED) stays
    // byte-identical. Only DragonstormProvider overrides it. See PerformTutorToBattlefield +
    // analyze-Dragonstorm.md.
    virtual std::vector<std::string>
    TutorToBattlefieldPutOrder(const GameState& /*s*/, int /*controller*/,
                               const CardParams& /*pp*/, int /*max_puts*/) const { return {}; }

    // SacNamedPutTargets -- the target list of a "sacrifice N creatures named ~: put a <subtype> card
    // onto the battlefield" activation (Shadowborn Apostle, PermAbilityMode::SacNamedTutorPut;
    // TurnSolver.cpp EmitSacNamedVariants). Returning TRUE means `out` is the ORDERED, possibly
    // RESTRICTED list of library card names the activation offers, best first: the engine emits exactly
    // these (no fail-to-find; names that are not legal library targets are dropped) and sets the playout
    // eval by list rank, so the front is the leaf default -- and an EMPTY list means the activation is not
    // offered at all. FALSE (the default) = the engine's own list: every legal library target by power,
    // then the fail-to-find -- so every deck without an override is byte-identical. The unpinned
    // resolution (PerformTutorToBattlefield's TutorCandidates fill) must agree: a provider overriding this
    // also returns the same list from TutorCandidates for the same params.
    virtual bool SacNamedPutTargets(const GameState& /*s*/, int /*controller*/, const CardParams& /*pp*/,
                                    std::vector<std::string>& /*out*/) const { return false; }

    // ---- SHADOWBORN INT-9 (USER 2026-11-03: "we should have prunes for every search effect in the deck and for
    // obvious decisions like whether to cast free spells off Thumming Stone"). Every hook below defaults to the
    // engine's own (searched) behaviour, so every deck without an override is byte-identical. A provider that
    // overrides one is making a USER-ordered RESTRICTION for its deck (one answer, never searched); it must
    // return the default under MTG_UNPRUNED and in human play.
    //
    // SacNamedBodiesFixed -- the six bodies of a SacNamedTutorPut activation are the WEAKEST six on the live
    // board at activation (tapped-and-new, tapped, new-untapped, then attack-ready; lowest number first), ONE
    // code (kSacNamedWeakestCode) instead of the searched readiness-count codes.
    virtual bool SacNamedBodiesFixed(const GameState& /*s*/) const { return false; }
    // SacNamedTimingFilter -- restrict the activation's (already ordered) Demon list by the main phase it is
    // offered in (`pre_combat`: main 1). An empty result offers no activation in this phase. Default: unchanged.
    virtual void SacNamedTimingFilter(const GameState& /*s*/, int /*controller*/, const CardParams& /*pp*/,
                                      bool /*pre_combat*/, std::vector<std::string>& /*targets*/) const {}
    // SacNamedKillShortCircuit -- opt in to the verified one-activation kill cut (TurnSolver EnumeratePlans):
    // when a single SacNamedTutorPut activation (bodies already on the battlefield) followed by the attack is a
    // VERIFIED win this turn, that plan is the frame's only plan (a win this turn is the minimum win turn).
    virtual bool SacNamedKillShortCircuit() const { return false; }
    // SacCostVictimFixed / SacCostVictimLive / SacCostVictimVariant -- the victim of a readiness-route "sacrifice
    // a creature" ADDITIONAL COST (sac_additional_creature: Diabolic Intent, Culling the Weak), hard or free.
    // Fixed = exactly ONE victim, chosen on the LIVE board at the cast (SacCostVictimLive: a battlefield index,
    // -1 = none); the enumerator emits one cast variant (SacCostVictimVariant: a battlefield creature's number
    // in `bf_number`, or a creature NAME in hand in `hand_name` -- the co-cast requirement -- or neither).
    virtual bool SacCostVictimFixed(const GameState& /*s*/) const { return false; }
    virtual int  SacCostVictimLive(const GameState& /*s*/, int /*controller*/) const { return -1; }
    virtual void SacCostVictimVariant(const GameState& /*s*/, int /*controller*/, int& bf_number,
                                      std::string& hand_name) const { bf_number = 0; hand_name.clear(); }
    // A fixed victim may have one deterministic fallback when its preferred
    // same-plan hand creature cannot be paid before a sacrifice ritual. The
    // candidate is generated, then SacCostFallbackPlanAdmitted removes it
    // unless the exact cast-order walk proves the preferred route unpayable
    // and the fallback payable. No victim choice reaches the play search.
    virtual int SacCostFallbackVictim(const GameState& /*s*/, int /*controller*/,
                                      const CardDefinition& /*spell*/) const { return 0; }
    virtual bool SacCostFallbackPlans(const GameState& /*s*/) const { return false; }
    virtual bool SacCostFallbackPlanAdmitted(const GameState& /*s*/,
                                             const std::vector<Action>& /*actions*/,
                                             const std::string& /*land_to_play*/) const { return true; }
    // A depth-0/viewer ordering of emerge victims. The searched action set is unchanged:
    // every victim and the hard cast remain enumerable. Default 0 is byte-identical.
    virtual bool WantsEmergeVictimRank(const GameState& /*s*/, const CardDefinition& /*spell*/) const
    { return false; }
    virtual int EmergeVictimRank(const GameState& /*s*/, const CardDefinition& /*spell*/,
                                 const EmergeVictimRankMetrics& /*metrics*/) const { return 0; }
    // RippleFixed -- every ripple decision of this deck is a fixed answer (SpellEffects.h "RIPPLE"): every trigger
    // reveals, every castable match is taken or declined by RippleFreeCastAnswer (never -1), a free tutor takes
    // the FRONT of its candidate list at its resolution, a free sacrifice the SacCostVictimLive pick. The
    // enumerator then emits ONE ripple variant per cast (plus the granter-free twin when the granter is only in
    // hand) and no upkeep ripple fan.
    virtual bool RippleFixed(const GameState& /*s*/) const { return false; }
    // NoLandPlanDominated -- drop the pre-main "play no land" plan family (EnumeratePlansWithLandUncached's
    // add_for_land("", ""), alone and with casts) on this state: TRUE only where holding the drop can never pay for
    // this deck while a land playable at no cost is in hand (no landfall, no bounce land, nothing counts lands in
    // hand -- a held land only adds a cleanup discard). Default false = every deck byte-identical.
    virtual bool NoLandPlanDominated(const GameState& /*s*/) const { return false; }

    // UpkeepSacrificeVictim -- the victim of a MANDATORY upkeep "sacrifice a creature" trigger (Abhorrent
    // Overlord, CardParams::upkeep_sacrifice_creature; PerformUpkeepSacrificeCreature, both worlds). `source`
    // = the battlefield card number of the permanent whose trigger this is (0 = unknown). Returning TRUE
    // means the provider FIXES the victim: `pick` = a battlefield index of a creature `controller` controls,
    // and the trigger's searched victim pin is ignored. FALSE (the default) = the engine's searched,
    // identity-folded rank list. UpkeepSacrificeVictimFixed -- TRUE iff this provider fixes EVERY such
    // trigger's victim on `s` (then the enumerator emits no victim variants: TurnSolver.cpp "SEARCHED DEMON
    // TRIGGERS"). The two must agree: Fixed() true -> Victim() returns true whenever a creature is ours.
    virtual bool UpkeepSacrificeVictim(const GameState& /*s*/, int /*controller*/, int /*source*/,
                                       int& /*pick*/) const { return false; }
    virtual bool UpkeepSacrificeVictimFixed(const GameState& /*s*/) const { return false; }

    // A library tutor whose candidate list (TutorCandidates) is EMPTY is NOT CAST -- neither from hand (no
    // cast action is emitted) nor for free off a ripple reveal (the match is not castable) -- instead of
    // the engine's default whiff ("castable, fetches nothing"). Default false = byte-identical for every
    // deck. ShadowbornProvider (USER 2026-11-03: "There should always be a tutor fallback or we should not
    // cast the spell at all").
    virtual bool TutorNeedsCandidate(const GameState& /*s*/, int /*controller*/, const CardParams& /*pp*/) const
    { return false; }

    // PutTargetPolicy / PutTargetOk -- put-tutor fetch NARROWING (Birthing Pod / Chord of
    // Calling), the one place the core invariant allows a narrowing to live (the EldraziFlicker
    // precedent, and its measured lesson applies: narrow only WITH a policy that keeps the
    // contenders, because a bad cut is a quality bug the aggregate will show).
    //
    // TWO-STEP AND ALLOCATION-FREE, deliberately: the call sites live inside CollectActions,
    // which a single rich game invokes >250k times, so the policy must not scan the library or
    // build containers per call. A first version that returned a name whitelist (library scan +
    // three hash sets per call) made the s9200 gi=9 repro 3x SLOWER (6.2s -> 18.9s) -- the
    // narrowing paid more computing the whitelist than it saved narrowing. Instead:
    //   1. PutTargetPolicy(state): the few STATE-dependent gates, computed once per enumeration
    //      pass from battlefield+hand only (no library walk, no allocation). narrow=false (the
    //      default) = unnarrowed, search-primary.
    //   2. PutTargetOk(policy, def): pure O(1) param checks per library candidate.
    // Call sites keep their structural constraints on top (Pod: MV == victim+delta; Chord:
    // X = target MV) and Pod's no-fetch sentinel is unaffected. Only MeliraPodProvider
    // overrides (USER 2026-09-05 tutor policy: missing combo pieces, piece-tutors, Pod fuel --
    // "narrow them down to just the useful options").
    struct PutPolicy
    {
        bool narrow      = false;   // false = no narrowing; PutTargetOk is not consulted
        bool have_prev   = false;   // counter-prevention enabler on battlefield or in hand
        bool any_missing = false;   // some combo role absent from battlefield+hand
        bool pod_active  = false;   // a Pod is on the battlefield (gates the fuel tier)
        unsigned deck_bits = 0;     // provider-private state bits (Prevent Damage: bit 0 = skip Dina)
    };
    virtual PutPolicy PutTargetPolicy(const GameState& /*s*/, int /*controller*/) const
    { return {}; }
    virtual bool PutTargetOk(const PutPolicy& /*pol*/, const CardDefinition& /*d*/) const
    { return true; }

    // A creature tutor can create a new same-main Equipment host that was
    // absent when the turn's action set was built. Providers with that line
    // can ask the search to re-evaluate after the tutor resolves.
    virtual bool PostCreatureTutorBreakpoint(const GameState&, const CardDefinition&) const
    { return false; }

    // SacTutorPutList -- Defense of the Heart upkeep sac-tutor ("search your library for up to two
    // creature cards, put those cards onto the battlefield"): which creature cards (by NAME, an
    // ordered multiset like TutorToBattlefieldPutOrder -- repeats honour multiplicity) to put, in
    // ENTER order. This is an UPKEEP decision the search cannot branch over (same architectural
    // position as the Vial charge heuristic), so the default is a deterministic closed-form
    // immediate-drain maximisation over singles and ordered pairs of library creature names:
    // gift-token makers (etb_opp_creates_tokens) score tokens x enter-drain watchers, sweepers
    // (etb_opp_creatures_debuff) score killable-opp-creatures x death-drain watchers, watcher
    // newcomers raise the multipliers for cards entering AFTER them; total power tiebreak.
    // Human play overrides via g_play_sac_tutor_chooser. Only called for a permanent with
    // upkeep_sac_tutor_creatures > 0 -> never invoked for any other deck. Disclosed in the
    // Creature Giving Stage-6a table; A/B-able like any provider heuristic.
    virtual std::vector<std::string>
    SacTutorPutList(const GameState& s, int controller, const CardParams& pp, int max_puts) const;

    // SacTutorPutOptions -- THE SEARCHED Defense of the Heart put list (MTG_DOTH_AXIS, 2026-10-29). SacTutorPutList
    // above used to BE the decision, at the executor's upkeep and at every simulated turn boundary the search
    // crossed with depth left -- an in-window greedy pick (CLAUDE.md, NO GREEDY). Now the search branches over
    // this menu where it crosses the boundary (TurnSolver.cpp, BoundaryFan) and the plan of the turn before
    // carries the chosen RANK (Plan::doth_put_choice -> GameState::scripted_doth_put); both upkeeps resolve it
    // through DothUpkeepPutList (SpellEffects.h) against this list, built at the UPKEEP state.
    //   ENTRY 0 IS ALWAYS SacTutorPutList's ANSWER: the provider's pick is the first branch and wins every tie.
    // The rest follow in the provider's order. The DEFAULT enumerates every ordered list of up to max_puts
    // library creature cards (copies honoured), orders them by the closed-form immediate-drain score
    // SacTutorPutList maximises, and applies two folds whose proofs the provider supplies through the hooks
    // below (docs/design/searched-doth-put.md):
    //   * IDENTITY: two lists that differ only by the resolution order of puts that COMMUTE
    //     (SacTutorPutsCommute) reach the same state up to battlefield order -- one is kept;
    //   * DOMINANCE: a list with a free slot is dropped while a FREE-GAIN card (SacTutorFreeGainPut) still has a
    //     spare copy -- adding it weakly dominates.
    // A provider may only ORDER and RESTRICT, and a restriction needs its proof.
    // CONTRACT (it is cached on exactly this, SpellEffects.h DothMenuKey): a pure function of the provider, the
    // controller, max_puts, MTG_DOTH_FOLDS, our creature-enter / creature-death drain watchers, each opposing
    // creature's toughness margin in battlefield order, and the library's creature definitions with their counts
    // in first-occurrence order. An override (of this, of SacTutorPutList or of the fold hooks) that reads
    // anything else must extend that key.
    virtual std::vector<std::vector<std::string>>
    SacTutorPutOptions(const GameState& s, int controller, const CardParams& pp, int max_puts) const;
    // ...the two fold hooks (MTG_DOTH_FOLDS, default ON, gates both). The defaults prove nothing beyond the
    // trivial: two copies of ONE definition commute, nothing is free-gain. An override states its proof and the
    // conditions under which it breaks, card by card, for the pool it covers (CreatureGivingProvider).
    virtual bool SacTutorPutsCommute(const CardDefinition& a, const CardDefinition& b) const { return &a == &b; }
    virtual bool SacTutorFreeGainPut(const CardDefinition& /*d*/) const { return false; }

    // TutorHandPutList -- Ranger of Eos's ETB multi-tutor TO HAND ("search your library for up to
    // two creature cards with mana value 1 or less"): which cards (by NAME, ordered, one entry per
    // library COPY -- repeats honour multiplicity) to fetch. Resolved once at the ETB on both the
    // cast and the put path (no cast-time axis; same architectural position as SacTutorPutList).
    // Default = library order over the cards passing the tutor's type + numeric filters, truncated
    // to max_puts -- deliberately unopinionated; an archetype provider ranks (e.g. missing combo
    // outlet first, then a dork). Human play overrides via the sac_tutor chooser.
    virtual std::vector<std::string>
    TutorHandPutList(const GameState& s, int controller, const CardParams& pp, int max_puts) const;

    // ReviveCandidates -- Reveillark's LTB return ("return up to two target creature cards with
    // power 2 or less from your graveyard to the battlefield"): ordered card names to return.
    // A RESOLUTION-time pick (the trigger fires on paths no plan action carries -- a sac cost, a
    // Felidar flicker), same architectural position as SacTutorPutList. Empty (the default) =
    // The DEFAULT is the deck-agnostic ranking (qualifying creature cards, printed MV desc, then
    // name) -- a provider heuristic; the engine keeps no fallback of its own (USER HARD RULE
    // 2026-09-30). Human play overrides via the `revive` chooser. Disclosed in Stage 6a.
    virtual std::vector<std::string>
    ReviveCandidates(const GameState& s, int controller, int max_power, int max_returns) const;

    // GyReturnOrder -- the ORDER of a single-target graveyard -> battlefield return's candidates
    // (Abiding Grace's mode 2, Emeria, the Sky Ruin). `cand_numbers` = the legal candidates' card
    // m_numbers (one per distinct NAME -- copies of one card are the same object to play -- in
    // graveyard order); reorder in place, front = the default. ORDERING ONLY: never drop an entry
    // (the search branches over all of them). Default: name ascending, then the lowest m_number --
    // shuffle-independent, the MTG_TUTOR_RANKED_DEFAULT rationale.
    virtual void GyReturnOrder(const GameState& s, int controller, std::vector<int>& cand_numbers) const;

    // P7 ReanimateTargetOrder -- the ORDER of a searched reanimation target list (Reanimate, Animate Dead, Dance of the
    // Dead, Unburial Rites; E31 Unearth): `cand_numbers` = one card m_number per distinct NAME among the eligible
    // creature cards of ONE graveyard (SpellEffects.h ReanimateTargetOptions; ours, then the opponent's). Reorder in
    // place; the front is the default the playout takes beyond the horizon (the searched rank indexes the whole list).
    // ORDERING ONLY: never drop an entry. Default: printed mana value descending, then the lowest m_number -- exactly
    // Unearth's historical pick (ReanimateTargetIndex), so its unpinned / depth-0 behaviour is unchanged.
    virtual void ReanimateTargetOrder(const GameState& s, int controller, std::vector<int>& cand_numbers) const;

    // AttackReanimateTargets -- THUNDERKIN AWAKENER (CardParams::attack_trigger_reanimate): the ORDER of an
    // attack trigger's graveyard -> battlefield (tapped and attacking) candidates. `cand_numbers` = the legal
    // targets' card m_numbers, one per distinct NAME, in GyReturnOrder order; reorder in place, front = the
    // default the playout policy takes beyond the horizon (the searched rank, Plan::attack_reanimate_choice,
    // indexes this list). A provider may also RESTRICT (USER 2026-11-14: "the provider can prune other
    // options") -- such a prune must be measured against MTG_UNPRUNE and disclosed; an emptied list is
    // ignored. ROOT DEFAULT: NEUTRAL -- GyReturnOrder's order, untouched, nothing dropped. The deck ordering
    // (printed power descending, then a card without a graveyard ability first) lives in
    // RedElementalsProvider (Stage 4a, 2026-11-14).
    virtual void AttackReanimateTargets(const GameState& s, int controller, std::vector<int>& cand_numbers) const
    { (void)s; (void)controller; (void)cand_numbers; }

    // GraceOptions -- Abiding Grace's option list for ONE end-step trigger, in the order the searched
    // rank (Plan::grace_choice) indexes it; front = the default the playout policy takes beyond the
    // horizon. Each entry is kGraceGainOption (-1: "You gain N life") or the m_number of a graveyard
    // card to return. `opts` arrives as the engine's full legal list in its default order (every
    // return candidate in GyReturnOrder order, then the gain mode). The DEFAULT is that pure ordering,
    // untouched. A deck provider may REORDER and RESTRICT with a proven dominance (see
    // LifegainGraceFolds, DecisionProviders.h), but must leave at least one entry -- an emptied list
    // is ignored and the engine's list is used. Never consulted in human play's prompt (the human
    // sees every legal option).
    static constexpr int kGraceGainOption = -1;
    virtual void GraceOptions(const GameState& s, int controller, std::vector<int>& opts) const
    { (void)s; (void)controller; (void)opts; }

    // FlickerTarget -- Felidar Guardian's ETB flicker ("you may exile another target permanent
    // you control, then return that card"): the target's card.m_number, or 0 to decline. Used on
    // the PUT paths (Pod / Chord / a Reveillark return), where no cast-time plan variant carries
    // the choice; a cast rides the searched chosen_x axis instead. `self_num` = Felidar's own
    // m_number ("another" excludes it). Default declines -- only a deck provider that knows the
    // flicker's value (untap a tapped Birthing Pod, reset a Kitchen Finks) opts in.
    virtual int FlickerTarget(const GameState&, int /*controller*/, int /*self_num*/) const
    { return 0; }

    // TreasurifyTarget -- Kitesail Larcenist's ETB ("for each player, choose up to one other target
    // artifact or creature that player controls ... become Treasure artifacts"): the m_number of the
    // permanent `target_player` controls to convert, or 0 to choose none. Consulted on the PUT path
    // (Aether Vial -- no cast variant carries the choice; a cast rides the searched chosen_x axis for
    // the OWN side) and for the OPPONENT side (target_player != controller), which autonomous play
    // leaves alone. `self_num` = Larcenist's own m_number ("other" excludes it). Default declines on
    // both sides: converting an own permanent trades a body/engine for one mana, and the passive
    // opponent's creatures never attack, block or get read, so converting one is provably inert.
    virtual int TreasurifyTarget(const GameState&, int /*controller*/, int /*self_num*/,
                                 int /*target_player*/) const
    { return 0; }

    // FetchCandidates -- fetch priority: ordered land-name candidates for a fetchland.
    virtual std::vector<std::string>
    FetchCandidates(const GameState& s, int controller, const CardParams& fetch_pp) const = 0;

    // Search policy for a fetchland played from hand/top. True keeps the legal
    // battlefield hold and later activation; false resolves the zero-mana,
    // one-life fetch on play. Human play and the unpruned audit always keep the
    // hold. DEFAULT FALSE (USER 2026-11-14: "We shouldn't fetch hold for the
    // decks. Only very specific decks care about the hold."): a deck whose line
    // genuinely needs the deferred crack opts in by overriding this to true.
    virtual bool ConsiderFetchHold(const GameState& s, const CardDefinition& fetch) const
    { (void)s; (void)fetch; return false; }

    // When both timing choices support the same turn's other actions, a deck may
    // prefer holding a fetch for a later landfall trigger. The solver keeps a
    // crack that enables a new action set or wins this turn. Human play and the
    // unpruned fetch audit retain every legal timing.
    virtual bool PreferFetchHoldWhenCastUnaffected(const GameState&) const { return false; }

    // LandTimingRuleLive -- the DUEL LAND TIMING MODEL (USER 2026-12-05: "play the land or crack the fetch at the
    // earliest legal time prior to when we need it"; DuelLandTimingFold in TurnSolver.cpp). A RESTRICTION of the plan
    // list, never a pick: a plan that pays a shock's 2 life, cracks a fetch, or plays a hand shock tapped in a main
    // that is not the last, is dropped exactly when a twin plan that does NOT (the tapped entry, the held fetch, the
    // same casts with the land kept for main 2) makes the same actions -- so the land enters the way the line needs,
    // as late as legal. The land drop itself (which land, or none) stays searched. Default: on a duel side only.
    virtual bool LandTimingRuleLive(const GameState&) const { return duelhook::t_land_life; }

    // CanAutoFireAltPayload -- auto-fire safe alt payload: per-card predicate (the engine keeps the
    // deterministic re-scan loop; only the "is this free payload safe to fire" decision
    // is provider-owned).
    virtual bool CanAutoFireAltPayload(const GameState& s, int controller,
                                       const CardDefinition& def) const = 0;

    // HasAnyDigSource / ShouldConsiderDig / SelectDigSource -- dig gate + source
    // (Treasure Hunt / Land's Edge cycling/sac-draw).
    virtual bool        HasAnyDigSource (const GameState& s) const = 0;
    virtual bool        ShouldConsiderDig(const GameState& s) const = 0;
    virtual std::string SelectDigSource (const GameState& s, const ManaPool& pool,
                                         bool& out_is_sac) const = 0;
    // DigDecisionSearched -- opt this deck's dig gate into the SEARCHED axis (Plan::dig_choice):
    // the enumerator emits never-dig / dig-while-affordable variants per base plan and the
    // rollout scores them, with ShouldConsiderDig as the base plan's default and the horizon
    // behaviour (USER 2026-08-28: "searched with heuristics is the way to go"). False keeps the
    // heuristic-only gate (Treasure Hunt's measured greedy; every digless deck trivially) -- but not
    // as an AUTOMATIC action: under MTG_DIG_SEARCHED_CHOICE (default ON; USER 2026-10-13 "It
    // shouldn't be automatic") each base plan gets a no-dig twin, so where ShouldConsiderDig passes the
    // search chooses dig vs no-dig; where it fails nothing digs. False means "no dig-while-affordable
    // variant" (the USER's 2026-09-29 clairvoyance ruling), not "no choice". Which worlds a deck actually
    // offers is DigOfferAt's (below): a deck that wants its dig prunes the choice there (Treasure Hunt).
    virtual bool        DigDecisionSearched() const { return false; }
    // DigOfferAt -- THE DIG DECISION'S OPTIONS, BUILT BY THE DECK (USER 2026-10-14: "dig-while-affordable
    // is okay as a search prune in a provider heuristic if the deck desires it. It is not okay as greedy
    // logic built into the search." / "I have a preference for actually building the logic and prune into
    // the provider ... Or a utility that the provider can reference."). The dig worlds each candidate plan
    // is offered at this state besides itself; the engine materialises exactly this and decides nothing
    // about it. Build it from the shared utilities (DecisionProviders.h): SearchedDigOffer -- the searched
    // choice, this default (with the dig-while-affordable variant for a DigDecisionSearched deck) -- or
    // DigOfferPrunedToGate, the deck's one-option prune (TreasureHuntProvider).
    virtual DigOffer    DigOfferAt(const GameState& s) const;

    // DigResolveOnlyWhenCastable -- for decks whose cycling is FREE and therefore constant
    // (Fluctuator). It began as a 5f PERFORMANCE lever and MEASURED AS A PLAY-QUALITY FIX; both
    // halves are real, so do not read it as a speed-for-quality trade.
    //
    // WHAT IT FIXES. The dig loop digs THROUGH lands and, on the first NONLAND drawn, runs a nested
    // breakpoint re-solve and then BREAKS -- "once we have action we are no longer stuck". That is
    // right for Treasure Hunt, where digging is a means of FINDING action. It is wrong for a deck
    // where CYCLING IS THE ACTION: the break halts the combo mid-turn, and because the nested
    // re-solve digs again, every node of the search spawned a nested search (recursion).
    //
    // SOUNDNESS. The re-solve exists so a card the dig just FOUND can still be cast this turn. When
    // nothing in hand is castable with the mana currently available, that re-solve cannot cast
    // anything: the only state the cycle changed is one card hand->graveyard, one card
    // library->hand, and (for a free cycle) no mana at all. So skipping it and CONTINUING to cycle
    // reaches the same states more cheaply, rather than dropping a line. The castability probe is
    // deliberately whole-HAND rather than just-the-drawn-card, which is what makes it safe when a
    // cycled creature turns a held Unearth live.
    //
    // MEASURED (Fluctuator, 40 games, seed 9001, d3/b200, per-game via MTG_DUMP_WINS):
    //   re-solve always : avg 5.6750, 10m42 CPU, 9 games > 30 s
    //   this hook on    : avg 5.0000,  7m12 CPU, 6 games > 30 s
    //   per game: 20 of 40 FASTER, 0 SLOWER -- strictly dominant.
    //
    // Returning true is opt-in per provider and is opened for the standing A/B by
    // MTG_UNPRUNED / MTG_UNPRUNE=digresolve. Base returns false -> every other deck keeps the
    // re-solve-always behaviour and is byte-identical.
    virtual bool        DigResolveOnlyWhenCastable() const { return false; }

    // DigResolveEvenOnLand -- run the dig loop's nested re-solve after a LAND draw too, when the
    // provider reports a DEPLOYMENT PENDING. The loop's `if (!drew_land)` gate is one more
    // Treasure Hunt assumption: there the only reason to re-solve is "the dig just FOUND a
    // nonland, cast it". Fluctuator's signature line breaks it: cycle a Drannith Stinger into the
    // graveyard, then cast Unearth to put it onto the battlefield -- the card that made Unearth
    // live is the one that LEFT the hand, not the one drawn, so what the next draw is has nothing
    // to do with whether the re-solve is wanted. Every pingless draw between the Stinger hitting
    // the yard and the Unearth resolving is a card the kill will not have (references s2/s10: the
    // human's T3/T4 kills need nearly the whole remaining stream as pings).
    //
    // Returns true only while that rebuy is LIVE: threat in the graveyard, none on the
    // battlefield yet, and the reanimation castable from the mana available right now. Base
    // returns false -> every other deck keeps the land-draws-never-resolve behaviour,
    // byte-identical.
    virtual bool        DigResolveEvenOnLand(const GameState& s) const
    {
        (void)s;
        return false;
    }

    // DigUsesDrawnLandDrop -- a land the dig loop DRAWS is considerable as this turn's LAND DROP.
    // USER 2026-10-14 (Fluctuator): "Why can't we use a land drawn by cycling? We should be able to
    // consider it whether this is in a go-off heuristic or actual search."
    //
    // The loop has three gaps that together make such a drop unreachable at ANY budget on a deck
    // with no second main (the searched depth suppresses main 2's greedy land play, so a drop the
    // chain does not spend is lost for the turn):
    //   (1) a land draw never opens a re-solve (`resolve_now = !drew_land || ...`);
    //   (2) at a NONLAND draw, AnyHandCastableNow reads only the battlefield's mana, so a held card
    //       that the open drop + a land in hand would pay for reads "uncastable" and the re-solve
    //       is skipped (DigResolveOnlyWhenCastable);
    //   (3) when the chain ENDS with the drop still open, nothing offers it again.
    // With this hook on, the loop asks DropOpenLandEnablesCast at (1) and (2) -- a re-solve opens
    // only while the drop is open AND playing a land in hand makes a held nonland castable that is
    // not castable now (which a tapped-entering land never does), so no nested re-solve fires where
    // nothing can change -- and at (3) it opens ONE final site-4 re-solve per apply when a land
    // entered the hand during the chain and the drop is still open (a drawn tapped land played now
    // is next turn's mana). Every one of these is a SEARCHED breakpoint: the continuation list
    // already carries the land-drop entries and the "play no land" EMPTY world, so the engine picks
    // nothing. The provider's HoldFuelWhileComboing still skips all three while going off.
    // Base false -> every other dig deck is byte-identical.
    virtual bool        DigUsesDrawnLandDrop(const GameState& s) const
    {
        (void)s;
        return false;
    }

    // MaxDigsPerTurn / DigContinueAfterResolve -- the two remaining TREASURE HUNT assumptions in
    // the dig loop, both of which CAP A COMBO TURN for a deck whose cycling IS the wincon.
    //
    // Both loops (rollout + executor) were written for "dig until you find action, then stop":
    //   (a) a hard `guard++ < 16` per turn, and
    //   (b) `break` right after the nested re-solve casts the card the dig just found.
    // For Treasure Hunt both are right -- 16 is far past any sane dig and once you have action you
    // are no longer stuck. For Fluctuator both are WRONG, and they are the deck's missing turn.
    //
    // WHY (a) IS A HARD CEILING ON THE KILL. Drannith Stinger pings each opponent for 1 per cycle,
    // so with ONE Stinger on board 16 cycles is 16 damage against a 20-life opponent -- a T3 kill
    // is ARITHMETICALLY UNREACHABLE no matter how good the line is, and the deck is forced into a
    // second cycling turn. That is exactly the observed 10x T3 / 51x T4 split.
    //
    // WHY (b) BITES EVEN BELOW THE CAP. The re-solve fires when a NONLAND is drawn, casts it, and
    // breaks. In this deck the nonlands drawn mid-combo are Hollow One (free after a few cycles)
    // and Unearth -- so the loop stops itself at the first payoff it deploys, mid-kill. Measured
    // trace (seed 9001 gi=1): T3 cycled 14, cast a free Hollow One, STOPPED at opp 6 life with 22
    // cards still in library; the remaining 6 pings were there for the taking.
    //
    // SOUNDNESS. Neither hook narrows anything: they REMOVE two stopping conditions, so the loop
    // reaches strictly MORE states. Termination is unchanged and is not carried by the counter --
    // every iteration draws exactly one card and the loop is guarded on a non-empty library, so it
    // is bounded by library size regardless of the cap. MaxDigsPerTurn keeps a finite guard anyway.
    //
    // Defaults reproduce today's behaviour exactly (16, and break), so every other deck stays
    // byte-identical. Opened for the standing A/B by MTG_UNPRUNED / MTG_UNPRUNE=digchain.
    virtual int         MaxDigsPerTurn() const { return 16; }
    virtual bool        DigContinueAfterResolve() const { return false; }

    // LandsEdgeFireCount -- how many lands to discard to a Land's Edge this activation.
    virtual int LandsEdgeFireCount(const GameState& s, int rate) const = 0;

    // LandsEdgeFireCandidates -- the fire counts the SEARCH branches over besides the base plan's
    // LandsEdgeFireCount (Plan::le_fire_choice; a count k fires min(k, lands then in hand), 99 =
    // all). A PROVIDER PRUNE of 0..lands: the full fan measured too wide to search -- TH 2HG
    // s1001 gi15 with 8-9 lands in hand fanned 10+ variants per base plan at every level, the T3
    // search stopped at depth 1 and lost a verified T5 win at 1x/4x/16x budget. Default = the two
    // arms the deleted executor trial weighed: HOLD everything, FIRE everything. A deck whose
    // partial fires matter (keep a land for next turn's drop) widens it.
    virtual std::vector<int> LandsEdgeFireCandidates(const GameState& /*s*/, int /*rate*/,
                                                     int /*lands_in_hand*/) const
    {
        return { 0, 99 };
    }

    // WantVialCharge -- whether to add an Aether Vial charge counter this upkeep.
    virtual bool WantVialCharge(const GameState& s, const Permanent& vial) const = 0;

    // ScryKeepOnTop -- scry/surveil per-card keep decision: keep `top_card` on top (true) or
    // bottom/bin it (false). The engine keeps the reorder/bin MECHANISM (ScryTop/
    // SurveilTop); only the keep DECISION is provider-owned.
    virtual bool ScryKeepOnTop(const GameState& s, const Card& top_card) const = 0;

    // ScryVerdict -- a FIRM scry/surveil verdict for `card`, used to PRUNE the searched disposition
    // fan (TopDispositionCandidates): +1 = always keep it on top, 0 = always send it away, -1 = no firm
    // verdict (the search tries both; ScryKeepOnTop is only the default). USER 2026-10-06: "we create
    // heuristic to prune the search". Default -1 everywhere -> no pruning, byte-identical.
    virtual int ScryVerdict(const GameState& s, const Card& card) const { (void)s; (void)card; return -1; }

    // ScryKeptOrder -- the ORDER prune of a scry / surveil look (USER 2026-11-22: "we should certainly consider
    // pruning orderings of the top. Those should be something the heuristic can handle."). `kept` holds the look
    // indices of ONE set of cards kept on top, ascending (look order). A provider that owns the order of that set
    // rewrites `kept` into it (top -- drawn first -- first) and returns true; TopDispositionCandidates then offers
    // only that order of the set (the other orders of the same set are dropped from the SEARCH's candidates; human
    // play enumerates every disposition regardless). A provider prune, so it may be lossy: a deck that adopts one
    // carries the A/B. Its TopDispositionPick should put a kept set in this same order, or the set is offered twice
    // (candidate 0 in the pick's order, plus the firm order). false (the default) = every order is searched.
    virtual bool ScryKeptOrder(const GameState& s, const std::vector<Card>& looked, std::vector<int>& kept) const
    { (void)s; (void)looked; (void)kept; return false; }

    // ScryChainSingleCandidate -- a scry-watcher reveal chain (Galadriel; ScryChainCandidates in
    // core/SpellEffects.h) normally offers the search every distinct skip count, the provider default
    // first. TRUE prunes the chain to that default alone: a provider-owned ONE-OPTION prune, so it
    // belongs only to a deck whose provider carries a measured (or user-given) chain rule. Human play
    // is never pruned. Default false -> every k is searched.
    virtual bool ScryChainSingleCandidate(const GameState& s) const { (void)s; return false; }

    // ReorderSingleCandidate -- a Ponder-style reorder (cast_reorder) normally fans the search over its
    // full disposition set (every order of the looked-at cards plus the shuffle; TurnSolver.cpp
    // PonderOrderAxis). TRUE prunes that fan to the provider's own disposition (TopDispositionPick): a
    // provider-owned ONE-OPTION prune, the ScryChainSingleCandidate shape, so it belongs only to a deck
    // whose provider carries a user-given reorder rule. Human play is never pruned. Default false.
    virtual bool ReorderSingleCandidate(const GameState& s) const { (void)s; return false; }

    // ReorderKeepShuffleOnly -- TRUE narrows a Ponder-style reorder's searched fan from the full disposition
    // set (every order + the shuffle) to its two SET decisions: KEEP the looked-at cards on top in the
    // provider's order (TopDispositionPick with keep_decision 1) or SHUFFLE (keep_decision 0). The search
    // still decides keep vs shuffle; the ORDER of a keep is the provider's rule. Belongs only to a deck
    // whose provider carries a user-given order rule. Human play is never narrowed. Default false.
    virtual bool ReorderKeepShuffleOnly(const GameState& s) const { (void)s; return false; }

    // KeepReorderTop -- Ponder-style reorder keep-vs-shuffle: a SET decision over the cards looked at
    // (top N). Return true to KEEP them on top (SituationalCardRank then ORDERS them), false to
    // SHUFFLE them all away. Unlike the per-card ScryKeepOnTop gate, this judges the WHOLE set --
    // e.g. the Hinata deck must shuffle a top set that contains no way to advance toward Hinata,
    // even if one card would individually pass ScryKeepOnTop. Default mirrors the legacy rule
    // (keep iff any single card is wanted), so every non-overriding deck is byte-identical.
    virtual bool KeepReorderTop(const GameState& s, const std::vector<Card>& top) const
    {
        for (const Card& c : top) { if (ScryKeepOnTop(s, c)) { return true; } }
        return false;
    }

    // CastEnablerFirst -- cast-sequencing: should this hand cast go in the ENABLER-FIRST pass (cast
    // + resolve before other spells, so a same-turn payload sees the enabler active)?
    // The engine keeps the multi-pass apply MECHANISM; only the partition is provider-owned.
    virtual bool CastEnablerFirst(const GameState& s, const std::string& card_name) const = 0;

    // DiscardLandsFirst -- discard-to-7 policy: when shedding to hand size, prefer discarding a LAND
    // first (true) over the highest-MV card (false). Used when a Land's Edge land outlet
    // makes lands ammunition. An INPUT to CleanupDiscardCandidates below, not a separate decision.
    virtual bool DiscardLandsFirst(const GameState& s) const = 0;

    // InterchangeableRequiredGroup -- required pieces that are DIFFERENT CARDS filling ONE role,
    // so holding one makes the others redundant ("you only need one of the enabler pieces at a
    // time", user 2026-08-07). Returns the group containing `name`, or nullptr when the card has
    // no interchangeable partners. Consumed by CleanupDiscardProtected, which counts redundancy
    // over the whole group instead of by name: without this, two distinct enablers each look like
    // a "last copy" and BOTH are protected, which silently vetoes a provider's own decision to
    // shed the spare one. Deck knowledge, so it lives in the archetype provider; default nullptr
    // keeps name-only counting (byte-identical for every deck that does not override).
    virtual const std::vector<std::string>* InterchangeableRequiredGroup(const std::string&) const
    { return nullptr; }

    // CleanupDiscardProtectionWaived -- a required piece whose DISCARD protection the provider takes
    // over: true makes CleanupDiscardProtected treat this hand card as unprotected, so the provider's
    // own shed order decides when it goes. required_pieces is shared with the MULLIGAN (a hand holding
    // none of them is force-mulliganed, KeepModel ApplyKeepConstraints), so removing a piece from the
    // profile to unprotect its discard would also change which hands are kept; this waives the discard
    // half only. USER 2026-10-09 discard designs (docs/design/<deck>-discard-policy-proposal.md):
    // burn -- "Duplicates [of Eidolon] should definitely be unprotected. Similarly late game Eidolons
    // could also be removed."; Fluctuator -- exactly one of {Fluctuator, Enlightened Tutor} protected,
    // none once a Fluctuator is in play; Dragonstorm -- "We only must keep one or the other,
    // prioritizing dragonstorm". Consumed by CleanupDiscardProtected, so it covers every forced-discard
    // caller of the protection, not just cleanup. Default false = byte-identical.
    virtual bool CleanupDiscardProtectionWaived(const GameState&, const Card&) const { return false; }

    // CleanupDiscardCandidates -- cleanup discard (hand over its size limit): WHICH card to shed,
    // as hand indices in PREFERENCE order. This is the whole rule, provider-owned: the engine keeps
    // only the mechanism (move the chosen card to the graveyard).
    //
    // [heuristic-then-search]: index 0 is what a non-branching caller takes, so returning ONE index
    // decides the discard with no branch (and is byte-identical to the historical single answer);
    // returning several is what lets the search choose among them instead of trusting the ranking.
    // THE RETURN IS THE WHOLE CANDIDATE SET: the executor's searched cleanup pass
    // (AIEngine::ChooseDiscard) trials exactly the returned indices -- no more. (Until 2026-08-06
    // it fanned a probe rollout over the ENTIRE hand and used this ranking only as a tie-break,
    // which on treasure_hunt's 15-25-card cleanups is what made one bounded game cost hours; see
    // docs/design/th-d5-five-hour-game.md.) A provider needing the full ordering for a DIFFERENT
    // question (multi-card pitches: Land's Edge, retrace costs) keeps that ranking internal rather
    // than widening this return -- see TreasureHuntProvider::CleanupDiscardFullRanking.
    //
    // `required_pieces` is the deck's protected combo-piece list. It is passed in rather than read
    // off the state because the executor sources it from its own MulliganProfile while the rollout
    // reads GameState::m_required_pieces -- the same set, but the caller owns which.
    //
    // The base implementation is the engine's historical rule, so a provider that does not override
    // behaves exactly as before:
    //   1. If DiscardLandsFirst (a land outlet makes lands ammunition), the first non-staged LAND.
    //   2. Otherwise the highest-MV non-staged card that is not a protected required piece
    //      (protection scope per DiscardProtectScope; a redundant copy stays discardable).
    //   3. Last resort, when every non-staged card is protected: max-MV overall, staged preferred.
    // Defined out-of-line (DecisionProviders.cpp) because that rule lives in SpellEffects.h, which
    // includes this header.
    virtual std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const;

    // CleanupDiscardShedOrder -- the same rule, as the FULL shed ORDER: every card in the hand,
    // most expendable first. It differs from CleanupDiscardCandidates for exactly one reason, and
    // only on the two providers that have it: NARROWING the candidate set is a statement about the
    // executor's searched FAN (TreasureHunt and FiveColour each return a single index, measured, so
    // the trial rollouts have nothing to fan over -- th-d5-five-hour-game.md), not a statement that
    // the deck has no opinion about which card goes SECOND.
    //
    // A cleanup that must shed three cards needs three answers. Reading them off a one-entry
    // candidate list is impossible, which is what used to force the caller to shed one card, build
    // a fresh hand, and re-consult -- the loop this hook exists to retire. Consumed by
    // CleanupDiscardShedSet; the default is the candidate list, which for every other provider
    // already IS the whole ranking, so only the two narrowing providers override it.
    virtual std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const
    { return CleanupDiscardCandidates(s, required_pieces); }

    // PutBackRanking -- Brainstorm's "put two cards from your hand on top of your library in any
    // order" (CardParams::put_back_from_hand): `controller`'s hand as HAND INDICES, most expendable
    // first. It only ORDERS the searched put-back candidates (PutBackCandidates in SpellEffects.h:
    // candidate 0 = the two most expendable, the less expendable of them on top); it never narrows
    // them -- every distinct ordered selection of hand classes is enumerated and the search picks
    // (Plan::putback_choice). An index missing from the return ranks after every listed one, in
    // hand order. Default (DecisionProviders.cpp): the deck's own cleanup SHED ORDER -- the
    // provider-owned answer to "which card is least needed in hand now" -- so a deck with authored
    // discard buckets gets a put-back default that agrees with them.
    virtual std::vector<int> PutBackRanking(const GameState& s, int controller) const;

    // Ilharg, the Raze-Boar's attack put (CardParams::attack_put_creature_from_hand, Boars I5a): the DEFAULT
    // pick among `cands` (creature cards in `controller`'s hand), as an index into `cands`. ONLY the playout
    // policy beyond the horizon / the d0 runner and the base plan's unpinned resolution read it -- inside the
    // search window the card (or decline) is the searched Plan::attack_put_choice pin, every distinct name
    // branched, so this ORDERS and never narrows. Default (DecisionProviders.cpp): the most power the put adds
    // this combat (printed power + its ETB team pump per other creature we control), a legendary we already
    // control last (the legend rule), then higher mana value, then lower card number. `cands` is non-empty.
    virtual int AttackPutDefault(const GameState& s, int controller, const std::vector<Card>& cands) const;

    // Ilharg, the Raze-Boar's death "may" (CardParams::dies_to_library_position, Boars I5b item 3): the DEFAULT for
    // an UNPINNED death -- true = put it into the library, false = leave it in the graveyard. ONLY the playout beyond
    // the horizon / the d0 runner reach it (inside the search window every death a plan causes is pinned by
    // Action::dies_tuck or Plan::attack_put_choice's tuck bit), and it pre-selects the human's `dig` yes/no when
    // nothing is pinned. Default (DecisionProviders.cpp): tuck unless another permanent of the same name stays on
    // `controller`'s battlefield (a legend-rule loser beside its survivor would be redrawn into the same rule).
    virtual bool DiesTuckDefault(const GameState& s, int controller, const Card& dead) const;

    // Sin, Unending Cataclysm's death clause (CardParams::dies_put_counters_on_own_creature_shuffle_self): "put its
    // counters on target creature you control". ORDER ONLY: permute `cands` (battlefield indices of every creature
    // `controller` controls -- the full rules-legal set, never empty here); the FRONT is what the trigger targets
    // (no search axis exists for this target yet: see ResolveDiesCountersToOwnCreature), and it pre-selects the
    // human's board click. Default (DecisionProviders.cpp): the World War Hulk chapter-II order -- a creature that can
    // attack right now first, then the most power, ties to the lowest battlefield index.
    virtual void DiesCountersTargetOrder(const GameState& s, int controller, std::vector<int>& cands) const;

    // Search-only dredge menu. Entries are physical graveyard card numbers;
    // zero means take the ordinary draw. The default keeps the complete menu.
    // Human play and the full-search oracle bypass provider restrictions.
    virtual std::vector<int> DredgeSearchCandidates(
        const GameState&, int, const std::vector<int>& numbers) const
    {
        std::vector<int> out{0};
        out.insert(out.end(), numbers.begin(), numbers.end());
        return out;
    }
    // True only when every reachable dredge menu has one answer. The in-plan
    // axis can then use that answer at resolution without replaying every plan.
    virtual bool DredgeSearchAlwaysSingleton() const { return false; }

    // Viewer suggestion for the full human menu, indexed like its 0=draw,
    // 1..n=dredger options. Independent of the search-only prune above.
    virtual int DredgeHumanDefault(const GameState&, int,
                                   const std::vector<int>&) const { return 0; }

    // Experimental provider timing for a zero-mana tap/draw/discard ability.
    // TRUE moves autonomous use to upkeep before the draw step; the shared
    // upkeep resolver applies it there and the main-phase action fan omits it.
    virtual bool UpkeepOnlyTapDraw(const GameState&, const CardDefinition&) const
    { return false; }

    // Deck-specific single-target policies for the two Gods triggers. A pinned
    // search rank still overrides these at resolution; the generic menu stays full.
    virtual bool PrunesGodTargetAxes() const { return false; }
    virtual bool UsesPhenaxGodMassMill() const { return false; }
    virtual int XenagosCombatTargetRank(const GameState&, int,
                                       const std::vector<int>&) const { return 0; }
    virtual int AthreosCoinTargetRank(const GameState&, int,
                                     const std::vector<int>&) const { return 0; }

    // PutBackRankingPerCard -- read PutBackRanking per CARD for the put-back DEFAULT (candidate 0): the
    // two or three most expendable eligible hand cards by the ranking, the less expendable of them first, moved
    // to the FRONT of the otherwise unchanged candidate list (PutBackCandidates / PutBackPickAt in
    // core/SpellEffects.h). The identity fold ranks a CLASS at its best member, so a class whose copies
    // differ in need -- a duplicate Niv beside the one being kept, a surplus Island beside two needed
    // ones -- cannot be candidate 0 without putting back BOTH copies; read per card it names exactly
    // one. Same candidate set and count, only the order moves. Default false -> byte-identical.
    virtual bool PutBackRankingPerCard(const GameState& s) const { (void)s; return false; }

    // PutBackSingleCandidate -- TRUE prunes the searched put-back fan (Plan::putback_choice, the
    // Brainstorm axis in TurnSolver.cpp AppendSubdecisionAxes) to candidate 0, the provider's default:
    // a provider-owned ONE-OPTION prune, the ReorderSingleCandidate shape, so it belongs only to a deck
    // whose provider carries a user-given put-back rule. Human play is never pruned (its put-back is
    // asked at resolution). Default false -> every candidate is searched.
    virtual bool PutBackSingleCandidate(const GameState& s) const { (void)s; return false; }

    // A nonempty answer replaces the autonomous Life from the Loam target
    // subset fan at cast declaration. Human play keeps every legal subset.
    virtual std::vector<std::string> LoamTargetSearchCandidates(
        const GameState& s, int controller, int maximum) const
    { (void)s; (void)controller; (void)maximum; return {}; }

    // CounterHarvestDefault -- Sin, Unending Cataclysm's "remove all counters from any number of artifacts,
    // creatures, and enchantments" when NO searched pin decides it: the playout beyond the horizon, the d0
    // runner, a non-cast entry (a put, a reanimation), and the human chooser's preselection. `cands` are the
    // battlefield indices CounterHarvestCandidates admits (counter-bearing, any controller, the entrant
    // excluded); the answer is a SUBSET of them. The search never reads this inside its window -- it branches
    // every subset (AppendSubdecisionAxes' harvest fan). Base rule (DecisionProviders.cpp): every opposing
    // candidate, every own Saga, every own permanent carrying only -1/-1 counters, and every own creature
    // carrying only +1/+1 counters that cannot attack this turn; a resource counter an own ability spends
    // (charge, storage, spore, quest, ...) is kept.
    virtual std::vector<int> CounterHarvestDefault(const GameState& s, int controller,
                                                   const std::vector<int>& cands) const;
    // CounterHarvestSearchSubsets -- RESTRICT / ORDER the searched harvest subsets (`all`: the engine's full,
    // identity-folded "@H<n>,<n>" list, CounterHarvestSubsets) at Sin's live probe. A provider may only return a
    // nonempty SUBSET of `all` (a one-option prune is a subset of one); the engine keeps `all` on an empty answer
    // or one naming a pin `all` does not hold. Never consulted in human play (no fan there). Default: `all`.
    virtual std::vector<std::string> CounterHarvestSearchSubsets(const GameState& s, int controller,
                                                                 const std::vector<int>& cands,
                                                                 const std::vector<std::string>& all) const
    { (void)s; (void)controller; (void)cands; return all; }

    // ENUMERATION CONTEXT the plan caches must key on: a digest of every input OTHER THAN THE STATE that this
    // provider's enumeration-time narrowing reads (a search-root board, a probe mode, ...). BuildBreakpointKey
    // folds a nonzero answer, so every memo keyed on it (the breakpoint list cache, the enum / solve memos)
    // keeps a list narrowed under one context from being served under another. 0 = nothing beyond the state
    // (every provider but one today). See GodsProvider's Loam narrowing for why this exists.
    virtual std::uint64_t EnumerationContextKey(const GameState& s) const { (void)s; return 0; }

    // The first actual own-turn draw may make Keranos deal 3 damage. A provider
    // may choose the opponent as the single autonomous in-plan target.
    virtual bool KeranosDamageFaceOnly(const GameState& s) const { (void)s; return false; }

    // A deck may refine fewer bottoming finalists in a specific game format.

    // ---- THE SCORED CANTRIP ORDER (docs/design/cantrip-search-optimization.md §3.2-3.3) -----------------
    // CantripReadinessOf -- the provider's cheap GO-OFF estimate at a cantrip resolution: k = our draw steps
    // before the payoff turn (0 = this turn), c = payoff actions payable on that turn, plus per-HAND-index
    // keep needs. TRUE turns on the scored order for this resolution: the engine scores every candidate
    // with ScoreTopDisposition and STABLE-sorts them by score, the existing order being the tie-break,
    // inside the shared PutBackPickAt / PutBackCandidates / TopDispositionCandidates (core/SpellEffects.h)
    // -- so the executor, the rollout and human play's default see the same ranks (ordinal lockstep). AN
    // ORDER ONLY: the candidate SET and its size are untouched, so at an unlimited budget the search reaches
    // exactly what it reached before. Must read only what the player KNOWS (hand, battlefield, life, the
    // cards this resolution reveals or places). Default false -> today's order, byte-identical.
    virtual bool CantripReadinessOf(const GameState& s, int controller, CantripReadiness& out) const
    { (void)s; (void)controller; (void)out; return false; }

    // ScoreTopDisposition -- score ONE candidate of a put-back / reorder resolution; LOWER = earlier in the
    // fan. A pure function of (state, readiness, candidate) -- the ordinal pin names a rank, so the two
    // worlds must sort identically. `view` holds the RESULT of the candidate: the known top-of-library
    // sequence after it (top first), the hand indices it removes (put-back), whether it shuffles, and how
    // many of the top cards the resolving spell draws right after (Ponder: 1). A shuffle candidate is placed
    // by the engine at index 0 or 1 of a reorder fan (the USER's "the shuffle is ALWAYS searched, beside
    // the best keep order"): its score only decides which of the two goes first. Returning false for any
    // candidate keeps the existing order for the whole resolution. Default false.
    virtual bool ScoreTopDisposition(const GameState& s, int controller, const CantripReadiness& r,
                                     const TopDispositionView& view, int& score_out) const
    { (void)s; (void)controller; (void)r; (void)view; (void)score_out; return false; }

    // CantripOrderKey -- the PER-FAN RANKING CACHE's key (design item 8; a pure speedup, byte-identical): append
    // to `key` EVERY input CantripReadinessOf and ScoreTopDisposition read off `s` for `controller` (and every
    // per-job flag they consult), so that two states with equal keys provably score every candidate the same.
    // The engine appends the candidate list itself (and, for a reorder, the looked cards and the library top
    // the shuffle's score reads). Every searched fan member re-applies the same prefix and reaches the same
    // resolution, so the scores are computed once per fan instead of once per member. FALSE (the default) =
    // no cache: the scores are derived at every resolution, as before. A provider that changes what its scorer
    // reads must change this key with it (MTG_CANTRIP_RANK_CACHE_VERIFY=1 re-derives every hit and aborts on
    // a mismatch).
    virtual bool CantripOrderKey(const GameState& s, int controller, std::vector<std::uint64_t>& key) const
    { (void)s; (void)controller; (void)key; return false; }

    // ---- PLAN-LEVEL CANTRIP BRANCHING (USER 2026-10-28; Cyclone ledger "Hard prunes + known-top blind test") ----
    // USER: "search options that are vastly different when needed. So for example, putting junk on top when we plan
    // to throw away those cards vs setting up a big creature to cycle into, but the heuristic would choose how to
    // fulfil those options. Similarly Ponder shuffle vs reorder, but the heuristic would choose the order of the
    // reorder. Naturally, even for these we may be able to prune the second or third plan depending on the
    // situation." A HARD PRUNE of the scored fan (a provider RESTRICTION, lossy, the USER's call to adopt): every
    // candidate is assigned to a PLAN; the engine keeps, per plan, only its best-scored candidate (the scored
    // order's first member of that plan = the heuristic's fulfilment), so the search still branches over the PLANS.
    // CantripPlanOf -- the plan of ONE scored candidate (same arguments as ScoreTopDisposition, called after it):
    // >= 0 a plan id (the engine keeps that plan's best-scored candidate), kCantripPlanKeep (-2) keep this candidate
    // ungrouped, kCantripPlanDrop (-1) drop it (a situational prune), kCantripPlanBoth (-3) belongs to
    // BOTH plan 0 and plan 1. Select each role's best candidate before folding shared winners. FALSE = no plan-level
    // admission for this resolution. The engine never leaves a fan empty (an all-dropped fan keeps its rank 0).
    // Applied inside the shared PutBackPickAt / PutBackCandidates / ScoredReorderCandidates, so the executor, the
    // rollout and the blind chooser read the same (shorter) list; must be a pure function of the resolution
    // state (and, like the scorer, of what the player knows). Default false.
    static constexpr int kCantripPlanDrop = -1;
    static constexpr int kCantripPlanKeep = -2;
    static constexpr int kCantripPlanBoth = -3;
    virtual bool CantripPlanOf(const GameState& s, int controller, const CantripReadiness& r,
                               const TopDispositionView& view, int& plan_out) const
    { (void)s; (void)controller; (void)r; (void)view; (void)plan_out; return false; }
    // CantripFanCap -- the most candidates the plan-level admission can leave in ONE put-back (putback = true) /
    // reorder (false) resolution, i.e. the search fan's width cap at enumeration (the resolution list is never
    // longer, so a wider fan's extra ranks would only clamp onto its last member). -1 = no cap (default).
    virtual int CantripFanCap(const GameState& s, bool putback) const { (void)s; (void)putback; return -1; }
    // CantripPlansActive -- is the plan-level admission on for this kind of resolution at all? The cheap gate the
    // engine reads before asking CantripPlanOf per candidate (false => byte-identical, nothing computed). Default false.
    virtual bool CantripPlansActive(const GameState& s, bool putback) const { (void)s; (void)putback; return false; }
    // CycleScryPinHeuristic -- a searched cycle seed normally carries the "whenever you cycle ... scry 1" watchers'
    // disposition as a pin (j = 0..N: bottom the top j). TRUE = no pin: the seed is emitted once, unpinned, and the
    // provider's ScryKeepOnTop decides each scry at resolution, after the reveal (a provider HARD PRUNE of the j fan
    // to its heuristic, the rule-as-prune shape: lossy, the USER's call). Default false -> every j is searched.
    virtual bool CycleScryPinHeuristic(const GameState& s) const { (void)s; return false; }
    // CycleSeedAdmissionSets -- a provider HARD PRUNE of WHICH cycler a plan's cycle seed may use, judged at PLAN level
    // (EnumeratePlans' emission) because the seed cycles AFTER the plan's casts: `if_replacer_out` = the admitted cycler
    // names when a cycle-draw replacer (Unpredictable Cyclone) is on the battlefield or cast by the plan before the cycle;
    // `if_not` = when none will be out. TRUE = filter; false (default) = every seed stays. Human play is never filtered.
    virtual bool CycleSeedAdmissionSets(const GameState& s, std::vector<std::string>& if_replacer_out,
                                        std::vector<std::string>& if_not) const
    { (void)s; (void)if_replacer_out; (void)if_not; return false; }
    // ...and the PER-PLAN refinement when the replacer is (or will be) out: is `cycler` admitted for a plan whose own
    // casts spend `plan_mana` (mana value, rituals' net output already subtracted) and `plan_blue` {U} pips before the
    // cycle? Called only when CycleSeedAdmissionSets returned true. Default: the if_replacer_out list decides.
    virtual bool CycleSeedAdmitOut(const GameState& s, const std::string& cycler, int plan_mana, int plan_blue,
                                   bool* decided) const
    { (void)s; (void)cycler; (void)plan_mana; (void)plan_blue; if (decided) { *decided = false; } return true; }

    // CleanupDiscardShedStable -- is the shed order above PREFIX-STABLE? That is: after shedding
    // its own top pick, does re-ranking the smaller hand leave the remaining cards in the same
    // order? When true (the default, and true of every bucket rule in the suite -- they choose which
    // cards to KEEP from the whole hand and shed the complement, and removing a card that was
    // already going does not change that), a cleanup that must shed three cards reads three entries
    // off ONE consultation. When false, the rule has to be asked again after every shed, because
    // shedding changes its answer.
    //
    // Treasure Hunt is the one deck that says false, and it is not an implementation wart: its
    // ranking bands SPARE copies ahead of unique cards, so shedding the duplicate Land's Edge makes
    // the survivor the deck's only outlet and moves it to the back. A prefix would shed both. This
    // is exactly the class of rule that must not be batched, so it is declared rather than assumed
    // -- MTG_DISCARD_SHED_VERIFY=1 checks the claim against the per-shed loop on every cleanup.
    virtual bool CleanupDiscardShedStable() const { return true; }

    // AttackDigPutCandidates -- Armored Skyhunter's attack trigger: WHICH of the revealed
    // Aura/Equipment cards to put onto the battlefield (ranked best-first; empty = decline the
    // "may"). `examined` is the looked-at top-N in library order; `legal` the indices of
    // Aura/Equipment cards among them. Base rule (out-of-line, DecisionProviders.cpp): the
    // largest realized-power put -- equip_power_bonus (auras: aura_power_bonus) descending, ties
    // to lower index. Provider-owned per the core invariant: the trigger resolves inside combat
    // where no plan-variant branching exists, so this pick IS the decision (disclosed 6a; the
    // human chooser overrides it in the viewer).
    virtual std::vector<int> AttackDigPutCandidates(
        const GameState& s, int controller,
        const std::vector<Card>& examined, const std::vector<int>& legal) const;

    // BrunaGatherCandidates -- Bruna, Light of Alabaster's attack trigger: "you may attach to it any
    // number of Auras on the battlefield and ... put onto the battlefield attached to it any number
    // of Aura cards that could enchant it from your graveyard and/or hand". `cands` are the legal
    // candidates (zone 0 = battlefield Aura, 1 = hand card, 2 = graveyard card; `number` = m_number).
    // Returns a RANKED list of SUBSETS (each a list of indices into `cands`); the trigger takes
    // entry Plan::bruna_gather_choice (default 0) -- the searched axis. Base rule (out-of-line) is
    // the EXACT goldfish dominance collapse, proof in DecisionProviders.cpp and pinned by
    // test_bruna.cpp: every Aura whose effect on Bruna is ADDITIVE is always taken; only a
    // host-dependent base-setter (Almost Perfect) branches take/skip. MTG_BRUNA_GATHER_FULL=1 (the
    // proof's CONTROL arm only) returns the full powerset instead.
    struct AuraGatherCand { int zone; int number; std::string name; };
    virtual std::vector<std::vector<int>> BrunaGatherCandidates(
        const GameState& s, int controller, const Permanent& bruna,
        const std::vector<AuraGatherCand>& cands) const;

    // AuraSwapRanking -- Arcanum Wings' "Aura swap: exchange this Aura with an Aura card in your
    // hand". WHICH hand Aura to bring in, as hand INDICES ranked best-first, among `legal` (hand
    // indices that could enchant the swap host). USER RULING 2026-10-05: rank on the resulting
    // damage and take the top one -- a provider-owned one-option prune, PROVEN against the fully
    // branched control arm (MTG_AURA_SWAP_BRANCH=1) in the Bruna ledger. `host_attacking` = the
    // host is already an attacker this combat (a Colossification tap is then free); in a main
    // phase the tap costs the host's attack this turn, which the ranking prices.
    virtual std::vector<int> AuraSwapRanking(
        const GameState& s, int controller, int wings_number, int host_number,
        bool host_attacking, const std::vector<int>& legal) const;

    // AttackDigAttachHost -- the same trigger's second choice: WHICH controlled creature the put
    // Equipment attaches to (0 = leave unattached). Base rule (out-of-line): the host whose
    // realized damage THIS combat rises the most -- delta = (power+bonus)*(ds_after?2:1)
    // - power*(ds_before?2:1) over the ATTACKING creatures (a non-attacker realizes nothing this
    // turn), respecting equip_min_power; ds_after counts the incoming equipment (a bare Kor
    // Duelist flips to double strike). Ties to lower card number.
    virtual int AttackDigAttachHost(
        const GameState& s, int controller, const Card& equip_card,
        const std::vector<int>& attacker_bf_indices) const;

    // EquipmentEtbAttachHost -- Sigarda's Aid: "whenever an Equipment you control enters, you MAY
    // attach it to target creature you control". WHICH creature (0 = decline, leaving it
    // unattached). `candidate_bf_indices` is the rules-legal set the CALLER built -- controlled
    // creatures, honouring equip_min_power and excluding shroud, because unlike the attack-dig
    // attach this trigger TARGETS -- and, exactly as for SoulbondPartner, the provider only
    // ORDERS that set: it never widens or narrows legality.
    // Base rule (out-of-line) shares AttackDigAttachHost's scorer, but over the candidates passed
    // in rather than attackers only: this fires at a main-phase ETB, where attackers are not yet
    // declared. Declining is a real arm, not a formality -- re-hosting an already-attached
    // Equipment can cost its prior host (Grafted Wargear).
    virtual int EquipmentEtbAttachHost(
        const GameState& s, int controller, const Card& equip_card,
        const std::vector<int>& candidate_bf_indices) const;

    // BeginCombatAttach -- Ardenn, Intrepid Archaeologist: "at the beginning of combat on your turn,
    // you MAY attach ANY NUMBER of Auras and Equipment you control to target permanent or player".
    // Two choices in one trigger: WHICH target (host_num; 0 = decline the "may") and WHICH pieces
    // (piece_nums, in the order they will be attached -- a min-power-gated piece after the bonuses
    // that make it legal). `host_bf_indices` is the rules-legal target set the CALLER built
    // (controlled creatures, shroud excluded because the trigger TARGETS); the provider only ORDERS
    // and SELECTS within it, never widens it. `pinned_host_num` != 0 means the human already chose
    // the target through the attach_host chooser and the provider decides only the pieces for it.
    // Base rule (out-of-line): per candidate host, a greedy ascent over single-piece and whole-host
    // BLOCK moves on THIS combat's projected damage (BeginCombatHostDamage: an attacker's gate power
    // x double strike, with haste and the min-power gate re-read on the board each move would
    // produce), then the host with the best total; declines when no move adds damage. Grafted
    // Wargear sitting on a host is never moved (its re-host SACRIFICES that host -- a price this
    // scorer cannot see). Provider-owned per the core invariant: the trigger resolves inside combat,
    // where no plan-variant branching exists, so this pick IS the decision (disclosed 6a; the human
    // overrides the target in the viewer).
    struct BeginCombatAttachChoice
    {
        int              host_num = 0;      // 0 = decline (nothing moves)
        std::vector<int> piece_nums;        // attach order
    };
    virtual BeginCombatAttachChoice BeginCombatAttach(
        const GameState& s, int controller, int source_num,
        const std::vector<int>& host_bf_indices, int pinned_host_num) const;

    // AttackAttachCandidates -- Raubahn, Bull of Ala Mhigo: "whenever Raubahn attacks, attach UP TO
    // ONE target Equipment you control to target attacking creature". `legal` is the WHOLE rules-legal
    // set the ENGINE built at declare-attackers (FireAttackAttachEquipment): {0, 0} = attach nothing
    // (always present -- "up to one"), plus every (Equipment, attacking creature) pair that is a legal
    // target pair AND would actually move something, identity-folded (interchangeable copies). The
    // trigger takes entry Plan::attack_attach_choice of the returned list (a SEARCHED combat pin, the
    // bruna_gather route); the front is the default (rollout leaves past the horizon, the d0 runner,
    // the human's preselection). The provider ORDERS: it must return the same multiset of entries
    // (a provider MAY drop entries only as a named, A/B-able prune -- the core invariant's licence --
    // and must keep the list non-empty). `atk_idx` = the declared attackers (battlefield indices).
    // Base rule (out-of-line): THIS combat's attack damage on the board each pair produces (every
    // attacker that is still a creature, CombatPowerOf x double strike -- Kor Duelist's ds, Lizard
    // Blades leaving combat and its grant, the min-power gate all re-read on that board), best first;
    // ties to attaching NOTHING, then lower Equipment number, then lower host number. Narrows nothing.
    struct AttackAttachCand
    {
        int equip_num = 0;   // 0 = attach nothing
        int host_num  = 0;
        bool operator==(const AttackAttachCand& o) const
        { return equip_num == o.equip_num && host_num == o.host_num; }
    };
    virtual std::vector<AttackAttachCand> AttackAttachCandidates(
        const GameState& s, int controller, int source_num,
        const std::vector<AttackAttachCand>& legal, const std::vector<int>& atk_idx) const;

    // SoulbondPartner -- CR 702.46b's "you MAY pair this creature with another unpaired creature":
    // WHICH of the legal unpaired creatures to pair with (0 = decline the optional pairing).
    // `candidate_bf_indices` is the rules-legal set the caller built (other unpaired creatures under
    // the same controller); the provider only ORDERS it, it never widens or narrows legality.
    //
    // Base rule (out-of-line): the highest EFFECTIVE power, ties to lower card number. The payload
    // in this engine is double strike, so the pair is worth the partner's power again -- pairing
    // with the biggest body is the dominant pick, and unlike the equipment host above there is no
    // "this combat" framing, since the pair persists across turns and is set at ETB (often before
    // attackers exist).
    //
    // MUST read power through DynamicBasePower, not a static P/T: Adeline's power is a
    // characteristic-defining ability (creature count) printed as 0, so a static read prices the
    // deck's largest creature at nothing and the pick silently avoids her.
    virtual int SoulbondPartner(
        const GameState& s, int controller, const Permanent& source,
        const std::vector<int>& candidate_bf_indices) const;

    // SoulbondTwinPruned -- TRUE suppresses the searched soulbond twin (Plan::soulbond_decline, the OTHER
    // side of SoulbondPartner's default; TurnSolver.cpp AppendSoulbondDeclineVariants) on this board: the
    // provider's default is then the only option the search sees -- a provider-owned ONE-OPTION prune for
    // a deck whose provider carries a user-given pairing rule. Human play is never pruned (the viewer
    // offers every legal partner). Default false -> byte-identical.
    virtual bool SoulbondTwinPruned(const GameState& s) const { (void)s; return false; }

    // LandfallCounterTargetOrder -- a TARGETED landfall trigger ("put four +1/+1 counters on target
    // Plant you control", Phylath, World Sculptor). `class_reps` arrives as battlefield indices, ONE
    // per identity class (the engine's sound fold, LandfallTargetFoldKey -- identical-in-all-state
    // candidates already collapsed), and the provider ORDERS it in place: entry 0 is the default
    // (rollout leaves past the horizon, the d0 runner, the human's preselection), and the SEARCH
    // branches over the rest (Plan::landfall_target_choice is a rank into this order). A provider MAY
    // also RESTRICT the list (the core invariant's one licence: a named, A/B-able prune), but must
    // leave it non-empty and must never add to it.
    //
    // Base rule (out-of-line): the Saga-chapter-II shape -- a body that can attack RIGHT NOW first
    // (the counters swing this turn), then the highest effective power (concentrating), ties to the
    // lowest battlefield index (the oldest). Restricts nothing.
    virtual void LandfallCounterTargetOrder(const GameState& s, int controller,
                                            std::vector<int>& class_reps) const;
    // LandEtbPumpTargetOrder -- a LAND's targeted enter pump ("target creature gets +2/+0 until end of turn",
    // Teetering Peaks; ResolveLandEtbTargetPump). The LandfallCounterTargetOrder contract: `class_reps` arrives as
    // battlefield indices, one per class after the engine's SOUND folds (identity + the inert class -- see
    // LandEtbPumpReps), and the provider ORDERS it in place (entry 0 = the default for rollout leaves past the
    // horizon, the d0 runner and the human's preselection; the search branches over the rest through
    // Plan::landfall_target_choice). It MAY restrict (a named, A/B-able prune) but must leave it non-empty and
    // never add. Base: battlefield order, restricts nothing (byte-identical -- no other deck holds such a land).
    virtual void LandEtbPumpTargetOrder(const GameState& s, int controller, std::vector<int>& class_reps) const
    { (void)s; (void)controller; (void)class_reps; }
    // LandfallDoubleTargetOrder -- the same contract, for a resolution that DOUBLES the target's +1/+1
    // counters instead of putting N (Scythecat Cub's second landfall resolution each turn). Base rule
    // (out-of-line): a body that can attack RIGHT NOW first (LandfallCounterTargetOrder's first key), then
    // the MOST +1/+1 counters (the doubling adds exactly that many), then the highest effective power,
    // ties to the oldest. Restricts nothing.
    virtual void LandfallDoubleTargetOrder(const GameState& s, int controller,
                                           std::vector<int>& class_reps) const;

    // CastTriggerTargetOrder -- a MANDATORY targeted CAST trigger over "target permanent", either side
    // (Ulamog, the Ceaseless Hunger's exile two; Ulamog, the Infinite Gyre's destroy one; `destroy` says
    // which). `class_reps` arrives as battlefield indices, ONE per identity class (CastTriggerTargetFoldKey),
    // and the provider ORDERS it in place; the engine's options are the multisets of N classes in that
    // order (rank 0 = the default; Plan::cast_trigger_target_choice is the searched rank). ORDER ONLY --
    // opponent-first is NOT a provable dominance (exiling our own land is sometimes the line; destroying
    // our own Emrakul fires its graveyard shuffle), so a provider must not restrict this list.
    //
    // Base rule (out-of-line): the opponent's permanents (smallest power first); for a destroy, our
    // indestructible permanents next (a legal no-op); then our tapped lands, our untapped lands, our
    // creatures (lowest power first), our other permanents; our cast-trigger fatties (power >= 10) last.
    // Stable, so ties keep battlefield order (oldest first).
    virtual void CastTriggerTargetOrder(const GameState& s, int controller, bool destroy,
                                        std::vector<int>& class_reps) const;
    // CastTriggerTargetRestrict -- a provider PRUNE of the same searched cast-trigger target classes (spd-prunecyc P1,
    // docs/design/duel-spd-prunecyc.md). LOSSY by the contract above (opponent-first is not a proven dominance), so a
    // provider overrides it only behind its own DEFAULT-OFF lever with named confounders. `classes` arrive already
    // ordered (CastTriggerTargetOrder); the provider may only DROP whole classes, never add or reorder. Called by
    // CastTriggerTargetClasses for the SEARCH's width and the shared resolver alike (so the rank decodes over the same
    // list), never for a human chooser and never for Raggadragga's untap-pump list. Returns true when it restricted.
    // Default: no restriction.
    virtual bool CastTriggerTargetRestrict(const GameState& /*s*/, int /*controller*/,
                                           std::vector<std::vector<int>>& /*classes*/) const { return false; }
    // CastTriggerOwnTargetsPruned -- true exactly when CastTriggerTargetRestrict would drop every class of OURS on this
    // state: the axis width then stops counting the permanents the plan itself adds before the trigger (they are ours,
    // so never a target), which would otherwise only emit ranks that clamp onto duplicates. Default false.
    virtual bool CastTriggerOwnTargetsPruned(const GameState& /*s*/, int /*controller*/) const { return false; }

    // UntapPumpTargetOrder -- Raggadragga's "untap target creature. It gets +7/+7 and gains trample until end of
    // turn" (Boars I3b). Same contract as CastTriggerTargetOrder: `class_reps` (battlefield indices, one per
    // identity class, creatures only) is ORDERED in place, never restricted; the search branches over every class
    // (Plan::cast_trigger_target_choice). Base rule: own TAPPED creatures with a mana ability that can tap now,
    // largest mana yield first (the untap is new mana this phase -- a tapped Somberwald Sage refunds 3); then own
    // untapped creatures that can still attack, highest attack power first (+7/+7 on a swing); then the rest of
    // ours (highest power first); the opponent's last. Stable (oldest first on a tie).
    virtual void UntapPumpTargetOrder(const GameState& s, int controller, std::vector<int>& class_reps) const;

    // BounceTriggerDeclineOnly -- Hullbreaker Horror's / Brinelin's optional "return target nonland permanent to its
    // owner's hand" trigger (Sea Creatures I4). true = a ONE-OPTION PRUNE to DECLINE for this source in autonomous
    // play: the trigger offers no target and takes no searched digit (the per-instance ordinal is not bumped). The
    // engine never asks it under human play (the board click offers every target). Default false (searched).
    virtual bool BounceTriggerDeclineOnly(const GameState& s, int controller, const CardDefinition& src) const
    { (void)s; (void)controller; (void)src; return false; }
    // BounceTriggerTargetOrder -- the same trigger's options when searched: `reps` holds -1 = DECLINE plus one
    // battlefield index per identity class (BounceTriggerTargetClasses), DECLINE first. ORDER ONLY here (the
    // engine rejects an add or a drop); rank 0 = the front = the playout policy beyond the horizon. Base rule:
    // no reorder (decline, then battlefield order).
    virtual void BounceTriggerTargetOrder(const GameState& s, int controller, const CardDefinition& src,
                                          std::vector<int>& reps) const
    { (void)s; (void)controller; (void)src; (void)reps; }

    // JitteSpendCount -- Umezawa's Jitte: how many charge counters to spend on "+2/+2 until end
    // of turn" for THIS attacker's combat damage. Default -1 = greedy spend-all INCLUDING the
    // double-strike mid-step earnings (see JitteDamageMath; per-turn damage-optimal). The one
    // real approximation is never SAVING counters for a future double-strike turn -- an A/B-able
    // judgment call, human-overridable in the viewer. A non-negative return spends exactly that
    // many pre-strike. Consulted by the combat core AND both attack projections, so an override
    // stays lockstep by construction.
    virtual int JitteSpendCount(const GameState& s, int available_counters) const
    {
        (void)s; (void)available_counters;
        return -1;
    }

    // FirebreatheActivations -- combat pump ("firebreathing"): how many activations to pay for.
    // Returns candidate counts in PREFERENCE order; index 0 is what a non-branching caller takes.
    // A NEGATIVE entry means "as many as the pool affords" -- the greedy maximum -- which is the
    // default, so this costs no probe and is byte-identical to the historical behaviour.
    //
    // Provider-owned because "spend the whole pool on pump" is an ASSUMPTION, not a rule: it is
    // right for a goldfish with no second main and wrong for a deck that needs to hold mana (a
    // Scourge ping, an instant). Returning several concrete counts is what lets the search decide.
    // The engine keeps the mechanism (which activation, in what order -- ApplyFirebreathing).
    virtual std::vector<int> FirebreatheActivations(const GameState& s) const
    {
        (void)s;
        return std::vector<int>{ -1 };
    }

    // ShouldEmitRiskyAltPayload -- whether to EMIT a risky alt-cost payload (Reverent Silence: free, but its
    // destroy-all-enchantments wipes the caster's own Aria/Remedy) as a searched action.
    // The engine keeps the alt-cost preconditions (alt_lifegain_cost>0 + Forest control)
    // and builds the Action; this is the wipe-vs-value gate.
    // `at_cast_time` distinguishes the two callers, and the antilife (c) replacement term is
    // scoped to it: EMISSION (false -- CollectActions deciding whether the GREEDY may take the
    // line; search nodes bypass via search_risky_live) vs the CAST-TIME GUARD (true -- vetoing an
    // already-committed cast at apply). A term open at emission hands the line to the greedy
    // policy, which cannot judge the wipe (measured d0 red on held-out twice); open at cast time
    // only, it lets a SEARCH-committed chain execute while the greedy never initiates one.
    virtual bool ShouldEmitRiskyAltPayload(const GameState& s, int controller,
                                           const CardDefinition& def, bool at_cast_time) const = 0;

    // ShouldStageSpectacleDraw -- whether to enumerate spectacle-staging plan variants for a draw spell
    // (cast a cheap damage spell first to unlock its cheaper Spectacle cost). The engine
    // keeps the variant-building mechanism; this is the archetype gate.
    virtual bool ShouldStageSpectacleDraw(const GameState& s, int controller,
                                          const CardDefinition& draw_def) const = 0;

    // ShouldCastDrawEngine -- whether to CAST a "flood engine" card (Treasure Hunt's DrawUntilNonland,
    // and cascade/retrace cards like Throes of Chaos that can cascade into Treasure Hunt).
    // Firing the engine when the drawn lands cannot be used wastes them: they hit cleanup
    // discard with no Land's Edge to throw them. The engine asks this BEFORE emitting the
    // cast candidate (so the search and the bottoming rollouts both inherit the gate).
    // Generic = always cast (byte-identical); the Treasure-Hunt provider gates on having a
    // payoff this turn (Land's Edge in play, mana to cast Land's Edge after the engine, or
    // a no-max-hand-size land to keep the draw). `def` is the engine card being considered.
    virtual bool ShouldCastDrawEngine(const GameState& s, int controller,
                                      const CardDefinition& def) const = 0;

    // TrickCastSensible -- whether casting this Treasure-making solo-target trick (Gold Rush) is a
    // line a competent pilot considers on this board. USER doctrine (2026-08-12): magnetless GR is
    // 2 mana for 1 Treasure -- NEVER a this-turn mana play; it is a ramp / mana-screw-mitigation
    // play ("essentially a way to drop a Zada or Mirrorwing a turn or more earlier") or a
    // no-point-holding-back play (redundant copies + a board). A cast with a magnet out, or one
    // whose pump could matter for this turn's lethal, is always sensible. Asked at the same
    // enumeration choke point as ShouldCastDrawEngine so the search, rollouts, and greedy
    // re-solves all inherit the gate (lockstep by construction). This is a game-understanding
    // filter, not a width cap; MTG_UNPRUNE=treasuretrickcast (UnprunedGate::TreasureTrickCast)
    // restores the ungated enumeration for audit. Default true -> every deck without a provider
    // rule is byte-identical.
    virtual bool TrickCastSensible(const GameState& /*s*/, int /*controller*/,
                                   const CardDefinition& /*def*/) const { return true; }

    // NeverCast -- a spell that can have NO effect on this deck's goldfish game, so casting it is
    // dominated by not casting it (it only spends mana). Asked at the CollectActions choke point,
    // so the search, the breakpoint continuation lists and the rollouts never enumerate it. USER
    // 2026-10-03: Skred "should never be cast via heuristic ... no reason to waste time enumerating
    // it." Default false -> every deck without a provider rule is byte-identical.
    virtual bool NeverCast(const CardDefinition& /*def*/) const { return false; }

    // CastsModelledInertCard -- does this deck CAST a goldfish_inert card whose effect IS modelled (today only
    // CardParams::pay_x_life_all_creatures_minus_x, Toxic Deluge)? goldfish_inert stays the default for every
    // provider (Unpredictable Cyclone's USER ruling 2026-10-27: "I wouldn't cast Toxic Deluge, personally"), so a
    // provider opts in here and then restricts the cast with OffersCastNow. Read ONLY by TurnSolver's
    // castable-on-its-own predicate for such a card (every other goldfish_inert reader is unchanged). A CAPABILITY,
    // not a prune: it holds in human play too. Default false -> byte-identical for every other deck.
    virtual bool CastsModelledInertCard(const CardDefinition& /*def*/) const { return false; }

    // OffersCastNow / OffersSuspend -- STATE-aware siblings of NeverCast, asked at the same CollectActions
    // choke point (search, breakpoint continuations, rollouts and d0 re-solves inherit them): may `def` be
    // CAST from hand / SUSPENDED from hand in this state? A provider prune (restrict, never pick). Default
    // true -> every deck without a rule is byte-identical. WorldfireProvider holds Rift Bolt for the combo.
    virtual bool OffersCastNow(const GameState& /*s*/, int /*controller*/, const CardDefinition& /*def*/) const
    { return true; }
    virtual bool OffersSuspend(const GameState& /*s*/, int /*controller*/, const CardDefinition& /*def*/) const
    { return true; }

    // Whether autonomous play offers a permanent's paid self-bounce ability.
    // The printed ability remains available to human play.
    virtual bool OffersSelfBounce(const GameState&, const CardDefinition&) const { return true; }

    // CastUnderCastCap -- with a cast cap live this turn (an Irencrag Feat resolved: "you can cast only
    // one more spell this turn", GameState::casts_remaining_this_turn >= 0), is `def` worth offering
    // for what is left of it? Asked at the same CollectActions choke point as NeverCast (and only while
    // a cap is live), so the search, the breakpoint continuations, the rollouts and the d0 re-solves all
    // inherit it. Default true -> every deck without a rule is byte-identical.
    virtual bool CastUnderCastCap(const GameState& /*s*/, const CardDefinition& /*def*/) const { return true; }

    // OrderedSubsetRealisable -- can the deck's own cast order realise this candidate subset? Asked by
    // both subset evaluators (Solve's consider and EnumeratePlans, lockstep) after the restrictor
    // legality test, and only for a subset holding a cast RESTRICTOR (max_casts_after) or a SPLICED
    // cast -- the two shapes whose payability the order-free totals cannot see. Dragonstorm
    // (MTG_DRAGONSTORM_USER_ORDER): a subset whose Apex of Power can only be paid after Irencrag (the
    // trap the USER ruled out), or whose splice can only be paid by revealing a copy already cast, is
    // not a line. Default true.
    virtual bool OrderedSubsetRealisable(const GameState& s, const std::vector<Action>& cands,
                                         const std::vector<int>& sel) const
    { (void)s; (void)cands; (void)sel; return true; }

    // TakeFreeCast -- the "you may cast it without paying its mana cost" call on a cascade hit /
    // Breaching Dragonstorm find / Creative Technique find. `found` is the card offered.
    // Default TRUE (take it): against the passive goldfish opponent a free nonland spell is
    // never worse than the alternative disposition (cascade bottoms it, Breaching Dragonstorm
    // banks it to hand, Creative Technique strands it in exile), and every hit in the pool is
    // pure upside. Provider-owned so any narrowing away from that is a NAMED, A/B-testable
    // decision (core invariant) -- and the human chooser overrides it at the real-resolution
    // sites regardless. Disclosed in each deck's Stage 6a.
    virtual void IncineratorTargetCandidates(const GameState&, int damaged_player, int amount,
                                              std::vector<int>& out) const;

    // ReflectTargetCandidates -- a damage-reflection trigger's target set (core/DamageReflection.h:
    // Boros Reckoner "any target", Screaming Nemesis "any other target", "target player"), asked as the
    // trigger RESOLVES (the lazy-target equivalence, docs/design/damage-reflection-pipeline.md 4.1).
    // `io` arrives as the engine's legal set AFTER its sound folds, as stable ids: a player p is
    // -1 - p, a permanent is its Card::m_number; the opponent's face first. A provider may only
    // RESTRICT or ORDER it (the house rule); the engine branches over what is left. `kind` is the
    // CardParams::ReflectTo value, `src_number` the reflector's m_number (it may already be gone).
    // DEFAULT: unchanged.
    virtual void ReflectTargetCandidates(const GameState& /*s*/, int /*src_number*/, int /*controller*/,
                                         int /*amount*/, int /*kind*/, std::vector<int>& /*io*/) const {}

    // RedirectWindowAdmitted -- may `controller`'s en-Kor redirection abilities (Shaman en-Kor's {1}{W} source pull,
    // Nomads / Shaman en-Kor's {0} shields) be offered to the AUTONOMOUS search in a damage event of kind `window`
    // (dmgrx::RiderWindow: 1 Sweep, 2 Reflection, 3 AuraHost, 4 SelfPing) whose source `src_controller` controls?
    // The engine models the abilities in EVERY damage event (step 9b); a provider may only RESTRICT which events
    // offer them (refusing = no pull, no shield, no mana: the legacy outcome). Never consulted under human play.
    // DEFAULT: every window.
    virtual bool RedirectWindowAdmitted(const GameState& /*s*/, int /*controller*/, int /*window*/,
                                        int /*src_controller*/) const { return true; }

    // DamageBackAuraHostCandidates -- the host set of a creature Aura whose host IS its effect
    // (CardParams::aura_host_damage_back, Guilty Conscience), as CollectActions emits one cast variant per host.
    // `io` arrives as the engine's legal hosts (LegalEnchantTargets, battlefield m_numbers). A provider may only
    // RESTRICT it; the engine drops anything added and keeps its own list if the result is empty. Never consulted
    // under human play. DEFAULT: unchanged.
    virtual void DamageBackAuraHostCandidates(const GameState& /*s*/, const CardDefinition& /*aura*/,
                                              std::vector<int>& /*io*/) const {}

    // CreatureAuraHostRank -- a DECK's ORDER over a creature Aura's hosts, read by the AURA CAST HOST RANKING
    // (core/SpellEffects.h, AuraHostKey::combo: compared right after "lethal this turn", ahead of the damage
    // terms). `aura` is attached to `host` on the ranked board; the board's sum over its own attached Auras is the
    // term. Every consumer of the ranking reads it -- the search's plan dedup, the late-bound host walk
    // (BindAuraLateHosts), Solve's host collapse and ResolveEnchantTarget's fallback -- so the executor and the
    // rollout cannot disagree. ORDER only: nothing is refused, and human play / MTG_UNPRUNED (whose plan
    // signature keys the host) still offer every host. Consulted only when RanksCreatureAuraHosts() (the cheap
    // gate: no other deck walks the attachments). DEFAULT: 0 (the USER's 2026-10-06 ranking unchanged).
    virtual bool RanksCreatureAuraHosts() const { return false; }
    virtual int  CreatureAuraHostRank(const GameState& /*s*/, const CardDefinition& /*aura*/,
                                      const CardDefinition& /*host*/) const { return 0; }

    // IndestructibleGrantTargetCandidates -- the target set of a "target artifact or creature gains indestructible"
    // spell (CardParams::trick_targets_artifact_or_creature, Loran's Escape) after the engine's identity and
    // no-effect folds: `io` holds battlefield m_numbers and same-plan hand card numbers, `inert_rep` the one
    // no-effect (scry-only) representative the engine kept (0 when none; it is also in `io`). A provider may only
    // RESTRICT it; the engine drops anything added and keeps its own list if the result is empty. Never consulted
    // under human play. DEFAULT: unchanged.
    virtual void IndestructibleGrantTargetCandidates(const GameState& /*s*/, const CardDefinition& /*def*/,
                                                     int /*inert_rep*/, std::vector<int>& /*io*/) const {}

    virtual bool TakeFreeCast(const GameState& /*s*/, int /*controller*/,
                              const CardDefinition& /*found*/) const { return true; }

    // ---- Searched CYCLING (Unpredictable Cyclone phase 3, 2026-10-27) ------------------------------
    // SearchedCycleSources -- WHICH hand cyclers the search may cycle as a plan action (Action::Kind::
    // DigDraw with dig_sacrifice false, a "seed" of the plan's dig chain; see CollectActions). An ORDERED,
    // RESTRICTED list of DISTINCT card names (copies are one option: the apply worlds cycle BY NAME, so
    // which copy is unobservable). A provider may restrict or order the set, never collapse a set it
    // admits to an unbranched pick -- the engine emits one action per name and the search chooses.
    // DEFAULT EMPTY, and since E7 (control decks W1-1, 2026-12-24: hand cycling is searched inside the window for
    // EVERY deck) an empty list no longer means "legacy": the engine then seeds every DISTINCT hand cycler
    // (AutonomousCycleSeedSources == HumanPlayCycleSources), and no in-window plan runs a legacy HAND cycle (the
    // in-window loop keeps only sacrifice-to-draw sources) -- unless DigOfferAt prunes the dig decision to the
    // provider's gate (no no-dig world: TreasureHunt, USER 2026-10-14), where the gate's in-window cycle stays. A provider that returns a non-empty list (with
    // CyclesAreSearched) RESTRICTS / ORDERS the seeded cyclers, and its in-window plans run no legacy dig loop at all.
    // Either way the legacy gate + SelectDigSource remain only the permitted playout policy (the horizon leaf, the
    // d0 runner).
    virtual std::vector<std::string> SearchedCycleSources(const GameState& /*s*/) const { return {}; }
    // The cheap STATE-FREE twin of the above (read per apply): does this provider NAME its searched cyclers?
    // Must be true exactly when SearchedCycleSources can be non-empty. Default false. Since E7 it selects the
    // seed list and the human-menu ORDER rules (saved-reference stability), not whether cycling is searched.
    virtual bool CyclesAreSearched() const { return false; }
    // FreeCastTakeDominated -- is TAKING this free cast (Unpredictable Cyclone's walk hit) provably no worse
    // than declining it (the hit to the bottom)? True folds the decline option away (no decline variant;
    // a decline pin takes). A dominance RESTRICTION owned by the deck. DEFAULT FALSE: nothing is folded,
    // every offer's take / decline is branched -- the sound default.
    virtual bool FreeCastTakeDominated(const GameState& /*s*/, int /*controller*/,
                                       const CardDefinition& /*hit*/) const { return false; }
    // RippleFreeCastAnswer -- a ripple-revealed castable match: 1 = TAKE (honouring a hand-built take cap), 0 =
    // DECLINE, -1 = SEARCHED (a decline bit). Default: take-dominated (FreeCastTakeDominated) -> 1, else -1.
    // Shadowborn INT-9 answers every match (RippleFixed).
    virtual int RippleFreeCastAnswer(const GameState& s, int controller, const CardDefinition& hit) const
    { return FreeCastTakeDominated(s, controller, hit) ? 1 : -1; }
    // AdmitRemandOnFreeCast -- may a Remand (counters_target_spell_to_hand) in hand answer this FREE
    // cast (Unpredictable Cyclone's walk hit, on the stack)? A RESTRICTION hook (default: admit all);
    // the take / decline / take-and-Remand choice itself is searched (the DigDraw seed's free-cast pin).
    virtual bool AdmitRemandOnFreeCast(const GameState& /*s*/, int /*controller*/,
                                       const CardDefinition& /*hit*/) const { return true; }
    // AdmitRemandRider -- may a Remand ride THIS hand cast of `target` (CollectActions' remand post-pass)?
    // A RESTRICTION hook (default: admit all), so a deck can prune self-Remands it does not want offered
    // (CycloneProvider: a mana-value ceiling, MTG_CYCLONE_REMAND_MAX_MV).
    virtual bool AdmitRemandRider(const GameState& /*s*/, int /*controller*/,
                                  const CardDefinition& /*target*/) const { return true; }
    // AdmitRemandOnRemand -- may a second Remand target a first Remand (Action::remand_chain_by: A on any
    // spell X, B on A; X resolves, A back to hand, B draws)? Read wherever a Remand rider is offered (the
    // hand-cast post-pass and the Cyclone free-cast pin). `remand` = the Remand being targeted (A).
    // DEFAULT FALSE: the line is new (2026-10-28) and every other Remand deck (Hinata2, NivMizzetCombo) keeps
    // its measured play until its own A/B; opting one in is a USER decision (Cyclone ledger, Remand ceiling).
    virtual bool AdmitRemandOnRemand(const GameState& /*s*/, int /*controller*/,
                                     const CardDefinition& /*remand*/) const { return false; }
    // AdmitRemandOnlyCast -- may a goldfish_inert card (never cast on its own) be cast ONLY as the target of
    // a Remand rider (it never resolves: Remand returns it to hand, so its effect and any additional cost
    // that scales with an X chosen as 0 are never realised)? DEFAULT FALSE (every inert card stays a dead
    // card); CycloneProvider admits it under its ceiling behind MTG_CYCLONE_REMAND_INERT.
    virtual bool AdmitRemandOnlyCast(const GameState& /*s*/, int /*controller*/,
                                     const CardDefinition& /*inert*/) const { return false; }

    // DemonstrateCopy -- Creative Technique's "you may copy this spell" (CR 702.145). Default
    // TRUE: the copy is a second free payload at zero cost and the opponent's copy is inert
    // here (never dealt a library, never casts). Provider-owned for the same core-invariant
    // reason as TakeFreeCast; the human demonstrate chooser overrides at real resolution.
    virtual bool DemonstrateCopy(const GameState& /*s*/, int /*controller*/,
                                 const CardDefinition& /*def*/) const { return true; }

    // HasExtraLethalModel / ExtraLethalDamage -- deck-specific extra damage toward THIS turn's lethal, BEYOND
    // the generic combat + direct-damage total the engine already sums. This is the Treasure Hunt / Land's
    // Edge model: lands in hand are Land's Edge ammunition, and a clairvoyant Treasure Hunt cast this turn
    // adds the run of lands on top of the library as further ammo. `casting` lists the CardDefinitions this
    // plan casts this turn, so the provider counts a Land's Edge or Treasure Hunt being cast NOW (not only
    // one already on the battlefield). The engine keeps the generic win-check (projected attackers + direct
    // damage + THIS addend >= opp life); only the deck-specific addend is provider-owned.
    // HasExtraLethalModel() is the cheap gate: when false the engine skips building `casting` entirely
    // (byte-identical fast path), so a deck with no such model pays nothing. Generic = false / 0.
    virtual bool HasExtraLethalModel() const = 0;
    virtual int  ExtraLethalDamage(const GameState& s,
                                   const std::vector<const CardDefinition*>& casting) const = 0;

    // ProjectsAlternateWin -- does this board win THIS turn by a loss condition that is NOT damage?
    // Today that means decking the opponent out (CR 104.3c), which no amount of ExtraLethalDamage
    // can express: returning a huge number from a function named "damage" to signal a deck-out
    // would be a lie propagating into every consumer that reads a damage rate.
    //
    // Same contract as ExtraLethalDamage: an input to the win PROJECTION, never a win. Execution
    // stays the arbiter, so an over-claim costs a mis-ranked plan and cannot report a win the game
    // did not produce. Gated behind HasExtraLethalModel() like the addend, so a deck with no such
    // model pays nothing and stays byte-identical. Generic = false.
    virtual bool ProjectsAlternateWin(const GameState& s,
                                      const std::vector<const CardDefinition*>& casting) const
    { (void)s; (void)casting; return false; }

    // ComboOffPossible -- THE DECLARATIVE RULE TABLE behind the viewer's "⚡ Combo Off" button.
    //
    // USER, 2026-09-10: *"we should just come up with some rules that -> combo off is possible"*,
    // and *"it really is something that is possible to determine from a smaller set of
    // information"*. So this is deliberately NOT a search, NOT a score and NOT a threshold: it is a
    // handful of named conjunctions over BOARD INVENTORY, each one readable, each one correctable
    // in isolation. The user wrote two of the rules themselves; the rest are filled in at the same
    // granularity and are expected to be argued with.
    //
    // THE DIVISION OF LABOUR MATTERS. This decides DISPLAY only -- "a combo off is possible from
    // here". It must NOT prove the finish, must not look at the floating pool, and must not care
    // which permanent happens to be untapped at the instant of the click: those are exactly the
    // incidental details that made the old gate miss real combo positions. The EXECUTION guarantee
    // lives on the other side of the click (the trial apply + OpponentHasLost, and a loud failure
    // event if a pressed button does not in fact win), which is what keeps "aggressive" from
    // meaning "dishonest".
    //
    // `rule` (optional) receives the NAME of the rule that fired, for logs and for the fixture
    // harness. Generic = false (no rule table; the button is EDF-only today).
    virtual bool ComboOffPossible(const GameState& s, int controller, std::string* rule) const
    { (void)s; (void)controller; (void)rule; return false; }

    // ComboRouteEnabled -- does this deck get the MECHANICAL COMBO OFF ROUTE as a searched plan
    // action (Action::Kind::ComboRoute; EdfComboRouteTrial / EdfComboRouteApply)? The emission
    // site in CollectActions consults this first, so a deck without it never scans. Generic = false.
    virtual bool ComboRouteEnabled() const { return false; }

    // NestedRoundWinStop -- a SOUND identity fold for the NESTED candidate loops (SolveWithLookahead with enforce_budget
    // off, i.e. inside a rollout): once a candidate of the pass has won THIS ROUND (pass_best_win <= state.turn_number),
    // no later candidate can return an earlier win turn -- no line from a state at round R wins before R -- and a nested
    // solve's only reader is that win turn (the rollout's result), so the rest of the list is neither charged nor
    // applied. The existing tie prune already skips their ROLLOUTS on the same condition, after the unit and the apply;
    // this moves the test before both. Opt-in per provider so every other deck stays byte-identical (Blood Sun perf
    // step: 47% / 78% of the ceiling decisions' candidates were applied after the round was already won). Default false.
    virtual bool NestedRoundWinStop() const { return false; }
    // LazyCastTriggerTargetFan -- hold the SEARCHED CAST-TRIGGER TARGETS axis (Ulamog's "exile two target permanents";
    // Plan::cast_trigger_target_choice) as lazy clone fans (PbLazyLayout kFanCastTrigger) where the host asks for a lazy
    // list, instead of materialising W-1 clones per plan. EXACT: the same list, entry for entry (the lazy layout's
    // identity; MTG_PB_LAZY_CANDS_VERIFY checks it) -- only clones nothing reads are never built. Opt-in per provider so
    // every other deck stays byte-identical by construction (Blood Sun perf part 3). Default false.
    virtual bool LazyCastTriggerTargetFan() const { return false; }
    // PlanListPricePer -- bill the decision budget ONE unit per this many MATERIALISED plans of every m1 enumeration
    // (EnumeratePlansWithLandUncached; unitsite plan_price). A re-pricing only: inert at an unlimited budget
    // (DecisionBudget() is nullptr), so it can make no line unfindable there. 0 = no price (default; every other deck
    // byte-identical by construction).
    virtual int PlanListPricePer() const { return 0; }

    // Extra Turns may try a depth-zero continuation through consecutive own turns.
    // The solver accepts it only after simulation reaches a real same-round win.
    virtual bool ExtraTurnChainWalkEnabled() const { return false; }
    // A deck may order a Myriad activation ahead of other legal plans when
    // committing that land search is its preferred setup line.
    virtual bool ExtraTurnPreferMyriadNow(const GameState&) const { return false; }
    // The depth-zero extra-turn trial asks the deck whether its chosen whole-turn
    // plan respects its finisher timing. A rejected trial falls back to search.
    virtual bool ExtraTurnChainFinisherPlanAllowed(const GameState&, bool, bool, bool) const
    { return true; }
    virtual int WalkBuybackValueBonus(const GameState&, const CardDefinition&) const { return 0; }
    // Orders Extraplanar Lens's optional physical-land imprint variants. Zero
    // leaves the generic legal menu and its historical scores unchanged.
    virtual int LensImprintValueBonus(const GameState&, const Permanent&) const { return 0; }
    // P13: orders the imprint-from-hand variants of a Semblance Anvil / Isochron Scepter cast (`source`) by the
    // hand card they exile (`candidate`). ORDER ONLY -- every legal name and the decline are always emitted. Zero
    // (the default) leaves hand order. A per-deck imprint order (the Isochron draft's goldfish / duel tables) is
    // USER-owned and lands here once ruled.
    virtual int HandImprintValueBonus(const GameState&, const CardDefinition& /*source*/,
                                      const CardDefinition& /*candidate*/) const { return 0; }

    // UntapLoopRouteEnabled -- does this deck get the MECHANICAL UNTAP-LOOP GO-OFF (AccomplishedAlchemist,
    // 2026-10-20; AlchemistComboRouteOffer / AlchemistComboRouteApply in DecisionProviders.cpp) as a
    // searched plan action? The third ComboRoute sibling, same contract: ONE standalone action, emitted in
    // autonomous play only when playing the go-off out on a copy WINS this turn (the USER's three stages:
    // lifegain -> the untap/tap loop on the Alchemist -> Stroke of Genius at the opponent, or Living Wish
    // for Scholar of Athreos and drain). Gated by ComboOffPossible first, so a board the rule table refuses
    // never pays for a trial. Generic = false.
    virtual bool UntapLoopRouteEnabled() const { return false; }

    // ComboOffSearchDefault -- the PROVIDER-LEVEL default of the search's two COMBO OFF queries
    // (MTG_EDF_CO_ROOT / MTG_EDF_CO_LOOK, TurnSolver.cpp `edfco`) when the env leaves them unset. Generic
    // = false (EldraziDisplacerFlicker included: its measured default stays OFF, byte-identical);
    // AccomplishedAlchemist = true (USER 2026-10-20: "We should use the combo off logic for this deck").
    // The env var, and a batch job's heurarm slot, still override it in either direction.
    virtual bool ComboOffSearchDefault() const { return false; }

    // EquipRouteEnabled -- does this deck get the MECHANICAL EQUIP-CHAIN GO-OFF as a searched plan
    // action (EquipRouteTrial / EquipRouteApply)? The sibling of ComboRouteEnabled, same contract
    // and same emission site, for the free-Equipment draw engine instead of the blink loop.
    //
    // WHY A SECOND ROUTE AND NOT A WIDER FIRST ONE. The two share only their discipline (play the
    // turn out on a copy; emit one standalone action iff that copy wins). Their PROCEDURES have
    // nothing in common -- EDF banks mana through ETB untaps to pay a drain finisher, this one
    // spends no mana at all and converts cards into board presence -- and the EDF route's own note
    // is explicit that its stages are the user's procedure for that deck. One function trying to be
    // both would be a dispatch table wearing a loop.
    //
    // WHAT IT IS FOR, measured: on KittyEquipment v2 the search wins a turn LATER than the user's
    // hand-played reference on 3 of 14 games (ref_bench 2026-10-03, s1_gi0 / s2_gi1 / s5_gi4, all
    // T3 -> T4), and the shortfall is INVARIANT across depth 5/6/8, budget 100 -> 20,000 ms (200x),
    // MTG_BP_DEPTH=24 and MTG_BP_MAXBASE=256. Invariance across every width and depth knob is the
    // signature of a line the search cannot reach rather than one it cannot afford: the chain is
    // "cast a {0} Equipment -> Sram draws on the CAST and Puresteel draws on the ETB -> cast what
    // was drawn", about eleven deep, and each link needs the previous link's draws to exist. The
    // odometer enumerates over the hand it HAS, so the eleventh cast is not in any subset it can
    // form. USER 2026-10-03: *"It is a search hole if we don't find this line"*, and on the shape
    // of the fix: *"The idea of the heuristic is to find a win and otherwise it can just not use
    // it. It needs to play it out so that the projection is accurate."*
    //
    // SOUND, NOT A PROJECTION -- which is why it needs no quality A/B, only a cost one. The action
    // is emitted only when the playout on a copy is LETHAL this turn, and winning this turn is
    // maximal under the metric every reader here optimises (turn-to-win), so an emitted action
    // cannot be the wrong choice. The failure mode is confined to cost: a playout that does not win
    // is work thrown away. That puts it on the dominance side of the projection-vs-dominance rule,
    // like MTG_FUNGUS_DEVOUR_LETHAL (a proven kill makes its choice dominant) rather than on the
    // MTG_FUNGUS_DEVOUR_LANDMARKS side. Generic = false.
    virtual bool EquipRouteEnabled() const { return false; }

    // ProvenWinlessThisTurn -- an ADMISSIBLE PRUNING CERTIFICATE, and the only hook on this
    // interface whose contract is a PROOF rather than a judgement.
    //
    // Returns true ONLY when NO legal sequence of plays available to `controller` this turn can
    // win the game from `s` -- no combat total, no activation count, no cast order, no cast/blink
    // /breakpoint interleaving. "Unlikely", "the heuristic would not find it" and "the search
    // never plays that" are all WRONG answers here: the caller deletes the entire subtree, so a
    // false positive silently converts a win into a loss. When in doubt the answer is FALSE.
    //
    // Contrast with ExtraLethalDamage / ProjectsAlternateWin above, which are optimistic
    // PROJECTIONS an execution later arbitrates. This one is never arbitrated, so it points the
    // other way: over-estimate the player's reach everywhere, and decline the moment any route --
    // or any card in a reachable zone -- falls outside what the implementation can bound.
    //
    // Callers must apply it ONLY where the search is UNBOUNDED (the offline label ladder, the
    // unbounded depth-matrix cells). Pruning consumes no work units, so under a real budget it
    // would change what fits in that budget and therefore change play; see TurnSolver's
    // WinlessCertificateActive. ONE consumer applies it at every budget: the LAST-PLY NO-WIN FOLD (TurnSolver.cpp
    // lastply, Maze's End P7d), at a node whose next turn is a CONSTANT leaf -- there the node's answer is exactly
    // "a this-turn win or nothing", so the certificate returns the answer the search would, and under a budget it
    // only re-prices work (the USER's 2026-10-14 rule: no unbudgeted-only changes; nothing becomes unfindable).
    //
    // Deliberately NOT implemented generically: a sound generic bound has to prove "nothing else
    // in this deck can move the opponent's life total or library", and CardParams carries 419
    // fields, ~90 of them damage/life/mill/pump-shaped -- so the claim is only auditable per
    // archetype, against a known card pool. Generic = false (no certificate, today's behaviour).
    virtual bool ProvenWinlessThisTurn(const GameState& s, int controller) const
    { (void)s; (void)controller; return false; }

    // ArchetypeCardValue -- archetype-specific per-card VALUE for the candidate-ordering heuristic
    // (TurnSolver's EvalCard), for cards whose worth is a combo / clairvoyant assumption rather
    // than a generic single-card estimate. The Treasure Hunt provider values a Treasure Hunt
    // (clairvoyant count of lands on top of the library x Land's Edge rate) and a Land's Edge
    // (lands-in-hand x rate). `dmg_unit` is EvalCard's damage-equivalent unit. Returns true and
    // sets `out` when the provider owns this card's value; false -> EvalCard uses its generic
    // estimate (so the engine keeps every generic card type). Generic = false.
    virtual bool ArchetypeCardValue(const GameState& s, const CardDefinition& def,
                                    int dmg_unit, int& out) const = 0;

    // ComboCardValue -- the SAME per-card value question as ArchetypeCardValue, asked one step
    // EARLIER: EvalCard consults this BEFORE its per-template branches, where ArchetypeCardValue is
    // consulted after them. The distinction exists because the template branches RETURN, so a
    // provider cannot own the value of a creature, a burn spell or a draw spell through
    // ArchetypeCardValue at all -- it is only ever reached for cards that fell through to the
    // generic tail.
    //
    // WHY THAT MATTERS (docs/design/edf-shortfall-classification.md, s10-T2 and s11-T3). EvalCard
    // prices a creature as `power x expected-attacks x DMG` -- a COMBAT CLOCK. On a combo deck
    // whose creatures are an engine and never attack, that estimate is not merely imprecise, it is
    // measuring a plan the deck does not have: an Eldrazi Displacer scores 1200 on turn 2 while the
    // land Aura that actually advances the kill scores the generic 100 floor. Both plans reach the
    // same searched tail, so `plan.value` alone decides, and it decides on the clock.
    //
    // Generic = false -> EvalCard is byte-identical for every provider that does not override this,
    // and the call is one virtual dispatch on a path that already makes several.
    virtual bool ComboCardValue(const GameState& s, const CardDefinition& def,
                                int dmg_unit, int& out) const
    { (void)s; (void)def; (void)dmg_unit; (void)out; return false; }

    // CastOrderRank -- cast-order rank for a non-sacrifice hand cast (LOWER = cast earlier). The
    // engine stable-sorts the turn's hand casts by this rank, so the RELIABLE ordering rules
    // live here as a heuristic instead of in an expensive (and budget-diluting) permutation
    // search. The point is to make the canonical line REALISE what EnumeratePlans already
    // projects -- e.g. prowess. Generic ranks (all provably non-negative in a goldfish):
    //   * creatures (10) before noncreature spells (20): a haste prowess creature cast BEFORE
    //     a noncreature spell catches that spell's prowess trigger and attacks bigger; casting
    //     it after wastes the pump (the executed order, not the SET, decides this).
    //   * on-cast SELF-damage sources (30, LAST): an Eidolon of the Great Revel cast after this
    //     turn's other MV<=3 spells avoids them triggering its self-ping (the spells already
    //     resolved before it entered). Same casts either way, so only the ORDER changes life.
    // Archetypes override (antilife: enablers rank 0 so a same-turn payload sees the flip).
    virtual int CastOrderRank(const GameState& s, const CardDefinition& def) const = 0;

    // CastOrderRankLatest -- the LATE end of a card's position RANGE (USER 2026-08-30: "you would
    // have a potential range of positions for a few specific spells, but most would have one spot
    // in the order"). CastOrderRank stays the NOMINAL spot -- it alone drives execution sequencing,
    // the canonical continuation, and every existing consumer. This bound is consumed ONLY by
    // breakpoint condemnation (BpSlotIsAfterSite): a card is condemned at a site solely when even
    // its LATEST legitimate position precedes the site, i.e. when its whole range has passed. The
    // default (latest == nominal) is exactly the pre-range semantics, so a deck that declares no
    // ranges is byte-identical. A range REPLACES a soundness exemption, never adds one: it widens
    // re-admission only for the declared cards, and it is part of the deck's reviewable order.
    virtual int CastOrderRankLatest(const GameState& s, const CardDefinition& def) const
    { return CastOrderRank(s, def); }

    // PromoteCantripsInCastOrder -- does this deck want its cheap cantrips promoted to the
    // information tier (rank 2, "draw first")? This is a PER-DECK question and the measurement says
    // so plainly: the same promotion, on both seed sets, is a consistent WIN on Mirrorwing (-20.0
    // game-turns on regression, -16.0 on smoke) and a consistent LOSS on Hinata (+15.0 / +13.0).
    // At the root they cancel -- the global arm's margin over ordering-alone flipped sign between
    // seed sets (-0.00019 smoke, +0.00004 regression), i.e. it is not there. So the promotion
    // belongs where the decks disagree: the archetype provider, never the root.
    // Default false. See docs/design/cast-order-ideal-with-ranges.md.
    virtual bool PromoteCantripsInCastOrder() const { return false; }

    // OrderOpaqueCastsByRank -- per-deck opt-in to the MTG_ORDER_OPAQUE behaviour: rank-sort the
    // casts of an ORDER-OPAQUE set (draw / staging / solo-target trick) instead of leaving the
    // order to the search. USER doctrine (Mirrorwing review, 2026-08-18): "We need to order
    // everything, not have search own the order in order to avoid high expenses. Most spells
    // don't care about the order, so this becomes relatively easy." The adoption route for the
    // arc's opaque lever: the global env flag measures, this hook is where a reviewed deck
    // adopts. Default false -> byte-identical.
    virtual bool OrderOpaqueCastsByRank() const { return false; }

    // SacLandCastsInOrder -- per-deck opt-in: a SACRIFICE-A-LAND cast (Shard Volley) joins the ordered
    // cast sequence at its own CastOrderRank instead of running in the trailing pass after every other
    // cast (and, with it, the Spectacle hoist that cast such a burn spell ahead of EVERYTHING when a
    // spectacle spell was pending -- the rank already puts it before the spectacle spell). Read at every
    // site that sequences a plan's casts, in both apply worlds (ApplyPlanDirect's apply_plan_actions,
    // AIEngine::TakeTurn's main and continuation loops, and PlanCastOrder's projection) -- lockstep.
    // The additional cost is paid from a tapped land first (PerformSacrificeLandCost), so the position
    // costs no mana. The explicit (searched / human-queued) order is untouched. Default false ->
    // byte-identical. BurnProvider opts in under MTG_BURN_ORDER (USER 2026-10-14: "Shard Volley JOINS
    // the burn").
    virtual bool SacLandCastsInOrder() const { return false; }

    // ---- The deck's FULL cast order beyond a scalar rank (docs/design/dragonstorm-user-cast-order.md)
    // A per-card CastOrderRank cannot say everything a USER-specified order says. Three hooks carry
    // the rest; all three default to "nothing", so a deck that overrides none is byte-identical.
    //
    // CastOrderActionRank -- the rank of a concrete CAST, given its card's CastOrderRank. The shared
    // comparator (CastOrderLess) reads this, so a cast's own parameters can move it: Dragonstorm's
    // spliced Desperate Ritual goes after Seething Song while a plain one goes before it (USER order
    // items 4-6), which the card definition alone cannot express.
    virtual int CastOrderActionRank(const GameState& s, const Action& a, int rank) const
    { (void)s; (void)a; return rank; }

    // CastOrderTotalByName -- the deck's cast order is TOTAL: two casts of DIFFERENT cards whose sort
    // keys tie are ordered by card NAME, never left to plan (= hand) order, which nothing searches.
    // USER cross-deck ruling 2026-10-14: "Let's fully order the cards in each list inasmuch as
    // possible. I don't like the randomness of choosing the order." The deck's rank should already
    // separate every card it knows (by params); the name is only the final deterministic tie-break, so
    // a card the rank does not recognise still lands in one place whatever the hand order. Copies of
    // ONE card still keep plan order between them. Read by the shared comparator (CastOrderLessRanked,
    // ManaPayment.cpp) and by the enumeration's sequential walk, which sorts on the bare rank -- so both
    // apply worlds and the walk agree. Default false -> byte-identical for every other deck.
    virtual bool CastOrderTotalByName() const { return false; }

    // SacTutorTopLeadInCastOrder -- Sterling Grove's LEAD activation (TurnSolver::IsSacTutorTopLead: "{1}, sacrifice:
    // tutor an enchantment to the top" before the casts that draw it) rides the rank-sorted cast sequence instead of
    // the pre-cast pass ahead of every cast: TurnSolver::PlaceSacTutorTopLeads inserts it immediately before the line's
    // first enchantment cast that draws (else at its CastOrderActionRank). Read through TurnSolver::
    // SacTutorTopLeadInSequence by both worlds' main-plan apply (ApplyPlanDirect / AIEngine::TakeTurn, lockstep): the
    // pre-pass skips it and the canonical cast loops dispatch it there. A searched (explicit) order and every breakpoint
    // continuation are untouched. Default false -> byte-identical.
    virtual bool SacTutorTopLeadInCastOrder() const { return false; }

    // ArrangeCastOrder -- the SET-level half: `order` (indices into `actions`) arrives sorted by the
    // comparator and may be rearranged where the right position depends on the other casts or on
    // what the line can pay (Dragonstorm: the earliest payable Ruby Medallion slot, Irencrag
    // second-to-last before its closer, splice legality). Called at every site that sorts a cast
    // order -- both apply worlds (executor TakeTurn / rollout ApplyPlanDirect, main plan and
    // breakpoint continuation) through the one shared ApplyDeckCastArrangement, so they agree.
    virtual void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                                  std::vector<int>& order) const
    { (void)s; (void)actions; (void)order; }

    // ExactOrderWalk -- judge an order's payability with ExactOrderFirstUnpayable (same-turn reducer
    // discounts, graveyard ritual escalation, impulse float, the cast cap) inside the payable-order
    // fallback (MTG_PAYABLE_ORDER), so the fallback and ArrangeCastOrder read one projection and the
    // fallback does not undo an arranged order its own cruder walk misjudges. Default false.
    virtual bool ExactOrderWalk() const { return false; }

    // LifeScaledManaInOrderWalk -- the exact order walk (ExactOrderFirstUnpayable / ExactOrderPaidMask /
    // LifeScaledOrderWalk, ManaPayment.h) credits a mana_per_life_gained source (Accomplished Alchemist:
    // "{T}: Add X mana of any one color, where X is the amount of life you gained this turn") EXACTLY:
    // each untapped, able-to-tap such source is taken out of the aggregate pool (AvailableManaPool books it
    // at max(1, life gained so far) wild) and tapped LATE -- only when a cast cannot otherwise be paid --
    // for max(1, life gained by then) of one colour, where the walk adds every earlier cast's lifegain
    // (cast_lifegain with its ferocious rider, Weather the Storm's storm copies, Trufflesnout's life mode).
    // Without it the walk cannot tell "the untapper is paid off the Alchemist's 6 after Weather" from "the
    // untapper burns the Alchemist for 1 before Weather". Default false -> every walk byte-identical.
    virtual bool LifeScaledManaInOrderWalk() const { return false; }

    // CastOrderingCandidates -- the deck's OWN candidate orderings for the cast-ordering search
    // (WantsCastOrderingSearch). `reorder` is the plan's non-sacrifice hand casts (`plan_actions` the
    // whole plan, for its pre-cast sacrifices); fill `out` with index orderings over `reorder` and
    // return true, or return false to keep the engine's generator. Default false.
    // MergesBreakpointLeftovers -- when a breakpoint fired by casting `site` interrupts a cast list (the
    // main plan or a continuation), order the list's REMAINING casts together with the continuation by
    // the deck's order (MergeBreakpointLeftovers, ManaPayment.h) instead of casting them after it.
    // Both apply worlds ask it at the same point (executor resolve_draw_breakpoint / ApplyPlanDirect's
    // impulse-exile branch). Default false -> the remainder is cast after the continuation, as before.
    virtual bool MergesBreakpointLeftovers(const CardDefinition& site) const { (void)site; return false; }

    virtual bool CastOrderingCandidates(const GameState& s, const std::vector<Action>& plan_actions,
                                        const std::vector<Action>& reorder,
                                        std::vector<std::vector<int>>& out) const
    { (void)s; (void)plan_actions; (void)reorder; (void)out; return false; }

    // The BRANCH-site interior second main (SolveWithLookahead's candidate loop pricing "what does
    // passing buy me") is SEARCHED, unconditionally, for every deck -- there is no hook, no lever,
    // and no greedy fallback. The per-deck opt-in that used to live here
    // (SearchedSecondMainInSearch) was DELETED 2026-09-05 on the USER's directive ("Can we delete
    // that greedy interior? I don't want it to exist for any future decks") after every converted
    // deck measured the searched branch site byte-identical-or-free (AL over 26,000 games, Kitty's
    // four identical arms, 5C digest-only at identical averages). Budget problems in this area get
    // budget HEURISTICS (the solve memo, MTG_M2_SEARCH_DEPTH / M2_CAP1), never a greedy revert and
    // never a line-deleting gate. See docs/design/searched-second-main-unconditional.md.

    // SearchesRolloutSecondMain -- DELETED 2026-10-01. The ROLLOUT site of the interior second main
    // is now SEARCHED for every deck at every depth > 0, with no hook and no lever, and
    // greedywindow::Require (TurnSolver.cpp) makes a re-introduction a hard abort.
    //
    // USER: "There should be no greedy in the search window! Full stop!" / "I want to end this with
    // code deletion. I don't want it coming on again." The hook existed because the identical ruling
    // (USER 2026-08-23) had been parked behind a default-OFF lever when searching measured worse on
    // ONE deck -- see the gate in TurnSolver::SolveSecondMainInSearch for the ruling, the adoption
    // measurement and why the depth<=0 playout is not an exception. The AL measurement that justified
    // the opt-out is preserved in docs/design/antilife-main-phase-split.md; it did not reproduce at
    // the deck's shipped cell.

    // M2FixpointOptIn -- the per-deck ADOPTION hook for the second-main fixpoint
    // (MTG_M2_FIXPOINT; EngineFlags.h M2FixpointMode and the M2FixModeFor resolver in
    // DecisionProviders.h). 0 = no opt-in (the default; the env/heurarm lever alone decides).
    // 1 = kill-scan only, 2 = kill-scan + the gated full re-solve. Adopted per deck through
    // the standard loop; the 2026-09-06 18-deck sweep found exactly ONE deck whose second
    // mains draw AND convert rescues (hinata; burn and kitty fire the class thousands of
    // times and convert nothing -- they are the priciest places to leave it off). The env
    // lever stays the experiment control: MTG_M2_FIXPOINT set nonzero overrides the hook up,
    // MTG_M2_FIXPOINT=0 (explicitly set) hard-disables an opt-in for A/B.
    virtual int M2FixpointOptIn() const { return 0; }

    // SolveChargeWeightOptIn -- the per-deck ADOPTION hook for charging the GREEDY SUBSET WALK
    // against the search budget (MTG_SOLVE_CHARGE / MTG_SOLVE_CHARGE_W; GreedyChargeGuard in
    // TurnSolver.cpp, resolver SolveChargeWeightFor in DecisionProviders.h). 0 = no opt-in, the
    // default, byte-identical to the lever not existing. N > 0 = charge one budget unit per N
    // subset visits on this deck.
    //
    // WHY THIS IS PER DECK and not a fleet-wide default. The budget counts one unit per simulated
    // turn-step and the walk inside SolveUncached charged nothing, so a decision's real spend is
    // `nodes + visits/N` against an allowance calibrated on nodes alone. How much that matters is a
    // property of the DECK's cost shape, and the 48,384-game sweep of 2026-10-01
    // (docs/design/snow-cost-2026-10-01.md §8.4) measured the two ends of it:
    //   * Snow is WALK-dominated -- one of its decisions builds 20 M subsets against a 9,000-unit
    //     budget -- so a weight prices the thing that actually costs: 0.74x core-ms at N=16 with the
    //     quality column a null at the metric's quantum on two of its three cells.
    //   * the combo searches (hinata, melira, minotaur) are NODE-dominated: a tight weight takes
    //     their budget away from the nodes that find the kill and gives back almost no CPU --
    //     hinata lost 11 games per 128 at N=1 for 0.995x, i.e. pure loss.
    // A single fleet-wide N therefore buys one deck's speed with another's play, which is why this
    // is an opt-in hook rather than a `SearchBudget` constant. Raising the BUDGET instead does not
    // substitute: it relaxes the node term too, so it buys node-dominated decks more search (a
    // uniform 4x measured 1.21-1.55x DEARER on every deck but Snow).
    //
    // The env lever stays the experiment control, same convention as M2FixpointOptIn above:
    // MTG_SOLVE_CHARGE_W set nonzero overrides the hook, and a per-job `"flags":
    // {"MTG_SOLVE_CHARGE": false}` hard-disables an opt-in so both arms of an A/B share one pool.
    virtual int SolveChargeWeightOptIn() const { return 0; }

    // FoldSearchOdometerOptIn -- the per-deck ADOPTION hook for applying the CANONICAL-PREFIX FOLD
    // to the SEARCH's own subset walk (MTG_FOLD_SEARCH_ODO; FoldSearchOdometerOn in TurnSolver.cpp,
    // resolver FoldSearchOdometerFor below). false = no opt-in, the default, byte-identical.
    //
    // THE DEFECT IT CLOSES. `EnumeratePlans` and `SolveUncached` each keep a private copy of the
    // subset walk. The greedy copy declares its selections "came off an odometer", so the fold --
    // the largest single filter in the walk -- applies there. The search copy never set the flag,
    // so the deduplication everyone assumes is collapsing Snow's four interchangeable Scrying
    // Sheets has never once been applied where the width is actually counted. Measured on HEAD,
    // snow seed 910045 d3/b10:
    //     bf_foldsite greedy calls=994,616 from_odometer=994,616 (100.0%)
    //     bf_foldsite search calls=710,080 from_odometer=144,040 ( 20.3%)
    //     bf_width NON-BP raw=152,424 distinct_srcblind=98,834  copyaxis_share=0.352
    // i.e. 35.2% of base plans differ from another base plan ONLY in which interchangeable
    // permanent they touch. Armed: search from_odometer 86.3%, base plans 152,424 -> 64,364,
    // copyaxis_share -> EXACTLY 0. At the heaviest turn's root the base-plan list goes 172 scanned
    // / 136 distinct (1.26x) -> 111 / 111 (1.00x) and tails run 111 -> 73.
    //
    // WHY IT IS PER DECK. The fold needs same-named interchangeable permanents on the board for
    // the search to be enumerating redundantly, which is a property of the DECK. The 36,000-game
    // fleet screen of 2026-10-01 (26 decks, d3/b10, 400 games/arm/cell) found it INERT on every
    // deck but Snow -- `units` EXACTLY 1.000 and every digest unmoved -- bar kitty (0.997) and
    // selesnya (0.988), both untaken. So a fleet-wide default would move GT on three decks to buy
    // the saving on one.
    //
    // WHY IT PAYS ONLY NOW, when snow-intractable-games.md priced it at 1.018x SLOWER: the greedy
    // walk used to be UNCHARGED, so removing visits lowered wall per unit but freed no budget and
    // the cell spent its ceiling regardless. With MTG_SOLVE_CHARGE adopted (SolveChargeWeightOptIn
    // above) a removed visit is a unit never spent. The 2x2 that proves it is the mechanism rather
    // than drift, 8,000 games: fold core-ms 0.923 charged vs 0.977 uncharged.
    //
    // SOUNDNESS IS VERIFIED, NOT ARGUED. The fold deletes a line outright when its canonical twin
    // is not enumerable (knights gi497 lost a turn-4 kill that way), so adoption is gated on
    // MTG_FOLD_VERIFY, which builds the twin of every rejection and counts the unrecoverable ones:
    // recoverable=210,097 UNRECOVERABLE=0 on this engine.
    virtual bool FoldSearchOdometerOptIn() const { return false; }

    // BpChainSlotOptIn -- the per-deck count of RESERVED CHAIN-CONTINUATION breakpoint slots
    // (MTG_BP_CHAIN_SLOT). -1 = no opinion = the shipped default of 1. Return 0 to stop emitting the
    // arm on this deck.
    //
    // WHY THIS IS A PER-DECK HOOK AND NOT A CONSTANT. The chain slot exists for a chainable
    // continuation ranked PAST the wave width -- Dragonstorm's rank 32 of 47, where it is
    // load-bearing: without it claude_s1_gi0 and claude_s26_gi25 both regress T4 -> T5, bisected to
    // that continuation. So it can never come off globally. But `past_w` -- the fraction of chain
    // applies that are actually the case the arm was built for -- is a property of the DECK's
    // continuation lists, and on snow it is 0.20%. There, 99.8% of the arm's applies land inside
    // wave 0's own window and reach a state a sibling already scored.
    //
    // AND THE DUPLICATE RATE IS NOT THE LEVER, which is the lesson this hook carries. Collapsing the
    // duplicates (MTG_BP_W0_CHAIN_COLLAPSE, which is sound and verified) is worth -0.03% units on
    // snow; declining to EMIT the arm is worth -1.88% units and -10.72% `cand_scored` over 150
    // games with win turns identical chunk by chunk. A duplicate STATE is not a removable CANDIDATE
    // -- the candidate still costs an apply to discover it is a duplicate, so the saving is in never
    // generating it. See docs/design/per-decision-work-census.md for both tables.
    //
    // The reader (BpChainSlotFor) resolves per-job arm -> explicitly-set env -> this hook -> 1, the
    // same precedence as SolveChargeWeightOptIn, so `MTG_BP_CHAIN_SLOT=1` restores the fleet default
    // on an opted-out deck and keeps the A/B control available after adoption.
    virtual int BpChainSlotOptIn() const { return -1; }

    // GradesNoWinLeaf -- DEFAULT ON. When the rollout reaches the horizon with no win, publish the
    // resulting position's OPPONENT LIFE as the tie-break instead of letting every hopeless line
    // score the identical `max_turns + 1` and fall through to `plan.value`. See
    // docs/design/horizon-honest-leaf.md for the measurement (48,300 paired games across all 14
    // suite decks: -58 turns global, 50 worse : 91 better; hinata -45, treasure_hunt -13,
    // fivecolour -4, mirrorwing -3).
    //
    // ON BY DEFAULT, and deliberately so (USER 2026-08-23: "we should have a sensible default...
    // per-deck logic requires per-deck work"). A new deck inherits the fix instead of needing
    // someone to notice and opt in. **NO DECK OPTS OUT TODAY** -- dragonstorm did until 2026-08-23,
    // when re-testing showed its one piece of evidence supported neither gate (see below).
    //
    // WHEN TO OVERRIDE THIS TO FALSE. The predicted failure mode is that opponent life at the
    // horizon is a DAMAGE-RACE proxy, so it undervalues a deck whose value is STORED rather than
    // expressed as damage by the horizon -- combo/storm/ramp banking resources for a discontinuous
    // payoff a shallow rollout cannot see land. That remains the shape to look for, but note that
    // the ONE deck we believed exhibited it did not, so do not assume an archetype qualifies:
    // measure it. Run `scripts/leaf_tiebreak_check.py <deck>` and clear BOTH of the USER's adoption
    // gates (2026-08-23), which are separate and both blocking:
    //   1. "are we improving the play generally" -- aggregate average AT PLAY SETTINGS (the deck's
    //      resolved value_play depth/budget, NOT the suite's d3/d5 gate cells) on a large sample.
    //      Escalating depth/budget proves nothing here: this tie-break fires only when a rollout
    //      reaches the horizon WITHOUT a win, so more budget just stops it firing.
    //   2. "are we preventing search from finding a win" -- game by game, at UNLIMITED budget and
    //      the depth the game won at BEFORE the change. Escalate to CONVERGENCE, not to a round
    //      number: dragonstorm's case was filed as "survives 20x" when it recovers at 100x.
    virtual bool GradesNoWinLeaf() const { return true; }

    // NoWinLeafPricesOwnLife -- DEFAULT OFF (every deck byte-identical). When the graded no-win leaf
    // above is live, also rank equal-opponent-life positions by OUR life, strictly UNDER the
    // opponent-life term (never outranks one point of it). For a deck whose own life is a
    // spendable RESOURCE -- pain lands, Spellshock and Manabarbs spend it, and at 1-2 life every
    // further cast is barred by the own-death guards -- the damage-race proxy alone cannot tell a
    // hopeless line that burned 7 life for nothing from one that kept it (Prevent Damage Stage 5b,
    // s14001 gi196: a second Vito into the legend rule, 8 -> 1 life, then locked out for 3 turns;
    // the two lines tied on opponent life and `plan.value` preferred the cast).
    virtual bool NoWinLeafPricesOwnLife() const { return false; }

    // OwnLifeTieBreak -- DEFAULT false (every goldfish deck byte-identical). WP-L item 3 (2026-12-21): the search's
    // root ranking (SolveWithLookahead's candidate loop) breaks a tie on win turn and on the graded no-win leaf by OUR
    // LIFE after the candidate's own turn (more kept ranks first), ahead of plan.value. An ORDER among ties, never a
    // removal. DuelBase answers it: a duel side facing a life-pressure opponent (OpponentProfile::pressures_life) with
    // MTG_DUEL_LIFE_TIE on (DEFAULT ON since 2026-12-31, USER-ruled; =0 -> off).
    virtual bool OwnLifeTieBreak(const GameState&) const { return false; }
    // OwnLifeDangerLeaf / OwnLifeDangerCost -- DEFAULT false / 0 (byte-identical). The Q3 own-life term
    // (docs/design/duel-colour-need-life-danger.md section 4): on an equal win turn, the root ranking prefers the line
    // whose life spent this turn (life at the node -> life after the candidate's own turn) costs less win probability
    // against this opponent, when the two costs differ by more than `*threshold`; above the graded leaf. DuelBase
    // answers it behind MTG_DUEL_LIFE_LEAF (DEFAULT OFF -- an evaluation weight, the USER's call).
    virtual bool OwnLifeDangerLeaf(const GameState&, double* threshold) const { (void)threshold; return false; }
    virtual double OwnLifeDangerCost(const GameState&, int life_before, int life_after) const
    { (void)life_before; (void)life_after; return 0.0; }

    // GuardsSelfLethalPayment -- DEFAULT OFF (byte-identical). On an armed damage-event board, drop a
    // cast plan whose FIRST land tap certainly kills us (dmgev::FirstLandTapKills: Manabarbs at low
    // life). Such a plan cannot win -- we lose at the first tap, before any drain can land -- so it
    // is dominated by passing. Measured need (Prevent Damage Stage 5, s20001 gi72): at 1 life under
    // Manabarbs EVERY cast is a suicide, the greedy rollout took one each turn, so every leaf read
    // kOwnDeath, the tie-break went blind and plan.value committed a real suicide Earthquake.
    virtual bool GuardsSelfLethalPayment() const { return false; }

    // PhaseFilterRootTurnOnly -- per-deck ROOT-TURN AUTHORITY for the pre-combat Main2 filter
    // (the condemnation arc's lesson applied to the phase split, 2026-08-21): the filter fires
    // at REAL decision turns (executor play + the search's root turn, incl. its interior m2 and
    // breakpoint re-solves) but NOT at projected future turns inside rollouts. Rationale: a
    // rollout's future turns are played by the GREEDY tail, and a filtered greedy future plays
    // the deferred casts badly -- deflating hold-lines in projection (measured on Anti-Lifegain:
    // 38 budget/depth/SSM-immune +1-turn held-out games, all early-dump-over-hold flips, zero
    // nonconvergence). An UNfiltered greedy future is the closer approximation of the filtered
    // SEARCHED decisions those turns get in real play. Default false -> filter-everywhere (the
    // FiveColour-adopted behaviour, byte-identical).
    virtual bool PhaseFilterRootTurnOnly() const { return false; }

    // CondemnsPassedMainPhase -- per-deck opt-in to the ORDER-CONDEMNATION post-combat filter
    // (USER model, 2026-08-19): a Main1-classified card the pre-combat decision passed on is
    // condemned for the rest of the turn -- no post-combat harvest (real m2, interior
    // projections, continuations) re-offers it; newly drawn/acquired cards are exempt via the
    // GameState::m1_hand snapshot. The complement of ClassifiesMainPhases: that filter stops
    // main 1 from considering main-2 cards, this one stops main 2 from re-litigating main-1
    // cards. Default false -> byte-identical.
    virtual bool CondemnsPassedMainPhase() const { return false; }

    // CondemnsConsideredAtBreakpoint -- the BREAKPOINT twin of the hook above, and per-deck for
    // exactly the same reason. A card the section already considered and passed on is not re-offered
    // in the continuation the section's own draw produced; the DRAWN card is exempt (it is a
    // duplicate of nothing) via the pre-draw hand snapshot, and a card the plan CASTS is exempt via
    // BpPlanCasts. That is USER's "we should only be considering spells that have not been
    // considered already at every point, making the breakpoints fully distinct from each other".
    //
    // WHY IT IS NOT A GLOBAL FLAG. MTG_BP_CLASSIFY is the same filter as a process-wide lever, and
    // turning it on generically is MEASURED HARMFUL: smoke 27/36, 30 searched games slower, 120
    // play-changed, Dragonstorm gi11/gi146 6 -> loss. Where a deck's breakpoints are cantrip/staging
    // chains, a card the plan declined really is worth reconsidering after a dig, so the filter is a
    // genuine quality prune there. It is safe only on a deck whose breakpoints do not have that
    // property -- KittyEquipment has exactly one breakpoint class (the Puresteel equipment-ETB draw)
    // and had ZERO before it existed, so nothing else can be filtered. Default false ->
    // byte-identical. See docs/design/equipment-etb-draw-breakpoint.md.
    virtual bool CondemnsConsideredAtBreakpoint() const { return false; }
    // (The new-only breakpoint continuation rule -- MTG_BP_NEW_ONLY -- was a per-deck hook here
    // while Snow measured it; it is global and default ON since 2026-09-22, see TurnSolver's
    // BpNewOnlyEnabled.)

    // ActivationOrderRank -- relative order of this card's BOARD ACTIVATION within the trailing
    // activation pass (LOWER = activated earlier). 0 = no opinion.
    //
    // Board activations have never had an order: they run in whatever sequence the enumerator
    // emitted them, which is battlefield-INDEX order -- the order those permanents happened to
    // enter play, which is a fact about the past and not about this turn (AIEngine.cpp's note says
    // so outright). That is harmless where activations commute and wrong where they do not: two
    // tap-DRAWS do not commute, because whichever resolves first changes what the second sees on
    // top of the library.
    //
    // Consumed by TurnSolver::OrderTrailingActivations, which is called from BOTH trailing passes
    // (the search's ApplyPlanDirect and AIEngine's executor twin) so the played line matches the
    // scored one. Default 0 everywhere means the stable sort is skipped entirely -> byte-identical
    // for every deck that does not override this.
    virtual int ActivationOrderRank(const GameState&, const CardDefinition&) const { return 0; }
    // ...the same, told WHICH KIND of ability this activation is (TurnSolver::ActivationClass:
    // 0 other, 1 equip / attach, 2 a counter-spending mode like Umezawa's Jitte's), because one card
    // can carry several (Jitte: equip AND its modes). Every trailing-pass consumer calls this one;
    // the default defers to the per-card rank, so a deck that overrides neither is byte-identical.
    virtual int ActivationOrderRankFor(const GameState& s, const CardDefinition& d, int /*act_class*/) const
    { return ActivationOrderRank(s, d); }
    // ...the same, told the whole ACTION, for a deck whose one card carries several abilities of ONE class
    // (Staff of Domination: gain 1 life, untap target creature, draw -- every one an act_class 0) or whose
    // position depends on the activation's target (Seedcradle Witch: untapping the Accomplished Alchemist
    // is the loop, pumping an attacker is a combat finish). EVERY trailing-order consumer calls this one
    // (OrderTrailingActivations / TrailingRunsBefore / TrailingRunsFirst and both passes' no-opinion
    // early-outs, executor and rollout alike); the default defers to the class rank, so a deck that
    // overrides none of the three is byte-identical.
    virtual int ActivationOrderRankForAction(const GameState& s, const CardDefinition& d, const Action& a) const;

    // CastOrderFallbackRanks -- the FUNDING ladder for a cast whose ideal position is LATE but
    // whose output (Treasures, ritual float) may be needed earlier to pay for the line. Returns
    // the ranks to try in preference order (first = preferred); the range ladder walks down the
    // list only while FirstUnpayablePos says the line cannot be paid. Distinct from the
    // ideal->cost-efficient range, which walks a card LATER when its early position starves the
    // line -- this walks a producer EARLIER when the line starves without it (USER, Mirrorwing
    // review 2026-08-18: Gold Rush "should go after the Magnets at the earliest, but preferably
    // you would be able to wait until after Twinflame or after draw"). Empty = no ladder.
    virtual std::vector<int> CastOrderFallbackRanks(const GameState& s,
                                                    const CardDefinition& def) const
    { (void)s; (void)def; return {}; }

    // LandDropCastOrderRank -- WHERE THE LAND DROP SITS IN THE CAST ORDER, or -1 for "no declared
    // slot" (every deck by default -> byte-identical). The drop has always been a play the order had
    // no opinion about; giving it a rank makes it condemnable like any other, which is the whole of
    // the USER's 2026-08-27 specification:
    //
    //   "we condemn if we can play a card in the order and choose not to do so" ... "no land drop is
    //   a true play the game can make" ... "and this play condemns all lands in hand".
    //
    // Declining the drop at its slot is therefore a real decline, and a land that was in hand when
    // the breakpoint's spell was cast may not be played in the continuation. A land the breakpoint
    // DRAWS is a new card and stays enumerable under the existing drawn-card exemption -- which is
    // what makes the rule simple enough to be safe: "there is an advantage to deferring in the case
    // we draw a better land, but that case is not condemned".
    //
    // WHY A RANK RATHER THAN A BOOL. It is condemnable only where the SITE is later in the order, so
    // this composes with BpSlotIsAfterSite instead of duplicating it: rank 0 (Mirrorwing, "land drop
    // can go first in this deck") is before every site; a deck that wants the drop after its
    // accelerants would say so with a number and the same test still holds.
    //
    // TWO CONDITIONS A DECK MUST MEET BEFORE IT MAY PIN THE DROP.
    //
    //  1. HOLDING THE DROP CAN NEVER PAY -- a land drawn later is still playable later at no loss
    //     ("we can always play a drawn land later; there is no cost to this"). Deferring is
    //     otherwise an INFORMATION play, and this search is clairvoyant, so it has nothing left to
    //     buy. MECHANICAL reasons to defer (a Karoo that must bounce an already-tapped land,
    //     storage/Land's-Edge timing, landfall) are NOT covered by that argument -- they are handled
    //     by karoo_deferred / HoldDeferredDropForLethal, which this rule does not touch.
    //
    //  2. NOTHING IN THE DECK CAN *FORCE* THE DEFER BRANCH, because a forced defer is not a
    //     decline and condemning off the back of one would delete lines the search never chose to
    //     skip. Treasure Hunt is the live counter-example and the reason this is written down: the
    //     strict flood gate (ShouldCastDrawEngine / MTG_TH_STRICT_FLOOD) suppresses every
    //     "play land THEN cast the draw engine" plan, so the defer plan is the ONLY route to casting
    //     it -- see the note at add_for_land("", "") in EnumeratePlansWithLandUncached. A deck with a
    //     flood engine, or any other gate that removes the land-first plans, must leave this at -1.
    virtual int LandDropCastOrderRank() const { return -1; }

    // CastOrderTierName -- the --cast-order-report's label for a rank TIER this provider defines.
    // nullptr = use the generic tier table (main.cpp). Display only; exists because an archetype's
    // ranks land on generic numbers with unrelated meanings (Mirrorwing's Fists@16 is not the
    // generic COST REDUCER tier) and the report is the USER's review artifact.
    virtual const char* CastOrderTierName(int rank) const { (void)rank; return nullptr; }

    // CastOrderTiesByName -- the shared comparator (CastOrderLessRanked) breaks a CastOrderRank TIE
    // between two DIFFERENT cards by NAME (lexicographic) instead of keeping plan order. USER, the
    // 2026-10-14 cast-order review: "Let's fully order the cards in each list inasmuch as possible. I
    // don't like the randomness of choosing the order." Plan order is draw- and enumeration-dependent,
    // so a tie left to it is a choice nobody made; a name fallback makes the realised order a function
    // of the cast SET alone. Applied after the ritual cheapest-first rule, so it only decides what that
    // rule leaves equal. Default false -> every deck that does not override it is byte-identical.
    virtual bool CastOrderTiesByName() const { return false; }

    // FixesTrickBeforeSweeperOrder -- the deck's cast order FIXES an indestructible grant (Loran's Escape,
    // grants_temp_indestructible) BEFORE a same-plan creature sweeper, so the plan enumerator's searched
    // setup-vs-sweeper ordering expansion (TurnSolver, the step-7 `rfx_order`) neither expands a plan for the
    // grant alone nor offers an ordering that casts a sweeper before a same-plan grant. Guilty Conscience
    // (aura_host_damage_back) keeps its searched branch. Default false -> byte-identical. StuffyDollProvider:
    // the USER's order (2026-11-18 00:45: "Loran's escape should be before sweepers").
    virtual bool FixesTrickBeforeSweeperOrder() const { return false; }

    // CastOrderTraceNote -- DIAGNOSTIC ONLY: a short note TraceUserCastOrder (MTG_USER_ORDER_TRACE, the
    // executor's realised order per main) appends as `note=<...>`, so a deck can report how its
    // set-level arrangement classified a realised cast list (CritterLifegain: Heliod's placement
    // case). Never read by play. Default empty -> the trace line is unchanged.
    virtual std::string CastOrderTraceNote(const GameState& s, const std::vector<Action>& actions,
                                           const std::vector<int>& order) const
    { (void)s; (void)actions; (void)order; return {}; }

    // XCandidates -- candidate X values for an {X} spell (a branching-PRUNE heuristic). The engine
    // asks BEFORE emitting cast variants and emits one cast per returned value (the variants
    // share hand_index, so they are mutually exclusive in the plan), letting the search pick
    // among the narrowed set. `max_affordable` is the largest X the current mana can pay (spare
    // mana after the base cost). Generic proposes {max_affordable} (goldfish-optimal: an X burn
    // / X effect wants all available mana); MTG_UNPRUNED opens the full 1..max_affordable range
    // for the search to confirm. Empty -> the spell is not cast this turn. See analyze-deck 5f.
    virtual std::vector<int> XCandidates(const GameState& s, const CardDefinition& def,
                                         int max_affordable) const = 0;

    // DrawXCandidates -- candidate X values for a "target player draws X" spell (draw_x template,
    // Stroke of Genius), asked once per TARGET: `target_opponent` false = we draw, true = the opponent
    // draws (only asked when the card carries draw_target_player). `max_affordable` is the largest X
    // the flat pool can pay. One cast variant is emitted per (target, returned X); the variants share
    // hand_index and every signature keys both axes, so the SEARCH picks among them. Empty -> that
    // target is not offered this turn. Default (DecisionProviders.cpp):
    //   * opponent: exactly the minimal LETHAL X (opponentdeck::ForcedDrawLethalX) when affordable,
    //     else nothing -- handing a passive opponent cards short of decking them does nothing this
    //     turn (see the definition for the one multi-turn caveat);
    //   * self: a small searched set capped at our library size (an over-draw loses, CR 104.3c) --
    //     the cap, half of it, and 1..3, so "draw a lot" and "draw a few and keep mana for what I
    //     find" are both on the menu and the breakpoint re-solve casts what was drawn;
    //   * HUMAN PLAY: ONE representative per target (opponent: minimal lethal if affordable, else 0;
    //     you: X = 1, or 0 when nothing is drawable/affordable) -- the human picks the real X, every
    //     legal value 0..max, in the follow-up `x_value` decision at the cast (g_play_x_value_chooser);
    //   * MTG_UNPRUNED(XSpell): every X 1..max.
    virtual std::vector<int> DrawXCandidates(const GameState& s, const CardDefinition& def,
                                             bool target_opponent, int max_affordable) const;

    // MillXCandidates (W1-6, Drown in Dreams' TargetPlayerMillsX: "target player mills N times X cards") -- candidate X
    // values per target. A provider RESTRICTION over the searched X axis (never a pick: every value returned is its own
    // cast variant). Default:
    //   * opponent: the minimal X whose N*X mills their whole library (the deck-out at their next draw), when
    //     affordable; otherwise the max affordable X (the multi-turn line, Stroke's C2b precedent). Nothing when no
    //     library is dealt or they are already decked (the mill would change nothing).
    //   * you: a self-mill is OFFERED (README-B Q1: not pruned), capped at the X that mills our whole library (a larger
    //     X mills nothing more); the cap, half of it and 1..3, Stroke's self-draw shape.
    //   * MTG_UNPRUNED(XSpell): every X 1..max (the opponent) / 1..cap (you).
    virtual std::vector<int> MillXCandidates(const GameState& s, const CardDefinition& def,
                                             bool target_opponent, int max_affordable) const;

    // OpponentDrawCandidates -- the OPPONENT target of a "target player draws" effect that is not a
    // hand-cast draw_x spell: Garth One-Eye's conjured Braingeyser ("Target player draws X cards"; `def`
    // = Braingeyser, one pick of X cards, so max_picks = the X the pool pays and draws_per_pick = 1) and
    // Unite the Coalition's "Target player draws a card" mode (`def` = Unite, each of the split's draw
    // picks may be aimed at either player, so max_picks = the split's draw picks and draws_per_pick =
    // modal_draw_per_choice). The ENGINE enumerates the opponent target for both; this hook only
    // RESTRICTS which opponent counts reach the menu (1..max_picks; the self target is never asked about
    // and is always emitted). One variant per returned count; empty -> no opponent variant. Default
    // (DecisionProviders.cpp, OpponentDrawCandidatesFor):
    //   * autonomous: only the minimal LETHAL count -- the picks that deck the opponent through
    //     opponentdeck::ForcedDraw (ForcedDrawLethalX) -- and only when it fits. USER 2026-11-17:
    //     "Opponent targets for draws are only useful when they have a chance of decking them. I can't
    //     see a way for Garth or Unite to make that happen so we should keep it heuristically pruned.
    //     (not pruned by the engine)". A non-lethal forced draw hands a passive opponent cards it never
    //     uses; Garth's Braingeyser is once per game per Garth and Unite's picks are at most five, so
    //     the Stroke-style split-over-two-turns deck-out has no second half to finish it here;
    //   * HUMAN PLAY: the opponent target is always offered (Braingeyser: ONE variant, the minimal lethal
    //     X when the pool pays it, else the same auto-maxed X the self copy uses; Unite: every count);
    //   * MTG_UNPRUNE=oppdraw (or MTG_UNPRUNED): every count 1..max_picks.
    // Never offered when no opponent library was dealt (a draw from an absent zone does nothing).
    virtual std::vector<int> OpponentDrawCandidates(const GameState& s, const CardDefinition& def,
                                                    int max_picks, int draws_per_pick) const;

    // OfferFailToFindPut -- should the autonomous search also be offered a FAIL-TO-FIND cast of an
    // X-capped put-tutor (Chord of Calling / Green Sun's Zenith: "search ... may fail to find", CR
    // 701.19b), at X = 0? The enumerator's X axis is otherwise the (target, X = its MV) pairs, so a
    // cast that finds nothing is never offered -- dominated on any board where the cast itself
    // does nothing. It is NOT dominated when casting a spell is a payoff of its own (Prevent Damage:
    // Spellshock's cast trigger is a damage event -> Tamanoa -> Vito / Dina), the same argument that
    // keeps a Rolling Earthquake X = 0 in its XCandidates. Human play always offers every legal X
    // (engine-side, not asked here). Default false: every other deck byte-identical.
    virtual bool OfferFailToFindPut(const GameState& /*s*/, const CardDefinition& /*def*/) const
    { return false; }

    // BlinkActivationCounts -- how many times to activate a blink outlet ("{cost}: Exile another
    // target creature, then return it") on `source`, blinking `target`, this turn. Returns the
    // candidate K values the search branches over; one entry is a decided heuristic, several is
    // narrowed-but-searched, empty declines the activation entirely.
    //
    // Generic returns 1..min(3, max_affordable) -- the same hard bound every other K-count
    // activation (ActivateRevealTop, ActivatePump) carries, because more than three activations of
    // a value ability in one turn is fringe and the branching is not free.
    //
    // THE HOOK EXISTS FOR THE ONE CASE THAT BOUND IS WRONG: a blink loop can be SELF-FUNDING.
    // Blinking a Peregrine Drake ("untap up to five lands") refunds more mana than the activation
    // costs, so K is not bounded by present mana at all -- it is bounded by what you want to do
    // with the mana. A generic cap of 3 does not merely play the deck badly, it makes the deck's
    // only win line invisible to the search: the kill needs ~20 iterations and the enumerator would
    // never offer one. A combo provider recognises the loop and proposes the go-off count as a
    // further candidate, which is the sanctioned shape (provider proposes; search picks) and keeps
    // the narrowing in one named, A/B-testable place instead of in the enumerator.
    //
    // `max_affordable` is how many activations the CURRENT pool could pay for outright, ignoring
    // any refund -- so it is a floor on a self-funding loop, never a ceiling.
    virtual std::vector<int> BlinkActivationCounts(const GameState& s, const Permanent& source,
                                                  const Permanent& target, int max_affordable) const
    {
        (void)s; (void)source; (void)target;
        std::vector<int> out;
        const int kmax = std::min(3, max_affordable);
        for (int k = 1; k <= kmax; ++k) { out.push_back(k); }
        return out;
    }

    // HandGoOffCandidates -- a multi-activation blink go-off whose outlet and/or ETB-untap payload
    // is still IN HAND and castable this turn, so "cast the piece(s), then loop" is ONE enumerable
    // plan (Action::needs_cast_mask says which piece the plan must also cast). Empty for every
    // provider without a blink engine; the flicker provider sizes it on a probe copy where the
    // hand piece has entered, through the SAME recogniser and count the on-board loop uses.
    struct HandGoOff
    {
        int                   outlet_id   = 0;      // card.m_number of the outlet (hand or board)
        InternedName          outlet_name;
        const CardDefinition* outlet_def  = nullptr;
        int                   payload_id  = 0;      // card.m_number of the ETB-untap creature
        InternedName          payload_name;
        int                   count       = 0;      // the go-off iteration count (> 3)
        int                   need_mask   = 0;      // bit0 outlet from hand, bit1 payload from hand
        ManaCost              per;                  // ONE activation, priced on the probe
    };
    virtual std::vector<HandGoOff> HandGoOffCandidates(const GameState& s, int controller) const
    {
        (void)s; (void)controller;
        return {};
    }

    // ManaSinkActivationCounts -- how many times to activate a REPEATABLE, {T}-less permanent
    // ability ("{1}{C}: target opponent loses 1 life" / "... exiles the top card of their library")
    // on `source` this turn. Exactly the BlinkActivationCounts contract, and it exists for exactly
    // the same reason: these two are the EldraziDisplacerFlicker deck's win conditions, and both
    // are cashed by an unbounded blink loop, so a generic cap of 3 would not merely play the deck
    // badly -- it would make the kill invisible to the search (the kill needs ~20 drains or ~53
    // exiles). The provider proposes the go-off count; the search picks.
    //
    // Generic returns 1..min(3, max_affordable), the same hard bound every other K-count activation
    // carries. `max_affordable` is what the CURRENT pool could pay for outright, ignoring any
    // refund, so it is a floor on a self-funding loop and never a ceiling.
    //
    // EXCEPT PingAll (Pyrohemia, "{R}: 1 damage to each creature and each player"): there K is not
    // "how much value" but WHICH OF OUR OWN CREATURES DIE and whether we do, so the cap of 3 would
    // steal a real decision (the core invariant). The generic answer is the whole range
    // 1..max_affordable; a deck provider may narrow it.
    virtual std::vector<int> ManaSinkActivationCounts(const GameState& s, const Permanent& source,
                                                     PermAbilityMode mode, int max_affordable) const
    {
        (void)s; (void)source;
        std::vector<int> out;
        if (mode == PermAbilityMode::PingAll || mode == PermAbilityMode::TargetPump)
        {
            for (int k = 1; k <= max_affordable; ++k) { out.push_back(k); }
            return out;
        }
        const int kmax = std::min(3, max_affordable);
        for (int k = 1; k <= kmax; ++k) { out.push_back(k); }
        return out;
    }

    // CounterPingCounts -- how many Walking Ballista pings ("Remove a +1/+1 counter: 1 damage to any
    // target") ONE plan action puts on `target` (0 = the opponent's face, > 0 = a creature's m_number)
    // from `source`; the candidates the search branches over, empty DECLINES that target. The engine
    // asks only for targets that survive its SOUND folds (CollectCounterPingOffers in SpellEffects.h):
    // the face always, with `max_counters` = the source's counters; a creature only when the pings KILL
    // it and its death pays, with `max_counters` = exactly the kill count. A LIVE Heliod loop is not
    // asked about at all (it wins this turn). Generic = every K for the face (a K decides how many
    // counters become damage / lifelink events and whether the Ballista survives -- no K dominates
    // another in general) and the kill count for a creature. A deck provider may narrow with a deck-pool
    // argument (LifegainHeliodComboProvider, MTG_LHC_PING_PRUNE); MTG_UNPRUNE=counterping bypasses it.
    // Human play never asks: one ping per click, target chosen at resolution.
    virtual std::vector<int> CounterPingCounts(const GameState& s, const Permanent& source, int target,
                                               int max_counters) const
    {
        (void)s; (void)source;
        std::vector<int> out;
        if (target != 0) { if (max_counters >= 1) { out.push_back(max_counters); } return out; }
        for (int k = 1; k <= max_counters; ++k) { out.push_back(k); }
        return out;
    }

    // UntapActivationCounts -- how many times to activate an ACTIVATED UNTAPPER (Action::Kind::
    // ActivateUntap: Crab Umbra, Galvanic Alchemist's granted untap, Staff of Domination's untap-target
    // with its {1} self-untap interleaved, Seedcradle Witch) of shape `shape` from `source` at `target`
    // this main phase. Exactly the BlinkActivationCounts contract: the candidates the search branches
    // over; empty declines the activation. Generic = 1..min(3, max_affordable), the bound every K-count
    // activation carries. `max_affordable` ignores the refund an untapped MANA creature pays back, so it
    // is a floor on a self-funding loop (Accomplished Alchemist at X >= the untap cost), never a
    // ceiling -- the hook exists so a provider that recognises such a loop can propose its exact count
    // (AccomplishedAlchemist chunk C2b), which the resolver then pays activation by activation.
    virtual std::vector<int> UntapActivationCounts(const GameState& s, const Permanent& source,
                                                   const Permanent& target, int shape,
                                                   int max_affordable) const
    {
        (void)s; (void)source; (void)target; (void)shape;
        std::vector<int> out;
        const int kmax = std::min(3, max_affordable);
        for (int k = 1; k <= kmax; ++k) { out.push_back(k); }
        return out;
    }

    // TapTargetPumpXCandidates / TapTargetPumpTargets -- the two SEARCHED choices of a "{X}{cost}, {T}:
    // target creature gets +X/+0" activation (Kessig Wolf Run: "{X}{R}{G}, {T}: Target creature gets
    // +X/+0 and gains trample until end of turn"; PermAbilityMode::TapTargetPump). The engine emits ONE
    // plan variant per (target, X) the two hooks return, all one activation family (one {T} per plan),
    // so the search -- never the host -- picks. Human play bypasses both: every legal X 0..max and every
    // legal target (own and opposing creatures) is offered.
    //
    // X. `x_max` = the largest X the turn's OTHER sources can pay (the land taps itself as part of the
    // cost, so its own mana is debited). The base returns EVERY affordable X, max first (x_max .. 1).
    // X = 0 is not offered autonomously: it pays {R}{G} and the {T} for +0/+0 and a trample that is inert
    // in this engine (no blocker path), so it is weakly dominated by not activating, which the subset walk
    // always enumerates. A provider may ORDER the list, or return {kTapTargetPumpXAll} ("every mana the
    // turn has left, paid AT the activation", SpellEffects.h) -- only under a stated SOUND max-X dominance
    // argument (nothing later in the turn can spend the leftover); the engine then runs that activation
    // LAST in its trailing pass (TurnSolver::TrailingForcedLast). For a cost with no {X} the hook is not
    // asked (X = 0).
    virtual std::vector<int> TapTargetPumpXCandidates(const GameState& s, const Permanent& source,
                                                      int x_max, bool is_pre_combat) const
    {
        (void)s; (void)source; (void)is_pre_combat;
        std::vector<int> out;
        for (int x = x_max; x >= 1; --x) { out.push_back(x); }
        return out;
    }
    // TARGET. `targets` arrives as the engine's legal OWN-creature list -- battlefield indices, one per
    // identity class (LandfallTargetFoldKey: two identical Plants are one target), in battlefield order.
    // The provider may RESTRICT it (a stated sound fold or a USER rule) or ORDER it. Base: unchanged --
    // every own creature, in either main (a creature that cannot attack still gets the power, and some
    // pools read power outside combat damage: Fling-class sacrifice, equip_min_power, ...). An opponent's
    // creature is a legal target too, never offered autonomously (the passive opponent never attacks or
    // blocks, so its power is read by nothing -- the Seedcradle Witch precedent; human play offers it).
    virtual void TapTargetPumpTargets(const GameState& s, const Permanent& source, bool is_pre_combat,
                                      std::vector<int>& targets) const
    { (void)s; (void)source; (void)is_pre_combat; (void)targets; }
    // TapTargetPumpSamePlanTargets -- the SAME-PLAN half of that target set: creature cards in HAND that a
    // plan may cast before the (trailing) activation resolves, as HAND indices of our active player, one
    // per name (the copy the name's first cast lands; TurnSolver's TapTargetPumpSamePlanTargets). Each is
    // offered only in subsets that also cast that name. The provider may RESTRICT (a stated sound fold or
    // a USER rule) or ORDER the list; anything it adds is dropped. Base: unchanged -- every such creature.
    // Not consulted under human play.
    virtual void TapTargetPumpSamePlanTargets(const GameState& s, const Permanent& source, bool is_pre_combat,
                                              std::vector<int>& hand_targets) const
    { (void)s; (void)source; (void)is_pre_combat; (void)hand_targets; }

    // TapFightTargets -- the two SEARCHED targets of a "{cost}, {T}: target <subtype> creature you control
    // fights target creature an opponent controls" land (Contested Cliffs; PermAbilityMode::TapFight).
    // `own` / `opp` arrive as the engine's legal lists -- battlefield indices, one per identity class
    // (LandfallTargetFoldKey), battlefield order; the engine emits one variant per (own, opp) pair. The
    // provider may RESTRICT either list (only a stated, tested SOUND prune) or ORDER it. Base: unchanged.
    // Never consulted in human play (both targets are picked on the live board at activation).
    virtual void TapFightTargets(const GameState& s, const Permanent& source, bool is_pre_combat,
                                 std::vector<int>& own, std::vector<int>& opp) const
    { (void)s; (void)source; (void)is_pre_combat; (void)own; (void)opp; }

    // AttackChooseOneModes -- ELDER GARGAROTH (CardParams::attack_choose_one; Beasts C, 2026-11-21): the modes the
    // SEARCH branches over for one "choose one" attack trigger. `modes` arrives as the card's LEGAL mode ids in id
    // order (0 token / 1 life / 2 draw); reorder in place (front = the default an unpinned trigger takes -- the
    // playout beyond the horizon, an ordinal past the axis's cap) or RESTRICT by a stated, tested SOUND fold. An
    // emptied list is ignored. Never consulted for the human's menu (the viewer offers every legal mode).
    // ROOT (DecisionProviders.cpp, RestrictAttackChooseOneModesFor): token first, then draw, then life; and the
    // "gain N life" mode is DROPPED when GameState::deck_life_inert && !own_death_live -- nothing this deck can play
    // reads our life total or a life-gain event and our life cannot lose the game, so the gain is unobservable and
    // the token mode (a 3/3 that can only add damage) dominates it (USER 2026-11-21: "Yes, we don't need this in
    // the search."). MTG_UNPRUNE=attackchooselife restores it.
    virtual void AttackChooseOneModes(const GameState& s, int controller, const CardDefinition& src,
                                      std::vector<int>& modes) const;

    // MainPhaseTeamPumpCounts -- MAIN-PHASE activation counts for a stacking P/T team pump with no
    // keyword rider and no {T} (Ezuri, Renegade Leader's "{2}{G}{G}{G}: Elf creatures you control get
    // +3/+3"; Action::Kind::ActivatePump mode 2). The combat converter (ApplyFirebreathing) already
    // spends LAND mana on such a pump at combat, which is why the generic answer is EMPTY (every other
    // deck byte-identical); what it cannot spend is FLOATING mana, which empties when main 1 ends (CR
    // 500.4) -- exactly what an unbounded untap loop makes. A provider that recognises that proposes the
    // count that makes combat lethal (AccomplishedAlchemist chunk C2b); the search picks.
    virtual std::vector<int> MainPhaseTeamPumpCounts(const GameState& s, const Permanent& source,
                                                     int max_affordable) const
    { (void)s; (void)source; (void)max_affordable; return {}; }

    // BlinkTargetCandidates -- which creatures a blink outlet may target, as m_numbers. Empty means
    // "no narrowing": the enumerator offers EVERY legal target, which is the generic answer and the
    // only correct one absent a measured reason (dropping a target would be the enumerator stealing
    // a decision -- the Gamble-tutor precedent). A combo provider narrows because targets x counts
    // multiply into the odometer across every outlet on the board.
    virtual std::vector<int> BlinkTargetCandidates(const GameState& s,
                                                   const Permanent& source) const
    { (void)s; (void)source; return {}; }

    // Order, without removing, the legal creature-copy targets for a cast of the
    // given card. The search and human viewer retain every target as a branch.
    virtual void CopyCreatureCandidates(const GameState& s, const CardDefinition& def,
                                        std::vector<int>& targets) const
    { (void)s; (void)def; (void)targets; }

    // LifegainCounterTarget -- Heliod, Sun-Crowned's "Whenever you gain life, put a +1/+1 counter
    // on target creature or enchantment you control": WHICH permanent, as a battlefield index, or
    // -1 for the generic default (DefaultLifegainCounterTarget in SpellEffects.h: the highest-power
    // own creature that can still attack this turn, else the highest-power own creature; never a
    // non-creature while a creature exists). A RESOLUTION heuristic returning ONE pick, not a
    // searched branch: a lifegain deck fires this 5-15 times a turn and a per-event target axis is
    // a Cartesian explosion. Human play picks off the board from the full rules-legal set.
    virtual int LifegainCounterTarget(const GameState& s, int controller) const
    { (void)s; (void)controller; return -1; }

    // LifegainCountersSpendCount -- Nykthos Paragon's "you MAY put that many +1/+1 counters on each
    // creature you control. Do this only once each turn": HOW MANY of the unused copies to spend on
    // THIS life-gain event, 0..copies_unused. Declining does not consume a use (Scryfall ruling 1),
    // so banking a small gain's use for a bigger gain later in the same turn is a real line -- this
    // is a genuine decision, not a dominated "may".
    // Decided ONCE PER EVENT, not once per copy: every unused copy puts the same `amount` on the
    // same recipient set and nothing can happen between two of them, so WHICH copies are spent is
    // unobservable and only the COUNT is a decision.
    // A RESOLUTION heuristic returning ONE pick, deliberately NOT a searched branch -- a lifegain
    // deck fires this several times a turn and a per-event spend axis is a Cartesian explosion, the
    // same reason LifegainCounterTarget above is one pick.
    // CONTRACT, exactly LifegainCounterTarget's: NEGATIVE = no override, use the generic default
    // (DefaultLifegainCountersSpendCount in SpellEffects.h -- greedy, spend them all). `0` is a real
    // answer meaning DECLINE this event, which does NOT consume a use -- so the two must not be
    // conflated, and a provider that means "no opinion" must return -1 rather than 0.
    // The generic default being the PERMISSIVE end keeps the "only a deck provider may narrow the
    // search" invariant; any narrowing belongs in an override and owes a measurement.
    virtual int LifegainCountersSpendCount(const GameState& s, int controller,
                                           int amount, int copies_unused) const
    { (void)s; (void)controller; (void)amount; (void)copies_unused; return -1; }

    // SearchesWalkerCastActivation -- emit "cast this planeswalker AND activate ability #k this
    // turn" as extra CastFromHand plan variants (Action::loyalty_ability), applied right after the
    // walker enters (ApplyCastLoyaltyActivation, both worlds). Loyalty actions are otherwise
    // enumerated only from walkers already on the battlefield, so the autonomous search could
    // never use a walker the turn it was cast (the CritterLifegain 5d finding: Ajani idled a
    // turn). Generic = MTG_WALKER_CAST_ACTIVATE (default OFF): FiveColour's Jared/Oko/Bolas would
    // gain the same reach, but that is a GT-moving change to measure per game before adopting
    // there. CritterLifegainProvider opts in (written when the list ran three Ajani; the current
    // CritterLifegain list runs one).
    // Chandra's emblem ANY-target policy. A one-option provider prune: face damage dominates
    // other recipients in Midrange Burn (no own-damage/death payoffs; opponent bodies are passive
    // and may be needed for Searing Blaze). It also maximizes Incinerator's generic discount.
    // A deck with damage/death payoffs must override this or add a searched target axis before
    // using the policy. Human resolution always asks its unrestricted any-target chooser.
    virtual int SpellCastEmblemTarget(const GameState& state, int controller, int amount) const
    { (void)state; (void)controller; (void)amount; return 0; }

    virtual bool SearchesWalkerCastActivation() const
    { return EnvOn("MTG_WALKER_CAST_ACTIVATE"); }

    // LandAuraHostCandidates -- which LANDS an "Enchant land" Aura may be cast onto, as m_numbers.
    // Empty means "no narrowing" (every land the controller has). Generic returns empty; only a
    // deck that actually plays land auras has a reason to narrow, and it must justify it, because
    // this is a cast-target decision like any other.
    virtual std::vector<int> LandAuraHostCandidates(const GameState& s, int controller) const
    { (void)s; (void)controller; return {}; }

    // UsesLandAuraHostHeuristic -- opt in to the generic host heuristic (PickLandAuraHosts:
    // "cannot pay the aura's own cost" > green non-depletion > Peat Bog > never Hickory).
    // DEFAULT FALSE, and that default is a USER instruction, not caution. 2026-10-01: *"My ideas
    // were just a heuristic for Fungus"* and *"I wouldn't apply them to EDF in particular, though
    // some of the concepts are similar to how you might simplify the logic there."* EDF's mana is
    // deliberately complex (its own yield ranking, pinned by
    // test/scenarios/edf_shroud_blocks_second_aura.json), so a deck must ASK for this rule.
    // It cannot live in LandAuraHostCandidates itself: that hook does not receive the AURA, and the
    // rule is stated relative to the aura's own mana cost.
    virtual bool UsesLandAuraHostHeuristic() const { return false; }

    // ShouldAttackWith -- combat: should this eligible creature be DECLARED as an attacker this turn?
    // The engine keeps combat eligibility (CanAttackFull: summoning sickness, tap state,
    // haste) and the damage MECHANISM; this is only the attack/hold DECISION over an
    // already-eligible attacker. Generic = true (attack with everything that can attack --
    // correct for a goldfish with no blockers). An archetype overrides to HOLD a creature
    // back (e.g. a creature whose {T} activated ability beats attacking). Honoured in
    // lockstep by the real declaration (AIEngine::DeclareAttackers) and every search-side
    // attack projection (PendingAttackDamage / prowess count / rollout combat), so an
    // override never makes the search predict an attack the executor won't make.
    virtual bool ShouldAttackWith(const GameState& s, const Permanent& attacker) const = 0;

    // MayDeclineAttack -- the deck's exception to "attack with everything that would attack" (USER
    // 2026-11-18, Stuffy Doll step 9e: "I think we can make it an exception to the always attack-rule.
    // Perhaps have a deck heuristic that can be consulted to reject attacking?"). True names an attacker
    // of ours whose ATTACK vs HOLD is a real choice; it never decides it. Two readers, one set: the
    // searched hold fan (TurnSolver::AppendSubdecisionAxes, step 9c: every subset of the named would-attack
    // creatures is a plan variant) and human play (AIEngine::DeclareAttackers asks "attack with X?" for
    // each named would-attack creature, default attack). Restrict-only in the NO-GREEDY sense: it admits a
    // branch, it never picks one. Default false -> no fan, no prompt: every other deck is unchanged.
    // W1-2: the DEFAULT also names every creature of a player who controls an attacks-alone creature able to attack
    // (Master of Cruelties, deck-gated on GameState::deck_has_attack_alone), so human play is asked "attack with X?" and
    // can hold the others to send it alone (CR 508.1c); the search covers that choice with its own fan (TurnSolver).
    virtual bool MayDeclineAttack(const GameState& s, const Permanent& attacker) const;
    // W1-2: CR 508.1c for an attacks-alone creature (Master of Cruelties) -- true when another creature of its controller
    // would attack (the default attack set keeps it home; the searched fan offers it alone). Read by AttackWith only.
    bool AttackAloneBlocked(const GameState& s, const Permanent& attacker) const;

    // AttackWith -- the gate every combat site actually calls (declaration + all projections;
    // NEVER call ShouldAttackWith directly at a combat site). Non-virtual: it applies the
    // engine-level collapsed-main mana hold first -- with the main-phase filter active
    // (TurnSolver::CollapsedMainActive) the turn's casts run AFTER combat, so an attacking
    // mana creature would tap a source the deferred main still needs; a 0-power mana dork is
    // held when some hand spell is affordable only with creature mana (the phase boundary the
    // filter removed was ALSO the mana-allocation order: main 1 spent mana, the attack got
    // the leftovers). Then defers to the archetype's ShouldAttackWith. Inert (pure
    // pass-through) whenever the filter is off -> byte-identical base behaviour.
    bool AttackWith(const GameState& s, const Permanent& attacker) const;

    // LandDropAfterHandLandTutor -- depth-0 greedy: defer the turn's land drop until after a
    // hand-land tutor resolves, so the fetched land can BE the drop (USER, Creature Giving
    // review 2026-08-19: "Sylvan Scrying is the one card that can go before the Land drop" --
    // it fetches another Forbidden Orchard; fallback "a land may be played before if we cannot
    // afford that order" = the payability condition the provider checks). The deferred drop is
    // played by the existing depth-0 second-main TryPlayLand, with the fetched land then in
    // hand. Depth>0 is NOT covered: the searched land fold cannot name a card that is not in
    // hand at enumeration, and the tutor opens no re-solve breakpoint -- recorded in
    // cast-order-rankings.md as the depth-side gap. Default false.
    virtual bool LandDropAfterHandLandTutor(const GameState& s, int controller) const
    { (void)s; (void)controller; return false; }

    // LandDropAfterDrawEngine -- depth-0 greedy: HOLD the turn's land drop until after this main's
    // draw engine, so a land the draw reveals (a Reliquary Tower) can BE the drop. Asked once by the
    // depth-0 executor's pre-combat land block, before it plays the drop and ahead of
    // LandDropAfterHandLandTutor; true = do not play the drop now, the engine plays it later in the
    // same main (the draw engine's second TakeTurn pass). Depth>0 does not ask: the search folds the
    // drop and carries its own defer option. Base false -> every deck plays its drop first;
    // TreasureHuntProvider carries the deck's rule (definition in DecisionProviders.cpp). A deck rule,
    // so it lives in the deck's provider -- moved out of AIEngine::TakeTurn 2026-10-14 (USER).
    virtual bool LandDropAfterDrawEngine(const GameState& s, int controller) const
    { (void)s; (void)controller; return false; }

    // HeldDropOpensDrawContinuation -- where a drop LandDropAfterDrawEngine held is played at depth 0:
    // false (the default, treasure_hunt's rule) = the draw engine's second TakeTurn pass, after the
    // continuation's casts; true = at the START of the draw engine's own continuation (AIEngine's
    // resolve_draw_breakpoint, depth-0 branch), so the land's mana funds what the draw found. Burn
    // (MTG_BURN_ORDER): "after Light Up the Stage" means right after it, before the exiled cards.
    virtual bool HeldDropOpensDrawContinuation() const { return false; }

    // LandPlanTieKey -- the deck's own ORDER for the land drop among EQUAL plans (EnumeratePlansWithLand's
    // final sort: same wins_this_turn, same value). Lower sorts first; SolveWithLookahead keeps the FIRST
    // of equally-scored candidates, so this decides genuine search indifference only -- a strictly
    // better plan still wins. `plays_land` = the plan plays the drop up front; `provider_hold` is
    // PreferHoldLandDrop's answer for this enumeration. -1 = no opinion (the generic develop-first /
    // provider-hold rule runs); a provider that answers must answer for EVERY plan of the enumeration
    // (one key per plan, so the comparison is a strict weak order). Default -1 -> byte-identical.
    // BurnProvider (MTG_BURN_ORDER): "LAND first, two exceptions: before Searing Blaze whenever Blaze is
    // cast and a land is in hand; after Light Up the Stage when the turn pays for Light Up without it".
    virtual int LandPlanTieKey(const GameState& s, const std::vector<Action>& acts, bool plays_land,
                               bool provider_hold) const
    { (void)s; (void)acts; (void)plays_land; (void)provider_hold; return -1; }

    // PostDrawKeepLandName -- which land to play AFTER a deferred draw-engine (Treasure Hunt) resolves and
    // the draw is known. Returns the NAME of a card in hand to play as the deferred land drop:
    // the Treasure-Hunt provider returns a drawn no-max-hand-size land (Reliquary Tower) when the
    // hand is flooding and no such land is already in play, so the whole draw is KEPT as Land's
    // Edge ammo (gi=65); "" means "play the best normal land via the engine's generic land-play".
    // The engine keeps the land-play MECHANISM (PlayLandByName / breakpoint land + recording) and
    // the open-land-drop precondition; only this card-choice is provider-owned. Generic = "".
    virtual std::string PostDrawKeepLandName(const GameState& s, int controller) const = 0;

    // SituationalCardRank -- SITUATIONAL card rank: "how much do I want THIS card on THIS turn" (HIGHER =
    // more wanted). Unlike ScryKeepOnTop (a binary keep-on-top / bottom gate) this is a continuous
    // priority that lets the dig spells (Expressive Iteration, Ponder, Preordain) ORDER their
    // looked-at cards DETERMINISTICALLY -- most-wanted to hand/top, least-wanted to bottom -- instead
    // of leaving the selection to a search branch. The decisive nuance is that situational NEED
    // overrides static card power: a land ranks at the top on a turn you need the land drop, even
    // though it is a generically weak card; once lands are covered the missing combo pieces outrank
    // the digging cantrips, which outrank the dead/duplicate payoffs. The engine keeps the selection
    // MECHANISM (which slot each ranked card goes to); only the ranking is provider-owned.
    //
    // Default (here) mirrors ScryKeepOnTop (keep -> 1, bottom -> 0) so every non-overriding deck
    // keeps its current 2-level ordering byte-identical (a stable_sort by a 2-valued key is a no-op
    // within each group). Only HinataProvider overrides it with the real situational ranking, and
    // re-expresses its ScryKeepOnTop in terms of this rank (single source of truth).
    virtual int SituationalCardRank(const GameState& s, const Card& card) const
    {
        return ScryKeepOnTop(s, card) ? 1 : 0;
    }

    // PreferHoldLandDrop -- land-banking: among EQUAL-VALUE plans, prefer HOLDING the land drop (play no
    // land) over developing it. Burn banks spare lands once it has enough mana (its curve tops at MV 2) so a
    // future topdecked Searing Blaze has a land to play for its landfall (3-to-face instead of 1). This only
    // INVERTS the develop tiebreak in EnumeratePlansWithLand -- it never reorders plans of DIFFERENT value,
    // so on a turn that actually casts Blaze the land drop (which raises the plan's value via landfall) still
    // wins on value, not the tiebreak. Honoured identically in the search and the rollout (both call
    // EnumeratePlansWithLand). DEFAULT false -> every other deck always develops (byte-identical); only
    // BurnProvider opts in, gated on lands-in-play.
    virtual bool PreferHoldLandDrop(const GameState& s, int controller) const { return false; }

    // TopLandSourceFirstOnTie -- Courser of Kruphix ("You may play lands from the top of your library").
    // When a land from the library TOP and the SAME land from hand are otherwise tied, which comes
    // first? ORDER ONLY, never a prune: (1) in EnumeratePlansWithLand's comparator, among plans equal on
    // every other key and naming the same land, the top-sourced plan sorts first (SolveWithLookahead
    // still replaces its incumbent on any strictly better line, so this only decides EXACT ties); (2)
    // in the greedy land ranker's same-pass tie (GreedyLandChoice -- the d0 runner and the
    // beyond-horizon playout, the permitted greedy sites). DEFAULT true (USER-question Q3's default,
    // 2026-10-15): a top play keeps the hand copy for a later turn, so it nets a card. Every deck
    // without a play-from-top permanent never consults it.
    virtual bool TopLandSourceFirstOnTie(const GameState& s, int controller) const
    { (void)s; (void)controller; return true; }

    // GraveyardLandSourceFirstOnTie -- P6, Crucible of Worlds / Icetill Explorer ("You may play lands from your
    // graveyard"). The graveyard twin of TopLandSourceFirstOnTie, ORDER ONLY, never a prune: (1) in
    // EnumeratePlansWithLand's comparator, among plans equal on every other key naming the same land, the
    // graveyard-sourced plan sorts first (exact ties only); (2) the greedy ranker's same-pass tie (GreedyLandChoice
    // -- the d0 runner and the beyond-horizon playout). DEFAULT true: a graveyard play keeps the hand copy (it
    // survives graveyard hate and stays a land for a later drop). Every deck without the permission never asks.
    virtual bool GraveyardLandSourceFirstOnTie(const GameState& s, int controller) const
    { (void)s; (void)controller; return true; }

    // OffersExertTokenActivation -- whether a "{cost}, {T}, EXERT: create a token" ability (Basri,
    // Tomorrow's Champion) is OFFERED to the autonomous search as a plan action. A PRUNE, owned here
    // because the engine is heuristic-free (USER HARD RULE 2026-09-30,
    // docs/design/no-greedy-in-search-window.md). DEFAULT false -- the USER's 2026-09-27 ruling: "for
    // the cats I recommend you just disable that ability in a heuristic ... We shouldn't disable it
    // entirely, since that doesn't make sense, but heuristically it does make sense." Exerting costs
    // the source its next untap (a Knight body pumped by Exemplar / Marshal) for a 1/1 token. Human
    // play is always offered the ability regardless. Non-exert token taps (Sliver Hive) are not
    // affected by this hook -- they are always offered and the search decides.
    virtual bool OffersExertTokenActivation(const GameState& s, const CardDefinition& src) const
    {
        (void)s; (void)src;
        return false;
    }

    // PaysCumulativeUpkeep -- cumulative upkeep (CR 702.24a: put an age counter on it, then pay for
    // EACH age counter or sacrifice it). Varchild's War-Riders' cost is "have an opponent create a 1/1
    // Survivor" per counter. WHETHER to pay is a player decision, so it is the provider's, not the
    // engine's (USER 2026-09-30: *"even Varchild's should be done with a provider heuristic in theory.
    // At least this is a helpful way to design it for the future when we do 1v1"* -- against a real
    // opponent the gifts become blockers and attackers and the answer stops being obvious).
    // `perm_index` is the battlefield index, age counter ALREADY incremented. DEFAULT true: against
    // the passive goldfish, paying is weakly dominant (the gifts only feed our drains; the body stays).
    virtual bool PaysCumulativeUpkeep(const GameState& s, int perm_index) const
    {
        (void)s; (void)perm_index;
        return true;
    }

    // UpkeepWindowPlayoutScore -- P21, the own-upkeep instant window's PLAYOUT order (ai/UpkeepWindow.h): BEYOND THE
    // HORIZON ONLY (a horizon playout, the d0 runner, an engine that cannot search), the window takes the entry with the
    // highest POSITIVE score (the first on a tie), else Hold. Never read inside the search window: there every entry is
    // searched (the BoundaryFan's digits, the executor's live node). `kind` = upkeepwin::Option::Kind (0 Hold, 1 Tutor,
    // 2 Cast, 3 Cycle); `cast` = the Cast entry's action (else null); `name` = the tutored card (Tutor) or the cycled card
    // (Cycle). DEFAULT (DecisionProviders.cpp; Q-B5-7 asks the USER for Braid of Fire's own full order): face burn first
    // (by its damage), then any other instant by the enumeration's eval, then cycling; a tutor-to-top scores 0 (its
    // playout default is the tutor window's: hold).
    virtual long long UpkeepWindowPlayoutScore(const GameState& s, int kind, const Action* cast,
                                               const std::string& name) const;

    // EtbDestroyK -- Terastodon-style "destroy up to N of your noncreature permanents" ETB: how many
    // to destroy when the entry carries no searched K (the autonomous cast and every PUT route send
    // kEtbKxHeuristic). A ONE-OPTION provider heuristic (USER 2026-08-20/21): the default is the
    // lethality-window projection ProjectEtbDestroyK (SpellEffects.h); the explicit 0..cap fan
    // stays under human play and MTG_UNPRUNE=terak. Test: test_terastodon_k.cpp.
    virtual int EtbDestroyK(const GameState& s, int controller, const CardDefinition& def) const;

    // SacExpendabilityRank -- how expendable permanent `v` is as a SACRIFICE victim (LOWER =
    // sacrificed first); `source_id` is the outlet's card number (sacrificed last). The one rank
    // behind every creature-sac pick: the canonical single victim a sac-outlet action carries
    // (BOUNDED narrowing -- the victims are fungible, one action per outlet), the multi-sac burst's
    // apply-time picks, Devour's ladder, the sac-pay fodder order and the Pod victim emission order.
    // A PROVIDER heuristic (USER HARD RULE 2026-09-30); the default is the shared engine rule
    // (tokens / self-replacing first, lords and combo enablers deferred, source last).
    // `doomed_creators` (may be null) lists the permanents that destroy their own tokens on leaving
    // (DoomedTokenCreators; MTG_SAC_VICTIM_DOOMED), computed once per ranking pass by the caller.
    // Test: test_sac_rank_hook.cpp.
    virtual int SacExpendabilityRank(const GameState& s, const Permanent& v, int source_id,
                                     const std::vector<int>* doomed_creators = nullptr) const;

    // ---- Vampires A2 (2026-10-18): the two SEARCHED axes of the discard-cost activations ----------
    // ActivationDiscardCandidates -- the DISCARD axis of a discard-cost activation (Falkenrath Pit
    // Fighter, Stromkirk Condemned, the Blood token). `names` = every distinct non-staged hand-card
    // name, hand order (the engine's sound identity fold: one class per name). The engine emits ONE
    // searched variant per returned name, in the returned order. A provider may ORDER (move ordering
    // and the beyond-horizon depth-0 pick) and, only with a measurement, RESTRICT -- never collapse
    // the search to one option it did not branch on. Human play never consults it (one unpinned
    // entry; the card is asked at resolution). Default: the provider's own CleanupDiscardCandidates
    // ranking mapped onto the names (most expendable first), every name kept.
    virtual std::vector<std::string> ActivationDiscardCandidates(
        const GameState& s, const CardDefinition& src_def, const std::vector<std::string>& names) const;
    // SacOutletVictimCandidates -- the VICTIM axis of a discard-cost sac outlet (Falkenrath Pit
    // Fighter). `reps` = one battlefield index per identity class of legal victims (the engine's sound
    // fold). Same contract as above: order, and restrict only with a measurement. Default: stable by
    // SacExpendabilityRank (most expendable first), every class kept.
    virtual std::vector<int> SacOutletVictimCandidates(
        const GameState& s, const Permanent& src, const std::vector<int>& reps) const;
    // PostCombatPumpDiscardFoldOptIn -- opt IN to the post-combat DISCARD-PUMP dominance fold
    // (MTG_VAMP_M2_PUMP_DISCARD_FOLD; SubsetPostCombatPumpDiscardDominated in TurnSolver.cpp). In the
    // second main a "Discard a card: <team> get +N/+N until end of turn" activation (Stromkirk Condemned)
    // whose discard is NOT cast for madness only moves a card from hand to graveyard -- combat is over, so
    // the pump reaches nothing -- and the same plan without it keeps the card. The ENGINE proves the
    // hand-size half (hellbent upkeep readers, the cleanup's maximum hand size, draws); the DECK must vouch
    // for the rest, which is why this is an opt-in and not a default: (a) nothing in the list reads a
    // creature's power or toughness after combat, and (b) nothing reads the graveyard or the act of
    // discarding except the cards the engine exempts by itself (a graveyard-landfall watcher -- Bloodghast
    // -- and a madness CAST). A deck holding flashback / delve / threshold / a "whenever you discard"
    // trigger must not opt in. Default false -> the fold never engages (byte-identical).
    virtual bool PostCombatPumpDiscardFoldOptIn() const { return false; }
    // PostCombatCannotKillOptIn -- opt IN to MTG_KO_M2_NO_REACH (TurnSolver.cpp, beside MTG_LEAF_KILL_ONLY).
    // On the turn a horizon rollout's cutoff ends, only a THIS-TURN kill can change the rollout's answer
    // (LeafKillOnlyOn), so the searched second main there -- under every candidate's evaluation and after the
    // pick -- exists only to find a post-combat kill. The DECK vouches that it has none: no card it can cast,
    // activate or trigger after combat makes an opponent lose (no damage, drain, life loss, "life total
    // becomes 0", poison, opponent mill or alternate win; no extra combat). With the opt-in that m2 is not
    // searched there at all (an empty plan, which kills nobody either). Default false -> never engages.
    virtual bool PostCombatCannotKillOptIn() const { return false; }

    // ---- Vampires A1 (2026-10-18): MADNESS -------------------------------------------------------
    // MadnessCastDefault -- the madness cast-or-decline taken WITHOUT a searched pin. Reached only
    // where no search branch exists: beyond the search horizon (the playout's trailing pass, the
    // depth-0 runner), at the CLEANUP step (no plan axis -- see below), as the human chooser's
    // preselect, and at a resolving discard effect no current deck pairs with a madness card. Inside
    // the search window every outlet discard carries an explicit pin (Action::madness_choice), and an
    // unpinned in-window event is COUNTED (g_madness_unpinned_in_window) and must read 0.
    // `opts` = the payable options (MadnessOptionsNow, never empty here), cheapest cost first, arm 0
    // (every free convoke body) first within a cost. Returns an index into `opts`, or -1 = decline.
    // DEFAULT: cast option 0. At CLEANUP this is a sound weak-dominance fold, PROVISIONAL pending the
    // USER (ledger question 4; design_A1 §3.3): cleanup mana has no other use (no end-step window, the
    // pool empties at the step boundary), convoke taps cost nothing (the bodies untap next turn, the
    // passive opponent never attacks), the hand is the same either way (the card left it in both
    // branches), and the cast creature is on the battlefield untapped-next-turn instead of in the
    // graveyard. A deck with GRAVEYARD payoffs (flashback, delve, threshold, a graveyard-landfall
    // return such as Bloodghast) must override it -- VampiresProvider does, for Bloodghast.
    virtual int MadnessCastDefault(const GameState& s, int controller, const CardDefinition& def,
                                   const std::vector<MadnessOption>& opts, MadnessWindow w) const;
    // P18: MadnessBurnTargetDefault -- the TARGET of an UNPINNED madness cast of a fixed targeted burn instant
    // (Fiery Temper), in the fixed-burn stable-id encoding (0 = the opponent, -1 = us, > 0 = a permanent's m_number).
    // Reached exactly where MadnessCastDefault is (beyond the horizon, the depth-0 runner, the cleanup, the human
    // chooser's preselect); inside the window the outlet Action's madness fan carries the target. DEFAULT: the
    // opponent's face (in goldfish the one candidate the fan ever offers, so the default IS the searched answer there).
    virtual int MadnessBurnTargetDefault(const GameState& /*s*/, int /*controller*/, const CardDefinition& /*def*/) const
    { return 0; }
    // P18: MonumentModeDefault -- MONUMENT TO ENDURANCE's mode for an UNPINNED discard trigger (beyond the horizon, the
    // depth-0 runner, the cleanup discard, the human chooser's preselect). `remaining` = the modes not yet chosen this
    // turn by THIS Monument (bit 0 draw, bit 1 Treasure, bit 2 drain; never 0 here), `drain_lethal` = the drain alone
    // kills now. Returns the bit index (0 / 1 / 2). Inside the window every discard-bearing Action of the Madness
    // list carries the mode pin (TapDiscardPin::mon); an unpinned in-window trigger is counted
    // (g_monument_unpinned_in_window) and must read 0 except at the cleanup (a disclosed gap, USER question).
    // DEFAULT ORDER (the playout policy only): drain when lethal, else draw, else Treasure, else drain.
    // P18: TapDiscardTargetCandidates -- the provider may ORDER and RESTRICT (never collapse to one it did not branch
    // on) the targets of a "{cost}, {T}, Discard a card: <effect>" ability (Jaya Ballard, Task Mage). `targets` = the
    // rules-legal set (0 = the opponent, -1 = us, > 0 = a permanent's m_number) after the engine's existing provider
    // gate (PrunesOwnFixedBurnTargets drops our own face / permanents from a damage ability exactly as from a fixed
    // burn spell). Never consulted in human play or under MTG_UNPRUNE=fixedburntarget. DEFAULT: unchanged.
    virtual void TapDiscardTargetCandidates(const GameState& /*s*/, int /*controller*/, const std::string& /*effect*/,
                                            std::vector<int>& /*targets*/) const {}
    virtual int MonumentModeDefault(const GameState& /*s*/, int /*controller*/, int remaining, bool drain_lethal) const
    {
        if (drain_lethal && (remaining & 4) != 0) { return 2; }
        if ((remaining & 1) != 0) { return 0; }
        if ((remaining & 2) != 0) { return 1; }
        return 2;
    }

    // EtbDestroyVictimClass -- Terastodon's own-permanent victim ORDER class for `q` (lower = eaten
    // first, -1 = not a victim). Shared by the resolution loop, the emission's K cap and the K
    // projection, so the searched K can never exceed what resolution destroys. Default = the
    // USER's 2026-08-20 order (Forests, other lands, rocks, other noncreatures, the reveal engine).
    virtual int EtbDestroyVictimClass(const GameState& s, int controller, const Permanent& q) const;

    // TERASTODON'S OPPOSING TARGETS (duel, 2026-12-20; SpellEffects.h TeraOppPin / ResolveTerastodonMixed). In a duel
    // (SearchesOpposingEtbTargets) the search fans every (opposing target set, own count K) with at most three targets
    // in all (TurnSolver's Terastodon post-pass). The provider owns the ordering and any loss of choices:
    //   EtbDestroyOpposingOrder -- ORDER the opposing target classes (battlefield indices of each class's first member;
    //     reorder in place, never add or drop). A binding budget tries the front first. Default: engine order.
    //   EtbDestroyOpposingPick -- the UNPINNED entry's opposing targets (a put: Natural Order, Call of the Wild,
    //     Turntimber; a rollout leaf beyond the horizon): card numbers into `out`. Default: none (= the goldfish rule,
    //     own permanents only). The duel provider takes clearly valuable opposing targets when no search is available.
    //   EtbDestroyMenuPrune -- the USER's "is each target worth more or less than an Elephant" verdict (2026-12-20;
    //     DuelBase, default-on MTG_DUEL_TERA_PRUNE). Fill `verdict` parallel to `opp_reps` (+1 clearly worth hitting,
    //     0 uncertain, -1 clearly not) and the own count range [own_kmin, own_kmax]; false keeps the full menu.
    //     EtbDestroyMenuSelect interprets that verdict and may restrict/order the complete legal menu. TurnSolver
    //     never chooses among distinct legal target sets itself.
    virtual void EtbDestroyOpposingOrder(const GameState&, int /*controller*/, std::vector<int>& /*reps*/) const {}
    virtual void EtbDestroyOpposingPick(const GameState&, int /*controller*/, const CardDefinition&,
                                        std::vector<int>& /*out*/) const {}
    virtual bool EtbDestroyMenuPrune(const GameState&, int /*controller*/, const CardDefinition&,
                                     const std::vector<int>& /*opp_reps*/, std::vector<int>& /*verdict*/,
                                     int& /*own_kmin*/, int& /*own_kmax*/) const { return false; }
    struct EtbDestroyMenuOption
    {
        std::vector<int> opposing_classes;   // indices in the ordered opposing class list
        int own_k = 0;
    };
    // The provider may return indices into the complete legal menu to RESTRICT and ORDER it.
    // Empty means keep the full menu. TurnSolver checks that every returned index was offered.
    virtual std::vector<std::size_t> EtbDestroyMenuSelect(
        const GameState&, int /*controller*/, const CardDefinition&,
        const std::vector<std::vector<int>>& /*opp_classes*/, const std::vector<int>& /*verdict*/,
        int /*own_kmin*/, int /*own_kmax*/, int /*own_cap*/,
        const std::vector<EtbDestroyMenuOption>& /*options*/) const { return {}; }
    // Provider-owned maximum retained searched choices; zero keeps the full legal menu.
    virtual std::size_t EtbDestroyMenuLimit() const { return 0; }

    // TopDispositionPick -- the autonomous scry / surveil / reorder disposition of the looked-at
    // cards (keep_decision: Reorder only, -1 heuristic, 0 forced shuffle, 1 forced keep). It is
    // candidate 0 of every searched top-disposition fan, so the engine's four call sites and the
    // claude-play default all read it here. Default = HeuristicTopDisposition's original rule.
    virtual TopDisposition TopDispositionPick(const GameState& s, const std::vector<Card>& looked,
                                              LookKind kind, int keep_decision) const;

    // OffersTuckRemovalCast -- whether the AUTONOMOUS search may cast a tuck removal (Unexpectedly
    // Absent) at all; `self_target` = the no-opponent-creature form aimed at our own permanent.
    // DEFAULT false, a provider PRUNE (USER doctrine 2026-08-14: "Unexpectedly Absent we can just
    // not cast for now" -- removing a passive spawn has near-zero clock value). Human play and
    // MTG_UNPRUNE=uacast always see the cast.
    // P5: an AFTERMATH card's tuck half (Commit // Memory's Commit) is offered: its goldfish purpose is the route into
    // the graveyard that unlocks the aftermath half (Memory), not the tuck's clock value, so the doctrine's premise
    // does not hold for it. Every existing tuck card has no aftermath face -> unchanged.
    virtual bool OffersTuckRemovalCast(const GameState& s, const CardDefinition& def,
                                       bool self_target) const
    {
        (void)s; (void)self_target;
        return !def.params.aftermath_face_name.empty();
    }

    // OffersRemovalCast -- whether the AUTONOMOUS search enumerates a controller-search creature
    // removal (Path to Exile, land_search_for_removal_controller) aimed at one of OUR creatures
    // (`self_target`: the exile fetches US a tapped basic -- one variant per own-creature class) or at
    // an OPPONENT's (their search is a no-op). A provider RESTRICTION only: the search still branches
    // over every variant offered. DEFAULT true for both. Human play never asks (one cast, the board
    // click picks); MTG_UNPRUNE=uacast / MTG_UNPRUNED re-open a refused opponent target.
    virtual bool OffersRemovalCast(const GameState& s, const CardDefinition& def, bool self_target) const
    {
        (void)s; (void)def; (void)self_target;
        return true;
    }

    // Search target for a spell-return effect (Sink into Stupor). Generic search is lossless;
    // a deck provider may omit this branch. Human play always sees every legal stack spell.
    virtual bool OffersSpellBounceTarget(const GameState& s, const CardDefinition& def) const
    { (void)s; (void)def; return true; }

    // Kicked Tide Shaper's land targets. Zero represents the legal kicked cast when
    // no land can be targeted (its ETB target trigger cannot be put on the stack). Generic
    // search includes every LEGAL target land (shroud; an opponent's hexproof -- WP1); deck
    // providers may narrow the autonomous set. Defined in DecisionProviders.cpp.
    virtual std::vector<int> KickedIslandizeTargets(const GameState& s, int controller) const;

    // OffersLifegainOpponentTarget -- whether the AUTONOMOUS search enumerates the OPPONENT-target
    // variant of a "target player gains N life" spell (CardParams::cast_lifegain_target_player:
    // Heroes' Reunion, Rest for the Weary). The engine treats the target as a real two-way choice --
    // Action::player_target, one cast variant per admitted player, resolved identically in both worlds
    // by ApplyCastLifegain -- and this hook only RESTRICTS that set: the self variant is always
    // emitted, the opponent variant only when this returns true (or under MTG_UNPRUNED).
    //
    // DEFAULT false: a provider PRUNE, inherited by GenericProvider and every deck provider (USER
    // 2026-10-22: "allow either and heuristically prune the target to be yourself"). WHY it is safe
    // in the goldfish: targeting ourselves is WEAKLY DOMINANT here. The opponent's life is the clock,
    // so giving it life only delays our own kill, while our gain is either neutral or feeds a
    // lifegain watcher (Ageless Entity, Nykthos Paragon, Accomplished Alchemist's mana); and no shipped
    // list holds anything that rewards an OPPONENT gaining life. IT STOPS BEING DOMINANT the day a list
    // pairs one of these cards with an opponent-lifegain payoff: a Tainted Remedy / Plague Drone flip
    // (RemedyActive -- OpponentGainsLife turns the gain into a LOSS, i.e. 7 damage), or a "whenever an
    // opponent gains life" watcher. A provider for such a deck overrides this to admit the opponent
    // (e.g. when RemedyActiveOrInHand), so the search weighs both; the default would silently hide
    // that line. Human play never asks: the human is offered both players at resolution (the
    // `target` decision in ApplyCastLifegain), the Path to Exile shape.
    virtual bool OffersLifegainOpponentTarget(const GameState& s, const CardDefinition& def) const
    {
        (void)s; (void)def;
        return false;
    }

    // P20: OffersDiscardSelfTarget -- whether the AUTONOMOUS search enumerates the SELF-target variant of a "target
    // player discards" spell (CardParams::discard_target_player: Hymn to Tourach, Mind Twist, Thoughtseize, Inquisition
    // of Kozilek). The engine treats the target as a real two-way choice (Action::player_target, resolved identically in
    // both worlds by oppdiscard::ResolveTargetedDiscard); this hook only RESTRICTS it: the opponent variant is always
    // emitted, the self variant only when this returns true (or under MTG_UNPRUNED).
    // DEFAULT: a provider PRUNE of the self target, EXCEPT where its premise fails. The premise ("discarding OUR OWN
    // cards is weakly dominated by not casting") holds for a hand with no card that profits from its own discard; it is
    // FALSE when the caster's hand holds a MADNESS card this spell could make it discard (P26 / E57, Esper Curse Control:
    // a self-Thoughtseize pitching Curse of Fool's Wisdom casts the 6-drop for {B} + {3}{B}). So the self target is
    // admitted exactly then: a card in the caster's hand (staged cards excluded) with a madness cost that passes the
    // spell's own pick filter -- reveal-and-choose: nonland if it says so, mana value <= its cap (Inquisition: 3, so
    // never Fool's Wisdom); a random / whole-hand discard: any madness card. Completeness (it ADDS lines, removes none),
    // so not a USER prune question; byte-identical for every list without a madness card next to a targeted discard
    // (Swamps, Crucible, Reduce Cost Sorceries hold none). A deck with another self-discard payoff (a discard watcher,
    // Curator of Mysteries) overrides this. Human play never asks: the human is offered both players at resolution (the
    // `target` decision), default the opponent.
    virtual bool OffersDiscardSelfTarget(const GameState& s, const CardDefinition& def) const
    {
        const CardParams& sp = def.params;
        const int me = s.active_player_index;
        if (me < 0 || me >= static_cast<int>(s.players.size())) { return false; }
        for (const Card& c : s.players[static_cast<std::size_t>(me)].hand)
        {
            if (c.m_is_staged) { continue; }
            const CardDefinition* hd = CardDatabase::Instance().LookupCached(c);
            if (hd == nullptr || !hd->params.madness_cost.has_value()) { continue; }
            if (sp.reveal_hand_choose_discard)
            {
                if (sp.reveal_hand_choose_nonland && hd->card.IsLand()) { continue; }
                if (sp.reveal_hand_choose_max_mv >= 0 && hd->card.m_mana_cost.ManaValue() > sp.reveal_hand_choose_max_mv)
                { continue; }
            }
            return true;
        }
        return false;
    }
    // OffersEdictSelfTarget -- whether the AUTONOMOUS search enumerates the SELF target of a "target player sacrifices"
    // effect: the spell (CardParams::target_player_sacrifices_creature: Consuming Vapors, resolved identically in both
    // worlds by ResolveTargetPlayerSacrificesCreatures, Action::player_target) and Liliana of the Veil's loyalty -2
    // ("target player sacrifices a creature") / -6 (the piles; Action::enchant_target 0 = the opponent,
    // kAbilitySelfTarget = us, the self variants carrying our searched victim / pile). This hook only RESTRICTS it: the
    // opponent target is always offered, the self target only when this returns true (or under MTG_UNPRUNED; human play
    // always offers both). The SAME answer gates Vapors' rebound upkeep menu.
    // DEFAULT: the prune is ON (USER RULING 2026-12-28: "I don't think we need to target outselves in any of those
    // decks, so we probably should prune them."; it replaced int11 parent decision (a), offered). MTG_EDICT_SELF_PRUNE=0
    // re-offers the self target. With the prune on (out of line,
    // DecisionProviders.cpp) the self target is still admitted where the prune's premise ("sacrificing our own creature
    // is dominated by not doing it") fails -- (a) the spell gains life from the victim's toughness and our own life can
    // lose the game (GameState::own_death_live), or (b) one of our creatures has a death payoff (SelfSacHasDeathPayoff).
    // USER-owned (8R-L1 / DLD-5: answered 2026-12-28, prune). A provider may still override.
    virtual bool OffersEdictSelfTarget(const GameState& s, const CardDefinition& def) const;
    // The rebound menu rank taken where no searched pin covers the arrival (beyond the horizon only: the playout, the d0
    // runner). 0 = cast it at the opponent (ReboundMenu's front); the menu's last entry is DECLINE.
    virtual int ReboundDefaultRank(const GameState& s, const CardDefinition& def) const { (void)s; (void)def; return 0; }
    // P20: OrderHandDiscardPicks -- the ORDER of the searched pick of a reveal-and-choose discard (Thoughtseize,
    // Inquisition of Kozilek): `names` holds every distinct eligible card name in `target`'s hand, and the search
    // branches over ALL of them (one cast variant each). This hook may only reorder (a binding budget and the playout
    // beyond the horizon spend on the front; a pick that left the hand before resolution falls back to the front).
    // Default: highest printed mana value first, ties by name (deterministic). Must not add or remove names.
    virtual void OrderHandDiscardPicks(const GameState& s, int target, const CardDefinition& def,
                                       std::vector<std::string>& names) const
    {
        (void)s; (void)target; (void)def;
        auto mv = [](const std::string& n)
        {
            const CardDefinition* d = CardDatabase::Instance().Lookup(n);
            return d != nullptr ? d->card.m_mana_cost.ManaValue() : 0;
        };
        std::stable_sort(names.begin(), names.end(), [&mv](const std::string& a, const std::string& b)
        {
            const int ma = mv(a), mb = mv(b);
            if (ma != mb) { return ma > mb; }
            return a < b;
        });
    }

    // OffersExtraTurnOpponentTarget -- whether the AUTONOMOUS search enumerates the OPPONENT-target
    // variant of a "target player takes an extra turn after this one" spell (extra_turns_on_resolve
    // with targeting Player: Time Warp, Walk the Aeons). The engine offers both recipients
    // (Action::player_target, CollectActions' target-player extra-turn pass); this hook only
    // RESTRICTS that set -- the self cast is always emitted. DEFAULT true (both searched). The
    // Extra Turns provider prunes the opponent copy (USER 2026-11-18); see its override for the
    // line that removes. Human play never asks this hook (the target is picked at the cast), and
    // MTG_UNPRUNED / MTG_UNPRUNE=extraturntarget re-open it.
    virtual bool OffersExtraTurnOpponentTarget(const GameState& s, const CardDefinition& def) const
    {
        (void)s; (void)def;
        return true;
    }

    // OffersJitteNonCombatModes -- whether the AUTONOMOUS search enumerates an equipment's
    // non-combat charge modes (Umezawa's Jitte -1/-1, gain 2). DEFAULT false, a provider PRUNE (USER
    // doctrine 2026-08-14: "always use it for +2/+2 ... no reason to use any other mode in
    // goldfishing"); combat's +2/+2 spend (JitteSpendCount) is then the only outlet. Human play and
    // MTG_UNPRUNE=jittemode open both modes.
    virtual bool OffersJitteNonCombatModes(const GameState& s) const
    {
        (void)s;
        return false;
    }

    // OffersJitteGainMode -- the "you gain 2 life" mode ALONE (not -1/-1, not the main-phase pump),
    // for a deck whose life total is itself a resource (Martyr Lifegain: Serra Ascendant is +5/+5 at
    // 30 life, so two counters of gain can be worth five damage). DEFAULT false: the 2026-08-14 USER
    // doctrine above stands for every deck that does not override this.
    virtual bool OffersJitteGainMode(const GameState& s) const
    {
        (void)s;
        return false;
    }

    // RedirectPumpOntoRemovalTarget -- Anti-Lifegain pump-then-Swords: just before a lifegain-equals-
    // power removal (Swords to Plowshares) exiles opponent creature `target_bi`, fire a free-alt
    // Invigorate from hand onto THAT creature (the exile's life loss grows by the pump) instead of
    // leaving it for the safe-alt pass to pump an own attacker. `pump_def` is the hand card. DEFAULT
    // true: weakly dominant -- equal when the own creature could swing, strictly better when it
    // cannot (docs/design/antilifegain-swords-targeting.md). A provider decision, not an engine rule
    // (USER HARD RULE 2026-09-30). Test: test_swords_redirect.cpp.
    virtual bool RedirectPumpOntoRemovalTarget(const GameState& s, int controller, int target_bi,
                                               const CardDefinition& pump_def) const
    {
        (void)s; (void)controller; (void)target_bi; (void)pump_def;
        return true;
    }

    // PaysOptionalEtbCounter -- "you may pay {cost}; if you do, put +1/+1 counter(s) on it" (Emiel the
    // Blessed's other_creature_etb_counter_cost). The ENGINE does not decide an optional payment:
    // it asks the provider (USER HARD RULE 2026-09-30, docs/design/no-greedy-in-search-window.md --
    // the engine is heuristic-free, heuristics live in the provider and only restrict options).
    // Consulted only when no caller has installed its own payer (EtbOptionalPayerScope -- the
    // EDF blink loop owns the decision inside its combo, including the last-pass pump). DEFAULT
    // true = the pre-2026-09-30 pay-when-affordable behaviour for any deck that has not decided.
    virtual bool PaysOptionalEtbCounter(const GameState& s, int controller) const
    {
        (void)s; (void)controller;
        return true;
    }

    // PaysEtbCounterOnFlicker -- may an ETB that a FLICKER caused (ApplyBlink: exile, then return)
    // pay the optional counter at all? false installs a declining payer around the returned
    // creature's ETB watchers, which outranks the searched pin (Plan::etbcounter_choice) and every
    // caller-owned payer, so the search never branches on it. DEFAULT true = unchanged.
    virtual bool PaysEtbCounterOnFlicker(const GameState& s, int controller) const
    {
        (void)s; (void)controller;
        return true;
    }

    // SearchesOptionalEtbCounter -- does the search offer the OPPOSITE of PaysOptionalEtbCounter as
    // a variant of every base plan that can trigger the counter (TurnSolver's etb-counter axis)?
    // false = the provider's answer is the only option (a one-option prune). DEFAULT true.
    virtual bool SearchesOptionalEtbCounter(const GameState& s) const
    {
        (void)s;
        return true;
    }

    // LookTopLandToBattlefield -- Risen Reef's "If it's a land card, you MAY put it onto the
    // battlefield tapped. If you don't ..., put it into your hand." (CardParams::
    // enters_look_top_land_or_hand; core/SpellEffects.h LOOK-TOP WATCHERS). The DEFAULT ONLY: the
    // choice is a searched pin (Plan::look_top_pins) in every searched apply, the human answers it in
    // the viewer, and this answer is what the unpinned resolutions take (the horizon playout, the d0
    // runner, a decision past the plan's pin list). NEITHER answer dominates -- battlefield is a
    // landfall now and an untapped land next turn; hand keeps the land drop's landfall and, with the
    // drop still unused and no other land in hand, an UNTAPPED land this turn -- so the default is
    // that one rule: hand exactly when this turn's drop is unused, no land is in hand, and the land
    // would enter untapped when played (no enters-tapped / Karoo clause); otherwise battlefield.
    virtual bool LookTopLandToBattlefield(const GameState& s, int controller,
                                          const CardDefinition& land) const
    {
        const Player& p = s.players[static_cast<std::size_t>(controller)];
        if (p.lands_played_this_turn >= p.LandDropsAvailable()) { return true; }
        if (land.params.enters_tapped || land.params.etb_bounce_land) { return true; }
        for (const Card& h : p.hand)
        {
            if (h.m_is_staged) { continue; }
            const CardDefinition* hd = CardDatabase::Instance().LookupCached(h);
            if ((hd != nullptr ? hd->card : h).IsLand()) { return true; }
        }
        return false;
    }

    // LookTopTriggersBeforeTopTutor -- the CR 603.3b ORDER of an entrant's own top-of-library tutor
    // (Flamekin Harbinger: "search your library for an Elemental card, reveal it, then shuffle and put
    // that card on top") against the `n` look-top triggers (Risen Reef) the same entry raised: how many
    // of the look-tops resolve BEFORE the tutor (0..n). The DEFAULT ONLY -- searched as an ORDER entry
    // of Plan::look_top_pins, asked of the human in the viewer. Default n-1: the existing tops are
    // taken first and the LAST look-top takes the tutored card into hand -- every card the entry can
    // reach arrives now, and the tutor's pick is not left on top for a later draw. Neither extreme
    // dominates in general (all-first leaves the pick on top as next turn's draw; tutor-first reaches
    // one card fewer), which is why it is searched.
    virtual int LookTopTriggersBeforeTopTutor(const GameState& s, int controller, int n) const
    {
        (void)s; (void)controller;
        return n > 0 ? n - 1 : 0;
    }

    // HoldFuelWhileComboing -- "once you are going off, don't play any fuel; just cycle everything"
    // (USER, 2026-09-05, on Fluctuator). While the combo is live, every card in hand is AMMUNITION,
    // not a resource: cycling is 1-for-1 (it draws a replacement AND pings), a cast is 1-for-0, and
    // a land drop is 1-for-0 too. So spending either permanently shortens the kill chain by exactly
    // one ping, which is the difference between winning this turn and next.
    //
    // Returns true only while the deck is ACTUALLY going off -- the user's own exceptions are the
    // negation: not yet enough cards in the library to finish, or the threat is not on the
    // battlefield yet. In those states deploying is allowed again, because the chain cannot close
    // and the hand IS a resource.
    //
    // This is a REORDERING, not a prune, and deliberately so (USER's standing bar: "I'm fine with
    // needing to address budget problems with heuristics. I'm not fine with greedy deleting those
    // options"). It only reorders plans ALREADY TIED on wins_this_turn and value, so a plan whose
    // cast or land actually wins the turn scores strictly higher and still wins on value. Nothing is
    // made unreachable; the deploy plans stay in the list at a lower rank.
    //
    // Why it matters where it does: continuation lists at a dig breakpoint are HEURISTICALLY RANKED
    // and bp_choice indexes rank k, with W=2 taking the top two -- measured mean 6.35 / max 36 per
    // breakpoint, 72.3% of continuations unreachable at that width. So the rank of "cast nothing,
    // keep cycling" decides whether the winning line is reachable within budget at all.
    //
    // DEFAULT false -> every other deck byte-identical.
    virtual bool HoldFuelWhileComboing(const GameState& s, int controller) const
    {
        (void)s; (void)controller;
        return false;
    }

    // ForcedEarlyLandName -- collapse the EARLY land-choice branch to one named land. Returns the land
    // NAME to play unconditionally this turn (when it is in hand), or "" to let the search fan out over
    // every distinct land as usual.
    //
    // This is a PRUNE, and it is deliberate. EnumeratePlansWithLand emits one plan group per distinct
    // land name in hand, so a hand holding two different lands doubles the candidate set on EVERY turn
    // until one of them is played -- and under a fixed ms budget that breadth is paid for out of the
    // spell decisions. Measured on Goblins: leaving a singleton Cavern of Souls in hand instead of
    // playing it costs +18% interior nodes (gi28) and +97% (gi166) on games whose win turn is
    // unchanged. Forcing the opening land removes that fan-out for turns 1..2, where the land choice is
    // least interesting (the deck wants its unrestricted coloured source down early regardless).
    //
    // Honoured at the single enumeration choke point, so the search and the rollout prune identically.
    // DEFAULT "" -> no prune, every deck byte-identical; only an archetype provider opts in.
    virtual std::string ForcedEarlyLandName(const GameState& s, int controller) const
    { (void)s; (void)controller; return {}; }

    // Opening-land tie order only: let a deck opt into the shared proof that
    // an untapped first land cannot spend its mana, so a tapped first land can
    // be developed now. The search still sees every legal land choice.
    virtual bool PreferIdleTappedFirstOpeningLand(const GameState& s) const
    { (void)s; return false; }

    // HoldDeferredDropForLethal -- after a deferred Treasure Hunt (DrawUntilNonland) resolves, HOLD the
    // still-open land drop entirely rather than developing it, because the lands now in hand are the marginal
    // Land's Edge ammunition for a lethal THIS turn. Generically the engine plays the deferred drop
    // (play_drawn_flood_keep_land), but with Land's Edge in play a land in HAND is worth `rate` damage this
    // turn; playing it as the drop removes it from the ammo pool and can drop the count below lethal -- and
    // the fire-count heuristic (LandsEdgeHeuristicFireCount) then HOLDS the rest, slipping the kill a full
    // turn (the s1 gi0 T4-vs-T3 shortfall: 10 lands in hand -> play one -> 9 -> no-longer-lethal -> hold ->
    // win T4 instead of T3). Return true only when the hand is ALREADY lethal ammo and developing the drop
    // would push it BELOW lethal (the marginal case), so the subsequent auto-fire discards them all for the
    // kill. DEFAULT false -> every other deck (and every non-marginal TH turn) develops the drop
    // byte-identically. The engine keeps the land-play MECHANISM and the open-drop precondition; only this
    // hold decision is provider-owned.
    virtual bool HoldDeferredDropForLethal(const GameState& s, int controller) const { return false; }

    // HoldDeferredDropForFurtherDig -- after a deferred Treasure Hunt (DrawUntilNonland) resolves with the
    // drop still open and NO flood-keep land revealed (PostDrawKeepLandName returned ""), HOLD the drop
    // instead of developing it when ANOTHER dig is affordable this turn. The generic fallback develops the
    // best normal land immediately (gi=881: an undeveloped drop meant a drawn land was discarded) -- correct
    // for a turn with ONE dig, wrong for a turn with more digs to come: the drop is the ONLY way to play a
    // Reliquary Tower, so spending it after dig 1 means a Reliquary revealed by dig 2 cannot be played and
    // the whole flood is discarded at cleanup (the s2 gi1 T4-vs-T5 shortfall). Holding costs nothing
    // structural: this same step runs again after the next dig and develops then if no keep land shows up.
    // Return true only when the hand is ALREADY flooding, no no-max-hand-size land is in play, and another
    // dig is payable from mana available WITHOUT the held land (so holding cannot starve the dig it is
    // waiting for). DEFAULT false -> every other deck develops byte-identically. The engine keeps the
    // open-drop precondition and the land-play mechanism; only the hold is here.
    virtual bool HoldDeferredDropForFurtherDig(const GameState& s, int controller) const { return false; }

    // NcLandDropTempoBonus -- NON-CLAIRVOYANT search tempo bonus (avg win-turns) for MAKING a land drop this
    // turn. The reshuffle-averaged NC search (TurnSolver::ReshuffleAvgChoosePlan) is mana-OPTIMISTIC: it
    // shuffles the true library away, so its mean future has normal land density and it undervalues a land
    // drop as screw-insurance -- it will DEFER the drop (a fetch-crack costs 1 life) and durdle in a
    // genuinely land-light game. This bonus prices developing mana back: it is subtracted from the averaged
    // win-turn of any land-drop plan before the min is taken, so it breaks decisions the objective considers
    // close WITHOUT overriding a real win-turn difference larger than the bonus. DEFAULT 0.0 -> inert (only
    // used inside the experimental MTG_NC_SEARCH path anyway). GenericProvider supplies the SAFE conservative
    // rule (small bonus, only while still building the mana base, and never when PreferHoldLandDrop wants to
    // bank/hold); archetypes that specifically benefit (mana- hungry, no land-as-resource mechanic) override
    // to be more aggressive. Land-pitch decks (Land's Edge / Seismic Assault) are protected by the mana-base
    // gate + PreferHoldLandDrop.
    virtual double NcLandDropTempoBonus(const GameState& s, int controller) const { (void)s; (void)controller; return 0.0; }

    // UseLethalShortCircuit -- opt IN to the board-lethal search short-circuit (Solve + EnumeratePlans):
    // when the current board's attack-all damage already kills the opponent this turn, skip the cast-subset
    // odometer and just attack. WIN-TURN-INVARIANT (winning this turn is the min win-turn), but it changes
    // WHICH winning plan is chosen -> the play log / digest differs. DEFAULT false so every deck's play stays
    // byte-identical; a provider opts in when the modest rollout speedup is worth re-accepting ITS play
    // digest (GoblinsProvider). Off-switch MTG_NO_LETHAL_CUT disables it even where opted in.
    virtual bool UseLethalShortCircuit() const { return false; }

    // DeferSacOutletPreCombat -- should a Goblin-style creature-sac OUTLET (Siege-Gang / Pashalik value
    // sacs, Skirk Prospector's sac-for-mana) be DROPPED from the PRE-COMBAT action enumeration and left
    // to the second (post-combat) main? Vs the passive goldfish opponent a VALUE sac is >= as good AFTER
    // attacking (you keep the attack), so deferring the value outlets is near-lossless while removing
    // them from the O(2^candidates) pre-combat cast-subset explosion on a wide Goblin board. Skirk's MANA
    // outlet is gated, not blanket-deferred: its pre-combat float only buys tempo the second main can't
    // recover when it funds a SAME-TURN attacker (needs haste), so the Goblins provider keeps it pre-combat
    // only when a Goblin haste lord is in play or castable from hand. `is_mana_outlet` distinguishes the two.
    // DEFAULT false -> every non-Goblins deck enumerates sac outlets pre-combat byte-identically. NOT pure
    // (defaulted) so no other provider needs to implement it. Measured quality-neutral (Goblins d3/400-game
    // 4.4375->4.4350) + 2.5-4.6x faster on the Skirk-amplified rollout outliers. See analysis-goblins.md.
    virtual bool DeferSacOutletPreCombat(const GameState& s, const Permanent& src,
                                         bool is_mana_outlet) const
    { (void)s; (void)src; (void)is_mana_outlet; return false; }

    // FodderSacUseful -- should the CANONICAL single-victim fodder sac of this outlet be offered
    // at all? Only consulted for the generic K=1 action (the persist-loop variants, lethal-K
    // damage bursts and growth bursts are emitted separately and are NOT gated here), so a
    // provider can drop pure fodder sacs without touching any loop or kill line. DEFAULT true ->
    // byte-identical everywhere. MeliraPodProvider implements the USER's 2026-09-05 rule:
    // "there is essentially nothing you want to sacrifice to carrion feeder until the combo is
    // active ... the only exception would be if the sacrifice gives us lethal" -- a
    // self-payload-only outlet (Feeder's counter, Bloodthrone's EOT pump) trades a real body
    // (future Pod fuel, a convoke tap) for a stat point that matters only mid-kill.
    virtual bool FodderSacUseful(const GameState& s, const Permanent& src,
                                 const CardDefinition& sd) const
    { (void)s; (void)src; (void)sd; return true; }

    // PayEchoToKeep -- when an echo obligation comes due and the cost is AFFORDABLE, PAY (keep the body,
    // return true) or DECLINE (sacrifice it, return false)? The engine owns the affordability gate and the
    // sacrifice/OnCreatureDies mechanism; only this pay-vs-decline JUDGEMENT is provider-owned so the
    // executor (AIEngine) and the rollout (TurnSolver) share ONE decision function -> lockstep by
    // construction. DEFAULT reproduces the historical fixed heuristic verbatim: a self-replacing body
    // (dies_watch_includes_self + a death token, e.g. Mogg War Marshal) DECLINES (the death token replaces
    // it, saving the mana); every other echo creature (Stingscourger) PAYS. So every deck is byte-identical
    // until a provider overrides -- GoblinsProvider adds the lethal/no-gas keep exceptions for Mogg.
    virtual bool PayEchoToKeep(const GameState& s, const Permanent& p) const
    {
        (void)s;
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (!d) { return true; }
        const CardParams& ep = d->params;
        const bool self_token = ep.dies_watch_includes_self && ep.dies_trigger_creates_tokens > 0;
        return !self_token;
    }

    // ActivateRevealTopAtUpkeep -- the upkeep Call of the Wild window is OPEN (the engine has
    // already checked legality, the intentionality gate and affordability via
    // UpkeepRevealTopCandidate + the mana API); should we spend the mana NOW, before the draw?
    // Provider-owned for the same reason PayEchoToKeep is: the executor and the rollout must share
    // ONE decision function or the search scores an upkeep the executor will not play.
    //
    // DEFAULT YES. The gate has already established that the stacked body costs more than the
    // activation, which is the whole trade, and the alternative is strictly worse: decline and the
    // draw step puts that body in hand where it must be hard-cast. The cost of being wrong is
    // bounded (the mana would otherwise fund this turn's main phase), and the design doc's stated
    // default -- "activate iff a stacked-known creature is on top and the mana doesn't strand the
    // turn's plan" -- cannot consult "the turn's plan" here: the upkeep runs BEFORE plan
    // enumeration. Making that half searchable is the follow-up (a Plan axis in the
    // vial_charge_choice mold, which pins a next-upkeep answer from this turn's plan).
    virtual bool ActivateRevealTopAtUpkeep(const GameState& s, const CardDefinition& top,
                                           const CardDefinition& source) const
    {
        (void)s; (void)top; (void)source;
        return true;
    }

    // DominanceAxisDirection -- EOT dominance: which way is this resource axis monotone?
    //
    // The DEFAULT table below is the GENERIC truth -- an axis is listed monotone here only when
    // more (or fewer) of it is STRICTLY BETTER for any deck that can hold it, under goldfish rules
    // (the opponent never attacks and never blocks, so an opposing body is inert rather than a
    // threat). An axis whose direction is deck-dependent stays EqualRequired here and is declared
    // by the archetype provider that knows its deck -- that split is the USER's (2026-08-15): the
    // default provider carries what is strictly better, archetypes carry the overrides.
    //
    // The two judgement calls worth naming:
    //   * ChargeCounters is EqualRequired, NOT MoreDominates. Aether Vial's useful charge TRACKS
    //     THE CURVE (2 is ideal for a deck of 2-drops; 5 overshoots and puts nothing onto the
    //     battlefield), so it is the one counter where more is genuinely worse. Aim-for-a-value
    //     counters are never monotone.
    //   * AgeCounters is EqualRequired because cumulative upkeep is a COST generically (each
    //     counter is another upkeep payment) but FUEL for a deck built on what it pays out --
    //     Varchild's War-Riders gifts the opponent Survivors, which is exactly what a
    //     creature-giving shell wants. Deck-dependent, so it belongs to the archetype.
    virtual DomDir DominanceAxisDirection(DomAxis a) const
    {
        switch (a)
        {
            // Strictly better with MORE: each is a stored resource that only ever buys something.
            case DomAxis::StorageCounters:  return DomDir::MoreDominates;  // bigger burst
            case DomAxis::VerseCounters:    return DomDir::MoreDominates;  // Aria deals verse-count
            case DomAxis::Loyalty:          return DomDir::MoreDominates;  // more activations left
            case DomAxis::LoyaltyCounter:   return DomDir::MoreDominates;  // mirror of the above
            case DomAxis::PlusOnePlusOne:   return DomDir::MoreDominates;  // bigger creature
            // Depletion counters are the ones REMAINING (DecrementDepletionOnTap removes one per
            // tap and the land is sacrificed at zero), so more counters = more taps left.
            case DomAxis::DepletionCounter: return DomDir::MoreDominates;
            // Spore counters have exactly ONE sink (remove three -> a Saproling), no upkeep cost and
            // no aim-for-a-value shape, so unlike ChargeCounters more is never worse -- the extras
            // simply buy the next Saproling sooner. Quest counters are the same: no cap, no cost,
            // and the anthem is a >= threshold test, so more can only bring it on earlier.
            case DomAxis::SporeCounters:    return DomDir::MoreDominates;
            // MORE fade counters is never worse: more activations left, BIGGER tokens (their P/T
            // tracks the count), and a later sacrifice taking them all with it.
            case DomAxis::FadeCounters:     return DomDir::MoreDominates;
            case DomAxis::QuestCounters:    return DomDir::MoreDominates;
            // Hone counters are a pure stored pump (+1/+0 each to the equipped creature): no cap,
            // no upkeep cost, no sink to spend them at and no aim-for-a-value shape, so unlike
            // ChargeCounters more is never worse. They also sit on an UNATTACHED Equipment
            // perfectly happily, banking the bonus for a later equip, so there is no board shape
            // in which an extra one is a liability.
            case DomAxis::HoneCounters:     return DomDir::MoreDominates;
            // Oil counters (Migloz) are spent ONLY as activation costs (its pump, its vigilance grant, its
            // destroy): no upkeep, no cap, nothing reads the count but those costs and nothing rewards having fewer,
            // so a source with more oil can do everything one with less can.
            case DomAxis::OilCounters:      return DomDir::MoreDominates;
            // Strictly better with FEWER.
            case DomAxis::MinusOneMinusOne: return DomDir::FewerDominates; // smaller creature
            // Deck-dependent or non-monotone -> exact match (see the note above). PoisonCounter is
            // fail-closed for a structural reason rather than a deck one: its direction depends on
            // WHOSE it is (ours is a loss clock, an opponent's is a win con) and this per-axis table
            // cannot say "per side". Nothing in the card pool creates one today, so equality is free.
            case DomAxis::ChargeCounters:   return DomDir::EqualRequired;
            case DomAxis::AgeCounters:      return DomDir::EqualRequired;
            case DomAxis::PoisonCounter:    return DomDir::EqualRequired;
            // A Saga's lore count is NON-MONOTONE: more counters is closer to its best chapter but
            // also closer to being sacrificed, and which chapter is worth most is card-specific
            // (World War Hulk's chapter I -- a free fatty -- dwarfs II and III). Neither direction
            // dominates, so require equality. Same reasoning as AgeCounters.
            case DomAxis::LoreCounters:     return DomDir::EqualRequired;
            default:                        return DomDir::EqualRequired;
        }
    }

    // DominanceOpponentBoard -- EOT dominance: how do the OPPONENT's permanents compare? For nearly
    // every goldfish deck the axis is inert (the passive opponent gains permanents only from our own
    // effects), so equality holds trivially and the fail-closed default costs nothing. A deck that
    // GIVES the opponent permanents as fuel declares a direction instead -- creature-giving drains
    // per enemy body, so for it MORE enemy creatures dominates (USER, 2026-08-14). Undeclared ->
    // EqualRequired, the same fail-closed rule as an unknown counter.
    virtual DomDir DominanceOpponentBoard() const { return DomDir::EqualRequired; }

    // ShouldEmitUntapRitual -- emit the untap-RITUAL cast variant for an {X} untap spell (Reality Spasm)?
    // The variant floats mana for a same-turn payoff and only earns its keep with Hinata's
    // discount making the {X} free, so the solver must NOT branch on it otherwise. This is the
    // archetype GATE only -- the cost math and the ManaSourceCount stay engine-side. Was an inline
    // `HinataInPlay(state)` check in TurnSolver (audit B2); default false = byte-identical for every
    // non-Hinata deck, HinataProvider returns HinataInPlay(s).
    virtual bool ShouldEmitUntapRitual(const GameState& s) const { (void)s; return false; }

    // ModalSplitCandidates -- which splits S of a "choose N, repeats allowed" modal spell to EMIT.
    // Unite the Coalition is {2}{W}{U}{B}{R}{G} modelled as S x (2 damage to face) + (N-S) x (draw),
    // so the solver branches on all N+1 splits. They share a cost and are strictly ordered by static
    // eval, so the search rolls out six same-cost lines differing only in a damage-vs-draw trade --
    // measured as a x7 group factor and the single largest branching source on the deck. Narrowing
    // the emission is the same move that retired Ponder's variants (the #1 source at ~47%).
    // Default = every split, so every deck without an override is byte-identical.
    virtual void ModalSplitCandidates(const GameState& s, const CardDefinition& def,
                                      std::vector<int>& out) const
    {
        (void)s;
        for (int k = 0; k <= def.params.modal_choose_n; ++k) { out.push_back(k); }
    }

    // TrickTargetCandidates -- narrow a solo-target trick's enumerated creature targets (Zada/
    // Mirrorwing deck). Fills `out` with candidate card.m_numbers (battlefield creatures and/or
    // same-plan HAND creatures); leaving it EMPTY means NO narrowing -- CollectActions enumerates
    // every legal target (the search-primary default, and every deck without an override). A
    // PERFORMANCE prune (5f): the per-target variant group's size multiplies the plan odometer,
    // and a swarm board makes it the top branching driver. The narrowing provider must keep every
    // line that can matter (magnets; the best ready attacker; sick/hand bodies for haste/copy
    // payloads) and is opened back to ALL targets by MTG_UNPRUNED / MTG_UNPRUNE=tricktarget.
    virtual void TrickTargetCandidates(const GameState& s, const CardDefinition& def,
                                       std::vector<int>& out) const
    {
        (void)s; (void)def; (void)out;   // default: no narrowing
    }

    // TrickTargetsAttackersOnly -- a SOUND DOMINANCE FOLD a deck may claim for its solo-target tricks:
    // a target that cannot deal combat damage this turn (TrickRecipientCanAttackThisTurn; a same-plan
    // HAND creature only with haste) is skipped by CollectActions' unnarrowed target loops, keeping the
    // lossless equivalence fold for the rest. Sound only for a deck where (a) every trick payload is
    // until-end-of-turn COMBAT value and (b) nothing reads a non-attacker's power/toughness this turn
    // (no ferocious / power-threshold reader) -- then a pump on a non-attacker is a no-op, dominated by
    // not casting. The provider that answers true STATES both premises. Never consulted under human play
    // or MTG_UNPRUNED / MTG_UNPRUNE=tricktarget. Default false -> byte-identical.
    virtual bool TrickTargetsAttackersOnly(const GameState& s, const CardDefinition& def) const
    { (void)s; (void)def; return false; }

    // EndStepSacFaceUpDeadAfterCombat -- MORPH INT-10 (b). Once this turn's combat is over (StealCombatOver, no
    // additional combat queued), is a FACE-UP entry of `real` -- its hard cast, its face-down-and-up cast (face_down 2),
    // or turning a face-down copy of it face up -- dominated by not doing it? True only for a card that sacrifices
    // itself at the beginning of the end step (Blistering Firecat) when nothing in the deck reads it before then: it
    // cannot attack (combat is over), dies at this turn's end step, and lands in the graveyard, where it is worth at
    // most what the hand (or the face-down body) already held. The face-down cast (face_down 1) is never dropped, and
    // the opponent-end-step flip window is a separate axis (not an enumerated action). The provider that answers true
    // STATES the premises. Asked once per post-combat CollectActions (TurnSolver), never under human play or
    // MTG_UNPRUNED. Default false -> byte-identical for every other deck.
    virtual bool EndStepSacFaceUpDeadAfterCombat(const GameState& s, const CardDefinition& real) const
    { (void)s; (void)real; return false; }

    // ---- Morph INT-8 (USER rulings R7-R10, 2026-11-12): four provider RESTRICT / ORDER hooks. Each default is
    // "no opinion", so every deck that does not override them is byte-identical. Never consulted under human
    // play or MTG_UNPRUNED (the engine call sites check), so the viewer and the unpruned arm see everything.
    //
    // TrickKickModes -- which KICKER modes of a solo-target trick to emit: bit0 = unkicked, bit1 = kicked.
    // Default 3 (both; the search picks). A restriction: the provider may drop a mode, never add one.
    virtual int TrickKickModes(const GameState& s, const CardDefinition& def) const
    { (void)s; (void)def; return 3; }
    // RedirectTargetedPumpsAsGroup -- a plan's Spellskite-type redirect twins (Action::trick_redirect) are
    // ALL-OR-NONE: a subset that redirects some of its redirect-eligible tricks and not others is rejected
    // (SubsetHasMissingTrickTarget), and so is one whose redirects' life cost (2 per Phyrexian pip the deck
    // cannot pay in colour) would not leave the player above 0. Default false.
    virtual bool RedirectTargetedPumpsAsGroup() const { return false; }
    // PlanMoveOrderFront -- a MOVE-ORDER tier (MoveOrderLess, below wins_this_turn / pump_waste / atk_forfeit,
    // above value): a plan this answers true for is TRIED FIRST among its peers. ORDER only -- nothing is
    // removed, and a strictly better plan still wins its pass. Default false. `projected_lethal` is the plan's
    // wins_this_turn projection, so a provider may confine the tier to the lethal plans (Morph's
    // MTG_MORPH_BERSERK_FIRST_LETHAL_ONLY, default ON since INT-13).
    virtual bool PlanMoveOrderFront(const GameState& s, const std::vector<Action>& cands,
                                    const std::vector<int>& sel, bool projected_lethal) const
    { (void)s; (void)cands; (void)sel; (void)projected_lethal; return false; }
    // PlanMoveOrderBack -- the same tier's BACK (asked only when PlanMoveOrderFront says false): a plan this answers
    // true for is TRIED LAST among its peers (Plan::move_tier -1). ORDER only -- a budget-staged admission: a binding
    // budget reaches it after its peers, a larger one still scores it, and nothing is removed at any budget (first
    // user: Stuffy Doll's MTG_STUFFY_ESCAPE_SCRY_LAST). Default false -> byte-identical.
    virtual bool PlanMoveOrderBack(const GameState& s, const std::vector<Action>& cands,
                                   const std::vector<int>& sel, bool projected_lethal) const
    { (void)s; (void)cands; (void)sel; (void)projected_lethal; return false; }
    // IdlePassBeforeBackTier -- the BACK tier's plans are tried after "do nothing more" too (set6 review C, 2026-12-26).
    // The idle pass is appended after every enumerated plan (IdlePassMissing), so at a mid-turn root a back-tier plan
    // the provider calls self-harm (Enchanted Evening: Parallax Wave exiling our own inert creature) was scanned BEFORE
    // the pass and won every exact tie with it. True moves the move_tier < 0 plans behind the pass in SolveWithLookahead
    // and FSLineWin (BackTierBehindIdlePass). ORDER only: nothing is removed, a strictly better plan still wins its
    // pass. Default false -> byte-identical for every other provider.
    virtual bool IdlePassBeforeBackTier(const GameState& s) const { (void)s; return false; }
    // TrustProjectedLethal -- may SolveWithLookahead return a candidate whose wins_this_turn PROJECTION says it kills,
    // unscored (the "first winning plan" return)? The projection counts the attack against an empty board (no blocks,
    // no responses). True (default) for the goldfish, where that is the game. A duel side answers false (DuelBase): the
    // same reasoning as the duel's UseLethalShortCircuit (X11) -- the cut is a pure skip, the scored loop contains its
    // plan and verifies the kill by simulating the combat with the defender's modelled blocks.
    virtual bool TrustProjectedLethal() const { return true; }
    // FaceUpRegrowOrder -- the ORDER of a "when turned face up, return a card from your graveyard" flip's
    // named regrowth variants (EmitFaceUpActions; emission order = trial order among value-tied plans).
    // Reorder `names` in place; never add or drop one. Default: emission order (graveyard, then hand).
    virtual void FaceUpRegrowOrder(const GameState& s, std::vector<std::string>& names) const
    { (void)s; (void)names; }
    // FaceUpTrailFlipAfterTargetCast -- a TRAIL turn-face-up flip that names its regrowth target
    // (TurnFaceUpLate + tutor_target) runs IMMEDIATELY after the cast that puts that card in the graveyard
    // (TurnSolver::ApplyFaceUpInlineTrailActs, both worlds' top-level cast section) instead of in the trailing
    // pass; a battlefield-source trail flip naming a card ALREADY in the graveyard is not emitted (its LEAD
    // twin flips before every cast). Default false -> the trailing position.
    virtual bool FaceUpTrailFlipAfterTargetCast() const { return false; }
    // ---- Morph INT-8 continued (USER rulings R11-R14, 2026-11-12). Defaults: no opinion (byte-identical).
    // TrickWatcherVariantsNeedWatcherInPlan (R11) -- a subset holding a target-WATCHER-only variant (a Spellskite
    // redirect twin, or a kicker trick cast UNKICKED) must have the watcher (spell_target_watch_pump_*) on the
    // battlefield or cast in the same subset (it ranks before every trick); one left in hand voids the variant
    // (SubsetHasMissingTrickTarget).
    virtual bool TrickWatcherVariantsNeedWatcherInPlan() const { return false; }
    // DoubleStrikeGrantAvoidsDoubleStrikers (R12) -- a cast-time double-strike grant skips a recipient that already
    // has double strike at combat, and one with combat power 0 (FindBestOwnAttackerForTrick; the playout credit).
    virtual bool DoubleStrikeGrantAvoidsDoubleStrikers() const { return false; }
    // TrickTargetTieAvoidsManaProducers (R13) -- among equally large recipients, prefer one that does not produce
    // mana at combat, then the oldest (the playout credit; a provider's own OwnPumpTargetCandidates applies it too).
    virtual bool TrickTargetTieAvoidsManaProducers() const { return false; }
    // ---- Morph INT-15 (2026-11-13). Defaults: no opinion (byte-identical for every other deck).
    // SameTurnFaceUpPrefersHardCast (USER P4 ruling, a HEURISTIC prune) -- for a morph card `real` whose face-down
    // cast turned face up at once (Action::face_down 2) makes the SAME face-up permanent as its hard cast (no
    // megamorph counter, no turned-face-up trigger), a subset holding that variant is rejected when the same subset
    // with the hard cast in its place is jointly payable (SubsetSameTurnFaceUpHardPayable). Never consulted under
    // human play or MTG_UNPRUNED (the provider checks).
    virtual bool SameTurnFaceUpPrefersHardCast(const GameState& s, const CardDefinition& real) const
    { (void)s; (void)real; return false; }
    // DeadDoubleStrikeGrantFold (SOUND dominance fold under R12) -- a subset whose cast-time double-strike grants
    // provably include one with no R12 recipient (SubsetHasDeadDoubleStrikeGrant states the proof) is rejected:
    // that grant resolves on a creature that already has double strike, a no-op the subset without it dominates.
    // The provider that answers true STATES the premises (no other payoff for targeting / casting it).
    virtual bool DeadDoubleStrikeGrantFold() const { return false; }

    // AttachSpellPairCandidates -- narrow Magnetic Theft's ("Attach target Equipment to target
    // creature", attach_target_equipment) enumerated (Equipment m_number, creature m_number) pairs.
    // `pairs` arrives holding EVERY pair the engine folded as distinct (TurnSolver
    // BuildAttachSpellPairs); erase entries to narrow, leave it untouched for no narrowing (the
    // default, and every provider today -- ColossusHammerProvider included, deliberately: a narrowing
    // here is a measured, USER-visible decision, never an engine default). Must keep at least one pair
    // when it keeps the cast at all. Never consulted under human play or MTG_UNPRUNED, so the viewer
    // and the unpruned A/B arm always see every pair.
    virtual void AttachSpellPairCandidates(const GameState& s, const CardDefinition& def,
                                           std::vector<std::pair<int, int>>& pairs) const
    {
        (void)s; (void)def; (void)pairs;   // default: no narrowing
    }

    // BranchSoulfireOwnTargets -- branch on Soulfire Eruption's OWN-creature target count (0..K)?
    // Own-targeting only pays off with Hinata's per-target discount (which can enable an
    // otherwise-unaffordable cast) plus a deeper dig; without it the K+1 variants are dead weight every
    // non-combo turn. The count itself (SoulfireOwnCreatureCount) stays an engine mechanic -- this is the
    // archetype gate only. Was an inline `HinataInPlay(state)` check in TurnSolver (audit B1); default false
    // = byte-identical (K collapses to 0), HinataProvider returns HinataInPlay(s).
    virtual bool BranchSoulfireOwnTargets(const GameState& s) const { (void)s; return false; }

    // StriveCountMaxOnly -- strive-count BREADTH policy: when true, a strive trick's extra-target
    // axis enumerates only K=0 and the largest mana-ceiling-affordable K, instead of every count.
    // Deck judgment (a goldfish strive is a lethal burst: more copies is strictly more damage, so
    // intermediate counts only exist for mana-coupling with other casts), so provider-owned;
    // default false = full range (byte-identical). Opened by MTG_UNPRUNED(TrickTarget).
    virtual bool StriveCountMaxOnly(const GameState&, const CardDefinition&) const { return false; }

    // EnumGroupCap -- enumeration BREADTH policy: the max number of card GROUPS the plan enumerator
    // keeps for a turn (groups beyond this, lowest by SituationalCardRank, drop out). A tractability
    // cap -- a deep dig can leave ~20 distinct nonland casts whose powerset dominates the whole
    // search -- so it is provider-OWNED policy now rather than a hardcoded solver constant (audit
    // A1): a combo deck that needs wider enumeration can raise it. Default 12 = the prior generic
    // value (byte-identical; inert for any hand with <= cap groups). MTG_SOLVE_GROUP_CAP /
    // MTG_NO_GROUP_CAP / MTG_UNPRUNED still override engine-side for A/B.
    virtual int EnumGroupCap() const { return 12; }

    // EquipHostWidth -- haste-equip host enumeration width (how many top-scored fresh/no-haste
    // hosts get an "equip -> host" action per haste equipment). DEFAULT 1 = the measured
    // FiveColour trade-off, byte-identical for every existing deck; EquipmentProvider returns 2
    // (the KittyEquipment gi=39 same-subset-host case). MTG_EQUIP_HOST_WIDTH overrides both, and
    // MTG_EQUIP_ALL_HOSTS / MTG_UNPRUNED(equiphost) / human play bypass the width entirely.
    virtual int EquipHostWidth() const { return 1; }

    // ConsolidatesEquips -- USER equip-consolidation doctrine (2026-08-14): stack extra power on
    // ONE creature. Rider-equip candidates collapse to the top double-strike-potential host plus
    // Kemba (both offered -- ds-vs-Kemba is a SEARCHED decision, per the user: ds usually finishes
    // faster but Kemba can win slow games / low-power equipment); with neither, the single best
    // rider host. Moving an ATTACHED equipment is only offered from a non-ds host to a
    // ds-potential host or Kemba (Grafted Wargear: ds only -- its "free" equip sacrifices the
    // prior host). Haste equips (Greaves) are exempt from the move rule and always offer the
    // Kemba park + the Stoneforge tap-put enable. Default false = byte-identical everywhere;
    // EquipmentProvider returns true. Opened by MTG_EQUIP_ALL_HOSTS / MTG_UNPRUNE=equiphost /
    // human play like every other equip-width policy.
    virtual bool ConsolidatesEquips() const { return false; }

    // FoldsInertHasteShroudEquips -- the search (and the greedy policy) may drop an Equip of a PURE haste/shroud Equipment
    // with equip {0} (Lightning Greaves) onto a creature that is NOT summoning-sick, when nothing in
    // the action list targets the creature it leaves (TurnSolver.cpp, DropInertHasteShroudEquips:
    // the proof and the local conditions). The deck-level half of that proof is this method's
    // contract: NOTHING THIS DECK CAN EVER HOLD reads which creature an Equipment is attached to
    // except through haste and shroud -- no Kemba (upkeep_tokens_per_equipment: read at UPKEEP,
    // before any sorcery-speed chance to move the Equipment back), no Kor Duelist / Balan
    // (double_strike_while_equipped / _min_equipment), no Golem-Skin Gauntlets
    // (equip_scale_*_per_equipment), no Dwalin (hone counters), no "modified" Aura (Lion Umbra).
    // A deck-composition claim, so it is opted into per provider after reading the list; default
    // false = byte-identical. MTG_EQUIP_INERT_FOLD=0 / MTG_EQUIP_INERT_FOLD_GREEDY=0 turn the search /
    // greedy halves off for every provider.
    virtual bool FoldsInertHasteShroudEquips() const { return false; }

    // --- Main-phase classification (USER design 2026-08-14, docs/design/main-phase-classification.md) ---
    // Classify a hand cast by ONE question: does it help (or potentially help) this turn's ATTACK?
    //   Main1 -- yes: lords, haste creatures/granters, pumps incl. equipment. Kept pre-combat.
    //   Main2 -- no: face damage, spectacle staging, sick vanilla bodies. Enumerated ONLY in the
    //            post-combat main, where it weakly DOMINATES the pre-combat cast: combat can only
    //            ADD options between the mains (spectacle turned on, surviving vigilant attackers'
    //            mana, post-attack targets), never remove them.
    //   Both  -- the boundary of that dominance argument (draws/rituals/floating mana can feed a
    //            Main1 cast): offered in BOTH phases.
    // The post-combat enumeration is NEVER filtered, so a Main2 class moves a line to the phase
    // where it is >= as good -- it cannot delete one, PROVIDED main 1's apply leaves the moved cast
    // its mana (the end-of-main-1 dig is a searched choice with a no-dig twin, MTG_DIG_SEARCHED_CHOICE).
    // When in doubt classify Main1: that is
    // current behaviour, only wider; Main2 is the assertive claim, and a per-game win-turn
    // regression under the filter is a MISCLASSIFICATION signal, not an acceptable trade.

    enum class MainPhase { Main1, Main2, Both };

    // ClassifiesMainPhases -- opt IN to the pre-combat Main2 filter (TurnSolver::CollectActions).
    // ONLY valid for a deck that actually plays a second main (GoldFishRunner::DeckUsesSecondMain):
    // there every dropped cast reappears post-combat; on a single-main deck the filter would simply
    // LOSE the cast. Default false = byte-identical everywhere. MTG_PHASE_CLASSIFY forces it on for
    // A/B measurement (same second-main caveat); MTG_NO_PHASE_CLASSIFY kills it; human play and
    // MTG_UNPRUNE=mainphase keep the full pre-combat set.
    virtual bool ClassifiesMainPhases() const { return false; }


    // SkipsUnproductiveSecondMain -- opt IN to the post-combat PRODUCTIVITY gate
    // (SolveSecondMainInSearch): inside the SEARCH, do not solve the post-combat main on a turn
    // where combat created nothing (hand and battlefield both unchanged across combat, see
    // GameState::hand_size_at_combat). USER 2026-08-19: "we need to limit the search to productive
    // options and skip it for unproductive ones."
    //
    // The claim is a DOMINANCE one, not an equivalence: on a turn where combat created no resource,
    // every m2 candidate was already enumerable pre-combat off the same mana, so main 1 -- which is
    // SEARCHED, where this m2 is greedy -- has already considered and priced it. What is given up is
    // the greedy second chance to spend leftover mana on a play main 1 declined.
    //
    // Measured on KittyEquipment before this hook existed (analysis-KittyEquipment.md): removing
    // the in-search second main ENTIRELY changes exactly ONE game in 100 at d3 (gi=7, and that one
    // diverges at T1 on rollout value, not on a lost line) while costing ~18% of runtime. This gate
    // is a strict subset of that removal, so one game is its worst case by construction.
    // Default false = byte-identical everywhere. MTG_M2_PRODUCTIVE=1 forces it on for A/B;
    // MTG_NO_M2_PRODUCTIVE=1 kills it; human play never sees it (the gate is search-only).
    virtual bool SkipsUnproductiveSecondMain() const { return false; }

    // SecondMainNeedsDeferredCast -- opt IN to solving the post-combat main ONLY on turns where the
    // hand actually holds a cast this provider classifies Main2.
    //
    // For a deck whose second main was opened to PLACE ONE CARD, solving the whole phase on every
    // turn is almost pure waste: Fungus runs 2 Mycoloth in 60, so the overwhelming majority of
    // turns defer nothing and the post-combat solve re-prices a main 1 the search has already done.
    // Measured there at 3.57x the per-turn cost at d1/b3 (the mulligan-generation regime), which is
    // the difference between a ~5 h generation and a ~17 h one.
    //
    // NOT the same question as SkipsUnproductiveSecondMain, and it must not be confused with it:
    // that gate asks "did COMBAT create anything", which on a deck with no attack triggers is false
    // every turn -- so on Fungus it would skip the second main ALWAYS and DELETE the very cast the
    // phase was opened for. This one keys on the deferred cast being present, which is the
    // condition that made the phase worth having.
    //
    // WHAT IT GIVES UP, stated plainly: a post-combat ACTIVATION on a turn with no Main2 cast in
    // hand (Fungus: a leftover Psychotrope draw or Utopia Mycon mana spent on a Saproling that
    // already attacked -- step 10 of the turn ordering in
    // docs/design/fungus-second-main-and-devour.md). That is a real loss, not a free win, so it
    // carries its own arm and its own measurement rather than riding the placement lever.
    virtual bool SecondMainNeedsDeferredCast() const { return false; }

    // ---- A DECK-OWNED, PER-TURN, RESTRICTED POST-COMBAT MAIN (first user: Angels' Giada) ---------
    // For a deck that plays NO second main (uses_second_main false), the provider may open one on
    // exactly the turns its own rule says combat created something main 1 could not spend, and name
    // the whole option set inside it. The Jorn / Omnitool shape (UntapSecondMainLive /
    // DigSecondMainLive), with the deck rule in the provider instead of the engine.
    //
    // RestrictedSecondMainLive -- does THIS turn's post-combat main open? Asked of the POST-COMBAT
    // state at every post-combat site of both worlds (the executor's TakeTurn gate, the rollout's
    // per-turn second main, FSLineTail and its edge-tail elision, the branch-site candidate loops), so
    // it MUST be a pure function of the state: lockstep by construction and nothing to fold into a key.
    // RestrictedSecondMainAdmits -- inside that phase, may this collected action be offered? Applied
    // at the tail of TurnSolver::CollectActions (post-combat only, never in human play); everything it
    // refuses is erased, so it is the phase's whole menu. Both default to "no phase" -> byte-identical.
    // Read through ProviderSecondMainLive (DecisionProviders.h), which never opens one on a deck that
    // already plays a full second main.
    virtual bool RestrictedSecondMainLive(const GameState& s) const { (void)s; return false; }
    // MayOpenRestrictedSecondMain -- DECK-LEVEL: can RestrictedSecondMainLive ever return true for this provider? A
    // provider that overrides it says so (true). Read where a proof needs "no post-combat main ever opens" without a
    // state to ask (the rollout kill-only turn's no-m2 parity, TurnSolver KillOnlyNoM2Parity).
    virtual bool MayOpenRestrictedSecondMain() const { return false; }
    // Opt in to the proven no-second-main kill-only parity without enabling it for every deck.
    // TurnSolver still checks the deck flags above before using the shortcut.
    virtual bool LeafKillOnlyNoM2OptIn() const { return false; }
    virtual bool RestrictedSecondMainAdmits(const GameState& s, const Action& a) const
    { (void)s; (void)a; return true; }

    // MainPhaseOverride -- per-card doctrine consulted BEFORE the engine's template rules (deck
    // knowledge lives in the provider, like the discard doctrines). nullopt = defer to the base
    // template classifier (DirectDamage/spectacle -> Main2, Draw* -> Both, sick Vanilla/ManaDork
    // with no haste access -> Main2, everything else incl. Tier-3 `None` -> Main1-by-doubt).
    virtual std::optional<MainPhase> MainPhaseOverride(const GameState& s,
                                                       const CardDefinition& def) const
    { (void)s; (void)def; return std::nullopt; }

    // RestrictsMain2Casts / Main2CastAllowed -- a provider RESTRICTION of the POST-combat main's cast
    // options (allowed: a provider may restrict or order options; the pre-combat main is untouched).
    // Unlike the classifier filter above it needs no ClassifiesMainPhases opt-in and keeps every MAIN-1
    // option: CollectActions(is_pre_combat=false) drops each CastFromHand the provider disallows, in
    // the search, the rollout and the executor alike (they all collect through it -> lockstep), human
    // play excepted (the viewer is never narrowed). RestrictsMain2Casts is the cheap gate (one virtual
    // call per main-2 collect), and it also arms the main-2 stager marker (GameState::m2_stage_turn,
    // stamped at the cast by NoteMain2StagerCast) that "played off a main-2 Light Up" reads. Defaults:
    // false / true -> byte-identical. BurnProvider: the USER's main-2 rule (MTG_BURN_M2_RULE).
    virtual bool RestrictsMain2Casts() const { return false; }
    virtual bool Main2CastAllowed(const GameState& s, const Action& a) const
    { (void)s; (void)a; return true; }
    // ...two extensions for a main-2 rule keyed on a DRAW instead of a stage (1 Drop Burn's Needle Drop):
    // Main2StagerSnapshotsHand -- the main-2 stager stamp (NoteMain2StagerCast) also fires for a
    // damaged-target (Needle Drop) or spectacle (Skewer the Critics) cast, and m2_prestaged_mask records the
    // whole HAND at that cast (not the staged cards), so "a card that cast drew" reads as "not in the mask".
    // Only consulted while RestrictsMain2Casts is true. Main2RuleReadsNoncombatDamage -- the rule reads
    // GameState::kDealtNoncombatDamage, so StampDeckTraits arms its write (deck_m2_tracks_noncombat). Both
    // default false -> byte-identical.
    virtual bool Main2StagerSnapshotsHand() const { return false; }
    // Main2SnapshotsLands -- the hand snapshot also records the active player's lands, so the rule can tell a
    // land the stager DREW (and that was then played) from one already in play (1 Drop Burn's held-card
    // clause, MTG_ONEDROPBURN_M2_HELD). Default false -> byte-identical.
    virtual bool Main2SnapshotsLands() const { return false; }
    virtual bool Main2RuleReadsNoncombatDamage() const { return false; }

    // RestrictsCollectedActions / CollectedActionAllowed -- a provider RESTRICTION of EITHER main's
    // collected options, casts AND activations (the main-2 hook above, widened): applied at the tail of
    // TurnSolver::CollectActions, so the search, the rollout, the d0 runner and the executor all lose the
    // same options (lockstep); human play keeps the full set. A restriction, never a pick: what survives
    // is still searched. Defaults false / true -> byte-identical. VampiresProvider: the USER's rules of
    // 2026-10-21 (no Captivating Vampire steal; Vampire Socialite only after combat).
    // HoistsFaceGraveyardDamage -- run the plan's face-targeted graveyard-damage activation (Grim Lavamancer)
    // BEFORE the plan's casts whenever it can be paid, instead of in the trailing activation pass after them
    // (TurnSolver::SpectacleGraveyardDamageFirst, both worlds). An ORDER of the plan's own actions, never a pick:
    // what the plan activates is unchanged. Default false -> the spectacle-only hoist, byte-identical.
    // OneDropBurnProvider: the USER's 2026-11-18 order ("the activation for Grim Lavamancer should be in there
    // and before Needle Drop and Skewer the Critics").
    virtual bool HoistsFaceGraveyardDamage(const GameState& s) const { (void)s; return false; }
    virtual bool RestrictsCollectedActions() const { return false; }
    // OffersLandDeferral -- may the PRE-combat enumeration offer the plans that play NO land while the drop is
    // open and a land is in hand (defer to main 2 / hold it)? false drops them (EnumeratePlansWithLandUncached;
    // a restriction, never a pick: every land plan stays searched). Default true -> byte-identical.
    virtual bool OffersLandDeferral(const GameState& s) const { (void)s; return true; }
    virtual bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const
    { (void)s; (void)a; (void)is_pre_combat; return true; }

    // Main1PlanFoldLive / Main1PlanAdmitted -- a provider's PLAN-level fold of the PRE-combat main (first user:
    // Shadowborn's USER main-1 rule, MTG_SB_MAIN1_RULE). Where CollectedActionAllowed judges one action, this
    // judges a whole ROOT main-1 plan: a plan it refuses is dropped from the pre-combat menu because its
    // post-combat twin (the same casts and activations in main 2, after a land-only main 1) is at least as good.
    // Applied once per root pre-combat enumeration (EnumeratePlansWithLandUncached; never inside a breakpoint
    // continuation, never in human play, searched play only), so the search, the searched rollout and the
    // executor (which plays the search's plan) read one menu. Main1PlanFoldLive is asked ONCE per enumeration
    // and may cache per-state facts for the Main1PlanAdmitted calls that immediately follow it (same thread, no
    // enumeration in between). A plan with no actions (the land drop alone) must always be admitted. Defaults
    // false / true -> byte-identical.
    // Main1LandDropFolded -- with the fold live, may the root main-1 LAND-ONLY plan be dropped too (its twin is the
    // same land played in main 2)? true also lifts HeldLandBarredFromMain2, so main 2 offers a land held since main 1.
    // First user: Sea Creatures (MTG_SEA_MAIN1_KRAKEN_ONLY, USER 2026-11-17: "land drop also included main 1 if
    // spawning kraken is cast"). The no-land do-nothing plan is always kept. Default false -> byte-identical.
    virtual bool Main1LandDropFolded(const GameState& s) const { (void)s; return false; }
    virtual bool Main1PlanFoldLive(const GameState& s) const { (void)s; return false; }
    virtual bool Main1PlanAdmitted(const GameState& s, const std::vector<Action>& actions,
                                   const std::string& land_to_play) const
    { (void)s; (void)actions; (void)land_to_play; return true; }

    // FetchSearchCandidates -- the fetch targets the SEARCH actually branches on. The provider
    // returns a list of VARYING SIZE and the engine fans over exactly what comes back -- no
    // engine-side cap (USER design 2026-08-21: "the return IS the candidate set", the doctrine
    // every heuristic prune follows). `ranked` is the full FetchCandidates list already computed
    // at the call site (best-first for ranking providers), so overrides select from it instead of
    // re-running an expensive ranking.
    //
    // DEFAULT = EVERY legal target, in the provider's order (USER 2026-11-14: "Wait, why do we only try the
    // first candidate by default? That sounds bad. It's a different story if we have an intentional prune.").
    // The old default (the top pick only) applied the 2026-08-21 standing rule -- "if I don't specify, the
    // assumption should be that the heuristic picks only one option to return" -- to an UNRANKED fallback:
    // GenericProvider's list is library order, so its "top pick" was whichever legal name sat highest in
    // the library (Boars seed 5158 gi153 T1: Mountain over Stomping Ground / Forest with Birds of Paradise
    // in hand). That rule now governs only an INTENTIONAL provider prune: a provider that has a reviewed
    // fetch doctrine narrows here explicitly (FetchTopPickOnly below), and widening one of those is still a
    // USER-review gate ("the AI will need to convince me it is necessary"), CONFIDENCE-CONDITIONAL per
    // state when granted: "sometimes you are 100% confident in the decision and other times need to search
    // multiple. This design allows that". The ORDER still matters with the full fan: it is the order a
    // finite budget spends in, and the pick of every greedy consumer (the playout beyond the horizon, the
    // d0 runner, PerformFetch with no named target). Engine-side, MTG_UNPRUNED and HUMAN PLAY bypass this
    // entirely (the audit must see every target; the viewer keeps every legal option).
    virtual std::vector<std::string>
    FetchSearchCandidates(const GameState& s, int controller, const CardParams& fetch_pp,
                          const std::vector<std::string>& ranked) const
    {
        (void)s; (void)controller; (void)fetch_pp;
        return ranked;
    }
    // The explicit one-option prune for a provider whose fetch ranking IS a reviewed doctrine (the
    // pre-2026-11-14 default, kept byte-identical where a provider relied on it).
    static std::vector<std::string> FetchTopPickOnly(const std::vector<std::string>& ranked)
    {
        if (ranked.size() <= 1) { return ranked; }
        return { ranked.front() };
    }
    // OnPlayFetchWidth -- how many of a fetchland's ordered targets the AUTONOMOUS search fans at the LAND DROP
    // (the fetch resolving on play; NarrowOnPlayFetch). DEFAULT 1, the top of the shared fetch order: an
    // INTENTIONAL, measured prune (agent default taken 2026-11-14 under the NEVER-BLOCK rule, pending the USER's
    // ruling; the USER: "Searching every target is something that enables clairvoyance"). Held-out seed 71001,
    // shuffle salts decoupled, 300 g/cell: the full fan vs top-1 was MIXED -- Boars play -0.033, but boars2hg
    // +0.020, Creature Giving play +0.027 (t 3.4), cg2hg d3 +0.042 turns -- while the ORDER alone (top-1 of the
    // hand-aware list) was better or neutral on every deck (logs/boars-research/rank-handoff.md). The width is
    // a per-deck question: a provider whose fetch genuinely needs the alternatives returns more here (a
    // USER-review gate, confidence-conditional per state when granted). Not read in human play or the
    // unpruned audit (every legal target), and not the ACTIVATION of a held fetchland (LandSearchFetchPickWidth).
    // 0 = no extra cap: a provider with its OWN reviewed width keeps it (Cyclone: the rule pick + Xander's Lounge).
    virtual int OnPlayFetchWidth(const GameState& s, const CardDefinition& fetch) const
    { (void)s; (void)fetch; return 1; }
    // The land-drop solver can only know a line's colour costs after enumerating that line
    // under each legal target. Providers with the shared fetch ranking enable this hook;
    // providers with their own fetch doctrine leave it disabled. The key is compared
    // lexicographically, highest first, within plans identical except for fetch target.
    virtual bool FetchLineRankEnabled(const GameState& s) const { (void)s; return false; }
    virtual std::array<int, 6> FetchLineRankKey(const GameState& s, int controller,
                                               const std::vector<Action>& actions,
                                               const std::string& target) const
    { (void)s; (void)controller; (void)actions; (void)target; return {}; }

    // (No tutor WIDTH. The tutor axis scores EVERY name TutorCandidates returns, so the provider's
    // candidate rule is the whole breadth policy: a deck that wants fewer targets restricts the list
    // on the targets' merits. USER 2026-11-22: "It should just search all options unless the
    // heuristic says otherwise and the heuristic should have full control of how many it returns."
    // See docs/design/searched-action-subdecisions.md, "Tutor width DELETED".)

    // TutorCastTimeAxis -- opt a to-hand tutor (by its params) into the PER-CAST named target axis (Blood Sun step 5,
    // design §9.1). FALSE (the default, every deck but Blood Sun): the tutor rides the resolve-mode INDEX axis
    // (Plan::tutor_choice), which varies ONE tutor per plan -- a second tutor of the same plan takes the provider's
    // front at resolution (audit gap A4/C6, docs/design/no-greedy-in-search-window.md). TRUE: every such cast of a
    // plan gets its own target (Action::tutor_target) from the post-dedup cross product over the distinct names
    // TutorCandidates ranks, so a plan with two copies searches both picks. The axis searches every distinct name.
    virtual bool TutorCastTimeAxis(const CardParams& p) const { (void)p; return false; }

    // RevelationClassOrder -- the ORDER (never a restriction) in which Diabolic Revelation's package enumeration
    // (CardParams::tutor_up_to_x; core/RevelationPackages.h, Blood Sun step 6, design §4.4 / §5.4) ranks the
    // library's classes. For each X the packages are enumerated in lexicographic order over this ranking, so the
    // best-ranked classes fill the early (wave-0) packages; every multiset is still enumerated (the later waves),
    // whatever the ranking. `class_defs[i]` is class i's representative definition, in canonical order; `order`
    // arrives as the identity permutation and must be left a permutation of 0..n-1. It must read only the classes
    // and the battlefield's NON-LAND permanents (never the hand, the mana or the land drop of the moment), so every
    // enumeration at one node -- each land variant -- agrees on the ranking and so on the wave partition.
    // Base: the canonical order.
    virtual void RevelationClassOrder(const GameState& s, const std::vector<const CardDefinition*>& class_defs,
                                      std::vector<int>& order) const
    { (void)s; (void)class_defs; (void)order; }

    // P8 OppChoicePackageClassOrder -- the ORDER (never a restriction) in which an opponent-choice package tutor's
    // packages are enumerated (CardParams::tutor_package_count: Intuition, Gifts Ungiven; core/RevelationPackages.h
    // ForEachPackage, TurnSolver CollectActions). Same contract as RevelationClassOrder: `class_defs[i]` is name class
    // i's definition in canonical (name) order, `order` arrives as the identity and must stay a permutation, and it may
    // read only the classes and the battlefield (never the hand, the mana or the land drop of the moment), so every
    // enumeration at one node agrees on the wave partition. Every package is still enumerated (later waves), whatever
    // the order. BASE (a generic front for wave 0, ORDER only): nonland before land, then higher mana value, then
    // canonical. A deck provider (Grandeur: three-of-a-kind Grandeur packages, Soul + reanimation) overrides it.
    virtual void OppChoicePackageClassOrder(const GameState& s, const CardDefinition& spell,
                                            const std::vector<const CardDefinition*>& class_defs,
                                            std::vector<int>& order) const
    {
        (void)s; (void)spell;
        auto key = [&](int i) -> std::pair<int, int>
        {
            const CardDefinition* d = class_defs[static_cast<std::size_t>(i)];
            if (d == nullptr) { return { 2, 0 }; }
            return { d->card.IsLand() ? 1 : 0, -d->card.m_mana_cost.ManaValue() };
        };
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return key(a) < key(b); });
    }

    // P8 OppChoiceCardValue -- THE STATIC EVALUATOR's per-card value behind the opponent-choice policy
    // (core/OpponentChoice.h oppchoice::StaticOutcomeValue; Intuition / Gifts Ungiven / Fact or Fiction): how much a
    // REVEALED card is worth to its caster `caster` when it ends in the caster's HAND (`to_hand`) or GRAVEYARD. The
    // USER-question default W0 has the opponent take the outcome whose summed value is LOWEST (worst for us). It must
    // read PUBLIC information only (the card, the battlefield, graveyard and hand SIZE -- never hand contents), so
    // executor, rollout and a duel side's copies agree and nothing hidden leaks into the prediction. BASE: in hand a
    // nonland is 4, a land 2 while the caster controls fewer than five lands, else 1; in the graveyard 0 (a deck whose
    // graveyard is a resource -- Grandeur's reanimation, Counterspells' Gearhulk / Snapcaster -- overrides it).
    virtual int OppChoiceCardValue(const GameState& s, int caster, const CardDefinition& def, bool to_hand) const
    {
        if (!to_hand) { return 0; }
        if (!def.card.IsLand()) { return 4; }
        int lands = 0;
        for (const Permanent& q : s.battlefield)
        { if (q.controller_index == caster && q.card.IsLand()) { ++lands; } }
        return lands < 5 ? 2 : 1;
    }

    // CleanupDiscardSearchWidth -- how many of CleanupDiscardCandidates' ranked cards the ROLLOUT's
    // end-of-turn cleanup branches over (1 == the ranked pick only, byte-identical to no branch).
    //
    // The EXECUTOR already searches this decision; the rollout did not, so every line the search
    // scored assumed the heuristic's shed. Provider-owned and DEFAULT 1 because the decision is
    // dead in most decks -- per 400 d0 games, five of nine suite decks never reach a cleanup
    // discard at all and three more are under 40 -- so a global width would buy plan variants that
    // pin an index nothing ever consumes. A deck that actually makes this decision opts in.
    // Width > 1 was SWEPT AND REFUTED as a blind per-plan emission (2026-08-06: monotonically
    // worse on nearly every deck at W=2/4/8 -- budget dilution; the decision fires on a tiny
    // fraction of turns while every base plan pays a variant). If the axis is ever widened it
    // must be bp-style -- fan only plans whose simulation actually reaches an over-limit
    // cleanup. See docs/design/searched-discard-as-search-node.md.
    virtual int CleanupDiscardSearchWidth() const { return 1; }

    // ManaSourceRank -- mana-source TAP ORDER: flexibility rank of a mana source (LOWER = tap earlier).
    // The greedy mana solver (AIEngine::TapForCost / TurnSolver::TapForCostDirect, scarcity path)
    // pays each pip from the lowest-ranked qualifying source, so the flexible sources stay up and the
    // exponential TapForCostBacktrack fallback is rarely entered. This is a QUALITY heuristic for a
    // sub-decision the search does NOT branch over (searching tap orderings is the very blowup we
    // avoid); tapping is always a single committed choice, so this only picks WHICH legal payment --
    // never whether one is found (the complete backtracker remains the fallback). Provider-owned so a
    // deck can override (e.g. a filter's float-colour preference). GenericProvider supplies the
    // default (basic/bounce 10, dual 20, filter 25, tri 30, rainbow 50, {C}-only manland 60). Not
    // pure-virtual-defaulted here because the ranking needs SpellEffects helpers unavailable in this
    // header; GenericProvider implements it and every archetype inherits that.
    virtual int ManaSourceRank(const GameState& s, const CardDefinition& def) const = 0;

    // PaymentHoldUp -- a cost the deck wants LEFT PAYABLE after a payment, because a card it names may become
    // castable later in the turn (after a draw the payment cannot see). The shared payer PREFERS a payment of
    // the same bill that keeps it payable and otherwise pays as it always does (ManaPayment.cpp,
    // ProviderHoldUpHold): an ordering of the payments, never a refusal. Several holds are tried in the order
    // given, the first the board can keep winning. Default: nothing held.
    virtual std::vector<ManaCost> PaymentHoldUp(const GameState&, int /*controller*/) const { return {}; }

    // Enable the plan's held-first scarce-colour payment only for a deck whose
    // paired play and mana-oracle checks support it. The global diagnostic lever
    // remains available; the default provider stays on the old payment path.
    virtual bool ScarceColorLineHold(const GameState&) const { return false; }

    // ManaSourceHoldValue -- the WITHIN-RANK tap-order key: among sources ManaSourceRank ties, the
    // one with the LOWER hold value pays first. What it prices is the body, not the mana: on a
    // pre-combat main with an eligible attacker (PlanTraits::attack_matters) a mana creature's
    // hold value is its attack power, so the payment spends the creatures that would deal the
    // least damage and keeps the biggest bodies untapped to swing (Mirrorwing v2 s51_gi50 T4:
    // Luxurious Libation X=5 tapped both 1-power Elvish Mystics and left two 0-power Ignoble
    // Hierarchs -- 19 damage against a 20-life opponent; tapping the Hierarchs is 21). USER
    // 2026-10-05: on an attack turn tap the non-attackers first, then the lowest attack value, and
    // colour flexibility "only as a needs-based tiebreak" -- so this key sits BEFORE the payment's
    // demand-surplus tiebreak and AFTER the rank (a creature never jumps a land). The default 0 is
    // the historical comparator exactly; GenericProvider implements the attack-turn rule behind
    // MTG_ATTACK_BODY_TAP_ORDER.
    virtual int ManaSourceHoldValue(const GameState&, const Permanent&, const CardDefinition&) const
    { return 0; }

    // EtbChosenColor -- "As this permanent enters, choose a color" (CardParams::etb_choose_color;
    // Coldsteel Heart). Returns the Color ordinal to LOCK into Permanent::chosen_color, or -1 to
    // leave it unchosen (readers then fall back to the definition's full menu).
    //
    // HEURISTIC, NOT SEARCHED, and deliberately so (USER 2026-09-08: "In the search we can
    // heuristically pick either Green or Blue depending on what our other sources are producing").
    // Branching the search over five colours at every rock's entry multiplies the plan space at the
    // exact site Snow can least afford it -- the deck's cost is already 50% lookahead
    // (analysis-Snow.md's perf section). One committed choice, like the tap order above.
    //
    // GenericProvider implements the shared rule (fewest sources of a colour you actually demand);
    // an archetype narrows the CANDIDATE SET when its deck knows better. Not pure-virtual-defaulted
    // here for the same reason as ManaSourceRank -- it needs SpellEffects helpers this header
    // cannot see.
    virtual int EtbChosenColor(const GameState& s, int controller,
                               const CardDefinition& def) const = 0;

    // EtbChoiceCandidates -- the ETB CHOICE AXIS (CollectActions' decision-space post-pass): which
    // values a cast of `def` is FANNED over, as etb_kx pins (chosen_x >= 1). Two shapes today:
    //   * a colour-choosing LAND Aura (Utopia Sprawl: etb_choose_color + is_land_aura) -> colour + 1
    //     for each colour of its menu (land_aura_produces);
    //   * a modal ETB (Trufflesnout: etb_modal_self_counters + etb_modal_lifegain) -> 1 (the counter)
    //     and 2 (the life).
    // Empty = not an ETB-choice card (no fan; the cast stays unpinned). A provider may RESTRICT the
    // set (drop a colour the deck can never spend -- the permitted prune) and ORDER it; it may not
    // collapse it to one option it did not search (the no-greedy rule). The search, not this hook,
    // picks among what is returned. Never consulted in human play (the viewer asks at resolution).
    virtual std::vector<int> EtbChoiceCandidates(const GameState& s, int controller,
                                                 const CardDefinition& def) const
    {
        (void)s; (void)controller;
        std::vector<int> out;
        const CardParams& p = def.params;
        if (EtbColorChoiceIsNonSource(p))   // Utopia Sprawl; Gauntlet of Power (land_tap_bonus)
        {
            for (Color c : EtbColorMenu(p))
            {
                const int ci = static_cast<int>(c);
                if (ci >= 0 && ci < 5 && std::find(out.begin(), out.end(), ci + 1) == out.end())
                { out.push_back(ci + 1); }
            }
        }
        else if (p.etb_modal_self_counters > 0 && p.etb_modal_lifegain > 0) { out = { 1, 2 }; }
        else if (!p.etb_modal_modes.empty())
        {
            // Aether Channeler (W1-1 B): every LEGAL mode, position + 1. A LEGALITY filter, not a prune (CR 700.2b: a
            // mode that needs a target cannot be chosen without one): "return ANOTHER target nonland permanent" is
            // offered when such a target can exist at the trigger -- an own nonland permanent now (an Aether Vial, a
            // Wizard to re-buy), a nonland card in hand other than this copy (the plan may land it first), or, where
            // the search reaches the opponent's side (SearchesOpposingEtbTargets, the duel), an opposing nonland
            // permanent. In goldfish an opposing-only bounce is the sound passive-opponent fold (BounceTriggerLegal;
            // the dominance argument is at EtbModalBounceMayHaveTarget). It does not apply in the duel.
            // A SUPERSET of the real legality: a pin that finds no target at resolution falls back to EtbModalDefault
            // (a duplicate variant, deduped by state, never a wrong play). [Edge, disclosed: a token a LAND makes
            // earlier in the same plan is not counted.]
            for (std::size_t i = 0; i < p.etb_modal_modes.size(); ++i)
            {
                if (p.etb_modal_modes[i] == CardParams::EtbModalMode::BounceOtherNonland
                    && !EtbModalBounceMayHaveTarget(s, controller, def)) { continue; }
                out.push_back(static_cast<int>(i) + 1);
            }
        }
        else if (!p.etb_tap_subtype_draw.empty())
        {
            // Guild Summit: tap N of the U untapped Gates now, N = 0..U, pinned as N + 1. U is an upper
            // bound at the enumeration (the cast's own payment may tap some); the resolver clamps.
            // Every count, no ranking: the search picks (the no-greedy rule).
            int u = 0;
            for (const Permanent& q : s.battlefield)
            {
                if (q.controller_index != controller || q.tapped || !q.card.IsLand()) { continue; }
                const CardDefinition* qd = CardDatabase::Instance().LookupCached(q.card);
                const Card& qc = qd ? qd->card : q.card;
                bool has = false;
                for (const std::string& st : qc.m_subtypes) { if (st == p.etb_tap_subtype_draw) { has = true; break; } }
                if (!has && qc.m_subtypes.AllNonbasicLandTypes()
                    && SubtypeSet::IsNonbasicLandTypeName(p.etb_tap_subtype_draw)) { has = true; }
                if (has) { ++u; }
            }
            for (int n = 0; n <= u; ++n) { out.push_back(n + 1); }
        }
        // Stuffy Doll's "choose a player": 1 = the opponent, 2 = the controller. Consulted only where the
        // engine's sound chosen-player fold does not hold (dmgrx::ChosenPlayerFoldHolds).
        else if (p.etb_choose_player) { out = { 1, 2 }; }
        return out;
    }

    // CounterDestroyArtEnchTargets -- the destroy targets the SEARCH is offered for Steelbane Hydra's "{2}{G},
    // Remove a +1/+1 counter from this creature: Destroy target artifact or enchantment" (one activation
    // action per returned target). `legal` = battlefield indices of every legal target, both sides
    // (CounterDestroyLegalTargets). RESTRICT / ORDER only. Base: every legal target (no deck-neutral proof
    // that destroying an own artifact or enchantment never pays). Human play never consults it.
    // MIGLOZ, MAZE CRUSHER (Beasts E, remove_counter_destroy_art_ench_oil > 0): the base drops our OWN artifacts and
    // enchantments for an oil-costed source -- a HEURISTIC prune the USER approved (2026-11-21: "For Migloz we should
    // include the power pump mode for sure. The other two can be heuristically pruned."). In the Beasts list our own
    // are Utopia Sprawl / Wild Growth (mana) and Urza's Incubator (the Beast discount), and the goldfish opponent holds
    // none, so the search spends no branch on the destroy. MTG_UNPRUNE=counterdestroy (the Steelbane gate, the same
    // route) restores every legal target.
    // Steelbane (a +1/+1-counter source) is unchanged: every legal target (RestrictCounterDestroyTargetsFor).
    virtual std::vector<int> CounterDestroyArtEnchTargets(const GameState& s, int controller, const Permanent& src,
                                                          const std::vector<int>& legal) const;

    // OffersOilVigilanceMenace -- whether the SEARCH is offered Migloz, Maze Crusher's "{1}, Remove an oil counter: It
    // gains vigilance and menace until end of turn" (ActivatePump mode 8; CardParams::vigilance_menace_cost). The
    // engine implements and enumerates it; this hook only decides whether autonomous play branches on it. Human play
    // never consults it (the viewer offers every live mode). ROOT: false -- a HEURISTIC prune the USER approved
    // (2026-11-21, the ruling quoted above): vs the goldfish nothing blocks (menace is inert), nothing in the list
    // taps a creature as a cost, and Kaheera already grants Beasts vigilance, so the grant only spends {1} and an oil
    // counter the pump could use. MTG_UNPRUNE=oilgrant restores it.
    virtual bool OffersOilVigilanceMenace(const GameState& s, const CardDefinition& src) const;

    // ProliferateCollapse -- Bloated Contaminator's "Whenever this creature deals combat damage to a player, proliferate"
    // (CR 701.34a: choose ANY number of the permanents / players that have a counter; each gets one more of each kind
    // it has). The ENGINE builds and searches the full subset menu (ProliferateMenu, SpellEffects.h; ranked through
    // the proliferate half of the combat-time trigger pin). This hook decides whether that menu COLLAPSES to the one
    // dominant subset (ProliferateDefaultSubset = every candidate). ROOT (ProliferateCollapseFor): collapse iff every
    // candidate is ProliferateCandBeneficial -- an OWN permanent whose every kind is +1/+1, loyalty or oil, our own
    // energy, or the OPPONENT's poison. Adding one of those never hurts in this goldfish (no card in the pool punishes
    // a bigger body, more loyalty, more oil or more energy; poison only moves the opponent toward a loss), so the
    // all-candidates subset weakly dominates every other: a SOUND dominance prune, not a heuristic. Any other kind
    // (-1/-1, charge, lore, age, depletion, rad, our poison, ANY counter on an opponent's permanent) is not proven,
    // so the collapse is refused and the search branches the subsets. MTG_UNPRUNE=proliferate restores the menu.
    // Human play never consults it (the viewer offers every subset).
    virtual bool ProliferateCollapse(const GameState& s, int controller, const std::vector<ProliferateCand>& cands) const;

    // EtbFightTargets -- the fight targets the SEARCH is offered for Voracious Hydra's modal ETB ("double the
    // +1/+1 counters on this creature" OR "this creature fights target creature you don't control";
    // CollectActions' enters-with-X branch emits the double mode plus one cast variant per returned
    // target). `legal` = battlefield indices of every legal target (VoraciousFightTargets). A provider may
    // only RESTRICT or ORDER (a returned index outside `legal` is never emitted). Base: every legal target.
    // Human play never consults it (the viewer asks the mode and target at resolution).
    virtual std::vector<int> EtbFightTargets(const GameState& s, int controller, const CardDefinition& def,
                                             const std::vector<int>& legal) const
    { (void)s; (void)controller; (void)def; return legal; }

    // APEX ALTISAUR'S FIGHT CHAIN (CardParams::etb_fight_up_to_one_opp_creature; ResolveAltisaurFights, SpellEffects.h).
    // `chains` is the engine's COMPLETE distinct-outcome list off the board the entry meets (AltisaurFightChains: every
    // sequence of opposing creatures the ETB fight and the enrage fights it raises can take, identity-folded). A
    // provider may only ORDER or RESTRICT it -- the decline ("up to one": no target) is always offered by the engine,
    // never removable here. Base: unchanged (engine order).
    virtual void AltisaurFightChainOrder(const GameState& s, int controller, int self_index,
                                         std::vector<AltisaurChain>& chains) const
    { (void)s; (void)controller; (void)self_index; (void)chains; }
    // Does an UNPINNED entry (a put path -- Natural Order, Call of the Wild, Ghalta --, a rollout leaf beyond the
    // horizon, the d0 runner) fight the FRONT of the ordered chain list? Base false: decline. USER 2026-11-11 on the
    // goldfish: "They do have creatures, but we would always decline the ability since killing them is useless." A duel
    // class answers true (DuelBase).
    virtual bool AltisaurFightsUnpinned() const { return false; }

    // EtbModalDefault -- the modal ETB's mode when NO searched pin rode the entry (a rollout leaf, a
    // put): 0 = the +1/+1 counter(s), 1 = the life. Only the beyond-horizon / non-cast fallback; a
    // searched cast always carries its own pin. Default: the life when the deck reads lifegain on the
    // battlefield (Accomplished Alchemist's X, a lifegain watcher), else the counter.
    // DATA-DRIVEN MODES (etb_modal_modes, Aether Channeler): the returned value is the MODE POSITION. Never the
    // bounce (it needs a target, and an unpinned bounce would pick one too): the draw while the library holds a card,
    // else the token, else the first non-bounce mode.
    virtual int EtbModalDefault(const GameState& s, int controller, const CardDefinition& def) const
    {
        const auto& modes = def.params.etb_modal_modes;
        if (!modes.empty())
        {
            using M = CardParams::EtbModalMode;
            const bool can_draw = controller >= 0 && controller < static_cast<int>(s.players.size())
                && !s.players[static_cast<std::size_t>(controller)].library.empty();
            int token = -1, other = -1;
            for (std::size_t i = 0; i < modes.size(); ++i)
            {
                if (modes[i] == M::Draw && can_draw) { return static_cast<int>(i); }
                if (modes[i] == M::Token && token < 0) { token = static_cast<int>(i); }
                if (modes[i] != M::BounceOtherNonland && other < 0) { other = static_cast<int>(i); }
            }
            return token >= 0 ? token : (other >= 0 ? other : 0);
        }
        return s.deck_reads_lifegain_in_play ? 1 : 0;
    }
    // Can Aether Channeler's "return ANOTHER target nonland permanent" have a target at the trigger? (See the
    // etb_modal_modes branch of EtbChoiceCandidates: a superset, used only to keep the mode off an empty board.)
    // THE GOLDFISH RESTRICTION IS A SOUND DOMINANCE FOLD, which is why it may live here rather than in a deck provider
    // (parent's W1-1 ruling on handoff Q4, 2026-12-24). Against the passive goldfish opponent (no duel class:
    // SearchesOpposingEtbTargets() false) an OPPOSING nonland permanent is never counted, so a board where only the
    // opponent's side holds a target offers the token and draw modes alone. The argument: the passive opponent never
    // attacks, blocks, casts or activates (its permanents are inert spawns; BounceTriggerLegal's opponent-side fold in
    // SpellEffects.h rests on the same fact), so returning one of them changes nothing about our turn-to-win -- the
    // bounce is a no-op for us -- while the token mode adds a 1/1 flier and the draw mode a card, each of which we are
    // free never to use. A no-op is weakly dominated by either, so no line is lost. [Draw can lose to an empty library;
    // the token mode is always there, so the fold still loses nothing.] IN THE DUEL (DuelBase overrides
    // SearchesOpposingEtbTargets() to true) every opposing nonland permanent counts, the mode is offered, and
    // BounceTriggerLegal keeps the opponent's side in the searched target set for this MANDATORY instance: tempo
    // removal of a real opponent's permanent is a real line there, so the fold does not apply.
    bool EtbModalBounceMayHaveTarget(const GameState& s, int controller, const CardDefinition& def) const
    {
        for (const Permanent& q : s.battlefield)
        {
            if (q.card.IsLand()) { continue; }
            if (q.controller_index == controller || SearchesOpposingEtbTargets()) { return true; }
        }
        if (controller < 0 || controller >= static_cast<int>(s.players.size())) { return false; }
        bool self_seen = false;
        for (const Card& c : s.players[static_cast<std::size_t>(controller)].hand)
        {
            if (c.IsLand()) { continue; }
            if (!self_seen && c.m_name == def.card.m_name) { self_seen = true; continue; }
            return true;
        }
        return false;
    }

    // EtbChosenKeywords -- "As this enters, choose two abilities from among first strike, vigilance,
    // and lifelink" (Rick, Steadfast Leader / Greymond, Avacyn's Stalwart; CardParams::
    // etb_choose_keyword_count / _menu). Returns the kChosenKw* bitmask to LOCK into
    // Permanent::chosen_keyword_mask -- exactly etb_choose_keyword_count bits from the menu.
    //
    // A PROVIDER ONE-OPTION choice, on the EtbChosenColor (Coldsteel Heart) precedent, NOT searched:
    // the human picks in the viewer (`choose_abilities`). The base rule prefers keywords the engine
    // has a LIVE reader for (lifelink -> CreatureHasLifelink, vigilance -> Combat's attack-tap) over
    // one with none (first strike: no reader, no blockers -- inert), menu order breaking ties. In the
    // Soldiers list the pairs differ only in our own life total. Recorded in analysis-soldiers.md as
    // awaiting USER sign-off (no-greedy rule: a provider one-option prune needs approval).
    virtual std::uint8_t EtbChosenKeywords(const GameState& s, int controller,
                                           const CardDefinition& def) const;

    // ReserveCreatureHold -- which of the turn's reservable mana CREATURES the whole-turn reserve
    // ladder (BatchPrepayMainCasts) should keep holding once the full "hold every dork" rung has
    // FAILED, i.e. when the bodies genuinely compete for mana. `crea_mask` is the battlefield-index
    // bitmask of every reservable untapped mana creature; return the subset worth holding hardest.
    // Consulted only under MTG_PUMP_TARGET_HOLD with live PlanTraits (see
    // docs/design/mana-order-and-reserve-overhaul.md layer 3); returning `crea_mask` unchanged is
    // "no narrowing" and reproduces the ladder exactly as shipped.
    //
    // Base rule (USER 2026-08-25: "with targeted pumps I would have the default only reserve the
    // pumped creature"): when the plan casts an own-creature pump, hold ONLY its projected target
    // (the body the pump lands on -- losing it to a mana tap wastes the trick); with no pump, no
    // narrowing. On a bodies-are-multipliers plan (a live copy magnet + a targeted trick -- the
    // former MirrorwingProvider override, generalised 2026-09-02 because the condition is
    // param-keyed and deck-agnostic) the narrowing is exactly wrong: EVERY untapped creature is a
    // copy target and an attacker, so keep holding the whole board. Byte-identical for any deck
    // without a copies_solo_targeted_spells magnet (the trait is then always false).
    virtual std::uint64_t ReserveCreatureHold(const GameState& s, const PlanTraits& t,
                                              std::uint64_t crea_mask) const
    {
        if (t.bodies_are_multipliers) { return crea_mask; }
        if (t.pump_target_card == 0) { return crea_mask; }
        std::uint64_t hold = 0;
        const int n = static_cast<int>(std::min<std::size_t>(s.battlefield.size(), 64));
        for (int i = 0; i < n; ++i)
        {
            if (((crea_mask >> i) & 1ull)
                && s.battlefield[static_cast<std::size_t>(i)].card.m_number == t.pump_target_card)
            { hold |= (1ull << i); }
        }
        return hold;   // may be 0: a non-mana-source target is never in the tap set anyway
    }

    // SpendOneShotsFreely -- flip the one-shot (§2b) hold OFF for this plan: true = let the payment
    // spend pay-sac one-shots (Treasures) like any ranked source, false = hold them whenever the
    // turn pays without them (the default doctrine: a spent one-shot is gone forever, a held one is
    // worth exactly one mana on any later turn). Consulted under MTG_ONESHOT_RESERVE; `t` may
    // legitimately be a default-constructed PlanTraits when no plan is in scope (per-payment path
    // outside an apply), which the base rule treats as "no reason to spend" -> hold.
    //
    // The go-off case (lump doc §9, USER: "Especially in Mirrorwing Treasures should be used
    // before creatures"): on a turn whose bodies are multipliers (a live copy magnet + a targeted
    // trick in the plan), a tapped creature forfeits its trick copy AND its swing while a cracked
    // Treasure costs one future mana -- so spend the one-shots freely and let the reserve keep the
    // bodies. Formerly a MirrorwingProvider override; generalised 2026-09-02 (the trait is
    // param-keyed -- copies_solo_targeted_spells x solo_target_trick -- so it is deck-agnostic and
    // false for every magnet-less deck, byte-identical by construction). On any other plan the
    // base doctrine holds: a spent one-shot is gone forever, a held one is worth exactly one mana
    // on any later turn -- and the dork it spares untaps anyway (the gi81 rule).
    virtual bool SpendOneShotsFreely(const GameState& /*s*/, const PlanTraits& t) const
    { return t.bodies_are_multipliers; }

    // OpponentLifegainUseful -- is making the OPPONENT gain life USEFUL to us right now? A
    // Grove-of-the-Burnwillows- style drip land (tap_opponent_lifegain) normally GIFTS the opponent life -- a
    // downside -- so the engine dodges the drip: a generic pip uses Grove's painless {C} mode and leftover
    // drip lands are NOT swept at end of main. A deck whose combo turns that gift into value flips this true,
    // and the two drip rules invert: Grove taps COLOURED (drips) even for a generic pip, and the sweep fires.
    // Anti-Lifegain returns true when a Tainted Remedy / Plague Drone is active (the gain is reversed into 1
    // damage); a Grove + Punishing Fire deck would return true too (the gain buys the Fire back). Default
    // false. NOTE: the rules-level lifegain->loss reversal in OpponentGainsLife stays keyed on RemedyActive
    // -- that is a FACT about the board, not a decision, so it is not routed through here.
    virtual bool OpponentLifegainUseful(const GameState& /*s*/, int /*controller*/) const { return false; }

    // SelfDamageUseful -- is damage to OURSELVES useful right now? The mirror of the hook above for
    // the Prevent Damage deck: a painland / Ancient Tomb / City of Brass tap normally COSTS life, so
    // the engine dodges it (a generic pip takes a painland's painless {C} mode). With Tamanoa out
    // ("whenever a noncreature source you control deals damage, you gain that much life") or Purity
    // (damage to you becomes lifegain) the hit is paid back -- and Vito / Dina turn the gain into
    // damage -- so a deck whose engine wants it flips this true: a generic pip then takes the
    // coloured, damaging mode, and the end-of-main pain sweep (TapPainSourcesIfUseful) taps leftover
    // lands. Consulted ONLY on a board with GameState::dmg_events_armed; the engine separately bounds
    // it by rules safety (dmgev::PaymentPainSafe -- never pay ourselves to 0 before the triggers
    // resolve). Default false: pain is a cost.
    virtual bool SelfDamageUseful(const GameState& /*s*/, int /*controller*/) const { return false; }

    // KeepFloor -- keep-floor: an archetype override that can FORCE the mulligan keep decision for a
    // hand the exhaustive keep table (or static rule) would otherwise misjudge. Consulted in the play
    // path (AIEngine::HandleMulligan) BEFORE the table, so ForceKeep overrides a table mulligan and
    // ForceMulligan overrides a table keep; Undecided (the default) falls through unchanged. This is a
    // provider HEURISTIC (empirically-backed, not a rules fact) -- e.g. the Treasure Hunt archetype
    // force-keeps a castable-TH hand that also holds a flood payoff. Base returns Undecided so every
    // deck (and the analyzer's reference/static keep path, which never consults a provider) is
    // byte-identical; only an overriding archetype changes any decision.
    virtual KeepGuard KeepFloor(const std::vector<Card>& /*hand*/, int /*mulligan_count*/,
                                bool /*on_the_play*/) const { return KeepGuard::Undecided; }
    // KeepFloorState -- KeepFloor with the game state (the whole deck is hand + library at the mulligan), so a
    // provider can decide the keep from its own HAND EVALUATOR against what a mulligan would give (the expected value
    // of a fresh 7 needs the deck). What AIEngine::HandleMulligan asks; the default forwards to KeepFloor, so every
    // provider that does not override it is byte-identical. Enchanted Evening's duel class answers from its discard
    // heuristic (ai/duel/EeHandEval.h, USER 2026-12-26).
    virtual KeepGuard KeepFloorState(const GameState& /*s*/, const std::vector<Card>& hand, int mulligan_count,
                                     bool on_the_play) const
    { return KeepFloor(hand, mulligan_count, on_the_play); }
    // BottomByProvider -- the London bottom chosen by the provider's own hand evaluator: true and `bottom` = the hand
    // indices to put on the bottom (`count` of them, in the order they go), consulted first in AIEngine::BottomCards
    // (after a forced replay and an external chooser, which keep control). Outside the search window (the mulligan
    // happens before turn 1). Default false: the exhaustive table / clairvoyant bottoming path, byte-identical.
    virtual bool BottomByProvider(const GameState& /*s*/, int /*count*/, std::vector<int>& /*bottom*/) const
    { return false; }

    // UseAccelPrefixCollapse -- Dragonstorm acceleration-prefix collapse gate. When true, TurnSolver's Solve
    // / EnumeratePlans odometer enumerates only the K+1 CHEAPEST-FIRST PREFIXES of the ritual accelerants
    // (actions with ritual_floating_mana > 0: Rite of Flame, Pyretic/Desperate Ritual, Seething Song,
    // Irencrag Feat) instead of their full 2^K powerset (see GroupChoiceNonPrefixAccel). A self-funding
    // ritual chain is cheapest-first-optimal -- for any storm count j the cheapest j accelerants dominate
    // every other size-j subset (same storm count, >= mana) -- so the reachable (storm, mana) frontier is
    // preserved while the go-off hand's combinatorial straggler collapses to linear. This is a HEURISTIC (it
    // changes which action masks are enumerated -> NOT byte-identical), so it lives in the archetype provider
    // and is opened by MTG_UNPRUNED (UnprunedGate::AccelPrefix) for the standing pruned-vs-unpruned A/B,
    // exactly like EnumGroupCap / SituationalCardRank. Base returns false -> every non-Dragonstorm deck (and
    // Dragonstorm under MTG_UNPRUNED) stays byte-identical; only DragonstormProvider opts in. See
    // docs/design/dragonstorm-search-pruning.md (Step 2).
    virtual bool UseAccelPrefixCollapse() const { return false; }

    // FungibleSacSourceCap -- how many INTERCHANGEABLE sac-for-mana sources (Treasure tokens, a pile
    // of identical Lotus/Black Lotus) CollectActions enumerates. N identical untapped Treasures are
    // fungible: cracking any k of them produces the same mana, so k is the only real decision and the
    // WHICH is noise -- but each source emits one Action per candidate colour and each multi-colour
    // source becomes its own odometer GROUP, so the plan space carries a (1+variants)^N factor for a
    // choice with N+1 distinct outcomes. Measured on Mirrorwing (USER sighting 2026-08-16): a rollout
    // board reached 63 untapped Treasures -- 126 SacForMana actions, a 3^63 group product -- because
    // Zada copies Gold Rush once per creature and a rollout never spends the tokens, so they simply
    // ACCUMULATE. Capping at K keeps the first K of each fungible class; the rest stay on the
    // battlefield and are re-enumerated at the NEXT breakpoint once some have been used (USER: "when
    // they are used and we have another breakpoint at that point we can use the remainder"), so no
    // mana is unreachable -- it is deferred, in the same doctrine as the deferred group waves.
    //
    // NOT byte-identical only where a board holds MORE than K identical untapped sac sources; every
    // deck in the suite that runs one (Dragonstorm's Lotus Bloom, FiveColour's conjured Lotus) is far
    // below the cap, so they are unaffected. USER 2026-08-16: "only combo decks might want more and we
    // can figure that problem out when we get to it" -- hence a provider hook rather than a constant.
    // MTG_SAC_DUP_CAP=N overrides (0 = uncapped) for a one-binary A/B.
    //
    // THE NUMBER IS DERIVED FROM THE LIMIT, NOT PICKED (USER 2026-08-16: "I would just do it in the
    // context of the gate -- i.e. how many do we need to ignore"). 64 is the engine's standing
    // bitmask width: the tap failure memo and the payable-mana cache both key a 64-bit source set,
    // and a sac source is a potential mana contributor to the same payment. So the cap is the number
    // that keeps a fungible class inside that width -- ignore only the excess, never more. USER on
    // why 64 is the right ceiling: "64 mana is enough for everything except infinite mana win lines".
    // A combo deck that genuinely wants an unbounded pile overrides this hook ("only combo decks
    // might want more and we can figure that problem out when we get to it").
    //
    // Deliberately a CAP and not an auto-float of the excess (the other option the user raised): for
    // this deck the Treasures are not merely mana, they are the Gold Rush pump SCALER
    // (pump_per_treasure_power, "+2/+2 for each Treasure you control"), so cracking a Treasure the
    // line does not need actively shrinks every later pump. At the magnitudes involved this is moot
    // (20 Treasures is already lethal), but dropping a choice is unconditionally safe where taking
    // one is not.
    virtual int FungibleSacSourceCap() const { return 64; }

    // UseSpliceCollapse -- Desperate Ritual SPLICE-count collapse gate. When true, TurnSolver's
    // CollectActions emits only TWO splice variants per same-named splice_onto_arcane copy -- the BARE cast
    // (k=0) and the position's MAX-CHAIN cast (k = N-1-pos, N = copies in hand) -- instead of the full
    // k=0..N-1 fan-out, and the odometer keeps only PREFIX selections of one family (bare-prefix OR max-chain
    // prefix) via SpliceCollapseViolated. Splicing keeps the revealed copies in hand and adds no storm, so
    // splice-then-cast is net-positive mana at the SAME eventual storm count -- the maximal splice chain
    // {N-1,...,N-m} dominates every other size-m assignment on mana (user's directive: "if you can afford to
    // splice you should; only search the bare line as a fallback when the spliced line can't be cast").
    // Collapses the go-off hand's ~N^N splice-count powerset (the residual atom after the accel / Lotus
    // prefix collapses) to the 2 dominant families. HEURISTIC (it drops the intermediate splice assignments
    // -> NOT byte-identical), so it lives in the archetype provider and is opened by MTG_UNPRUNED
    // (UnprunedGate::SpliceCollapse) for the standing A/B, exactly like AccelPrefix. Base returns false ->
    // every non-Dragonstorm deck (and Dragonstorm under MTG_UNPRUNED) enumerates the full splice fan-out
    // unchanged; only DragonstormProvider opts in.
    virtual bool UseSpliceCollapse() const { return false; }

    // WantsCastOrderingSearch -- cast-ORDERING search gate. When true, EnumeratePlansWithLand expands each
    // action set into the DISTINCT orderings of its non-sacrifice hand casts (deduped by end-of-phase state)
    // and the search scores each, committing the best via Plan::searched_order (the executor replays that
    // vector order -> lockstep). The archetype opt-in for the global MTG_SEARCH_ORDER knob. Dragonstorm's
    // combo turns leave a lot on the table under the fixed CastOrderRank (rituals@15/Irencrag@18/payoff@20)
    // -- a specific interleave (fund -> reducer -> discounted rest, or a Dragon hard-cast between rituals)
    // routinely beats the canonical bucket -- so letting the search FIND the order recovers it. Measured
    // (regression): d3 5.56->4.95, d5 5.36->4.82 (~0.55 turns) at ~+47% makespan. EXPENSIVE (applies each
    // tried ordering on a copy, k! capped at 120), so it lives in the archetype provider; base returns false
    // -> every non-Dragonstorm deck stays byte-identical. Also openable globally via MTG_SEARCH_ORDER /
    // MTG_UNPRUNED (UnprunedGate::SearchOrder) for the standing A/B.
    virtual bool WantsCastOrderingSearch() const { return false; }

    // PrunesAcceleratorWithoutPayoff -- payoff-prune gate (the ritual-guard's search-side analog; the user's
    // spec). A mana ritual is a ONE-TURN accelerant: its float empties at end of turn (identical to Hinata's
    // Reality Spasm untap). So a plan that casts a ritual but no PAYOFF -- a Dragon (creature), Dragonstorm
    // (tutor_to_battlefield), or Apex of Power (impulse_exile) -- burns the ritual for nothing (the mana has
    // no same-turn sink; storm count doesn't carry across turns). When true, both Solve::consider (leaf) and
    // EnumeratePlans (search branch list) DROP those accelerant-only subsets, focusing the search budget on
    // payoff lines. Deliberately NOT enabled for Hinata: there the ritual IS a useful mid-combo accelerant
    // (it powers a bigger cantrip/dig turn), so the same prune measured -0.05 tempo (see
    // docs/design/hinata-spasm-gate-rootcause.md). Dragonstorm has no such mana sink, so the prune should
    // net-help here. Base returns false -> byte-identical; only DragonstormProvider opts in.
    virtual bool PrunesAcceleratorWithoutPayoff() const { return false; }
    // PrunesRitualWithoutSpend -- the SPEND form of the payoff prune (first user: Shadowborn Apostle, USER 2026-11-05:
    // "We might want to prune rituals with no payoff like we have for other decks."). Where the Dragonstorm prune
    // names its payoffs by card role, this one counts ANY action of the subset that costs mana and is not itself a
    // ritual (a cast, a suspend with a cost, a paid activation) as the payoff: a subset that casts a ritual and
    // spends mana on nothing else floats the ritual's mana into the end of the phase, so the same subset without
    // the ritual (the card kept in hand) dominates it. Sound with continuations: a subset of rituals alone opens no
    // breakpoint, so nothing later in the phase can spend the float. Same call sites as the payoff prune (the
    // search's branch list and the greedy / rollout policy, lockstep) and the same MTG_UNPRUNED(payoffprune) gate.
    // Default false -> byte-identical.
    virtual bool PrunesRitualWithoutSpend() const { return false; }

    // CastCheapestFirstWithinTier -- within one CastOrderRank tier, cast same-tier MANA ACCELERANTS
    // cheapest-first by the action's ACTUAL cost. A ritual chain funds itself cheapest-first, so a dearer
    // accelerant attempted before a cheaper one may be unpayable and is then SILENTLY DROPPED
    // (CastSpellFromHand returns void) -- stranding the mana it would have produced and leaving the payoff
    // short (Dragonstorm d0 seed 8585 gi1578: led with Seething Song, floated 7, could not pay Dragonstorm's
    // 9, whole chain burned). Default ON (root). An earlier measurement had this default OFF "because at the
    // ROOT it regressed slivers/Hinata/Anti-Lifegain/Knights and cost 2 searched slowdowns" -- that
    // measurement predates the IsManaRitual restriction in CastOrderLess and was really measuring the
    // tie-break reordering CREATURES (Scourge/Lathliss ETB order), which cost is the wrong key for.
    // Restricted to accelerants it is inert for every deck that never holds two of them at once, so it is a
    // generic rule, not archetype tuning. A provider may still override to false;
    // MTG_LEGACY_CAST_TIER_ORDER=1 is the global hatch for a byte-identical A/B.
    virtual bool CastCheapestFirstWithinTier() const { return true; }

    // TopResolveOptIn -- this deck ships the tutor-to-TOP reset (MTG_TOP_RESOLVE, EngineFlags.h) as
    // its own default without flipping the global lever: every reader goes through
    // TopResolveActive(state) (DecisionProviders.h) = the global lever OR this opt-in, so the
    // executor and the rollout read one answer per game. StompySurprise opts in with its USER order
    // (the reset is half of that design). Default false -> byte-identical for every other deck,
    // including the other tutor_to_top decks (Enlightened Tutor, Giant Harbinger, Forerunner).
    virtual bool TopResolveOptIn() const { return false; }

    // Float-colour collapse for "add N mana of ANY ONE colour" effects (HEURISTIC, provider-owned; NOT
    // byte-identical). These effects emit one cast/sac variant PER candidate colour, and with several Lotus
    // Blooms + Apex in play the per-colour fan-out is the top enumeration driver (branch-stats: up to
    // ~590k plans in a single node). For a red-primary archetype the off-colours are almost never worth it:
    //   * ImpulseFloatColorRedOnly: Apex of Power always floats RED -- its mono-red chain never needs
    //     another colour, and one colour can't fund a multicolour card by itself.
    //   * RestrictSacColorsToHasteAndRed: Lotus Bloom floats RED unless a HASTE creature castable THIS turn
    //     (in hand, which includes Apex-staged exile cards) demands an off-colour -- the only time an
    //     immediate off-colour Dragon (Karrthus/Kolaghan) is worth the sacrifice. Most turns => RED only.
    // Both open to the full candidate set under MTG_UNPRUNED(SacColor). Base returns false -> the old
    // library-scoped, all-colour behaviour, byte-identical for every other deck.
    virtual bool ImpulseFloatColorRedOnly()       const { return false; }
    virtual bool RestrictSacColorsToHasteAndRed() const { return false; }

    // FoldSporeSourceIdentity -- opt IN to treating every interchangeable spore outlet as ONE POOL,
    // so the enumeration carries HOW MANY Saprolings to make and never WHICH body pays for them.
    // HEURISTIC, provider-owned, NOT byte-identical; see SporeSourcePoolEnabled() in EngineFlags.h
    // for the user's ruling and for why the lossless canonical-prefix fold measured inert here.
    //
    // Why this is the deck's single biggest enumeration axis rather than a tidy-up: the spore
    // activation costs NO mana and NO {T} (CR 302.6 restricts only {T} abilities), so it is the one
    // action in the deck that the mana supply does not bound -- K is bounded by counters/3. Mana is
    // what keeps every other deck's plan space finite. Measured on the label path
    // (docs/design/fungus-token-search-cost.md): 44.5% of ALL candidate mass carries a chosen_x and
    // it is almost entirely this activation -- `Thallid` 99,221 activations from 3 distinct physical
    // sources, `Thallid Shell-Dweller` 39,855 from 4. k interchangeable sources cost 2^k selections
    // to express the k+1 outcomes that actually differ.
    //
    // THE COUNT AXIS MUST SURVIVE. Pooling collapses the SOURCE, never K: the card data is explicit
    // that K is a real searched axis and not a greedy max ("holding three counters until a Doubling
    // Season resolves turns one Saproling into two, and Mycoloth's devour wants the bodies on the
    // battlefield BEFORE it enters"). A provider that folded to "pop everything" would lose lines
    // the deck is actually built around.
    virtual bool FoldSporeSourceIdentity() const { return false; }

    // DevourCountCandidates -- propose a SHORT list of devour counts (CR 702.81) in place of the
    // enumerator's full k = 0..(own creatures) fan. Return EMPTY to keep the full fan, which is the
    // base behaviour and therefore byte-identical for every deck that does not override this.
    //
    // WHY THIS IS A PROVIDER HOOK AND NOT A CAP IN THE ENUMERATOR. CollectActions' own comment says
    // it: "A generic cap here would be precisely the forbidden thing -- a non-provider limiter
    // picking a winner among real alternatives -- so if this fan proves too wide on a 40-token
    // board, the fix is a FungusProvider::DevourCountCandidates hook measured by the 5f unpruned
    // A/B." A cap is also the WRONG fix on the measurement: on fungus gi24's 239 s rollout the fan
    // is 87,702 enumerations x mean width 5.75 = 503,917 variants, and capping the width at 16
    // drops only 3.1% of them. The cost is frequency times a modest factor, not a fat tail, so
    // only a narrowing of the TYPICAL fan pays.
    //
    // AND THE PAYOFF IS SMALLER THAN THAT REASONING SUGGESTS -- measured 2026-09-23, ledger Round
    // 10g. Dropping 42.5% of the devour variants on the generation's WORST keep-rollout (238 s
    // single-threaded) bought 2.4% of its wall; searched play is wall-neutral. 503,917 variants was
    // a COUNT, not a cost: the odometer's prune bound was already discarding them cheaply, so
    // removing them earlier saves the enumeration and little else. The hook earns its place on
    // quality-neutrality (600 games, zero win-turn changes) plus a modest gain in the keep-rollout
    // regime -- NOT as a fix for the slow games, which remain unexplained.
    //
    // WHAT MAKES A SHORT LIST COHERENT AT ALL. Victims are picked by a fixed ranking
    // (SacExpendabilityRank, sorted, first k taken), so the variants are strictly NESTED --
    // V(0) subset V(1) subset ... subset V(own), each step eating exactly the next-most-expendable
    // body. It is a walk along ONE ranked ladder, not a subset space. Proposing a few k values is
    // therefore proposing a few points on a chain; proposing a few SUBSETS would not be meaningful.
    //
    // RULE 0b (USER BAR, 2026-08-14) GOVERNS THIS: narrowing k removes branches, so an override
    // survives only as the "reasoned dominance prune" shape -- an argument why the dropped branch
    // cannot be better, measurement confirming losslessness PER GAME rather than on the average, an
    // open switch, and user sign-off. An override that cannot make that argument must not be here.
    // Callers keep the full fan under MTG_UNPRUNED and under human play regardless.
    virtual std::vector<int> DevourCountCandidates(const GameState& /*s*/,
                                                   const CardDefinition& /*def*/,
                                                   int /*own*/) const
    { return {}; }

    // MultikickCounts -- the deck's short list of kick counts K (1..kmax) for a multikicker / squad cast
    // (Joraga Warcaller, Galadhrim Brigade). EMPTY = every K in 1..kmax (the base for every deck): the
    // unkicked cast (K = 0) is always emitted separately and is never prunable here. A provider may only
    // ORDER / RESTRICT; MTG_UNPRUNED=replicate (the shared count gate) and human play always get the full fan.
    virtual std::vector<int> MultikickCounts(const GameState& /*s*/, const CardDefinition& /*def*/,
                                             int /*kmax*/) const
    { return {}; }

    // HoldsSacLandBurn -- the deck's prune on a sacrifice-a-land burn spell (Shard Volley). A spell whose
    // additional cost is "sacrifice a land" spends a permanent mana source for a fixed lump of damage,
    // which in a goldfish is worth the same on any later turn. Asked by BOTH subset walks (Solve's
    // consider and EnumeratePlans', lockstep) for a payable subset holding such a cast whose projection
    // does NOT win this turn; true DROPS the subset. rescued_by_exception (may be null; MTG_SV_LETHAL_AUDIT)
    // is set when an exception kept a plan the plain rule would drop. Base false -> every deck keeps the
    // full plan set; BurnProvider holds Shard Volley (its definition carries the rule, the exceptions
    // and the measurement). A deck rule, so it lives in the deck's provider (USER 2026-10-14).
    virtual bool HoldsSacLandBurn(const GameState& /*s*/, const std::vector<Action>& /*cands*/,
                                  const std::vector<int>& /*sel*/, bool* /*rescued_by_exception*/) const
    { return false; }

    // SacForManaOnlyIfNeeded -- the deck's hold on a battlefield sacrifice-for-mana (cands[j], a
    // SacForMana: Generator Servant, Lotus Bloom) that the subset's own casts do not NEED. Asked by the
    // search's subset walk (EnumeratePlans) for each selected SacForMana of a subset that passed every
    // other gate and does NOT win this turn (the walk's own projection; a winning plan is never
    // dropped). Solve's greedy never picks such a subset over its no-sacrifice sibling, so it does not
    // ask (see SubsetSpendsUnneededSacForMana). True asks the engine to drop the subset when every OTHER selected
    // action stays payable without that sacrifice, paid the way the executor pays it
    // (SubsetPayableAsExecuted). The provider names only WHICH sacrifice it holds; "needed" is the
    // engine's payer's answer, so a sacrifice that funds the line (ramp) is never touched, and the
    // sibling subset -- the same casts with the source kept -- is enumerated beside it. Never asked in
    // human play (the viewer's menu keeps every plan). Base false -> every deck byte-identical.
    // NivMizzetComboProvider: the USER's Generator Servant rule (MTG_NIV_SERVANT_FIREMIND_ONLY).
    virtual bool SacForManaOnlyIfNeeded(const GameState& /*s*/, const std::vector<Action>& /*cands*/,
                                        const std::vector<int>& /*sel*/, int /*j*/) const
    { return false; }

    // RestrictorSubsetWasted -- the deck's prune on a cast RESTRICTOR (a card with max_casts_after:
    // Irencrag Feat, "you can cast only one more spell this turn"). Asked by BOTH subset walks for each
    // restrictor cands[j] in a subset that is already legal (no more followers than allowed); true marks
    // the subset as WASTING the restrictor, and the walk drops it unless its projection wins this turn
    // (a winning plan is never dropped). pool_total = the mana the walk paid from. Asked only on decks
    // whose play order IS their CastOrderRank (not the ordering-search decks). Base false; HinataProvider
    // carries the USER's Irencrag rule (MTG_IRENCRAG_WASTE). Moved out of the engine 2026-10-14 (USER).
    // `arranged`: the subset's casts in the REALISED order (the comparator + ArrangeCastOrder, as both
    // apply worlds take them) when RestrictorFollowsArrangement says the deck places its restrictor
    // set-level; nullptr otherwise (followers are then the casts ranked after it).
    virtual bool RestrictorSubsetWasted(const GameState& /*s*/, const std::vector<Action>& /*cands*/,
                                        const std::vector<int>& /*sel*/, int /*j*/, int /*pool_total*/,
                                        const std::vector<int>* /*arranged*/) const
    { return false; }

    // XCastBelowMax -- the deck's prune on an {X} cast (cands[j]) whose X leaves mana the plan does not
    // use. Asked by BOTH subset walks for each selected X cast of a subset that is already legal; true
    // drops the subset unless its projection wins this turn (a winning plan is never dropped).
    // pool_total = the mana the walk paid from. Base false -> every deck byte-identical.
    // LifegainHeliodComboProvider: the USER's Walking Ballista rule (MTG_LHC_BALLISTA_X).
    virtual bool XCastBelowMax(const GameState& /*s*/, const std::vector<Action>& /*cands*/,
                               const std::vector<int>& /*sel*/, int /*j*/, int /*pool_total*/) const
    { return false; }

    // RevealOutletPinned / RevealOutletPin -- a deck that PLACES its reveal outlet's activation (Martyr of
    // Sands) instead of searching its position (TurnSolver::RevealOutletSlot's fan). Pinned: every outlet
    // of every enumerated plan (breakpoint continuations included) gets ONE position, in place --
    // RevealOutletPin's choice: 0 = before every cast, 1 = right after the plan's last "whenever you gain
    // life" cast. A source the plan CASTS enters at a site-9 breakpoint, so position 0 of the continuation
    // derived there is right after that cast. Base: not pinned (the fan). LifegainHeliodComboProvider:
    // MTG_LHC_MARTYR_PIN.
    virtual bool RevealOutletPinned() const { return false; }
    virtual int  RevealOutletPin(const GameState& /*s*/, const std::vector<Action>& /*plan_actions*/) const
    { return 0; }
    // RevealOutletFirstWhenOut -- an UNPINNED deck whose reveal outlet, when its source has been on the battlefield
    // since the turn began, is sacrificed BEFORE the plan's casts whenever the plan casts a card of the outlet's
    // colour, in place of the searched position fan for that plan -- and only when that order pays (both pre-cast
    // passes ask TurnSolver::RevealOutletPrecastSkip; an unpayable one runs trailing). A source cast this turn keeps
    // the fan. Base false. MartyrLifegainProvider: MTG_MARTYR_SAC_FIRST (USER 2026-11-13).
    virtual bool RevealOutletFirstWhenOut() const { return false; }

    // RestrictorFollowsArrangement -- does this deck's ArrangeCastOrder PLACE its cast restrictor (a set-level
    // position rather than a rank)? Then both subset walks count the restrictor's followers -- the
    // max_casts_after legality, RestrictorPrePayable's pre-set and RestrictorSubsetWasted's follower -- in the
    // ARRANGED order (the comparator + ArrangeCastOrder: exactly what both apply worlds realise), so legality
    // and realisation cannot split. Base false -> the rank count, byte-identical. HinataProvider: the USER's
    // Irencrag rule, "it is always second last" (MTG_HINATA_IREN_SECOND_LAST).
    virtual bool RestrictorFollowsArrangement(const GameState& /*s*/) const { return false; }

    // HoldCastUnlessLethal -- a cast the deck HOLDS unless the plan that casts it wins THIS turn. Asked
    // once per candidate by BOTH subset walks (Solve's consider and EnumeratePlans', lockstep); a subset
    // holding a flagged cast whose projection is not lethal -- the walks' own `wins`: every cast's
    // direct damage + this turn's attack, on a subset that already passed payability -- is dropped,
    // exactly the HoldsSacLandBurn shape. This is how a "keep it for the combo" rule asks "does casting
    // it now win?" with the engine's own damage and payability machinery rather than a private
    // estimate (Hinata's lone Crackle, MTG_HINATA_HOLD_LETHAL_BURN: a Magma Opus or Soulfire co-cast
    // can make the turn lethal). Base false -> every deck is byte-identical.
    virtual bool HoldCastUnlessLethal(const GameState& /*s*/, const CardDefinition& /*def*/) const
    { return false; }

    // GreedyHoldsCombatTricksForLethal -- BEYOND-HORIZON POLICY ONLY (TurnSolver::SolveUncached, the d0 runner
    // and the playout past the horizon; never EnumeratePlans, so no searched frame is touched). True: the
    // greedy walk credits each subset's solo-target trick stack and turn-face-up flips on their recipients
    // into its this-turn win projection (GreedyTrickStackCredit), and HOLDS a trick whose whole payload is
    // this turn's combat -- and a flip of a face that sacrifices itself at end step -- unless the subset
    // projects lethal (GreedyHeldTrick). For a deck whose pumps multiply (doublers, double strike, a
    // per-targeting watcher) on ONE kill turn. Base false -> every deck is byte-identical. MorphProvider.
    virtual bool GreedyHoldsCombatTricksForLethal() const { return false; }


    // ScaledCastVariants -- SCALED-CAST variants: for a spell whose cost depends on how much output it
    // commits, the candidate (opponent-face damage, cost) levels to branch on. This is the DIVIDED-damage
    // analogue of XCandidates: Magma Opus deals 4 damage divided among any number of targets, and committing
    // more of it to the opponent's FACE leaves fewer distinct spread/tap targets for Hinata's per-target
    // discount -- so more face costs more mana, exactly like paying more for a bigger {X}. The engine emits
    // one mutually-exclusive cast per returned variant and the plan enumerator picks per affordability +
    // value, so with several scaling spells in hand (a Crackle {X} + a Magma face) the SEARCH allocates the
    // spare mana across them (Crackle's X moves in 3-mana steps, Magma's face in 1-mana steps, so the
    // fine-grained face soaks up mana the coarse X cannot). The archetype owns the WHOLE model -- which
    // levels, and what each costs; every card-specific number lives in the provider -- while the engine keeps
    // only the emit/thread/resolve MECHANISM (the committed face rides to resolution and is dealt to the
    // opponent). Base returns {} -> the spell's normal single-line cast (byte-identical for every other
    // deck/card); only an archetype with a scaling card returns variants, and only when its model is enabled.
    // The search still picks by default; a provider may narrow the set as a heuristic (like XCandidates
    // does).
    virtual std::vector<ScaledCastVariant>
    ScaledCastVariants(const GameState& /*s*/, const CardDefinition& /*def*/) const { return {}; }

    // ---- Ported engine built-ins (2026-08-01 audit) ------------------------------------------
    // Each of the hooks below replaces a rule that was hard-coded in the engine with no provider
    // involvement at all -- found by auditing the g_play_* human-play choosers, which mark exactly
    // the points where a human must be able to override an engine default. Every base
    // implementation reproduces the historical rule EXACTLY, so adding them is byte-identical; the
    // point is ownership first, review and branching second (see
    // docs/design/engine-heuristics-to-providers.md).

    // CombatCheatCandidates -- Goblin Lackey: "whenever this deals combat damage to a player, you MAY
    // put a <subtype> permanent card from your hand onto the battlefield." WHICH card (or decline) is
    // a real choice, and it is NOT a cast: it is free, and it resolves during the combat-damage step,
    // so the put permanent is summoning-sick and cannot attack this turn. That makes it the same
    // KIND of decision as an Aether Vial deploy -- "which permanent do I want on board going
    // forward" -- rather than "what is the biggest thing I can sneak in".
    //
    // Returns hand indices in PREFERENCE order; index 0 is what a non-branching caller takes, so
    // returning ONE index decides it with no branch. Empty == decline the "may".
    //
    // The base implementation is the engine's historical rule -- highest MV, ties by power, then by
    // card number -- so a provider that does not override behaves exactly as before. Highest-MV is a
    // reasonable default and is usually right; it is offered FIRST precisely so that a search over
    // this axis inherits it as the tie-break winner (defect class 3: strict improvement means the
    // first-enumerated option owns every tie).
    virtual std::vector<int> CombatCheatCandidates(
        const GameState& s, int controller, const CardDefinition& source,
        const std::vector<int>& hand_indices) const;

    // EtbDigCandidates -- ETB "look at the top N, you may reveal a <subtype> card and put it into your
    // hand" (Acclaimed Contender). Returns indices INTO `examined` in PREFERENCE order, restricted to
    // `legal` (the subtype-matching looks); index 0 is what a non-branching caller takes. Empty ==
    // take nothing (it is a "may").
    //
    // The base implementation is the historical rule: the FIRST legal match in look order. That rule
    // is poor and is retained only for byte-identity -- look order is library order, i.e. shuffle
    // order, so which Knight you take is effectively random among the matches. It is the same defect
    // as "first land in hand order" in the cleanup-discard rule: a ranking that is really insertion
    // order. Providers should override; see docs/design/engine-heuristics-to-providers.md.
    virtual std::vector<int> EtbDigCandidates(
        const GameState& s, int controller, const std::vector<Card>& examined,
        const std::vector<int>& legal) const;

    // EtbDigSearchWidth -- how many of EtbDigCandidates' entries the searched ETB-dig axis scores
    // (INCLUDING index 0). 0 == the engine default (3, the Knights-measured knee; see
    // EtbDigAxisWidth in TurnSolver.cpp). MTG_ETBDIG_WIDTH overrides every provider for the A/B.
    // Provider-owned: the useful breadth is a per-deck fact.
    virtual int EtbDigSearchWidth() const { return 0; }

    // ReplicateCounts -- Hatchery Sliver replicate: which token-copy counts the SEARCH may branch
    // over for this cast (a PRUNE of 0..kmax; each count is priced into the cast's own bill, so an
    // unaffordable one is never a plan). EMPTY = every count, the default. Entries outside
    // 0..kmax are ignored. Human play and MTG_UNPRUNE=replicate always see the whole fan.
    //
    // Provider-owned because which counts are worth searching is a PER-DECK fact, not an engine
    // truth (the pre-2026-09-30 engine took the greedy max at resolution). Max is usually right for
    // slivers -- one-drops and lords, where an extra body is almost always the best use of the
    // mana -- but not when a copy competes with a co-planned cast. Unlike firebreathing (whose pool is a
    // by-value copy, making greedy-max provably dominant), replicate taps REAL sources:
    // MTG_REPLICATE_TRACE measured 59 of 189 replicate events squeezing at least one hand card out of
    // affordability, so the pool is genuinely contended.
    virtual std::vector<int> ReplicateCounts(const GameState& /*s*/,
                                             const CardDefinition& /*def*/, int /*kmax*/) const
    {
        return {};
    }

    // ReplicateTopCountOnly -- a PRUNE over whole plans, the per-plan form ReplicateCounts cannot
    // express: of the plans EnumeratePlans keeps that differ ONLY in their pinned replicate counts,
    // search just the one whose counts, read in CAST ORDER, are largest -- "as many copies as the mana
    // left after the plan's other casts pays", the earliest-cast replicate first. Every member of the
    // group is a plan the enumeration already found payable, so the survivor is a real line and the
    // count is the plan's own (the whole-turn bill priced it, Hivepool's affinity for the copies
    // included), not a resolution-time greedy. LOSSY by design (a line that wants FEWER copies -- mana
    // saved for an activation -- is not searched); the deck opts in. false = every count, the default.
    // Human play and MTG_UNPRUNE=replicate always see every count.
    virtual bool ReplicateTopCountOnly(const GameState& /*s*/) const { return false; }
    // The fold ALSO keeps, per untapped manland that was on the battlefield at the start of the turn, the top count
    // among the plans whose cast bill leaves that manland its own mana plus its animate cost (THE MANLAND RESERVE,
    // TurnSolver.cpp; adopted always-on USER 2026-11-04), so the "fewer copies so Mutavault attacks" line is searched.

    // ---- Remaining engine built-ins, ported byte-identically -----------------------------------
    // Every hook below returns candidates in PREFERENCE order with index 0 equal to the historical
    // inline pick, so a non-branching caller is unchanged. Several of these base rules are known to
    // be weak (see the individual notes and engine-heuristics-to-providers.md); they are preserved
    // as-is here because the port must not move play. Fixing them is the next step, per rule.

    // LightPawsAuraCandidates -- Light-Paws, Emperor's Voice: which Aura the on-cast trigger fetches
    // onto the battlefield attached to her. `legal` is library indices already filtered to the legal
    // fetches (MV <= the cast Aura's, a name you do not already control, enchant restriction
    // satisfied); return them ranked, or {} to decline (it is a "may search").
    //
    // Provider-owned because this is a TUTOR, and every other tutor in the engine already routes
    // through TutorCandidates -- this one was the exception. The base rule ranks by the power the
    // Aura would REALIZE if attached now (scaling Auras counted against the live board), which is a
    // genuinely good rule; it is deck-agnostic and stays the default.
    virtual std::vector<int> LightPawsAuraCandidates(
        const GameState& s, int controller, const Permanent& lightpaws,
        const std::vector<int>& legal) const;

    // RetraceDiscardCandidates -- retrace (Throes of Chaos) casts from the graveyard by discarding a
    // LAND as an additional cost. Which land, as hand indices in preference order.
    //
    // The base rule is the historical FIRST land in hand order -- i.e. insertion order, the same
    // arbitrary-ranking defect as rule 1 of the cleanup discard. Lands are not fungible; this wants
    // a real ranking (ManaSourceRank is already provider-owned and is the obvious input).
    virtual std::vector<int> RetraceDiscardCandidates(
        const GameState& /*s*/, int /*controller*/,
        const std::vector<int>& hand_land_indices) const { return hand_land_indices; }

    // SacrificeLandCandidates -- "as an additional cost to cast this spell, sacrifice a land"
    // (Shard Volley). Battlefield indices in preference order.
    //
    // Base rule: the first TAPPED land (already spent this turn, so sacrificing it costs no mana
    // now), else the first land. The tapped-first half is sound; the fallback is hand-order
    // arbitrary again.
    virtual std::vector<int> SacrificeLandCandidates(
        const GameState& s, int controller, const std::vector<int>& land_indices) const;

    // BounceLandCandidates -- a Karoo bounce land (Izzet Boilerworks) returns one of your lands to
    // hand as it enters. Battlefield indices in preference order; never empty (the bounce is
    // mandatory, and the Karoo itself is the forced fallback when it is the only land).
    //
    // Base rule, lexicographic: never bounce another Karoo (replaying it just triggers another
    // bounce), prefer an already-TAPPED land (spent this turn -> no mana lost), prefer one that
    // re-enters UNTAPPED. That is a well-reasoned rule; it is provider-owned for ownership, not
    // because it looks wrong. Under MTG_BOUNCE_UNTAPPED_FIRST (KarooTapInResponseOn) the returned
    // land is tapped for mana in response when it can be (KarooBounceFloatable), so an untapped
    // floatable land joins the tapped ones in the no-loss tier and the land that RE-ENTERS UNTAPPED
    // wins (USER 2026-10-06: bounce the Orchard, not the Monastery that re-enters tapped).
    virtual std::vector<int> BounceLandCandidates(
        const GameState& s, int controller, int self_index,
        const std::vector<int>& legal) const;

    // LandSearchPickOrder -- the LAND-SEARCH pick list (core/LandSearch.h LandSearchPicks: Rampant
    // Growth, Cultivate, Search for Tomorrow, Evolving Wilds, Myriad Landscape, Khalni Heart
    // Expedition, Primeval Titan). Each entry is ONE complete pick -- class-representative land names,
    // the battlefield entries first, then the `to_hand` hand entries -- already identity-folded and
    // collapsed to the maximal picks (both sound; see that header). The provider ORDERS the list in
    // place: entry 0 is the default for every path with no searched pin (the d0 runner, rollout leaves
    // beyond the horizon, the human's preselection), and the SEARCH branches over every entry
    // (Plan::land_search_pins / attack_land_search_choice / upkeep_land_search_choice are ranks into
    // this order). ORDER ONLY -- a provider must never drop or add an entry here (no width is
    // adopted; a narrowing would need its own named, A/B-measured hook).
    //
    // Base rule (out-of-line, deterministic): the picks that supply the most colours we NEED and LACK
    // first -- "need" = the coloured pips of the nonland cards in hand, "lack" = no permanent we
    // control produces that colour -- then the picks with more lands, then the generator's own
    // (name) order. A disclosed heuristic for the DEFAULT only; it decides nothing the search sees.
    // `basic_only` / `share_land_type` are the search's own spec flags (LandSearchSpec), so a provider
    // can tell a Myriad Landscape pair (share_land_type) or a Primeval Titan pick (any land) from a
    // plain basic fetch; both are already in the memo key (core/LandSearch.h, landsearchmemo::Key).
    // `subtype` (SubtypeRegistry id, kNone = none) is the "<Subtype> card" filter (Nature's Lore: Forest),
    // also in the memo key: an any-land search is !basic_only AND no subtype.
    virtual void LandSearchPickOrder(const GameState& s, int controller, int count, int to_hand,
                                     bool basic_only, bool share_land_type, std::uint16_t subtype,
                                     std::vector<std::vector<std::string>>& picks) const;
    // LandSearchPickOrderKey -- EVERYTHING LandSearchPickOrder reads from the STATE (beyond the pick
    // list it is handed), folded into one 64-bit key, so core/LandSearch.h can MEMOIZE the ordered list
    // (LandSearchPicksMemo). Every land search re-ran the generator and this order at resolution; on a
    // heavy Landfall game that was ~20% of the whole game's time (perf, seed 788). The memo is EXACT:
    // a hit returns precisely the list a fresh call would build, so play is byte-identical.
    // CONTRACT: a provider that overrides LandSearchPickOrder MUST override this too, folding in every
    // state input its order reads -- or return false, which disables the memo for that provider. The
    // memo key also carries the provider's dynamic type, so two providers never share an entry.
    // Base rule: the order reads only the colours we NEED and LACK (see LandSearchPickOrder); under
    // MTG_FETCH_RANK_PIPS also the fetch ranking's matching gains and demand (bits 22..27, 33..63, set only
    // while the lever is on, so an overriding provider's own bits 5..21 never collide).
    virtual bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const;
    // ---- TRENCH GORGER's "search your library for any number of land cards, exile them" (Sea Creatures I6) --------
    // core/LandSearch.h ExileLibraryLandsMenu builds the ENGINE menu over the library's land CLASSES (copies and
    // behavioural twins folded, LandSearchClasses): each entry is a KEEP vector (copies of each class left in the
    // library; the rest are exiled, base P/T = the number exiled). Its blocks: keep nothing (exile ALL, the front),
    // keep one land of each class, EVERY keep-two, keep-j for j = 3 .. L-1 (the nested provider-ordered round-robin
    // prefix -- a DISCLOSED lossy shape, one entry per count), then keep everything (search and exile 0 -> 0/0, it
    // dies). The searched DECLINE (no search, no shuffle, the printed base) is the pin kLandSearchPinMask, offered
    // while `decline_offered` holds. Human play never reads any of this (the dig yes/no + dragon multi-pick).
    //
    // ExileLibraryLandsKeepOrder -- ORDER ONLY: a permutation of class indices (`class_defs`, one representative
    // definition per class, sorted by name) giving the order lands are KEPT in blocks 1 and 3. Base rule (out of
    // line): non-fetch before fetch, untapped before tapped, more colours produced first, basic before nonbasic,
    // then name. Deterministic and independent of library order.
    virtual std::vector<int> ExileLibraryLandsKeepOrder(const GameState& s, int controller,
                                                        const std::vector<const CardDefinition*>& class_defs) const;
    // RestrictExileLibraryLandsMenu -- RESTRICT the menu the AUTONOMOUS world searches (the pin fan, the front the
    // playout beyond the horizon and the d0 runner take). `keep` holds the engine's entries (entry 0 = the front);
    // a provider may only REMOVE entries or clear `decline_offered`. An EMPTY `keep` makes the DECLINE the front
    // (the only option, whatever `decline_offered` says). Base: drop the keep-everything entry (search and exile 0:
    // the creature dies as a 0/0 and the library is reshuffled -- dominated by declining, which keeps the printed
    // body and the library, but for the clairvoyant value of a reshuffle; no dies / graveyard payoff exists in a
    // list that holds one today -- re-argue if one is added). MTG_UNPRUNE=gorgerzero keeps it.
    virtual void RestrictExileLibraryLandsMenu(const GameState& s, int controller, const std::vector<int>& copies,
                                               std::vector<std::vector<int>>& keep, bool& decline_offered) const;
    // LandSearchPickWidth -- the land-search NARROWING the contract above reserves for its own named
    // hook: how many LEADING entries of the ordered pick list the AUTONOMOUS world keeps (the search's
    // pins, the d0 runner, rollouts, the executor). core/LandSearch.h truncates the list to it, so
    // every consumer -- in-plan / attack / upkeep pins, the land-put credit classes, the Karoo picks --
    // narrows in lockstep. Human play never narrows (the human answers the tutor_etb prompts) and
    // MTG_UNPRUNE=landpick lifts it for the standing pruned-vs-unpruned A/B. It may read ONLY what
    // LandSearchPickOrderKey keys (the result is memoized with the list). Base: no narrowing.
    virtual int LandSearchPickWidth(const GameState& s, int controller, int count, int to_hand,
                                    bool basic_only, bool share_land_type, std::uint16_t subtype,
                                    const std::vector<std::vector<std::string>>& picks) const
    { (void)s; (void)controller; (void)count; (void)to_hand; (void)basic_only; (void)share_land_type;
      (void)subtype; return static_cast<int>(picks.size()); }
    // FetchLandSearchPickWidth -- LandSearchPickWidth's twin for a FETCHLAND's land search (a two-subtype
    // spec, e.g. Flooded Strand's "a Plains or Island card": the held activation, the crack-then-cast
    // enumeration, the d0 runner and rollouts). LandSearchPickWidth / LandSearchAdmitsLand are deliberately
    // NOT consulted for such a spec (25261417f: hooks written for one-subtype searches must not narrow a
    // fetch), so a deck that wants its held cracks narrowed like its crack-on-play fan
    // (FetchSearchCandidates) says so here. Same contract as LandSearchPickWidth: keep the LEADING entries
    // of the ordered list; autonomous play only (human play and MTG_UNPRUNE=landpick never narrow); read
    // ONLY what LandSearchPickOrderKey keys plus the list itself (the result is memoized). Base: none.
    virtual int FetchLandSearchPickWidth(const GameState& s, int controller,
                                         const std::vector<std::vector<std::string>>& picks) const
    { (void)s; (void)controller; return static_cast<int>(picks.size()); }
    // LandSearchFetchPickOrder / LandSearchFetchPickWidth -- the same ORDER and NARROWING for a FETCHLAND-shaped
    // search ("a <subtype> or <subtype_alt> card", LandSearchSpec::subtype_alt set: a battlefield fetchland's
    // activation, Karametra's cast trigger). ONE list serves both routes of a battlefield fetchland (USER
    // 2026-11-14, "We should obviously use the same heuristic that just grabs Stomping Ground"): its
    // ACTIVATION (in-plan pins, crack-first roots) and its ON-PLAY resolution at the land drop
    // (OnPlayFetchCandidates, DecisionProviders.h) both read LandSearchPicksMemo. Base: the land-search
    // order above with no subtype (exactly what this spec read before these hooks existed) and no narrowing,
    // so every provider that does not override them is byte-identical. A provider whose fetch ranking is a
    // reviewed doctrine overrides both (and keys or declines the memo, LandSearchPickOrderKey's CONTRACT).
    // Same contexts as above: the width is autonomous play only (human play / MTG_UNPRUNE=landpick never
    // narrow). Subtype ids are SubtypeRegistry ids (0 = none).
    // MTG_FETCH_RANK_PIPS (heurarm FETCH_RANK_PIPS; out-of-line in DecisionProviders.cpp): the base then RANKS the
    // picks deliberately (USER 2026-11-14: "getting a shock over a basic is usually what we want to do anyway. The
    // only exception is if we have no shocks in the colour our line needs."): (1) the land adds a pip to a
    // SIMULTANEOUS matching of this turn's castable hand spells' pips against our sources (one pip per source),
    // (2) the plain rule's needed-and-lacked cover, (3) a dual (two or more colours) over a basic, (4) the
    // castable-demanded colours it makes, (5) name -- never library order (GenericProvider's legacy list arrives
    // in library order). Providers with their own land-search doctrine (Cyclone, Landfall, Landfall Elementals)
    // override this to their plain LandSearchPickOrder; the provider-ranked fetches (Anti-Lifegain, Five Colour,
    // Morph) override it with their FetchCandidates ranking.
    // Its state inputs are in the base LandSearchPickOrderKey.
    virtual void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand,
                                          bool basic_only, bool share_land_type, std::uint16_t subtype,
                                          std::uint16_t subtype_alt,
                                          std::vector<std::vector<std::string>>& picks) const;
    virtual int LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand,
                                         bool basic_only, bool share_land_type, std::uint16_t subtype,
                                         std::uint16_t subtype_alt,
                                         const std::vector<std::vector<std::string>>& picks) const
    { (void)s; (void)controller; (void)count; (void)to_hand; (void)basic_only; (void)share_land_type;
      (void)subtype; (void)subtype_alt; return static_cast<int>(picks.size()); }
    // LandSearchAdmitsLand -- the same narrowing at the CLASS level: may the autonomous world's pick hold
    // this land at all? Applied BEFORE the maximal-pick walk, so the picks are re-formed without the
    // rejected lands -- "up to N" then reaches a smaller complete pick, or none (the search finds
    // nothing) -- instead of every pick pairing an admitted land with a rejected one. Gated exactly like
    // LandSearchPickWidth (human play and MTG_UNPRUNE=landpick never narrow). It may read ONLY the land's
    // definition and the spec flags: the memo key carries the provider's type and the pruned bit, not
    // this answer. Base: every legal land.
    virtual bool LandSearchAdmitsLand(const GameState& s, int controller, int count, int to_hand,
                                      bool basic_only, bool share_land_type, std::uint16_t subtype,
                                      const CardDefinition& land) const
    { (void)s; (void)controller; (void)count; (void)to_hand; (void)basic_only; (void)share_land_type;
      (void)subtype; (void)land; return true; }

    // LandEntrySpotsRule -- does this deck rule WHERE its land entries go around its landfall sources?
    // When true (and the land-pick prune is in force: not human play, not MTG_UNPRUNE=landpick), the plan
    // enumeration emits the land drop only FIRST or at its LATEST payable position up to after the last
    // landfall source (Plan::land_slot; the in-between positions are dropped, and only where the
    // payable-prefix probe ran), and no land-search ACTIVATION position twins (Plan::land_search_act_slot)
    // -- the activations stay in the trailing pass. Landfall's USER rule. Base: false (every spot).
    virtual bool LandEntrySpotsRule(const GameState& s) const { (void)s; return false; }
    // KarooEntryObserver -- the PRUNE on the Karoo drop's searched POSITION (MTG_KAROO_POSITION;
    // Plan::land_slot <= -2, TurnSolver::KarooSlotCounts). The engine's axis is "play the Karoo right
    // BEFORE the r-th counted cast-section action" (a hand cast, a graveyard cast or a Vial put) besides
    // the after-the-casts default; human play and MTG_UNPRUNE=landpick count EVERY such action (every
    // legal point). In autonomous search an action counts only when this returns true, so the drop is
    // offered right before each OBSERVER of the land entering and nowhere else.
    //
    // MAY READ ONLY the action's card definition and per-game DECK constants: the enumeration counts
    // over plan.actions on the node's state and both applies count again at dispatch on mid-plan states,
    // so anything that changes during the turn would make position r mean different points in the two
    // worlds.
    //
    // Base -- SOUND, by this argument. Moving the Karoo from after the casts to before cast c changes
    // what the casts see in exactly three ways: (1) a land has ENTERED by the time c resolves; (2) any
    // landfall trigger the Karoo fires has resolved before c; (3) the land the bounce returns left the
    // battlefield earlier. (3) never helps: the bounce victim is still chosen from the same lands (all of
    // ours), an untapped victim is tapped for mana in response (MTG_BOUNCE_UNTAPPED_FIRST), and a land on
    // the battlefield pays anything its floated mana could, so the later point offers every mana and
    // every victim the earlier one does -- and when nothing between the two points observes (1) or (2),
    // the later point (after the casts) is at least as good. Hence an action is an observer iff
    //   * its resolution reads the land-entry CONDITION (landfall_damage -- Searing Blaze;
    //     cast_lifegain_landfall -- Rest for the Weary): the 8-life line this axis exists for, or
    //   * the deck holds a LANDFALL TRIGGER (GameState::deck_has_landfall, Bloodghast's graveyard one
    //     included): its payload (tokens, counters, life, quest counters, a returned Bloodghast) lands
    //     before c and c may read it (a creature count, a power threshold, life gained this turn). Not
    //     narrowed per payload -- every cast counts, which keeps the prune sound at the price of the
    //     axis's full width in a landfall deck.
    // DISCLOSED BOUNDARY of (3): a cast that reads our HAND (a random discard, a discard-a-land cost, a
    // hand-size count) sees the returned land earlier. No Karoo deck in the suite holds one whose answer
    // the earlier point could improve; a deck that does should override this (or run MTG_UNPRUNE=landpick).
    virtual bool KarooEntryObserver(const GameState& s, const CardDefinition& def) const
    {
        if (def.params.landfall_damage > 0 || def.params.cast_lifegain_landfall > 0) { return true; }
        // BLOOD SUN changes HOW a land enters (a Karoo played after it enters untapped and bounces nothing), so the
        // Karoo before / after it is a real choice -- an observer in the sense above. Its own param: no other deck moves.
        if (def.params.lands_lose_nonmana_abilities) { return true; }
        return s.deck_has_landfall;
    }
    // LandfallCounterTargetIsPick -- is LandfallCounterTargetOrder's FRONT class the target of every
    // targeted landfall trigger (a one-option provider prune), rather than the first of a searched rank
    // axis? Base false: the engine fans Plan::landfall_target_choice / combat_landfall_target_choice over
    // the identity-folded classes. LandfallProvider: true (USER 2026-10-20, MTG_LANDFALL_TARGET_PICK).
    // Human play picks on the board either way.
    virtual bool LandfallCounterTargetIsPick(const GameState& s) const { (void)s; return false; }

    // BounceSearchCandidates -- the SEARCHED Karoo bounce (MTG_BOUNCE_SEARCH, Plan::bounce_choice):
    // the subset of BounceLandCandidates the search branches over, in THAT order, so element 0 is
    // always its front (the d0 / beyond-horizon pick and the human prompt's default). Evaluated on
    // the state AT THE BOUNCE (after the plan's casts paid), because which lands are spent is what
    // decides it. USER 2026-10-08: "searched with heuristics ... heuristic it more often than not,
    // since the decision is usually an easy one" -- so the easy cases narrow to ONE:
    //   * never return another Karoo, or a land carrying an Aura, while any other land is returnable
    //     (the replayed Karoo bounces again; the Aura dies) -- the order's own -1000 / -500 tiers;
    //   * a TAPPED land that re-enters UNTAPPED costs nothing at all (no mana this turn, a clean
    //     replay), so it dominates every untapped land and every land that re-enters tapped -- the
    //     candidates are then the tapped clean lands alone (plus a tapped DEPLETION land the replay
    //     would refresh, which is a real alternative, not a dominated one);
    //   * otherwise an UNTAPPED land that also re-enters tapped is dominated by a tapped one (it
    //     loses the same tempo next turn AND its mana this turn);
    //   * identical lands fold (same name, same tapped state, same counters); and with no other
    //     land in hand the TAPPED lands of one re-entry class fold too -- the returned land is next
    //     turn's drop, so which colour sits in hand for the rest of a turn whose mana is spent is
    //     moot. UNTAPPED lands never fold by colour: their mana is still live this turn (combat,
    //     main 2), which is exactly the contested case (Dragons s4004 gi47: a floatable Mountain
    //     whose {R} dies at the end of main 1 vs Haven of the Spirit Dragon's restricted mana).
    // At most kBounceSearchWidth candidates survive. `why` (optional) receives the deciding rule
    // (BounceRule) for the MTG_BOUNCE_STATS census. DecisionUnpruned(KarooBounce) returns the whole
    // ranked list. Never empty when `legal` is not.
    enum BounceRule { kBounceOnly = 0, kBounceTappedClean, kBounceIdentical, kBounceReplayFold,
                      kBounceDominated, kBounceContested, kBounceUnpruned, kBounceUserRule,
                      kBounceRuleCount };
    static constexpr std::size_t kBounceSearchWidth = 3;
    virtual std::vector<int> BounceSearchCandidates(
        const GameState& s, int controller, int self_index,
        const std::vector<int>& legal, int* why = nullptr) const;

    // THE USER'S DEFAULT (MTG_BOUNCE_USER_RULE, 2026-10-08): among the returnable lands (`legal`, after
    // the Karoo / Aura exclusions), one that is (1) TAPPED -- its mana already spent this turn -- (2)
    // RE-ENTERS UNTAPPED when replayed (a basic; a fastland / checkland / shock / reveal land only if it
    // really would, on the board the bounce leaves), and (3) makes no colour that no OTHER land staying
    // on the battlefield makes (the Karoo included; colourless makes no colour) loses nothing by being
    // returned, so it is returned with NO search. AMENDED (MTG_BOUNCE_RULE_AMEND, default ON,
    // 2026-10-09): a CREATURE-ONLY colour (Haven of the Spirit Dragon, Unclaimed Territory) is not a
    // colour the land makes, on either side of the test; and the rule decides only when ONE land
    // qualifies (identical copies fold) -- two DIFFERENT qualifying lands are a real choice and go to
    // the search (unamended: the provider's order). Returns the battlefield index, or -1.
    // `qualifying_names` (optional) receives how many DISTINCT names qualified (the census). Used by
    // BounceLandCandidates (it becomes the front: the d0 / beyond-horizon pick and the prompt default)
    // and BounceSearchCandidates (the whole candidate set).
    //
    // THE OVERRIDE HOOK (USER: "this is for the base provider class. We can override it to add more
    // complex rules for other decks."). Receives the board, the controller, the LEGAL returnable lands
    // (battlefield indices; the Karoo itself excluded) and the provider's ORDER over them
    // (BounceLandCandidates before any promotion). Must return ONE member of `legal` -- the land to
    // return with no search -- or -1 to leave the decision to the order and the search. It only ever
    // restricts (to one) and so orders (that one first); it never invents a land, and an override
    // must keep the Aura exemption (never return an enchanted land). Called only while
    // MTG_BOUNCE_USER_RULE is on.
    // Is the bounce rule above live for THIS provider? Base: MTG_BOUNCE_USER_RULE. A provider whose
    // override carries a rule of its own (HinataProvider, MTG_HINATA_BOUNCE_RULE) answers for its own
    // flag too, so a deck's rule ships independently of the base default.
    virtual bool BounceUserRuleActive() const;
    virtual int BounceUserRulePick(const GameState& s, int controller, const std::vector<int>& legal,
                                   const std::vector<int>& order, int* qualifying_names = nullptr) const;

    // LegendKeepIndex -- legend rule (CR 704.5j): you control two or more legendary permanents with
    // the same name, so you CHOOSE one to keep and the rest go to the graveyard. `duplicates` is the
    // battlefield indices of one such same-name group, ascending; return the index to KEEP.
    //
    // SUPERSEDED IN THE SEARCH WINDOW (Boars I5b item 4, 2026-11-13): the keep is now SEARCHED -- a legendary
    // cast beside a same-name permanent is twinned (Action::legend_keep 1 keep-oldest / 2 keep-newest), a plan
    // casting two copies is fanned, and Ilharg's attack put carries kAttackPutKeepNewBit -- and a human is asked
    // for every legend (LegendKeepPick, SpellEffects.h). This hook is now ONLY the playout policy beyond the
    // horizon, the d0 runner's keep, the human prompt's default, and the keep for entry routes that carry no
    // searched rider (token copies, reanimation, flicker returns). The measurement below is kept as history.
    //
    // The base rule keeps the OLDEST (lowest battlefield index). The rules make this the
    // controller's choice for a reason: the copies are not interchangeable once one carries an aura,
    // counters, or damage, or once one is summoning-sick and another is not.
    //
    // MEASURED (MTG_TRACE=legend, 600 d0 games per deck) AND DELIBERATELY NOT BRANCHED. The keep is
    // near-inert FOR GOLDFISHING, and the reason is structural rather than a small effect size:
    //
    //   deck      events   what differs between the copies
    //   Hinata      106    91 summoning sickness ONLY, 10 tapped+sick
    //   goblins      19    Muxus: tapped + sick + temp pump
    //   knights       4    2 sickness, 2 nothing at all
    //   TH / burn     0    no legendary duplicates arise
    //
    // Exactly one copy survives, and the ETB is already banked before this state-based action runs,
    // so the choice is only ever "which BODY survives". For a body whose sole use is ATTACKING --
    // Hinata (static + flier), Haytham (ETB + lord), Muxus (ETB reveal + an attack pump) --
    // the only within-turn content is "can the survivor attack now", and keeping the OLDEST already
    // answers that correctly because the oldest is the un-sick one. Every other difference observed
    // (tapped, sickness, temp pump) is erased by the next untap step, after which the copies are
    // interchangeable. So a smarter rule has nothing left to win.
    //
    // WHAT WOULD MAKE IT LIVE (the user's criterion, and it is the right one): a legend with a use
    // OTHER than attacking, since only one copy can attack either way. Krenko, Mob Boss ({T}: create
    // X Goblins) is exactly that -- keeping an untapped, un-sick Krenko would be worth real tokens.
    // It duplicated ZERO times in 600 games. Revisit this hook if a deck runs a legend with a tap
    // ability or a sacrifice outlet that actually duplicates; until then the base rule is not a
    // placeholder, it is the answer.
    // (CritterLifegainProvider overrides this; written for v1's three Ajani, Strength of the
    // Pride -- the current list runs one. See that class: the walker-aware keep moved a
    // FiveColour d0 game when tried here generically.)
    virtual int LegendKeepIndex(const GameState& /*s*/, int /*controller*/,
                                const std::vector<int>& duplicates) const
    {
        return duplicates.empty() ? -1 : duplicates.front();
    }

    // LegendKeepCardOverTokenCopy -- a PRUNE of the searched legend-rule keep (CR 704.5j), never a forced engine
    // decision: on a legend rule between a CARD and a TOKEN copy of it (Archmage of Echoes copies a cast Azami), is
    // the option that keeps the token dropped? The engine offers both answers (CollectActions' LEGEND-KEEP pass twins
    // the cast; human play asks at the legend rule); a provider answering true removes keep-the-token from the
    // search and, in human play, answers that group itself (no prompt) by keeping the card. Base: false -- every deck
    // keeps both, since another deck could have a reason to keep the token (USER 2026-12-24: "Technically that
    // should probably be a provider prune rather than a forced decision, though, since it is possible some other
    // deck could have a reason to keep the token."). WizardsProvider answers true (the USER's ruling for that deck).
    virtual bool LegendKeepCardOverTokenCopy(const GameState& /*s*/, int /*controller*/) const { return false; }

    // PutCreaturesFromLibraryPicks -- Bilbo, Birthday Celebrant's "Search your library for ANY NUMBER
    // of creature cards, put them onto the battlefield" (PermAbilityMode::LifeGatedPutCreatures).
    // Returns the names to put, one entry per copy. "Any number" is a real choice, not "all": the
    // list can hold cards whose put is a LOSS -- a second copy of a legend we control (the legend
    // rule bins one at once, CR 704.5j), and a creature whose MANDATORY ETB would destroy one of our
    // own permanents (Acidic Slime always, vs this opponent; Shriekmaw when the opponent has no
    // nonartifact nonblack creature). DEFAULT (a deliberate, disclosed rule): put every other
    // creature card -- in a goldfish more bodies are weakly better (each attacks; Tamanoa /
    // Faithmender multiply every gain), and nothing in the engine prices a thinner library. One copy
    // of each legendary name we do not already control. Human play picks freely (this preselected).
    virtual std::vector<std::string> PutCreaturesFromLibraryPicks(const GameState& s, int controller) const
    {
        std::vector<std::string> legends;
        bool opp_victim = false;
        for (const Permanent& q : s.battlefield)
        {
            if (q.controller_index == controller)
            {
                if (q.card.HasSupertype(Supertype::Legendary)) { legends.push_back(q.card.m_name.str()); }
            }
            else if (q.card.IsCreature() && !q.card.HasType(CardType::Artifact)
                     && !q.card.HasColor(Color::Black)) { opp_victim = true; }
        }
        std::vector<std::string> out;
        for (const Card& lc : s.players[static_cast<std::size_t>(controller)].library)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(lc);
            if (d == nullptr || !d->card.IsCreature()) { continue; }
            if (d->params.etb_destroy_artifact_enchantment_land) { continue; }
            if (d->params.etb_destroy_nonartifact_nonblack && !opp_victim) { continue; }
            const std::string nm = lc.m_name.str();
            if (d->card.HasSupertype(Supertype::Legendary))
            {
                if (std::find(legends.begin(), legends.end(), nm) != legends.end()) { continue; }
                legends.push_back(nm);
            }
            out.push_back(nm);
        }
        return out;
    }

    // GenesisWavePutPicks -- Genesis Wave's "you may put ANY NUMBER of permanent cards with mana
    // value X or less from among them onto the battlefield" (reveal_x_put_permanents).
    //
    // `candidates` = the revealed cards that are ALREADY LEGAL (permanent card, mana value <= X),
    // in REVEAL ORDER, one entry per copy -- the caller (PerformGenesisWave) does the legality
    // filter, so this hook only decides WHICH of the legal ones to take. Returns indices into
    // `candidates`. `x` is the chosen X, for a provider that wants to reason about the cap.
    //
    // NOTE the cards are LIBRARY placeholders with EMPTY type masks, so every type / mana-value
    // test here MUST go through LookupCached (the ExileTop trap) -- `lc.IsCreature()` is silently
    // false for all of them.
    //
    // "Any number" is a real choice, NOT "all", and it is a DECISION rather than a searched axis:
    // a searched subset is 2^X mutually-exclusive plan variants, and Turntimber Symbiosis' SINGLE
    // named put already measured as this engine's #1 branching driver. X stays the only searched
    // axis (the {X} cast branch), which is what keeps a card castable at X = 12 finite.
    //
    // DEFAULT (a deliberate, disclosed rule, the PutCreaturesFromLibraryPicks precedent): take
    // every legal revealed permanent EXCEPT a creature whose MANDATORY enter-trigger destroys one of
    // OUR OWN permanents (etb_destroy_artifact_enchantment_land always -- the passive opponent
    // controls none; etb_destroy_nonartifact_nonblack only when the opponent offers no legal victim).
    //
    // A DUPLICATE LEGEND IS TAKEN (changed 2026-10-15, the Landfall review). The old rule (a)
    // refused "a second copy of a legendary name we already control or have already selected",
    // reasoning that the legend rule bins one at once. But the comparison was against the wrong
    // alternative: a Wave's unpicked card is MILLED, so the duplicate ends in the same graveyard
    // either way, and putting it is therefore never worse and often strictly better -- its ETB still
    // resolves (CR 603.3: Phylath's Plants), it sees and triggers on the lands entering beside it
    // (CR 603.6a: Phylath's landfall), every enter-watcher counts it, and the legend-rule death is a
    // DEATH (CR 704.5j / 700.4: Omnath's 3 damage, a Bishop of Wings Spirit). The only way it could
    // be worse is a watcher that PUNISHES an own creature entering or dying, and none exists in the
    // pool. Byte-identical for the one pre-existing Wave list (SelesnyaLifegain holds no legend).
    // A Karoo (etb_bounce_land) IS taken: worst case its mandatory bounce returns itself to hand,
    // which still beats the graveyard. Everything else is weakly better on the battlefield than
    // milled -- in a goldfish more bodies attack, more lands cast, and nothing here prices a
    // thinner library. Human play picks freely, with this subset PRESELECTED (never topped back up).
    virtual std::vector<int> GenesisWavePutPicks(const GameState& s, int controller,
                                                 const std::vector<Card>& candidates, int x) const
    {
        (void)x;
        bool opp_victim = false;
        for (const Permanent& q : s.battlefield)
        {
            if (q.controller_index != controller && q.card.IsCreature()
                && !q.card.HasType(CardType::Artifact) && !q.card.HasColor(Color::Black))
            { opp_victim = true; }
        }
        std::vector<int> out;
        out.reserve(candidates.size());
        for (int i = 0; i < static_cast<int>(candidates.size()); ++i)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(candidates[static_cast<std::size_t>(i)]);
            if (d == nullptr) { continue; }
            if (d->params.etb_destroy_artifact_enchantment_land) { continue; }
            if (d->params.etb_destroy_nonartifact_nonblack && !opp_victim) { continue; }
            out.push_back(i);
        }
        return out;
    }

    // GyReturnToHandPick -- Timeless Witness's "return target card from your graveyard to your hand"
    // when the cast carried no searched pick (a put path, the unpinned cast variant, a pin whose card
    // has left the graveyard). Returns a graveyard INDEX (the graveyard is non-empty). DEFAULT (a
    // deliberate ranking): a NONLAND card before a land (a land in hand is at most one drop per
    // turn), then the highest mana value (the Garth's-Regrowth precedent), then the most recent.
    virtual int GyReturnToHandPick(const GameState& s, int controller) const
    {
        const std::vector<Card>& gy = s.players[static_cast<std::size_t>(controller)].graveyard;
        int best = -1; long long best_key = 0;
        for (int g = 0; g < static_cast<int>(gy.size()); ++g)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(gy[static_cast<std::size_t>(g)]);
            const Card& c = d ? d->card : gy[static_cast<std::size_t>(g)];
            const long long key = (c.IsLand() ? 0 : 1LL << 40)
                                + (static_cast<long long>(c.m_mana_cost.ManaValue()) << 20) + g;
            if (best < 0 || key > best_key) { best = g; best_key = key; }
        }
        return best;
    }

    // GyReturnToHandPickAmong -- Gorgons: Pharika's Mender's filtered "return target creature or enchantment card"
    // (and any etb_return_gy_types narrowing): the same resolution pick restricted to `legal` (graveyard indices of
    // the legal cards, never empty); returns an ordinal INTO `legal` (the GyEquipmentReturnPick convention). The
    // base ranks exactly as GyReturnToHandPick does (nonland first, then highest mana value, then most recent), over
    // the legal indices only, so the unpinned base can never pick an illegal card. A RESOLUTION pick: the search
    // branches one cast variant per distinct legal name (plus the decline), so this never decides a searched line.
    virtual int GyReturnToHandPickAmong(const GameState& s, int controller, const std::vector<int>& legal) const
    {
        const std::vector<Card>& gy = s.players[static_cast<std::size_t>(controller)].graveyard;
        int best = -1; long long best_key = 0;
        for (int k = 0; k < static_cast<int>(legal.size()); ++k)
        {
            const int g = legal[static_cast<std::size_t>(k)];
            const CardDefinition* d = CardDatabase::Instance().LookupCached(gy[static_cast<std::size_t>(g)]);
            const Card& c = d ? d->card : gy[static_cast<std::size_t>(g)];
            const long long key = (c.IsLand() ? 0 : 1LL << 40)
                                + (static_cast<long long>(c.m_mana_cost.ManaValue()) << 20) + g;
            if (best < 0 || key > best_key) { best = k; best_key = key; }
        }
        return best;
    }

    // EotFaceUpOrder -- MORPH: the ORDER of our face-down permanents for the opponent-end-step flip
    // (SpellEffects.h EotFaceUpMenu). `cands` = (battlefield index, the REAL card's definition), in
    // battlefield order; reorder IN PLACE, never add or drop (an ORDER only: the search fans every
    // payable subset, and this order decides the menu's FRONT -- rank 0, which wins every tie -- and the
    // payment order). The front is "flip every payable one, in this order", the permitted playout greedy
    // beyond the horizon and the d0 runner's. DEFAULT (a deliberate ranking): the largest face-up power
    // first (a megamorph's +1/+1 counter counted), then battlefield order -- in a goldfish the power that
    // reaches next turn's attack is what the flip buys.
    virtual void EotFaceUpOrder(const GameState& s,
                                std::vector<std::pair<int, const CardDefinition*>>& cands) const
    {
        (void)s;
        auto pw = [](const CardDefinition* d)
        {
            return (d->card.m_power.has_value() ? *d->card.m_power : 0)
                 + (d->params.megamorph_cost.has_value() ? 1 : 0);
        };
        std::stable_sort(cands.begin(), cands.end(),
                         [&](const auto& a, const auto& b) { return pw(a.second) > pw(b.second); });
    }

    // EotPutOrder -- INCANDESCENT SOULSTOKE at the opponent's end step (SpellEffects.h EotPutOptions; agent F,
    // 2026-11-14): the ORDER of the distinct Elemental creature card NAMES in hand the window may put. Reorder IN
    // PLACE, never add or drop (no prune is offered: a deck provider that wants one adds a tested,
    // MTG_UNPRUNE-gated hook beside this). The order decides the menu's
    // FRONT (rank 0: wins every tie, and the permitted playout greedy beyond the horizon -- "put the first name
    // still payable through each live source"). DEFAULT (a deliberate ranking, the EotFaceUpOrder shape): the
    // largest printed power first, then hand order -- in a goldfish the body that attacks next turn is the point.
    virtual void EotPutOrder(const GameState& s, std::vector<std::string>& names) const
    {
        auto pw = [&](const std::string& nm)
        {
            const CardDefinition* d = CardDatabase::Instance().Lookup(nm);
            return d != nullptr && d->card.m_power.has_value() ? *d->card.m_power : 0;
        };
        (void)s;
        std::stable_sort(names.begin(), names.end(),
                         [&](const std::string& a, const std::string& b) { return pw(a) > pw(b); });
    }

    // GyEquipmentReturnPick -- Forge Anew's "return target Equipment card from your graveyard to the
    // battlefield" when the cast carried no searched pick (a put path, the unpinned cast variant, a
    // pin whose card has left the graveyard). `legal` = graveyard indices of the Equipment cards,
    // never empty; returns an index INTO `legal`. A RESOLUTION pick only -- the search branches one
    // cast variant per distinct graveyard Equipment name, so this never decides a searched line.
    // DEFAULT (a deliberate ranking): the largest printed power bonus, then the cheapest printed
    // attach cost (equip, or reconfigure for a reconfigure piece), then the lowest card number.
    virtual int GyEquipmentReturnPick(const GameState& s, int controller,
                                      const std::vector<int>& legal) const
    {
        const std::vector<Card>& gy = s.players[static_cast<std::size_t>(controller)].graveyard;
        int best = -1; long long best_key = 0;
        for (int k = 0; k < static_cast<int>(legal.size()); ++k)
        {
            const Card& gc = gy[static_cast<std::size_t>(legal[static_cast<std::size_t>(k)])];
            const CardDefinition* d = CardDatabase::Instance().LookupCached(gc);
            const int bonus = d ? d->params.equip_power_bonus : 0;
            const int cost  = !d ? 0 : (d->params.reconfigure_cost.has_value()
                                            ? d->params.reconfigure_cost->generic
                                            : d->params.equip_cost.has_value()          // W1-4 Lashwrithe:
                                                  ? d->params.equip_cost->ManaValue()   //   a full equip cost's MV
                                                  : d->params.equip_cost_generic);
            // Larger bonus first, then cheaper attach, then the lower card number.
            const long long key = (static_cast<long long>(bonus + 1000) << 40)
                                - (static_cast<long long>(cost) << 24)
                                - static_cast<long long>(gc.m_number & 0xFFFFFF);
            if (best < 0 || key > best_key) { best = k; best_key = key; }
        }
        return best;
    }

    // Oblivion Ring's MANDATORY "exile another target nonland permanent" (until it leaves;
    // CardParams::etb_exile_nonland_until_leaves) is a SEARCHED axis (NO-GREEDY): TurnSolver's Oblivion Ring
    // post-pass emits one cast variant per target EtbExileNonlandTargets returns, each pinned "OR<n>".
    // EtbExileNonlandTargets -- the targets the SEARCH is offered. `legal` = battlefield indices of every
    // legal target at emission (EtbExileNonlandLegal). A provider may only RESTRICT or ORDER (an index
    // outside `legal` is never emitted). Base: every legal target. Human play never consults it (the viewer
    // board-clicks the full legal set at resolution).
    virtual std::vector<int> EtbExileNonlandTargets(const GameState& s, int controller,
                                                    const std::vector<int>& legal) const
    { (void)s; (void)controller; return legal; }

    // EtbExileNonlandTargetPick -- the target when NO searched pin rode the entry (a put path, the unpinned
    // base cast -- which also covers a permanent that entered earlier in the same plan -- a rollout leaf
    // beyond the horizon, or a pin whose permanent is gone). `legal` never empty; returns an index INTO
    // `legal`. DEFAULT = the EtbDestroyTargetPick ladder (an opponent permanent first, else our least
    // costly one). A beyond-horizon ORDER, never a pick inside the search window.
    virtual int EtbExileNonlandTargetPick(const GameState& s, int controller,
                                          const std::vector<int>& legal) const
    { return EtbDestroyTargetPick(s, controller, legal); }

    // CALMING VERSE (CardParams::destroy_opp_enchantments_then_own_if_untapped_land; lock cluster step 3). Whether
    // to tap every untapped land for mana before it resolves (KEEP: clause 2 then finds no untapped land and our
    // board survives) or to leave the lands (SWEEP-SELF) is a SEARCHED two-variant cast axis (TurnSolver's
    // Calming Verse post-pass pins "VK" / "VS" in the decision space and in human play). This hook decides ONLY an
    // UNPINNED cast: a rollout leaf beyond the horizon and the d0 runner (the permitted playout greedy). Base: KEEP.
    virtual bool CalmingVerseKeepDefault(const GameState& s, int controller) const
    { (void)s; (void)controller; return true; }
    // ...and the variant MENU (restrict only: a provider may clear `keep` / `sweep`, never set one). TurnSolver's
    // post-pass emits KEEP while `keep`, SWEEP-SELF while `sweep` and we control an untapped land; with neither the
    // cast is not offered (not casting covers it). A withdrawn KEEP also stops the beyond-horizon (unpinned, KEEP
    // default) cast. Base: both.
    virtual void CalmingVerseVariants(const GameState& s, int controller, bool& keep, bool& sweep) const
    { (void)s; (void)controller; (void)keep; (void)sweep; }

    // FORCE OF VIGOR clause 2 (CardParams::destroy_up_to_artifacts_enchantments; lock cluster step 5). "Destroy up to
    // N target artifacts and/or enchantments": the target SET is a SEARCHED cast axis -- TurnSolver's post-pass emits
    // one cast variant per option (DestroyUpToArtEnchOptions: every 0..N multiset of identity classes, ordered by
    // CastTriggerTargetOrder), pinned "FV<n>[,<m>]". DestroyUpToArtEnchTargetOptions may only RESTRICT or ORDER that
    // list (an option not in it is never emitted). Base: every option.
    virtual void DestroyUpToArtEnchTargetOptions(const GameState& s, int controller,
                                                 std::vector<std::vector<int>>& options) const
    { (void)s; (void)controller; (void)options; }
    // ...and the target set of an UNPINNED cast (a rollout leaf beyond the horizon, the d0 runner): an index into
    // `options` (battlefield indices; option 0 is the empty set). A beyond-horizon order, never a pick inside the
    // search window. Base: the first option that takes the most targets, all of them the opponent's (destroying an
    // opponent's permanent costs us nothing against a passive opponent); none -> the empty set.
    virtual int DestroyUpToArtEnchPick(const GameState& s, int controller,
                                       const std::vector<std::vector<int>>& options) const
    {
        int best = 0;
        std::size_t best_n = 0;
        for (std::size_t o = 0; o < options.size(); ++o)
        {
            bool opp_only = true;
            for (int bi : options[o])
            {
                if (bi < 0 || bi >= static_cast<int>(s.battlefield.size())
                    || s.battlefield[static_cast<std::size_t>(bi)].controller_index == controller)
                { opp_only = false; break; }
            }
            if (opp_only && options[o].size() > best_n) { best = static_cast<int>(o); best_n = options[o].size(); }
        }
        return best;
    }

    // P1a: THE TYPED DESTROY-TARGET ROUTE (SpellEffects.h DestroyTargetSpec; Ancient Grudge, Smash, Shattering Pulse,
    // Battle Display, Stone Rain, Molten Rain, Pillage, Roiling Terrain, Maelstrom Pulse, Abrupt Decay). The single
    // target of an EXACT spec is a SEARCHED cast axis: TurnSolver's typed-destroy fan emits one cast variant per class
    // in `reps` (battlefield indices, one representative per identity class of legal target, both sides, ordered by
    // CastTriggerTargetOrder), pinned "FV<n>"; an empty list drops the cast (not casting covers it). RESTRICT / ORDER
    // only (an index not in the list is ignored). Never consulted in human play (the human is offered every class).
    // Root (DecisionProviders.cpp): the USER's S13 own-target prune (2026-11-29, control-searched-decisions.md: *"Hitting
    // our own stuff is useless in most decks, so the default prune should be to treat it as not cast"*) -- our own
    // permanents are withdrawn unless MTG_UNPRUNE=counterdestroy; then, for a LAND target, the plan §8 ORDER (USER
    // review item, an order and never a pick): the opponent's only source of a colour > a nonbasic > untapped first;
    // then control mode's opponent-value order (CtrlOrderOppTargets).
    virtual void DestroyTargetOptions(const GameState& s, int controller, const CardDefinition& def,
                                      std::vector<int>& reps) const;
    // ...and the target of an UNPINNED cast (a rollout leaf beyond the horizon, the d0 runner): an index into `reps`
    // (the admitted classes, already in DestroyTargetOptions' order), or -1 for none (the cast is then not offered
    // beyond the horizon, and a resolution without a target does not resolve). A beyond-horizon order, never a pick
    // inside the search window. Root: the first opponent class; none -> -1.
    virtual int DestroyTargetPick(const GameState& s, int controller, const CardDefinition& def,
                                  const std::vector<int>& reps) const;
    // W1-9 (S-DESTROY-N): the target SETS of an EXACT multi-target typed destroy (Curtains' Call: "Destroy two target
    // creatures") the search is offered -- `sets` = every full-size legal set (battlefield indices; identity-folded, in
    // class order: SpellEffects.h DestroyTargetLegalSets). TurnSolver's typed-destroy fan emits one cast variant per
    // admitted set (pinned "FV<a>,<b>"); an empty list drops the cast. RESTRICT / ORDER only (a set not in the list is
    // ignored). Never consulted in human play. An UNPINNED cast (beyond the horizon) takes the FRONT admitted set.
    // Root (DecisionProviders.cpp): the USER's S13 own-target prune applied to SETS -- a set holding one of our own
    // permanents is withdrawn unless MTG_UNPRUNE=counterdestroy.
    virtual void DestroyTargetSetOptions(const GameState& s, int controller, const CardDefinition& def,
                                         std::vector<std::vector<int>>& sets) const;

    // FadeExileCreatureTargets -- the exile targets the SEARCH is offered for Parallax Wave's "Remove a fade counter
    // from this enchantment: Exile target creature" (lock cluster step 4; one activation action per returned target).
    // `legal` = battlefield indices of one representative per identity class of legal target, both sides, the Wave
    // itself included under Opalescence (FadeExileAdmissibleTargets). RESTRICT / ORDER only. Base: every legal target.
    // (Design §4.4's own-target folds are NOT applied: each has a counterexample in this list -- see the ledger's
    // "Lock-cluster step 4" notes -- so they are step-8 work, not a sound default.)
    virtual std::vector<int> FadeExileCreatureTargets(const GameState& s, int controller, const Permanent& src,
                                                      const std::vector<int>& legal) const
    { (void)s; (void)controller; (void)src; return legal; }
    // WaveOpalSweepRule -- does this deck adopt the USER's ruling-7 default (lock cluster step 4; PerformWaveOpalSweep):
    // at the OPPONENT's end step, with a Parallax Wave and an Opalescence on our side, exile every targetable opponent
    // creature through the Wave's self-exile loop. A DECK rule, read once into GameState::deck_has_wave_opal_sweep at
    // the stamp. Base: no.
    virtual bool WaveOpalSweepRule() const { return false; }

    // EtbDestroyTargetPick -- a MANDATORY "When this enters, destroy target <X>" trigger whose legal
    // set (BOTH sides, CR 603.3d: a trigger with a legal target must take one) can be only OUR OWN
    // permanents against the goldfish: Shriekmaw (nonartifact, nonblack creature) and Acidic Slime
    // (artifact, enchantment, or land -- the passive opponent controls none, so it ALWAYS hits ours).
    // `legal` = battlefield indices, never empty. Returns an index INTO `legal`. A RESOLUTION pick
    // (the trigger fires on every entry path, cast and put alike); human play overrides it through
    // the loyalty/`target` board-click decision over the full legal set.
    //
    // DEFAULT (a deliberate ranking, not an enumeration-order pick): an OPPONENT permanent if there
    // is one (removing a passive opponent's inert body costs us nothing), else our own least costly
    // one: a creature/land before a noncreature nonland permanent, tapped before untapped, then the
    // lowest mana value, then the lowest m_number. PreventDamageProvider refines the own-side order
    // (never a lifegain engine / Manabarbs while anything else is legal).
    virtual int EtbDestroyTargetPick(const GameState& s, int controller,
                                     const std::vector<int>& legal) const
    {
        // CONTROL MODE (v5 Q5, USER default 2026-12-04): the opponent's permanents are real (a control replay's
        // enchantments and blockers), so among them take the one we value removing most (ctrlperm::Value: lock
        // pieces first, then mana value). Inert at ctrl_perms == 0 (every goldfish game).
        if (ctrlperm::Active(s))
        {
            const int k = ctrlperm::BestOpponentTarget(s, controller, legal);
            if (k >= 0) { return k; }
        }
        int best = -1; long long best_key = 0;
        for (int k = 0; k < static_cast<int>(legal.size()); ++k)
        {
            const Permanent& q = s.battlefield[static_cast<std::size_t>(legal[k])];
            const bool own = q.controller_index == controller;
            const bool plain = q.card.IsCreature() || q.card.IsLand();
            const long long key = (own ? 1LL << 40 : 0) + (plain ? 0 : 1LL << 36)
                                + (q.tapped ? 0 : 1LL << 32)
                                + (static_cast<long long>(q.card.m_mana_cost.ManaValue()) << 24)
                                + static_cast<long long>(q.card.m_number & 0xFFFFFF);
            if (best < 0 || key < best_key) { best = k; best_key = key; }
        }
        return best < 0 ? 0 : best;
    }

    // EtbOptionalDestroyTargetPick -- Foundation Breaker's "When this creature enters, you MAY destroy
    // target artifact or enchantment" (CardParams::etb_destroy_artifact_enchantment_optional): an
    // index into `legal` (battlefield indices, both sides), or -1 to DECLINE. A DOMINANCE FOLD, not a
    // value judgement: an opponent's artifact/enchantment is the trigger's only purposeful target, so
    // take the first one; otherwise every legal target is OUR OWN, and destroying one removes a
    // permanent we control and buys nothing unless its leaving pays something -- so decline. The one
    // un-dominated own target is a creature whose death pays (SelfSacHasDeathPayoff's shape; Metallic
    // Mimic is an artifact creature) -- not reachable today (no card in the pool rewards one of our
    // artifacts or enchantments being destroyed in a deck running a "may destroy" ETB), disclosed as a
    // PROVISIONAL known narrowing. The human always sees the full legal set and may decline.
    // RestrictSagaStealCandidates -- Kiora Bests the Sea God III ("gain control of target permanent an
    // opponent controls"): narrow the engine-ordered legal list `cands` (battlefield indices, SagaStealCandidates'
    // order, front = the heuristic) that the searched chapter-target rank pin indexes. Never called in human
    // play (the human chooses from the full list). The ROOT rule is SOUND FOLDS ONLY, default ON,
    // MTG_UNPRUNE=sagasteal restores the full list (DecisionProviders.cpp has the proof): an identity fold (one
    // representative per class of interchangeable vanilla bodies) and a dominance fold (a vanilla body another
    // vanilla candidate beats on both power and toughness). Must keep cands.front().
    virtual void RestrictSagaStealCandidates(const GameState& s, int controller, std::vector<int>& cands) const;
    // P27 (Confusion in the Ranks; SpellEffects.h "THE CONTROL EXCHANGE CORE"). RestrictExchangeCandidates narrows one
    // exchange trigger's engine-ordered legal list `cands` (battlefield indices, ExchangeCandidates' order) for the
    // entrant at `entrant_idx`, chosen by `chooser` (the entrant's controller). It restricts the OUTCOMES the search
    // offers and the playout's pick list, never the per-slot fillers (ExchangeOutcomeOffers). Never called in human
    // play. ROOT RULE = SOUND FOLDS ONLY, default ON, MTG_UNPRUNE=exchange restores the full list: a vanilla body is
    // dropped when another vanilla candidate is at least as big on both power and toughness and strictly bigger on one
    // (the entrant given away is the same for every target, so the Kiora III proof carries over; and the body left
    // behind with the other player is the smaller one). Identical permanents are NOT folded here: the outcome fold does
    // that, and needs every member as a filler. Must keep cands.front(). A deck provider may ORDER or add sound folds,
    // never drop a live outcome.
    virtual void RestrictExchangeCandidates(const GameState& s, int chooser, int entrant_idx, std::vector<int>& cands) const;
    // P27: the PLAYOUT POLICY for an unpinned exchange slot (beyond the horizon, every non-cast route, a stale pin) and
    // the passive goldfish opponent's choice when IT is the chooser (Q-B5-16 default: adversarial = the front of the
    // engine order, our biggest creature first -- deterministic, so executor and rollout agree). Returns a battlefield
    // index from `cands`. Default: the first candidate no earlier trigger of this entry already named (so a second
    // trigger defaults to a void target rather than swapping the first one back), else the front.
    virtual int ExchangeTargetPick(const GameState& s, int chooser, int entrant_idx, const std::vector<int>& cands,
                                   const std::vector<int>& chosen_numbers) const;

    virtual int EtbOptionalDestroyTargetPick(const GameState& s, int controller,
                                             const std::vector<int>& legal) const
    {
        // CONTROL MODE (v5 Q5): the opponent permanent we value removing most, not the first one. The fold is the
        // same (an opponent's target dominates declining); only WHICH one changes. Inert at ctrl_perms == 0.
        if (ctrlperm::Active(s)) { return ctrlperm::BestOpponentTarget(s, controller, legal); }
        for (int k = 0; k < static_cast<int>(legal.size()); ++k)
        {
            if (s.battlefield[static_cast<std::size_t>(legal[k])].controller_index != controller)
            { return k; }
        }
        return -1;
    }

    // EtbOptionalExileTargetPick -- Skyclave Apparition's "exile up to one target nonland, nontoken
    // permanent you don't control with mana value N or less" (CardParams::
    // etb_exile_opp_nonland_nontoken_max_mv): an index into `legal` (battlefield indices, every one an
    // OPPONENT's permanent), or -1 to exile nothing. A stated IDENTITY FOLD, not a value judgement:
    // against the goldfish the legal set is the opponent's scheduled spawns, which never attack or
    // block, and no card that can share a list with this one reads an opponent permanent for value
    // (Shacklegeist's tap target is useless against a non-blocker); the LTB gift is a 0/0 Illusion
    // (MV-0 spawn). So exile / decline / which spawn are outcome-identical in the real game. Default =
    // the largest by effective power (the Chupacabra / Brutal Cathar convention), because a learned
    // value leaf DOES read opp_creatures / opp_power (KeepModel.cpp MidGameFeature::OppCreatures) and
    // the deck's artifacts should be fitted on the convention every exile-ETB deck already ships.
    // PROVISIONAL, USER-owned. The human always sees every legal target and may exile nothing.
    virtual int EtbOptionalExileTargetPick(const GameState& s, int controller,
                                           const std::vector<int>& legal) const
    {
        (void)controller;
        int best = -1, best_pw = 0;
        for (int k = 0; k < static_cast<int>(legal.size()); ++k)
        {
            const int pw = s.battlefield[static_cast<std::size_t>(legal[k])].EffectivePower();
            if (best < 0 || pw > best_pw) { best = k; best_pw = pw; }
        }
        return best;
    }

    // OrderChampionCandidates -- CHAMPION (CardParams::champion_subtype; Nova Chaser). ORDERS the
    // battlefield indices `idx` of the permanents the champion may exile (never restricts: every one
    // stays a searched variant). The order is the order the cast / put variants are emitted in (so a
    // binding budget tries the front first; same-line entrants follow, the decline is last), the rank
    // order of a RETURNING champion's searched pick (rank 0 = the front), the UNPINNED resolution's pick
    // -- reached only beyond the search horizon / outside any search (census MTG_CHAMPION_AXIS_STATS) --
    // and the human's highlighted default. ROOT DEFAULT: NEUTRAL -- battlefield order, untouched. The
    // deck heuristic (doomed first, then spent, then smallest power; the USER's "a heuristic that orders
    // targets for champion") lives in RedElementalsProvider (Stage 4a, 2026-11-14).
    virtual void OrderChampionCandidates(const GameState& s, int controller, std::vector<int>& idx) const
    { (void)s; (void)controller; (void)idx; }

    // PruneChampionCandidates -- CHAMPION (Nova Chaser): a provider PRUNING hook (USER 2026-11-14: "No, the
    // provider can prune other options."). `idx` = the candidates in OrderChampionCandidates' order (battlefield
    // indices -- at enumeration the board, at a returning champion's resolution the live list); it may ERASE
    // entries and clear `others` (= the decline and every same-line entrant variant). ROOT DEFAULT: keep
    // everything -- the full set is the oracle. Never consulted in human play or under MTG_UNPRUNED /
    // MTG_UNPRUNE=champion (ChampionAdmitted). The deck rule (MTG_CHAMPION_DOOMED_PRUNE, the doomed-and-spent
    // candidate admitted alone) lives in RedElementalsProvider (Stage 4a, 2026-11-14).
    virtual void PruneChampionCandidates(const GameState& s, int controller, std::vector<int>& idx, bool& others) const
    { (void)s; (void)controller; (void)idx; (void)others; }

    // EtbOptionalNonbasicLandDestroyPick -- White Orchid Phantom's UNPINNED resolution ("destroy up to
    // one target nonbasic land", CardParams::etb_destroy_nonbasic_land_optional): an index into `legal`
    // (nonbasic lands, BOTH sides) or -1 for none. An IDENTITY FOLD over the opponent targets and
    // "none": the opponent never taps a land and nothing reads its lands, land count or library, so
    // destroying one of its nonbasics (it then fetches a tapped basic) equals destroying nothing. Our
    // OWN lands are NOT folded here -- they are searched (one cast / Vial-put variant per distinct own
    // nonbasic name, TurnSolver's White Orchid post-pass, gated by OfferOwnNonbasicLandDestroy below).
    virtual int EtbOptionalNonbasicLandDestroyPick(const GameState& s, int controller,
                                                   const std::vector<int>& legal) const
    {
        for (int k = 0; k < static_cast<int>(legal.size()); ++k)
        {
            if (s.battlefield[static_cast<std::size_t>(legal[k])].controller_index != controller)
            { return k; }
        }
        return -1;
    }

    // OfferOwnNonbasicLandDestroy -- may the search consider White Orchid Phantom destroying OUR OWN
    // nonbasic land (then fetching a basic tapped) in this state? A PRUNE hook only. Root default:
    // always (lossless) -- trading a nonbasic for a basic thins the library and can fix a colour (an
    // Unclaimed Territory's coloured mana pays only for creatures of its type; a Plains pays for
    // Lingering Souls), and a land in the graveyard can matter to some list.
    virtual bool OfferOwnNonbasicLandDestroy(const GameState& s, int controller) const
    { (void)s; (void)controller; return true; }

    // EtbDividedDamageAlloc -- an ENTERS trigger that "deals N damage divided as you choose among any
    // number of target creatures and/or planeswalkers" (Fury). `legal` = battlefield indices of the
    // legal targets (BOTH sides; the caller has applied shroud/hexproof); `lethal_need[k]` = the damage
    // that would kill legal[k] now (0 = cannot be killed by damage, e.g. indestructible). Returns one
    // amount per legal entry, either all ZERO ("any number" includes zero targets -- the trigger then
    // does nothing) or each >= 0 summing to `total`. A RESOLUTION pick (the trigger fires on every entry
    // path -- cast, evoke, an Incandescent Soulstoke put); human play overrides it through the `divide`
    // decision over the full legal set.
    //
    // DEFAULT -- a stated DOMINANCE FOLD, not a value ranking. Against the goldfish the opponent's
    // creatures never block or attack (they exist only as removal targets) and it has no planeswalkers,
    // so killing one gains nothing UNLESS one of our permanents pays on an opponent creature's death
    // (opp_dies_life_loss -- Massacre Wurm's drain); damage to our own creatures can only lose material.
    // So: no targets at all, unless such a watcher is out -- then kill as many opposing creatures as the
    // damage allows (cheapest kill first), dumping any surplus on the last one killed (the damage must
    // all be assigned once a target is chosen). A deck with an own-death or damage payoff overrides.
    virtual std::vector<int> EtbDividedDamageAlloc(const GameState& s, int controller,
                                                   const std::vector<int>& legal,
                                                   const std::vector<int>& lethal_need,
                                                   int total) const
    {
        std::vector<int> out(legal.size(), 0);
        if (total <= 0 || legal.empty()) { return out; }
        bool opp_death_pays = false;
        for (const Permanent& w : s.battlefield)
        {
            if (w.controller_index != controller) { continue; }
            const CardDefinition* wd = CardDatabase::Instance().LookupCached(w.card);
            if (wd != nullptr && wd->params.opp_dies_life_loss > 0) { opp_death_pays = true; break; }
        }
        if (!opp_death_pays) { return out; }
        std::vector<int> order;
        for (int k = 0; k < static_cast<int>(legal.size()); ++k)
        {
            const Permanent& q = s.battlefield[static_cast<std::size_t>(legal[static_cast<std::size_t>(k)])];
            if (q.controller_index != controller && lethal_need[static_cast<std::size_t>(k)] > 0)
            { order.push_back(k); }
        }
        std::stable_sort(order.begin(), order.end(), [&](int a, int b)
        { return lethal_need[static_cast<std::size_t>(a)] < lethal_need[static_cast<std::size_t>(b)]; });
        int left = total, last = -1;
        for (int k : order)
        {
            const int need = lethal_need[static_cast<std::size_t>(k)];
            if (need > left) { break; }
            out[static_cast<std::size_t>(k)] = need;
            left -= need;
            last = k;
        }
        if (last < 0) { return std::vector<int>(legal.size(), 0); }   // no kill reachable: no targets
        out[static_cast<std::size_t>(last)] += left;
        return out;
    }

    // StorageLandHold -- a storage land (Mercadian Bazaar: "{T}: put a storage counter") offers a
    // real either/or every main phase: tap it for MANA NOW, or hold it untapped so it CHARGES for a
    // bigger burst later. `counters` is what it already holds.
    //
    // OWNERSHIP GAP THIS CLOSES: the choice existed only for a HUMAN (g_play_storage_hold_chooser).
    // Autonomously and in the rollout the chooser is null, so the engine silently took "never hold"
    // -- a hardcoded answer to a genuine decision that no provider could express or override. It
    // was invisible to the chooser-list inventory precisely BECAUSE it has a chooser: the audit
    // asked "does a chooser exist" (yes) rather than "what happens when it is absent" (a built-in
    // rule). Any decision whose autonomous path bypasses the chooser hides here.
    //
    // Base returns false = never hold = exactly the historical autonomous behaviour, so this is
    // byte-identical. Dwarven Hold ("upkeep_if_tapped") is NOT routed here -- its commitment is
    // pre-draw, in GameEngine::UpkeepStep, and is a separate decision.
    virtual bool StorageLandHold(const GameState& /*s*/, int /*controller*/,
                                 const CardDefinition& /*def*/, int /*counters*/) const
    { return false; }

    // OfferDuplicateLegendCast -- should the search even CONSIDER casting a legendary permanent
    // whose copy we already control? The legend rule (CR 704.5j) kills one immediately on
    // resolution, so for a card with no enter-triggered effect the cast buys literally nothing and
    // costs a card plus that turn's mana. A human never considers it.
    //
    // This is a PRUNE, which is the legitimate use of a heuristic here -- it removes a plan variant
    // that cannot be better, rather than picking between real ones. It matters because plan
    // variants share a FIXED rollout budget: a pointless variant dilutes every real one, the same
    // mechanism that made the rollout discard axis measure worse.
    //
    // WHY IT WAS NOT ALREADY HAPPENING: the legend rule is modelled correctly and immediately in
    // both paths, so the duplicate dies and board value is unchanged -- which makes the cast a TIE,
    // not a loss, and a tie-break casts it. MTG_TRACE=legend found 106 real duplicate Hinatas in
    // 600 games.
    //
    // THE WHITELIST IS DELIBERATELY POSITIVE. Only templates that are provably enter-inert are
    // pruned (VanillaCreature, LordEffect: a body plus a continuous effect, nothing on entry). Any
    // other card -- notably every `custom` one -- is OFFERED. Enumerating etb_* params to prove
    // inertness instead would fail the wrong way: miss one field and a genuinely good cast is
    // pruned. Muxus (etb_reveal_count: a second copy really does fire the reveal) is `custom` and
    // so is never pruned, which is the behaviour that must not regress.
    //
    // CORRECTED 2026-09-18 (user: "we need to avoid pruning legendary creatures in any cases where
    // them entering or dying has upside"). THE TEMPLATE TEST ANSWERS THE WRONG QUESTION. "Does this
    // card do something on entry?" is not the same as "does this card ENTERING cause anything?" --
    // the second depends on the BOARD, and on params the template name does not imply:
    //   * `vanilla_creature` is not "a body and nothing else", it is the base template that params
    //     decorate. Lathliss, Dragon Queen is vanilla_creature AND carries a full enter-watcher
    //     (etb_other_subtype_creates_tokens), so a second Lathliss makes the resident one create a
    //     5/5 flier -- a duplicate cast that buys a 5/5 for {4}{R}{R} was being pruned outright.
    //   * even a genuinely inert body is not inert in a TRIBAL deck: a second Lyra Dawnbringer
    //     (lord_effect) entering triggers Righteous Valkyrie, Bishop of Wings and four Seraph
    //     Sanctuaries -- separate life-gain events, each a team-wide +1/+1 through every Archangel
    //     of Thune -- and its legend-rule death then leaves a Bishop of Wings Spirit.
    // So the whitelist is now a NECESSARY condition, not a sufficient one:
    // DuplicateEntryOrDeathHasUpside (DecisionProviders.cpp) vetoes the prune whenever any
    // enter-watcher or dies-watcher we control could fire on the entering card's types. It is
    // enumerated generously for the same failure-direction reason stated above -- which is the
    // argument this comment was already making, applied to the question that actually matters.
    virtual bool OfferDuplicateLegendCast(const GameState& s, int controller,
                                          const CardDefinition& def) const;

    // LandEntersUntapped -- a land that offers "pay a cost, or enter tapped": a shock land
    // (etb_pay_life_to_untap) or a reveal land (etb_untap_reveal_subtypes). `heuristic` carries the
    // engine's answer (shock: pay whenever mana is needed this turn and life allows; reveal: reveal
    // whenever able). Return true to enter untapped.
    //
    // Base returns `heuristic` unchanged, so this is byte-identical and applies uniformly to the
    // enumeration predicate as well as the real land drop -- the two MUST agree or the plan's mana
    // and the realised mana diverge.
    virtual bool LandEntersUntapped(const GameState& /*s*/, const CardDefinition& /*def*/,
                                    bool heuristic) const { return heuristic; }

    // BurnCreatureTargetCandidates -- a creature-targeting burn that carries a "when that creature
    // dies" rider (Searing Blood: 2 to a creature, then 3 to its controller if it dies). Opponent
    // battlefield indices in preference order.
    //
    // Base rule: prefer a creature this spell KILLS (EffectiveToughness <= damage) so the rider
    // fires, else the first opponent creature. Sound for a goldfish, where which creature dies is
    // irrelevant beyond enabling the rider -- revisit against a real opponent.
    virtual std::vector<int> BurnCreatureTargetCandidates(
        const GameState& s, int active, int damage,
        const std::vector<int>& opp_creatures) const;

    // LifegainRemovalCandidates -- controller-lifegain removal (Swords to Plowshares). Its rider
    // makes the EXILED creature's controller gain life equal to its power, which a Tainted Remedy /
    // Plague Drone turns into that much life LOSS -- so the base rule targets the opponent's
    // LARGEST-power creature.
    //
    // NOTE: the WHETHER-to-cast gate ("only while a Remedy enabler is in play") deliberately stays in
    // the engine helper, not here: it is a castability precondition shared in lockstep by the
    // enumeration gate, the rollout, and the executor, and moving it would let a provider desync
    // them. This hook owns only WHICH creature.
    virtual std::vector<int> LifegainRemovalCandidates(
        const GameState& s, int active, const std::vector<int>& opp_creatures) const;

    // OwnPumpTargetCandidates -- a spell that targets YOUR OWN creature (a pump / prowess enabler):
    // which one. Own battlefield indices in preference order. Base rule: highest effective power
    // among creatures that can attack.
    virtual std::vector<int> OwnPumpTargetCandidates(
        const GameState& s, int controller, const std::vector<int>& own_attackers) const;

    // Merfolk Turns choices. Append new virtual hooks at the end so existing
    // provider call sites retain their offsets across incremental builds.
    virtual bool SeahunterCandidates(const GameState&, std::vector<std::string>&) const { return false; }
    virtual bool ProphetsSacrificeHeuristicEnabled() const { return false; }

    // TapTutorPutCandidates -- the searched library targets of a TapTutorPut activation (Seahunter,
    // Maze's End), `names` = every legal distinct name in library order. May RESTRICT / ORDER only.
    // Return true when the provider NARROWED the menu, which also withholds the fail-to-find twin.
    // Default = the Seahunter hook (Merfolk Turns' policy), so every existing deck is unchanged.
    virtual bool TapTutorPutCandidates(const GameState& s, const CardDefinition& source,
                                       std::vector<std::string>& names) const
    { (void)source; return SeahunterCandidates(s, names); }

    // (Appended at the END of the class, like every new hook: existing vtable slots keep their offsets.)
    // Guild Summit's ETB ("tap any number of untapped Gates ... draw a card for each"): the count when NO
    // searched pin rode the entry (a rollout leaf beyond the horizon, a put). `avail` = untapped Gates
    // now. Base: all of them (a card per Gate; the turn's remaining mana is the trade-off the searched
    // axis prices inside the window).
    virtual int EtbTapSubtypeDrawDefault(const GameState& s, int controller, const CardDefinition& def,
                                         int avail) const
    { (void)s; (void)controller; (void)def; return avail; }

    // ...and WHICH Gates, for any count: `idx` = battlefield indices of the eligible untapped Gates, to be
    // ORDERED (first = tapped first). Base: mana-source rank ascending (ManaSourceRank's LOWER = tap
    // earlier = least valuable), ties by battlefield order -- the mana-payment exemption's ordering.
    virtual void EtbTapSubtypeOrder(const GameState& s, int controller, std::vector<int>& idx) const
    {
        (void)controller;
        std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) {
            const CardDefinition* da = CardDatabase::Instance().LookupCached(s.battlefield[static_cast<std::size_t>(a)].card);
            const CardDefinition* db = CardDatabase::Instance().LookupCached(s.battlefield[static_cast<std::size_t>(b)].card);
            int ra = 0, rb = 0;
            { const RankObjectScope ro(&s.battlefield[static_cast<std::size_t>(a)]); ra = da ? ManaSourceRank(s, *da) : 0; }
            { const RankObjectScope ro(&s.battlefield[static_cast<std::size_t>(b)]); rb = db ? ManaSourceRank(s, *db) : 0; }
            return ra < rb;
        });
    }

    // OffersModalExileArtEnch -- does the menu carry Archdruid's Charm's mode 3 ("Exile target artifact or
    // enchantment") cast variants, one per legal target? A RESTRICTION hook (the deck provider withholds a
    // mode it proves dominated). Default true: every legal target is offered.
    virtual bool OffersModalExileArtEnch(const GameState&, const CardDefinition&) const { return true; }

    // (Appended at the END of the class, like every new hook: existing vtable slots keep their offsets.)
    // LandEntryPinCandidates -- the SEARCHED as-enters choice of a land (Maze's End I2; the land-entry pin,
    // core/SpellEffects.h): the values a land drop / a pinned put is fanned over, in order (first = the
    // unpinned default). Two shapes:
    //   * a colour-choosing LAND (etb_choose_color: the CLB Gates, Thran Portal) -> each Color ordinal on
    //     its menu (EtbColorMenu: produces minus the printed colour);
    //   * a pay-or-sacrifice land (etb_sacrifice_unless_pay: Gateway Plaza) -> 1 (pay), 0 (sacrifice).
    // Empty = no choice (no fan). A provider may RESTRICT (drop a colour the deck can never spend -- the
    // permitted sound prune) and ORDER; never collapse to one option it did not search. Never consulted
    // in human play (the viewer asks at the entry).
    virtual std::vector<int> LandEntryPinCandidates(const GameState& s, int controller,
                                                    const CardDefinition& def) const
    {
        (void)s; (void)controller;
        std::vector<int> out;
        if (!def.card.IsLand()) { return out; }
        // BLOOD SUN: every as-enters choice and enter trigger of the land is gone -- nothing to fan.
        if (LandNonManaAbilitiesSuppressed(s)) { return out; }
        const CardParams& p = def.params;
        if (p.etb_choose_color && !EtbColorChoiceIsNonSource(p))
        {
            for (Color c : EtbColorMenu(p))
            {
                const int ci = static_cast<int>(c);
                if (ci >= 0 && ci < 5 && std::find(out.begin(), out.end(), ci) == out.end()) { out.push_back(ci); }
            }
        }
        else if (p.etb_sacrifice_unless_pay.has_value()) { out = { 1, 0 }; }
        else if (p.etb_replace_sacrifice_untapped_lands > 0 || p.etb_sacrifice_lands > 0)
        {
            // A Lotus land (Lotus Vale / Scorched Ruins / Lotus Field): WHICH lands it sacrifices -- every index
            // of the multiset menu (LotusSacrificePicks, SpellEffects.h; its ORDER is this provider's
            // LotusSacrificeRanking order, below). One option = no choice = no fan.
            const int n = LotusSacrificePickCountFor(s, controller, def);
            for (int k = 0; n > 1 && k < n; ++k) { out.push_back(k); }
        }
        else if (!p.etb_untapped_recur_to_top_types.empty())
        {
            // Mystic Sanctuary / Witch's Cottage (W1-5): WHICH graveyard card of the land's types goes on top, or none
            // (decline last: the front is the playout's).
            out = RecurToTopPinsFor(s, controller, def);
        }
        return out;
    }

    // LotusSacrificeRanking -- the ORDER of the land classes a Lotus land's sacrifice menu is generated over
    // (LotusSacrificePicks, core/SpellEffects.h: every multiset is offered whatever this returns -- ORDER only, so
    // it moves which pick is the front: the beyond-horizon playout's, the d0 runner's and the human default).
    // Battlefield indices of `land_indices`, best victim first. Base: the lowest per-tap yield first (a basic before
    // a Karoo before a Lotus -- otherwise the tapped-first ranking below put the just-entered, tapped Lotus Field
    // itself at the front), then SacrificeLandCandidates' order (tapped first, spawn lands last).
    // LotusSacrificeRestrict -- a provider RESTRICTION of the Lotus sacrifice menu (LotusSacrificePicksImpl's multisets
    // of battlefield indices; -1 = the entering Lotus Field counted before it is on the battlefield): it may only drop
    // entries, never add or reorder one. Autonomous play only (the caller skips it under human play). Default: keep all.
    // `def` = the entering Lotus land (a Vale / Ruins is not on the battlefield yet; a Field is).
    virtual void LotusSacrificeRestrict(const GameState& s, int controller, const CardDefinition& def,
                                        std::vector<std::vector<int>>& picks) const
    { (void)s; (void)controller; (void)def; (void)picks; }
    virtual std::vector<int> LotusSacrificeRanking(const GameState& s, int controller,
                                                   const std::vector<int>& land_indices) const
    {
        std::vector<int> out = SacrificeLandCandidates(s, controller, land_indices);
        auto yield = [&](int i) -> int
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(s.battlefield[static_cast<std::size_t>(i)].card);
            return (d != nullptr && d->params.produces_amount > 1) ? d->params.produces_amount : 1;
        };
        std::stable_sort(out.begin(), out.end(), [&](int a, int b) { return yield(a) < yield(b); });
        return out;
    }

    // CrossingDumpWithoutLandDominated -- Manabond's end-step "you may reveal your hand and put all land cards
    // from it onto the battlefield. If you do, discard your hand" with NO land in hand: "yes" only discards the
    // hand. A RESTRICTION hook (Maze's End I3b; core/SpellEffects.h PerformEndStepManabond): true drops "yes"
    // from the searched menu, sound only for a deck where no card gains from a discard, a card in the
    // graveyard, or a smaller hand. Default false: both answers are searched. Never consulted in human play.
    virtual bool CrossingDumpWithoutLandDominated(const GameState&, int /*controller*/) const { return false; }

    // AlternateWinNeedsAction -- is ProjectsAlternateWin's win one that only a specific ACTION realises (Maze's
    // End's {3},{T} activation), rather than a board-level loss the turn produces whatever the plan does (a
    // deck-out)? True keeps the board-level projection OFF the plan enumeration's per-plan `wins` label
    // (TurnSolver.cpp, EnumeratePlansWithLand's subset loop), where it marked EVERY plan of the turn a win --
    // and SolveWithLookahead returns the first such plan unexecuted at an interior node, so a plan that does not
    // activate was adopted unsearched and the line's later crossing choices fell to their fronts in the window
    // (Maze's End I3b, MTG_CROSSING_LAND_STATS). The activation plan's win is found by execution. Default false.
    virtual bool AlternateWinNeedsAction() const { return false; }

    // AlternateWinProjectionIgnoresCasting -- does ProjectsAlternateWin read ONLY the board (never its
    // `casting` argument)? True lets the greedy subset walk (SolveUncachedBody) and the plan enumeration ask it
    // ONCE per call instead of once per scored subset -- the board is const for the whole walk, so the answer
    // cannot differ between subsets and the hoist is byte-identical by construction. A pure per-node cost fix
    // (Maze's End P1: the per-subset call was 10.7% + its Gate-name scans ~12% of a tail game's wall). Default
    // false: every override that might read `casting` keeps the per-subset call.
    virtual bool AlternateWinProjectionIgnoresCasting() const { return false; }

    // NoWinLeafProgress -- DEFAULT 0 (every deck byte-identical). ALTERNATE-WIN PROGRESS for the graded no-win
    // leaf (leafeval::Quantity, GradesNoWinLeaf): a value SUBTRACTED from the leaf quantity (lower = better), in
    // the quantity's own units -- 1,000,000 per point of opponent life -- so a deck whose win is not damage can
    // state its progress as LIFE-EQUIVALENT. Read only when a rollout reaches the horizon with no win, so it
    // only ever orders equal-win-turn no-win lines; a win inside the horizon still beats any of them. For a deck
    // whose opponent life never moves (Maze's End: ten Gate names) the life term ties every no-win leaf and the
    // search is blind beyond the win turn without this (P1: 18.6M life-equal ties of 33.9M published).
    // Evaluation, not a prune: it removes no option.
    virtual long long NoWinLeafProgress(const GameState&) const { return 0; }

    // TapTutorPutEval -- DEFAULT 0 (byte-identical). The plan-scoring `eval` of a TapTutorPut activation that
    // fetches `target` (kTutorDeclineTarget = the fail-to-find). The greedy walk ranks a subset by the sum of
    // its candidates' evals, so at 0 an activation whose value is progress toward an alternate win (Maze's End
    // fetching a NEW Gate name) ties with not activating and the beyond-horizon playout leaves it to the
    // tie-break (P1: the d0 policy won 21/60 games by T8). Evaluation of an option, never a prune: the searched
    // walk still enumerates every target.
    virtual int TapTutorPutEval(const GameState&, const CardDefinition& /*source*/, const std::string& /*target*/) const
    { return 0; }

    // (Appended at the END of the class, like every new hook: existing vtable slots keep their offsets.)
    // LandPlayOffered -- may a land drop (the plan enumeration's land menu) or an autonomous Burgeoning put offer
    // this land? A RESTRICTION hook (Maze's End P5: Gateway Plaza is not played when its {1} cannot be paid on
    // entry -- the forced sacrifice is dominated by keeping the card). Default true: every land offered. Never
    // consulted in human play or under the unpruned gate.
    virtual bool LandPlayOffered(const GameState&, int /*controller*/, const CardDefinition&) const { return true; }
    // ...and does the BEYOND-HORIZON greedy land choice honour LandPlayOffered too (Blood Sun step 6d)? The playout's
    // drop (GreedyLandChoice / GreedyLandChoiceIndex -- the d0 runner's TryPlayLand, the executor's greedy drop --
    // ActivationColorLandIndex, and the rollout's SimulateLandPlayOne) then skips a land the provider's restriction
    // refuses, so a leaf does not value a line the search never plays (Blood Sun: a Scorched Ruins dropped before
    // Blood Sun). OPT-IN, default false: every other provider's playout is unchanged (Maze's End keeps its greedy).
    virtual bool GreedyLandHonoursOffer() const { return false; }

    // CrossingDumpAllLandsDominatesNo -- Manabond's "you may reveal your hand and put all land cards ..." when the
    // hand is ALL lands: "yes" puts every card and discards nothing. True drops "no" from the searched menu (Maze's
    // End P5, USER 2026-11-18: "no" with only lands pruned). Default false: both answers searched. Never consulted
    // in human play.
    virtual bool CrossingDumpAllLandsDominatesNo(const GameState&, int /*controller*/) const { return false; }

    // PlanListFilterLive / PlanListAdmit -- a provider's PLAN-LIST restriction, applied to every plan enumeration
    // (root and breakpoint continuation alike) right after the enumeration builds its list. Live is asked once per
    // enumeration; when true, Admit sees every plan (its actions and its land) and clears `admit[i]` for a plan it
    // removes. It may only REMOVE plans; it never adds or reorders. It may remove every plan (an empty list is
    // the ordinary no-castable-play result; Maze's End F5). Default: not live (byte-identical). Never consulted in human play or under the unpruned gate. First
    // user: Maze's End P5, Heap Gate's Treasure offered only when its mana would otherwise go unused.
    // `plan` (may be null: a caller holding no TurnSolver::Plan) is the whole TurnSolver::Plan the view was
    // taken from, opaque here (TurnSolver.h is not included); a provider that needs plan identity beyond the
    // actions and the land (ElvesProvider's group key) casts it back in DecisionProviders.cpp.
    struct PlanView { const std::vector<Action>* actions; const std::string* land; const void* plan = nullptr; };
    virtual bool PlanListFilterLive(const GameState&) const { return false; }
    // CastDominanceLive / CastDominanceClass -- a provider-DECLARED dominance premise for the engine's plan-list
    // CAST / LAND DOMINANCE FOLD (TurnSolver.cpp CastDominanceFold; Maze's End P7). Live is asked once per
    // enumeration; it must also guarantee that a land entering opens no breakpoint (no land-entry draw). Class per
    // cast card, a bit set: kCastDomAdd = casting it, when the same line can also afford it, never leaves a worse
    // state than holding it (fold A drops a breakpoint-free "P" for "P + cast"); kCastDomLandOk = not
    // order-sensitive against the land (fold B drops a land-less plan of such casts for "the same + a land");
    // kCastDomOpensBp = its cast opens a breakpoint (a plan holding it is never dropped by fold A: its continuation
    // may spend the mana). 0 = no claim; -1 = VETO: no plan holding that cast takes part (its resolution reads the
    // rest of the line). Only REMOVES plans a kept sibling dominates. Default: not live. Never consulted in human
    // play or under the unpruned gate.
    enum : int { kCastDomAdd = 1, kCastDomLandOk = 2, kCastDomOpensBp = 4 };
    virtual bool CastDominanceLive(const GameState&) const { return false; }
    virtual int  CastDominanceClass(const GameState&, const CardDefinition&) const { return 0; }
    // CastDominanceKeep -- asked for each plan the fold would otherwise be free to drop (it passed the candidate
    // tests); a nonzero mask KEEPS it from the named fold(s): the provider knows a use for the mana that plan leaves
    // unspent which its dominating sibling might not afford (Maze's End P7 x P6: an off-main Maze's End activation).
    // kCastDomKeepA blocks fold A (the sibling spends more: one more cast); kCastDomKeepB blocks fold B (the sibling
    // plays a land and spends the same -- it holds every source P holds plus the land, so a use bounded only by
    // unspent mana and untapped sources needs no B block; Maze's End P7c (c)). Restrict-only in the safe direction
    // (it can only keep). Default 0.
    enum : int { kCastDomKeepA = 1, kCastDomKeepB = 2, kCastDomKeepBoth = 3 };
    virtual int CastDominanceKeep(const GameState&, const PlanView&) const { return 0; }
    virtual void PlanListAdmit(const GameState&, const std::vector<PlanView>& /*plans*/,
                               std::vector<char>& /*admit*/) const {}

    // OffMainMazeRedeployForced -- Maze's End P6 (core/SpellEffects.h MazeOffMainRespond): an untapped Maze's End can
    // be activated IN RESPONSE to a Manabond (on a yes) or Burgeoning trigger and then put back onto the battlefield
    // by that trigger. True RESTRICTS the activate / decline choice to {activate} (the fetch target stays searched)
    // and Burgeoning's which-land menu to the returned Maze's End. Default false: activate-or-decline searched and
    // every land offered. Never consulted in human play (the person is asked).
    virtual bool OffMainMazeRedeployForced(const GameState&, int /*controller*/) const { return false; }

    // GreedyLandDropsHeld -- how many open land drops the GREEDY land play leaves OPEN for a land the turn will put
    // back in hand (Maze's End P5d: its fetch returns it to hand and the replay needs a drop). Asked at the two
    // permitted greedy drop sites only: the beyond-horizon playout's fallback drop (ApplyPlanDirect ->
    // SimulateLandPlay), where `plan` is the greedy plan about to be applied (chosen before the drop), and the
    // depth-0 runner's pre-combat drop (AIEngine), where the drop precedes the plan (`plan` == nullptr) and the
    // held drop is played after the plan's casts if nothing used it. A searched land is never affected. ORDER of
    // the turn's land plays only; nothing is removed. Default 0 -> byte-identical.
    virtual int GreedyLandDropsHeld(const GameState&, int /*controller*/, const std::vector<Action>* /*plan*/) const
    { return 0; }

    // GreedyLandFirst -- a hand index the GREEDY land ranker (GreedyLandRank: the depth-0 runner, the playout's
    // drop, and the search's last-resort land tiebreak) plays ahead of its four passes, or -1 (the passes decide).
    // ORDER only. Default -1 -> byte-identical.
    virtual int GreedyLandFirst(const GameState&, int /*controller*/) const { return -1; }

    // CrossingDumpYesOrder -- Manabond's end-step yes/no when the hand also holds NONLAND cards the "yes" would discard
    // (the all-land hand is CrossingDumpAllLandsDominatesNo's). `lands_put` = lands the yes would put. 2 = "no" is
    // dominated (RESTRICT the menu to {yes}); -2 = "yes" dominated (RESTRICT the menu to {no}); 1 = yes first; -1 = "no"
    // first; 0 = the engine's default order (yes with a land to put). Both answers stay searched for every value but +-2. Default 0 -> byte-identical. Never consulted
    // in human play. First user: Maze's End P5d-6 (USER Q2, the discard-value rule).
    virtual int CrossingDumpYesOrder(const GameState&, int /*controller*/, int /*lands_put*/) const { return 0; }
    // LandEntryOrderClass -- the deck-scoped COMMUTATION claim behind the extra-drop land-order fold (Maze's End
    // P5b, MTG_FOLD_LAND_ORDER; TurnSolver's EnumeratePlansWithLand). Two lands of the SAME class >= 0 reach the
    // same board in either entry order when nothing else happens between them: no as-enters choice, no conditional
    // entry, no entry effect another land's presence changes, and the same entry side effects (the same number of
    // draw triggers, say). -1 = order-sensitive (never folded). The engine adds the turn-level conditions (land-only
    // turn so far, pool empty, the land held since main 1). Default -1 for every land: byte-identical.
    virtual int LandEntryOrderClass(const GameState&, int /*controller*/, const CardDefinition&) const { return -1; }

    // RevelationPackageRestrict -- a provider RESTRICTION of Diabolic Revelation's AUTONOMOUS package space
    // (CardParams::tutor_up_to_x; TurnSolver CollectActions' package emitter; Blood Sun step 6c, the USER's B3).
    // `class_defs` / `caps` are index-aligned, in the provider's RevelationClassOrder rank order: a provider may only
    // LOWER a cap (0 = the class is not a target) and RAISE `x_min` (the smallest X offered; it arrives as 1, fold
    // F-R4). The rank-lex enumeration then runs over the restricted caps, so every multiset of the restricted space is
    // still enumerated exactly once (a restriction, never a pick). `hand_index` is the cast copy. It must read only
    // what every enumeration of one node agrees on (the union of hand and battlefield, the life total), never the
    // mana or the land drop of the moment -- with ONE exception, `x_afford`: the largest X the moment's mana affords
    // (the emitter's own X ceiling, before the library cap), which the X range is already a function of, so a floor
    // scoped to it restricts exactly the X values that range holds (Blood Sun step 7: the USER's B3 X = 1 rule is "for
    // when you have 6 mana"). Default: nothing restricted -> byte-identical. Never consulted in human play.
    virtual void RevelationPackageRestrict(const GameState&, int /*hand_index*/,
                                           const std::vector<const CardDefinition*>& /*class_defs*/,
                                           std::vector<int>& /*caps*/, int& /*x_min*/, int /*x_afford*/) const {}
    // RevelationPackageGroups -- a JOINT cap over several classes (Blood Sun step 6d, USER: "On the Red-source exception
    // we only need one red source": Rakdos Carnarium and City of Brass are two classes, at most one of either per
    // package). `class_defs` is the restricted, index-aligned rank list; fill `group[k]` (-1 = none; resized by the
    // caller to class_defs.size(), all -1) and `group_cap[g]`. A RESTRICTION: the emitter skips a multiset over a group's
    // cap, and a skipped multiset takes no wave ordinal, so the restricted space is still enumerated exactly once.
    // Default: no group -> byte-identical. Never consulted in human play.
    virtual void RevelationPackageGroups(const GameState&, const std::vector<const CardDefinition*>& /*class_defs*/,
                                         std::vector<int>& /*group*/, std::vector<int>& /*group_cap*/) const {}
    // RevelationTwinFoldForced -- true holds fold F-R2 (Lotus Vale == Lotus Field) whenever a Blood Sun suppresses land
    // abilities, even while a card that could end that Blood Sun is reachable (revpkg::TwinFoldLive's conservative
    // scan). A provider-owned identity the USER ruled (B3 (c): "with blood sun out, Lotus Field and Vale are the same
    // so they can be collapsed"). Default false: the engine's conservative condition -> byte-identical.
    virtual bool RevelationTwinFoldForced(const GameState&) const { return false; }
    // RevelationPackageRefused -- a provider RESTRICTION of ONE multiset of the autonomous package space (Blood Sun step
    // 6e, USER B8: "Searching for only Revelation wouldn't be worth it and should be pruned. (i.e. keep the mana)").
    // `class_defs` / `counts` are the restricted, index-aligned rank list and the multiset's copies per class. True skips
    // it exactly like a group-cap overflow: a skipped multiset takes no wave ordinal, so the rest of the restricted space
    // is still enumerated exactly once. Default false -> byte-identical. Never consulted in human play.
    virtual bool RevelationPackageRefused(const GameState&, const std::vector<const CardDefinition*>& /*class_defs*/,
                                          const std::vector<int>& /*counts*/) const { return false; }
    // OffersOpponentLookTarget -- may autonomous play cast a "target player" look-and-exile spell (Dimir Machinations,
    // CardParams::look_top_target_player_exile_reorder) at the OPPONENT? The engine offers both targets (U3: neither is
    // inert); false RESTRICTS it to the self target (Blood Sun step 6e, USER B5). Default true -> byte-identical. Never
    // consulted in human play (the target is the person's board click).
    virtual bool OffersOpponentLookTarget(const GameState&, const CardDefinition&) const { return true; }
    // EnchantPlayerOpponentFirst -- P14, "Enchant player" Auras (CardParams::enchant_player). The ENGINE offers BOTH
    // players as the Aura's target (one cast variant each, Action::player_target; neither is pruned -- the plan's
    // Humility question "Curse opponent-only prune?" is default OFF); this hook only ORDERS them: true puts the
    // OPPONENT variant first (the enumeration's base slot, the greedy runner's / provider-first tie winner) and the
    // self variant after it with the lowest eval; false the reverse. It also picks the human prompt's DEFAULT. Default:
    // a Curse (a card that harms the enchanted player: any curse_* param, or the Curse subtype) goes to the opponent
    // first; any other player Aura (Paradox Haze) to its caster first.
    virtual bool EnchantPlayerOpponentFirst(const GameState&, const CardDefinition& def) const
    {
        const CardParams& p = def.params;
        if (p.curse_enchanted_player_creatures_power < 0 || p.curse_enchanted_player_creatures_toughness < 0
            || p.curse_enchanted_player_creatures_humility || p.curse_enchanted_player_activation_lock
            || p.upkeep_put_curse_attached_same_player)
        { return true; }
        for (const std::string& st : def.card.m_subtypes) { if (st == "Curse") { return true; } }
        return false;
    }
    // UpkeepCursePutOptions -- P14, Curse of Misfortunes' searched upkeep "may" (PerformUpkeepCursePuts,
    // SpellEffects.h). `names` arrives as the ENGINE's full legal menu: "" (decline: no search, no shuffle) first, then
    // every distinct Curse name in the controller's library not already attached to `enchanted_player`, in library
    // order. The provider may only REORDER it (entry 0 is the playout's pick beyond the horizon and the human prompt's
    // default); an override must keep every entry (the engine re-adds anything dropped, at the end). Default: the
    // first eligible Curse (take it), then the rest, decline last -- a put is free and thins the library.
    virtual void UpkeepCursePutOptions(const GameState&, int /*controller*/, int /*enchanted_player*/,
                                       std::vector<std::string>& names) const
    {
        if (names.size() > 1 && names.front().empty()) { std::rotate(names.begin(), names.begin() + 1, names.end()); }
    }
    // OpponentEdictVictimOrder -- P26, Cruel Reality's "that player sacrifices a creature or planeswalker of their
    // choice" (PerformEnchantedPlayerUpkeepCurses, SpellEffects.h). `nums` arrives as the card numbers of the legal
    // victims (creatures and planeswalkers `victim` CONTROLS) in battlefield order; for the SEARCHING victim it is
    // already folded to one representative per identity class (EdictVictimClasses, a sound fold). REORDER only: the
    // front is (a) the opponent model's pick where the victim is not the searching side (the passive goldfish
    // opponent, or the other duel side inside our lookahead) -- a forecast, not a decision of ours -- and (b) the
    // playout's pick beyond the horizon / the human prompt's default where the victim searches; inside the window the
    // victim's choice is a searched rank on the upkeep axis. The engine re-adds anything dropped. Default: least
    // valuable first -- a token (a spawn) before a card, a creature before a planeswalker, then the lowest power, then
    // the lowest toughness (the Fleshbag / Mogis passive rule; spawns are vanilla, so every goldfish pick is equivalent).
    virtual void OpponentEdictVictimOrder(const GameState& s, int /*victim*/, std::vector<int>& nums) const
    {
        auto rank = [&](int num) -> std::tuple<int, int, int, int>
        {
            for (const Permanent& p : s.battlefield)
            {
                if (p.card.m_number != num) { continue; }
                const bool token = p.is_token || GameState::IsSpawnNumber(num);
                const bool walker = p.card.HasType(CardType::Planeswalker) && !p.card.IsCreature();
                return { token ? 0 : 1, walker ? 1 : 0, p.EffectivePower(), p.EffectiveToughness() };
            }
            return { 2, 2, 0, 0 };
        };
        std::stable_sort(nums.begin(), nums.end(), [&](int a, int b) { return rank(a) < rank(b); });
    }
    // SurveillanceDrawOrder -- P26, Curse of Surveillance's "any number of target players other than that player each
    // draw N" -- two-player: the Aura's CONTROLLER draws N (1) or nobody does (0), a searched choice on the upkeep axis
    // (USER Q1 default: both options searched, NO fold). `opts` arrives as {1, 0}. REORDER only: entry 0 is the
    // playout's pick beyond the horizon and the human prompt's default. Default: draw first (near-dominant; a short
    // library or a draw punisher on us is exactly why "decline" stays searched).
    virtual void SurveillanceDrawOrder(const GameState&, int /*controller*/, int /*n*/, std::vector<int>& /*opts*/) const {}
    // P17UpkeepOrderOptions -- P17, the ORDER of our simultaneous upkeep triggers that read the hand (CR 603.3b;
    // PerformP17UpkeepTriggers, SpellEffects.h). Asked only when the order is a real decision (Well of Lost Dreams on our
    // battlefield and two or more distinct trigger kinds left); one call per resolution position ("which kind resolves
    // next"). `kinds` arrives as the engine's canonical order: Land Tax (key -N, N = its basics) first, then each life-gain class key
    // ((per << 8) | offset) by ascending offset -- Venser's Journal (offset 0) before Ivory Tower (offset 4), so the
    // bigger gain feeds Well's X first. REORDER only (entry 0 is the playout's pick beyond the horizon and the human
    // prompt's default); the engine re-adds anything dropped.
    virtual void P17UpkeepOrderOptions(const GameState&, int /*controller*/, std::vector<int>& /*kinds*/) const {}
    // WellDrawXOptions -- P17, Well of Lost Dreams' X for one life-gain event (0 = decline). `xs` arrives as the engine's
    // canonical order, cap down to 0 (cap = min(life gained, generic mana payable now, cards left in the library) --
    // drawing past the library is dominated by drawing it all: the same cards, and a loss). REORDER only (entry 0 is
    // the playout's pick beyond the horizon and the human prompt's default); the engine re-adds anything dropped.
    virtual void WellDrawXOptions(const GameState&, int /*controller*/, int /*gained*/, std::vector<int>& /*xs*/) const {}
    // SearchesShockLandPay -- does the autonomous land DROP search a shock land's "As this land enters, you may pay N
    // life. If you don't, it enters tapped." (etb_pay_life_to_untap) as two land options, pay / tapped (the land-entry
    // pin, LandShockPayPinned in SpellEffects.h), instead of the engine rule "pay whenever life stays above 0"?
    // Meaningful only where our life can lose the game (GameState::own_death_live): with life as bookkeeping, paying is
    // never worse than a tapped land. OPT-IN, default false: every other provider's drop is unchanged (Blood Sun step 7:
    // Overgrown Tomb in a deck whose Fastbond / City of Brass / Grim Tutor life matters, B1).
    virtual bool SearchesShockLandPay() const { return false; }
    // EtbTapSubtypePayFirst -- Guild Summit's tap set as a MANA-PAYMENT CONSEQUENCE of the line (Maze's End,
    // MTG_MAZE_SUMMIT_PAY_FIRST): `elig` = the eligible untapped Gates (battlefield indices, EtbTapSubtypeOrder's
    // order). A provider that implements it pays the REST of the applying line first (a real colour-aware payment)
    // and REORDERS `elig` so the Gates that payment does not use come first (each part keeping its order), returning
    // how many those are: the resolution taps them (unpinned) or the first N (a pin). -1 = not implemented here (the
    // count is EtbTapSubtypeDrawDefault's, the order untouched). Default -1 -> byte-identical.
    virtual int EtbTapSubtypePayFirst(const GameState&, int /*controller*/, const CardDefinition&,
                                      std::vector<int>& /*elig*/) const { return -1; }
    // PlanListAdmitAt -- PlanListAdmit with the enumeration's phase: `is_pre_combat` true for a pre-combat main's
    // enumeration (root or continuation), false for the post-combat main's. The engine calls THIS (after
    // PlanListFilterLive); the default forwards to PlanListAdmit, so a provider that only overrides PlanListAdmit is
    // byte-identical. Same contract: REMOVE only, never add or reorder; never consulted in human play or under the
    // unpruned gate. First user: Elves (the USER's scaling-sink rule keeps hold-back counts only while an attack can
    // still follow, i.e. pre-combat).
    virtual void PlanListAdmitAt(const GameState& s, bool /*is_pre_combat*/, const std::vector<PlanView>& plans,
                                 std::vector<char>& admit) const
    { PlanListAdmit(s, plans, admit); }

    // PlanListFilterBeforeAxes -- ALSO apply the plan-list restriction above (PlanListFilterLive / PlanListAdmitAt)
    // to the BASE list, after the breakpoint variants and before the sub-decision axes fan it out (TurnSolver.cpp
    // PreAxesProviderPlanListFilter). The restriction still runs at the end as before. A MEMORY bound, not a new
    // prune: it is sound only for a restriction whose verdict on an axis variant equals its verdict on the variant's
    // base -- i.e. one the axes commute with, so removing a base before the fan removes exactly the variants the end
    // filter would remove after it. Without it the axes materialise every variant of plans the end filter then
    // drops (Elves 2026-11-26: a 240,928-plan continuation list fanned to 1.66M plans, ~12 GB in one game, before
    // the scaling rule kept a few thousand). Default false: byte-identical. ElvesProvider: true.
    virtual bool PlanListFilterBeforeAxes(const GameState&) const { return false; }

    // =================================================================================================================
    // DUEL (1v1) PROVIDER HOOKS (docs/design/duel-provider.md B; docs/design/duel-audit-round2.md WP11 / G2 / G8).
    // USER ruling 1 (2026-12-06): "We will have to work on removing and editing prunes for the purposes of 1v1 play,
    // likely in a separate provider, but with some code in common." A duel side's state carries a DUEL provider
    // (ai/duel/<Deck>Duel.h: `<Deck>Duel final : DuelBase<<Deck>Provider>`, selected by duelprov::SelectDuelProvider at
    // duel setup); every goldfish, control and mulligan-only game keeps the goldfish provider. Duel-ness is therefore a
    // property of the provider stamped on the state (inherited by every search copy), not a thread-local.
    //
    // EVERY hook below has a GOLDFISH-IDENTICAL default: a goldfish provider answers exactly what the engine does today,
    // and DuelBase / a <Deck>Duel class overrides it. The PRE-DECLARED hooks have NO call site yet: each is wired by the
    // work package named beside it, which then touches only its own engine site and its own ai/duel/<Deck>Duel.cpp. The
    // rules every duel hook obeys (CLAUDE.md): RESTRICT or ORDER options only, never collapse a decision to one
    // unbranched option inside the search window; the idle pass stays at every root; anything lossy is inert at
    // --budget-ms 0 or is a USER-owned arm.
    // =================================================================================================================

    // ---- identity (observability + selection; no engine path branches on these yet) ----
    // True only for a duel class (DuelBase<>).
    virtual bool IsDuelProvider() const { return false; }
    // The duel class's own name for logs ("EnchantedEveningDuel"); nullptr for a goldfish provider. Name() stays the
    // deck's archetype name in both, so every Name()-keyed site and the [play] line are unchanged.
    virtual const char* DuelName() const { return nullptr; }
    // The per-matchup OPPONENT PROFILE (G8; ai/duel/OpponentProfile.h) this duel provider was constructed with, derived
    // from the opponent's decklist card data at duel setup. nullptr for a goldfish provider.
    virtual const duelprov::OpponentProfile* DuelOpponent() const { return nullptr; }
    // THE END-OF-OPPONENT'S-TURN FETCH RULE (s10fix-cyc2 item 1; USER 2026-12-31, verbatim: "Cracking at the end of the
    // opponent's turn makes sense when we don't use the mana. To be clear here, though. I'm not suggesting that we search
    // such things. I'm suggesting that we don't search and just simply crack it as late as we can prior to needing the
    // mana. We should only hold beyond the end of the opponents turn if we need the landfall." + "(or I guess if we can't
    // afford to pay the life we may also hold it)" + on a known top: "A top that we know and care about should also have
    // an exception, but we should use heuristics as much as possible to mitigate any costs from that."). A ONE-OPTION
    // PRUNE of the end-of-turn crack-vs-hold choice for `controller`'s held fetch (DuelRunner.cpp EndOfTurnFetchCracks):
    // 0 = crack (the target is still searched among the ruled targets), > 0 = hold (duelprov::EotFetchHold: 1 landfall,
    // 2 life, 3 known top), -1 = no rule (the searched crack-vs-hold; every goldfish provider). DuelBase answers it with
    // the shared rule (duelprov::EotFetchHoldOf, DuelProviders.h).
    virtual int DuelEotFetchHold(const GameState& /*s*/, int /*controller*/) const { return -1; }
    // ...and the rule's KNOWN-TOP heuristic (MTG_FETCH_HOLD_KNOWN_TOP): do we CARE about the cards we know are on top of
    // `controller`'s library (`top`: every known position, top first -- a Brainstorm put-back, Ponder's keep, a tutor to
    // the top, Long-Term Plans' placement)? true = a crack's shuffle would throw away something the deck wants, so the
    // fetch is held; false = the known top is junk we are happy to shuffle (a JUNK put-back: cracking after Brainstorm is
    // the point). `s` is the view of our coming turn (duelprov::EotNextTurnView: we are active, our permanents untapped,
    // the land drop open). A cheap provider read, never a search. Default: the deck's Ponder keep rule on the set
    // (KeepReorderTop: keep iff some card passes ScryKeepOnTop). CycloneProvider reads its expendability model.
    virtual bool KnownTopWorthHolding(const GameState& s, int controller, const std::vector<Card>& top) const
    { (void)controller; return KeepReorderTop(s, top); }
    // THE PONDER HINT (s10fix-cyc2 item 2; MTG_DUEL_PONDER_HINT, DEFAULT OFF; USER 2026-12-31, verbatim: "I would
    // recommend pulling in heuristic hints on this as needed based on our discard heuristic needs to help address one bad
    // future cases. Unlike clairvoyant lookahead sometimes the heuristics will be smarter."). The deck's discard-ranking
    // verdict on a Ponder-style look (`looked`, top first, as the player sees it before choosing): +1 KEEP (the look holds
    // what the deck needs now), 0 SHUFFLE (every card is bottom-bucket), -1 no verdict. Read ONLY by the K-sample
    // resolution chooser (AIEngine::BlindChooseDrawSpell) when its keep-vs-shuffle preference rests on one sample
    // (nck::RestsOnOneSample): then the hinted option is played; otherwise the searched pick stands. Default -1 (inert).
    virtual int PonderHintVerdict(const GameState& s, int controller, const std::vector<Card>& looked) const
    { (void)s; (void)controller; (void)looked; return -1; }
    // THE PITCH ALTERNATIVE COST'S CANDIDATES (s12fix-ee item 8; Force of Vigor's "exile a green card from your hand",
    // Force of Will's blue card). `cands` = card numbers in `controller`'s hand of `s` (one per name, cheapest first:
    // DuelRunner PitchCandidates); the caller SEARCHES the pitch among what is left (SearchPitch), and skips the search
    // when one card is left. A RESTRICTION only (never empty it): the deck's DISCARD BUCKETING picks the card it can best
    // afford to lose (USER 2026-08-21: discard choices are bucket-shaped; USER 2026-12-31 prune item 5: "We already should
    // be using our discard bucketing, but modify it to work in 1v1"). Default: no restriction (every card searched).
    virtual void DuelPitchRestrict(const GameState& s, int controller, std::vector<int>& cands) const
    { (void)s; (void)controller; (void)cands; }
    // The SHARED-MULLIGAN key component (duel-provider.md B.3): two sides whose mulligans may differ must not share one
    // cached mulligan. DuelBase answers "duel:<DuelName>" (profile-independent: no duel class reads the profile in the
    // mulligan yet). A duel class that makes its keep / bottoming depend on the opponent profile MUST override this to
    // include the profile bits (OpponentProfile::Key()), or two matchups will share one mulligan.
    virtual std::string DuelMulliganKey() const { return "goldfish"; }
    // A card THIS deck relies on as a lock or combo piece (an opponent's profile reads it for relies_on_art_ench: "any
    // card the deck's provider names as a lock or combo piece", round-2 Q1 default). Read only from the deck's duel
    // class at duel setup; never in play. Default false.
    virtual bool IsLockOrComboPiece(const CardDefinition&) const { return false; }
    // LAND HATE, OPPOSING LANDS FIRST (WP-B item 6, duel review set 1, merfolk audit F1): an islandize effect's land
    // targets (Spreading Seas' host, a kicked Tide Shaper's land) list the OPPONENT's lands before our own
    // (OrderLandHateHosts, SpellEffects.h). An ORDER only -- every legal target stays a searched variant; it decides
    // only which of two equally scored lines is found first. DuelBase: true (a real opponent's lands are the effect's
    // point: 59/59 Seas casts and 8/8 kicked Shapers in the set-4 corpus hit Merfolk's OWN land, in battlefield order).
    // Default false: goldfish order unchanged. A deck refinement (MER4, IslandizeHostOrder on wip/duel-threat-tiers)
    // runs AFTER this partition and keeps it (a stable reorder of the opposing lands).
    virtual bool LandHateOpposingFirst(const GameState&) const { return false; }
    // ---- DUEL THREAT TIERS (docs/design/duel-threat-tiers-draft.md section 0 / E1; duel-heuristic-prunes.md item 1) ----
    // Declared by the deck that OWNS the permanents and read by the OPPONENT (the remover) through DuelBase, from the
    // REMOVER's state: the permanent at `perm_index` is the owner's, usually a projection there ("<name> (opp)", number
    // kDuelProjectionBase + n, no definition -- read names through duelprov::BaseName). Public information only.
    // ThreatTier: larger = answer first. 0 = untagged (falls through to DuelBase::RemovalValue); a tagged permanent is
    // tier * kThreatTierStep + a within-tier score in [0, kThreatTierStep). T0 = 4, T1 = 3, T2 = 2, T3 = 1, and the
    // draft's "below T3" (an empty Oblivion Ring) = a score inside tier 0 above untagged. Default: untagged.
    // `ctx` (the remover's): the answer kind and the remover's own class (ThreatCtx). Above T0 sits a declaration's
    // ALWAYS-FIRST class (5 * kThreatTierStep: Opalescence under a live Wave + Opalescence combo, USER Q4 2026-12-22).
    static constexpr int kThreatTierStep = 100;
    virtual int ThreatTier(const GameState&, int /*perm_index*/, const ThreatCtx& /*ctx*/) const { return 0; }
    // ThreatAnswerFirst: the owner's answer-first class (MER3: Merfolk's lords, an Image copying one, the Island-maker
    // while a lord is out). While any permanent of the class is on the battlefield, a remover running the MER3 rule
    // restricts its single-target Oblivion Ring / Parallax Wave answers to the class. Default: none.
    virtual bool ThreatAnswerFirst(const GameState&, int /*perm_index*/) const { return false; }
    // ThreatOrderTargets: the REMOVER orders the battlefield indices `idx` (any mix of sides) by the opponent's
    // declared tier, opposing permanents first, when the duel threat-order lever (MTG_DUEL_THREAT_ORDER) is on. An
    // ORDER only, never a removal. `temporary`: the answer returns the permanent (a bounce; ThreatCtx). Default (and
    // lever off): no reorder.
    virtual void ThreatOrderTargets(const GameState&, int /*controller*/, std::vector<int>& /*idx*/,
                                    bool /*temporary*/) const {}
    // IslandizeHostOrder (MER4): ORDER the land targets (card numbers) of an islandize effect we control (Spreading
    // Seas' host, kicked Tide Shaper). An order only. Default: no reorder.
    virtual void IslandizeHostOrder(const GameState&, int /*controller*/, std::vector<int>& /*land_numbers*/) const {}
    // LandAuraHostOrder (s12fix-ee item 3): ORDER the hosts (land card numbers) of OUR land Aura `aura` (Wild Growth,
    // Utopia Sprawl) before the cast variants are emitted (TurnSolver CollectActions). An order only: every host stays a
    // variant; it decides which host a tie between equal lines takes. Default: no reorder.
    virtual void LandAuraHostOrder(const GameState&, int /*controller*/, const CardDefinition& /*aura*/,
                                   std::vector<int>& /*land_numbers*/) const {}

    // ---- the duel switches that move INTO DuelBase (duel-provider.md B.1). Today they are thread-locals set by
    // DuelRunner (core/DuelHooks.h) and read at their engine / channel sites; DuelBase answers from the same
    // thread-locals, so moving a site from the thread-local to the hook is a byte-identical swap. Goldfish defaults
    // equal the thread-locals' goldfish values. (Sites: Vexing Devil SpellEffects.h VexingDevilOpponentTakesDamage;
    // fetch mode DecisionProviders.cpp NarrowOnPlayFetch; block prune DuelChannel.h BlockPrune; land timing is
    // already the LandTimingRuleLive hook above.)
    // Vexing Devil: the defender decides (USER 2026-12-04 ruling 2c). Default false = the passive rule.
    virtual bool DuelVexingDefender(const GameState&) const { return false; }
    // Fetch targets on a duel side: -1 = not a duel side (the goldfish width), else duelhook::t_fetch_mode's 0/1/2/3.
    virtual int DuelFetchMode(const GameState&) const { return -1; }
    // The "ruled" fetch mode's prune (t_fetch_mode == 3, WP21; DuelBase: duelprov::RuledFetchPrune with the opponent
    // profile's pressures_life). RESTRICT / ORDER only (the basics rule orders). `off_turn` = the end of the
    // opponent's turn crack; `fetch` = the fetchland being cracked (DUEL-FETCH does not count it as a remaining fetch).
    // Default: no prune.
    virtual void DuelFetchTargets(const GameState&, int /*controller*/, std::vector<std::string>& /*cands*/,
                                  bool /*off_turn*/, const CardDefinition* /*fetch*/) const {}
    // The defender's obvious-no-block prune (USER 2026-12-04 ruling 1b; LOSSY, manifest "block_prune", default off).
    // Default false. (The per-side switch still lives in SideConfig::block_prune until WP-block moves it.)
    virtual bool DuelBlockPruneLive(const GameState&) const { return false; }
    // DuelGiftAlwaysTaken (WP20; USER 2026-12-06 Q4: "If you are gaining life it is probably safe to always gift"): a
    // PRUNE of the duel driver's searched gift-vs-hold decision at the turn boundary (DuelRunner EndOfTurnGifts: the
    // Forbidden Orchard gift-only tap at the end of the opponent's turn, Varchild's War-Riders' pay vs sacrifice).
    // True = the hold options are removed and every gift is taken. Read on the REAL duel state of `controller`'s side
    // only. Default false: the decision is searched.
    virtual bool DuelGiftAlwaysTaken(const GameState&, int /*controller*/) const { return false; }
    // DuelAlwaysSweepsCreatures (USER 2026-12-11 Q2: "Always sweep makes sense for any opponent creatures."; 2026-12-09:
    // "always sweeping creatures immediately upon combo availability and when new creatures enter is possibly the best
    // option."): a PRUNE of the HOLD in this deck's Parallax Wave + Opalescence loop-sweep decisions while the opponent
    // controls a creature the Wave can target (SpellEffects.h OpponentHasWaveTargetCreature, checked explicitly at each
    // site). True = (1) the duel driver's response window (DuelRunner GenericWindow) takes the loop-sweep option
    // (Option::wins_ties) instead of pass, (2) its end-step sweep windows (DuelRunner SweepWindow) sweep instead of hold,
    // and (3) the side's lookahead models the same policy: the projected opponent's turn is swept before its attack
    // (DuelChannel LookaheadOpponentCombat), not only at its end step. Never applied to a human side's real decision.
    // With no such creature every one of those decisions stays searched. Default false: searched everywhere.
    virtual bool DuelAlwaysSweepsCreatures() const { return false; }

    // ---- PRE-DECLARED hooks, wired by later packages (goldfish default = today's engine behaviour) ----
    // EdictOrder (WP4, G3; R2-7..R2-9): the DEFENDER orders its own permanents for an edict / annihilator sacrifice
    // (`cands` = battlefield indices of `defender`'s legal choices, in the engine's order; reorder in place, most
    // willing to lose first). The defender's search then branches over the leading options. Default: no reorder =
    // today's oldest-first (ApplyAnnihilator), so rollouts and goldfish are unchanged.
    virtual void EdictOrder(const GameState&, int /*defender*/, int /*n*/, std::vector<int>& /*cands*/) const {}
    // DefenderPermanentValue (WP14; R2-47): extra value the DEFENDER's leaf (DuelChannel DefenderLeaf) puts on one of
    // its own permanents beyond its P/T body (a lock piece under Opalescence, a Wave with counters). Default 0 = today's
    // body-only valuation.
    virtual int DefenderPermanentValue(const GameState&, int /*owner*/, int /*perm_index*/) const { return 0; }
    // OpponentTargetOrder (WP18 / R2-49): ORDER the candidate opposing-permanent targets of `src` (battlefield indices,
    // engine order; reorder in place). An order only, never a removal: where the pick is a decision the search
    // branches over the order. Default: no reorder = today's goldfish key (EtbDestroyTargetPick / the control-mode
    // value order when ctrlperm::Active).
    virtual void OpponentTargetOrder(const GameState&, int /*controller*/, const CardDefinition& /*src*/,
                                     std::vector<int>& /*targets*/) const {}
    // SearchesOpposingEtbTargets (WP18a / R2-49): WHICH opposing permanent a targeted ETB removal takes (Shriekmaw,
    // Acidic Slime, Foundation Breaker, Skyclave Apparition) is a SEARCHED cast axis: in the decision space each
    // opposing legal target (OpponentTargetOrder's order, identity-folded) is a cast variant pinned on tutor_target
    // "OT<n>" (TurnSolver's opposing-ETB-target post-pass; #OT in both plan signatures). Default false = today's single
    // resolution pick (the goldfish opponent's permanents are inert spawns, so the pick is an identity fold there).
    virtual bool SearchesOpposingEtbTargets() const { return false; }
    // OffersUnbackedAltWipe (WP18a / R2-46): may the search cast a risky alt-cost wipe (Reverent Silence's free mode,
    // "each other player gains 6 life") with NO lifegain_to_loss enabler backing it, as REMOVAL? When true the
    // emission offers the free mode (and the {3}{G} hard cast beside it) without a Tainted Remedy, the subset validity
    // gate (SubsetHasUnbackedAltPayload) accepts it, and the provider's cast-time guard should let it through. Default
    // false = today's goldfish rule (the free mode only with an enabler: against a passive opponent with no enchantment
    // the unbacked wipe only feeds the opponent 6 life and destroys our own enchantments).
    virtual bool OffersUnbackedAltWipe(const GameState&, int /*controller*/, const CardDefinition&) const { return false; }
    // DominancePruneSound (WP18a / R2-65): may the EOT dominance PRUNE (MTG_DOM_PRUNE, default OFF) drop a dominated
    // sibling for this side? Dominance.h's premise is "the opponent never attacks or blocks", which a duel breaks
    // ("more of my permanents dominates" is unsound against Wurm drains, Reverent Silence, Manabarbs). Default true =
    // today. DuelBase answers false, so the prune stays off in every duel even when the flag is set (the census still
    // counts). Inert while the flag is off.
    virtual bool DominancePruneSound() const { return true; }
    // OffersOpponentWipeAbility (WP12a; R2-36): may the autonomous search enumerate a planeswalker / permanent ability
    // whose effect is a one-sided wipe of the OPPONENT's board (Ajani, Strength of the Pride's 0)? Default false =
    // today's engine gate (enumerated in human play only).
    virtual bool OffersOpponentWipeAbility(const GameState&, int /*controller*/, const CardDefinition& /*src*/,
                                           int /*ability_index*/) const { return false; }
    // SearchesLifelinkGrantTarget (WP19d / R2-64): Heliod, Sun-Crowned's "{1}{W}: Another target creature gains
    // lifelink" -- SEARCH the target (one plan variant per identity class of the useful targets, the ranked pick
    // first; TurnSolver's ModeSpec emission + the resolver's pin read) instead of the resolver's ranked single pick
    // (highest power). Default false = the ranked pick (goldfish: "the K axis is the searched dimension"). Never
    // consulted in human play (the board click).
    virtual bool SearchesLifelinkGrantTarget(const GameState&) const { return false; }
    // TuckRemovalX (R2-37, USER Q3 2026-12-06 "Yes, enable it."): WIDEN the X candidates of a tuck removal (Unexpectedly
    // Absent). `xs` holds the engine's set (XCandidates: {0} autonomously); append only. `max_affordable` = the largest X
    // payable now (TurnSolver drops anything above it). Default: unchanged. CritterLifegainDuel: {0, 1, the owner's
    // library size (capped at max_affordable)}.
    virtual void TuckRemovalX(const GameState&, int /*controller*/, const CardDefinition&, int /*max_affordable*/,
                              std::vector<int>& /*xs*/) const {}
    // SweepXCandidates (WP13 Toxic Deluge, ruling 2; WP15 Rolling Earthquake / Pyrohemia, ruling 9): the X (or
    // activation count) candidates of a symmetric sweep. `xs` holds the engine's set (TOP_X / TOP_K, the PD
    // NO_OVERKILL narrowing); a duel class may add {kill every opposing creature, the largest X keeping our creatures,
    // the X best for our projected life} and drop what its ruling prunes. Default: unchanged.
    virtual void SweepXCandidates(const GameState&, int /*controller*/, const CardDefinition&, std::vector<int>& /*xs*/) const {}
    // OffersSacOutletWithoutPayoff (WP12a; R2-38): offer a self-sacrifice outlet whose OWN effect is the value
    // (Fulminator Mage's nonbasic-land destruction) even with no death payoff on board. Default false = today's
    // SelfSacOutletUseful gate.
    virtual bool OffersSacOutletWithoutPayoff(const GameState&, int /*controller*/, const CardDefinition&) const { return false; }
    // OffersPutSubset (WP17, ruling 6): "put any number" (Ghalta, Stampede Tyrant) searched over held-back subsets
    // (identity-folded by name) instead of put-all. Default false = USER RULING 2026-09-17 "Put all" (goldfish).
    virtual bool OffersPutSubset(const GameState&, int /*controller*/, const CardDefinition&) const { return false; }
    // (The duel's response windows are not here: a duel provider's menus are duelresp::Responder, ai/duel/DuelResponse.h.
    // The dead DuelWindow / DuelResponseMenu / DuelCounterResponseMenu interface was deleted in WP-S0.)

    // ---- THE LAND-DROP PRUNE (USER suggestion 2026-12-19, docs/design/duel-heuristic-prunes.md "a land-drop prune";
    // MEASUREMENT ONLY, both arms default OFF, adoption is the USER's) ----
    // LandDropBeforeIdlePass -- arm P2: at a main whose land drop is still open and whose enumerated list holds a plan
    // that MAKES the drop, the hosts that append the idle pass (IdlePassMissing: FSLineWin, SolveWithLookahead,
    // NcRootPlans, EnumerateEarliestWins) do NOT append the no-land pass; the land-only plan ("play the land, do nothing
    // more") is then the phase's "do nothing more", and the K aggregate (AIEngine NC K) drops its "<pass>" candidate on
    // the same answer. THIS CONFLICTS WITH THE CLAUDE.md HARD RULE "DO NOTHING MORE IS ALWAYS AN OPTION" AS WORDED (the
    // pure idle pass is offered at every root): it exists ONLY so the USER can see what that pass costs, and whether it
    // may ever be removed is the USER's decision. Default false: the pass is appended wherever missing.
    virtual bool LandDropBeforeIdlePass(const GameState&) const { return false; }
    // LandDropPruneReason -- observability for the census: -1 = this provider has no land-drop prune; 0 = not
    // applicable on this state (the drop is made, or no land in hand); 1 = the prune's premise holds (it fires when an
    // arm is on); 2 = exception, the opponent has hand disruption; 3 = exception, enough mana is out. Never read by play.
    virtual int LandDropPruneReason(const GameState&) const { return -1; }

    // ---- P25 ARCANE DENIAL's "may draw up to N at the next upkeep" (ResolvePendingUpkeepDraws, SpellEffects.h) ----
    // UpkeepMayDrawDefault -- the count `player` draws when NO searched pin covers the upkeep (beyond the horizon: a
    // playout, the d0 runner; and a NON-searching player's projected choice). `max_k` = min(owed, library) >= 1.
    // Base: the most (README-F Q2's horizon default, "2").
    virtual int UpkeepMayDrawDefault(const GameState& /*s*/, int /*player*/, int max_k) const { return max_k; }
    // UpkeepMayDrawMaxOnly -- THE PROPOSED PRUNE (README-F Q2; USER-owned, DEFAULT OFF): restrict the searched menu to
    // drawing the most, "unless the library holds 2 cards or fewer" (generalised: unless the library holds no more
    // than the owed maximum, so drawing it all would leave nothing for the draw step). NOT a sound fold -- decking,
    // hand size and discard payoffs exist -- so it needs the USER's agreement and data (a held-out A/B on the decks
    // holding the card, plus a d8 b0 check) before any provider turns it on. MTG_UPKEEP_MAY_DRAW_MAX_ONLY=1 is the
    // measurement arm only.
    virtual bool UpkeepMayDrawMaxOnly(const GameState& s, int player, int max_k) const
    {
        static const bool s_on = EnvOn("MTG_UPKEEP_MAY_DRAW_MAX_ONLY");   // DEFAULT OFF (a lossy prune; USER decides)
        if (!s_on) { return false; }
        const int lib = static_cast<int>(s.players[static_cast<std::size_t>(player)].library.size());
        return lib > static_cast<int>(s.players[static_cast<std::size_t>(player)].pending_upkeep_may_draw) && max_k > 0;
    }
    // RestrictsFixedBurnCreatureTargets / FixedBurnCreatureTargetAdmitted -- a provider's NARROW list of opposing
    // creatures its own-turn fixed burn may target (FixedBurnCandidates, SpellEffects.h): with the restriction live, a
    // pin whose FIRST target is an opposing creature (not a planeswalker) survives only when admitted. Searing Blaze
    // (Targeting::Multi, which needs a creature) and creature-only burns are never touched; face and walkers stay.
    // Never in human play, under the unpruned gate, or on the all-legal cast check. First user: Midrange Burn's duel
    // must-kill list (prunes-deck item 10, MTG_DUEL_MBURN_MUSTKILL, DEFAULT OFF). Defaults false / true.
    virtual bool RestrictsFixedBurnCreatureTargets() const { return false; }
    virtual bool FixedBurnCreatureTargetAdmitted(const GameState& /*s*/, int /*caster*/, const CardDefinition& /*d*/,
                                                 const Permanent& /*target*/) const { return true; }
    // spd-pruneaggro (docs/design/duel-spd-pruneaggro.md): two provider RESTRICTIONS of a searched axis, each called
    // only in autonomous play outside the unpruned gate (the call sites check HumanPlayActive / DecisionUnpruned).
    // MultiBurnCreatureShortlist -- a PAIRED burn's (Searing Blaze, Targeting::Multi) opposing creature targets:
    // `creature_numbers` holds every opposing creature the pins pair with (distinct); the provider may remove entries
    // (FixedBurnCandidates then drops the pins pairing a removed creature). Emptying it is ignored. Default: keep all.
    virtual void MultiBurnCreatureShortlist(const GameState& /*s*/, int /*caster*/, const CardDefinition& /*d*/,
                                            std::vector<int>& /*creature_numbers*/) const {}
    // SacCostVictimShortlist -- an additional-cost "sacrifice a <colour> creature" spell's victims (Natural Order; the
    // tutor cast axis in TurnSolver's CollectActions, one victim per distinct name): `victim_numbers` = the card
    // numbers offered; the provider may remove entries (never all: an emptied list is ignored). Default: keep all.
    virtual void SacCostVictimShortlist(const GameState& /*s*/, const CardDefinition& /*spell*/,
                                        std::vector<int>& /*victim_numbers*/) const {}
    // OffersLifegainRemovalCast (WK-D2, docs/design/duel-idea-wk-engine.md) -- is the controller-lifegain removal (Swords
    // to Plowshares: controller_lifegain_equals_power) a plain creature removal on this state? TRUE drops the goldfish
    // Tainted Remedy gate (the enumeration gate and SubsetHasUnbackedLifegainRemoval) and makes the TARGET a searched
    // axis: one cast per identity class of the legal opposing creatures, pinned on Action::enchant_target (the #SW plan
    // signature key), resolved at that creature in the rollout and the executor. DEFAULT false: the goldfish rule (a
    // passive opponent's creature is worth nothing, so Swords only pays with a Remedy flipping the gift) -- unchanged.
    // DuelBase answers true on a REAL duel state (the other side's permanents are projections) under
    // MTG_DUEL_SWORDS_CAST (default ON: a completeness fix, the goldfish assumption does not hold against a real deck).
    virtual bool OffersLifegainRemovalCast(const GameState& /*s*/) const { return false; }
};

// ---------------------------------------------------------------------------------------------------
// Payoff / ETB-value ordering primitive (shared, deck-agnostic). Given a multiset of card NAMES that
// will enter the battlefield together -- a mass-ETB put list (Dragonstorm) or a within-turn sequence
// of entering permanents -- return them reordered so an "on-other-ETB" trigger sees the MOST later
// entries: beneficial on-other-ETB sources lead, harmful ones trail. STABLE within each band, so the
// caller's own order among order-independent picks is preserved. Param-driven (CardParams), so a NEW
// deck gets correct payoff-ordering just by handing its selected set here, in any order. Names may
// repeat (multiplicity honoured). This is the value/kind-3 ordering; the LEGALITY kind (Daybreak
// Coronet "another aura", topological/K=1) is a SEPARATE mechanism in TurnSolver (aura sequencing).
// See DecisionProviders.cpp for the band rules + the harmful-trigger extension point, and
// docs/design/sequential-plan-evaluation.md.
std::vector<std::string> OrderEntriesByEtbValue(std::vector<std::string> names);
