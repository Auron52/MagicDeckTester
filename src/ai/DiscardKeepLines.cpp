// KEEP-LINE DISCARD POLICIES: Flicker, Firebreathing, Cipher (spec and rulings at its block below; same two-flag shape).
//
// Spec: docs/design/discard-bucket-drafts-panglacial-flicker-grozoth.md, the agent's
// draft reordered by the USER (2027-01-01, quoted at the lines). Both flags are DEFAULT ON:
//   MTG_FLICKER_BUCKET_DISCARD   the cleanup discard follows the policy
//   MTG_FLICKER_BUCKET_BOTTOM    London bottoms before a keep table follow it too
//                                (needs the discard flag: no policy, no bottoming by it)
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

// The coloured pips of a cost that `sources` (one colour mask per mana) cannot pay, each source paying one pip.
int UnpaidPips(const ManaCost& c, const std::vector<unsigned>& sources)
{
    std::vector<unsigned> pips;
    const auto add = [&](int n, unsigned colour) { for (int i = 0; i < n; ++i) { pips.push_back(colour); } };
    add(c.white, kW); add(c.blue, kU); add(c.black, kB); add(c.red, 1u << static_cast<int>(Color::Red)); add(c.green, kG);
    std::vector<int> payer(sources.size(), -1);          // the pip each source pays (augmenting paths)
    std::vector<char> seen;
    const auto pay = [&](const auto& self, int pip) -> bool
    {
        for (std::size_t i = 0; i < sources.size(); ++i)
        {
            if (seen[i] || (sources[i] & pips[static_cast<std::size_t>(pip)]) == 0) { continue; }
            seen[i] = 1;
            if (payer[i] < 0 || self(self, payer[i])) { payer[i] = pip; return true; }
        }
        return false;
    };
    int unpaid = 0;
    for (int p = 0; p < static_cast<int>(pips.size()); ++p) { seen.assign(sources.size(), 0); unpaid += pay(pay, p) ? 0 : 1; }
    return unpaid;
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
    static const std::vector<InternedName> enterers = Intern(
        { "Thragtusk", "Aether Channeler", "Acidic Slime", "Reflector Mage", "Wall of Blossoms", "Wall of Omens" });
    const auto in = [](const std::vector<InternedName>& v, const InternedName& n)
    { return std::find(v.begin(), v.end(), n) != v.end(); };

    KeepLines k(s, order, { { kG, 0 }, { kW, 0 }, { kU, 0 }, { kG, 1 }, { kW, 1 }, { kU, 1 } });
    const int board_birds    = CountOurs(s, { kBirds });
    const int board_blinkers = CountOurs(s, blinkers);
    const int board_enterers = CountOurs(s, enterers);

    // The mana and colours of our board plus the lands and Birds kept so far (Chancery makes two).
    int      mana = 0;
    unsigned colours = 0;
    std::vector<unsigned> sources;         // one colour mask per mana; a two-mana land pays one of each of its colours
    const auto count_source = [&](const CardDefinition& d, std::vector<unsigned>& into)
    {
        const unsigned m = ColourMask(d);
        if (d.params.produces_amount < 2) { into.push_back(m); return; }
        for (unsigned left = m; left != 0; left &= left - 1) { into.push_back(left & (~left + 1)); }
    };
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.def_absent) { continue; }
        const CardDefinition* d = DefOf(p.card);
        if (d == nullptr || (!d->card.IsLand() && !Named(p, kBirds))) { continue; }
        mana += std::max(1, d->params.produces_amount);
        colours |= ColourMask(*d);
        count_source(*d, sources);
    }
    const auto add_source = [&](int taken)
    {
        if (taken < 0) { return; }
        const CardDefinition& d = *k.Cards()[static_cast<std::size_t>(taken)].def;
        mana += std::max(1, d.params.produces_amount);
        colours |= ColourMask(d);
        count_source(d, sources);
    };
    static const bool s_colour_cast = EnvOn("MTG_FLICKER_COLOUR_CAST", true);   // DEFAULT ON (the USER's definition)
    const bool colour_cast = heurarm::Flag(heurarm::FLICKER_COLOUR_CAST, s_colour_cast);
    const auto missing = [&](std::size_t i)   // the part of its coloured cost our sources cannot pay
    {
        if (colour_cast) { return UnpaidPips(k.Cards()[i].def->card.m_mana_cost, sources); }
        unsigned m = CostColours(k.Cards()[i].def->card.m_mana_cost) & ~colours;
        int n = 0;
        for (; m != 0; m &= m - 1) { ++n; }
        return n;
    };
    const auto mv      = [&](std::size_t i) { return k.Cards()[i].def->card.m_mana_cost.ManaValue(); };
    const int  board_mana = mana;
    bool       have_birds = board_birds > 0;
    const auto birds   = [&]() { const int t = k.TakeNamed(kBirds); add_source(t); have_birds |= t >= 0; return t >= 0; };
    const auto land    = [&]()
    {
        int t = -1;
        if (!k.Makes(kG))       // green first; Chancery returns a land, so never as the first one
        {
            t = k.TakeLand([&](std::size_t i)
            { return (ColourMask(*k.Cards()[i].def) & kG) != 0 && k.NameOf(i) != kChancery; });
        }
        if (t < 0 && k.Lands() < 2) { t = k.TakeLand([&](std::size_t i) { return k.NameOf(i) != kChancery; }); }
        if (t < 0) { t = k.TakeLand(); }
        add_source(t);
        return t >= 0;
    };
    // TOTAL MANA, whatever makes it (USER: "we should try to do breakpoints by total mana, not what type of source they
    // are"): two lands, then one Birds ("with a bird preferably"), then lands, then further Birds. Chancery makes two.
    const auto mana_to = [&](int want)
    {
        while (mana < want)
        {
            if (k.Lands() >= 2 && !have_birds && want <= 3 && k.Makes(kG) && birds()) { continue; }
            if (!land() && !birds()) { break; }
        }
    };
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
    // COLOUR COVERAGE (USER 2027-01-01: "total mana, but also colour coverage. Very occasionally we'll need to keep buckets
    // open when we are missing important colours."): past the count, the first mana bucket stays open for one source of
    // each colour we are missing; a land first, else a Birds we can cast. USER on "missing": "we are missing enough colours on
    // the field to cast a creature in the deck even if we leverage all of our mana sources" -- so Acidic Slime asks for two
    // green sources, and Soulherder and Reflector Mage for a white and a blue one at the same time.
    static const std::vector<ManaCost> creature_costs = []
    {
        std::vector<ManaCost> out;
        for (const std::string& n : BucketShedNames())
        {
            const CardDefinition* d = CardDatabase::Instance().Lookup(n);
            if (d != nullptr && d->card.IsCreature()) { out.push_back(d->card.m_mana_cost); }
        }
        return out;
    }();
    const auto shortage = [&](const std::vector<unsigned>& have)
    {
        int n = 0;
        for (const ManaCost& c : creature_costs) { n += UnpaidPips(c, have); }
        return n;
    };
    const auto cover_colours = [&]()
    {
        while (colour_cast)
        {
            const int short_now = shortage(sources);
            if (short_now == 0) { return; }
            const int t = k.TakeLand([&](std::size_t i)
            {
                std::vector<unsigned> with = sources;
                count_source(*k.Cards()[i].def, with);
                return shortage(with) < short_now;
            });
            add_source(t);
            if (t < 0 && !((colours & kG) != 0 && birds())) { return; }
        }
        for (unsigned want = (kG | kW | kU) & ~colours; want != 0; want = (kG | kW | kU) & ~colours)
        {
            const int t = k.TakeLand([&](std::size_t i) { return (ColourMask(*k.Cards()[i].def) & want) != 0; });
            add_source(t);
            if (t < 0 && !((colours & kG) != 0 && birds())) { break; }
        }
    };
    // THE USER'S ORDER (2027-01-01): "3 mana (with a bird preferably) -> cheap ETB creature -> Blinker -> mana 4 -> second
    // ETB creature -> Panharmonicon -> 5th mana -> 2nd Blinker or additional ETB. Arguably the blinker could go before
    // mana 5 if we have nothing in hand costing 5+."
    const auto second_blinker = [&]() { if (board_blinkers < 2) { blinker(); } };
    mana_to(3);
    cover_colours();
    if (board_enterers < 1)     // three mana or less: castable first, then the cheapest (a two-mana Wall)
    {
        k.Take([&](std::size_t i) { return enterer(i) && mv(i) <= 3; },
               [&](std::size_t i) { return -(10 * missing(i) + mv(i)); });
    }
    if (board_blinkers < 1) { blinker(); }
    mana_to(4);
    if (board_enterers < 2)     // the closest to castable, one more land drop counted
    { k.Take(enterer, [&](std::size_t i) { return -(missing(i) + std::max(0, mv(i) - (mana + 1))); }); }
    if (CountOurs(s, { kPanharmonicon }) == 0) { k.TakeNamed(kPanharmonicon); }
    bool five_drop = false;
    for (std::size_t i = 0; i < k.Cards().size(); ++i) { five_drop |= k.Cards()[i].def != nullptr && mv(i) >= 5; }
    if (!five_drop) { second_blinker(); }
    mana_to(5);
    if (five_drop) { second_blinker(); }
    k.Take(enterer);
    // SPARE BIRDS (state rule): a Birds no line took goes right after the surplus lands, before every piece, once five mana
    // is in play or we have another Birds (USER 2027-01-01: "When we are flooding I would probably keep the second birds over
    // a 5th land. So we would keep 2 birds and 4 lands, but that is only when we are missing a number of our pieces.").
    if (board_mana >= 5 || have_birds)
    {
        const int after_lands =
            static_cast<int>(std::find(order.begin(), order.end(), kMisty) - order.begin() + 1) * 10 + 5;
        for (std::size_t i = 0; i < k.Cards().size(); ++i) { if (k.NameOf(i) == kBirds) { k.SetRank(i, after_lands); } }
    }
    return k.Shed();
}

bool FlickerProvider::BucketDiscardOn()
{
    static const bool on = EnvOn("MTG_FLICKER_BUCKET_DISCARD", true);   // DEFAULT ON (the USER's order, 2027-01-01)
    return heurarm::Flag(heurarm::FLICKER_BUCKET_DISCARD, on);
}
bool FlickerProvider::HasCleanupDiscardPolicy(const GameState&) const
{ return BucketDiscardOn() && !HumanPlayActive() && !DecisionUnpruned(); }
bool FlickerProvider::ShipsBucketBottoming(const GameState& s) const
{
    static const bool on = EnvOn("MTG_FLICKER_BUCKET_BOTTOM", true);   // DEFAULT ON; =0 trial games
    return heurarm::Flag(heurarm::FLICKER_BUCKET_BOTTOM, on) && HasCleanupDiscardPolicy(s);
}
bool FlickerProvider::CleanupDiscardShedStable() const { return !BucketDiscardOn(); }
std::vector<int> FlickerProvider::CleanupDiscardCandidates(
    const GameState& s, const std::vector<std::string>* required_pieces) const
{
    if (!HasCleanupDiscardPolicy(s)) { return DeckProvider::CleanupDiscardCandidates(s, required_pieces); }
    return OneShed(s, required_pieces, BucketShedOrder(s));
}

// ---- Firebreathing ---------------------------------------------------------------------------------------------------
// USER 2027-01-01: "we should start with 3 mana sources, ideally 2 land and one ramp, get a threat and then look for 5 mana
// sources, 3 land and 2 ramp ideally. Myriad Landscape is moreso a ramp card in this deck particularly. [...] I wouldn't try
// to separate lands and ramp too much. They are mana sources first and split within the bucket in an optimal manner. After
// that I would get Temur Battle rage or the second threat and then another land before lightning bolt."
// On the ramp: "the best is actually a combination. Something like Myriad Landscape + Explanar Lens is the best. I would try
// not to have 2 Myriad Landscape because too more than one can clog up the land drops." "Extraplanar lens is also poor in
// multiples." "if we had space for a fair amount of mountains I would prefer the lens over bauble."
// Spec: docs/design/discard-bucket-drafts-firebreathing-cipher.md.

const std::vector<std::string>& FirebreathingProvider::BucketShedNames()
{
    static const std::vector<std::string> names = {
        "Pyroclasm", "Snow-Covered Mountain", "Braid of Fire", "Extraplanar Lens", "Myriad Landscape", "Comet Storm",
        "Temur Battle Rage", "Lightning Bolt", "Wayfarer's Bauble", "Akroma, Angel of Fury", "Inferno of the Star Mounts",
        "Inferno Titan", "Skyship Stalker", "Moltensteel Dragon" };
    return names;
}

std::vector<int> FirebreathingProvider::BucketShedOrder(const GameState& s)
{
    static const std::vector<InternedName> order = Intern(BucketShedNames());
    static const InternedName kRage("Temur Battle Rage"), kBolt("Lightning Bolt"), kStorm("Comet Storm");
    static const InternedName kMyriad("Myriad Landscape"), kLens("Extraplanar Lens"), kBauble("Wayfarer's Bauble");
    static const InternedName kBraid("Braid of Fire");
    static const std::vector<InternedName> ramps =
        Intern({ "Myriad Landscape", "Wayfarer's Bauble", "Extraplanar Lens", "Braid of Fire" });
    static const std::vector<InternedName> threats =    // the best is nearest the end of the shed order
        Intern({ "Moltensteel Dragon", "Skyship Stalker", "Inferno Titan", "Inferno of the Star Mounts", "Akroma, Angel of Fury" });

    KeepLines k(s, order, {});
    int ramp = CountOurs(s, ramps), threat = CountOurs(s, threats), land = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != s.active_player_index || p.def_absent) { continue; }
        const CardDefinition* d = DefOf(p.card);
        land += d != nullptr && d->card.IsLand() && !Named(p, kMyriad) ? 1 : 0;
    }
    const auto take_land = [&]()
    {
        const bool got = k.TakeLand([&](std::size_t i) { return k.NameOf(i) != kMyriad; }) >= 0;
        land += got ? 1 : 0;
        return got;
    };
    // Poor in multiples: a further Myriad Landscape or Extraplanar Lens is a spare, taken only when no other source is left.
    bool have_myriad = CountOurs(s, { kMyriad }) > 0, have_lens = CountOurs(s, { kLens }) > 0;
    const auto take_as_ramp = [&](const InternedName& n)
    {
        if (k.TakeNamed(n) < 0) { return false; }
        ++ramp;
        have_myriad |= n == kMyriad;
        have_lens |= n == kLens;
        return true;
    };
    bool have_bauble = CountOurs(s, { kBauble }) > 0;
    constexpr int kManyMountains = 4;   // three are left after the Lens takes one: six mana
    const auto take_ramp = [&]()
    {
        if (!have_myriad && take_as_ramp(kMyriad)) { return true; }
        // The Lens completes a combination, and is the better card with plenty of Mountains; else the Bauble comes first.
        if (!have_lens && (have_myriad || have_bauble || land >= kManyMountains) && take_as_ramp(kLens)) { return true; }
        if (take_as_ramp(kBauble)) { have_bauble = true; return true; }
        if (!have_lens && take_as_ramp(kLens)) { return true; }
        return take_as_ramp(kBraid);
    };
    const auto take_spare = [&]() { return take_as_ramp(kMyriad) || take_as_ramp(kLens); };
    // One bucket of mana sources: the ideal split first, then whatever there is.
    const auto sources_to = [&](int want, int ideal_lands, int ideal_ramp)
    {
        while (land + ramp < want)
        {
            if (land < ideal_lands && take_land()) { continue; }
            if (ramp < ideal_ramp && take_ramp()) { continue; }
            if (!take_land() && !take_ramp() && !take_spare()) { break; }
        }
    };
    const auto take_threat = [&](int upto)
    {
        if (threat >= upto) { return false; }
        const bool got = k.Take([&](std::size_t i)
            { return std::find(threats.begin(), threats.end(), k.NameOf(i)) != threats.end(); }) >= 0;
        threat += got ? 1 : 0;
        return got;
    };
    const auto take_rage = [&]() { return threat > 0 && k.TakeNamed(kRage) >= 0; };   // it needs a creature

    sources_to(3, 2, 1);
    take_threat(1);
    sources_to(5, 3, 2);
    const bool raged = take_rage();
    if (!raged) { take_threat(2); }
    sources_to(6, 6, 2);               // "another land"
    k.TakeNamed(kBolt);
    if (raged) { take_threat(2); }
    k.TakeNamed(kStorm);
    // State rule: a spare Lens, then a spare Myriad, goes before the surplus Mountains. With plenty of Mountains a first Lens
    // is kept over the Bauble here too.
    const int after_first = 10;   // behind Pyroclasm, the first entry
    for (std::size_t i = 0; i < k.Cards().size(); ++i)
    {
        if (k.Cards()[i].kept) { continue; }
        if (k.NameOf(i) == kLens)
        {
            if (have_lens) { k.SetRank(i, after_first + 3); }
            else if (land >= kManyMountains)
            { k.SetRank(i, static_cast<int>(std::find(order.begin(), order.end(), kBauble) - order.begin() + 1) * 10 + 5); }
            have_lens = true;
        }
        if (k.NameOf(i) == kMyriad) { if (have_myriad) { k.SetRank(i, after_first + 6); } have_myriad = true; }
    }
    return k.Shed();
}

bool FirebreathingProvider::BucketDiscardOn()
{
    static const bool on = EnvOn("MTG_FIREBREATHING_BUCKET_DISCARD", true);   // DEFAULT ON (the USER's order, 2027-01-01)
    return heurarm::Flag(heurarm::FIREBREATHING_BUCKET_DISCARD, on);
}
bool FirebreathingProvider::HasCleanupDiscardPolicy(const GameState&) const
{ return BucketDiscardOn() && !HumanPlayActive() && !DecisionUnpruned(); }
bool FirebreathingProvider::ShipsBucketBottoming(const GameState& s) const
{
    static const bool on = EnvOn("MTG_FIREBREATHING_BUCKET_BOTTOM", true);   // DEFAULT ON; =0 trial games
    return heurarm::Flag(heurarm::FIREBREATHING_BUCKET_BOTTOM, on) && HasCleanupDiscardPolicy(s);
}
bool FirebreathingProvider::CleanupDiscardShedStable() const { return !BucketDiscardOn(); }
std::vector<int> FirebreathingProvider::CleanupDiscardCandidates(
    const GameState& s, const std::vector<std::string>* required_pieces) const
{
    if (!HasCleanupDiscardPolicy(s)) { return DeckProvider::CleanupDiscardCandidates(s, required_pieces); }
    return OneShed(s, required_pieces, BucketShedOrder(s));
}

// ---- Cipher ----------------------------------------------------------------------------------------------------------
// USER 2027-01-01: "we should prefer wild growth and regular lands if we can manage it. If there is no Wild Growth the
// bounceland would be fine to keep, if there is we should keep it only if there aren't alternatives or we can keep an
// additional non-bounceland. Having both can be pretty good if we have hidden strings. Either way the combination should be
// deprioritized since they don't work super well together. I agree with the rest of the order. I think the first cipher spell
// should come before Sentinel Tower, though I probably would not put hands of binding there unless there are creatures to
// target already out. Stolen Identity indeed should go over last thoughts when we can produce the 6 for it."
// On the bounceland: "actually pretty solid to good when we have hidden strings because it untaps for more mana. However, it is
// kind of a negative when we have Wild Growth so it is a mixed bag."
// Spec: docs/design/discard-bucket-drafts-firebreathing-cipher.md.

const std::vector<std::string>& CipherProvider::BucketShedNames()
{
    static const std::vector<std::string> names = {
        "Hands of Binding", "Aetherflux Reservoir", "Forest", "Island", "Simic Growth Chamber", "Breeding Pool",
        "Botanical Sanctum", "Scalding Tarn", "Misty Rainforest", "Sentinel Tower", "Silhana Ledgewalker", "Wild Growth",
        "Stolen Identity", "Invisible Stalker", "Ponder", "Last Thoughts", "Hidden Strings" };
    return names;
}

std::vector<int> CipherProvider::BucketShedOrder(const GameState& s)
{
    static const std::vector<InternedName> order = Intern(BucketShedNames());
    static const InternedName kChamber("Simic Growth Chamber"), kGrowth("Wild Growth"), kPonder("Ponder");
    static const InternedName kStrings("Hidden Strings"), kIdentity("Stolen Identity"), kHands("Hands of Binding");
    static const std::vector<InternedName> creatures = Intern({ "Invisible Stalker", "Silhana Ledgewalker" });
    static const std::vector<InternedName> ciphers =
        Intern({ "Hidden Strings", "Last Thoughts", "Stolen Identity", "Hands of Binding" });
    static const std::vector<InternedName> payoffs = Intern({ "Sentinel Tower", "Aetherflux Reservoir" });
    const auto in = [](const std::vector<InternedName>& v, const InternedName& n)
    { return std::find(v.begin(), v.end(), n) != v.end(); };

    KeepLines k(s, order, { { kU, 0 }, { kG, 0 } });
    int chamber = CountOurs(s, { kChamber }), growth = CountOurs(s, { kGrowth });
    int regular = k.Lands() - chamber;                  // every land but the bounceland; a fetchland counts
    int creature = CountOurs(s, creatures), payoff = CountOurs(s, payoffs), cipher = 0;
    const int me = s.active_player_index;
    bool target = false;                                // an opposing creature for Hands of Binding
    for (const Permanent& p : s.battlefield) { target |= p.controller_index != me && p.card.IsCreature(); }
    bool strings = false;                               // Hidden Strings, in hand or encoded: it untaps the bounceland
    for (const GameState::CipherLink& l : s.cipher_links)   // an encoded spell is a cipher spell we already have
    {
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != me || p.card.m_number != l.host_number) { continue; }
            ++cipher;
            strings |= l.card.m_name == kStrings;
        }
    }
    int stand_in = 0;                                   // a Ponder in the third mana's place
    const auto mana = [&]() { return regular + 2 * chamber + growth + stand_in; };

    // What the hand holds, before anything is kept: does it make six mana, and is Hidden Strings there?
    int all_mana = mana();
    for (std::size_t i = 0; i < k.Cards().size(); ++i)
    {
        all_mana += k.NameOf(i) == kChamber ? 2 : (k.NameOf(i) == kGrowth || k.Cards()[i].land) ? 1 : 0;
        strings |= k.NameOf(i) == kStrings;
    }
    const auto rank_of = [&](const char* n)
    { return static_cast<int>(std::find(order.begin(), order.end(), InternedName(n)) - order.begin() + 1) * 10; };
    if (all_mana >= 6)   // Stolen Identity over Last Thoughts, below Hidden Strings
    { for (std::size_t i = 0; i < k.Cards().size(); ++i) { if (k.NameOf(i) == kIdentity) { k.SetRank(i, rank_of("Last Thoughts") + 5); } } }

    const auto take_regular = [&]()
    {
        const bool got = k.TakeLand([&](std::size_t i) { return k.NameOf(i) != kChamber; }) >= 0;
        regular += got ? 1 : 0;
        return got;
    };
    const auto take_growth = [&]()
    {
        const bool got = regular + chamber > 0 && k.TakeNamed(kGrowth) >= 0;
        growth += got ? 1 : 0;
        return got;
    };
    // The bounceland needs a land to return, so it is never the only one.
    const auto take_chamber = [&]()
    {
        const bool got = regular + chamber > 0 && k.TakeNamed(kChamber) >= 0;
        chamber += got ? 1 : 0;
        return got;
    };
    // Two regular lands, one Wild Growth, then regular lands, more Wild Growth, and the bounceland last. With Hidden Strings and no
    // Wild Growth the first bounceland comes right after the two regular lands. Beside a Wild Growth it
    // is taken for the first three mana only because nothing else is left; later it needs a second regular land or Hidden Strings.
    const auto mana_to = [&](int want)
    {
        while (mana() < want)
        {
            if (regular < 2 && take_regular()) { continue; }
            if (growth == 0 && take_growth()) { continue; }
            if (strings && growth == 0 && chamber == 0 && take_chamber()) { continue; }
            if (take_regular() || take_growth()) { continue; }
            if (growth > 0 && want > 3 && regular < 2 && !strings) { break; }
            if (!take_chamber()) { break; }
        }
    };
    const auto take_of = [&](const std::vector<InternedName>& names, int& have, int upto, const InternedName* except = nullptr)
    {
        if (have >= upto) { return; }
        have += k.Take([&](std::size_t i)
            { return in(names, k.NameOf(i)) && (except == nullptr || k.NameOf(i) != *except); }) >= 0 ? 1 : 0;
    };

    // A PONDER TAKES THE PLACE OF A PIECE WE DO NOT HAVE (USER 2027-01-01: "What if we are missing one of the pieces? It should at
    // least fill in a ponder"), and with two of them and a piece missing, "one replaces the third land and the other
    // replaces a missing piece. If we are missing another piece that should not be moved behind them in the order. This is
    // more of a replacement than an insertion in the list." With nothing missing it sits after the first cipher spell.
    bool no_creature = creature == 0, no_cipher = cipher == 0, no_payoff = payoff == 0;
    int  in_hand = 0, ponder = 0;
    for (std::size_t i = 0; i < k.Cards().size(); ++i)
    {
        in_hand += k.NameOf(i) == kPonder ? 1 : 0;
        no_creature &= !in(creatures, k.NameOf(i));
        no_payoff &= !in(payoffs, k.NameOf(i));
        no_cipher &= !in(ciphers, k.NameOf(i)) || (k.NameOf(i) == kHands && !target);
    }
    const auto take_ponder = [&]()
    {
        const bool got = k.TakeNamed(kPonder) >= 0;
        ponder += got ? 1 : 0;
        return got;
    };
    const auto missing = [&](bool gap) { if (gap) { take_ponder(); } };

    mana_to(2);
    if (in_hand >= 2 && (no_creature || no_cipher || no_payoff) && mana() == 2 && k.Makes(kU)) { stand_in = take_ponder() ? 1 : 0; }
    mana_to(3);
    for (const unsigned colour : { kU, kG })            // a source of a colour we still cannot make
    {
        if (k.Makes(colour)) { continue; }
        if (k.TakeLand([&](std::size_t i)
            { return k.NameOf(i) != kChamber && (ColourMask(*k.Cards()[i].def) & colour) != 0; }) >= 0) { ++regular; }
        else { take_chamber(); }
    }
    missing(mana() < 3 || !k.Makes(kU) || !k.Makes(kG));
    take_of(creatures, creature, 1);
    missing(creature < 1);
    take_of(ciphers, cipher, 1, target ? nullptr : &kHands);
    missing(cipher < 1);
    if (ponder == 0) { take_ponder(); }
    mana_to(4);
    missing(mana() == 3);
    take_of(payoffs, payoff, 1);
    missing(payoff < 1);
    take_of(ciphers, cipher, 2);
    take_of(creatures, creature, 2);
    mana_to(5);
    take_of(ciphers, cipher, 3);
    mana_to(6);
    // State rule for a spare bounceland: beside a Wild Growth it goes before the spare basics; with Hidden Strings and no Wild
    // Growth the first one goes after every other spare land.
    for (std::size_t i = 0; i < k.Cards().size(); ++i)
    {
        if (k.Cards()[i].kept || k.NameOf(i) != kChamber) { continue; }
        if (growth > 0) { k.SetRank(i, rank_of("Aetherflux Reservoir") + 5); }
        else if (strings && chamber == 0) { k.SetRank(i, rank_of("Misty Rainforest") + 5); chamber = 1; }
    }
    return k.Shed();
}

bool CipherProvider::BucketDiscardOn()
{
    static const bool on = EnvOn("MTG_CIPHER_BUCKET_DISCARD", true);   // DEFAULT ON (the USER-reviewed order, 2027-01-01)
    return heurarm::Flag(heurarm::CIPHER_BUCKET_DISCARD, on);
}
bool CipherProvider::HasCleanupDiscardPolicy(const GameState&) const
{ return BucketDiscardOn() && !HumanPlayActive() && !DecisionUnpruned(); }
bool CipherProvider::ShipsBucketBottoming(const GameState& s) const
{
    static const bool on = EnvOn("MTG_CIPHER_BUCKET_BOTTOM", true);   // DEFAULT ON; =0 trial games
    return heurarm::Flag(heurarm::CIPHER_BUCKET_BOTTOM, on) && HasCleanupDiscardPolicy(s);
}
bool CipherProvider::CleanupDiscardShedStable() const { return !BucketDiscardOn(); }
std::vector<int> CipherProvider::CleanupDiscardCandidates(
    const GameState& s, const std::vector<std::string>* required_pieces) const
{
    if (!HasCleanupDiscardPolicy(s)) { return DeckProvider::CleanupDiscardCandidates(s, required_pieces); }
    return OneShed(s, required_pieces, BucketShedOrder(s));
}

// ---- Recursion: the London bottom only -------------------------------------------------------------------------------
// An AGENT'S DRAFT (2027-01-01) awaiting the USER: MTG_RECURSION_BUCKET_BOTTOM, DEFAULT OFF. Spec, measurements and what the
// USER rulings in docs/design/analysis-Recursion.md decide here: docs/design/bottom-order-draft-recursion.md.
// The deck's DISCARD buckets are not read: they throw Squee, Krovikan Horror and Master of Death first because the graveyard
// gives them back, and a bottomed card is gone. In game every discard still follows those buckets.

const std::vector<std::string>& RecursionProvider::BottomShedNames()
{
    static const std::vector<std::string> names = {
        "Ivory Tower", "Firestorm", "Reliquary Tower", "Conflagrate", "Cavalier of Flame", "Collective Defiance",
        "Krovikan Horror", "Rakdos Carnarium", "Dragonskull Summit", "Fateful Showdown", "Mountain", "Steam Vents",
        "Blood Crypt", "Arid Mesa", "Bloodstained Mire", "Cathartic Reunion", "Buried Alive", "Master of Death",
        "Squee, Goblin Nabob", "Faithless Looting", "Sol Ring" };
    return names;
}

std::vector<int> RecursionProvider::BottomShedOrder(const GameState& s)
{
    static const std::vector<InternedName> order = Intern(BottomShedNames());
    static const InternedName kCarnarium("Rakdos Carnarium"), kReliquary("Reliquary Tower"), kSolRing("Sol Ring");
    static const InternedName kBuried("Buried Alive"), kHorror("Krovikan Horror");
    static const std::vector<InternedName> cyclers = Intern({ "Faithless Looting", "Cathartic Reunion" });
    static const std::vector<InternedName> returners = Intern({ "Squee, Goblin Nabob", "Master of Death" });
    static const std::vector<InternedName> wheels = Intern({ "Fateful Showdown", "Collective Defiance" });
    // Every land but Reliquary Tower makes red, a fetchland by finding it. These do not find or make black.
    static const std::vector<InternedName> no_black = Intern({ "Mountain", "Steam Vents", "Reliquary Tower" });
    const auto in = [](const std::vector<InternedName>& v, const InternedName& n)
    { return std::find(v.begin(), v.end(), n) != v.end(); };

    KeepLines k(s, order, {});
    int  lands = 0, mana = 0;
    bool red = false, black = false;
    // One land: never Rakdos Carnarium first (it returns a land), and Reliquary Tower before a red source only as the first
    // land of a hand with no other land but Carnarium. From the second on, a black source while we have none (Buried Alive is
    // the only black card we cast); then the shed order.
    bool trial_fetch_first = false;   // trial only: the USER's land order with the fetchlands ahead of the other single lands
    bool user_lands = false;   // trial only: the USER's land order (K3): Carnarium once two lands are kept, then Mountain, Blood
                               // Crypt, Summit, Steam Vents, then a fetchland
    bool regular = false, no_tower = false;   // no_tower: trial only, Reliquary Tower is not one of the four mana
    for (std::size_t i = 0; i < k.Cards().size(); ++i)
    { regular |= k.Cards()[i].land && k.NameOf(i) != kReliquary && k.NameOf(i) != kCarnarium; }
    const auto take_land = [&]()
    {
        const int i = k.Take([&](std::size_t c)
            { return k.Cards()[c].land && !(no_tower && k.NameOf(c) == kReliquary) && (red || (lands == 0 && !regular) || k.NameOf(c) != kReliquary) && (lands > 0 || k.NameOf(c) != kCarnarium); },
            [&](std::size_t c)
            {
                const int need = lands > 0 && !black && !in(no_black, k.NameOf(c)) ? 10 : 0;
                if (!user_lands) { return need; }
                static const std::vector<InternedName> fetch_best = Intern({ "Reliquary Tower", "Steam Vents", "Dragonskull Summit",
                                                                              "Blood Crypt", "Mountain", "Arid Mesa", "Bloodstained Mire" });
                static const std::vector<InternedName> fetch_last = Intern({ "Reliquary Tower", "Arid Mesa", "Bloodstained Mire",
                                                                              "Steam Vents", "Dragonskull Summit", "Blood Crypt", "Mountain" });
                const std::vector<InternedName>& worst_first = trial_fetch_first ? fetch_best : fetch_last;
                if (k.NameOf(c) == kCarnarium) { return need + (lands >= 2 ? 8 : 0); }
                return need + static_cast<int>(std::find(worst_first.begin(), worst_first.end(), k.NameOf(c)) - worst_first.begin());
            });
        if (i < 0) { return false; }
        const InternedName& n = k.NameOf(static_cast<std::size_t>(i));
        ++lands;
        mana += n == kCarnarium ? 2 : 1;
        red |= n != kReliquary;
        black |= !in(no_black, n);
        return true;
    };
    const auto mana_to  = [&](int want) { while (mana < want && take_land()) {} };
    const auto take_of  = [&](const std::vector<InternedName>& names)
    { return k.Take([&](std::size_t c) { return in(names, k.NameOf(c)); }) >= 0; };

    // TRIAL (not to land): the USER's KEEP buckets of 2026-12-25 as a bottom order, the returning creatures kept after the
    // four mana. MTG_RECURSION_BUCKET_BOTTOM=2 as listed, =3 with the first two mana ahead of them.
    const int trial = heurarm::Int(heurarm::RECURSION_BUCKET_BOTTOM, 1);
    if (trial >= 112)
    {
        // USER 2027-01-02, bottoming only: "You need the three buckets Recurring, land and draw/discard cards."; "Ideally we
        // probably would keep even two recurring creatures prioritizing keeping Squee or Master of Death to put above
        // Krovikans."; "Technically Buried Alive takes a recurring spot in the starting hand."
        // "If we are tight on land looting is indeed better in the first draw/discard spot."; "we might want 1 or 2 lands before
        // the other two buckets jump in"; "We should definitely not prioritize all 4 lands over other effects."
        // 112 + 1: the second recurring card ahead of the third mana; 2: the second draw/discard card ahead of the second
        // recurring one; 4: lands in the USER's order; 8 (control): Reunion first even when tight on land.
        static const InternedName kCavalier("Cavalier of Flame");
        const bool master_first = trial == 127;      // control: the second recurring card is Squee > Master > Horror
        trial_fetch_first = trial == 126;
        const int v = master_first ? 0 : trial_fetch_first ? 4 : trial - 112;
        user_lands = (v & 4) != 0;
        bool cover = false;                          // a Squee or Master of Death is kept: it goes on top of a Horror
        const auto creature = [&]()
        {
            // "For Recurring 2 Krovikan is totally fine if we already have a Squee or such. It is probably better than Master of
            // Death particularly in that case."
            if (k.TakeNamed(returners[0]) >= 0) { cover = true; return; }
            if (cover && !master_first && k.TakeNamed(kHorror) >= 0) { return; }
            if (k.TakeNamed(returners[1]) >= 0) { cover = true; return; }
            k.TakeNamed(kHorror);
        };
        // "Tight on land for me is more about whether we can cast Reunion on curve. If we have 2 lands that can cast it on turn 2
        // I would keep it first." {1}{R} on turn two: two lands, or a land and Sol Ring, one of the lands red. Rakdos Carnarium
        // is not one of them: on turn two it enters tapped and takes the first land back.
        int plain = 0, red_lands = 0; bool has_ring = false;
        for (std::size_t i = 0; i < k.Cards().size(); ++i)
        {
            has_ring |= k.NameOf(i) == kSolRing;
            if (!k.Cards()[i].land || k.NameOf(i) == kCarnarium) { continue; }
            ++plain; red_lands += k.NameOf(i) != kReliquary ? 1 : 0;
        }
        const bool tight = !(red_lands > 0 && (plain >= 2 || has_ring)) && !(v & 8);
        const auto small_one = [&]()
        { return k.TakeNamed(cyclers[tight ? 0 : 1]) >= 0 || k.TakeNamed(cyclers[tight ? 1 : 0]) >= 0; };   // 0 = Looting
        const auto whole_hand = [&]()
        { return k.TakeNamed(wheels[0]) >= 0 || k.TakeNamed(wheels[1]) >= 0 || k.TakeNamed(kCavalier) >= 0; };
        const auto lands_to = [&](int want, bool tower)
        { no_tower = !tower; mana_to(want); no_tower = false; };
        int recurring = 0;
        for (std::size_t i = 0; i < k.Cards().size(); ++i) { recurring += in(returners, k.NameOf(i)) || k.NameOf(i) == kHorror; }
        // "Maybe 1 land and try to keep looting."
        lands_to(1, false); lands_to(1, true);
        if (!small_one()) { whole_hand(); }                                       // first draw/discard card
        if (!(recurring < 4 && k.TakeNamed(kBuried) >= 0)) { creature(); }        // first recurring card
        if (k.TakeNamed(kSolRing) >= 0) { mana += 2; }
        lands_to(2, false); lands_to(2, true);                                    // Reliquary Tower only to reach two
        const auto second_recurring = [&]() { creature(); };
        const auto second_draw = [&]() { if (!whole_hand()) { small_one(); } };
        if (!(v & 1)) { lands_to(3, false); }
        if (v & 2) { second_draw(); second_recurring(); }
        else       { second_recurring(); lands_to(3, false); second_draw(); }
        lands_to(4, false);
        lands_to(6, true);
        return k.Shed();
    }
    if (trial >= 2)
    {
        static const InternedName kCavalier("Cavalier of Flame");
        const auto first_of = [&](std::initializer_list<InternedName> names)
        { for (const InternedName& n : names) { if (k.TakeNamed(n) >= 0) { return true; } } return false; };
        const auto ring = [&]() { if (k.TakeNamed(kSolRing) >= 0) { mana += 2; } };
        const int ch = trial - 2;   // one bit per single change from the USER's buckets
        // Faithless Looting ahead of Cathartic Reunion (USER 2027-01-02): 1 = a Carnarium with at most two other lands, so the
        // two-drop may not be castable; 4 = no other action in hand (the flashback will be needed); 2 = always.
        static const std::vector<InternedName> action = Intern({ "Fateful Showdown", "Collective Defiance", "Cavalier of Flame",
                                                                 "Buried Alive", "Conflagrate", "Firestorm" });
        int other_lands = 0; bool karoo = false, has_action = false;
        for (std::size_t i = 0; i < k.Cards().size(); ++i)
        {
            if (k.NameOf(i) == kCarnarium) { karoo = true; } else if (k.Cards()[i].land) { ++other_lands; }
            has_action |= in(action, k.NameOf(i));
        }
        const bool looting = (ch & 2) || ((ch & 1) && karoo && other_lands <= 2) || ((ch & 4) && !has_action);
        const InternedName sm1 = looting ? cyclers[0] : cyclers[1], sm2 = looting ? cyclers[1] : cyclers[0];
        const auto one_recurring = [&]() { if (!take_of(returners)) { k.TakeNamed(kHorror); } };
        int recurring = 0;
        for (std::size_t i = 0; i < k.Cards().size(); ++i) { recurring += in(returners, k.NameOf(i)) || k.NameOf(i) == kHorror; }
        if (recurring < 4) { k.TakeNamed(kBuried); }                                                     // K1
        if (ch & 8) { one_recurring(); }
        const auto whole_hand = [&]() { return first_of({ wheels[0], wheels[1], kCavalier }); };
        const auto small_hand = [&]() { return first_of({ sm1, sm2 }); };
        // 32: whole-hand cycler after the fourth mana and the first recurring creature; 16: two small
        // cyclers already are the two cycle cards.
        const bool late = (ch & 32) != 0;
        bool small_one = false, pair = false;
        if (ch & 16) { small_one = small_hand(); pair = small_one && small_hand(); }
        const bool whole = late || pair ? false : whole_hand();                                          // K2
        if (!(ch & 16)) { small_one = small_hand(); }
        if (pair) {}
        else if (!whole && !late) { small_hand(); }
        else if (!small_one)     { whole_hand(); }
        ring();
        no_tower = (ch & 64) != 0; mana_to(4); no_tower = false;                                          // K3
        if ((ch & 64) && mana < 2) { mana_to(2); }
        const auto late_cycler = [&]() { if (small_one && !pair && !whole_hand()) { small_hand(); } };
        one_recurring();
        if (ch & 32) { late_cycler(); }
        if (!(ch & 8)) { one_recurring(); }                                                       // K4
        mana_to(6);                                                                                      // K5
        return k.Shed();
    }

    mana_to(2);
    if (k.TakeNamed(kSolRing) >= 0) { mana += 2; }
    // A card that finds a missing piece takes that piece's PLACE (USER 2027-01-01: "This is more of a replacement than an
    // insertion in the list."): Buried Alive for the cycler or the returning creature, a second cycler for the third mana.
    bool buried = false;                                // one is kept; a second copy is spare
    const auto take_buried = [&]() { buried = buried || k.TakeNamed(kBuried) >= 0; };
    if (!take_of(cyclers)) { take_buried(); }
    if (!take_of(returners)) { take_buried(); }
    mana_to(3);
    if (mana < 3) { take_of(cyclers); }
    take_buried();
    take_of(cyclers);
    if (!take_of(returners)) { k.TakeNamed(kHorror); }
    mana_to(4);
    take_of(wheels);
    return k.Shed();
}

bool RecursionProvider::BucketBottomOn()
{
    static const bool on = EnvOn("MTG_RECURSION_BUCKET_BOTTOM");   // DEFAULT OFF: an agent's draft awaiting the USER
    return heurarm::Flag(heurarm::RECURSION_BUCKET_BOTTOM, on);
}
bool RecursionProvider::ShipsBucketBottoming(const GameState&) const
{ return BucketBottomOn() && !HumanPlayActive() && !DecisionUnpruned(); }
std::vector<int> RecursionProvider::LondonBottomCandidates(
    const GameState& pre, const std::vector<std::string>* required_pieces) const
{
    if (!ShipsBucketBottoming(pre)) { return {}; }
    return OneShed(pre, required_pieces, BottomShedOrder(pre));
}
