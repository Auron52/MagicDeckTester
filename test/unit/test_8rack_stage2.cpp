// 8 RACK STAGE 2 (docs/design/duel-stage2-8rack.md): the duel pieces coded at stage 1 -> 2.
//   B1 Ensnaring Bridge's hand count in the OTHER side's state (ZoneSendsOwnOf, MTG_DUEL_BRIDGE_HAND_COUNT, default off).
//   B2 The Rack / Shrieking Affliction read the other side's hand count (ZoneReadsOf, under MTG_DUEL_HIDDEN_HAND).
//   B3 Wrench Mind's "unless an artifact" alternative reaches the real owner (MTG_DUEL_OWNER_ART_ALT, default off).
//   P1 The per-opponent pick ORDER (eightrack::OrderPicksByTable; MTG_8RACK_PICK_ORDER, default off) and the lock pieces.
// Every lever here defaults OFF, so the tests check (a) the default-off identity and (b) the pure mechanism the lever uses.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/duel/EightRackDuel.h"
#include "cards/CardDatabase.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDiscard.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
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
