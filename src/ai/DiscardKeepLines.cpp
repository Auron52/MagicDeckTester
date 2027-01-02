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
    // A second Inferno is useless (USER 2027-01-02): no threat, and first to go. The USER named no other legend of this deck.
    static const bool s_second = EnvOn("MTG_SECOND_LEGEND_BUCKET", true);   // DEFAULT ON
    static const InternedName kInferno("Inferno of the Star Mounts");
    std::vector<char> dead(k.Cards().size(), 0);
    bool have_inferno = CountOurs(s, { kInferno }) > 0;
    for (std::size_t i = 0; i < k.Cards().size() && heurarm::Flag(heurarm::SECOND_LEGEND_BUCKET, s_second); ++i)
    {
        if (k.NameOf(i) != kInferno) { continue; }
        if (have_inferno) { dead[i] = 1; k.SetRank(i, 5); }
        have_inferno = true;
    }
    const auto take_threat = [&](int upto)
    {
        if (threat >= upto) { return false; }
        const bool got = k.Take([&](std::size_t i)
            { return dead[i] == 0 && std::find(threats.begin(), threats.end(), k.NameOf(i)) != threats.end(); }) >= 0;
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

// ---- Modern Auras ----------------------------------------------------------------------------------------------------
// The USER's buckets of 2026-12-12 (ModernAurasProvider::CleanupDiscardCandidates) also choose the bottoms before a keep table
// (USER 2027-01-02). 150 fresh mulligan hands in both formats against trial games, draws hidden: -0.050 turns (se 0.031), and
// 34.1 -> 2.7 CPU s per mulligan game. Four variants as full orders were within noise of these buckets and are gone.
bool ModernAurasProvider::ShipsBucketBottoming(const GameState& s) const
{
    static const bool on = EnvOn("MTG_MODERN_AURAS_BUCKET_BOTTOM", true);   // DEFAULT ON; =0 trial games
    return heurarm::Flag(heurarm::MODERN_AURAS_BUCKET_BOTTOM, on) && HasCleanupDiscardPolicy(s);
}

// ---- Green Stompy (DRAFT, USER review pending) -----------------------------------------------------------------------
// The December draft (wip/bucket-drafts-20261227, discard-bucket-drafts-costly-suite.md) as one full order. Creatures in
// play do not fill a threat line (USER 2026-10-10: "you can always add more creatures"); lands and accelerants do.

const std::vector<std::string>& GreenStompyProvider::BucketShedNames()
{
    static const std::vector<std::string> names = {
        "Exploration", "Lightning Greaves", "Forest", "Mosswort Bridge", "Utopia Sprawl", "Wild Growth", "Arbor Elf",
        "Overwhelming Stampede", "Rancor", "Forgotten Ancient", "Indrik Stomphowler", "Kitchen Finks", "Kalonian Tusker",
        "Garruk, Caller of Beasts", "Thrun, the Last Troll", "Leatherback Baloth", "Silvos, Rogue Elemental",
        "Primordial Hydra", "Primalcrux", "Gigantosaurus" };
    return names;
}

std::vector<int> GreenStompyProvider::BucketShedOrder(const GameState& s)
{
    static const std::vector<InternedName> order = Intern(BucketShedNames());
    static const InternedName kForest("Forest"), kGreaves("Lightning Greaves"), kRancor("Rancor");
    static const InternedName kHydra("Primordial Hydra"), kStampede("Overwhelming Stampede"), kPrimalcrux("Primalcrux");
    static const std::vector<InternedName> accelerants = Intern({ "Arbor Elf", "Wild Growth", "Utopia Sprawl" });
    static const std::vector<InternedName> legends =
        Intern({ "Thrun, the Last Troll", "Silvos, Rogue Elemental", "Garruk, Caller of Beasts" });
    static const std::vector<InternedName> threats(order.begin() + 9, order.end());   // Forgotten Ancient and up
    static const bool s_lands = EnvOn("MTG_GREEN_STOMPY_LANDS"), s_ramp = EnvOn("MTG_GREEN_STOMPY_RAMP");
    static const bool s_big = EnvOn("MTG_GREEN_STOMPY_BIG"), s_greaves = EnvOn("MTG_GREEN_STOMPY_GREAVES");   // DEFAULT OFF, A/B
    const bool lands_first = heurarm::Flag(heurarm::GREEN_STOMPY_LANDS, s_lands);
    const bool ramp = heurarm::Flag(heurarm::GREEN_STOMPY_RAMP, s_ramp);
    const bool big = heurarm::Flag(heurarm::GREEN_STOMPY_BIG, s_big);
    const bool early_greaves = heurarm::Flag(heurarm::GREEN_STOMPY_GREAVES, s_greaves);
    const auto in = [](const std::vector<InternedName>& v, const InternedName& n)
    { return std::find(v.begin(), v.end(), n) != v.end(); };

    // TRIAL: the second version's changes one at a time, as bits: 2 the second accelerant before the first threat, 4 Greaves
    // after the first threat and for a threat of three mana, 8 the threat ranking, 16 the leftovers' order, 32 the Overwhelming
    // Stampede line, 64 (with 8) Primalcrux stays second. 1 = 2 + 4 + 8 + 16.
    static const bool s_v2 = EnvOn("MTG_GREEN_STOMPY_V2");   // DEFAULT OFF, A/B
    const int v2_arm = heurarm::Int(heurarm::GREEN_STOMPY_V2, s_v2 ? 1 : 0);
    const int v2 = v2_arm == 1 ? 30 : v2_arm;
    KeepLines k(s, order, {});
    if (v2 & (8 | 16))   // the second version's shed order: first to go first (the first nine are not threats, as in the draft)
    {
        static const std::vector<InternedName> second = Intern({
            "Exploration", "Mosswort Bridge", "Forest", "Overwhelming Stampede", "Rancor", "Lightning Greaves", "Utopia Sprawl",
            "Wild Growth", "Arbor Elf", "Forgotten Ancient", "Silvos, Rogue Elemental", "Garruk, Caller of Beasts",
            "Indrik Stomphowler", "Primalcrux", "Kitchen Finks", "Thrun, the Last Troll", "Kalonian Tusker",
            "Leatherback Baloth", "Primordial Hydra", "Gigantosaurus" });
        for (std::size_t i = 0; i < k.Cards().size(); ++i)
        {
            const auto it = std::find(second.begin(), second.end(), k.NameOf(i));
            if (it == second.end() || (v2 & (in(threats, k.NameOf(i)) ? 8 : 16)) == 0) { continue; }
            k.SetRank(i, (v2 & 64) && k.NameOf(i) == kPrimalcrux ? 195 : static_cast<int>(it - second.begin() + 1) * 10);
        }
    }
    int accel = CountOurs(s, accelerants), greaves = CountOurs(s, { kGreaves });
    bool forest = CountOurs(s, { kForest }) > 0;
    int sources = k.Lands() + accel;                    // what the hand and board make once it is all down
    for (std::size_t i = 0; i < k.Cards().size(); ++i)
    { sources += k.Cards()[i].land || in(accelerants, k.NameOf(i)) ? 1 : 0; }

    std::vector<char> dead(k.Cards().size(), 0);        // a second copy of a legend, in play or in hand
    for (const InternedName& l : legends)
    {
        bool have = CountOurs(s, { l }) > 0;
        for (std::size_t i = 0; i < k.Cards().size(); ++i)
        {
            if (k.NameOf(i) != l) { continue; }
            if (have) { dead[i] = 1; k.SetRank(i, 5); }
            have = true;
        }
    }
    const auto mv = [&](std::size_t i)
    { return k.NameOf(i) == kHydra ? 4 : k.Cards()[i].def->card.m_mana_cost.ManaValue(); };   // the Hydra at X = 2
    bool heavy = false;                                 // a kept threat of five mana or more, for the Greaves
    const auto threat = [&]()
    {
        const int got = k.Take([&](std::size_t i) { return in(threats, k.NameOf(i)) && dead[i] == 0; },
                               [&](std::size_t i) { return big || mv(i) <= sources + 2 ? 1 : 0; });
        heavy |= got >= 0 && mv(static_cast<std::size_t>(got)) >= ((v2 & 4) ? 3 : 5);
    };
    const auto lands_to = [&](int want)
    {
        while (k.Lands() < want)
        {
            // The first land is a Forest: untapped, and what Arbor Elf and Utopia Sprawl need.
            const int got = forest ? k.Take([&](std::size_t i) { return k.Cards()[i].land; },
                                            [&](std::size_t i) { return k.NameOf(i) == kForest ? 0 : 1; }) : k.Take([&](std::size_t i) { return k.Cards()[i].land; },
                                                           [&](std::size_t i) { return k.NameOf(i) == kForest ? 1 : 0; });
            if (got < 0) { break; }
            forest = true;
        }
    };
    const auto accel_to = [&](int want)
    { while (accel < want && k.Take([&](std::size_t i) { return in(accelerants, k.NameOf(i)); }) >= 0) { ++accel; } };
    const auto take_greaves = [&]() { if (greaves == 0 && heavy) { greaves += k.TakeNamed(kGreaves) >= 0 ? 1 : 0; } };

    lands_to(lands_first ? 3 : 2);
    accel_to(ramp || (v2 & 2) ? 2 : 1);
    threat();
    if (early_greaves || (v2 & 4)) { take_greaves(); }
    lands_to(3);
    threat();
    // TRIAL: MTG_GREEN_STOMPY_RAMP does nothing else under V2, so there it carries the Overwhelming Stampede line.
    if ((v2 & 32) || (v2_arm == 1 && ramp)) { k.TakeNamed(kStampede); }
    accel_to(2);
    lands_to(4);
    take_greaves();
    k.TakeNamed(kRancor);
    threat();
    threat();
    lands_to(5);
    return k.Shed();
}

bool GreenStompyProvider::BucketDiscardOn()
{
    static const bool on = EnvOn("MTG_GREEN_STOMPY_BUCKET_DISCARD");   // DEFAULT OFF: USER review pending
    return heurarm::Flag(heurarm::GREEN_STOMPY_BUCKET_DISCARD, on);
}
bool GreenStompyProvider::HasCleanupDiscardPolicy(const GameState&) const
{ return BucketDiscardOn() && !HumanPlayActive() && !DecisionUnpruned(); }
bool GreenStompyProvider::ShipsBucketBottoming(const GameState& s) const
{
    static const bool on = EnvOn("MTG_GREEN_STOMPY_BUCKET_BOTTOM");   // DEFAULT OFF; USER review pending
    return heurarm::Flag(heurarm::GREEN_STOMPY_BUCKET_BOTTOM, on) && HasCleanupDiscardPolicy(s);
}
bool GreenStompyProvider::CleanupDiscardShedStable() const { return !BucketDiscardOn(); }
std::vector<int> GreenStompyProvider::CleanupDiscardCandidates(
    const GameState& s, const std::vector<std::string>* required_pieces) const
{
    if (!HasCleanupDiscardPolicy(s)) { return DeckProvider::CleanupDiscardCandidates(s, required_pieces); }
    return OneShed(s, required_pieces, BucketShedOrder(s));
}

// ---- Blood Sun (A/B) -------------------------------------------------------------------------------------------------
// The USER's B14 buckets (2026-11-22, verbatim in docs/design/analysis-Blood Sun.md) as one full order: "1 Blood Sun (if none
// is out and a tutor in its place if we don't have one) 1 Diabolic Revelation (or a Grim Tutor to get it, even a Dimir
// Machinations is better than nothing)", one Time Warp, land-drop cards "prioritized as fastbond, exploration, burgeoning (up to
// 2 counting the field, but no others are needed with fastbond)", "Lands prioritizing the mana for blood sun and/or grim
// tutor ... followed by 3-4 mana lands". A forced choice cuts the second land-drop card before the third land. The lines rank
// the kept lands by what they were kept for; the original code left them tied and broke the tie by the generic rule.

const std::vector<std::string>& BloodSunProvider::BucketShedNames()
{
    static const std::vector<std::string> names = {
        "Scorched Ruins", "Burgeoning", "Ulamog, the Ceaseless Hunger", "Lotus Field", "Lotus Vale", "Exploration", "Time Warp",
        "Emrakul, the Aeons Torn", "Dimir Machinations", "Diabolic Revelation", "Grim Tutor", "Fastbond", "Golgari Rot Farm",
        "Rakdos Carnarium", "Graven Cairns", "Overgrown Tomb", "Blooming Marsh", "Copperline Gorge", "City of Brass",
        "Blood Sun" };
    return names;
}

std::vector<int> BloodSunProvider::BucketShedOrder(const GameState& s)
{
    constexpr unsigned kR = 1u << static_cast<int>(Color::Red);
    static const std::vector<InternedName> order = Intern(BucketShedNames());
    static const InternedName kSun("Blood Sun"), kRev("Diabolic Revelation"), kWarp("Time Warp"), kGrim("Grim Tutor");
    static const InternedName kMach("Dimir Machinations"), kFastbond("Fastbond");
    static const std::vector<InternedName> drops = Intern({ "Fastbond", "Exploration", "Burgeoning" });
    static const std::vector<InternedName> bigs = Intern({ "Lotus Vale", "Lotus Field", "Scorched Ruins" });
    static const std::vector<InternedName> bounces = Intern({ "Golgari Rot Farm", "Rakdos Carnarium" });
    const auto in = [](const std::vector<InternedName>& v, const InternedName& n)
    { return std::find(v.begin(), v.end(), n) != v.end(); };

    KeepLines k(s, order, {});
    const bool sun_out = CountOurs(s, { kSun }) > 0;
    bool fastbond = CountOurs(s, { kFastbond }) > 0;
    int dropped = CountOurs(s, drops), red = 0, black = 0, green = 0, lands = k.Lands();
    const auto count = [&](unsigned m) { red += (m & kR) != 0; black += (m & kB) != 0; green += (m & kG) != 0; };
    const auto is_big = [&](const Permanent& p)
    { return std::any_of(bigs.begin(), bigs.end(), [&](const InternedName& x) { return Named(p, x); }); };
    for (const Permanent& p : s.battlefield)
    {
        const CardDefinition* d = p.controller_index == s.active_player_index && !p.def_absent ? DefOf(p.card) : nullptr;
        if (d == nullptr || !d->card.IsLand()) { continue; }
        for (int n = is_big(p) ? 3 : 1; n > 0; --n) { count(ColourMask(*d)); }   // a Lotus makes three mana
    }
    const auto mask = [&](std::size_t i) { return ColourMask(*k.Cards()[i].def); };
    // An ordinary land (not a big one): a missing red source, then black, then green, then not a bounceland, then the shed order.
    // A bounceland needs a land to return, so it is the first land only when the hand has no other ordinary land.
    const auto land = [&](bool needed)
    {
        bool other = false;
        for (std::size_t i = 0; i < k.Cards().size(); ++i)
        { other |= k.Cards()[i].land && !k.Cards()[i].kept && !in(bigs, k.NameOf(i)) && !in(bounces, k.NameOf(i)); }
        const int got = k.Take([&](std::size_t i)
        {
            if (!k.Cards()[i].land || in(bigs, k.NameOf(i)) || (lands == 0 && other && in(bounces, k.NameOf(i)))) { return false; }
            return !needed || (red == 0 && (mask(i) & kR) != 0) || (black < 2 && (mask(i) & kB) != 0);
        }, [&](std::size_t i)
        {
            return (red == 0 && (mask(i) & kR) != 0 ? 16 : 0) + (black == 0 && (mask(i) & kB) != 0 ? 8 : 0)
                 + (green == 0 && (mask(i) & kG) != 0 ? 4 : 0) + (in(bounces, k.NameOf(i)) ? 0 : 1);
        });
        if (got < 0) { return; }
        ++lands;
        count(mask(static_cast<std::size_t>(got)));
    };
    const auto first_of = [&](std::initializer_list<InternedName> names)
    {
        for (const InternedName& n : names) { if (k.TakeNamed(n) >= 0) { return true; } }
        return false;
    };
    const auto drop = [&]()
    {
        if (fastbond || dropped >= 2) { return; }
        for (const InternedName& n : drops)
        { if (k.TakeNamed(n) >= 0) { ++dropped; fastbond = n == kFastbond; return; } }
    };

    if (!sun_out) { first_of({ kSun, kGrim, kMach }); }
    first_of({ kRev, kGrim, kMach });
    k.TakeNamed(kWarp);
    if (dropped == 0) { drop(); }
    for (int n = 0; n < 3; ++n) { land(true); }
    // "followed by 3-4 mana lands": one of them, and with Blood Sun out (no drawback left) every land still wanted is one.
    while (first_of({ bigs[0], bigs[1], bigs[2] }) && sun_out && ++lands < 3) {}
    while (lands < 3)
    {
        const int before = lands;
        land(false);
        if (lands == before) { break; }
    }
    drop();
    // One Blood Sun is all the deck uses (USER: "1 Blood Sun (if none is out ...)"), so a spare copy is the first card to go.
    for (std::size_t i = 0; i < k.Cards().size(); ++i)
    { if (!k.Cards()[i].kept && k.NameOf(i) == kSun) { k.SetRank(i, 5); } }
    return k.Shed();
}

// ---- Coin Flip -------------------------------------------------------------------------------------------------------
// MTG_COIN_BUCKETS_V2 (DEFAULT ON, USER 2027-01-02): the 2026-12-28 draft repaired. It keeps the USER's 2026-12-10
// rulings (quoted at CoinFlipProvider::CoinCleanupRanking) and adds the 2027-01-01 one on cards that find a card: "What if
// we are missing one of the pieces? It should at least fill in a ponder." / "This is more of a replacement than an
// insertion in the list." So the tutor that finds a missing piece takes that piece's own line.
// Reads our hand and board and the opponent's public board; never the library, the coin tape or a spawn schedule.
// Keep lines, last to go first (a permanent of ours fills its line): two lands by colour; the kill; Tavern; Efreet; the third
// land; Chance Encounter and the fourth land while Braingeyser or Tavern is missing; Stitch; Yusri; a Thumb with Stitch or a
// live Fiery; a live Fiery; a second Braingeyser; one more land below seven; a Thumb with a weaker partner; a second Tavern.
// Everything else goes by BucketShedNames.
// Measured 2027-01-01, d5 b20, mulligan hands only. Yusri after Stitch instead of among the spares: 1200 fresh hands holding
// Yusri or Gamble, 40 faster / 9 slower, -0.040 turns (se 0.009). Not better: Chance only with an Efreet route, the fourth
// land over Stitch, Chance below the flip cards (800 hands each, +0.005 to +0.013).

const std::vector<std::string>& CoinFlipProvider::BucketShedNames()
{
    static const std::vector<std::string> names = {
        "Krark's Thumb", "Chance Encounter", "Mountain", "Island", "Cascade Bluffs", "Sulfur Falls", "Shivan Reef",
        "Steam Vents", "Forbidden Orchard", "Braingeyser", "Frenetic Efreet", "Tavern Scoundrel", "Stitch in Time",
        "Fiery Gambit", "Yusri, Fortune's Flame", "Krark, the Thumbless", "Gamble", "Imperial Recruiter",
        "Muddle the Mixture" };
    return names;
}

std::vector<int> CoinFlipProvider::BucketShedOrder(const GameState& s)
{
    static const std::vector<InternedName> order = Intern(BucketShedNames());
    static const InternedName kThumb("Krark's Thumb"), kChance("Chance Encounter"), kBluffs("Cascade Bluffs");
    static const InternedName kOrchard("Forbidden Orchard"), kGeyser("Braingeyser"), kEfreet("Frenetic Efreet");
    static const InternedName kTavern("Tavern Scoundrel"), kStitch("Stitch in Time"), kFiery("Fiery Gambit");
    static const InternedName kYusri("Yusri, Fortune's Flame"), kKrark("Krark, the Thumbless"), kGamble("Gamble");
    static const InternedName kRecruiter("Imperial Recruiter"), kMuddle("Muddle the Mixture");
    constexpr unsigned kR = 1u << static_cast<int>(Color::Red);

    KeepLines k(s, order, { { kU, 0 }, { kR, 0 }, { kU, 1 }, { kR, 1 } });
    const auto in_hand = [&](const InternedName& n)
    {
        int c = 0;
        for (std::size_t i = 0; i < k.Cards().size(); ++i) { c += k.NameOf(i) == n ? 1 : 0; }
        return c;
    };
    int efreet_ours = CountOurs(s, { kEfreet });
    for (const Permanent& p : s.phased_out_permanents)   // it phases back in at our next untap
    { efreet_ours += p.controller_index == s.active_player_index && Named(p, kEfreet) ? 1 : 0; }
    const bool tavern_ours = CountOurs(s, { kTavern }) > 0, thumb_ours = CountOurs(s, { kThumb }) > 0;
    const bool chance_ours = CountOurs(s, { kChance }) > 0;

    // One card per role: the piece, else the tutor that finds it. The role with the fewest finders chooses first, and
    // Gamble (its discard is random) takes what the specific tutors leave open.
    struct Role { bool filled; InternedName card; bool has = false; };
    Role tavern{ tavern_ours, kTavern }, efreet{ efreet_ours > 0, kEfreet }, kill{ false, kGeyser };
    int muddles = in_hand(kMuddle), recruiters = in_hand(kRecruiter), gambles = in_hand(kGamble);
    for (Role* r : { &tavern, &efreet, &kill }) { r->has = !r->filled && in_hand(r->card) > 0; }
    const auto find = [](Role& r, int& have, const InternedName& tutor)
    { if (!r.filled && !r.has && have > 0) { --have; r.card = tutor; r.has = true; } };
    find(efreet, recruiters, kRecruiter);
    find(kill, muddles, kMuddle);
    find(tavern, muddles, kMuddle);
    find(tavern, recruiters, kRecruiter);
    for (Role* r : { &efreet, &kill, &tavern }) { find(*r, gambles, kGamble); }
    const auto take_role = [&](const Role& r) { if (!r.filled && r.has) { k.TakeNamed(r.card); } };

    // Cascade Bluffs alone makes only {C}, so it is never the first coloured land while another one is there.
    const auto lands_to = [&](int want)
    {
        while (k.Lands() < want)
        {
            if (k.ColouredLands() == 0 && k.TakeLand([&](std::size_t i) { return k.NameOf(i) != kBluffs; }) >= 0) { continue; }
            if (k.TakeLand() < 0) { break; }
        }
    };

    bool fiery_live = in_hand(kOrchard) > 0 || CountOurs(s, { kOrchard, kRecruiter, kKrark, kYusri }) > 0;
    for (const Permanent& p : s.battlefield)
    { fiery_live |= p.controller_index != s.active_player_index && (p.card.IsCreature() || p.is_animated); }
    const bool backup = !chance_ours && in_hand(kChance) > 0
        && (in_hand(kGeyser) == 0 || (!tavern_ours && in_hand(kTavern) == 0));
    const bool flips = in_hand(kStitch) > 0 || (fiery_live && in_hand(kFiery) > 0);
    const bool weak_flips = in_hand(kFiery) > 0 || in_hand(kKrark) + in_hand(kYusri) + CountOurs(s, { kKrark, kYusri }) > 0;

    lands_to(2);
    take_role(kill);
    take_role(tavern);
    take_role(efreet);
    lands_to(3);
    if (backup) { k.TakeNamed(kChance); lands_to(4); }
    k.TakeNamed(kStitch);
    k.TakeNamed(kYusri);
    if (!thumb_ours && flips) { k.TakeNamed(kThumb); }
    if (fiery_live) { k.TakeNamed(kFiery); }
    k.TakeNamed(kGeyser);
    if (k.Lands() < 7) { lands_to(k.Lands() + 1); }
    if (!thumb_ours && !flips && weak_flips) { k.TakeNamed(kThumb); }
    if (!tavern_ours) { k.TakeNamed(kTavern); }
    return k.Shed();
}

bool CoinFlipProvider::BucketsV2On()
{
    static const bool on = EnvOn("MTG_COIN_BUCKETS_V2", true);   // DEFAULT ON (USER 2027-01-02); =0 CoinCleanupRanking
    return heurarm::Flag(heurarm::COIN_BUCKETS_V2, on);
}
bool CoinFlipProvider::CleanupDiscardShedStable() const { return !BucketsV2On(); }
// The same order chooses the bottoms before a keep table. 800 untouched hands against trial games with the draws and the flips
// hidden: -0.055 turns (se 0.024), and 103 -> 12 CPU s per mulligan game (2HG 138 -> 20).
bool CoinFlipProvider::ShipsBucketBottoming(const GameState&) const
{
    static const bool on = EnvOn("MTG_COIN_BUCKET_BOTTOM", true);   // DEFAULT ON; =0 trial games
    return heurarm::Flag(heurarm::COIN_BUCKET_BOTTOM, on) && BucketsV2On() && !HumanPlayActive() && !DecisionUnpruned();
}

// ---- Recursion: the London bottom only -------------------------------------------------------------------------------
// The USER's order of 2027-01-02, by three buckets: recurring, land and draw/discard. Spec, rulings and measurements:
// docs/design/bottom-order-recursion.md. MTG_RECURSION_BUCKET_BOTTOM, default ON.
// "this should only apply for bottoming not for discard where we do want to discard our recurring creatures": the deck's
// DISCARD buckets throw Squee, Krovikan Horror and Master of Death first because the graveyard gives them back, and a bottomed
// card is gone. In game every discard still follows those buckets.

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
    static const InternedName kBuried("Buried Alive"), kHorror("Krovikan Horror"), kSquee("Squee, Goblin Nabob");
    static const InternedName kMaster("Master of Death"), kLooting("Faithless Looting"), kReunion("Cathartic Reunion");
    static const std::vector<InternedName> wheels = Intern({ "Fateful Showdown", "Collective Defiance", "Cavalier of Flame" });
    // Every land but Reliquary Tower makes red, a fetchland by finding it. These do not find or make black.
    static const std::vector<InternedName> no_black = Intern({ "Mountain", "Steam Vents", "Reliquary Tower" });
    static const std::vector<InternedName> single_lands = Intern({ "Reliquary Tower", "Steam Vents", "Dragonskull Summit", "Blood Crypt",
                                                                          "Mountain", "Arid Mesa", "Bloodstained Mire" });   // worst first
    const auto in = [](const std::vector<InternedName>& v, const InternedName& n)
    { return std::find(v.begin(), v.end(), n) != v.end(); };

    KeepLines k(s, order, {});
    const std::size_t n = k.Cards().size();
    const auto take = [&](const InternedName& name) { return k.TakeNamed(name) >= 0; };
    int  plain = 0, red_lands = 0, recurring = 0;       // in hand; plain = a land other than Rakdos Carnarium
    bool ring = false;
    for (std::size_t i = 0; i < n; ++i)
    {
        const InternedName& c = k.NameOf(i);
        ring |= c == kSolRing;
        recurring += c == kSquee || c == kMaster || c == kHorror ? 1 : 0;
        if (k.Cards()[i].land && c != kCarnarium) { ++plain; red_lands += c != kReliquary ? 1 : 0; }
    }

    // LANDS. Never Rakdos Carnarium first (it returns a land); it counts two. Reliquary Tower only to reach two mana or for the
    // fifth and sixth, and before a red source only when the hand has no red land. From the second land on a black source comes
    // first while we have none (Buried Alive is the only black card we cast), then Carnarium once two lands are kept.
    int  lands = 0, mana = 0;
    bool red = false, black = false;
    const auto lands_to = [&](int want, bool tower)
    {
        while (mana < want)
        {
            const int i = k.Take([&](std::size_t c)
                {
                    const InternedName& name = k.NameOf(c);
                    if (!k.Cards()[c].land) { return false; }
                    if (name == kCarnarium) { return lands > 0; }
                    return name != kReliquary || (tower && (red || (lands == 0 && red_lands == 0)));
                },
                [&](std::size_t c)
                {
                    const InternedName& name = k.NameOf(c);
                    const int need = lands > 0 && !black && !in(no_black, name) ? 10 : 0;
                    if (name == kCarnarium) { return need + (lands >= 2 ? 8 : 0); }
                    return need + static_cast<int>(std::find(single_lands.begin(), single_lands.end(), name) - single_lands.begin());
                });
            if (i < 0) { return; }
            const InternedName& name = k.NameOf(static_cast<std::size_t>(i));
            ++lands;
            mana += name == kCarnarium ? 2 : 1;
            red |= name != kReliquary;
            black |= !in(no_black, name);
        }
    };

    // RECURRING. "For Recurring 2 Krovikan is totally fine if we already have a Squee or such. It is probably better than Master of
    // Death particularly in that case."
    bool cover = false;                                 // a Squee or Master of Death is kept: it goes on top of a Horror
    const auto creature = [&]()
    {
        if (take(kSquee)) { cover = true; return; }
        if (cover && take(kHorror)) { return; }
        if (take(kMaster)) { cover = true; return; }
        take(kHorror);
    };
    // DRAW / DISCARD. Cathartic Reunion first when it can be cast on turn two ("If we have 2 lands that can cast it on turn 2 I would
    // keep it first."): two lands, or one and Sol Ring, one of them red. Carnarium is not one of the two: on turn two it enters
    // tapped and takes the first land back ("If we have one mountain and a bounceland I would keep looting.").
    const bool on_curve = red_lands > 0 && (plain >= 2 || ring);
    const auto small_draw = [&]() { return on_curve ? take(kReunion) || take(kLooting) : take(kLooting) || take(kReunion); };
    const auto whole_hand = [&]() { return take(wheels[0]) || take(wheels[1]) || take(wheels[2]); };

    lands_to(1, false); lands_to(1, true);              // "holding Buried Alive and Reunion with no lands seems pretty weak"
    if (!small_draw()) { whole_hand(); }
    // "Technically Buried Alive takes a recurring spot in the starting hand." Not with four recurring creatures in hand.
    if (recurring >= 4 || !take(kBuried)) { creature(); }
    if (take(kSolRing)) { mana += 2; }
    lands_to(2, false); lands_to(2, true);
    lands_to(3, false);                                 // "We should definitely not prioritize all 4 lands over other effects."
    creature();
    if (!whole_hand()) { small_draw(); }
    lands_to(4, false);
    lands_to(6, true);
    return k.Shed();
}

bool RecursionProvider::BucketBottomOn()
{
    static const bool on = EnvOn("MTG_RECURSION_BUCKET_BOTTOM", true);   // DEFAULT ON: the USER's order, 2027-01-02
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
