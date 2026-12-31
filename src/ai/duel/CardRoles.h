#pragma once
// DUEL CARD ROLES (prunes-ee task A; USER 2026-12-31 item 3: "We should probably have all cards classified with
// information on this to help with prune definitions."). The ONE reader of src/cards/data/duel_card_roles.json: per-CARD
// prune-relevant facts (lords and other benefits to the team, cost reduction, ETB value and whether a blink re-triggers
// it for its controller, combat relevance, mana, combo / lock pieces, removal / counter kinds, punisher patterns) for
// duel PRUNES, ORDERS and RANKINGS. Never rules: no rules code reads this table, and rules data stays in cards.json (the
// file's "about" block says why the two are separate).
//
// FAIL SAFE. Find() returns nullptr for a card the table does not classify (or when the file is missing or malformed:
// the table is then empty, and the load error is printed once as "[duel-roles] ..."). Every consumer must read nullptr as
// UNKNOWN and keep the option it would have pruned.
//
// Determinism: the file is read once per process (thread-safe static), so every thread and every search sees one table.
// The path: MTG_DUEL_CARD_ROLES_FILE (a PATH, CWD-relative if relative) when set, else this binary's tree
// (ResolveHeuristicDefaultsPath, the heuristic_defaults.env rule: the baked source tree first, so a staged / copied
// binary reads the tree it was built from).
//
// RANKING INTERFACE (for the shared duel permanent ranking, e.g. Terastodon targets, wip/prunes-deck): value() is a
// context-free 0..3 importance; roles / benefits_others / lock_piece / combo_with / interaction / punishes say WHY. A
// ranking should take `value` as its base key and add board context itself (a lord's live team, a combo's other half on
// the battlefield, the threat tiers of DecisionProvider::ThreatTier, which stay authoritative where a deck declares them).
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace duelroles
{
// Each enum's order IS the JSON vocabulary's order (CardRoles.cpp kNames tables; a static_assert ties the counts).
enum Role : int
{
    kThreat, kFinisher, kLord, kMana, kDrawEngine, kCardDraw, kSelection, kTutor, kRemoval, kCounter, kSweeper, kBounce,
    kProtection, kLock, kCombo, kBurn, kLand, kFetch, kRitual, kValueEtb, kBlocker, kLandDisruption, kCostReducer,
    kPlaneswalker, kRoleCount
};
enum Benefit : int
{
    kStaticPt, kStaticEvasion, kEtbTeamPump, kCostReduction, kTeamMana, kShroudGrant, kTypeGrant, kAnimateOthers,
    kFreeDeploy, kExtraLandDrop, kOthersEtb, kBenefitCount
};
enum class CostReduction : int { None, Self, Others };
enum class Etb : int
{
    None, Draw, Tokens, TeamPump, Destroy, Exile, Fight, Copy, LifeFloor, LandType, PutCreatures, ChooseColor, FreeCast
};
enum class Dies : int { None, Tokens, CopyToken, ShuffleIntoLibrary, ShuffleGraveyard };
enum Evasion : int
{
    kFlying, kTrample, kHaste, kDeathtouch, kIslandwalk, kSwampwalk, kGrantsIslandwalk, kIndestructible, kProtectionColored,
    kEvasionCount
};
enum class Blocker : int { None, Chump, Fair, Good, Deathtouch };
enum class Pump : int { None, Self, SelfConditional, Team, Target };
enum class ManaKind : int { None, Dork, Rock, Aura, Land, Fetch, Ritual, Planeswalker, ScalingDork };
enum class IKind : int { Destroy, Exile, Bounce, Damage, Fight, Minus, Counter, Edict, LandType, Mill };
enum IType : int
{
    kTCreature, kTArtifact, kTEnchantment, kTLand, kTPlaneswalker, kTPlayer, kTNoncreaturePermanent, kTNonlandPermanent,
    kTPermanent, kTSpell, kTNoncreatureSpell, kITypeCount
};
enum class ITiming : int { Instant, Sorcery, Etb, CastTrigger, Activated, AttackTrigger, Static, Trigger };
enum Pattern : int
{
    kNonbasicLand, kControlsIsland, kForestHostAura, kLandAuraHost, kLibraryShuffle, kNoncreatureSpellTappedOut,
    kExpensiveSpell, kEnchantments, kArtifacts, kNoncreaturePermanents, kCreatures, kSmallCreatures,
    kAttacksIntoDeathtouch, kLifePayment, kLowLife, kLibrarySize, kDiesWhenTargeted, kTargetedRemoval, kPatternCount
};
enum Resist : int { kShroudOthers, kResIndestructible, kResProtectionColored, kUncounterable, kResistCount };

constexpr std::uint32_t Bit(int i) { return 1u << static_cast<unsigned>(i); }

struct Interaction
{
    IKind kind = IKind::Destroy;
    bool targeted = false;
    bool mass = false;
    std::uint32_t types = 0;   // IType bits
    int max = 0;               // max targets / count (0 = unbounded or n/a)
    int amount = 0;            // damage amount when fixed (0 = n/a)
    ITiming timing = ITiming::Instant;
    bool temporary = false;    // the card comes back later (Wave, O-Ring, Remand, Tide Shaper's Island)
};

struct CardRole
{
    std::string name;
    std::uint32_t roles = 0;            // Role bits
    std::uint32_t benefits_others = 0;  // Benefit bits
    CostReduction cost_reduction = CostReduction::None;
    Etb etb = Etb::None;
    bool etb_retrigger_helps_controller = false;
    Dies dies = Dies::None;
    std::uint32_t evasion = 0;          // Evasion bits
    Blocker blocker = Blocker::None;
    Pump pump = Pump::None;
    int mana = 0;                       // per activation; -1 = scales (per Elf / creature)
    ManaKind mana_kind = ManaKind::None;
    std::vector<std::string> combo_with;
    bool lock_piece = false;
    std::vector<Interaction> interaction;
    std::uint32_t punishes = 0;         // Pattern bits: what it punishes the OTHER player for
    std::uint32_t exposes = 0;          // Pattern bits: what it exposes its controller to
    std::uint32_t resists = 0;          // Resist bits
    int value = 0;                      // 0..3, context-free

    bool Has(Role r) const { return (roles & Bit(r)) != 0; }
    bool Gives(Benefit b) const { return (benefits_others & Bit(b)) != 0; }
    bool Punishes(Pattern p) const { return (punishes & Bit(p)) != 0; }
    bool Exposes(Pattern p) const { return (exposes & Bit(p)) != 0; }
};

// The classification of `name` (a printed name; a duel projection's " (opp)" suffix is stripped), or nullptr when the
// table does not classify it (UNKNOWN: fail safe).
const CardRole* Find(std::string_view name);

// The loaded table: the file read, its card count, and the error (empty when it loaded).
struct LoadInfo { std::string path; std::string error; std::size_t cards = 0; };
const LoadInfo& Info();

// Parse a roles JSON text into `out` (sorted by name). Returns "" on success, else the first error (an unknown
// vocabulary token, a malformed entry); `out` is then cleared. Exposed for the unit tests and the checker.
std::string Parse(const std::string& text, std::vector<CardRole>& out);

// ---- Shared predicates (prune categories read these, never a card name) ----------------------------------------------
// The team-benefit class of the USER's Parallax Wave exception (2026-12-31 item 3: "The only case where you might want
// to remove earlier is say if the opponents creature provides some benefit to other creatures via ETB or cost
// reductions"; with lords / static benefits per the parent's brief): a lord or evasion grant, a cost reducer for other
// spells, a free deployer, team-scaling mana, or a watcher that rewards OTHER creatures entering (Vaultborn Tyrant).
// A one-shot ETB team pump (Craterhoof) is NOT in it: the pump has already resolved by the time the creature can be
// targeted, and a temporary exile would re-trigger it on the way back.
bool BenefitsOtherCreatures(const CardRole& r);
}  // namespace duelroles
