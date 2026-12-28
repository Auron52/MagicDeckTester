// Gorgons: XATHRID GORGON'S PETRIFY (PermAbilityMode::TapPetrify, SpellEffects.h "GORGONS: PETRIFY"; implementer i4).
// "{2}{B}, {T}: Put a petrification counter on target creature. It gains defender and becomes a colorless artifact in
// addition to its other types. Its activated abilities can't be activated."
// Covers: the params; the searched target (one variant per identity class, either side; hexproof / already petrified
// excluded; {T} + summoning sickness); the resolution in BOTH worlds (lockstep); the layers (Artifact, colorless,
// Defender) and the activation prohibition (mana abilities included, the P16 post-filter); the indefinite effect vs the
// counter; the zone change; a printed Defender kept; the state keys; the duel crossing (MsgKind::Petrify, the projected
// bit) and the responder's off-turn option. Every case fails without the change (no mode / params / bit / option).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

const CardDefinition& PtDef(const std::string& name)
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

Card PtCard(const std::string& name, int number)
{
    Card c = PtDef(name).card;
    c.m_number = number;
    return c;
}

int PtPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = PtCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState PtBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.deck_float_wild_exact = true;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(PtCard("Swamp", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(PtCard("Swamp", 100900 + k)); }
    return s;
}

void PtSwamps(GameState& s, int n, int first = 10)
{
    for (int k = 0; k < n; ++k) { PtPut(s, "Swamp", first + k); }
}

Permanent* PtFind(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
const Permanent* PtFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

std::vector<Action> PtActs(const GameState& s)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapPetrify)
        { out.push_back(a); }
    }
    return out;
}

std::set<int> PtTargets(const std::vector<Action>& acts)
{
    std::set<int> out;
    for (const Action& a : acts) { out.insert(a.sac_victim_id); }
    return out;
}

// The petrified layers as the refresh leaves them on the battlefield copy.
void PtCheckPetrifiedLayers(const Permanent& p)
{
    CHECK(static_cast<bool>(p.petrified));
    CHECK(p.card.HasType(CardType::Artifact));
    CHECK(p.card.IsCreature());
    CHECK(p.card.m_color_mask == 0u);
    CHECK(p.card.HasKeyword(Keyword::Defender));
    CHECK_FALSE(p.CanAttack());
}

TurnSolver::Plan PtOnePlan(const Action& a)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions.push_back(a);
    return p;
}

struct PtWorlds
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

// ---- duel helpers (the test_gorgons_monstrosity.cpp shape) ----
GameState PtFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}

void PtOurs(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
{
    PtPut(own, name, number, 0, tapped);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
}

std::vector<Option> PtMenuAt(const GameState& X, const GameState& own, Window w, const std::vector<int>& atk)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.atk_idx = &atk;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

std::vector<const Option*> PtLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    std::vector<const Option*> out;
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { out.push_back(&o); } }
    return out;
}
}   // namespace

TEST_CASE("Gorgons Xathrid params: a {T} petrify for {2}{B}; the card stamps the layer and prohibition bits")
{
    const CardDefinition& x = PtDef("Xathrid Gorgon");
    REQUIRE(x.params.tap_petrify_target_cost.has_value());
    CHECK(x.params.tap_petrify_target_cost->ManaValue() == 3);
    CHECK(x.card.m_mana_cost.ManaValue() == 6);
    CHECK(x.card.HasKeyword(Keyword::Deathtouch));
    CHECK(PermAbilityTaps(PermAbilityMode::TapPetrify));   // {T}: NOT in the exclusion list
    CHECK((CtlLayerBits(x.params) & GameState::kCtlLayerArtifact) != 0);
    CHECK((ActStaticBits(x.params) & GameState::kActStaticPetrify) != 0);
    CHECK(CtlLayerBits(PtDef("Llanowar Elves").params) == 0);   // every other card: untouched
}

TEST_CASE("Gorgons Xathrid emission: one variant per legal class, either side; hexproof / petrified excluded; {T} rules")
{
    GameState s = PtBoard();
    PtPut(s, "Xathrid Gorgon", 5);
    PtSwamps(s, 3);
    PtPut(s, "Llanowar Elves", 30, 1);
    PtPut(s, "Llanowar Elves", 31, 1);   // identical to 30: folded
    PtPut(s, "Slippery Bogle", 32, 1);   // hexproof against us
    PtPut(s, "Grim Lavamancer", 33, 1);
    PtPut(s, "Llanowar Elves", 40, 0);   // our own creature: a legal target (the search prices it)
    const std::set<int> t = PtTargets(PtActs(s));
    CHECK(t.count(32) == 0u);
    CHECK(t.count(33) == 1u);
    CHECK(t.count(40) == 1u);
    CHECK((t.count(30) + t.count(31)) == 1u);
    CHECK(t.count(5) == 1u);             // Xathrid itself is a creature: legal (dominated, priced by the search)
    for (const Action& a : PtActs(s)) { CHECK(a.cost.ManaValue() == 3); }
    // An already petrified creature is not offered.
    GameState s2 = s;
    PtFind(s2, 33)->petrified = true;
    CHECK(PtTargets(PtActs(s2)).count(33) == 0u);
    // {T}: a summoning-sick or tapped Xathrid offers nothing; nor does one without the mana.
    GameState sick = s;
    PtFind(sick, 5)->entered_this_turn = true;
    CHECK(PtActs(sick).empty());
    GameState tapped = s;
    PtFind(tapped, 5)->tapped = true;
    CHECK(PtActs(tapped).empty());
    GameState broke = s;
    for (Permanent& p : broke.battlefield) { if (p.card.m_name.str() == "Swamp") { p.tapped = true; } }
    CHECK(PtActs(broke).empty());
}

TEST_CASE("Gorgons Xathrid resolution: the pinned creature is petrified, Xathrid tapped, {2}{B} paid -- lockstep")
{
    GameState s = PtBoard();
    PtPut(s, "Xathrid Gorgon", 5);
    PtSwamps(s, 3);
    PtPut(s, "Grim Lavamancer", 33, 1);
    Action pick;
    bool found = false;
    for (const Action& a : PtActs(s)) { if (a.sac_victim_id == 33) { pick = a; found = true; } }
    REQUIRE(found);
    PtWorlds w;
    w.Run(s, PtOnePlan(pick));
    w.Check([](const GameState& g)
    {
        const Permanent* t = PtFind(g, 33);
        REQUIRE(t != nullptr);
        PtCheckPetrifiedLayers(*t);
        CHECK(static_cast<int>(t->petrification_counters) == 1);
        CHECK(TotalCountersOn(*t) == 1);
        CHECK(ActivationBlockedPerm(g, *t));                        // its ping can't be activated
        const Permanent* x = PtFind(g, 5);
        REQUIRE(x != nullptr);
        CHECK(x->tapped);
        CHECK_FALSE(static_cast<bool>(x->petrified));
        int swamps_tapped = 0;
        for (const Permanent& p : g.battlefield) { if (p.card.m_name.str() == "Swamp" && p.tapped) { ++swamps_tapped; } }
        CHECK(swamps_tapped == 3);
    });
}

TEST_CASE("Gorgons petrified mana creature: its mana ability is refused; a petrified Xathrid offers no petrify")
{
    GameState s = PtBoard();
    PtPut(s, "Llanowar Elves", 40, 0);
    s.deck_act_statics = GameState::kActStaticPetrify;   // a Xathrid game's stamp (no Karn): the petrify bit alone
    const int before = AvailableManaPool(s, nullptr).Total();
    CHECK_FALSE(ManaAbilityBlocked(s, *PtFind(s, 40)));
    REQUIRE(ResolveTapPetrify(s, 0, "Xathrid Gorgon", PtDef("Xathrid Gorgon").card.m_color_mask, 40));
    CHECK(ManaAbilityBlocked(s, *PtFind(s, 40)));
    CHECK(ActivationBlocked(s, PtFind(s, 40)->card, PtFind(s, 40), 0, ActKind::Mana));
    CHECK(AvailableManaPool(s, nullptr).Total() == before - 1);
    // The P16 post-filter: a petrified Xathrid's own petrify is gone from CollectActions.
    GameState t = PtBoard();
    PtPut(t, "Xathrid Gorgon", 5);
    PtSwamps(t, 3);
    PtPut(t, "Grim Lavamancer", 33, 1);
    REQUIRE_FALSE(PtActs(t).empty());
    PtFind(t, 5)->petrified = true;
    RefreshTypeStatics(t);
    CHECK(PtActs(t).empty());
}

TEST_CASE("Gorgons petrify is INDEFINITE: Xathrid leaving and the counter's removal end nothing; a static keeps working")
{
    GameState s = PtBoard();
    PtPut(s, "Xathrid Gorgon", 5);
    PtPut(s, "Lord of Atlantis", 33, 1);
    REQUIRE(ResolveTapPetrify(s, 0, "Xathrid Gorgon", PtDef("Xathrid Gorgon").card.m_color_mask, 33));
    // Xathrid leaves.
    s.battlefield.erase(s.battlefield.begin());
    RefreshTypeStatics(s);
    PtCheckPetrifiedLayers(*PtFind(s, 33));
    // The counter is removed: the effect stays.
    RemoveAllCounters(*PtFind(s, 33));
    CHECK(static_cast<int>(PtFind(s, 33)->petrification_counters) == 0);
    RefreshTypeStatics(s);
    PtCheckPetrifiedLayers(*PtFind(s, 33));
    // Refresh idempotence.
    const Card once = PtFind(s, 33)->card;
    RefreshTypeStatics(s);
    CHECK(PtFind(s, 33)->card.m_color_mask == once.m_color_mask);
    CHECK(PtFind(s, 33)->card.m_type_mask == once.m_type_mask);
    CHECK(PtFind(s, 33)->card.m_ts_mask == once.m_ts_mask);
    // Static abilities are not activated abilities: the Lord's definition is still read.
    const CardDefinition* ld = CardDatabase::Instance().LookupCached(PtFind(s, 33)->card);
    REQUIRE(ld != nullptr);
    CHECK(ld->card.m_name.str() == "Lord of Atlantis");
}

TEST_CASE("Gorgons petrify ends with the object: off the battlefield the card has its printed colour and no Defender")
{
    GameState s = PtBoard();
    PtPut(s, "Grim Lavamancer", 33, 1);
    const std::uint32_t printed = PtDef("Grim Lavamancer").card.m_color_mask;
    REQUIRE(printed != 0u);
    REQUIRE(ResolveTapPetrify(s, 0, "Xathrid Gorgon", PtDef("Xathrid Gorgon").card.m_color_mask, 33));
    // It dies: the card carries the stamp until the SBA checkpoint's scrub.
    Card dead = PtFind(s, 33)->card;
    s.battlefield.clear();
    s.players[1].graveyard.push_back(dead);
    TypeStaticsSbaCheckpoint(s);
    const Card& g = s.players[1].graveyard.back();
    CHECK(g.m_color_mask == printed);
    CHECK_FALSE(g.HasKeyword(Keyword::Defender));
    CHECK_FALSE(g.HasType(CardType::Artifact));
    CHECK(g.m_ts_mask == 0);
    // A new object (it re-enters) is not petrified.
    Permanent back;
    back.card = g;
    back.controller_index = back.owner_index = 1;
    s.battlefield.push_back(back);
    RefreshTypeStatics(s);
    CHECK_FALSE(static_cast<bool>(s.battlefield.back().petrified));
    CHECK(s.battlefield.back().card.m_color_mask == printed);
    CHECK_FALSE(s.battlefield.back().card.HasKeyword(Keyword::Defender));
}

TEST_CASE("Gorgons petrify keeps a PRINTED Defender after the undo")
{
    GameState s = PtBoard();
    PtPut(s, "Thallid Shell-Dweller", 33, 1);
    REQUIRE(PtFind(s, 33)->card.HasKeyword(Keyword::Defender));
    REQUIRE(ResolveTapPetrify(s, 0, "Xathrid Gorgon", PtDef("Xathrid Gorgon").card.m_color_mask, 33));
    Card c = PtFind(s, 33)->card;
    CHECK((c.m_ts_mask & Card::kTsPetrified) != 0);
    RestoreTypeStatics(c);
    CHECK(c.HasKeyword(Keyword::Defender));
    CHECK(c.m_color_mask == PtDef("Thallid Shell-Dweller").card.m_color_mask);
}

TEST_CASE("Gorgons keys: two states differing only in petrified (or the counter) never merge")
{
    GameState a = PtBoard();
    PtPut(a, "Grim Lavamancer", 33, 1);
    GameState b = a;
    b.battlefield[0].petrified = true;
    GameState c = a;
    c.battlefield[0].petrification_counters = 1;
    CHECK(TurnSolver::DedupKeyOf(a) != TurnSolver::DedupKeyOf(b));
    CHECK(TurnSolver::DedupKeyOf(a) != TurnSolver::DedupKeyOf(c));
    auto snap = [](GameState g) { g.step = Step::Untap; return dominance::Build(g, DefaultProvider()); };
    const dominance::DomSnap sa = snap(a), sb = snap(b);
    // A per-permanent field folds into the permanent's MATCH key (dominance::Build's mfold), not DomSnap::exact; the
    // two states must not merge in either direction (int11: the exact-key form never held for a permanent bit).
    if (sa.comparable && sb.comparable) { CHECK_FALSE(dominance::Covers(sa, sb)); CHECK_FALSE(dominance::Covers(sb, sa)); }
}

TEST_CASE("Gorgons duel: a petrify on an opposing projection crosses to the owner (MsgKind::Petrify) and projects back")
{
    PtDef("Xathrid Gorgon");
    // The owner (o) holds a real Grim Lavamancer; our state (r) receives its projection.
    GameState o = PtFresh();
    PtPut(o, "Grim Lavamancer", 33, 0);
    duel::ArmCrossSide(o, { PtCard("Xathrid Gorgon", 1) });
    const duel::PublicView v = duel::Snapshot(o);
    GameState r = PtFresh();
    r.deck_act_statics |= GameState::kActStaticPetrify;
    const duel::Given g = duel::Project(r, v);
    REQUIRE(PtFind(r, kProjBase + 33) != nullptr);
    CHECK_FALSE(static_cast<bool>(PtFind(r, kProjBase + 33)->petrified));
    REQUIRE(ResolveTapPetrify(r, 0, "Xathrid Gorgon", PtDef("Xathrid Gorgon").card.m_color_mask, kProjBase + 33));
    const std::vector<duel::Msg> msgs = duel::Diff(r, g, duel::Channel::Full);
    int pet = 0;
    for (const duel::Msg& m : msgs) { if (m.kind == duel::MsgKind::Petrify) { ++pet; CHECK(m.amount == 1); } }
    CHECK(pet == 1);
    CHECK(duel::Apply(o, msgs));
    const Permanent* real = PtFind(o, 33);
    REQUIRE(real != nullptr);
    PtCheckPetrifiedLayers(*real);
    CHECK(static_cast<int>(real->petrification_counters) == 1);
    // Its next projection carries the bit and is re-typed by the receiving refresh.
    GameState r2 = PtFresh();
    r2.deck_act_statics |= GameState::kActStaticPetrify;
    const duel::Given g2 = duel::Project(r2, duel::Snapshot(o));
    const Permanent* proj = PtFind(r2, kProjBase + 33);
    REQUIRE(proj != nullptr);
    PtCheckPetrifiedLayers(*proj);
    // No change since the projection: Diff sends nothing for it.
    for (const duel::Msg& m : duel::Diff(r2, g2, duel::Channel::Full)) { CHECK(m.kind != duel::MsgKind::Petrify); }
}

TEST_CASE("Gorgons duel: Xathrid's petrify is a responder option at X's end step; it petrifies X's real creature")
{
    PtDef("Xathrid Gorgon");
    GameState X = PtFresh();
    GameState own = PtFresh();
    PtPut(X, "Grim Lavamancer", 7, 0);
    PtPut(X, "Slippery Bogle", 8, 0);   // hexproof: not offered
    PtOurs(own, X, "Xathrid Gorgon", 50);
    for (int k = 0; k < 3; ++k) { PtOurs(own, X, "Swamp", 60 + k); }
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0);
    const std::vector<Option> m = PtMenuAt(X, own, Window::EndStep, {});
    const std::vector<const Option*> ps = PtLabelled(m, "Xathrid Gorgon (petrify) -> ");
    REQUIRE(ps.size() == 1u);
    const Option* o = ps[0];
    CHECK(o->spell_def == nullptr);
    GameState x2 = X;
    if (o->pay_active) { o->pay_active(x2); }
    REQUIRE(o->resolve);
    o->resolve(x2);
    const Permanent* t = PtFind(x2, 7);
    REQUIRE(t != nullptr);
    PtCheckPetrifiedLayers(*t);
    CHECK_FALSE(static_cast<bool>(PtFind(x2, 8)->petrified));
    GameState o2 = own;
    if (o->pay) { o->pay(o2); }
    CHECK(PtFind(o2, 50)->tapped);
    int tapped = 0;
    for (const Permanent& p : o2.battlefield) { if (p.card.m_name.str() == "Swamp" && p.tapped) { ++tapped; } }
    CHECK(tapped == 3);
    // A tapped Xathrid offers nothing.
    GameState own_t = own;
    PtFind(own_t, 50)->tapped = true;
    CHECK(PtLabelled(PtMenuAt(X, own_t, Window::EndStep, {}), "Xathrid Gorgon (petrify)").empty());
}
