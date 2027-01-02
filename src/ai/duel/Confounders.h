#pragma once
// DUEL CONFOUNDERS (spd-prunefw, 2027-01-02; docs/design/duel-spd-prunefw.md). The shared, cheap, per-decision
// "confounder context" every duel prune category reads before it narrows or re-orders a menu. USER 2027-01-02 (verbatim):
// "an obvious item would be adding as many prunes as we can to simplify our choices and only open them up when there are
// confounding factors in library, hand or battlefield." USER 2026-12-31: "We should probably have all cards classified with
// information on this to help with prune definitions."
//
// TWO PARTS.
//  1. THE CARD TABLE (src/cards/data/duel_card_confounders.json): per-CARD prune-relevant facts about what a card can do
//     TO THE OTHER PLAYER when that player acts (counter, instant removal, flash blocker, discard, land-type punishers
//     with a rule direction and a severity) and, for a land, its CLASS for the canonical land order. Kept apart from
//     duel_card_roles.json (the role / ranking table) so the two can be edited in parallel; both are judgement data for
//     PRUNES / ORDERS only, never rules (rules stay in cards.json). Merging the two files is mechanical if wanted.
//  2. THE CONTEXT (Ctx): built per decision from the searching side's state (player 0 = us, player 1 = the opponent's
//     projection, as in every duel side's state) and the opponent's printed list (OpponentProfile::decklist). Per tag it
//     counts the opponent's copies ON BOARD, KNOWN in hand (Card::m_public_known), and UNSEEN (printed copies minus the
//     public ones: board, graveyard, exile, known hand). Public information only: a determinised hidden hand is never read.
//
// FAIL SAFE. A card the table does not classify is UNKNOWN. Ctx::complete is false when any card of the opponent's printed
// list is unknown, and every category must then keep the full menu (its census line says why). Undercounting the public
// copies over-estimates the unseen ones, which only ever REOPENS more: every approximation here errs toward search.
//
// Determinism: the table is read once per process; Ctx is a pure function of (state, decklist).
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

struct GameState;

namespace duelprov { struct OpponentProfile; }

namespace duelconf
{
// What a card can do to the OTHER player (the opponent of its controller). Order = the JSON vocabulary's order.
enum Tag : int
{
    kCounter,              // counters a spell (kind + tax in CardConf)
    kFree,                 // castable with no mana (pitch / Phyrexian / alternative cost): tapped-out is not safe
    kRemovalInstant,       // kills / exiles / bounces a creature at instant speed
    kRemovalNoncreature,   // removes an artifact / enchantment / noncreature permanent at instant speed
    kBurnFace,             // instant-speed damage to a player
    kFlashBlocker,         // a flash creature or an instant-speed deploy (Aether Vial): a surprise blocker
    kTrick,                // instant-speed pump / protection in combat
    kSweeperCreature,      // mass creature removal (any speed)
    kSweeperNoncreature,   // mass enchantment / artifact removal
    kDiscard,              // makes the other player discard from hand
    kHandPunish,           // punishes a small hand (The Rack, Shrieking Affliction)
    kLandDropPunish,       // rewards / triggers on the other player's land drop (Burgeoning, Land Tax)
    kSearchPunish,         // punishes a library search (Archive Trap, Cosi's Trickster)
    kNonbasicPunish,       // punishes nonbasic lands (Price of Progress, Wasteland)
    kLandAbilityPunish,    // strips land abilities (Blood Sun): fetches must be on the battlefield to respond
    kIslandPunish,         // rewards the other player controlling an Island (islandwalk grants, Tide Shaper)
    kSwampPunish,          // rewards the other player controlling a Swamp (swampwalk)
    kLandHate,             // destroys / changes the type of the other player's lands (Spreading Seas, Strip Mine)
    kGraveyardHate,        // exiles from the other player's graveyard / names a card (Surgical Extraction)
    kMill,                 // mills the other player
    kAttackLock,           // stops or taxes the other player's attacks (Ensnaring Bridge; Cryptic's tap-all)
    kTagCount
};
// What a card wants from its OWN controller's choices (read when WE hold or control it): own-side confounders.
enum SelfTag : int
{
    kSelfLandSubtype,      // a card in hand / on board cares WHICH land subtype we control (Utopia Sprawl: Forest)
    kSelfLandfall,         // a landfall payoff: a fetch is two landfall events (Hedron Crab, Ruin Crab, Searing Blaze)
    kSelfLandCount,        // cares how many lands / which class we have in play (Mystic Sanctuary's three Islands)
    kSelfTagCount
};
enum class Speed : std::uint8_t { Sorcery, Instant, Flash, Permanent, Land };
enum class CounterKind : std::uint8_t { None, Hard, Tax, Tempo, Conditional };
// The canonical land classes (docs/design/duel-spd-prunefw.md section 5.1). NARROWABLE classes take part in the
// canonical land order; ALWAYS-KEPT classes are never narrowed away (their difference is not colour or entry mode).
enum class LandClass : std::uint8_t
{
    None,        // not a land
    Basic, Fast, Check, Shock, Triome, Tapland, Horizon, Filter, Fetch,   // narrowable
    Bounce, Depletion, Storage, Utility, Manland, Mdfc,                  // always kept
    kCount
};
enum class Act : std::uint8_t { Reopen, Promote, Demote };
enum class Severity : std::uint8_t { Tempo, Value, Game };
// Which LAND OPTIONS a land rule touches (evaluated on each land in our hand).
enum class Sel : std::uint8_t { Fetch, Nonbasic, Basic, IslandTyped, SwampTyped, SearchesLibrary, NonmanaAbility, Utility };

struct LandRule
{
    Sel affects = Sel::Nonbasic;
    Act act = Act::Reopen;
    Severity sev = Severity::Value;
};

struct CardConf
{
    std::string name;
    Speed speed = Speed::Sorcery;
    std::uint32_t tags = 0;        // Tag bits
    std::uint32_t self = 0;        // SelfTag bits
    std::string self_subtype;      // kSelfLandSubtype: the subtype it cares about ("Forest")
    CounterKind counter = CounterKind::None;
    int tax = 0;                   // a Tax counter's generic tax (Spell Pierce 2, Hexcatcher 1)
    LandClass land = LandClass::None;
    bool searches = false;         // a land whose play / activation searches the library (fetch, Myriad Landscape)
    bool nonmana = false;          // a land with a non-mana activated ability (fetch, manland, horizon draw, storage)
    std::vector<LandRule> rules;   // land rules this card imposes on the OTHER player's land choice

    bool Has(Tag t) const { return (tags & (1u << static_cast<unsigned>(t))) != 0; }
    bool HasSelf(SelfTag t) const { return (self & (1u << static_cast<unsigned>(t))) != 0; }
};

constexpr std::uint32_t TagBit(Tag t) { return 1u << static_cast<unsigned>(t); }

// The table entry for a printed name (" (opp)" stripped), or nullptr (UNKNOWN: fail safe).
const CardConf* Find(std::string_view name);
struct LoadInfo { std::string path; std::string error; std::size_t cards = 0; };
const LoadInfo& Info();
// Parse a confounder JSON text (sorted by name into `out`). "" on success, else the first error; `out` then cleared.
std::string Parse(const std::string& text, std::vector<CardConf>& out);
// Test hook: replace the process table (nullptr restores the file table). Unit tests only.
void SetTableForTest(const std::vector<CardConf>* t);
const char* TagName(int t);
const char* LandClassName(LandClass c);
bool Narrowable(LandClass c);
std::string_view StripOpp(std::string_view n);

// How much we know of an opposing card's presence.
enum class Grade : std::uint8_t { Gone = 0, Likely = 1, Known = 2, Board = 3 };

struct TagCount
{
    int board = 0;    // on the opponent's battlefield
    int known = 0;    // known in the opponent's hand (m_public_known)
    int unseen = 0;   // printed copies not yet public (library or the unknown part of the hand)
};

struct Ctx
{
    bool complete = true;               // every card of the opponent's printed list is classified
    std::string first_unknown;          // the first unclassified card (census text)
    bool has_list = false;              // the opponent's printed list was available
    std::array<TagCount, kTagCount> tag{};
    int opp_hand = 0;                   // opponent's hand size (public)
    int opp_untapped_mana = 0;          // opponent's untapped lands + untapped mana creatures (public)
    int opp_lands = 0;
    // Active land rules from opposing cards at grade >= Likely: (rule, grade, card name).
    struct ActiveRule { LandRule rule; Grade grade; std::string card; };
    std::vector<ActiveRule> land_rules;
    // The LARGEST tax among the opponent's likely Tax counters (0 = none): USER 2026-12-30, mana is only "extra" once we
    // could cast our spell AND pay the opponent's largest tax counter.
    int max_tax = 0;

    Grade TagGrade(Tag t) const
    {
        const TagCount& c = tag[static_cast<std::size_t>(t)];
        if (c.board > 0) { return Grade::Board; }
        if (c.known > 0) { return Grade::Known; }
        return c.unseen > 0 ? Grade::Likely : Grade::Gone;
    }
    bool Likely(Tag t) const { return TagGrade(t) != Grade::Gone; }
    // Could the opponent use a card with this tag RIGHT NOW (instant speed)? Known in hand, or unseen with cards in hand;
    // and it has untapped mana or a free card with the tag is possible. On-board sources count (an activated ability).
    bool CanRespondNow(Tag t) const;
};

// Build the context for the searching side (player `me`, normally 0) against the opponent (1 - me).
Ctx Build(const GameState& s, int me, const duelprov::OpponentProfile& opp);
// Build from an explicit printed list (unit tests; the profile form calls this).
Ctx BuildFromList(const GameState& s, int me, const std::vector<std::pair<std::string, int>>& list);
// One-line census text of a context: incomplete / per likely tag / active land rules.
std::string Describe(const Ctx& c);
}  // namespace duelconf
