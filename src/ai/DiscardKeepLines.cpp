// KEEP-LINE DISCARD POLICIES: Panglacial Ramp and Flicker.
//
// Spec: docs/design/discard-bucket-drafts-panglacial-flicker-grozoth.md, a DRAFT the USER has not approved, so all four
// flags are DEFAULT OFF and play is unchanged until they are set:
//   MTG_PANGLACIAL_BUCKET_DISCARD / MTG_FLICKER_BUCKET_DISCARD   the cleanup discard follows the policy
//   MTG_PANGLACIAL_BUCKET_BOTTOM  / MTG_FLICKER_BUCKET_BOTTOM    London bottoms before a keep table follow it too
//                                                                (needs the discard flag: no policy, no bottoming by it)
//
// THE SHAPE. Keep lines are filled from the top, one card each; a permanent of ours fills its line; a line whose
// condition fails, or that has no card, is skipped. The first card to go is one no line wanted, in the shed order; when
// every card has a line, the card on the lowest filled line goes. The shed order lists every mainboard card once and
// breaks every tie inside a line (the card nearer its end is kept), so nothing depends on hand order.
//
// Reads only our hand and board and the opponent's board and life. A hand card is a name-only placeholder in a real
// game: every property is read off its definition (LookupCached), never off the card.
#include "DecisionProviders.h"
#include "HeuristicArm.h"
#include "../cards/CardDatabase.h"
#include "../core/EnvFlags.h"
#include "../core/GameSetup.h"
#include "../core/GameState.h"
#include "../core/SpellEffects.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace
{
constexpr unsigned kW = 1u << static_cast<int>(Color::White);
constexpr unsigned kU = 1u << static_cast<int>(Color::Blue);
constexpr unsigned kB = 1u << static_cast<int>(Color::Black);
constexpr unsigned kG = 1u << static_cast<int>(Color::Green);

const CardDefinition* DefOf(const Card& c) { return CardDatabase::Instance().LookupCached(c); }

// The colours a source makes. A fetchland's `produces` lists every colour it can find, which is how the draft counts it.
unsigned ColourMask(const CardDefinition& d)
{
    unsigned m = 0;
    for (Color c : d.params.produces) { const int ci = static_cast<int>(c); if (ci >= 0 && ci < 5) { m |= 1u << ci; } }
    return m;
}

unsigned CostColours(const ManaCost& c)
{
    return (c.white > 0 ? kW : 0u) | (c.blue > 0 ? kU : 0u) | (c.black > 0 ? kB : 0u)
         | (c.red > 0 ? 1u << static_cast<int>(Color::Red) : 0u) | (c.green > 0 ? kG : 0u);
}

// The n-th source of `colour` (n = 0 the first): one step of a deck's colour order for the land lines.
struct ColourSlot { unsigned colour; int nth; };

struct HandCard
{
    int                   index = 0;        // in Player::hand
    const CardDefinition* def   = nullptr;
    int                   rank  = 0;        // place in the shed order (1 = first to go); 0 = not in the list
    bool                  land  = false;
    bool                  kept  = false;
};

class KeepLines
{
public:
    KeepLines(const GameState& s, const std::vector<InternedName>& order, std::vector<ColourSlot> slots)
        : m_slots(std::move(slots))
    {
        const Player& me = s.players[static_cast<std::size_t>(s.active_player_index)];
        for (int i = 0; i < static_cast<int>(me.hand.size()); ++i)
        {
            const Card& c = me.hand[static_cast<std::size_t>(i)];
            if (c.m_is_staged) { continue; }   // the engine protects it (CleanupDiscardRankingWithOrder)
            HandCard h;
            h.index = i;
            h.def   = DefOf(c);
            h.land  = h.def != nullptr && h.def->card.IsLand();
            const auto it = std::find(order.begin(), order.end(), c.m_name);
            h.rank  = it == order.end() ? 0 : static_cast<int>(it - order.begin()) + 1;
            h.rank *= 10;                      // room for a state rule to move a card between two entries
            m_names.push_back(c.m_name);
            m_cards.push_back(h);
        }
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != s.active_player_index || p.def_absent) { continue; }
            const CardDefinition* d = DefOf(p.card);
            if (d == nullptr) { continue; }
            if (d->card.IsLand()) { AddLand(ColourMask(*d)); }
        }
    }

    int  Lands() const { return m_lands; }                      // on the battlefield + kept
    int  ColouredLands() const { return m_coloured; }
    bool Makes(unsigned colour) const { return (m_land_colours & colour) != 0; }   // a played or kept land makes it
    int  KeptHandLands() const
    {
        int n = 0;
        for (const HandCard& h : m_cards) { n += h.land && h.kept ? 1 : 0; }
        return n;
    }
    int  HandLands() const
    {
        int n = 0;
        for (const HandCard& h : m_cards) { n += h.land ? 1 : 0; }
        return n;
    }
    const std::vector<HandCard>& Cards() const { return m_cards; }
    const InternedName& NameOf(std::size_t k) const { return m_names[k]; }

    // Keep one unkept card that passes `ok`: the highest `score`, then the one nearer the end of the shed order.
    template <class Ok, class Score>
    int Take(const Ok& ok, const Score& score)
    {
        int best = -1, best_score = 0;
        for (std::size_t k = 0; k < m_cards.size(); ++k)
        {
            const HandCard& h = m_cards[k];
            if (h.kept || h.def == nullptr || !ok(k)) { continue; }
            const int sc = score(k);
            if (best < 0 || sc > best_score
                || (sc == best_score && h.rank > m_cards[static_cast<std::size_t>(best)].rank))
            { best = static_cast<int>(k); best_score = sc; }
        }
        if (best < 0) { return -1; }
        HandCard& h = m_cards[static_cast<std::size_t>(best)];
        h.kept = true;
        m_line.push_back(h.index);
        if (h.land) { AddLand(ColourMask(*h.def)); }
        return best;
    }
    template <class Ok>
    int Take(const Ok& ok) { return Take(ok, [](std::size_t) { return 0; }); }
    int TakeNamed(const InternedName& n) { return Take([&](std::size_t k) { return m_names[k] == n; }); }
    // A land by colour first (the deck's colour order over what we have so far), then by the shed order.
    template <class Ok>
    int TakeLand(const Ok& ok)
    {
        return Take([&](std::size_t k) { return m_cards[k].land && ok(k); }, [&](std::size_t k)
        {
            const unsigned m = ColourMask(*m_cards[k].def);
            int sc = 0;
            for (const ColourSlot& sl : m_slots)
            { sc = sc * 2 + ((m & sl.colour) != 0 && m_have[Bit(sl.colour)] == sl.nth ? 1 : 0); }
            return sc;
        });
    }
    int TakeLand() { return TakeLand([](std::size_t) { return true; }); }

    void SetRank(std::size_t k, int rank) { m_cards[k].rank = rank; }

    // Hand indices, first to go first: unwanted cards in the shed order, then the keep lines from the bottom.
    std::vector<int> Shed() const
    {
        std::vector<std::size_t> spare;
        for (std::size_t k = 0; k < m_cards.size(); ++k) { if (!m_cards[k].kept) { spare.push_back(k); } }
        std::sort(spare.begin(), spare.end(), [&](std::size_t a, std::size_t b)
        {
            if (m_cards[a].rank != m_cards[b].rank) { return m_cards[a].rank < m_cards[b].rank; }
            if (m_names[a] != m_names[b]) { return m_names[a].str() < m_names[b].str(); }   // two off-list cards
            return m_cards[a].index > m_cards[b].index;                                     // copies of one card
        });
        std::vector<int> out;
        for (std::size_t k : spare) { out.push_back(m_cards[k].index); }
        out.insert(out.end(), m_line.rbegin(), m_line.rend());
        return out;
    }

private:
    static std::size_t Bit(unsigned colour)
    {
        std::size_t i = 0;
        while (i < 4 && ((colour >> i) & 1u) == 0) { ++i; }
        return i;
    }
    void AddLand(unsigned mask)
    {
        ++m_lands;
        m_land_colours |= mask;
        if (mask != 0) { ++m_coloured; }
        for (std::size_t i = 0; i < 5; ++i) { m_have[i] += static_cast<int>((mask >> i) & 1u); }
    }

    std::vector<ColourSlot>   m_slots;
    std::vector<HandCard>     m_cards;
    std::vector<InternedName> m_names;   // parallel to m_cards
    std::vector<int>          m_line;    // kept hand indices, top line first
    std::array<int, 5>        m_have{};  // lands making each colour, played + kept
    int                       m_lands = 0, m_coloured = 0;
    unsigned                  m_land_colours = 0;
};

std::vector<InternedName> Intern(const std::vector<std::string>& names)
{
    std::vector<InternedName> out;
    for (const std::string& n : names) { out.emplace_back(n); }
    return out;
}

bool Named(const Permanent& p, const InternedName& n) { return p.card.m_name == n; }

int CountOurs(const GameState& s, const std::vector<InternedName>& names)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.def_absent) { continue; }
        n += std::any_of(names.begin(), names.end(), [&](const InternedName& x) { return Named(p, x); }) ? 1 : 0;
    }
    return n;
}

// One index per consultation, through the engine's staged-card and required-piece protections (the Wild Pair shape).
std::vector<int> OneShed(const GameState& s, const std::vector<std::string>* required_pieces, const std::vector<int>& shed)
{
    std::vector<int> ranked = CleanupDiscardRankingWithOrder(s, required_pieces, shed);
    if (ranked.size() > 1) { ranked.resize(1); }
    return ranked;
}
}   // namespace

// ---- Panglacial Ramp -------------------------------------------------------------------------------------------------

const std::vector<std::string>& PanglacialRampProvider::BucketShedNames()
{
    static const std::vector<std::string> names = {
        "Farewell", "Panglacial Wurm", "Burgeoning", "Exploration", "Swamp", "Plains", "Forest", "Indatha Triome",
        "Godless Shrine", "Krosan Verge", "Temple Garden", "Overgrown Tomb", "Windswept Heath", "Verdant Catacombs",
        "Debt to the Deathless", "Kodama's Reach", "Cultivate", "Mirari's Wake" };
    return names;
}

// LETHAL DEBT: does next turn's mana from our board plus one held land pay a Debt that kills? Each land makes 1 + (our
// Wakes) mana of one colour (the Wake's mana is of the type the land made), so {W}{W}{B}{B} needs k = ceil(2 / that)
// white lands and k other black ones. A held land that enters tapped makes nothing next turn.
static bool PanglacialLethalDebtNextTurn(const GameState& s, int wakes)
{
    const int per_land = 1 + wakes;
    int lands = 0, white = 0, black = 0, both = 0;
    auto add = [&](unsigned m)
    {
        ++lands;
        if ((m & kW) != 0) { ++white; }
        if ((m & kB) != 0) { ++black; }
        if ((m & (kW | kB)) != 0) { ++both; }
    };
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.def_absent) { continue; }
        const CardDefinition* d = DefOf(p.card);
        if (d != nullptr && d->card.IsLand()) { add(ColourMask(*d)); }
    }
    const int life = s.players[static_cast<std::size_t>(1 - s.active_player_index)].life;
    const int k    = (2 + per_land - 1) / per_land;
    auto kills = [&]()
    {
        const int x = lands * per_land - 4;
        return x >= 1 && 2 * x * gamesetup::OpponentHeads() >= life && white >= k && black >= k && both >= 2 * k;
    };
    if (kills()) { return true; }
    const int l0 = lands, w0 = white, b0 = black, e0 = both;
    for (const Card& c : s.players[static_cast<std::size_t>(s.active_player_index)].hand)
    {
        const CardDefinition* d = DefOf(c);
        if (d == nullptr || !d->card.IsLand() || d->params.enters_tapped) { continue; }
        lands = l0; white = w0; black = b0; both = e0;
        add(ColourMask(*d));
        if (kills()) { return true; }
    }
    return false;
}

std::vector<int> PanglacialRampProvider::BucketShedOrder(const GameState& s)
{
    static const std::vector<InternedName> order = Intern(BucketShedNames());
    static const InternedName kWake("Mirari's Wake"), kDebt("Debt to the Deathless"), kWurm("Panglacial Wurm");
    static const InternedName kCultivate("Cultivate"), kReach("Kodama's Reach");
    static const InternedName kExploration("Exploration"), kBurgeoning("Burgeoning");
    KeepLines k(s, order, { { kG, 0 }, { kG, 1 }, { kW, 0 }, { kB, 0 }, { kW, 1 }, { kB, 1 } });
    const int  board_lands = k.Lands();
    const int  wakes       = CountOurs(s, { kWake });
    const bool ramp_open   = board_lands + k.HandLands() < 7;
    const auto coloured    = [&](std::size_t i) { return ColourMask(*k.Cards()[i].def) != 0; };
    const auto green       = [&](std::size_t i) { return (ColourMask(*k.Cards()[i].def) & kG) != 0; };
    const auto ramp        = [&](std::size_t i) { return k.NameOf(i) == kCultivate || k.NameOf(i) == kReach; };

    const bool lethal = PanglacialLethalDebtNextTurn(s, wakes) && k.TakeNamed(kDebt) >= 0;        // state rule: the top
    if (!k.Makes(kG))                          { k.TakeLand(green); }                             // 1 first land: green
    if (k.ColouredLands() < 2)                 { k.TakeLand(coloured); }                          // 2
    if (k.Lands() < 3)                         { k.TakeLand(); }                                  // 3
    if (wakes == 0)                            { k.TakeNamed(kWake); }                            // 4
    if (ramp_open)                             { k.Take(ramp); }                                  // 5
    if (k.Lands() < 4)                         { k.TakeLand(); }                                  // 6
    if (CountOurs(s, { kExploration, kBurgeoning }) == 0 && k.KeptHandLands() >= 3)               // 7
    { k.Take([&](std::size_t i) { return k.NameOf(i) == kExploration || k.NameOf(i) == kBurgeoning; }); }
    if (!lethal)                               { k.TakeNamed(kDebt); }                            // 8
    if (board_lands * (1 + wakes) >= 6 && CountOurs(s, { kWurm }) == 0) { k.TakeNamed(kWurm); }   // 9
    if (k.Lands() < 5)                         { k.TakeLand(); }                                  // 10
    if (ramp_open)                             { k.Take(ramp); }                                  // 11
    if (k.Lands() < 6)                         { k.TakeLand(); }                                  // 12
    if (k.Lands() < 7)                         { k.TakeLand(); }                                  // 13
    return k.Shed();   // a second Wake is last in the shed order as it stands
}

bool PanglacialRampProvider::BucketDiscardOn()
{
    static const bool on = EnvOn("MTG_PANGLACIAL_BUCKET_DISCARD");   // DEFAULT OFF: draft awaiting the USER
    return heurarm::Flag(heurarm::PANGLACIAL_BUCKET_DISCARD, on);
}
bool PanglacialRampProvider::HasCleanupDiscardPolicy(const GameState&) const
{ return BucketDiscardOn() && !HumanPlayActive() && !DecisionUnpruned(); }
bool PanglacialRampProvider::ShipsBucketBottoming(const GameState& s) const
{
    static const bool on = EnvOn("MTG_PANGLACIAL_BUCKET_BOTTOM");    // DEFAULT OFF: trial games
    return heurarm::Flag(heurarm::PANGLACIAL_BUCKET_BOTTOM, on) && HasCleanupDiscardPolicy(s);
}
bool PanglacialRampProvider::CleanupDiscardShedStable() const { return !BucketDiscardOn(); }
std::vector<int> PanglacialRampProvider::CleanupDiscardCandidates(
    const GameState& s, const std::vector<std::string>* required_pieces) const
{
    if (!HasCleanupDiscardPolicy(s)) { return DeckProvider::CleanupDiscardCandidates(s, required_pieces); }
    return OneShed(s, required_pieces, BucketShedOrder(s));
}

// ---- Flicker ---------------------------------------------------------------------------------------------------------

const std::vector<std::string>& FlickerProvider::BucketShedNames()
{
    static const std::vector<std::string> names = {
        "Island", "Plains", "Azorius Chancery", "Forest", "Sunpetal Grove", "Hinterland Harbor", "Spara's Headquarters",
        "Temple Garden", "Breeding Pool", "Windswept Heath", "Misty Rainforest", "Panharmonicon", "Venser, the Sojourner",
        "Wall of Omens", "Wall of Blossoms", "Reflector Mage", "Teleportation Circle", "Acidic Slime", "Aether Channeler",
        "Thassa, Deep-Dwelling", "Thragtusk", "Birds of Paradise", "Soulherder" };
    return names;
}

std::vector<int> FlickerProvider::BucketShedOrder(const GameState& s)
{
    static const std::vector<InternedName> order = Intern(BucketShedNames());
    static const InternedName kBirds("Birds of Paradise"), kChancery("Azorius Chancery"), kPanharmonicon("Panharmonicon");
    static const InternedName kMisty("Misty Rainforest"), kSlime("Acidic Slime"), kMage("Reflector Mage");
    static const std::vector<InternedName> blinkers =
        Intern({ "Soulherder", "Thassa, Deep-Dwelling", "Teleportation Circle", "Venser, the Sojourner" });
    static const std::vector<InternedName> walls = Intern({ "Wall of Blossoms", "Wall of Omens" });
    static const std::vector<InternedName> enterers = Intern(
        { "Thragtusk", "Aether Channeler", "Acidic Slime", "Reflector Mage", "Wall of Blossoms", "Wall of Omens" });
    const auto in = [](const std::vector<InternedName>& v, const InternedName& n)
    { return std::find(v.begin(), v.end(), n) != v.end(); };

    KeepLines k(s, order, { { kG, 0 }, { kW, 0 }, { kU, 0 }, { kG, 1 }, { kW, 1 }, { kU, 1 } });
    const int board_birds    = CountOurs(s, { kBirds });
    const int board_sources  = k.Lands() + board_birds;      // mana sources we have: lands and Birds in play
    const int board_blinkers = CountOurs(s, blinkers);
    const int board_enterers = CountOurs(s, enterers);

    // The mana and colours of our board plus the lands and Birds kept so far (Chancery makes two).
    int      mana = 0;
    unsigned colours = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.def_absent) { continue; }
        const CardDefinition* d = DefOf(p.card);
        if (d == nullptr || (!d->card.IsLand() && !Named(p, kBirds))) { continue; }
        mana += std::max(1, d->params.produces_amount);
        colours |= ColourMask(*d);
    }
    const auto add_source = [&](int taken)
    {
        if (taken < 0) { return; }
        const CardDefinition& d = *k.Cards()[static_cast<std::size_t>(taken)].def;
        mana += std::max(1, d.params.produces_amount);
        colours |= ColourMask(d);
    };
    const auto missing = [&](std::size_t i)   // colours of the cost no source of ours makes
    {
        unsigned m = CostColours(k.Cards()[i].def->card.m_mana_cost) & ~colours;
        int n = 0;
        for (; m != 0; m &= m - 1) { ++n; }
        return n;
    };
    const auto mv      = [&](std::size_t i) { return k.Cards()[i].def->card.m_mana_cost.ManaValue(); };
    const auto birds   = [&]() { const int t = k.TakeNamed(kBirds); add_source(t); return t; };
    const auto land    = [&]() { add_source(k.TakeLand()); };
    const auto blinker = [&]() { k.Take([&](std::size_t i) { return in(blinkers, k.NameOf(i)); }); };
    const auto enterer = [&](std::size_t i) { return in(enterers, k.NameOf(i)); };

    // LOCK IN REACH (state rule): the opponent's board only.
    int opp_lands = 0, opp_creatures = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == s.active_player_index) { continue; }
        if (p.card.IsLand()) { ++opp_lands; }
        if (p.card.IsCreature()) { ++opp_creatures; }
    }
    if (board_blinkers > 0 && (opp_lands == 1 || opp_lands == 2))
    {
        k.TakeNamed(kSlime);
        if (opp_creatures == 1) { k.TakeNamed(kMage); }
    }
    // 1, 2: the first two lands.
    if (!k.Makes(kG))
    {
        add_source(k.TakeLand([&](std::size_t i)
        { return (ColourMask(*k.Cards()[i].def) & kG) != 0 && k.NameOf(i) != kChancery; }));
    }
    if (k.Lands() < 2)
    {
        int t = k.TakeLand([&](std::size_t i) { return k.NameOf(i) != kChancery; });
        if (t < 0) { t = k.TakeLand(); }
        add_source(t);
    }
    // 3: one Birds.
    const bool no_green = !k.Makes(kG);
    bool have_birds = board_birds > 0;
    if (!have_birds && !no_green && board_sources < 5) { have_birds = birds() >= 0; }
    // 4: one blinker.
    if (board_blinkers < 1) { blinker(); }
    // 5: the third land, when line 3 has no Birds.
    if (!have_birds && k.Lands() < 3) { land(); }
    // 6: the first creature with an enter effect.
    if (board_enterers < 1)
    {
        int t = -1;
        if (k.HandLands() < 3)
        {
            t = k.Take([&](std::size_t i)
            { return in(walls, k.NameOf(i)) && missing(i) == 0 && mv(i) <= mana; });
        }
        if (t < 0) { t = k.Take([&](std::size_t i) { return enterer(i) && mv(i) <= 3; }); }
        if (t < 0) { k.Take(enterer); }
    }
    // 7: Birds after all, when only the missing green skipped line 3.
    if (board_birds == 0 && no_green && board_sources < 5) { birds(); }
    // 8: the third land, if still missing.
    if (k.Lands() < 3) { land(); }
    // 9: the second creature with an enter effect, the closest to castable (one more land drop counted).
    if (board_enterers < 2)
    { k.Take(enterer, [&](std::size_t i) { return -(missing(i) + std::max(0, mv(i) - (mana + 1))); }); }
    if (k.Lands() < 4) { land(); }                                   // 10
    if (k.Lands() < 5) { land(); }                                   // 11
    if (board_birds < 2 && board_sources < 5) { birds(); }           // 12
    if (board_blinkers < 2) { blinker(); }                           // 13
    if (CountOurs(s, { kPanharmonicon }) == 0) { k.TakeNamed(kPanharmonicon); }   // 14
    // LATE BIRDS (state rule): with five sources in play no line takes a Birds; it goes right after the surplus lands.
    if (board_sources >= 5)
    {
        const int after_lands =
            static_cast<int>(std::find(order.begin(), order.end(), kMisty) - order.begin() + 1) * 10 + 5;
        for (std::size_t i = 0; i < k.Cards().size(); ++i) { if (k.NameOf(i) == kBirds) { k.SetRank(i, after_lands); } }
    }
    return k.Shed();
}

bool FlickerProvider::BucketDiscardOn()
{
    static const bool on = EnvOn("MTG_FLICKER_BUCKET_DISCARD");   // DEFAULT OFF: draft awaiting the USER
    return heurarm::Flag(heurarm::FLICKER_BUCKET_DISCARD, on);
}
bool FlickerProvider::HasCleanupDiscardPolicy(const GameState&) const
{ return BucketDiscardOn() && !HumanPlayActive() && !DecisionUnpruned(); }
bool FlickerProvider::ShipsBucketBottoming(const GameState& s) const
{
    static const bool on = EnvOn("MTG_FLICKER_BUCKET_BOTTOM");    // DEFAULT OFF: trial games
    return heurarm::Flag(heurarm::FLICKER_BUCKET_BOTTOM, on) && HasCleanupDiscardPolicy(s);
}
bool FlickerProvider::CleanupDiscardShedStable() const { return !BucketDiscardOn(); }
std::vector<int> FlickerProvider::CleanupDiscardCandidates(
    const GameState& s, const std::vector<std::string>* required_pieces) const
{
    if (!HasCleanupDiscardPolicy(s)) { return DeckProvider::CleanupDiscardCandidates(s, required_pieces); }
    return OneShed(s, required_pieces, BucketShedOrder(s));
}
