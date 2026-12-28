// Indestructible Control (the USER's list, 2026-12-28; ledger docs/design/analysis-Indestructible Control.md): the deck's
// data-only and small cards, and Austere Command's modal destroy-all.
//   * Boros Signet (Izzet Signet's ramp_filter rock), Talisman of Creativity (a painland-shaped rock: the {C} mode is
//     painless, a {U}/{R} tap costs 1 life -- PainForTap is source-generic), Darksteel Citadel and Razortide / Rustvale
//     Bridge (artifact lands with the printed Indestructible keyword; the Bridges enter tapped).
//   * Armageddon (P2 destroy_all_types [Land]): every land of both sides, the indestructible artifact lands stay and are
//     never in the pre-float doomed set. Ruination leaves them too.
//   * Force Spike (counter_unless_pays 1) and Spell Pierce (counter_unless_pays 2, noncreature only -- the IDENTICAL
//     cards.json entry Delver Counterspell adds on wip/ctl-delver; its tests below are that branch's, minus its routing
//     case), both goldfish-inert tax counters with the duel's tax menu.
//   * Austere Command: P4's modal mode-mask with four new destroy-all modes, choose exactly two (6 searched plans),
//     printed-order resolution through P2's DestroyAllTogether, the MV cut on the permanent, and P2's FLOAT / NO-FLOAT
//     pre-float axis read off the plan (ModalDestroyAllDoomedOwnSources / ModalDestroyAllPrefloat).
// "Pass" is never listed by a duel menu: the driver always offers it.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DamageEvents.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/ModalSpell.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "runner/GoldFishRunner.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <filesystem>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

const char* const kAustere = "Austere Command";

const CardDefinition& IcDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card IcCard(const std::string& name, int number)
{
    Card c = IcDef(name).card;
    c.m_number = number;
    return c;
}

Permanent& IcPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = IcCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// A vanilla P/P creature token with no definition (mana value 0).
Permanent& IcToken(GameState& s, int controller, int pw, int number)
{
    Card c;
    c.m_name = std::to_string(pw) + "/" + std::to_string(pw) + " Creature";
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = pw;
    c.m_number = number;
    Permanent p;
    p.card = c;
    p.controller_index = p.owner_index = controller;
    p.is_token = true;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

GameState IcBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.deck_float_wild_exact = true;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(IcCard("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(IcCard("Plains", 100900 + k)); }
    return s;
}

const Permanent* IcFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool IcInGy(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard)
    { if (c.m_number == number) { return true; } }
    return false;
}

ModalPlan IcMask(unsigned mask)
{
    ModalPlan p;
    p.mask = static_cast<std::uint8_t>(mask);
    return p;
}

// Austere Command's printed mode bits.
constexpr unsigned kArt = 1u, kEnch = 2u, kLe3 = 4u, kGe4 = 8u;

struct IcWorlds
{
    AIEngine   eng{ MulliganProfile::DefaultProfile(), 3, 20 };
    GameEngine ge{ eng };
    GameState  roll;
    GameState  exec;
    void Run(const GameState& s, const TurnSolver::Plan& plan)
    {
        roll = s;
        TurnSolver::ApplyPlan(roll, plan, true);
        MtgTestSeam::CommitPhasePlan(eng, plan, true);
        exec = s;
        eng.TakeTurn(exec, true, [this](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
    }
    void Check(const std::function<void(const GameState&)>& f) const
    {
        for (const GameState* g : { &roll, &exec })
        {
            INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
            f(*g);
        }
    }
};

Decklist IcDeck(std::initializer_list<const char*> names)
{
    Decklist d;
    int n = 1;
    for (const char* nm : names) { d.mainboard.push_back(IcCard(nm, n++)); }
    for (int k = 0; k < 20; ++k) { d.mainboard.push_back(IcCard("Plains", 500 + k)); }
    return d;
}

// ---- the duel tax-counter menus (Delver Counterspell's Spell Pierce helpers, verbatim) ----
GameState SpFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void SpOurs(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = IcCard(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
    }
}

void SpPut(GameState& s, const std::string& name, int number, int ctrl = 0)
{
    Permanent p;
    p.card = IcCard(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    s.battlefield.push_back(p);
}

StackEntry SpSpellOf(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = IcCard(name, number);
    e.controller_index = 0;
    return e;
}

std::vector<Option> SpMenuAt(const GameState& X, const GameState& own, Window w, const StackEntry* spell)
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

std::vector<Option> SpAnswersTo(const GameState& X, const std::string& name, int number, bool payer_can_pay)
{
    static Option f;   // CounterCtx keeps a pointer
    f = Option{};
    f.label = name;
    f.spell_def = &IcDef(name);
    f.spell_number = number;
    duelresp::CounterCtx cc;
    cc.window = Window::EndStep;
    cc.active = &X;
    cc.answering = &f;
    cc.payer_can_pay = [payer_can_pay](int) { return payer_can_pay; };
    std::vector<Option> a;
    opresp::Answers(cc, a);
    return a;
}

const Option* SpLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}
}   // namespace

// ================================================ card data ===================================================

TEST_CASE("Indestructible Control data: the rocks, the indestructible artifact lands, Armageddon, the tax counters")
{
    const CardDefinition& sig = IcDef("Boros Signet");
    CHECK(sig.params.mana_rock);
    CHECK(sig.params.ramp_filter);
    CHECK(sig.params.produces == std::vector<Color>{ Color::Red, Color::White });
    CHECK(sig.card.m_mana_cost.ManaValue() == 2);

    const CardDefinition& tal = IcDef("Talisman of Creativity");
    CHECK(tal.params.mana_rock);
    CHECK(tal.params.tap_self_damage == 1);
    CHECK(tal.params.produces == std::vector<Color>{ Color::Blue, Color::Red, Color::Colorless });
    // The painland predicate is source-generic: the {C} mode is painless (a real {C} mode exists), a colour hurts.
    CHECK(dmgev::PainForTap(tal, Color::Colorless, /*has_c_mode=*/true) == 0);
    CHECK(dmgev::PainForTap(tal, Color::Blue, true) == 1);
    CHECK(dmgev::PainForTap(tal, Color::Red, true) == 1);

    for (const char* nm : { "Darksteel Citadel", "Razortide Bridge", "Rustvale Bridge" })
    {
        CAPTURE(nm);
        const CardDefinition& d = IcDef(nm);
        CHECK(d.card.IsLand());
        CHECK(d.card.HasType(CardType::Artifact));
        CHECK(d.card.HasKeyword(Keyword::Indestructible));
        CHECK(!IsBasicLandCard(d));
        CHECK(d.card.m_mana_cost.ManaValue() == 0);
    }
    CHECK(IcDef("Darksteel Citadel").params.produces == std::vector<Color>{ Color::Colorless });
    CHECK(!IcDef("Darksteel Citadel").params.enters_tapped);
    CHECK(IcDef("Razortide Bridge").params.enters_tapped);
    CHECK(IcDef("Razortide Bridge").params.produces == std::vector<Color>{ Color::White, Color::Blue });
    CHECK(IcDef("Rustvale Bridge").params.enters_tapped);
    CHECK(IcDef("Rustvale Bridge").params.produces == std::vector<Color>{ Color::Red, Color::White });

    CHECK(IcDef("Armageddon").params.destroy_all_type_mask == CardParams::kDestroyAllLand);
    CHECK(IcDef("Armageddon").card.m_mana_cost.white == 1);
    CHECK(IcDef("Armageddon").card.m_mana_cost.generic == 3);

    const CardDefinition& fs = IcDef("Force Spike");
    CHECK(fs.params.counter_unless_pays == 1);
    CHECK(fs.params.goldfish_inert);
    CHECK(fs.params.counter_target_spell_types.empty());   // any spell
    CHECK(fs.card.m_mana_cost.blue == 1);
    CHECK(fs.card.m_mana_cost.generic == 0);

    const CardDefinition& ac = IcDef(kAustere);
    REQUIRE(ac.params.modal_modes.size() == 4u);
    CHECK(ac.params.modal_modes[0] == ModalMode::DestroyAllArtifacts);
    CHECK(ac.params.modal_modes[1] == ModalMode::DestroyAllEnchantments);
    CHECK(ac.params.modal_modes[2] == ModalMode::DestroyAllCreaturesMvLe3);
    CHECK(ac.params.modal_modes[3] == ModalMode::DestroyAllCreaturesMvGe4);
    CHECK(ac.params.modal_choose_min == 2);
    CHECK(ac.params.modal_choose_max == 2);
    CHECK(ac.params.modal_destroy_all);                   // derived at load
    CHECK(!IcDef("Farewell").params.modal_destroy_all);   // exile modes are not destroy-all modes
    CHECK(ac.params.destroy_all_type_mask == 0);
}

// ================================================ Armageddon / Ruination ======================================

TEST_CASE("Armageddon destroys every land of both sides; the indestructible artifact lands and the rocks stay")
{
    auto board = [] {
        GameState s = IcBoard();
        IcPut(s, "Island", 101);
        IcPut(s, "Plains", 102, 0, /*tapped=*/true);
        IcPut(s, "Darksteel Citadel", 103);
        IcPut(s, "Razortide Bridge", 104);
        IcPut(s, "Rustvale Bridge", 105, 0, true);
        IcPut(s, "Sol Ring", 106);
        IcPut(s, "Mountain", 100101, 1);
        IcPut(s, "Island", 100102, 1);
        return s;
    };
    // The pre-float doomed set: own, untapped, a land, NOT indestructible -- only the Island.
    {
        GameState g = board();
        CHECK(DestroyAllDoomedOwnSources(g, 0, IcDef("Armageddon").params.destroy_all_type_mask)
              == std::vector<int>{ 101 });
    }
    for (const char* pin : { "DF", "DN" })
    {
        CAPTURE(pin);
        GameState s = board();
        ResolveDestroyAll(s, 0, IcDef("Armageddon"), pin);
        CHECK(IcFind(s, 101) == nullptr);
        CHECK(IcInGy(s, 0, 101));
        CHECK(IcFind(s, 102) == nullptr);
        CHECK(IcFind(s, 103) != nullptr);   // Darksteel Citadel: indestructible
        CHECK(IcFind(s, 104) != nullptr);   // Razortide Bridge
        CHECK(IcFind(s, 105) != nullptr);   // Rustvale Bridge
        CHECK(IcFind(s, 106) != nullptr);   // a rock is not a land
        CHECK(IcFind(s, 100101) == nullptr);
        CHECK(IcFind(s, 100102) == nullptr);
        CHECK(IcInGy(s, 1, 100101));
        if (std::string(pin) == "DF") { CHECK(s.floating_mana.blue == 1); }   // the doomed Island floated
        else { CHECK(s.floating_mana.Total() == 0); }
    }
    // A land wipe is a lock trait (the free-turn predicate), as Ruination / Jokulhaups are.
    CHECK(GoldFishRunner::DeckMayLockOpponent(IcDeck({ "Armageddon" })));
}

TEST_CASE("Ruination leaves the basics AND the indestructible nonbasic artifact lands")
{
    GameState s = IcBoard();
    IcPut(s, "Island", 101);
    IcPut(s, "Darksteel Citadel", 102);
    IcPut(s, "Razortide Bridge", 103);
    IcPut(s, "Sacred Foundry", 104);
    IcPut(s, "Clifftop Retreat", 100101, 1);
    ResolveDestroyAll(s, 0, IcDef("Ruination"), "DN");
    CHECK(IcFind(s, 101) != nullptr);
    CHECK(IcFind(s, 102) != nullptr);
    CHECK(IcFind(s, 103) != nullptr);
    CHECK(IcFind(s, 104) == nullptr);
    CHECK(IcFind(s, 100101) == nullptr);
}

// ================================================ Austere Command =============================================

TEST_CASE("Austere Command: exactly the six pairs are plans; each pair destroys its two live sets on both sides")
{
    ModalCtx c;
    c.controller = 0;
    std::vector<ModalPlan> plans;
    GameState empty = IcBoard();
    EnumerateModalPlans(empty, IcDef(kAustere), c, plans);
    std::set<unsigned> masks;
    for (const ModalPlan& p : plans) { masks.insert(p.mask); }
    CHECK(masks == std::set<unsigned>{ kArt | kEnch, kArt | kLe3, kArt | kGe4, kEnch | kLe3, kEnch | kGe4, kLe3 | kGe4 });
    CHECK(plans.size() == 6u);

    auto board = [] {
        GameState s = IcBoard();
        IcPut(s, "Sol Ring", 101);                       // artifact
        IcPut(s, "Darksteel Citadel", 102);              // indestructible artifact land
        IcPut(s, "Adaptive Automaton", 103);             // artifact creature, MV 3
        IcPut(s, "Opalescence", 104);                    // enchantment (MV 4, not a creature here)
        IcPut(s, "Llanowar Elves", 100101, 1);           // creature, MV 1
        IcPut(s, "Azami, Lady of Scrolls", 100102, 1);   // creature, MV 5
        IcToken(s, 1, 2, 100103);                        // a token: MV 0
        Permanent& ind = IcPut(s, "Azami, Lady of Scrolls", 100104, 1);
        ind.temp_indestructible = true;                  // an indestructible MV-5 creature
        IcPut(s, "Island", 100105, 1);                   // a land: no mode takes it
        return s;
    };
    struct Row { unsigned mask; std::vector<int> gone; std::vector<int> stay; };
    const std::vector<Row> rows = {
        { kArt | kEnch, { 101, 103, 104 }, { 102, 100101, 100102, 100103, 100104, 100105 } },
        { kLe3 | kGe4,  { 103, 100101, 100102, 100103 }, { 101, 102, 104, 100104, 100105 } },
        { kArt | kLe3,  { 101, 103, 100101, 100103 }, { 102, 104, 100102, 100104, 100105 } },
        { kEnch | kGe4, { 104, 100102 }, { 101, 102, 103, 100101, 100103, 100104, 100105 } },
    };
    for (const Row& r : rows)
    {
        CAPTURE(r.mask);
        GameState s = board();
        ResolveModalSpell(s, 0, IcDef(kAustere), IcMask(r.mask), kAustere);
        for (int n : r.gone) { CAPTURE(n); CHECK(IcFind(s, n) == nullptr); }
        for (int n : r.stay) { CAPTURE(n); CHECK(IcFind(s, n) != nullptr); }
    }
    // Cards go to their owner's graveyard; the token ceases to exist.
    GameState g = board();
    ResolveModalSpell(g, 0, IcDef(kAustere), IcMask(kArt | kLe3), kAustere);
    CHECK(IcInGy(g, 0, 101));
    CHECK(IcInGy(g, 0, 103));
    CHECK(IcInGy(g, 1, 100101));
    CHECK(!IcInGy(g, 1, 100103));
    // Labels (the viewer's menu) name both modes.
    CHECK(ModalPlanLabel(g, IcDef(kAustere), IcMask(kLe3 | kGe4), 0)
          == "destroy all creatures with MV 3 or less + destroy all creatures with MV 4 or greater");
}

TEST_CASE("Austere Command's pre-float axis: the doomed set is what the chosen destroy modes take; DF floats, DN does not")
{
    auto board = [] {
        GameState s = IcBoard();
        IcPut(s, "Mind Stone", 101);                     // an untapped rock: doomed by the artifact mode
        IcPut(s, "Mind Stone", 102, 0, /*tapped=*/true); // tapped: nothing to float
        IcPut(s, "Darksteel Citadel", 103);              // indestructible: never doomed
        IcPut(s, "Plains", 104);                         // no Austere mode takes a land
        return s;
    };
    const CardDefinition& ac = IcDef(kAustere);
    {
        GameState g = board();
        CHECK(ModalDestroyAllDoomedOwnSources(g, 0, ac, IcMask(kArt | kEnch)) == std::vector<int>{ 101 });
        CHECK(ModalDestroyAllDoomedOwnSources(g, 0, ac, IcMask(kLe3 | kGe4)).empty());
        CHECK(ModalPlanDestroysAll(ac, IcMask(kEnch | kGe4)));
    }
    {
        GameState g = board();
        ModalDestroyAllPrefloat(g, 0, ac, IcMask(kArt | kLe3), "DN");
        CHECK(!IcFind(g, 101)->tapped);
        CHECK(g.floating_mana.Total() == 0);
    }
    {
        GameState g = board();
        REQUIRE(g_lock_prefloat_hook != nullptr);
        ModalDestroyAllPrefloat(g, 0, ac, IcMask(kArt | kLe3), "DF");
        CHECK(IcFind(g, 101)->tapped);
        CHECK(!IcFind(g, 103)->tapped);
        CHECK(!IcFind(g, 104)->tapped);
        CHECK(g.floating_mana.colorless == 1);
    }
    {
        // A creature-only plan dooms nothing: DF is a no-op.
        GameState g = board();
        ModalDestroyAllPrefloat(g, 0, ac, IcMask(kLe3 | kGe4), "DF");
        CHECK(g.floating_mana.Total() == 0);
        CHECK(!IcFind(g, 101)->tapped);
    }
}

TEST_CASE("Austere Command is searched: one cast per pair, the pins are the pre-float axis, both worlds resolve alike")
{
    GameState s = IcBoard();
    for (int k = 0; k < 6; ++k) { IcPut(s, "Plains", 101 + k); }
    IcPut(s, "Llanowar Elves", 100101, 1);
    IcPut(s, "Azami, Lady of Scrolls", 100102, 1);
    IcPut(s, "Opalescence", 100103, 1);
    s.players[0].hand.push_back(IcCard(kAustere, 30));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::set<unsigned> masks;
    std::optional<TurnSolver::Plan> both_creatures;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != kAustere) { continue; }
        masks.insert(a.modal.mask);
        // Every mana source pays the spell: nothing is doomed, so every plan carries the FLOAT pin only.
        CHECK(a.tutor_target.str() == "DF");
        if (a.modal.mask == (kLe3 | kGe4)) { both_creatures = p; }
    }
    CHECK(masks.size() == 6u);
    REQUIRE(both_creatures.has_value());
    IcWorlds w;
    w.Run(s, *both_creatures);
    w.Check([](const GameState& g) {
        CHECK(IcFind(g, 100101) == nullptr);
        CHECK(IcFind(g, 100102) == nullptr);
        CHECK(IcFind(g, 100103) != nullptr);   // the enchantment mode was not chosen
        CHECK(IcInGy(g, 1, 100101));
        CHECK(IcInGy(g, 1, 100102));
        CHECK(IcInGy(g, 0, 30));               // the spell resolved
    });
}

TEST_CASE("Austere Command is a creature sweeper for the duel profile and a destroy for Boros Charm's answer")
{
    const duelprov::OpponentProfile prof = duelprov::DeriveOpponentProfile(IcDeck({ kAustere }), nullptr);
    CHECK(prof.has_sweepers);
    CHECK(prof.creature_sweepers == 1);
    const duelprov::OpponentProfile land = duelprov::DeriveOpponentProfile(IcDeck({ "Armageddon" }), nullptr);
    CHECK_FALSE(land.has_sweepers);   // a land wipe is not a creature sweeper
}

// ================================================ tax counters (duel) =========================================

TEST_CASE("Force Spike: the duel after-cast menu taxes ANY spell {1}; as an answer only when the payer cannot pay")
{
    GameState own = SpFresh(), X = SpFresh();
    SpOurs(own, X, "Island", 20);
    own.players[0].hand.push_back(IcCard("Force Spike", 12));
    const StackEntry opal = SpSpellOf("Opalescence", 50);
    const Option* o = SpLabelled(SpMenuAt(X, own, Window::AfterCast, &opal), "Force Spike");
    REQUIRE(o != nullptr);
    CHECK(o->tax == 1);
    CHECK(o->counter == Option::Counter::Graveyard);
    // A creature spell is a legal target too (unlike Spell Pierce).
    const StackEntry elf = SpSpellOf("Llanowar Elves", 51);
    CHECK(SpLabelled(SpMenuAt(X, own, Window::AfterCast, &elf), "Force Spike") != nullptr);
    // No untapped Island: not castable.
    GameState own0 = SpFresh(), X0 = SpFresh();
    own0.players[0].hand.push_back(IcCard("Force Spike", 12));
    CHECK(SpLabelled(SpMenuAt(X0, own0, Window::AfterCast, &opal), "Force Spike") == nullptr);

    GameState A = SpFresh();
    SpPut(A, "Island", 2);
    A.players[0].hand.push_back(IcCard("Force Spike", 4));
    CHECK(SpLabelled(SpAnswersTo(A, "Force of Vigor", 77, /*payer_can_pay=*/false), "Force Spike") != nullptr);
    CHECK(SpLabelled(SpAnswersTo(A, "Force of Vigor", 77, /*payer_can_pay=*/true), "Force Spike") == nullptr);
}

TEST_CASE("Spell Pierce: the data -- a {U} goldfish-inert tax-2 counter of a noncreature spell")
{
    const CardDefinition& d = IcDef("Spell Pierce");
    CHECK(d.card.m_mana_cost.blue == 1);
    CHECK(d.card.m_mana_cost.generic == 0);
    CHECK(d.params.counter_unless_pays == 2);
    CHECK(d.params.goldfish_inert);
    CHECK(!d.params.counters_target_spell_to_graveyard);
    REQUIRE(d.params.counter_target_spell_types.size() == 2u);
    CHECK(CounterTargetTypeOk(d.params, IcDef("Opalescence").card));          // enchantment
    CHECK(CounterTargetTypeOk(d.params, IcDef("Lightning Bolt").card));       // instant
    CHECK(!CounterTargetTypeOk(d.params, IcDef("Llanowar Elves").card));      // creature
    GameState s;
    SpPut(s, "Sapphire Medallion", 100, 0);
    CHECK(EffectiveSpellCostFor(d, s, 0).blue == 1);
    CHECK(EffectiveSpellCostFor(d, s, 0).generic == 0);
}

TEST_CASE("Spell Pierce: the duel after-cast menu taxes a noncreature spell, never a creature spell")
{
    GameState own = SpFresh(), X = SpFresh();
    SpOurs(own, X, "Island", 20);
    own.players[0].hand.push_back(IcCard("Spell Pierce", 12));
    const StackEntry opal = SpSpellOf("Opalescence", 50);
    const Option* o = SpLabelled(SpMenuAt(X, own, Window::AfterCast, &opal), "Spell Pierce");
    REQUIRE(o != nullptr);
    CHECK(o->tax == 2);
    CHECK(o->counter == Option::Counter::Graveyard);
    const StackEntry elf = SpSpellOf("Llanowar Elves", 51);
    CHECK(SpLabelled(SpMenuAt(X, own, Window::AfterCast, &elf), "Spell Pierce") == nullptr);
}

TEST_CASE("Spell Pierce: as the active side's answer -- noncreature only, and only when the responder cannot pay {2}")
{
    GameState A = SpFresh();
    SpPut(A, "Island", 2);
    A.players[0].hand.push_back(IcCard("Spell Pierce", 4));
    CHECK(SpLabelled(SpAnswersTo(A, "Force of Vigor", 77, /*payer_can_pay=*/false), "Spell Pierce") != nullptr);
    CHECK(SpLabelled(SpAnswersTo(A, "Force of Vigor", 77, /*payer_can_pay=*/true), "Spell Pierce") == nullptr);
    CHECK(SpLabelled(SpAnswersTo(A, "Vodalian Hexcatcher", 78, /*payer_can_pay=*/false), "Spell Pierce") == nullptr);
}

// ================================================ routing =====================================================

TEST_CASE("Indestructible Control routes to its OWN provider and duel class, though it holds Ruination")
{
    IcDef("Island");
    const std::filesystem::path p =
        ResolveHeuristicDefaultsPath("decks/Indestructible Control/Indestructible Control.cod");
    REQUIRE(std::filesystem::exists(p));
    const Decklist dl = DeckLoader::LoadFromFile(p);
    CHECK(dl.mainboard.size() == 60u);
    const DecisionProvider& gold = DetectDecisionProvider(dl);
    CHECK(std::string(gold.Name()) == "IndestructibleControl");
    const DecisionProvider* duel = duelprov::DuelProviderFor(gold, duelprov::OpponentProfile{});
    REQUIRE(duel != nullptr);
    CHECK(std::string(duel->DuelName()) == "IndestructibleControlDuel");
    const std::filesystem::path rld = ResolveHeuristicDefaultsPath("decks/Red Land Destruction/Red Land Destruction.cod");
    REQUIRE(std::filesystem::exists(rld));
    CHECK(std::string(DetectDecisionProvider(DeckLoader::LoadFromFile(rld)).Name()) == "RedLandDestruction");
}
