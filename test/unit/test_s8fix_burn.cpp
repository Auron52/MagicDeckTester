// set8 duel review, burn group fixes (logs/duel/s8fix-burn.md):
//   item 1a -- Price of Progress's cast value is the NET swing: twice the opponent's nonbasics minus twice OURS (it hits
//              each player), so a PoP into zero opposing nonbasics no longer beats "do nothing more" on a value tie;
//   item 1b -- the idle pass SolveWithLookahead appends beside other plans carries value 0 (the enumerated cast-nothing
//              plan's), not the -1 "nothing castable" sentinel, so a plan valued -1 on purpose (an own-side burn pin)
//              loses the exact tie to it;
//   item 2  -- the after-attackers burn menu offers EVERY attacker the burn kills (two Opalescence-animated 3/3s both
//              attacking: both are Bolt targets) and no creature at home; the set8 "Bolt -> Oblivion Ring" window was this
//              menu with O-Ring ATTACKING (the replay's DECLARE_ATTACK step was written after the window; DuelRunner.cpp
//              RecordDeclaredAttackers now writes it first -- log only, no unit seam).
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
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

void S8Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card S8Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

void S8Land(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = S8Real(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
}

GameState S8Duel()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}

int S8Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// The responder's permanent (player 0 of `own`) and its projection in X's state, as the driver builds them.
void S8Ours(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = S8Real(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    { if (pp.perm.card.m_number == kProjBase + number) { X.battlefield.push_back(pp.perm); } }
}

// X's creature (player 0 of X's state): a vanilla stand-in for an Opalescence-animated enchantment of MV 3.
void S8TheirsAnimated(GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = 3;
    p.card.m_toughness = 3;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    X.battlefield.push_back(p);
}

std::vector<Option> S8Menu(const GameState& X, const GameState& own, const duelhook::PrioritySite& site)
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

bool S8Has(const std::vector<Option>& m, const std::string& label)
{
    return std::any_of(m.begin(), m.end(), [&](const Option& o) { return o.label == label; });
}

std::string S8Labels(const std::vector<Option>& m)
{
    std::string s;
    for (const Option& o : m) { s += o.label + "; "; }
    return s;
}
}  // namespace

TEST_CASE("s8fix burn item 1a: Price of Progress is valued at its NET swing (it hits each player)")
{
    S8Load();
    const std::vector<std::string> pop{ "Price of Progress" };
    SUBCASE("zero opposing nonbasics, our Fiery Islet: 0 to them, 2 to us -> negative (S8__EE__MBurn__02 seq 25)")
    {
        GameState s;
        s.active_player_index = 0;
        S8Land(s, "Fiery Islet", 1, 0);
        S8Land(s, "Mountain", 2, 0);
        S8Land(s, "Forest", 3, 1);
        CHECK(TurnSolver::PlanBaselineEval(s, pop) == -200);
    }
    SUBCASE("three opposing Temple Gardens against our one Islet: 6 - 2 -> +400")
    {
        GameState s;
        s.active_player_index = 0;
        S8Land(s, "Fiery Islet", 1, 0);
        for (int n = 10; n < 13; ++n) { S8Land(s, "Temple Garden", n, 1); }
        CHECK(TurnSolver::PlanBaselineEval(s, pop) == 400);
    }
    SUBCASE("no nonbasic on our side: the opponent's half alone, as before")
    {
        GameState s;
        s.active_player_index = 0;
        S8Land(s, "Mountain", 1, 0);
        S8Land(s, "Temple Garden", 10, 1);
        CHECK(TurnSolver::PlanBaselineEval(s, pop) == 200);
    }
    SUBCASE("a targeted burn spell is untouched (Lightning Bolt: 3 x 100 whatever our lands)")
    {
        GameState s;
        s.active_player_index = 0;
        S8Land(s, "Fiery Islet", 1, 0);
        CHECK(TurnSolver::PlanBaselineEval(s, std::vector<std::string>{ "Lightning Bolt" }) == 300);
    }
}

TEST_CASE("s8fix burn item 1b: the appended idle pass carries value 0, so a -1 own-side plan loses the tie to it")
{
    S8Load();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    // One post-combat plan valued -1 on purpose (the s7fix own-side burn pin): no plan is "do nothing more", so the
    // pass is appended.
    TurnSolver::Plan own_pin;
    own_pin.value = -1;
    own_pin.land_decided = true;
    {
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = InternedName("Searing Blaze");
        a.eval = -1;
        own_pin.actions.push_back(a);
    }
    std::size_t lazy_n = 0;
    const std::vector<TurnSolver::Plan> out =
        TurnSolver::IdlePassAppendViewForTest(s, /*is_pre_combat=*/false, std::vector<TurnSolver::Plan>{ own_pin },
                                              /*lazy=*/false, lazy_n);
    REQUIRE(out.size() >= 2);
    CHECK(out.front().value == -1);
    const auto pass = std::find_if(out.begin() + 1, out.end(),
                                   [](const TurnSolver::Plan& p) { return p.actions.empty(); });
    REQUIRE(pass != out.end());
    CHECK(pass->land_decided);
    CHECK(pass->value == 0);          // the enumerated cast-nothing plan's value, not the -1 sentinel
    CHECK(pass->value > out.front().value);   // the pass loop's strict last key now prefers "do nothing more"
}

TEST_CASE("s8fix burn item 2: after attackers, Bolt is offered at every attacker it kills and at nothing at home")
{
    S8Load();
    GameState own = S8Duel(), X = S8Duel();
    S8Ours(own, X, "Mountain", 20);
    S8Ours(own, X, "Mountain", 21);
    own.players[0].hand.push_back(S8Real("Lightning Bolt", 40));
    // S8__EE__MBurn__02 r5: Opalescence animates Enchantress's Presence and Oblivion Ring (3/3 each); both attack.
    S8TheirsAnimated(X, "Enchantress's Presence", 10);
    S8TheirsAnimated(X, "Oblivion Ring", 25);
    duelhook::PrioritySite site;
    site.window = Window::AfterAttackers;
    SUBCASE("both attack: two Bolt options (the window's options=2 counts the menu without pass)")
    {
        const std::vector<int> atk{ S8Find(X, 10), S8Find(X, 25) };
        site.atk_idx = &atk;
        site.declared_n = 2;
        const std::vector<Option> m = S8Menu(X, own, site);
        INFO(S8Labels(m));
        CHECK(S8Has(m, "Lightning Bolt -> Enchantress's Presence"));
        CHECK(S8Has(m, "Lightning Bolt -> Oblivion Ring"));
    }
    SUBCASE("Presence attacks alone: O-Ring at home is not a combat target (it can wait for the end step)")
    {
        const std::vector<int> atk{ S8Find(X, 10) };
        site.atk_idx = &atk;
        site.declared_n = 1;
        const std::vector<Option> m = S8Menu(X, own, site);
        INFO(S8Labels(m));
        CHECK(S8Has(m, "Lightning Bolt -> Enchantress's Presence"));
        CHECK_FALSE(S8Has(m, "Lightning Bolt -> Oblivion Ring"));
    }
}
