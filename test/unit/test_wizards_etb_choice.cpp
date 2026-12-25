// W1-1 sub-batch B ("ETB choice", control-deck Wizards): Sea Gate Oracle, Aether Channeler, and E5 (a Vial put's
// ETB choice is a searched pin, not the provider default).
//
//  * Sea Gate Oracle   etb_dig_count 2 + etb_dig_subtypes ["Card"] + etb_dig_mandatory: the any-card look-take dig,
//                      a MANDATORY take (the human -1 takes the AI's pick), the searched Plan::etbdig_choice on the
//                      cast AND on a Vial put, and the same-name identity fold.
//  * E5                an ActivateVial put of an ETB-CHOICE creature (Trufflesnout's mode) is fanned on the ETB
//                      CHOICE AXIS (chosen_x) and the pin reaches FireOwnEtbTriggers in both worlds.
//  * Aether Channeler  etb_modal_modes [token, bounce_other_nonland, draw]: the searched mode (cast + Vial put), the
//                      bounce target (another nonland permanent, mandatory), executor == rollout.
//
// Every TEST_CASE name starts with "W1-1 " (the integrator's filter: -tc='W1-1*').
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "ai/MulliganProfile.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "core/DuelResponseHooks.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{

void EnsureCardsWb()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefWb(const std::string& name)
{
    EnsureCardsWb();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int g_wb_num = 9100;

int PutWb(GameState& s, const std::string& name, int controller = 0, int charge = 0)
{
    Permanent p;
    p.card              = DefWb(name).card;
    p.card.m_number     = g_wb_num++;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.charge_counters   = charge;
    s.battlefield.push_back(p);
    return p.card.m_number;
}

int HandWb(GameState& s, const std::string& name)
{
    Card c = DefWb(name).card; c.m_number = g_wb_num++; s.players[0].hand.push_back(c); return c.m_number;
}

int LibWb(GameState& s, const std::string& name)
{
    Card c = DefWb(name).card; c.m_number = g_wb_num++; s.players[0].library.push_back(c); return c.m_number;
}

// A fresh main phase: no land drop left (a small plan space), `lands` Islands on the battlefield, `top` on top of
// the library (in order) above ten Islands.
GameState FreshWb(int islands, const std::vector<std::string>& top)
{
    EnsureCardsWb();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < islands; ++k) { PutWb(s, "Island"); }
    for (const std::string& n : top) { LibWb(s, n); }
    for (int k = 0; k < 10; ++k) { LibWb(s, "Island"); }
    return s;
}

std::vector<std::string> HandNamesWb(const GameState& s)
{
    std::vector<std::string> v;
    for (const Card& c : s.players[0].hand) { v.push_back(c.m_name.str()); }
    std::sort(v.begin(), v.end());
    return v;
}

bool HasPermWb(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return true; } }
    return false;
}

const Action* ActOfWb(const TurnSolver::Plan& p, Action::Kind k, const std::string& name)
{
    for (const Action& a : p.actions) { if (a.kind == k && a.card_name.str() == name) { return &a; } }
    return nullptr;
}

// Resolve a creature spell of `name` (card number `num`, already removed from the hand by the caller) through the
// executor's EffectHandler, with the stack entry carrying chosen_x.
void ExecResolveWb(GameState& s, const std::string& name, int num, int chosen_x)
{
    const CardDefinition& def = DefWb(name);
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = def.card;
    e.source.m_number  = num;
    e.controller_index = 0;
    e.chosen_x         = chosen_x;
    EffectHandler::Resolve(s, e, def);
}

void ResolveStackWb(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

int PlusCountersWb(const Permanent& p)
{
    int n = 0;
    for (const Counter& c : p.counters) { if (c.type == Counter::Type::PlusOnePlusOne) { n += c.count; } }
    return n;
}

const Permanent* NamedWb(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return &p; } }
    return nullptr;
}

}   // namespace

// =====================================================================================================================
// Sea Gate Oracle
// =====================================================================================================================

TEST_CASE("W1-1 Sea Gate Oracle: the \"Card\" filter matches every card type")
{
    CHECK(CardMatchesTypeName(DefWb("Island").card, "Card"));
    CHECK(CardMatchesTypeName(DefWb("Counterspell").card, "Card"));
    CHECK(CardMatchesTypeName(DefWb("Llanowar Elves").card, "Card"));
    CHECK(CardMatchesTypeName(DefWb("Aether Vial").card, "Card"));
    // Unchanged for the type names and a subtype miss.
    CHECK_FALSE(CardMatchesTypeName(DefWb("Island").card, "Creature"));
    CHECK_FALSE(CardMatchesTypeName(DefWb("Island").card, "Cards"));
}

TEST_CASE("W1-1 Sea Gate Oracle: each pin takes one look into hand and bottoms the other; executor == rollout")
{
    const CardParams& pp = DefWb("Sea Gate Oracle").params;
    REQUIRE(pp.etb_dig_count == 2);
    REQUIRE(pp.etb_dig_mandatory);
    for (int pin : { -1, 0, 1 })
    {
        GameState s = FreshWb(0, { "Counterspell", "Llanowar Elves" });
        const std::size_t lib0 = s.players[0].library.size();
        {
            ScriptedEtbDig k(pin);
            CHECK(PerformEtbDig(s, 0, pp, nullptr));
        }
        // The base (-1) and pin 0 take the provider's front (the generic ranking = look order); pin 1 the other.
        const std::string want  = pin == 1 ? "Llanowar Elves" : "Counterspell";
        const std::string other = pin == 1 ? "Counterspell" : "Llanowar Elves";
        CHECK(HandNamesWb(s) == std::vector<std::string>{ want });
        CHECK(s.players[0].library.size() == lib0 - 1);
        { const Library& L = s.players[0].library;
          CHECK(L[L.size() - 1].m_name.str() == other); }   // the other card on the BOTTOM
        CHECK(s.players[0].library.front().m_name.str() == "Island");
    }
    // Executor (EffectHandler, the cast resolution) == rollout (TurnSolver::ApplyPlan) under each searched pin.
    GameState s = FreshWb(3, { "Counterspell", "Llanowar Elves" });
    HandWb(s, "Sea Gate Oracle");
    std::set<int> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (ActOfWb(p, Action::Kind::CastFromHand, "Sea Gate Oracle") == nullptr) { continue; }
        pins.insert(p.etbdig_choice);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState ex = s;
        const int num = ex.players[0].hand.back().m_number;
        ex.players[0].hand.pop_back();
        {
            ScriptedEtbDig k(p.etbdig_choice);
            ExecResolveWb(ex, "Sea Gate Oracle", num, 0);
        }
        CHECK(HandNamesWb(roll) == HandNamesWb(ex));
        { const Library& R = roll.players[0].library; const Library& E = ex.players[0].library;
          CHECK(R[R.size() - 1].m_name == E[E.size() - 1].m_name); }
    }
    // The search fans BOTH picks: the base (the provider's front) and one variant for the second look.
    CHECK(pins == std::set<int>{ -1, 1 });
}

TEST_CASE("W1-1 Sea Gate Oracle: two same-name looks fold to ONE option (no duplicate variant)")
{
    GameState s = FreshWb(3, { "Counterspell", "Counterspell" });
    HandWb(s, "Sea Gate Oracle");
    std::set<int> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (ActOfWb(p, Action::Kind::CastFromHand, "Sea Gate Oracle") != nullptr) { pins.insert(p.etbdig_choice); }
    }
    CHECK(pins == std::set<int>{ -1 });
    // The fold itself.
    std::vector<Card> ex{ DefWb("Island").card, DefWb("Island").card, DefWb("Counterspell").card };
    std::vector<int> ranked{ 0, 1, 2 };
    FoldSameNameDigRanks(ex, ranked);
    CHECK(ranked == std::vector<int>{ 0, 2 });
}

TEST_CASE("W1-1 Sea Gate Oracle: an Aether Vial put fans the dig pick too")
{
    GameState s = FreshWb(0, { "Counterspell", "Llanowar Elves" });
    PutWb(s, "Aether Vial", 0, /*charge=*/3);
    HandWb(s, "Sea Gate Oracle");
    std::set<int> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (ActOfWb(p, Action::Kind::ActivateVial, "Sea Gate Oracle") == nullptr) { continue; }
        pins.insert(p.etbdig_choice);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        CHECK(HasPermWb(roll, "Sea Gate Oracle"));
        CHECK(HandNamesWb(roll) == std::vector<std::string>{ p.etbdig_choice == 1 ? "Llanowar Elves" : "Counterspell" });
    }
    CHECK(pins == std::set<int>{ -1, 1 });
}

TEST_CASE("W1-1 Sea Gate Oracle: the human dig chooser cannot decline (mandatory); a 'may' dig still can")
{
    std::string role_seen;
    DigChooser decline = [&role_seen](const GameState&, int, const std::string&, const std::vector<Card>&,
                                      const std::vector<int>&, int) -> int
    {
        role_seen = g_play_dig_role != nullptr ? std::string(g_play_dig_role) : std::string();
        return -1;
    };
    DigChooser* const saved = g_play_dig_chooser;
    g_play_dig_chooser = &decline;
    // Mandatory: -1 takes the AI's pick (the provider front), never nothing.
    GameState s = FreshWb(0, { "Counterspell", "Llanowar Elves" });
    CHECK(PerformEtbDig(s, 0, DefWb("Sea Gate Oracle").params, nullptr));
    CHECK(HandNamesWb(s) == std::vector<std::string>{ "Counterspell" });
    CHECK(role_seen == "dig_take_one");
    // Byte-identity guard: the same look as a "may" dig (no etb_dig_mandatory) still declines, with no role.
    role_seen = "unset";
    GameState t = FreshWb(0, { "Counterspell", "Llanowar Elves" });
    const std::size_t lib0 = t.players[0].library.size();
    CHECK_FALSE(PerformLookTakeDig(t, 0, 2, { "Card" }, -1, "may dig"));
    CHECK(t.players[0].hand.empty());
    CHECK(t.players[0].library.size() == lib0);
    CHECK(role_seen.empty());
    g_play_dig_chooser = saved;
}

// =====================================================================================================================
// E5: a Vial put of an ETB-CHOICE creature is a searched pin (Trufflesnout's mode), in both worlds
// =====================================================================================================================

TEST_CASE("W1-1 E5: an Aether Vial put of Trufflesnout fans BOTH modes; rollout == executor under each")
{
    GameState s = FreshWb(0, {});
    PutWb(s, "Aether Vial", 0, /*charge=*/3);
    HandWb(s, "Trufflesnout");
    std::set<int> modes;
    std::vector<TurnSolver::Plan> put_plans;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = ActOfWb(p, Action::Kind::ActivateVial, "Trufflesnout");
        if (a == nullptr || p.actions.size() != 1) { continue; }
        modes.insert(a->chosen_x);
        put_plans.push_back(p);
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, true);
        const Permanent* sn = NamedWb(t, "Trufflesnout");
        REQUIRE(sn != nullptr);
        CHECK(PlusCountersWb(*sn) == (a->chosen_x == 1 ? 1 : 0));
        CHECK(t.players[0].life == (a->chosen_x == 2 ? 24 : 20));
    }
    // Fails without E5: the put was never fanned (chosen_x 0, the provider's EtbModalDefault at resolution).
    CHECK(modes == std::set<int>{ 1, 2 });
    // The executor's Vial put (deploy_via_vial) hands the same pin to FireOwnEtbTriggers.
    for (const TurnSolver::Plan& p : put_plans)
    {
        const int mode = ActOfWb(p, Action::Kind::ActivateVial, "Trufflesnout")->chosen_x;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, ResolveStackWb);
        const Permanent* sn = NamedWb(ex, "Trufflesnout");
        REQUIRE(sn != nullptr);
        CHECK(PlusCountersWb(*sn) == (mode == 1 ? 1 : 0));
        CHECK(ex.players[0].life == (mode == 2 ? 24 : 20));
    }
}

TEST_CASE("W1-1 E5: a Vial put of a creature WITHOUT an ETB choice is not fanned (byte-identity guard)")
{
    GameState s = FreshWb(0, {});
    PutWb(s, "Aether Vial", 0, /*charge=*/1);
    HandWb(s, "Llanowar Elves");
    int puts = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = ActOfWb(p, Action::Kind::ActivateVial, "Llanowar Elves");
        if (a == nullptr) { continue; }
        CHECK(a->chosen_x == 0);
        ++puts;
    }
    CHECK(puts >= 1);
    CHECK(TurnSolver::EtbChoicePinsFor(s, 0, DefWb("Llanowar Elves")).empty());
    CHECK(TurnSolver::EtbChoicePinsFor(s, 0, DefWb("Trufflesnout")) == std::vector<int>{ 1, 2 });
}

namespace
{
// A duel response menu at `w` for the responder (player 0 of `own`), X = the active side's state.
std::vector<duelresp::Option> DuelMenuWb(const GameState& X, const GameState& own, duelhook::Window w)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner  = &own;
    duelhook::PrioritySite site;
    site.window = w;
    c.site = &site;
    std::vector<duelresp::Option> out;
    opresp::Menu(c, out);
    return out;
}
GameState FreshDuelWb()
{
    EnsureCardsWb();
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 4;
    duel::PrepareDuelState(s);
    return s;
}
}   // namespace

TEST_CASE("W1-1 E5: a duel end-step Vial put of Trufflesnout is one option PER MODE, each resolving its own mode")
{
    GameState own = FreshDuelWb(), X = FreshDuelWb();
    Permanent v;
    v.card = DefWb("Aether Vial").card;
    v.card.m_number = 20;
    v.controller_index = 0;
    v.owner_index = 0;
    v.charge_counters = 3;
    own.battlefield.push_back(v);
    // The Vial's projection on the active side's board: a permanent of ours with no projection in X is unusable in a
    // window (OpponentResponses Unusable()), so without it no put is offered at all.
    for (const duel::PubPerm& pp : duel::Snapshot(own).perms)
    { if (pp.perm.card.m_number == duel::kProjBase + 20) { X.battlefield.push_back(pp.perm); } }
    Card t = DefWb("Trufflesnout").card;
    t.m_number = 12;
    own.players[0].hand.push_back(t);
    const std::vector<duelresp::Option> m = DuelMenuWb(X, own, duelhook::Window::EndStep);
    std::vector<const duelresp::Option*> puts;
    for (const duelresp::Option& o : m)
    { if (o.label.rfind("Aether Vial -> Trufflesnout", 0) == 0) { puts.push_back(&o); } }
    // Fails without E5: one option, resolving the provider's EtbModalDefault inside the window.
    REQUIRE(puts.size() == 2);
    std::set<std::pair<int, int>> outcomes;   // (+1/+1 counters, life)
    for (const duelresp::Option* o : puts)
    {
        GameState g = own;
        o->pay(g);
        const Permanent* sn = NamedWb(g, "Trufflesnout");
        REQUIRE(sn != nullptr);
        outcomes.insert({ PlusCountersWb(*sn), g.players[0].life });
    }
    CHECK(outcomes == std::set<std::pair<int, int>>{ { 1, 20 }, { 0, 24 } });
}

// =====================================================================================================================
// Aether Channeler: etb_modal_modes [token, bounce_other_nonland, draw]
// =====================================================================================================================

namespace
{
int BirdsWb(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.is_token && p.controller_index == 0 && p.card.HasKeyword(Keyword::Flying) && p.card.m_power == 1) { ++n; }
    }
    return n;
}
int BfIndexWb(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
// A provider that searches opposing ETB targets (the duel classes' flag), for the opponent-side fold tests.
struct OpposingTargetsWb : public GenericProvider
{
    bool SearchesOpposingEtbTargets() const override { return true; }
};
}   // namespace

TEST_CASE("W1-1 Aether Channeler: the cast fans every legal mode; each resolves the same in executor and rollout")
{
    const CardParams& cp = DefWb("Aether Channeler").params;
    REQUIRE(cp.etb_modal_modes.size() == 3);
    REQUIRE(cp.etb_modal_draw == 1);
    GameState s = FreshWb(3, { "Counterspell" });
    PutWb(s, "Sea Gate Oracle");   // the own nonland permanent the bounce mode can return
    HandWb(s, "Aether Channeler");
    std::set<int> modes;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = ActOfWb(p, Action::Kind::CastFromHand, "Aether Channeler");
        if (a == nullptr || p.actions.size() != 1 || p.cast_trigger_target_choice >= 0 || p.bp_choice >= 0) { continue; }
        modes.insert(a->chosen_x);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState ex = s;
        const int num = ex.players[0].hand.back().m_number;
        ex.players[0].hand.pop_back();
        ExecResolveWb(ex, "Aether Channeler", num, a->chosen_x);
        for (const GameState* g : { &roll, &ex })
        {
            CHECK(HasPermWb(*g, "Aether Channeler"));
            CHECK(BirdsWb(*g) == (a->chosen_x == 1 ? 1 : 0));
            CHECK(HasPermWb(*g, "Sea Gate Oracle") == (a->chosen_x != 2));
        }
        CHECK(HandNamesWb(roll) == HandNamesWb(ex));
        if (a->chosen_x == 2) { CHECK(HandNamesWb(ex) == std::vector<std::string>{ "Sea Gate Oracle" }); }
        if (a->chosen_x == 3) { CHECK(HandNamesWb(ex) == std::vector<std::string>{ "Counterspell" }); }
    }
    // Fails without the etb_modal_modes axis: one unpinned cast resolving the provider default.
    CHECK(modes == std::set<int>{ 1, 2, 3 });
    // The beyond-horizon default is never the bounce (the draw while the library holds a card).
    CHECK(ResolveProvider(s).EtbModalDefault(s, 0, DefWb("Aether Channeler")) == 2);
}

TEST_CASE("W1-1 Aether Channeler: no other nonland permanent -> no bounce mode; an Aether Vial makes it legal and returnable")
{
    {
        GameState s = FreshWb(3, {});
        HandWb(s, "Aether Channeler");
        CHECK(TurnSolver::EtbChoicePinsFor(s, 0, DefWb("Aether Channeler")) == std::vector<int>{ 1, 3 });
        std::set<int> modes;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            const Action* a = ActOfWb(p, Action::Kind::CastFromHand, "Aether Channeler");
            if (a != nullptr) { modes.insert(a->chosen_x); }
        }
        CHECK(modes == std::set<int>{ 1, 3 });
    }
    // A Vial on the battlefield: the Vial PUT fans all three modes (E5), and the bounce returns the Vial (the only
    // OTHER nonland permanent -- never the Channeler itself), in both worlds.
    GameState s = FreshWb(0, { "Counterspell" });
    PutWb(s, "Aether Vial", 0, /*charge=*/3);
    HandWb(s, "Aether Channeler");
    CHECK(TurnSolver::EtbChoicePinsFor(s, 0, DefWb("Aether Channeler")) == std::vector<int>{ 1, 2, 3 });
    std::set<int> modes;
    std::vector<TurnSolver::Plan> bounce_plans;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = ActOfWb(p, Action::Kind::ActivateVial, "Aether Channeler");
        if (a == nullptr || p.actions.size() != 1 || p.cast_trigger_target_choice >= 0 || p.bp_choice >= 0) { continue; }
        modes.insert(a->chosen_x);
        if (a->chosen_x == 2) { bounce_plans.push_back(p); }
    }
    CHECK(modes == std::set<int>{ 1, 2, 3 });
    REQUIRE(!bounce_plans.empty());
    const TurnSolver::Plan& bp = bounce_plans.front();
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, bp, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, bp, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, ResolveStackWb);
    for (const GameState* g : { &roll, &ex })
    {
        CHECK(HasPermWb(*g, "Aether Channeler"));
        CHECK_FALSE(HasPermWb(*g, "Aether Vial"));
        const std::vector<std::string> h = HandNamesWb(*g);
        CHECK(std::find(h.begin(), h.end(), "Aether Vial") != h.end());
    }
}

TEST_CASE("W1-1 Aether Channeler: the bounce is MANDATORY and never targets the source; the human asks for exactly one")
{
    GameState s = FreshWb(0, {});
    const CardDefinition& ch = DefWb("Aether Channeler");
    const int self = PutWb(s, "Aether Channeler");
    const int sgo  = PutWb(s, "Sea Gate Oracle");
    const int elf  = PutWb(s, "Llanowar Elves", /*controller=*/1);
    std::vector<int> reps;
    // Mandatory + "another": no DECLINE, no source; the passive goldfish opponent's Elves folded away.
    BounceTriggerLegal(s, 0, ch, /*fold=*/true, reps, /*mandatory=*/true, self);
    CHECK(reps == std::vector<int>{ BfIndexWb(s, sgo) });
    // Byte-identity guard: the Brinelin form (may, nothing excluded) still leads with DECLINE and sees the source.
    BounceTriggerLegal(s, 0, ch, /*fold=*/true, reps);
    REQUIRE(!reps.empty());
    CHECK(reps.front() == -1);
    CHECK(std::find(reps.begin(), reps.end(), BfIndexWb(s, self)) != reps.end());
    // Only an opposing target left: a mandatory instance must take it (the rules require a target).
    {
        GameState t = s;
        t.battlefield.erase(t.battlefield.begin() + BfIndexWb(t, sgo));
        BounceTriggerLegal(t, 0, ch, /*fold=*/true, reps, /*mandatory=*/true, self);
        CHECK(reps == std::vector<int>{ BfIndexWb(t, elf) });
    }
    // Human play: the ask carries min 1 and the excluded source; an empty reply keeps the engine's target.
    BounceTriggerAsk seen;
    TargetChooser ask = [&seen](const GameState&, const CardDefinition&, int, int, int,
                                const std::vector<ChosenTarget>&) -> std::vector<ChosenTarget>
    {
        seen = g_bounce_trigger_ask;
        return {};
    };
    TargetChooser* const saved = g_play_target_chooser;
    g_play_target_chooser = &ask;
    FireBounceTriggerInstance(s, 0, ch, "enters", /*mandatory=*/true, self);
    g_play_target_chooser = saved;
    CHECK(seen.mandatory);
    CHECK(seen.exclude_number == self);
    CHECK_FALSE(g_bounce_trigger_ask.mandatory);   // restored
    CHECK(BfIndexWb(s, sgo) < 0);                  // the engine's (only own) target returned
    CHECK(BfIndexWb(s, self) >= 0);
    CHECK(BfIndexWb(s, elf) >= 0);
}

TEST_CASE("W1-1 Aether Channeler: a provider that searches opposing targets offers the opponent's permanent; goldfish folds it")
{
    GameState s = FreshWb(0, {});
    const CardDefinition& ch = DefWb("Aether Channeler");
    const int self = PutWb(s, "Aether Channeler");
    const int sgo  = PutWb(s, "Sea Gate Oracle");
    const int elf  = PutWb(s, "Llanowar Elves", /*controller=*/1);
    std::vector<int> reps;
    BounceTriggerLegal(s, 0, ch, /*fold=*/true, reps, /*mandatory=*/true, self);
    CHECK(std::find(reps.begin(), reps.end(), BfIndexWb(s, elf)) == reps.end());
    OpposingTargetsWb duelish;
    s.m_provider = &duelish;
    BounceTriggerLegal(s, 0, ch, /*fold=*/true, reps, /*mandatory=*/true, self);
    CHECK(std::find(reps.begin(), reps.end(), BfIndexWb(s, elf)) != reps.end());
    CHECK(std::find(reps.begin(), reps.end(), BfIndexWb(s, sgo)) != reps.end());
    // Brinelin's / Hullbreaker's "may" trigger keeps the passive fold in the duel too (39638cb25: the widening is gated on
    // a MANDATORY instance, so those decks stay byte-identical; lifting it for them is an owed duel play change).
    BounceTriggerLegal(s, 0, ch, /*fold=*/true, reps);
    CHECK(std::find(reps.begin(), reps.end(), BfIndexWb(s, elf)) == reps.end());
    // Mode legality: with ONLY an opposing nonland permanent, the bounce mode is offered where opposing targets are
    // searched, and not against the passive goldfish opponent.
    GameState t = FreshWb(3, {});
    PutWb(t, "Llanowar Elves", /*controller=*/1);
    HandWb(t, "Aether Channeler");
    CHECK(TurnSolver::EtbChoicePinsFor(t, 0, ch) == std::vector<int>{ 1, 3 });
    t.m_provider = &duelish;
    CHECK(TurnSolver::EtbChoicePinsFor(t, 0, ch) == std::vector<int>{ 1, 2, 3 });
}
