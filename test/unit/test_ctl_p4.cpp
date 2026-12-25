// P4 (control decks, = R6): the modal mode-mask -- CardParams::modal_modes, the "(Entwined)" face, EnumerateModalPlans
// (every subset x target product after the SOUND folds of design 8.3), ResolveModalSpell (the one resolver the executor
// and the rollout share), the CollectActions plan variants, the duel response menus / answers, and E21 (Tooth and
// Nail's entwine priced off the face). Cards: Cryptic Command, Archmage's Charm, Sublime Epiphany, Dawn Charm, Promise
// of Power, Farewell. "Pass" is never listed by a duel menu: the driver always offers it.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/ModalSpell.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

void P4Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& P4Def(const std::string& name)
{
    P4Load();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card P4Card(const std::string& name, int number)
{
    Card c = P4Def(name).card;
    c.m_number = number;
    return c;
}

// A permanent of player `ctrl` (owner == controller).
void P4Put(GameState& s, const std::string& name, int number, int ctrl = 0, bool tapped = false)
{
    Permanent p;
    p.card = P4Card(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}

GameState P4Goldfish()
{
    P4Load();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(P4Card("Island", 900 + k)); }
    return s;
}

GameState P4Duel()
{
    P4Load();
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void P4Ours(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
{
    P4Put(own, name, number, 0, tapped);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
}

StackEntry P4SpellOf(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = P4Card(name, number);
    e.controller_index = 0;
    return e;
}

std::vector<Option> P4MenuAt(const GameState& X, const GameState& own, Window w, const StackEntry* spell = nullptr)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.spell = spell;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

std::vector<Option> P4AnswersTo(const GameState& A, const std::string& name, int number)
{
    static Option f;   // CounterCtx keeps a pointer
    f = Option{};
    f.label = name;
    f.spell_def = &P4Def(name);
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

const Option* P4Labelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}

int P4CountLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    int n = 0;
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { ++n; } }
    return n;
}

bool P4InZone(const std::vector<Card>& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }

int P4Bf(const GameState& s, int number)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i) { if (s.battlefield[i].card.m_number == number) { return static_cast<int>(i); } }
    return -1;
}

int P4CountWithMode(const std::vector<ModalPlan>& plans, int mode)
{ return static_cast<int>(std::count_if(plans.begin(), plans.end(), [&](const ModalPlan& p) { return p.Has(mode); })); }

ModalPlan P4Plan(std::initializer_list<std::pair<int, int>> modes)
{
    ModalPlan p;
    for (const auto& [i, t] : modes)
    {
        p.mask = static_cast<std::uint8_t>(p.mask | (1u << i));
        p.tgt[static_cast<std::size_t>(i)] = t;
    }
    return p;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Data: params, the (Entwined) face, E21.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P4 params: modal_modes and its payload params parse; the choose range defaults to exactly one")
{
    const CardDefinition& cc = P4Def("Cryptic Command");
    REQUIRE(cc.params.modal_modes.size() == 4);
    CHECK(cc.params.modal_modes[0] == ModalMode::CounterSpell);
    CHECK(cc.params.modal_modes[1] == ModalMode::BouncePermanent);
    CHECK(cc.params.modal_modes[2] == ModalMode::TapAllOppCreatures);
    CHECK(cc.params.modal_modes[3] == ModalMode::YouDraw);
    CHECK(cc.params.modal_choose_min == 2);
    CHECK(cc.params.modal_choose_max == 2);
    const CardDefinition& ac = P4Def("Archmage's Charm");
    CHECK(ac.params.modal_target_player_draws == 2);
    CHECK(ac.params.modal_steal_max_mv == 1);
    const CardDefinition& se = P4Def("Sublime Epiphany");
    CHECK(se.params.modal_choose_min == 1);
    CHECK(se.params.modal_choose_max == 5);
    const CardDefinition& fw = P4Def("Farewell");
    CHECK(fw.params.modal_modes.size() == 4);
    CHECK(fw.params.modal_choose_max == 4);
    const CardDefinition& pp = P4Def("Promise of Power");
    CHECK(pp.params.modal_draw_cards == 5);
    CHECK(pp.params.modal_lose_life == 5);
    REQUIRE(pp.params.entwine_cost.has_value());
    CHECK(pp.params.entwine_cost->generic == 4);
    CHECK(pp.params.modal_token_subtypes == std::vector<std::string>{ "Demon" });
    // A non-modal card carries none of it (byte-identity of every existing card).
    const CardDefinition& bolt = P4Def("Lightning Bolt");
    CHECK(bolt.params.modal_modes.empty());
    CHECK_FALSE(bolt.params.entwine_cost.has_value());
    CHECK(EntwinedFaceFor(bolt) == nullptr);
    // The mode-name table round-trips.
    ModalMode m{};
    CHECK(ParseModalMode("GainControlNonlandMvLe", m));
    CHECK(m == ModalMode::GainControlNonlandMvLe);
    CHECK_FALSE(ParseModalMode("CounterTargetSpell", m));
}

TEST_CASE("P4 entwine: Promise of Power's (Entwined) face is printed + {4}, every mode, linked to the printed card; "
          "a kicked cast routes to it")
{
    const CardDefinition& pp = P4Def("Promise of Power");
    const CardDefinition* face = EntwinedFaceFor(pp);
    REQUIRE(face != nullptr);
    CHECK(face->card.m_name.str() == "Promise of Power (Entwined)");
    CHECK(face->card.m_mana_cost.generic == 6);   // {2}{B}{B}{B} + {4}
    CHECK(face->card.m_mana_cost.black == 3);
    CHECK(face->params.modal_entwined);
    CHECK_FALSE(face->params.entwine_cost.has_value());   // a face cannot re-entwine
    CHECK(face->params.kicked_base_name == "Promise of Power");
    CHECK(KickedFaceFor(pp, /*kicked=*/true, 0) == face);
    CHECK(KickedFaceFor(pp, /*kicked=*/false, 0) == nullptr);
    // The entwined face enumerates exactly the all-modes plan.
    GameState s = P4Goldfish();
    std::vector<ModalPlan> plans;
    EnumerateModalPlans(s, *face, ModalCtx{}, plans);
    REQUIRE(plans.size() == 1);
    CHECK(plans[0].mask == 0x3);
    // The printed face: one mode each.
    EnumerateModalPlans(s, pp, ModalCtx{}, plans);
    CHECK(plans.size() == 2);
}

TEST_CASE("P4 E21: Tooth and Nail's entwined cost is its (Entwined) face, printed + {2} (reducers apply to the total)")
{
    const CardDefinition& tn = P4Def("Tooth and Nail");
    REQUIRE(tn.params.entwine_cost.has_value());
    const CardDefinition* face = EntwinedFaceFor(tn);
    REQUIRE(face != nullptr);
    CHECK(face->card.m_mana_cost.generic == 7);   // {5}{G}{G} + {2}
    CHECK(face->card.m_mana_cost.green == 2);
    CHECK(face->params.tooth_and_nail);            // the compound resolver still reads the printed behaviour
    CHECK(face->params.modal_modes.empty());       // Tooth and Nail keeps its own chosen_x mode axis
    GameState s = P4Goldfish();
    CHECK(EffectiveSpellCost(*face, s, 1).generic == 7);
    CHECK(EffectiveSpellCost(tn, s, 1).generic == 5);
}

// ---------------------------------------------------------------------------------------------------------------------
// EnumerateModalPlans: subsets, targets, the sound folds.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P4 enumerate: Cryptic Command on our own turn -- the pairs without the counter, the bounce fanned over every "
          "target, identical permanents one target (human: every permanent)")
{
    const CardDefinition& cc = P4Def("Cryptic Command");
    GameState s = P4Goldfish();
    P4Put(s, "Island", 10, 0);
    P4Put(s, "Llanowar Elves", 60, 1);
    P4Put(s, "Forest", 61, 1);
    P4Put(s, "Forest", 62, 1);   // identical to 61
    std::vector<ModalPlan> plans;
    EnumerateModalPlans(s, cc, ModalCtx{}, plans);
    // {B,T} x3 + {B,Y} x3 + {T,Y}: bounce targets Island, Elves, one Forest.
    CHECK(plans.size() == 7);
    CHECK(P4CountWithMode(plans, 0) == 0);   // no opposing spell: the counter has no target (CR 601.2c)
    for (const ModalPlan& p : plans) { CHECK(ModalPopcount(p.mask) == 2); }
    ModalCtx human;
    human.human = true;
    EnumerateModalPlans(s, cc, human, plans);
    CHECK(plans.size() == 9);   // both Forests
}

TEST_CASE("P4 enumerate: Cryptic Command against a spell -- counter subsets first; an uncounterable spell folds "
          "{C, rest} into {T, rest} only when the tap is provably a no-op")
{
    const CardDefinition& cc = P4Def("Cryptic Command");
    GameState s = P4Goldfish();
    P4Put(s, "Llanowar Elves", 60, 1, /*tapped=*/true);
    ModalCtx c;
    c.spell_target = true;
    c.bounce_sides = 2;
    std::vector<ModalPlan> plans;
    EnumerateModalPlans(s, cc, c, plans);
    // {C,B} {C,T} {C,Y} {B,T} {B,Y} {T,Y}: one bounce target.
    REQUIRE(plans.size() == 6);
    CHECK(plans[0].Has(0));
    CHECK(plans[1].Has(0));
    CHECK(plans[2].Has(0));
    CHECK_FALSE(plans[3].Has(0));
    c.spell_uncounterable = true;
    EnumerateModalPlans(s, cc, c, plans);
    CHECK(plans.size() == 6);   // the tap is not provably inert (a creature could arrive): nothing folds
    c.opp_can_add_creature = false;
    EnumerateModalPlans(s, cc, c, plans);
    // Both C and T do nothing: {C,Y} == {T,Y} and {C,B} == {B,T}; {C,T} stays (no legal plan is its identity).
    CHECK(plans.size() == 4);
    CHECK(std::none_of(plans.begin(), plans.end(), [](const ModalPlan& p) { return p.mask == 0x9 || p.mask == 0x3; }));
    CHECK(std::any_of(plans.begin(), plans.end(), [](const ModalPlan& p) { return p.mask == 0x5; }));
    s.battlefield[0].tapped = false;   // an untapped opposing creature: the tap does something
    EnumerateModalPlans(s, cc, c, plans);
    CHECK(plans.size() == 6);
}

TEST_CASE("P4 enumerate: Sublime Epiphany -- every subset; an uncounterable spell drops the counter from every larger "
          "subset; bounce-then-copy of the same creature is the plan without the copy")
{
    const CardDefinition& se = P4Def("Sublime Epiphany");
    GameState s = P4Goldfish();
    P4Put(s, "Llanowar Elves", 60, 0);   // our only permanent: bounce and copy both target it
    std::vector<ModalPlan> plans;
    EnumerateModalPlans(s, se, ModalCtx{}, plans);
    // Modes 2 (bounce), 3 (copy), 4 (draw): 7 masks, minus {B,D} and {B,D,P} (the copy aims at the bounced creature).
    CHECK(plans.size() == 5);
    for (const ModalPlan& p : plans) { CHECK_FALSE((p.Has(2) && p.Has(3))); }
    ModalCtx human;
    human.human = true;
    EnumerateModalPlans(s, se, human, plans);
    CHECK(plans.size() == 7);   // human play is offered every legal plan
    // Against an uncounterable spell: {C} alone stays (a legal, if empty, choice); every {C}+rest folds into rest.
    ModalCtx c;
    c.spell_target = true;
    c.spell_uncounterable = true;
    EnumerateModalPlans(s, se, c, plans);
    CHECK(P4CountWithMode(plans, 0) == 1);
    CHECK(plans.size() == 6);
    c.spell_uncounterable = false;
    EnumerateModalPlans(s, se, c, plans);
    // 15 subsets of {C,B,D,P} minus the 4 holding B and D: 11, of which 6 hold C.
    CHECK(plans.size() == 11);
    CHECK(P4CountWithMode(plans, 0) == 6);
    CHECK(plans.front().Has(0));             // counter plans ordered first
}

TEST_CASE("P4 enumerate: Archmage's Charm -- the opponent as the draw target only when admitted; the steal of our own "
          "permanent is dominated by our draw while the library covers it; lands are never stolen")
{
    const CardDefinition& ac = P4Def("Archmage's Charm");
    GameState s = P4Goldfish();
    P4Put(s, "Elvish Mystic", 60, 1);
    P4Put(s, "Forest", 61, 1);
    P4Put(s, "Llanowar Elves", 62, 0);
    std::vector<ModalPlan> plans;
    EnumerateModalPlans(s, ac, ModalCtx{}, plans);
    CHECK(plans.size() == 2);   // we draw two; steal Elvish Mystic
    ModalCtx od;
    od.opp_draw = true;
    EnumerateModalPlans(s, ac, od, plans);
    CHECK(plans.size() == 3);
    while (s.players[0].library.size() > 1) { (void)s.players[0].library.DrawTop(); }   // the draw would deck us: the own steal is no longer dominated
    EnumerateModalPlans(s, ac, ModalCtx{}, plans);
    CHECK(plans.size() == 3);
    for (const ModalPlan& p : plans) { if (p.Has(2)) { CHECK(p.tgt[2] != 61); } }
}

// ---------------------------------------------------------------------------------------------------------------------
// ResolveModalSpell.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P4 resolve: Cryptic's bounce + draw, tap + draw; every target gone -> the whole spell does nothing (608.2b)")
{
    const CardDefinition& cc = P4Def("Cryptic Command");
    GameState s = P4Goldfish();
    P4Put(s, "Llanowar Elves", 60, 1);
    P4Put(s, "Elvish Mystic", 61, 1);
    P4Put(s, "Fyndhorn Elves", 62, 0);
    {
        GameState g = s;
        ResolveModalSpell(g, 0, cc, P4Plan({ { 1, 60 }, { 3, 0 } }), "Cryptic Command");
        CHECK(P4Bf(g, 60) < 0);
        CHECK(P4InZone(g.players[1].hand, 60));   // its owner's hand
        CHECK(g.players[0].hand.size() == 1);
    }
    {
        GameState g = s;
        ResolveModalSpell(g, 0, cc, P4Plan({ { 2, 0 }, { 3, 0 } }), "Cryptic Command");
        CHECK(g.battlefield[static_cast<std::size_t>(P4Bf(g, 60))].tapped);
        CHECK(g.battlefield[static_cast<std::size_t>(P4Bf(g, 61))].tapped);
        CHECK_FALSE(g.battlefield[static_cast<std::size_t>(P4Bf(g, 62))].tapped);   // ours: untouched
        CHECK(g.players[0].hand.size() == 1);
    }
    {
        GameState g = s;
        g.battlefield.erase(g.battlefield.begin());   // the bounce target left before resolution
        ResolveModalSpell(g, 0, cc, P4Plan({ { 1, 60 }, { 3, 0 } }), "Cryptic Command");
        CHECK(g.players[0].hand.empty());   // the draw does not happen either
    }
}

TEST_CASE("P4 resolve: Archmage's Charm steals (no untap, sick by control); our draw; Dawn Charm's fog respects "
          "damage that can't be prevented")
{
    const CardDefinition& ac = P4Def("Archmage's Charm");
    GameState s = P4Goldfish();
    P4Put(s, "Elvish Mystic", 60, 1, /*tapped=*/true);
    {
        GameState g = s;
        ResolveModalSpell(g, 0, ac, P4Plan({ { 2, 60 } }), "Archmage's Charm");
        const Permanent& q = g.battlefield[static_cast<std::size_t>(P4Bf(g, 60))];
        CHECK(q.controller_index == 0);
        CHECK(q.owner_index == 1);
        CHECK(q.tapped);
        CHECK(q.gained_control_this_turn);
    }
    {
        GameState g = s;
        ResolveModalSpell(g, 0, ac, P4Plan({ { 1, 0 } }), "Archmage's Charm");
        CHECK(g.players[0].hand.size() == 2);
    }
    const CardDefinition& dc = P4Def("Dawn Charm");
    {
        GameState g = s;
        ResolveModalSpell(g, 0, dc, P4Plan({ { 0, 0 } }), "Dawn Charm");
        CHECK(g.combat_damage_prevented_this_turn);
    }
    {
        GameState g = s;
        g.damage_cant_be_prevented_this_turn = true;
        ResolveModalSpell(g, 0, dc, P4Plan({ { 0, 0 } }), "Dawn Charm");
        CHECK_FALSE(g.combat_damage_prevented_this_turn);
    }
    // Regenerate waits on P9: never enumerated while the hook is unwired.
    std::vector<ModalPlan> plans;
    P4Put(s, "Llanowar Elves", 61, 0);
    EnumerateModalPlans(s, dc, ModalCtx{}, plans);
    CHECK(P4CountWithMode(plans, 1) == (kModalRegenerateWired ? 2 : 0));
}

TEST_CASE("P4 resolve: Promise of Power entwined draws five, loses five, then the Demon counts the refilled hand")
{
    const CardDefinition& pp = P4Def("Promise of Power");
    const CardDefinition* face = EntwinedFaceFor(pp);
    REQUIRE(face != nullptr);
    GameState s = P4Goldfish();
    s.players[0].hand.push_back(P4Card("Island", 30));
    s.players[0].hand.push_back(P4Card("Island", 31));
    {
        GameState g = s;
        const std::size_t bf = g.battlefield.size();
        ResolveModalSpell(g, 0, *face, P4Plan({ { 0, 0 }, { 1, 0 } }), "Promise of Power");
        CHECK(g.players[0].life == 15);
        CHECK(g.players[0].hand.size() == 7);
        REQUIRE(g.battlefield.size() == bf + 1);
        CHECK(g.battlefield.back().card.m_power.value_or(-1) == 7);
        CHECK(g.battlefield.back().card.m_toughness.value_or(-1) == 7);
    }
    {
        GameState g = s;
        ResolveModalSpell(g, 0, pp, P4Plan({ { 1, 0 } }), "Promise of Power");   // token alone: X = 2
        CHECK(g.players[0].life == 20);
        CHECK(g.battlefield.back().card.m_power.value_or(-1) == 2);
    }
}

TEST_CASE("P4 resolve: Farewell exiles each chosen type and the graveyards, leaving the rest")
{
    const CardDefinition& fw = P4Def("Farewell");
    GameState s = P4Goldfish();
    P4Put(s, "Llanowar Elves", 60, 0);
    P4Put(s, "Elvish Mystic", 61, 1);
    P4Put(s, "Sapphire Medallion", 62, 1);
    s.players[0].graveyard.push_back(P4Card("Island", 70));
    s.players[1].graveyard.push_back(P4Card("Island", 71));
    GameState g = s;
    ResolveModalSpell(g, 0, fw, P4Plan({ { 1, 0 }, { 3, 0 } }), "Farewell");   // creatures + graveyards
    CHECK(P4Bf(g, 60) < 0);
    CHECK(P4Bf(g, 61) < 0);
    CHECK(P4Bf(g, 62) >= 0);   // the artifact mode was not chosen
    CHECK_FALSE(P4InZone(g.players[0].graveyard, 60));   // exiled, not destroyed
    CHECK_FALSE(P4InZone(g.players[0].graveyard, 70));
    CHECK(g.players[1].graveyard.empty());
    CHECK(P4InZone(g.exile, 70));
    GameState h = s;
    ResolveModalSpell(h, 0, fw, P4Plan({ { 0, 0 } }), "Farewell");
    CHECK(P4Bf(h, 62) < 0);
    CHECK(P4Bf(h, 60) >= 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// The search: CollectActions variants, executor == rollout.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P4 search: CollectActions emits one Cryptic cast per plan, each pinned; a non-modal cast carries no plan")
{
    GameState s = P4Goldfish();
    for (int k = 0; k < 4; ++k) { P4Put(s, "Island", 10 + k, 0); }
    P4Put(s, "Llanowar Elves", 60, 1);
    s.players[0].lands_played_this_turn = 1;
    s.players[0].hand.push_back(P4Card("Cryptic Command", 40));
    s.players[0].hand.push_back(P4Card("Lightning Bolt", 41));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true);
    std::vector<ModalPlan> plans;
    int cryptic = 0;
    for (const Action& a : acts)
    {
        if (a.kind != Action::Kind::CastFromHand) { continue; }
        if (a.card_name.str() == "Cryptic Command")
        {
            ++cryptic;
            CHECK_FALSE(a.modal.Empty());
            CHECK_FALSE(a.kicked);
            plans.push_back(a.modal);
        }
        else { CHECK(a.modal.Empty()); }
    }
    // Bounce targets: 4 identical Islands -> one, plus the Elves: {B,T} x2 + {B,Y} x2 + {T,Y}.
    CHECK(cryptic == 5);
    for (std::size_t i = 0; i < plans.size(); ++i)
    { for (std::size_t j = i + 1; j < plans.size(); ++j) { CHECK_FALSE(plans[i] == plans[j]); } }
}

TEST_CASE("P4 search: the executor's cast (CastRiders::modal -> StackEntry::modal -> EffectHandler) resolves exactly as "
          "the rollout's apply_one, for every Cryptic plan")
{
    const CardDefinition& cc = P4Def("Cryptic Command");
    auto board = []
    {
        GameState s = P4Goldfish();
        for (int k = 0; k < 4; ++k) { P4Put(s, "Island", 10 + k, 0); }
        P4Put(s, "Llanowar Elves", 60, 1);
        P4Put(s, "Fyndhorn Elves", 61, 0);
        s.players[0].lands_played_this_turn = 1;
        s.players[0].hand.push_back(P4Card("Cryptic Command", 40));
        return s;
    };
    GameState s0 = board();
    std::vector<ModalPlan> plans;
    EnumerateModalPlans(s0, cc, ModalCtx{}, plans);
    REQUIRE(plans.size() == 7);   // bounce: Island (ours), Elves (theirs), Fyndhorn (ours)
    for (const ModalPlan& mp : plans)
    {
        const std::string plan_key = ModalPlanKey(mp);
        CAPTURE(plan_key);
        GameState ex = board();
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        ManaPool avail = AvailableManaPool(ex);
        MtgTestSeam::CastModalFromHand(eng, ex, ex.players[0].hand.front(), avail, mp);
        REQUIRE(ex.stack.size() == 1);
        CHECK(ex.stack.back().modal == mp);
        while (!ex.stack.empty())
        {
            const StackEntry e = ex.stack.back();
            ex.stack.pop_back();
            const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
            if (d != nullptr) { EffectHandler::Resolve(ex, e, *d); }
        }
        GameState ro = board();
        Action a;
        a.kind       = Action::Kind::CastFromHand;
        a.card_name  = cc.card.m_name;
        a.hand_index = 0;
        a.cost       = cc.card.m_mana_cost;
        a.modal      = mp;
        TurnSolver::Plan p;
        p.actions.push_back(a);
        TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
        CHECK(ex.players[0].hand.size() == ro.players[0].hand.size());
        CHECK(ex.players[0].hand.size() == static_cast<std::size_t>(mp.Has(3) ? 1 : 0) + (mp.Has(1) && mp.tgt[1] != 60 ? 1u : 0u));
        CHECK(ex.players[1].hand.size() == ro.players[1].hand.size());
        CHECK(ex.players[0].library.size() == ro.players[0].library.size());
        CHECK(ex.battlefield.size() == ro.battlefield.size());
        for (const Permanent& q : ex.battlefield)
        {
            const int ri = P4Bf(ro, q.card.m_number);
            REQUIRE(ri >= 0);
            if (q.controller_index == 1) { CHECK(q.tapped == ro.battlefield[static_cast<std::size_t>(ri)].tapped); }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The duel: response menus and answers.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P4 duel: Cryptic Command at AfterCast offers its counter pairs (counter -> graveyard, the draw in "
          "resolve_own) and its non-counter pairs; at the end step no counter")
{
    GameState own = P4Duel(), X = P4Duel();
    for (int i = 0; i < 4; ++i) { P4Ours(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(P4Card("Cryptic Command", 12));
    own.players[0].library.push_back(P4Card("Island", 30));
    P4Put(X, "Llanowar Elves", 60, 0);
    const StackEntry opal = P4SpellOf("Opalescence", 50);
    const std::vector<Option> m = P4MenuAt(X, own, Window::AfterCast, &opal);
    // {C,B} {C,T} {C,Y} {B,T} {B,Y} {T,Y}; the bounce has two targets -- the opposing Elves and our own Island (W3-MODAL:
    // our permanents are bounce targets in the duel windows too; the four identical projected Islands fold to one).
    CHECK(P4CountLabelled(m, "Cryptic Command (") == 9);
    const Option* cy = P4Labelled(m, "Cryptic Command (counter target spell + draw 1)");
    REQUIRE(cy != nullptr);
    CHECK(cy->counter == Option::Counter::Graveyard);
    GameState g = own;
    cy->pay(g);
    CHECK_FALSE(P4InZone(g.players[0].hand, 12));
    CHECK_FALSE(P4InZone(g.players[0].hand, 30));
    REQUIRE(cy->resolve_own);
    cy->resolve_own(g);
    CHECK(P4InZone(g.players[0].hand, 30));
    const Option* cb = P4Labelled(m, "Cryptic Command (counter target spell + return opponent's Llanowar Elves");
    REQUIRE(cb != nullptr);
    CHECK(cb->counter == Option::Counter::Graveyard);
    REQUIRE(cb->resolve);
    GameState x2 = X;
    cb->resolve(x2);
    CHECK(P4Bf(x2, 60) < 0);
    // End step: the non-counter pairs only ({B,T} {B,Y} over two bounce targets, {T,Y}; W3-MODAL).
    const std::vector<Option> e = P4MenuAt(X, own, Window::EndStep);
    CHECK(P4CountLabelled(e, "Cryptic Command (") == 5);
    for (const Option& o : e) { CHECK(o.counter == Option::Counter::None); }
    const Option* ty = P4Labelled(e, "Cryptic Command (tap all opposing creatures + draw 1)");
    REQUIRE(ty != nullptr);
    GameState x3 = X;
    ty->resolve(x3);
    CHECK(x3.battlefield[static_cast<std::size_t>(P4Bf(x3, 60))].tapped);
}

TEST_CASE("P4 duel: Dawn Charm -- the fog before combat damage only; its counter only against a spell that targets us")
{
    GameState own = P4Duel(), X = P4Duel();
    for (int i = 0; i < 2; ++i) { P4Ours(own, X, "Plains", 20 + i); }
    own.players[0].hand.push_back(P4Card("Dawn Charm", 12));
    CHECK(P4Labelled(P4MenuAt(X, own, Window::EndStep), "Dawn Charm") == nullptr);
    const std::vector<Option> ab = P4MenuAt(X, own, Window::AfterBlockers);
    const Option* fog = P4Labelled(ab, "Dawn Charm (prevent all combat damage)");
    REQUIRE(fog != nullptr);
    REQUIRE(fog->resolve);
    GameState x2 = X;
    fog->resolve(x2);
    CHECK(x2.combat_damage_prevented_this_turn);
    // A Bolt at us (player 1 of X): the targets-you counter. After combat, so the fog is not offered.
    X.phase = Phase::PostCombatMain;
    StackEntry bolt = P4SpellOf("Lightning Bolt", 50);
    Target t;
    t.type = Target::Type::Player;
    t.player_index = 1;
    bolt.targets.push_back(t);
    const std::vector<Option> ac = P4MenuAt(X, own, Window::AfterCast, &bolt);
    const Option* ctr = P4Labelled(ac, "Dawn Charm (counter target spell that targets you)");
    REQUIRE(ctr != nullptr);
    CHECK(ctr->counter == Option::Counter::Graveyard);
    CHECK(P4CountLabelled(ac, "Dawn Charm (") == 1);
    // A Bolt at its own caster: not a legal target.
    bolt.targets[0].player_index = 0;
    CHECK(P4Labelled(P4MenuAt(X, own, Window::AfterCast, &bolt), "Dawn Charm") == nullptr);
}

TEST_CASE("P4 duel: Archmage's Charm answers the responder's spell on our own turn -- the counter plan only")
{
    GameState A = P4Duel();
    for (int i = 0; i < 3; ++i) { P4Put(A, "Island", 2 + i, 0); }
    A.players[0].hand.push_back(P4Card("Archmage's Charm", 8));
    const std::vector<Option> a = P4AnswersTo(A, "Force of Vigor", 77);
    CHECK(P4CountLabelled(a, "Archmage's Charm (") == 1);
    const Option* ctr = P4Labelled(a, "Archmage's Charm (counter target spell)");
    REQUIRE(ctr != nullptr);
    CHECK(ctr->counters_answered);
    GameState g = A;
    REQUIRE(ctr->pay_active);
    ctr->pay_active(g);
    CHECK_FALSE(P4InZone(g.players[0].hand, 8));
    CHECK(P4InZone(g.players[0].graveyard, 8));
    // Two Islands: not offered.
    GameState A2 = P4Duel();
    for (int i = 0; i < 2; ++i) { P4Put(A2, "Island", 2 + i, 0); }
    A2.players[0].hand.push_back(P4Card("Archmage's Charm", 8));
    CHECK(P4Labelled(P4AnswersTo(A2, "Force of Vigor", 77), "Archmage's Charm") == nullptr);
}
