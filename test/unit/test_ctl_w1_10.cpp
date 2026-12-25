// W1-10 (control decks, batch 5): Perplex -- "Counter target spell unless its controller discards their hand.
// Transmute {1}{U}{B}" (CardParams::counter_unless_discards_hand + transmute_cost).
//
// What these pin:
//   * the card data and the loader's exclusivity (the param never combines with another counter kind);
//   * GOLDFISH (USER Q-B5-14 default: NOT goldfish_inert): the Remand self-target rider, never a cast of its own; the
//     controller's answer is SEARCHED as two plan twins -- Action::remand_discard 1 (discard the whole hand, X
//     resolves) and 0 (X countered to the graveyard) -- realised identically by the rollout and the executor;
//     no discard twin against a can't-be-countered X;
//   * DiscardEntireHand: every non-staged card, counted as discards;
//   * DUEL: CtrKind::DiscardHand on the responder's after-cast menu (Option::unless_discard_hand, countered to the
//     graveyard), never offered against an empty hand (the sound fold), not offered as the active side's answer
//     (deferred, W3); DuelProviders' interaction count;
//   * TRANSMUTE: one plan variant per distinct mana-value-3 library name;
//   * E38: the keep model's by-construction inert merge (InertByConstruction) excludes a goldfish_inert card with a
//     live transmute.
// No test here builds or reads a deck folder.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/OpponentResponses.h"
#include "analyzer/EquivalenceDiscovery.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/EffectHandler.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelExchange.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
const char* kPerplex = "Perplex";
const char* kUncounterableW110 = "W1-10 Test Uncounterable Saw";   // registered below

void LoadW110()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        // A can't-be-countered {0} artifact for the no-discard-twin case (the param is what matters).
        const CardDefinition* base = CardDatabase::Instance().Lookup("Bone Saw");
        if (base != nullptr)
        {
            const CardDefinition copy = *base;
            CardDatabase::Instance().Register(kUncounterableW110, [copy]()
            {
                CardDefinition d = copy;
                d.card.m_name = InternedName(std::string(kUncounterableW110));
                d.params.cant_be_countered = true;
                return d;
            });
        }
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefW110(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardW110(const std::string& name, int number)
{
    Card c = DefW110(name).card;
    c.m_number = number;
    return c;
}

// ---- goldfish helpers (the test_remand_self_target shape) ----

// The land drop is spent, the library is `top` then 20 Plains.
GameState FreshW110(const std::vector<std::string>& top = {})
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (std::size_t k = 0; k < top.size(); ++k) { s.players[0].library.push_back(CardW110(top[k], 800 + static_cast<int>(k))); }
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardW110("Plains", 900 + k)); }
    return s;
}

void PutW110(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = CardW110(name, number);
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
}

void HandW110(GameState& s, const std::string& name, int number) { s.players[0].hand.push_back(CardW110(name, number)); }

void ResolveAllW110(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

std::vector<std::string> NamesW110(const std::vector<Card>& cards)
{
    std::vector<std::string> v;
    for (const Card& c : cards) { v.push_back(c.m_name.str()); }
    std::sort(v.begin(), v.end());
    return v;
}

bool OnBfW110(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return true; } }
    return false;
}

// The one-action plan "cast x, Perplex it" with the given answer (remand_discard), or nullptr.
const TurnSolver::Plan* PerplexOnly(const std::vector<TurnSolver::Plan>& plans, const std::string& x, int discard)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == x && a.remand_by.str() == kPerplex
            && a.remand_discard == discard)
        { return &p; }
    }
    return nullptr;
}

struct OutcomeW110
{
    std::vector<std::string> hand, graveyard;
    int spells_cast = 0, discarded = 0;
    bool x_on_battlefield = false;
};

OutcomeW110 OfW110(const GameState& s, const std::string& x)
{
    OutcomeW110 o;
    o.hand             = NamesW110(s.players[0].hand);
    o.graveyard        = NamesW110(s.players[0].graveyard);
    o.spells_cast      = s.spells_cast_this_turn;
    o.discarded        = s.players[0].cards_cycled_or_discarded_this_turn;
    o.x_on_battlefield = OnBfW110(s, x);
    return o;
}

std::pair<OutcomeW110, OutcomeW110> BothWorldsW110(const GameState& s, const TurnSolver::Plan& plan, const std::string& x)
{
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, /*is_pre_combat=*/true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, ResolveAllW110);
    return { OfW110(roll, x), OfW110(exec, x) };
}

void CheckSameW110(const OutcomeW110& r, const OutcomeW110& e)
{
    CHECK(r.hand == e.hand);
    CHECK(r.graveyard == e.graveyard);
    CHECK(r.spells_cast == e.spells_cast);
    CHECK(r.discarded == e.discarded);
    CHECK(r.x_on_battlefield == e.x_on_battlefield);
}

// ---- duel helpers (the test_counterspells_cards shape) ----

using duelhook::Window;
using duelresp::Option;

GameState DuelFreshW110()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void OursW110(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = CardW110(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != duel::kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
    }
}

void DuelPutW110(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = CardW110(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}

StackEntry SpellOfW110(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = CardW110(name, number);
    e.controller_index = 0;
    return e;
}

std::vector<Option> MenuAtW110(const GameState& X, const GameState& own, const StackEntry* spell)
{
    duelresp::MenuCtx c;
    c.window = Window::AfterCast;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = Window::AfterCast;
    site.spell = spell;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

std::vector<Option> AnswersToW110(const GameState& A, const std::string& name, int number)
{
    static Option f;   // CounterCtx keeps a pointer
    f = Option{};
    f.label = name;
    f.spell_def = &DefW110(name);
    f.spell_number = number;
    duelresp::CounterCtx cc;
    cc.window = Window::EndStep;
    cc.active = &A;
    cc.answering = &f;
    cc.payer_can_pay = [](int) { return false; };
    std::vector<Option> a;
    opresp::Answers(cc, a);
    return a;
}

const Option* LabelledW110(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}
}  // namespace

TEST_CASE("W1-10 Perplex: card data -- the unless-discard-hand counter, transmute {1}{U}{B}, NOT goldfish_inert")
{
    LoadW110();
    const CardDefinition& d = DefW110(kPerplex);
    CHECK(d.card.IsInstant());
    CHECK(d.card.m_mana_cost.ManaValue() == 3);
    CHECK(d.params.counter_unless_discards_hand);
    CHECK_FALSE(d.params.goldfish_inert);   // Q-B5-14 default: offered in goldfish
    CHECK(d.params.counter_unless_pays == 0);
    CHECK_FALSE(d.params.counters_target_spell_to_graveyard);
    CHECK_FALSE(d.params.counters_target_spell_to_hand);
    REQUIRE(d.params.transmute_cost.has_value());
    CHECK(d.params.transmute_cost->ManaValue() == 3);
    CHECK(d.tmpl == CardTemplate::CounterSpell);
}

TEST_CASE("W1-10 Perplex: the loader refuses counter_unless_discards_hand combined with another counter kind")
{
    LoadW110();
    const std::filesystem::path p = std::filesystem::temp_directory_path() / "mdt_unit_w1_10_perplex_bad.json";
    {
        std::ofstream f(p);
        f << R"({"cards":[{"name":"W1-10 Bad Perplex","mana_cost":"{1}{U}{B}","types":["Instant"],"subtypes":[],)"
          << R"("keywords":[],"oracle_text":"x","template":"custom",)"
          << R"("parameters":{"counter_unless_discards_hand":true,"counter_unless_pays":2}}]})";
    }
    CHECK_THROWS_AS(CardDatabase::Instance().LoadFromJson(p), std::runtime_error);
    std::error_code ec;
    std::filesystem::remove(p, ec);
    CHECK(CardDatabase::Instance().Lookup(kPerplex) != nullptr);   // the real database is untouched
}

TEST_CASE("W1-10 Perplex: CounterRiderCanTarget admits it; it is never castable on its own")
{
    LoadW110();
    GameState s = FreshW110();
    CHECK(CounterRiderCanTarget(s, 0, DefW110(kPerplex), DefW110("Bone Saw")));
    CHECK_FALSE(CastableOnItsOwn(DefW110(kPerplex)));
}

TEST_CASE("W1-10 Perplex goldfish: both answers are offered as plan twins; Perplex is never cast alone")
{
    LoadW110();
    GameState s = FreshW110();
    PutW110(s, "Island", 50);
    PutW110(s, "Island", 51);
    PutW110(s, "Swamp", 52);
    HandW110(s, kPerplex, 10);
    HandW110(s, "Bone Saw", 11);
    HandW110(s, "Memory Lapse", 12);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
    REQUIRE_FALSE(plans.empty());
    bool alone = false;
    for (const TurnSolver::Plan& p : plans)
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == kPerplex) { alone = true; } }
    }
    CHECK_FALSE(alone);
    const TurnSolver::Plan* keep = PerplexOnly(plans, "Bone Saw", 0);
    const TurnSolver::Plan* shed = PerplexOnly(plans, "Bone Saw", 1);
    REQUIRE(keep != nullptr);
    REQUIRE(shed != nullptr);
    CHECK(shed->actions.front().cost.ManaValue() == 3);   // {0} + {1}{U}{B}, one bill
    CHECK(shed->actions.front().cost.black == 1);
    // Doing nothing stays available: an empty plan in the list, or (land drop spent / no land) the pass every searched
    // host appends (IdlePassOwed) -- the enumeration itself holds the pass only while the land drop is open.
    CHECK((std::any_of(plans.begin(), plans.end(), [](const TurnSolver::Plan& p) { return p.actions.empty(); })
           || TurnSolver::HoldPassAppendedForTest(s, plans)));
}

TEST_CASE("W1-10 Perplex goldfish: the discard twin discards the rest of the hand and X resolves -- both worlds")
{
    LoadW110();
    GameState s = FreshW110();
    PutW110(s, "Island", 50);
    PutW110(s, "Island", 51);
    PutW110(s, "Swamp", 52);
    HandW110(s, kPerplex, 10);
    HandW110(s, "Bone Saw", 11);
    HandW110(s, "Memory Lapse", 12);
    HandW110(s, "Island", 13);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* shed = PerplexOnly(plans, "Bone Saw", 1);
    REQUIRE(shed != nullptr);
    const auto [roll, exec] = BothWorldsW110(s, *shed, "Bone Saw");
    CheckSameW110(roll, exec);
    CHECK(roll.x_on_battlefield);
    CHECK(roll.hand.empty());
    CHECK(roll.discarded == 2);
    CHECK(roll.spells_cast == 2);
    CHECK(roll.graveyard == std::vector<std::string>{ "Island", "Memory Lapse", "Perplex" });
}

TEST_CASE("W1-10 Perplex goldfish: the keep-hand twin counters X to the graveyard -- both worlds")
{
    LoadW110();
    GameState s = FreshW110();
    PutW110(s, "Island", 50);
    PutW110(s, "Island", 51);
    PutW110(s, "Swamp", 52);
    HandW110(s, kPerplex, 10);
    HandW110(s, "Bone Saw", 11);
    HandW110(s, "Memory Lapse", 12);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* keep = PerplexOnly(plans, "Bone Saw", 0);
    REQUIRE(keep != nullptr);
    const auto [roll, exec] = BothWorldsW110(s, *keep, "Bone Saw");
    CheckSameW110(roll, exec);
    CHECK_FALSE(roll.x_on_battlefield);
    CHECK(roll.hand == std::vector<std::string>{ "Memory Lapse" });
    CHECK(roll.discarded == 0);
    CHECK(roll.graveyard == std::vector<std::string>{ "Bone Saw", "Perplex" });
}

TEST_CASE("W1-10 Perplex goldfish: no discard twin against a can't-be-countered X")
{
    LoadW110();
    GameState s = FreshW110();
    PutW110(s, "Island", 50);
    PutW110(s, "Island", 51);
    PutW110(s, "Swamp", 52);
    HandW110(s, kPerplex, 10);
    HandW110(s, kUncounterableW110, 11);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    CHECK(PerplexOnly(plans, kUncounterableW110, 0) != nullptr);   // it resolves; Perplex does nothing
    CHECK(PerplexOnly(plans, kUncounterableW110, 1) == nullptr);
}

TEST_CASE("W1-10 DiscardEntireHand: every non-staged card, counted as discards")
{
    LoadW110();
    GameState s = FreshW110();
    HandW110(s, "Island", 10);
    HandW110(s, "Memory Lapse", 11);
    HandW110(s, "Bone Saw", 12);
    s.players[0].hand[1].m_is_staged = true;   // an impulse-staged card is in exile, not discarded
    CHECK(DiscardEntireHand(s, 0, kPerplex) == 2);
    CHECK(NamesW110(s.players[0].hand) == std::vector<std::string>{ "Memory Lapse" });
    CHECK(NamesW110(s.players[0].graveyard) == std::vector<std::string>{ "Bone Saw", "Island" });
    CHECK(s.players[0].cards_cycled_or_discarded_this_turn == 2);
    GameState e = FreshW110();
    CHECK(DiscardEntireHand(e, 0, kPerplex) == 0);
}

TEST_CASE("W1-10 Perplex duel: the responder's counter carries unless_discard_hand; never against an empty hand")
{
    LoadW110();
    GameState own = DuelFreshW110(), X = DuelFreshW110();
    OursW110(own, X, "Island", 20);
    OursW110(own, X, "Island", 21);
    OursW110(own, X, "Swamp", 22);
    own.players[0].hand.push_back(CardW110(kPerplex, 12));
    const StackEntry opal = SpellOfW110("Opalescence", 50);
    // X holds two cards: offered.
    X.players[0].hand.push_back(CardW110("Island", 60));
    X.players[0].hand.push_back(CardW110("Plains", 61));
    const std::vector<Option> m = MenuAtW110(X, own, &opal);
    const Option* o = LabelledW110(m, kPerplex);
    REQUIRE(o != nullptr);
    CHECK(o->unless_discard_hand);
    CHECK(o->tax == 0);
    CHECK(o->counter == Option::Counter::Graveyard);
    // X's hand is empty: discarding it is free, so Perplex would do nothing -- not offered (the fold).
    GameState X0 = X;
    X0.players[0].hand.clear();
    CHECK(LabelledW110(MenuAtW110(X0, own, &opal), kPerplex) == nullptr);
    // A can't-be-countered spell: not offered.
    const StackEntry hull = SpellOfW110("Hullbreaker Horror", 51);
    CHECK(LabelledW110(MenuAtW110(X, own, &hull), kPerplex) == nullptr);
    // Tapped out ({1}{U}{B} unpayable): not offered.
    GameState own1 = DuelFreshW110(), X1 = DuelFreshW110();
    OursW110(own1, X1, "Island", 20);
    own1.players[0].hand.push_back(CardW110(kPerplex, 12));
    X1.players[0].hand.push_back(CardW110("Island", 60));
    CHECK(LabelledW110(MenuAtW110(X1, own1, &opal), kPerplex) == nullptr);
}

TEST_CASE("W1-10 Perplex duel: not offered as the active side's answer (deferred, W3)")
{
    LoadW110();
    GameState A = DuelFreshW110();
    DuelPutW110(A, "Island", 2);
    DuelPutW110(A, "Island", 3);
    DuelPutW110(A, "Swamp", 4);
    A.players[0].hand.push_back(CardW110(kPerplex, 5));
    CHECK(LabelledW110(AnswersToW110(A, "Force of Vigor", 77), kPerplex) == nullptr);
}

TEST_CASE("W1-10 Perplex duel: the opponent profile counts it as interaction")
{
    LoadW110();
    Decklist d;
    d.mainboard.push_back(CardW110(kPerplex, 1));
    for (int k = 0; k < 20; ++k) { d.mainboard.push_back(CardW110("Island", 500 + k)); }
    const duelprov::OpponentProfile p = duelprov::DeriveOpponentProfile(d, nullptr);
    CHECK(p.interaction_cards == 1);
    CHECK(p.has_interaction);
}

TEST_CASE("W1-10 Perplex transmute: one plan variant per distinct mana-value-3 library name")
{
    LoadW110();
    GameState e = FreshW110({ "Semblance Anvil", "Whir of Invention", "Memory Lapse", "Semblance Anvil" });
    PutW110(e, "Island", 50);
    PutW110(e, "Island", 51);
    PutW110(e, "Swamp", 52);
    HandW110(e, kPerplex, 10);
    std::set<std::string> found;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(e, /*is_pre_combat=*/true))
    {
        for (const Action& a : p.actions)
        {
            CHECK_FALSE((a.kind == Action::Kind::CastFromHand && a.card_name.str() == kPerplex));
            if (a.kind == Action::Kind::Channel) { found.insert(a.tutor_target.str()); }
        }
    }
    // Whir of Invention ({X}{U}{U}{U}) is mana value 3 in the library (X = 0); Memory Lapse (2) is not legal.
    CHECK(found == std::set<std::string>{ "Semblance Anvil", "Whir of Invention" });
}

// Integration port (wip/ctl-integrated): W3-R3 moved X's replies to Y's counters into the EXCHANGE (the WP10d "pay {N}"
// is a resolution choice of the countered object's controller there), so Perplex's "discard your hand" reply is that
// same kind of choice node: flattened at pass (0 = keep the hand, countered), the discard candidate searched beside X's
// acts, and applying it empties X's hand and stops the counter.
namespace
{
namespace exw110 = duel::exch;
struct W110Space final : exw110::Space
{
    std::vector<Option> ys;
    void Menu(const GameState& x, const GameState* y, const exw110::Node& n, std::vector<exw110::OptPtr>& out) override
    {
        (void)x;
        (void)y;
        if (n.holder == 1 && n.acts == 0) { for (const Option& o : ys) { out.push_back(exw110::Ref(o)); } }
    }
    duel::FovScore Leaf(const GameState& x, const GameState* y, const exw110::Node& n) override
    {
        (void)y;
        (void)n;
        duel::FovScore f;
        f.leaf.life = static_cast<long long>(x.players[0].hand.size());
        return f;
    }
    void Sba(GameState&, GameState*, const exw110::Node&) override {}
};
}  // namespace

TEST_CASE("W1-10 Perplex duel (integration port): X's \"discard your hand\" is an exchange choice node beside pass")
{
    LoadW110();
    W110Space sp;
    Option per;
    per.label = "Perplex";
    per.counter = Option::Counter::Graveyard;
    per.unless_discard_hand = true;
    sp.ys.push_back(per);
    exw110::Exchange xc(sp, exw110::Limits::Cap2());
    GameState s = DuelFreshW110();
    s.players[0].hand.push_back(CardW110("Island", 60));
    s.players[0].hand.push_back(CardW110("Plains", 61));
    exw110::Node n = exw110::RootNode();
    exw110::Cand act0;
    act0.act = 0;
    xc.Apply(s, nullptr, n, act0);
    xc.Forward(s, nullptr, n);
    const std::vector<exw110::Cand> cs = xc.Cands(s, nullptr, n);
    REQUIRE(cs.size() == 2);
    CHECK(cs[0].IsPass());
    CHECK(cs[0].choice == 0);   // pass = keep the hand
    CHECK(cs[1].label == "discard your hand (2 cards)");
    {
        GameState g = s;
        exw110::Node m = n;
        xc.Apply(g, nullptr, m, cs[0]);
        xc.Forward(g, nullptr, m);
        CHECK(m.leaf);
        CHECK(m.fin.countered);
        CHECK(g.players[0].hand.size() == 2);
    }
    {
        GameState g = s;
        exw110::Node m = n;
        xc.Apply(g, nullptr, m, cs[1]);
        xc.Forward(g, nullptr, m);
        CHECK(m.leaf);
        CHECK_FALSE(m.fin.countered);
        CHECK(g.players[0].hand.empty());
    }
}

TEST_CASE("W1-10 E38: the by-construction inert merge excludes a goldfish_inert card with a live transmute")
{
    LoadW110();
    CHECK(InertByConstruction(DefW110("Memory Lapse")));          // a truly dead draw
    CHECK(InertByConstruction(DefW110("Miscalculation")));        // the cycling case is unchanged (not E38)
    CHECK_FALSE(InertByConstruction(DefW110("Jwari Disruption"))); // W1-5: a live land face
    CHECK_FALSE(InertByConstruction(DefW110(kPerplex)));          // not goldfish_inert at all (Q-B5-14)
    // Perplex as the USER might rule it (goldfish_inert): its transmute is live, so it stays out of the dead bucket.
    CardDefinition inert = DefW110(kPerplex);
    inert.params.goldfish_inert = true;
    CHECK_FALSE(InertByConstruction(inert));
    inert.params.transmute_cost.reset();
    CHECK(InertByConstruction(inert));
}
