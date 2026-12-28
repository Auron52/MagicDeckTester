// set7 duel review, burn group fixes (logs/duel/s7fix-burn.md):
//   item 1 -- the defender's combat-window burn / Lavamancer menu offers a NON-attacking lord that pumps an attacker
//             (Master of the Pearl Trident), and counts a Phantasmal Image copy as killed by any targeting;
//   item 2 -- a fixed-burn pin aimed at our own side carries eval -1 (it loses an exact plan.value tie to not casting);
//   item 4 -- the attacker's Aether Vial ambush model (MTG_DUEL_VIAL_AMBUSH, default off) adds a phantom blocker;
//   item 5 -- the cast record's log-only targets / display text are never folded into the play digest.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/DecisionProviders.h"
#include "ai/DuelDefenderModel.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/MidrangeBurnDuel.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

void S7Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState S7Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 4;
    duel::PrepareDuelState(s);
    return s;
}

Card S7Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int S7Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// The responder's permanent (player 0 of `own`) and its projection in X's state, as the driver builds them.
void S7Ours(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = S7Real(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    { if (pp.perm.card.m_number == kProjBase + number) { X.battlefield.push_back(pp.perm); } }
}

// X's own permanent (player 0 of X's state), a real card with its definition.
void S7TheirsReal(GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = S7Real(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    X.battlefield.push_back(p);
}

void S7TheirsVanilla(GameState& X, const std::string& name, int number, int power, int toughness)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    X.battlefield.push_back(p);
}

std::vector<Option> S7Menu(const GameState& X, const GameState& own, const duelhook::PrioritySite& site)
{
    duelresp::MenuCtx c;
    c.window = site.window;
    c.active = &X;
    c.owner = &own;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

bool S7Has(const std::vector<Option>& m, const std::string& label)
{
    return std::any_of(m.begin(), m.end(), [&](const Option& o) { return o.label == label; });
}

std::string S7Labels(const std::vector<Option>& m)
{
    std::string s;
    for (const Option& o : m) { s += o.label + "; "; }
    return s;
}

// Burn's responder state: an untapped Grim Lavamancer, a Mountain, and three graveyard cards.
void S7Lavamancer(GameState& own, GameState& X)
{
    S7Ours(own, X, "Grim Lavamancer", 5);
    S7Ours(own, X, "Mountain", 20);
    own.players[0].graveyard.push_back(S7Real("Lightning Bolt", 30));
    own.players[0].graveyard.push_back(S7Real("Magma Jet", 31));
    own.players[0].graveyard.push_back(S7Real("Rift Bolt", 32));
}
}  // namespace

TEST_CASE("s7fix burn item 1: after attackers, Lavamancer may kill a lord at home that pumps an attacker")
{
    S7Load();
    GameState own = S7Fresh(), X = S7Fresh();
    S7Lavamancer(own, X);
    // S7__MBurn__Merfolk__01 r4: Master of the Pearl Trident (2/2, cast this turn, at home) pumps the attacking Speakers.
    S7TheirsReal(X, "Master of the Pearl Trident", 1);
    S7TheirsReal(X, "Kumena's Speaker", 2);
    S7TheirsVanilla(X, "Bystander", 3, 2, 2);   // a 2/2 at home that pumps nothing
    const std::vector<int> atk{ S7Find(X, 2) };
    duelhook::PrioritySite site;
    site.window = Window::AfterAttackers;
    site.atk_idx = &atk;
    site.declared_n = 1;
    const std::vector<Option> m = S7Menu(X, own, site);
    INFO(S7Labels(m));
    CHECK(S7Has(m, "Grim Lavamancer -> Master of the Pearl Trident"));
    CHECK_FALSE(S7Has(m, "Grim Lavamancer -> Bystander"));   // the end step still dominates it
    CHECK_FALSE(S7Has(m, "Grim Lavamancer -> face"));        // face only at the end step (unchanged)
    // The same lord with no attacker it pumps (the Speaker stays home): not offered in combat.
    duelhook::PrioritySite none = site;
    const std::vector<int> no_atk;
    none.atk_idx = &no_atk;
    CHECK_FALSE(S7Has(S7Menu(X, own, none), "Grim Lavamancer -> Master of the Pearl Trident"));
}

TEST_CASE("s7fix burn item 1: a Phantasmal Image copy is killed by any targeting, so it is offered at any toughness")
{
    S7Load();
    GameState own = S7Fresh(), X = S7Fresh();
    S7Lavamancer(own, X);
    S7TheirsVanilla(X, "Big Copy", 1, 5, 5);
    X.battlefield.back().copy_printed_name = "Phantasmal Image";
    S7TheirsVanilla(X, "Big Plain", 2, 5, 5);
    const std::vector<int> atk{ S7Find(X, 1), S7Find(X, 2) };
    duelhook::PrioritySite site;
    site.window = Window::AfterAttackers;
    site.atk_idx = &atk;
    site.declared_n = 2;
    const std::vector<Option> m = S7Menu(X, own, site);
    INFO(S7Labels(m));
    CHECK(S7Has(m, "Grim Lavamancer -> Big Copy"));
    CHECK_FALSE(S7Has(m, "Grim Lavamancer -> Big Plain"));   // 2 damage does not kill a 5/5
}

TEST_CASE("s7fix burn item 2: a Searing Blaze pinned at our own side scores eval -1; an opposing pin keeps its value")
{
    S7Load();
    static const MidrangeBurnProvider provider;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.m_provider = &provider;
    auto put = [&](const std::string& name, int id, int who)
    {
        Permanent p;
        p.card = S7Real(name, id);
        p.controller_index = who;
        p.owner_index = who;
        p.entered_this_turn = false;
        s.battlefield.push_back(p);
    };
    put("Monastery Swiftspear", 25, 0);
    put("Mountain", 101, 0);
    put("Mountain", 102, 0);
    s.players[0].hand.push_back(S7Real("Searing Blaze", 53));
    int own_pins = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, false))
    {
        if (a.card_name != "Searing Blaze") { continue; }
        FixedBurnPin pin;
        if (!DecodeFixedBurnPin(a.tutor_target.str(), pin)) { continue; }
        if (pin.first == -1) { ++own_pins; CHECK(a.eval == -1); }
    }
    CHECK(own_pins > 0);   // S7__Cyclone__MBurn__02 seq 40's `@burn/-1/25/0` is still offered (searched), at -1
    put("Priest of Titania", 43, 1);
    int opp_pins = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, false))
    {
        if (a.card_name != "Searing Blaze") { continue; }
        FixedBurnPin pin;
        if (!DecodeFixedBurnPin(a.tutor_target.str(), pin)) { continue; }
        if (pin.first == 0) { ++opp_pins; CHECK(a.eval > 0); }
    }
    CHECK(opp_pins > 0);
}

TEST_CASE("s7fix burn item 4: an untapped Aether Vial on 2 adds the defender's best 2-drop as a phantom blocker")
{
    S7Load();
    duelprov::OpponentProfile opp;
    opp.decklist = { { "Kumena's Speaker", 4 }, { "Lord of Atlantis", 4 }, { "Phantasmal Image", 2 }, { "Island", 10 } };
    static const MidrangeBurnDuel held(opp);   // Burn's duel provider, holding Merfolk's list as its OpponentProfile
    GameState s = S7Fresh();
    s.m_provider = &held;
    s.active_player_index = 0;
    Permanent lav;
    lav.card = S7Real("Grim Lavamancer", 16);
    lav.controller_index = 0;
    lav.owner_index = 0;
    s.battlefield.push_back(lav);
    Permanent vial;
    vial.card = S7Real("Aether Vial", 4);
    vial.card.m_name = "Aether Vial (opp)";
    vial.card.RehashName();
    vial.card.m_number = kProjBase + 4;
    vial.def_absent = true;
    vial.controller_index = 1;
    vial.owner_index = 1;
    vial.charge_counters = 2;
    s.battlefield.push_back(vial);
    const int li = S7Find(s, 16);
    CHECK(ctrlblock::RuleKills(s, { li }).empty());   // the board alone: nothing can block the 1/1
    GameState g = s;
    REQUIRE(dueldef::AddVialAmbushBlockers(g, 1));
    const int pi = S7Find(g, GameState::kDuelProjectionBase + 95000);
    REQUIRE(pi >= 0);
    const Permanent& ph = g.battlefield[static_cast<std::size_t>(pi)];
    CHECK(ph.controller_index == 1);
    CHECK_FALSE(ph.tapped);
    CHECK(ph.card.m_name.str() == "Lord of Atlantis (opp)");   // the best 2-drop: 2/2 beats the 0/0 Image
    CHECK(ph.card.m_power.value_or(0) == 2);
    CHECK(ph.card.m_toughness.value_or(0) == 2);
    CHECK(ctrlblock::RuleKills(g, { S7Find(g, 16) }) == std::vector<int>{ 16 });   // it kills the Lavamancer and lives
    // A tapped Vial, or one at a level the list has no creature for, adds nothing.
    GameState t = s;
    t.battlefield[static_cast<std::size_t>(S7Find(t, kProjBase + 4))].tapped = true;
    CHECK_FALSE(dueldef::AddVialAmbushBlockers(t, 1));
    GameState u = s;
    u.battlefield[static_cast<std::size_t>(S7Find(u, kProjBase + 4))].charge_counters = 5;
    CHECK_FALSE(dueldef::AddVialAmbushBlockers(u, 1));
    // Never outside a duel side's state.
    GameState w = s;
    w.duel_hex_search = false;
    CHECK_FALSE(dueldef::AddVialAmbushBlockers(w, 1));
}

TEST_CASE("s7fix burn item 5: a cast record's log-only targets and display text never move the play digest")
{
    GameLogger a(false), b(false);
    a.StartPhase(3, "MAIN_1");
    b.StartPhase(3, "MAIN_1");
    a.LogCastSpell(22, "Lightning Bolt", "{R}", -1, {});
    GameLogger::TargetDesc t;
    t.kind = "permanent";
    t.who = "opponent";
    t.card_num = kProjBase + 34;
    t.card_name = "Llanowar Elves (opp)";
    const std::vector<GameLogger::TargetDesc> extra{ t };
    const std::string shown = "sacrifice two Mountains";
    b.LogCastSpell(22, "Lightning Bolt", "{R}", -1, {}, &extra, &shown);
    CHECK(a.Digest() == b.Digest());
    const std::string j = b.LastActionJson();
    CHECK(j.find("Llanowar Elves (opp)") != std::string::npos);
    CHECK(j.find("sacrifice two Mountains") != std::string::npos);
    CHECK(a.LastActionJson().find("\"{R}\"") != std::string::npos);
}
