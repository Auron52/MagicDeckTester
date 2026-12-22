// LIFE DANGER + COLOUR NEED (docs/design/duel-colour-need-life-danger.md): the per-seat life-at-setup settings (goldfish
// "target_life", duel "a_start_life" / "b_start_life"), the life-danger curve (ai/duel/LifeDanger.h), the colour-NEED
// fetch rule (ai/duel/ColourNeed.h, MTG_DUEL_COLOUR_NEED) and its levers' defaults.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/duel/ColourNeed.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/LifeDanger.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace
{
void LoadCardsLd()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
int g_n = 5000;
Card C(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = ++g_n;
    return c;
}
GameState Base(int life = 20)
{
    LoadCardsLd();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 2;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = life;
    s.players[1].life = 20;
    return s;
}
void Lib(GameState& s, const std::string& n, int k = 1) { for (int i = 0; i < k; ++i) { s.players[0].library.push_back(C(n)); } }
void Hand(GameState& s, const std::string& n, int k = 1) { for (int i = 0; i < k; ++i) { s.players[0].hand.push_back(C(n)); } }
void Board(GameState& s, const std::string& n)
{
    Permanent p;
    p.card = C(n);
    p.controller_index = 0;
    s.battlefield.push_back(p);
}
// Unpredictable Cyclone's library after a T2 draw: no Cyclone in hand (the USER's example).
void CycloneLibrary(GameState& s)
{
    Lib(s, "Unpredictable Cyclone", 4);
    Lib(s, "Island", 3);
    Lib(s, "Mountain", 2);
    Lib(s, "Steam Vents", 2);
    Lib(s, "Watery Grave");
    Lib(s, "Blood Crypt");
    Lib(s, "Xander's Lounge");
    Lib(s, "Ponder", 3);
    Lib(s, "Brainstorm", 4);
    Lib(s, "Remand", 4);
    Lib(s, "Emrakul, the Aeons Torn", 4);
    Lib(s, "Street Wraith", 4);
    Lib(s, "Seething Song", 2);
    Lib(s, "Toxic Deluge", 2);
    Lib(s, "Brainsurge", 4);
}
struct CycloneHooks : duelprov::NeedHooks
{
    double ColourNeedImportance(const CardDefinition& d) const override
    { return d.card.m_name.str() == "Unpredictable Cyclone" ? 4.0 : 1.0; }
    int ColourNeedExtraDraws() const override { return 3; }
};
duelprov::LifeDanger Curve(std::vector<int> life, std::vector<double> pp)
{
    duelprov::LifeDanger d;
    d.source = "test";
    d.life = std::move(life);
    d.per_point = std::move(pp);
    return d;
}
using V = std::vector<std::string>;
}  // namespace

TEST_CASE("life at setup: per-seat overrides set CURRENT life only; unset is byte-identical")
{
    LoadCardsLd();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    const gamesetup::Setup saved = gamesetup::t_setup;
    gamesetup::t_setup = gamesetup::Setup{};
    const GameState a = GoldFishRunner::SetupGame(deck, 4242);
    CHECK(a.players[0].life == 20);
    CHECK(a.players[1].life == 20);
    gamesetup::t_setup.opponent_life = 8;   // the goldfish "target_life"
    const GameState b = GoldFishRunner::SetupGame(deck, 4242);
    CHECK(b.players[0].life == 20);
    CHECK(b.players[1].life == 8);
    CHECK(gamesetup::StartingLife() == 20);   // the rules' starting life total is unchanged
    CHECK(b.players[0].hand.size() == a.players[0].hand.size());
    for (std::size_t i = 0; i < a.players[0].hand.size(); ++i)
    { CHECK(b.players[0].hand[i].m_name == a.players[0].hand[i].m_name); }   // the deal is unchanged
    gamesetup::t_setup.self_life = 6;       // a duel side's own seat
    gamesetup::t_setup.opponent_life = 14;  // ...and the other side's
    const GameState c = GoldFishRunner::SetupGame(deck, 4242);
    CHECK(c.players[0].life == 6);
    CHECK(c.players[1].life == 14);
    gamesetup::t_setup.starting_life = 30;  // 2HG: both seats from the starting life, then the seat overrides
    gamesetup::t_setup.self_life = -1;
    gamesetup::t_setup.opponent_life = -1;
    const GameState d = GoldFishRunner::SetupGame(deck, 4242);
    CHECK(d.players[0].life == 30);
    CHECK(d.players[1].life == 30);
    gamesetup::t_setup = saved;
}

TEST_CASE("life danger: interpolation, exact integral, defaults, file round trip")
{
    const duelprov::LifeDanger d = Curve({ 2, 10, 20 }, { 0.10, 0.02, 0.0 });
    CHECK(d.At(20) == doctest::Approx(0.0));
    CHECK(d.At(15) == doctest::Approx(0.01));
    CHECK(d.At(1) == doctest::Approx(0.10));    // flat below the lowest knot
    CHECK(d.At(30) == doctest::Approx(0.0));    // ...and above the highest
    CHECK(d.Cost(20, 18) == doctest::Approx(0.5 * (0.0 + 0.004) * 2));
    CHECK(d.Cost(12, 8) == doctest::Approx(0.5 * (0.016 + 0.02) * 2 + 0.5 * (0.02 + 0.04) * 2));
    CHECK(d.Cost(8, 12) == 0.0);                // never negative
    CHECK(duelprov::DefaultLifeDanger(true).Cost(20, 18) > duelprov::DefaultLifeDanger(false).Cost(20, 18));
    CHECK(duelprov::DefaultLifeDanger(false).Cost(20, 10) == 0.0);   // quiet opponent: life does not matter high up
    CHECK(duelprov::DefaultLifeDanger(false).Cost(4, 2) > 0.0);      // ...except at the extreme
    duelprov::OpponentProfile op;
    op.pressures_life = true;
    CHECK(&duelprov::DangerFor(op) == &duelprov::DefaultLifeDanger(true));
    CHECK(duelprov::LifeDangerPathBeside("decks/X/X.profile.json") == (std::filesystem::path("decks/X") / "X.lifedanger.json").string());
    CHECK(duelprov::LifeDangerPathBeside("decks/X/X.cod").empty());
    const std::filesystem::path f = std::filesystem::temp_directory_path() / "mtg_test_lifedanger.json";
    {
        std::ofstream o(f);
        o << R"({"version":1,"opponent":"Burn","source":"duel","life":[20,10,2],"per_point":[0.01,0.03,-0.5],"fit":{}})";
    }
    const duelprov::LifeDanger* l = duelprov::LoadLifeDanger(f.string());
    REQUIRE(l != nullptr);
    CHECK(l->opponent == "Burn");
    CHECK(l->life == std::vector<int>{ 2, 10, 20 });        // sorted ascending
    CHECK(l->per_point.front() == 0.0);                      // a negative density is clamped to 0
    CHECK(duelprov::LoadLifeDanger(f.string()) == l);        // interned
    CHECK(duelprov::LoadLifeDanger((f.string() + ".missing")) == nullptr);
    op.life_danger = l;
    CHECK(&duelprov::DangerFor(op) == l);
    std::filesystem::remove(f);
}

TEST_CASE("colour need: the levers default OFF")
{
    heurarm::Arm saved = heurarm::t_arm;
    heurarm::t_arm = heurarm::Unset();
    CHECK_FALSE(duelprov::ColourNeedOn());
    CHECK_FALSE(duelprov::LifeLeafOn());
    heurarm::t_arm[heurarm::DUEL_COLOUR_NEED] = 1;
    heurarm::t_arm[heurarm::DUEL_LIFE_LEAF] = 1;
    CHECK(duelprov::ColourNeedOn());
    CHECK(duelprov::LifeLeafOn());
    const bool ll = duelhook::t_land_life;
    const int fm = duelhook::t_fetch_mode;
    duelhook::t_land_life = false;
    CHECK_FALSE(duelprov::ColourNeedLive());   // not a duel side's real decision (goldfish, mulligan)
    duelhook::t_land_life = true;
    duelhook::t_fetch_mode = 3;
    CHECK(duelprov::ColourNeedLive());
    duelhook::t_land_life = ll;
    duelhook::t_fetch_mode = fm;
    heurarm::t_arm = saved;
}

TEST_CASE("colour need: Cyclone takes the red dual for the Cyclone it has not drawn yet (USER Q2 example)")
{
    // Board: Island. Hand: Scalding Tarn (cracking), Mountain, Ponder. No Cyclone in hand: the basic Island covers
    // everything in hand, but {R}{R} for a Cyclone dug into needs a second red source, which only Steam Vents (or
    // Blood Crypt) gives alongside the Mountain.
    GameState s = Base(20);
    CycloneLibrary(s);
    Board(s, "Island");
    Hand(s, "Scalding Tarn");
    Hand(s, "Mountain");
    Hand(s, "Ponder");
    const CycloneHooks hooks;
    const std::vector<std::string> tarn{ "Island", "Mountain" };
    const V cands{ "Island", "Mountain", "Steam Vents", "Xander's Lounge" };
    const duelprov::LifeDanger quiet = Curve({ 2, 6, 7 }, { 0.04, 0.01, 0.0 });
    const duelprov::NeedResult r = duelprov::ColourNeedRank(s, 0, cands, false, quiet, &hooks, &tarn, false);
    REQUIRE(r.ok);
    const auto& vents = r.evals[2];
    const auto& island = r.evals[0];
    CHECK(vents.plan > island.plan);
    CHECK(vents.life_now == 0);   // its untapped mana casts nothing more this turn: valued TAPPED (USER 2b)
    CHECK(vents.free_entry);
    CHECK(r.evals[3].untapped == false);   // a Triome makes no mana this turn
    CHECK(r.evals[3].free_entry);
    V kept = cands;
    duelprov::ColourNeedFetch(s, 0, kept, false, quiet, &hooks, &tarn, false);
    REQUIRE(!kept.empty());
    CHECK((kept.front() == "Steam Vents" || kept.front() == "Xander's Lounge"));   // a red dual leads (life free here)
    CHECK(std::find(kept.begin(), kept.end(), "Island") == kept.end());   // the basic is dropped: NEED > DANGER
}

TEST_CASE("colour need: against steep danger at low life the basic is kept and the 2-life shock is not")
{
    // Same deck, but nothing in the plan needs the dual's second colour: hand Ponder + Brainstorm, library without
    // Cyclones; at 6 life against a burn-like curve the shock's 2 life is not worth its "nice to have" colour.
    GameState s = Base(6);
    Lib(s, "Island", 3);
    Lib(s, "Mountain", 2);
    Lib(s, "Steam Vents", 2);
    Lib(s, "Ponder", 3);
    Lib(s, "Brainstorm", 4);
    Lib(s, "Remand", 4);
    Board(s, "Island");
    Hand(s, "Scalding Tarn");
    Hand(s, "Ponder");
    Hand(s, "Brainstorm");
    const std::vector<std::string> tarn{ "Island", "Mountain" };
    const V cands{ "Steam Vents", "Island" };
    const duelprov::LifeDanger burn = Curve({ 2, 20 }, { 0.08, 0.01 });
    V kept = cands;
    duelprov::ColourNeedFetch(s, 0, kept, false, burn, nullptr, &tarn, false);
    CHECK(kept == V{ "Island" });
    // Order-only (Enchanted Evening's mode): nothing is removed, the basic leads.
    V all = cands;
    duelprov::ColourNeedFetch(s, 0, all, false, burn, nullptr, &tarn, true);
    CHECK(all == V{ "Island", "Steam Vents" });
}

TEST_CASE("colour need: castability now comes first -- a shock that casts a hand spell this turn stays searched")
{
    // Board Island; hand Scalding Tarn + Seething Song ({2}{R}) + Lightning-free: only a red source casts Song. At 6
    // life against the burn-like curve the VALUE leader may be the basic Mountain, but the castability rule keeps the
    // free red source first (Mountain) -- and when no free target casts it, the shock stays.
    GameState s = Base(6);
    Lib(s, "Island", 3);
    Lib(s, "Steam Vents", 2);
    Lib(s, "Ponder", 3);
    Board(s, "Island");
    Hand(s, "Scalding Tarn");
    Hand(s, "Seething Song");
    const std::vector<std::string> tarn{ "Island", "Mountain" };
    const duelprov::LifeDanger burn = Curve({ 2, 20 }, { 0.08, 0.01 });
    V kept{ "Island", "Steam Vents" };   // no Mountain left in the library: only the shock casts Song now
    duelprov::ColourNeedFetch(s, 0, kept, false, burn, nullptr, &tarn, false);
    CHECK(std::find(kept.begin(), kept.end(), "Steam Vents") != kept.end());
}

TEST_CASE("colour need: off our turn every option is free -- one target, the plan's best, then more colours")
{
    GameState s = Base(20);
    CycloneLibrary(s);
    Board(s, "Island");
    Hand(s, "Scalding Tarn");
    Hand(s, "Mountain");
    const CycloneHooks hooks;
    const std::vector<std::string> tarn{ "Island", "Mountain" };
    const duelprov::LifeDanger burn = Curve({ 2, 20 }, { 0.08, 0.01 });
    V kept{ "Island", "Mountain", "Steam Vents", "Xander's Lounge" };
    duelprov::ColourNeedFetch(s, 0, kept, /*off_turn=*/true, burn, &hooks, &tarn, false);
    REQUIRE(kept.size() == 1);
    CHECK((kept.front() == "Xander's Lounge" || kept.front() == "Steam Vents"));   // a tapped dual costs nothing
}

// ---- NEED as a rule visible to the opponent (USER Q5): ColourNeedView ----
namespace
{
void OppBoard(GameState& s, const std::string& n)
{
    Permanent p;
    p.card = C(n);
    p.controller_index = 1;
    p.owner_index = 1;
    s.battlefield.push_back(p);
}
const std::vector<std::pair<std::string, int>> kOppList = {
    { "Island", 8 }, { "Mountain", 6 }, { "Steam Vents", 4 }, { "Seething Song", 4 }, { "Remand", 4 },
    { "Unpredictable Cyclone", 4 }, { "Brainstorm", 4 },
};
double LossOf(const duelprov::NeedViewResult& r, const GameState& s, const std::string& name)
{
    double best = -1.0;
    for (const duelprov::LandLoss& l : r.lands)
    {
        if (s.battlefield[static_cast<std::size_t>(l.perm)].card.m_name.str() == name) { best = std::max(best, l.loss); }
    }
    return best;
}
}  // namespace

TEST_CASE("colour need view: the opponent's lone red source is the land to take; a spare Island is not")
{
    GameState s = Base();
    OppBoard(s, "Island");
    OppBoard(s, "Island");
    OppBoard(s, "Mountain");
    s.players[1].hand.push_back(C("Brainstorm"));
    s.players[1].hand.push_back(C("Island"));
    const auto rm = duelprov::ColourNeedView(s, 1, 0, &kOppList, nullptr, duelprov::LandHate::Remove);
    CHECK(rm.total > 0.0);
    CHECK(rm.coverage > 0.0);
    CHECK(rm.coverage <= rm.total + 1e-9);
    REQUIRE(rm.lands.size() == 3);
    CHECK(LossOf(rm, s, "Mountain") > 0.0);
    CHECK(LossOf(rm, s, "Island") == doctest::Approx(0.0));
    const auto is = duelprov::ColourNeedView(s, 1, 0, &kOppList, nullptr, duelprov::LandHate::Islandize);
    CHECK(LossOf(is, s, "Mountain") > 0.0);
    CHECK(LossOf(is, s, "Island") == doctest::Approx(0.0));   // an Island made an Island loses nothing
    // The importance hook is part of the visible rule: weighting the Cyclone raises the Mountain's loss.
    CycloneHooks h;
    const auto hw = duelprov::ColourNeedView(s, 1, 0, &kOppList, &h, duelprov::LandHate::Remove);
    CHECK(LossOf(hw, s, "Mountain") > LossOf(rm, s, "Mountain"));
}

TEST_CASE("colour need view: the opponent's view reads only public information")
{
    auto view = [](const std::string& hidden, bool make_public)
    {
        GameState s = Base();
        OppBoard(s, "Island");
        OppBoard(s, "Mountain");
        Card c = C(hidden);
        c.m_public_known = make_public;
        s.players[1].hand.push_back(c);
        s.players[1].library.push_back(C("Toxic Deluge"));   // S's library is never read by the opponent's view
        return duelprov::ColourNeedView(s, 1, 0, &kOppList, nullptr, duelprov::LandHate::Remove);
    };
    const auto a = view("Toxic Deluge", false);
    const auto b = view("Island", false);
    CHECK(a.total == doctest::Approx(b.total));
    CHECK(a.coverage == doctest::Approx(b.coverage));
    // A publicly known card in hand is read (weight 1, and it leaves the prior).
    const auto p = view("Toxic Deluge", true);
    CHECK(p.total > a.total);
    CHECK(p.coverage == doctest::Approx(a.coverage));   // no black source: the Deluge is demand it cannot pay
}

TEST_CASE("colour need view: S's own view reads its hand and library")
{
    GameState s = Base();
    Board(s, "Island");
    Board(s, "Mountain");
    Hand(s, "Seething Song");
    Lib(s, "Remand", 4);
    Lib(s, "Island", 4);
    const auto r = duelprov::ColourNeedView(s, 0, 0, nullptr, nullptr, duelprov::LandHate::Remove);
    CHECK(r.total > 1.0 - 1e-9);   // the Seething Song in hand at weight 1, plus the library's Remands
    CHECK(r.coverage == doctest::Approx(r.total));
    CHECK(LossOf(r, s, "Mountain") >= 1.0 - 1e-9);   // the hand's Seething Song needs the only red source
}

TEST_CASE("colour need: life unimportant and no colour short -- Cyclone fetches black for an unseen Deluge (USER 12-22)")
{
    // Board Island + Mountain + Steam Vents: U and RR are covered. No Toxic Deluge in hand; two in the library. Against
    // a quiet opponent at 20 life the black dual leads (and the basic, which adds nothing, is not kept).
    GameState s = Base(20);
    Lib(s, "Unpredictable Cyclone", 4);
    Lib(s, "Toxic Deluge", 2);
    Lib(s, "Island", 3);
    Lib(s, "Mountain", 2);
    Lib(s, "Watery Grave");
    Lib(s, "Steam Vents");
    Lib(s, "Ponder", 3);
    Lib(s, "Brainstorm", 4);
    Lib(s, "Remand", 4);
    Lib(s, "Emrakul, the Aeons Torn", 4);
    Lib(s, "Street Wraith", 4);
    Board(s, "Island");
    Board(s, "Mountain");
    Board(s, "Steam Vents");
    Hand(s, "Scalding Tarn");
    Hand(s, "Ponder");
    const CycloneHooks hooks;
    const std::vector<std::string> tarn{ "Island", "Mountain" };
    const duelprov::LifeDanger quiet = Curve({ 2, 6, 7 }, { 0.04, 0.01, 0.0 });
    V kept{ "Island", "Mountain", "Steam Vents", "Watery Grave" };
    duelprov::ColourNeedFetch(s, 0, kept, false, quiet, &hooks, &tarn, false);
    REQUIRE(!kept.empty());
    CHECK(kept.front() == "Watery Grave");
    CHECK(std::find(kept.begin(), kept.end(), "Island") == kept.end());
}
