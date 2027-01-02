#pragma once
// THE DUEL PRUNE GATE (spd-prunefw, 2027-01-02; docs/design/duel-spd-prunefw.md). The ONE place a duel prune category
// turns "I would narrow / re-order this menu" into the menu the search branches over, so every category -- the shared
// generic ones (PruneCategories.h) and the deck agents' own -- gets the same invariants, the same reopen switches and the
// same census for free.
//
// USER rulings it enforces (verbatim in the design doc):
//  * "prune by default, reopen on confounders" (2027-01-02): a Proposal carries the confounder bits that REOPEN the
//    full menu; any set bit -> every option is kept.
//  * NO GREEDY in the search window (CLAUDE.md): a category only RESTRICTS or ORDERS. Decide never returns one option
//    out of several unless the Proposal says it is the already-allowed one-option shape (single_ok); otherwise it keeps
//    at least two, refilled in the category's canonical order.
//  * "Do nothing more" is never prunable: the Proposal's idle index is always kept.
//  * Prunes are default OFF until data + the USER's agreement (2026-12-22): each category has its own lever; the gate
//    never enables anything by itself.
//  * Human play and the unpruned audit keep every option (HumanPlayActive / DecisionUnpruned), structurally, at the gate
//    -- not per call site.
//  * CENSUS (MTG_DUEL_PRUNE_CENSUS=1, log only, changes nothing): every would-be prune at a ROOT-EQUIVALENT decision (a
//    search node whose own hand, own board and land count equal the real game's at that moment) is recorded with its
//    reopen reasons; at the end of the side's half-turn one line per record says which of our cards actually left our
//    hand and which lands entered, so an offline join (scripts/duel_prune_census.py) gives per-prune safety data from a
//    normal set run: how often the full search chose an option the prune would have cut.
//
// THE API a category (or a deck agent's prune) calls:
//     duelprune::Proposal p;
//     p.cat = "land_canon";            // census name (stable, snake_case)
//     p.n = static_cast<int>(opts.size());
//     p.keep = {...};                  // indices it would keep, canonical order
//     p.order = {...};                 // optional: full canonical order (refill / re-order source)
//     p.idle = idle_index;             // -1 if the menu has no idle option
//     p.reopen = reasons;              // duelprune::Reason bits from the confounder checks (0 = prune applies)
//     const duelprune::Result r = duelprune::Decide(state, p, MyCategoryOn(), &labels);
//     // r.keep = the indices to offer, in order; r.narrowed = whether anything was removed.
// With the category's lever OFF and no census, Decide returns every index in the original order and allocates nothing
// beyond the result vector.
#include <cstdint>
#include <string>
#include <vector>

struct GameState;

namespace duelprune
{
// Why a proposal was not applied (census vocabulary; bit positions).
enum Reason : int
{
    kHuman,               // human play: every option
    kUnpruned,            // MTG_UNPRUNED audit
    kIncompleteList,      // an opposing card the confounder table does not classify (fail safe)
    kColourNeed,          // our hand needs a colour we do not make and the options differ in making it
    kOwnLandMatters,      // a card of ours cares which land / subtype / class we play
    kOppReopen,           // an opposing card's land rule says reopen
    kOppPromote,          // an opposing card's land rule promoted a class (info: the keep set is the alternative order)
    kOppDemote,           // ...demoted a class (info)
    kCounterEmptiesHand,  // a counter deck and the land is our last card (USER 2026-12-30 counter ruling)
    kPunisher,            // a tagged land-drop / hand / discard punisher is likely
    kUnclassifiedOption,  // one of OUR options is not classified: kept, never narrowed
    kCategoryDefined,     // a category-specific reason (deck agents: pack their own detail into the label text)
    kReasonCount
};
const char* ReasonName(int r);
std::string ReasonText(std::uint32_t bits);
constexpr std::uint32_t Bit(Reason r) { return 1u << static_cast<unsigned>(r); }
// The reasons that are INFORMATION only (the proposal still applies): an alternative canonical order was chosen.
constexpr std::uint32_t kInfoBits = (1u << kOppPromote) | (1u << kOppDemote);

struct Proposal
{
    const char* cat = "?";
    int n = 0;
    std::vector<int> keep;       // indices kept, in canonical order (must be non-empty when n > 0)
    std::vector<int> order;      // optional full canonical order of all n indices (refill source; empty = 0..n-1)
    int idle = -1;               // the "do nothing more" option (never removed)
    bool single_ok = false;      // a one-option keep is the already-allowed one-option prune shape
    bool reorder_only = false;   // the category only ORDERS: keep every option, in `order`
    std::uint32_t reopen = 0;    // Reason bits; any bit outside kInfoBits reopens the full menu
};

struct Result
{
    std::vector<int> keep;       // what to offer, in order
    bool narrowed = false;       // something was removed
    bool reordered = false;      // the order differs from 0..n-1
    bool reopened = false;       // a confounder reopened the menu
};

// The gate. `enabled` = the category's own lever (EnvOn + heurarm slot, read by the caller). `labels` (optional, size n):
// each option's census label (a card name where there is one, so the end-of-turn join can match it).
Result Decide(const GameState& s, const Proposal& p, bool enabled, const std::vector<std::string>* labels = nullptr);

// MTG_DUEL_PRUNE_CENSUS (log only; env only, it never changes play).
bool CensusOn();
// int13k-g census unification: ONE report for every duel prune under MTG_DUEL_PRUNE_CENSUS. A prune that does not go
// through Decide (spd-prunecyc / spd-remand's SpdPrunes.h sites, spd-pruneaggro's AggroPrunes.h Census) feeds its counts
// here: `evals` calls, `narrowed` of them that removed (or, lever off, would remove) something, `reopened` of them kept
// whole by a confounder. They join Decide's own counts in the half-turn's `[prune-census-sum]` line (when the calling
// thread has a CensusRoot) and, always, in the process totals printed at exit as one `[prune-census-total] cat= evals=
// would_narrow= reopened=` line per category (Decide's categories included). No-op unless the census is on.
void NoteCount(const char* cat, long long evals, long long narrowed, long long reopened);

// ---- the generic categories' levers (DEFAULT OFF; heurarm slots so one pooled batch A/Bs each per job) ---------------
bool LandCanonOn();       // MTG_DUEL_PC_LAND_CANON
bool TargetTwinOn();      // MTG_DUEL_PC_TARGET_TWIN
bool EarlyLandTagsOn();   // MTG_DUEL_PC_EARLY_LAND_TAGS

// ---- deck opt-in (src/cards/data/duel_prune_optin.json: USER-owned per-deck data, like cast orders) ------------------
// A category applies to a deck only when its lever is on AND the deck opts in. `deck` = the provider's DuelName().
bool OptedIn(const char* deck, const char* cat);
int OptParam(const char* deck, const char* cat, const char* key, int dflt);
// Test hook: replace the opt-in JSON text ("" restores the file). Unit tests only.
void SetOptInForTest(const std::string& json_text);

// ---- census root (DuelRunner installs one around each side's half-turn, on that side's thread) ------------------------
class CensusRoot
{
public:
    CensusRoot(const GameState* real, const char* job, int gi, int round, const char* side);
    ~CensusRoot();
    CensusRoot(const CensusRoot&) = delete;
    CensusRoot& operator=(const CensusRoot&) = delete;
    struct Impl;
private:
    Impl* m_impl = nullptr;
};
// The root-equivalence key of a state: turn, active player, our land drops this turn, our hand and our permanents by card
// number (tapped state excluded: tapping mana inside a line is not a different decision point for these menus).
std::uint64_t RootSig(const GameState& s);
}  // namespace duelprune
