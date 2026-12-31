// s10fix-cyc2 (set10 review follow-up, 2026-12-31; logs/duel/s10fix-cyc2.md).
//   item 1: THE END-OF-OPPONENT'S-TURN FETCH RULE (USER 2026-12-31: "we don't search and just simply crack it as late as
//           we can prior to needing the mana. We should only hold beyond the end of the opponents turn if we need the
//           landfall" + "(or I guess if we can't afford to pay the life we may also hold it)" + "A top that we know and
//           care about should also have an exception"): duelprov::EotFetchHoldOf (DuelProviders.h) and its pieces,
//           DecisionProvider::KnownTopWorthHolding (generic default and CycloneProvider). MTG_DUEL_EOT_FETCH_RULE and
//           MTG_FETCH_HOLD_KNOWN_TOP, both DEFAULT ON (USER-ruled).
//   item 2: THE PONDER ONE-SAMPLE HINT: nck::RestsOnOneSample (NcK.h) and CycloneProvider::PonderHintVerdict
//           (MTG_DUEL_PONDER_HINT, DEFAULT OFF; AIEngine::BlindChooseDrawSpell).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/NcK.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void C2Cards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card C2Card(const std::string& name, int number)
{
    C2Cards();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
const CycloneProvider& C2Cyc() { static const CycloneProvider p; return p; }
const GenericProvider& C2Gen() { static const GenericProvider p; return p; }
struct C2Arm
{
    heurarm::Arm saved;
    C2Arm() : saved(heurarm::t_arm) {}
    C2Arm& Set(heurarm::Slot slot, int v) { heurarm::t_arm[static_cast<int>(slot)] = static_cast<std::int8_t>(v); return *this; }
    ~C2Arm() { heurarm::t_arm = saved; }
};
// The end-of-turn state of the side about to untap (player 0): `bf` ours, `opp_bf` theirs, `hand`, and `known_top`
// PLACED on top of a filler library (top first), as a Brainstorm put-back / Ponder keep / tutor places them.
GameState C2State(const DecisionProvider& prov, const std::vector<std::string>& bf, const std::vector<std::string>& hand,
                  const std::vector<std::string>& known_top = {}, const std::vector<std::string>& opp_bf = {}, int life = 18)
{
    C2Cards();
    GameState s;
    s.m_provider = &prov;
    s.active_player_index = 1;    // the opponent's end step
    s.turn_number = 6;
    s.players[0].life = life;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;   // last turn's drop, still counted until our untap
    int num = 100;
    auto put = [&](const std::string& n, int ctl, bool tapped)
    {
        Permanent p;
        p.card = C2Card(n, num++);
        p.controller_index = ctl;
        p.owner_index = ctl;
        p.tapped = tapped;
        s.battlefield.push_back(p);
    };
    for (const std::string& n : bf) { put(n, 0, true); }   // tapped: the view of our turn untaps them
    put("Scalding Tarn", 0, false);
    for (const std::string& n : opp_bf) { put(n, 1, false); }
    for (const std::string& n : hand) { s.players[0].hand.push_back(C2Card(n, num++)); }
    std::vector<Card> lib;
    for (int k = 0; k < 14; ++k) { lib.push_back(C2Card(k % 3 == 0 ? "Mountain" : "Curator of Mysteries", 900 + k)); }
    s.players[0].library.assign(lib.begin(), lib.end());
    for (auto it = known_top.rbegin(); it != known_top.rend(); ++it)
    { s.players[0].library.insert(s.players[0].library.begin(), C2Card(*it, num++)); }
    return s;
}
const std::vector<std::string> kFiveLands = { "Island", "Island", "Mountain", "Steam Vents", "Island" };
}   // namespace

TEST_CASE("s10fix-cyc2 item 1: the rule cracks by default; the hold reasons are named")
{
    const duelprov::OpponentProfile opp;
    const GameState s = C2State(C2Cyc(), kFiveLands, { "Unpredictable Cyclone", "Street Wraith" });
    CHECK(duelprov::EotFetchHoldOf(s, 0, opp, C2Cyc()) == duelprov::kEotCrack);
    CHECK(std::string(duelprov::EotFetchHoldName(duelprov::kEotCrack)) == "crack");
    CHECK(std::string(duelprov::EotFetchHoldName(duelprov::kEotHoldLandfall)) == "landfall");
    CHECK(std::string(duelprov::EotFetchHoldName(duelprov::kEotHoldLife)) == "life");
    CHECK(std::string(duelprov::EotFetchHoldName(duelprov::kEotHoldKnownTop)) == "known-top");
    // The escape lever: no rule (-1), the searched crack-vs-hold.
    C2Arm arm;
    arm.Set(heurarm::DUEL_EOT_FETCH_RULE, 0);
    CHECK(duelprov::EotFetchHoldOf(s, 0, opp, C2Cyc()) == -1);
}

TEST_CASE("s10fix-cyc2 item 1: hold for a landfall payoff (a trigger on the battlefield or in hand, or a landfall spell)")
{
    const duelprov::OpponentProfile opp;
    CHECK_FALSE(duelprov::LandfallPayoffHeld(C2State(C2Gen(), { "Mountain" }, { "Lightning Bolt" }), 0));
    CHECK(duelprov::LandfallPayoffHeld(C2State(C2Gen(), { "Mountain" }, { "Searing Blaze" }), 0));            // landfall_damage
    CHECK(duelprov::LandfallPayoffHeld(C2State(C2Gen(), { "Mountain" }, { "Akoum Hellhound" }), 0));          // a trigger in hand
    CHECK(duelprov::LandfallPayoffHeld(C2State(C2Gen(), { "Mountain", "Akoum Hellhound" }, {}), 0));          // on the battlefield
    // The opponent's landfall card is not ours.
    CHECK_FALSE(duelprov::LandfallPayoffHeld(C2State(C2Gen(), { "Mountain" }, {}, {}, { "Akoum Hellhound" }), 0));
    CHECK(duelprov::EotFetchHoldOf(C2State(C2Gen(), { "Mountain" }, { "Searing Blaze" }), 0, opp, C2Gen())
          == duelprov::kEotHoldLandfall);
}

TEST_CASE("s10fix-cyc2 item 1: hold when the life point is not affordable (narrow: the opponent's visible reach)")
{
    duelprov::OpponentProfile quiet;
    duelprov::OpponentProfile burn;
    burn.pressures_life = true;
    // One Swiftspear (power 1) on their side.
    const std::vector<std::string> spear = { "Monastery Swiftspear" };
    CHECK(duelprov::OpposingBoardReach(C2State(C2Gen(), { "Island" }, {}, {}, spear), 0) == 1);
    CHECK(duelprov::OpposingBoardReach(C2State(C2Gen(), { "Island" }, {}), 0) == 0);
    // Quiet opponent: L - 1 <= reach.
    CHECK(duelprov::FetchLifeUnaffordable(C2State(C2Gen(), { "Island" }, {}, {}, spear, 2), 0, quiet));
    CHECK_FALSE(duelprov::FetchLifeUnaffordable(C2State(C2Gen(), { "Island" }, {}, {}, spear, 3), 0, quiet));
    CHECK_FALSE(duelprov::FetchLifeUnaffordable(C2State(C2Gen(), { "Island" }, {}, {}, {}, 2), 0, quiet));
    // A life-pressure opponent adds one burn spell (3): at 5 vs a Swiftspear the point is held, at 6 it is paid.
    CHECK(duelprov::FetchLifeUnaffordable(C2State(C2Gen(), { "Island" }, {}, {}, spear, 5), 0, burn));
    CHECK_FALSE(duelprov::FetchLifeUnaffordable(C2State(C2Gen(), { "Island" }, {}, {}, spear, 6), 0, burn));
    CHECK(duelprov::FetchLifeUnaffordable(C2State(C2Gen(), { "Island" }, {}, {}, {}, 4), 0, burn));
    CHECK_FALSE(duelprov::FetchLifeUnaffordable(C2State(C2Gen(), { "Island" }, {}, {}, {}, 5), 0, burn));
    CHECK(duelprov::EotFetchHoldOf(C2State(C2Gen(), { "Island" }, {}, {}, spear, 5), 0, burn, C2Gen())
          == duelprov::kEotHoldLife);
    CHECK(duelprov::EotFetchHoldOf(C2State(C2Gen(), { "Island" }, {}, {}, spear, 6), 0, burn, C2Gen())
          == duelprov::kEotCrack);
}

TEST_CASE("s10fix-cyc2 item 1b: the known top -- Cyclone holds a SETUP top it can walk into, cracks a JUNK top")
{
    const duelprov::OpponentProfile opp;
    // set10 S10__MBurn__Cyclone__01 seq 92-94: Brainstorm left Ulamog on top and Emrakul second, Cyclone + Street Wraith in
    // hand, five lands (RR): the go-off is next turn, the Eldrazi is what the walk wants. The shuffle would throw it away.
    const GameState setup = C2State(C2Cyc(), kFiveLands, { "Unpredictable Cyclone", "Street Wraith" },
                                    { "Ulamog, the Ceaseless Hunger", "Emrakul, the Aeons Torn" });
    const std::vector<Card> top = duelprov::KnownLibraryTop(setup, 0);
    REQUIRE(top.size() == 2);
    CHECK(top[0].m_name.str() == "Ulamog, the Ceaseless Hunger");
    CHECK(duelprov::EotFetchHoldOf(setup, 0, opp, C2Cyc()) == duelprov::kEotHoldKnownTop);
    {
        C2Arm arm;   // the exception's own lever
        arm.Set(heurarm::FETCH_HOLD_KNOWN_TOP, 0);
        CHECK(duelprov::EotFetchHoldOf(setup, 0, opp, C2Cyc()) == duelprov::kEotCrack);
    }
    // A JUNK put-back (two surplus lands with five on the battlefield): cracking after Brainstorm is the point.
    const GameState junk = C2State(C2Cyc(), kFiveLands, { "Unpredictable Cyclone", "Street Wraith" }, { "Island", "Island" });
    CHECK(duelprov::EotFetchHoldOf(junk, 0, opp, C2Cyc()) == duelprov::kEotCrack);
    // An Eldrazi on top with no Cyclone anywhere (the walk is far off): not worth the hold.
    const GameState far = C2State(C2Cyc(), kFiveLands, { "Street Wraith" }, { "Emrakul, the Aeons Torn" });
    CHECK(duelprov::EotFetchHoldOf(far, 0, opp, C2Cyc()) == duelprov::kEotCrack);
    // A needed card on top (two lands, Cyclone in hand: a land is needed) is kept.
    const GameState need = C2State(C2Cyc(), { "Island", "Mountain" }, { "Unpredictable Cyclone", "Street Wraith" }, { "Steam Vents" });
    CHECK(duelprov::EotFetchHoldOf(need, 0, opp, C2Cyc()) == duelprov::kEotHoldKnownTop);
    // Nothing known: nothing to protect.
    CHECK(duelprov::KnownLibraryTop(C2State(C2Cyc(), kFiveLands, {}), 0).empty());
}

TEST_CASE("s10fix-cyc2 item 1b: the generic default is the deck's Ponder keep rule; the view is our coming turn")
{
    const duelprov::OpponentProfile opp;
    // A tutored nonland on top (Sterling Grove's enchantment): kept.
    CHECK(duelprov::EotFetchHoldOf(C2State(C2Gen(), { "Forest", "Forest" }, {}, { "Enchanted Evening" }), 0, opp, C2Gen())
          == duelprov::kEotHoldKnownTop);
    // A land on top with two lands out (the generic scry keeps a land only below two): cracked.
    CHECK(duelprov::EotFetchHoldOf(C2State(C2Gen(), { "Forest", "Forest" }, {}, { "Forest" }), 0, opp, C2Gen())
          == duelprov::kEotCrack);
    GameState v;
    const GameState s = C2State(C2Gen(), { "Forest" }, {});
    duelprov::EotNextTurnView(s, 0, v);
    CHECK(v.active_player_index == 0);
    CHECK(v.players[0].lands_played_this_turn == 0);
    for (const Permanent& p : v.battlefield) { if (p.controller_index == 0) { CHECK_FALSE(p.tapped); } }
}

TEST_CASE("s10fix-cyc2 item 2: a preference resting on one sample")
{
    const int mt = 15;
    const int nw = mt + 1;
    // Decisive: four wins against none survives leaving any one sample out.
    CHECK_FALSE(nck::RestsOnOneSample({ 5, 5, 5, 5, nw, nw, nw, nw }, { nw, nw, nw, nw, nw, nw, nw, nw }, mt));
    // One win against none: leaving that sample out ties.
    CHECK(nck::RestsOnOneSample({ 5, nw, nw, nw, nw, nw, nw, nw }, { nw, nw, nw, nw, nw, nw, nw, nw }, mt));
    // Equal wins, one late cell carries the summed win turn (the set10 item-5 shape): rests on it.
    CHECK(nck::RestsOnOneSample({ 6, 7, 7, 7 }, { 6, 7, 7, 8 }, mt));
    // Better by a turn on every sample: decisive.
    CHECK_FALSE(nck::RestsOnOneSample({ 6, 6, 6, 6 }, { 7, 7, 7, 7 }, mt));
    // An exact tie: the weakest evidence.
    CHECK(nck::RestsOnOneSample({ 6, nw, 7 }, { 6, nw, 7 }, mt));
    // Not applicable: one sample, unequal rows, a bounded (unscored) value.
    CHECK_FALSE(nck::RestsOnOneSample({ 5 }, { nw }, mt));
    CHECK_FALSE(nck::RestsOnOneSample({ 5, nw }, { nw }, mt));
    CHECK_FALSE(nck::RestsOnOneSample({ 5, nw }, { nw, -1 }, mt));
}

TEST_CASE("s10fix-cyc2 item 2: the Cyclone Ponder verdict from the expendability model")
{
    auto looked = [](const std::vector<std::string>& n)
    {
        std::vector<Card> out;
        int k = 500;
        for (const std::string& x : n) { out.push_back(C2Card(x, k++)); }
        return out;
    };
    // set10 Cyclone-Merfolk CM01 seq 18-19: two lands out, Island + Watery Grave in hand, Cyclone held -- the look's
    // Island is a needed land: KEEP.
    GameState cm = C2State(C2Cyc(), { "Island", "Steam Vents" },
                           { "Island", "Watery Grave", "Unpredictable Cyclone", "Street Wraith", "Emrakul, the Aeons Torn",
                             "Long-Term Plans" });
    cm.active_player_index = 0;
    CHECK(C2Cyc().PonderHintVerdict(cm, 0, looked({ "Island", "Island", "Ponder" })) == 1);
    // Cyclone-EE G4 seq 36 shape: Cyclone already in hand -- a second Cyclone is dead, Remand below the working tier, the
    // goldfish Deluge dead: every card bottom-bucket, SHUFFLE.
    GameState g4 = C2State(C2Cyc(), { "Island", "Island", "Blood Crypt" },
                           { "Brainstorm", "Brainsurge", "Curator of Mysteries", "Myriad Landscape", "Unpredictable Cyclone" });
    g4.active_player_index = 0;
    CHECK(C2Cyc().PonderHintVerdict(g4, 0, looked({ "Remand", "Unpredictable Cyclone", "Toxic Deluge" })) == 0);
    // A look of selection only, with the lands covered: no verdict (the searched pick stands).
    GameState mid = C2State(C2Cyc(), kFiveLands, { "Unpredictable Cyclone", "Street Wraith" });
    mid.active_player_index = 0;
    CHECK(C2Cyc().PonderHintVerdict(mid, 0, looked({ "Brainstorm", "Ponder", "Brainsurge" })) == -1);
    // The generic default gives no verdict at all (inert for every other deck).
    CHECK(C2Gen().PonderHintVerdict(mid, 0, looked({ "Island" })) == -1);
}
