// 8 RACK STAGE 2 (docs/design/duel-stage2-8rack.md): the duel pieces coded at stage 1 -> 2.
//   B1 Ensnaring Bridge's hand count in the OTHER side's state (ZoneSendsOwnOf, MTG_DUEL_BRIDGE_HAND_COUNT, default off).
//   B2 The Rack / Shrieking Affliction read the other side's hand count (ZoneReadsOf, under MTG_DUEL_HIDDEN_HAND).
//   B3 Wrench Mind's "unless an artifact" alternative reaches the real owner (MTG_DUEL_OWNER_ART_ALT, default off).
//   A1 The duel hidden-hand pick over K samples: nck::RankSumCost (MTG_DUEL_PICK_K, default on).
//   A2 The real hand drops cards the owner took out of it this turn (MTG_DUEL_REAL_HAND_REFRESH, default on).
//   A3-sync The owner's own discard choice on its real hand (oppdiscard::OwnerSyncedDiscard, MTG_DUEL_OWNER_SYNC, on).
//   P1 The per-opponent pick ORDER (eightrack::OrderPicksByTable; MTG_8RACK_PICK_ORDER, default off) and the lock pieces.
// Every lever here defaults OFF, so the tests check (a) the default-off identity and (b) the pure mechanism the lever uses.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/NcK.h"
#include "ai/duel/EightRackDuel.h"
#include "cards/CardDatabase.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDiscard.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <limits>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
void S2Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& S2Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card S2Card(const std::string& name, int number)
{
    Card c = S2Def(name).card;
    c.m_number = number;
    return c;
}
void S2Put(GameState& s, const std::string& name, int number, int ctrl)
{
    Permanent p;
    p.card = S2Card(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    s.battlefield.push_back(p);
}
GameState S2Base()
{
    S2Load();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.game_seed = 4242;
    return s;
}
std::multiset<std::string> Bag(const std::vector<std::string>& v) { return { v.begin(), v.end() }; }
}  // namespace

// ---- B2 ---------------------------------------------------------------------------------------------------------------
TEST_CASE("8RACK S2 B2: The Rack and Shrieking Affliction read the other side's hand (count); Bridge reads none of it")
{
    S2Load();
    const bool hh = oppdiscard::DuelHiddenHandOn();   // DEFAULT ON
    CHECK(((duel::ZoneReadsOf(S2Def("The Rack")) & duel::kZoneHand) != 0) == hh);
    CHECK(((duel::ZoneReadsOf(S2Def("Shrieking Affliction")) & duel::kZoneHand) != 0) == hh);
    // Bridge reads its OWN controller's hand, never the opponent's: not a reader.
    CHECK((duel::ZoneReadsOf(S2Def("Ensnaring Bridge")) & duel::kZoneHand) == 0);
    // A card with neither param is untouched (no other list moves).
    CHECK((duel::ZoneReadsOf(S2Def("Pack Rat")) & duel::kZoneHand) == 0);
    CHECK((duel::ZoneReadsOf(S2Def("Swamp")) & duel::kZoneHand) == 0);
}

// ---- B1 ---------------------------------------------------------------------------------------------------------------
TEST_CASE("8RACK S2 B1: the Bridge owner's send stamp follows the lever; every other card sends nothing")
{
    S2Load();
    const bool on = duel::BridgeHandCountOn();   // DEFAULT OFF
    CHECK(((duel::ZoneSendsOwnOf(S2Def("Ensnaring Bridge")) & duel::kZoneHand) != 0) == on);
    CHECK(duel::ZoneSendsOwnOf(S2Def("The Rack")) == 0);
    CHECK(duel::ZoneSendsOwnOf(S2Def("Thoughtseize")) == 0);
    // ArmCrossSide over an opposing list with no hand reader: this side's stamp gets the hand bit only through its OWN
    // Bridge, and only with the lever on (off: byte-identical to the pre-change arm).
    GameState s = S2Base();
    for (int k = 0; k < 4; ++k) { s.players[0].library.push_back(S2Card("Ensnaring Bridge", 100 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(S2Card("Swamp", 200 + k)); }
    const std::vector<Card> stompy = { S2Card("Llanowar Elves", 1), S2Card("Forest", 2), S2Card("Natural Order", 3) };
    duel::ArmCrossSide(s, stompy);
    CHECK(((s.duel_send_zones & duel::kZoneHand) != 0) == on);
    CHECK(static_cast<bool>(s.deck_has_attack_statics));   // GameState default (the own-list stamp is StampDeckTraits')
}

TEST_CASE("8RACK S2 B1: the mechanism -- an opposing Bridge's cap is the hand players[1] holds in that state")
{
    // The OTHER side's state: our Bridge is a projection controlled by players[1]. Without the zone view that hand is
    // empty and the cap reads 0 (the defect: a 2-power attacker refused while the Bridge's controller holds 2 cards);
    // with the count delivered (two hidden cards), the same attacker is legal and a 3-power one still is not.
    GameState s = S2Base();
    S2Put(s, "Ensnaring Bridge", duel::kProjBase + 30, 1);
    S2Put(s, "Llanowar Elves", 40, 0);
    s.battlefield.back().card.m_power = 2;
    s.battlefield.back().card.m_toughness = 2;
    S2Put(s, "Llanowar Elves", 41, 0);
    s.battlefield.back().card.m_power = 3;
    s.battlefield.back().card.m_toughness = 3;
    CHECK(BridgeForbidsAttack(s, s.battlefield[1]));   // hand 0 as seen without the zone view: refused (wrongly)
    s.players[1].hand.push_back(S2Card("Swamp", duel::kProjBase + 50));
    s.players[1].hand.push_back(S2Card("The Rack", duel::kProjBase + 51));
    CHECK_FALSE(BridgeForbidsAttack(s, s.battlefield[1]));   // 2 <= 2: legal
    CHECK(BridgeForbidsAttack(s, s.battlefield[2]));         // 3 > 2: refused
    // FillZoneView of a stamped owner carries the exact count (the owner side of the fix).
    GameState owner = S2Base();
    owner.duel_send_zones = duel::kZoneHand;
    owner.players[0].hand = { S2Card("Swamp", 60), S2Card("Thoughtseize", 61) };
    for (int k = 0; k < 6; ++k) { owner.players[0].library.push_back(S2Card("Swamp", 70 + k)); }
    duel::PublicView v;
    duel::FillZoneView(owner, v);
    CHECK(v.has_zones);
    CHECK(v.hand_n == 2);
    CHECK(v.hand.size() == 2);
}

// ---- B3 ---------------------------------------------------------------------------------------------------------------
TEST_CASE("8RACK S2 B3: an owner-choice record with the artifact alternative crosses as DiscardOwner number 1")
{
    S2Load();
    // DiffZones reads the recorded ops (GameState::duel_zone_ops, kind 2 = owner choice).
    GameState s = S2Base();
    s.duel_zone_ops.push_back(static_cast<std::int32_t>((2 << 16) | (2 | oppdiscard::kOwnerDiscardArtAlt)));
    s.duel_zone_ops.push_back(static_cast<std::int32_t>((2 << 16) | 1));
    std::vector<duel::Msg> out;
    duel::DiffZones(s, duel::Given{}, out, nullptr);
    REQUIRE(out.size() == 2);
    CHECK(out[0].kind == duel::MsgKind::DiscardOwner);
    CHECK(out[0].number == 1);
    CHECK(out[0].amount == 2);
    CHECK(out[1].number == 0);   // a plain record (every record while the lever is off) is unchanged
    CHECK(out[1].amount == 1);
}

TEST_CASE("8RACK S2 B3: the owner applies the alternative -- one artifact when it holds one, else N cards")
{
    S2Load();
    GameState s = S2Base();   // the OWNER's own state (it is the active player applying the other side's message)
    s.players[0].hand = { S2Card("Lightning Bolt", 10), S2Card("Sol Ring", 11), S2Card("Mountain", 12) };
    duel::Msg m{ duel::MsgKind::DiscardOwner, 1, 2, "" };
    CHECK(duel::ApplyZoneMsg(s, m, nullptr));
    CHECK(s.players[0].hand.size() == 2);
    const bool ring_left = std::any_of(s.players[0].hand.begin(), s.players[0].hand.end(),
                                       [](const Card& c) { return c.m_name.str() == "Sol Ring"; });
    CHECK_FALSE(ring_left);
    // No artifact in hand: the alternative is not available, so N = 2 cards go.
    GameState t = S2Base();
    t.players[0].hand = { S2Card("Lightning Bolt", 10), S2Card("Mountain", 12), S2Card("Rift Bolt", 13) };
    CHECK(duel::ApplyZoneMsg(t, m, nullptr));
    CHECK(t.players[0].hand.size() == 1);
}

// ---- P1: the pick order and the lock pieces ---------------------------------------------------------------------------
TEST_CASE("8RACK S2 P1: every pick-table name is a real card, no table repeats a name")
{
    S2Load();
    for (int t = 0; !eightrack::PickTable(t).empty(); ++t)
    {
        const std::vector<std::string>& tab = eightrack::PickTable(t);
        std::set<std::string> seen;
        for (const std::string& n : tab)
        {
            CHECK_MESSAGE(CardDatabase::Instance().Lookup(n) != nullptr, "table ", t, ": not in cards.json: ", n);
            CHECK_MESSAGE(seen.insert(n).second, "table ", t, " repeats ", n);
        }
    }
    CHECK(eightrack::PickTable(8).size() == 15);   // White Knights (the ninth table)
    CHECK(eightrack::PickTable(9).empty());
}

TEST_CASE("8RACK S2 P1: the order follows the opponent list's table; it never adds or removes a name")
{
    GameState s = S2Base();
    for (int k = 0; k < 3; ++k) { S2Put(s, "Island", 300 + k, 1); }
    const std::vector<std::pair<std::string, int>> cyclone = {
        { "Unpredictable Cyclone", 4 }, { "Emrakul, the Aeons Torn", 4 }, { "Ponder", 4 }, { "Remand", 4 }, { "Island", 5 } };
    std::vector<std::string> names = { "Emrakul, the Aeons Torn", "Ponder", "Unpredictable Cyclone", "Remand", "Mystery Card" };
    const std::multiset<std::string> before = Bag(names);
    CHECK(eightrack::OrderPicksByTable(s, 1, cyclone, names) == 3);
    CHECK(Bag(names) == before);
    const std::vector<std::string> want = { "Unpredictable Cyclone", "Remand", "Ponder", "Emrakul, the Aeons Torn",
                                            "Mystery Card" };
    CHECK(names == want);
}

TEST_CASE("8RACK S2 P1: exceptions E2 (early Vial), E3 (Price of Progress vs our nonbasics), E4 (early Delver)")
{
    const std::vector<std::pair<std::string, int>> merfolk = {
        { "Lord of Atlantis", 4 }, { "Aether Vial", 4 }, { "Master of the Pearl Trident", 4 }, { "Sink into Stupor", 2 } };
    GameState early = S2Base();
    S2Put(early, "Island", 300, 1);   // the target controls one land
    std::vector<std::string> a = { "Lord of Atlantis", "Aether Vial", "Master of the Pearl Trident" };
    eightrack::OrderPicksByTable(early, 1, merfolk, a);
    CHECK(a.front() == "Aether Vial");
    GameState late = early;
    S2Put(late, "Island", 301, 1);    // two lands: the table order again (lords first)
    std::vector<std::string> b = { "Lord of Atlantis", "Aether Vial", "Master of the Pearl Trident" };
    eightrack::OrderPicksByTable(late, 1, merfolk, b);
    CHECK(b == std::vector<std::string>{ "Master of the Pearl Trident", "Lord of Atlantis", "Aether Vial" });

    const std::vector<std::pair<std::string, int>> mburn = {
        { "Lightning Bolt", 4 }, { "Price of Progress", 2 }, { "Fireblast", 2 }, { "Grim Lavamancer", 1 },
        { "Chandra, Torch of Defiance", 3 } };
    GameState nb = S2Base();
    S2Put(nb, "Mountain", 400, 1);
    S2Put(nb, "Mountain", 401, 1);
    std::vector<std::string> c = { "Lightning Bolt", "Price of Progress", "Fireblast", "Grim Lavamancer",
                                   "Chandra, Torch of Defiance" };
    eightrack::OrderPicksByTable(nb, 1, mburn, c);
    // No nonbasics of ours: the table order (Lavamancer, Chandra, Fireblast, Bolt, Price of Progress).
    CHECK(c == std::vector<std::string>{ "Grim Lavamancer", "Chandra, Torch of Defiance", "Fireblast", "Lightning Bolt",
                                         "Price of Progress" });
    S2Put(nb, "Mutavault", 500, 0);
    S2Put(nb, "Urborg, Tomb of Yawgmoth", 501, 0);
    std::vector<std::string> d = c;
    eightrack::OrderPicksByTable(nb, 1, mburn, d);
    CHECK(d[2] == "Price of Progress");

    const std::vector<std::pair<std::string, int>> delver = {
        { "Delver of Secrets", 4 }, { "Counterspell", 4 }, { "Cryptic Command", 4 }, { "Island", 20 } };
    std::vector<std::string> e = { "Counterspell", "Delver of Secrets", "Cryptic Command" };
    eightrack::OrderPicksByTable(early, 1, delver, e);
    CHECK(e.front() == "Delver of Secrets");
    std::vector<std::string> f = { "Counterspell", "Delver of Secrets", "Cryptic Command" };
    eightrack::OrderPicksByTable(late, 1, delver, f);
    CHECK(f == std::vector<std::string>{ "Cryptic Command", "Counterspell", "Delver of Secrets" });
}

TEST_CASE("8RACK S2 P1: the lock pieces are Ensnaring Bridge, The Rack and Shrieking Affliction")
{
    CHECK(eightrack::IsEightRackLockPiece("Ensnaring Bridge"));
    CHECK(eightrack::IsEightRackLockPiece("The Rack"));
    CHECK(eightrack::IsEightRackLockPiece("Shrieking Affliction"));
    CHECK_FALSE(eightrack::IsEightRackLockPiece("Liliana of the Veil"));
    CHECK_FALSE(eightrack::IsEightRackLockPiece("Pack Rat"));
}

// ---- A2 ---------------------------------------------------------------------------------------------------------------
namespace
{
std::vector<int> S2Nums(const std::vector<Card>& v)
{
    std::vector<int> n;
    for (const Card& c : v) { n.push_back(c.m_number); }
    std::sort(n.begin(), n.end());
    return n;
}
}  // namespace

TEST_CASE("8RACK S2 A2: cards the owner took out of its hand this turn (public zones) leave the real copy")
{
    GameState s = S2Base();
    const int P = duel::kProjBase;
    std::vector<Card> real = { S2Card("Lord of Atlantis", P + 5), S2Card("Silvergill Adept", P + 6),
                               S2Card("Counterspell", P + 7), S2Card("Brainstorm", P + 8), S2Card("Force of Vigor", P + 9) };
    S2Put(s, "Lord of Atlantis", P + 5, 1);                          // put in by Aether Vial in response
    s.players[1].graveyard.push_back(S2Card("Counterspell", P + 7));   // a counter cast from hand (resolved)
    StackEntry bs;
    bs.type = StackEntry::EntryType::Spell;
    bs.source = S2Card("Brainstorm", P + 8);                           // a response still on the stack
    bs.controller_index = 1;
    s.stack.push_back(bs);
    s.exile.push_back(S2Card("Force of Vigor", P + 9));                // pitched to a Force
    StackEntry cp = bs;                                                // a COPY carrying a hand card's number: not a departure
    cp.source = S2Card("Silvergill Adept", P + 6);
    cp.is_copy = true;
    s.stack.push_back(cp);
    CHECK(duel::PruneDepartedRealHand(s, real) == 4);
    CHECK(S2Nums(real) == std::vector<int>{ P + 6 });
    CHECK(duel::PruneDepartedRealHand(s, real) == 0);                 // idempotent
}

TEST_CASE("8RACK S2 A2: the real-hand scope installs the refreshed hand (no duplicate of a card already on the battlefield)")
{
    GameState s = S2Base();
    const int P = duel::kProjBase;
    s.duel_send_zones = static_cast<std::uint8_t>(s.duel_send_zones | duel::kZoneRecvHand);
    S2Put(s, "Lord of Atlantis", P + 5, 1);                            // Vialed in during this turn
    s.players[1].hand = { S2Card("Island", P + 20) };                  // our sample: hand_n is 1 now
    s.players[1].library.push_back(S2Card("Silvergill Adept", P + 6));
    s.players[1].library.push_back(S2Card("Island", P + 21));
    std::vector<Card> real = { S2Card("Lord of Atlantis", P + 5), S2Card("Silvergill Adept", P + 6) };   // turn-start copy
    duel::t_opp_real_hand = &real;
    g_duel_life_real = &s;
    {
        duel::RealHandScope sc(s, /*revealed=*/true);
        REQUIRE(sc.Active());
        if (duel::RealHandRefreshOn())
        {
            CHECK(S2Nums(s.players[1].hand) == std::vector<int>{ P + 6 });
            CHECK(S2Nums(real) == std::vector<int>{ P + 6 });
            std::vector<Card> lib;
            for (std::size_t i = 0; i < s.players[1].library.size(); ++i) { lib.push_back(s.players[1].library.RawAt(i)); }
            CHECK(S2Nums(lib) == std::vector<int>{ P + 20, P + 21 });   // the hidden multiset is intact
        }
        else
        {
            CHECK(s.players[1].hand.size() == 2);                      // the defect: the Lord is "in hand" twice over
        }
    }
    g_duel_life_real = nullptr;
    duel::t_opp_real_hand = nullptr;
}

// ---- A3-sync ----------------------------------------------------------------------------------------------------------
TEST_CASE("8RACK S2 A3-sync: an owner-choice discard at the real resolution discards the OWNER's pick from its REAL hand")
{
    GameState s = S2Base();
    const int P = duel::kProjBase;
    s.duel_send_zones = static_cast<std::uint8_t>(s.duel_send_zones | duel::kZoneRecvHand);
    // Our sample of the opponent's 3-card hand: three Islands. Its real hand: Sol Ring, Lord of Atlantis, Silvergill.
    s.players[1].hand = { S2Card("Island", P + 20), S2Card("Island", P + 21), S2Card("Island", P + 22) };
    for (const auto& [nm, num] : std::vector<std::pair<std::string, int>>{
             { "Sol Ring", P + 5 }, { "Lord of Atlantis", P + 6 }, { "Silvergill Adept", P + 7 }, { "Island", P + 23 } })
    { s.players[1].library.push_back(S2Card(nm, num)); }
    std::vector<Card> real = { S2Card("Sol Ring", P + 5), S2Card("Lord of Atlantis", P + 6), S2Card("Silvergill Adept", P + 7) };
    const std::vector<int> real_nums = { P + 5, P + 6, P + 7 };
    duel::t_opp_real_hand = &real;
    g_duel_life_real = &s;
    const oppdiscard::OwnerPolicy pol{};   // the generic policy (no provider: DefaultProvider), as an engine owner's
    oppdiscard::t_owner_policy = &pol;

    // Raven's Crime (one card, the owner chooses).
    GameState a = s;
    g_duel_life_real = &a;
    const int n1 = oppdiscard::OwnerChoiceDiscard(a, 0, 1, 1, /*unless_artifact=*/false, std::string(), "Raven's Crime");
    if (oppdiscard::OwnerSyncOn())
    {
        REQUIRE(n1 == 1);
        REQUIRE(a.players[1].graveyard.size() == 1);
        const int gone = a.players[1].graveyard[0].m_number;
        CHECK(std::find(real_nums.begin(), real_nums.end(), gone) != real_nums.end());   // a REAL card, not a sampled Island
        REQUIRE(a.duel_zone_ops.size() == 1);
        CHECK(a.duel_zone_ops[0] == ((1 << 16) | (gone - P)));          // an exact Discard op, never DiscardOwner (kind 2)
        CHECK(real.size() == 2);                                         // the real copy shed it too
        CHECK(a.players[1].hand.size() == 2);                            // the rest: hidden again (a fresh sample)
    }
    real = { S2Card("Sol Ring", P + 5), S2Card("Lord of Atlantis", P + 6), S2Card("Silvergill Adept", P + 7) };

    // Wrench Mind (two cards unless one artifact): with the alternative on, the owner discards Sol Ring alone.
    GameState b = s;
    g_duel_life_real = &b;
    const int n2 = oppdiscard::OwnerChoiceDiscard(b, 0, 1, 2, /*unless_artifact=*/true, std::string(), "Wrench Mind");
    if (oppdiscard::OwnerSyncOn())
    {
        if (oppdiscard::OwnerArtAltOn())
        {
            CHECK(n2 == 1);
            REQUIRE(b.players[1].graveyard.size() == 1);
            CHECK(b.players[1].graveyard[0].m_number == P + 5);
        }
        else
        {
            CHECK(n2 == 2);
            for (const Card& c : b.players[1].graveyard)
            { CHECK(std::find(real_nums.begin(), real_nums.end(), c.m_number) != real_nums.end()); }
        }
    }

    // No policy installed (a human owner, the process split): the model route on the sample, as before.
    real = { S2Card("Sol Ring", P + 5), S2Card("Lord of Atlantis", P + 6), S2Card("Silvergill Adept", P + 7) };
    oppdiscard::t_owner_policy = nullptr;
    GameState c = s;
    g_duel_life_real = &c;
    CHECK(oppdiscard::OwnerChoiceDiscard(c, 0, 1, 1, false, std::string(), "Raven's Crime") == 1);
    REQUIRE(c.players[1].graveyard.size() == 1);
    CHECK(c.players[1].graveyard[0].m_name.str() == "Island");          // the model's pick from the sample
    CHECK(real.size() == 3);                                             // the real copy is untouched

    g_duel_life_real = nullptr;
    duel::t_opp_real_hand = nullptr;
}

// ---- A1 ---------------------------------------------------------------------------------------------------------------
TEST_CASE("8RACK S2 A1: the K-sample no-win tie-break is a rank sum over every sample (one sample = the old rank)")
{
    constexpr long long kMin = std::numeric_limits<long long>::min();
    constexpr long long kMax = std::numeric_limits<long long>::max();
    // One sample: exactly the single-sample rule's rank (count of strictly better tie-breaks).
    CHECK(nck::RankSumCost({ { 7 }, { 3 }, { 7 }, { 9 } }) == std::vector<int>{ 1, 0, 1, 3 });
    // Three samples, sentinels included (a won sample: min; a death: max). Option 0 is best on sample 0 only; option 1 is
    // second everywhere; option 2 dies on sample 2. Sum of ranks: 0 -> 0+2+1 = 3, 1 -> 1+1+0 = 2, 2 -> 2+0+2 = 4.
    const std::vector<std::vector<long long>> tb = { { 1, 9, 5 }, { 2, 4, 3 }, { 3, kMin, kMax } };
    CHECK(nck::RankSumCost(tb) == std::vector<int>{ 3, 2, 4 });
    CHECK(nck::RankSumCost({}).empty());
}
