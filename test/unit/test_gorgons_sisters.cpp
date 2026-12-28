// Gorgons: SISTERS OF STONE DEATH (implementer i4; SpellEffects.h "GORGONS: SISTERS OF STONE DEATH", Blocking.cpp
// RequirementsObeyed, OpponentResponses.cpp ActiveCombatPartnerExiles, OffTurnResponses.inc, DuelChannel.cpp).
// "{G}: Target creature blocks Sisters of Stone Death this turn if able. / {B}{G}: Exile target creature blocking or
// blocked by Sisters of Stone Death. / {2}{B}: Put a creature card exiled with Sisters of Stone Death onto the
// battlefield under your control."
// Covers: the params; the targeted blocking requirement in every declaration route (CR 509.1c, with a lure conflict);
// the state keys; the searched {G} target (the sound void-fold, identity fold, hexproof); the linked exile and its death
// when Sisters leaves; the active side's after-blockers exile subsets; the lookahead's fixed answer; the {2}{B} return
// (owner kept, summoning sick, linked set restamped); the duel crossing (Project keeps the link, Steal kStealFromExile)
// and the responder's after-blockers exile. Every case fails without the change (no params / field / mode / option).
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/Dominance.h"
#include "ai/TurnSolver.h"
#include "ai/DecisionProviders.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

const CardDefinition& SsDef(const std::string& name)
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

Card SsCard(const std::string& name, int number)
{
    Card c = SsDef(name).card;
    c.m_number = number;
    return c;
}

int SsPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = SsCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

Permanent* SsFind(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int SsIdx(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

GameState SsBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 7;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(SsCard("Swamp", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(SsCard("Swamp", 100900 + k)); }
    return s;
}

void SsMana(GameState& s, int swamps, int forests, int first = 10)
{
    for (int k = 0; k < swamps; ++k) { SsPut(s, "Swamp", first + k); }
    for (int k = 0; k < forests; ++k) { SsPut(s, "Forest", first + 20 + k); }
}

std::vector<Action> SsActs(const GameState& s, Action::AbilityMode mode, bool pre = true)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, pre))
    { if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == mode) { out.push_back(a); } }
    return out;
}

std::set<int> SsTargets(const std::vector<Action>& acts)
{
    std::set<int> out;
    for (const Action& a : acts) { out.insert(a.sac_victim_id); }
    return out;
}

GameState SsDuel()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}
}   // namespace

TEST_CASE("Gorgons Sisters params: {G} / {B}{G} / {2}{B}, a legendary 7/5 Gorgon")
{
    const CardDefinition& d = SsDef("Sisters of Stone Death");
    REQUIRE(d.params.target_must_block_self_cost.has_value());
    REQUIRE(d.params.exile_combat_partner_cost.has_value());
    REQUIRE(d.params.return_exiled_with_self_cost.has_value());
    CHECK(d.params.target_must_block_self_cost->green == 1);
    CHECK(d.params.target_must_block_self_cost->ManaValue() == 1);
    CHECK(d.params.exile_combat_partner_cost->black == 1);
    CHECK(d.params.exile_combat_partner_cost->green == 1);
    CHECK(d.params.return_exiled_with_self_cost->generic == 2);
    CHECK(d.params.return_exiled_with_self_cost->black == 1);
    CHECK(d.card.HasSupertype(Supertype::Legendary));
    CHECK(d.card.m_power.value_or(0) == 7);
    CHECK(d.card.m_toughness.value_or(0) == 5);
    CHECK(d.card.m_mana_cost.ManaValue() == 8);
    CHECK_FALSE(PermAbilityTaps(PermAbilityMode::TargetMustBlockSelf));
    CHECK_FALSE(PermAbilityTaps(PermAbilityMode::ReturnExiledWithSelf));
}

TEST_CASE("Gorgons Sisters requirement: a forced creature must block Sisters if able (CR 509.1c), every route")
{
    GameState s = SsBoard();
    const int sis = SsPut(s, "Sisters of Stone Death", 5);
    const int wiz = SsPut(s, "Patron Wizard", 6);
    SsPut(s, "Llanowar Elves", 30, 1);
    SsFind(s, 30)->must_block_source = 5;
    const std::vector<int> atk{ sis, wiz };
    ctrlblock::Plan none{ std::vector<std::vector<int>>(2) };
    ctrlblock::Plan on_wiz = none;  on_wiz.by_atk[1].push_back(30);
    ctrlblock::Plan on_sis = none;  on_sis.by_atk[0].push_back(30);
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, atk, none));
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, atk, on_wiz));
    CHECK(ctrlblock::LegalDeclaration(s, atk, on_sis));
    CHECK(ctrlblock::AnyForcedBlocker(s, atk));
    CHECK(ctrlblock::ForcedAttackerOf(s, atk, *SsFind(s, 30)) == 0);
    // The rule's declaration obeys it (a chump the rule would never make on its own).
    const ctrlblock::Plan rule = ctrlblock::RulePlan(s, atk);
    REQUIRE(rule.by_atk.size() == 2u);
    CHECK(std::find(rule.by_atk[0].begin(), rule.by_atk[0].end(), 30) != rule.by_atk[0].end());
    // Every enumerated declaration obeys it.
    int total = 0;
    bool capped = false;
    const std::vector<ctrlblock::Plan> all = ctrlblock::EnumerateDeclarations(s, atk, 64, &total, &capped);
    REQUIRE_FALSE(all.empty());
    for (const ctrlblock::Plan& p : all) { CHECK(ctrlblock::RequirementsObeyed(s, atk, p)); }
    // A TAPPED forced creature cannot block: the empty declaration is legal.
    GameState t = s;
    SsFind(t, 30)->tapped = true;
    CHECK(ctrlblock::LegalDeclaration(t, atk, none));
    // Sisters not attacking: the requirement is void.
    CHECK(ctrlblock::LegalDeclaration(s, { wiz }, ctrlblock::Plan{ std::vector<std::vector<int>>(1) }));
}

TEST_CASE("Gorgons Sisters requirement vs a lure attacker: blocking either obeys one requirement, nothing is illegal")
{
    GameState s = SsBoard();
    const int sis = SsPut(s, "Sisters of Stone Death", 5);
    const int elf = SsPut(s, "Taunting Elf", 6);   // lure
    SsPut(s, "Llanowar Elves", 30, 1);
    SsFind(s, 30)->must_block_source = 5;
    const std::vector<int> atk{ sis, elf };
    ctrlblock::Plan none{ std::vector<std::vector<int>>(2) };
    ctrlblock::Plan on_elf = none;  on_elf.by_atk[1].push_back(30);
    ctrlblock::Plan on_sis = none;  on_sis.by_atk[0].push_back(30);
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, atk, none));
    CHECK(ctrlblock::LegalDeclaration(s, atk, on_elf));
    CHECK(ctrlblock::LegalDeclaration(s, atk, on_sis));
    // Without the requirement the lure alone still forces it (unchanged behaviour).
    GameState u = s;
    SsFind(u, 30)->must_block_source = 0;
    CHECK_FALSE(ctrlblock::LegalDeclaration(u, atk, none));
    CHECK(ctrlblock::LegalDeclaration(u, atk, on_elf));
}

TEST_CASE("Gorgons Sisters keys: two states differing only in must_block_source never merge")
{
    GameState a = SsBoard();
    SsPut(a, "Llanowar Elves", 30, 1);
    GameState b = a;
    b.battlefield[0].must_block_source = 5;
    CHECK(TurnSolver::DedupKeyOf(a) != TurnSolver::DedupKeyOf(b));
}

TEST_CASE("Gorgons Sisters {G}: one action per class of opposing creature in a blocking game; hexproof / own / void folded")
{
    GameState s = SsBoard();
    s.ctrl_block = static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
    SsPut(s, "Sisters of Stone Death", 5);
    SsMana(s, 0, 1);
    SsPut(s, "Llanowar Elves", 30, 1);
    SsPut(s, "Llanowar Elves", 31, 1);   // identical to 30: folded
    SsPut(s, "Slippery Bogle", 32, 1);   // hexproof against us
    SsPut(s, "Taunting Elf", 33, 1);
    SsPut(s, "Llanowar Elves", 40, 0);   // our own creature: void requirement, no becomes-target trigger
    const std::vector<Action> acts = SsActs(s, Action::AbilityMode::TargetMustBlockSelf);
    const std::set<int> t = SsTargets(acts);
    CHECK(t.count(32) == 0u);
    CHECK(t.count(33) == 1u);
    CHECK(t.count(40) == 0u);
    CHECK((t.count(30) + t.count(31)) == 1u);
    for (const Action& a : acts) { CHECK(a.cost.ManaValue() == 1); }
    // Post-combat (no combat ahead) and a game where nothing blocks: every requirement is void -> nothing offered.
    CHECK(SsActs(s, Action::AbilityMode::TargetMustBlockSelf, /*pre=*/false).empty());
    GameState g = s;
    g.ctrl_block = 0;
    CHECK(SsActs(g, Action::AbilityMode::TargetMustBlockSelf).empty());
    // The resolution sets the requirement; the same target is not offered twice.
    REQUIRE(ResolveMustBlockSelf(s, 0, 5, "Sisters of Stone Death", 33));
    CHECK(SsFind(s, 33)->must_block_source == 5);
    CHECK(SsTargets(SsActs(s, Action::AbilityMode::TargetMustBlockSelf)).count(33) == 0u);
    // No {G}: nothing.
    GameState broke = s;
    // Our Llanowar Elves (40) is a {G} source too (int11: the first build of this test left it untapped).
    for (Permanent& p : broke.battlefield)
    { if (p.card.m_name.str() == "Forest" || p.card.m_number == 40) { p.tapped = true; } }
    CHECK(SsActs(broke, Action::AbilityMode::TargetMustBlockSelf).empty());
}

TEST_CASE("Gorgons Sisters linked exile: parked 'exiled with' Sisters; a token ceases to exist; Sisters leaving kills the link")
{
    GameState s = SsBoard();
    SsPut(s, "Sisters of Stone Death", 5);
    SsPut(s, "Llanowar Elves", 30, 1);
    REQUIRE(SistersExileLinked(s, 0, 5, "Sisters of Stone Death", 30));
    CHECK(SsIdx(s, 30) < 0);
    const Card* c = nullptr;
    for (const Card& e : s.exile) { if (e.m_number == 30) { c = &e; } }
    REQUIRE(c != nullptr);
    CHECK(CardIsExiledWith(*c));
    CHECK(ExiledWithSource(*c) == 5);
    CHECK(ExiledWithOwner(*c) == 1);
    CHECK(SsFind(s, 5)->linked_exile_number != 0);
    CHECK(ReturnExiledWithOptions(s, 5, true) == std::vector<int>{ 30 });
    // A token exiled: no card.
    const int tok = SsPut(s, "Llanowar Elves", 2001, 1);
    s.battlefield[static_cast<std::size_t>(tok)].is_token = true;
    const std::size_t ex_before = s.exile.size();
    REQUIRE(SistersExileLinked(s, 0, 5, "Sisters of Stone Death", 2001));
    CHECK(s.exile.size() == ex_before);
    // Sisters leaves: the card stays exiled, linked to nothing (a later Sisters with the same number sees nothing).
    const Card sis = SsFind(s, 5)->card;
    s.battlefield.erase(s.battlefield.begin() + SsIdx(s, 5));
    FireLeavesBattlefieldTriggers(s, 0, sis);
    bool still_there = false;
    for (const Card& e : s.exile) { if (e.m_number == 30) { still_there = true; CHECK_FALSE(CardIsExiledWith(e)); } }
    CHECK(still_there);
    SsPut(s, "Sisters of Stone Death", 5);
    CHECK(ReturnExiledWithOptions(s, 5, true).empty());
}

TEST_CASE("Gorgons Sisters {2}{B}: the linked card enters under OUR control, its owner kept, summoning sick")
{
    GameState s = SsBoard();
    SsPut(s, "Sisters of Stone Death", 5);
    SsMana(s, 3, 0);
    SsPut(s, "Llanowar Elves", 30, 1);
    REQUIRE(SistersExileLinked(s, 0, 5, "Sisters of Stone Death", 30));
    const std::vector<Action> acts = SsActs(s, Action::AbilityMode::ReturnExiledWithSelf);
    REQUIRE(acts.size() == 1u);
    CHECK(acts[0].sac_victim_id == 30);
    CHECK(acts[0].cost.ManaValue() == 3);
    REQUIRE(ResolveReturnExiledWith(s, 0, 5, "Sisters of Stone Death", 30));
    const Permanent* back = SsFind(s, 30);
    REQUIRE(back != nullptr);
    CHECK(back->controller_index == 0);
    CHECK(back->owner_index == 1);
    CHECK(back->entered_this_turn);
    for (const Card& e : s.exile) { CHECK(e.m_number != 30); }
    CHECK(SsFind(s, 5)->linked_exile_number == 0);
    CHECK(SsActs(s, Action::AbilityMode::ReturnExiledWithSelf).empty());
}

TEST_CASE("Gorgons Sisters our combat: the after-blockers exiles are every payable subset of Sisters' blockers")
{
    GameState s = SsDuel();
    s.active_player_index = 0;
    const int sis = SsPut(s, "Sisters of Stone Death", 5);
    SsMana(s, 2, 2);   // {B}{G} twice
    SsPut(s, "Llanowar Elves", kProjBase + 30, 1);
    SsPut(s, "Taunting Elf", kProjBase + 31, 1);
    const std::vector<int> atk{ sis };
    const std::vector<std::vector<int>> rows{ { kProjBase + 30, kProjBase + 31 } };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &rows;
    std::vector<Option> opts;
    opresp::ActiveCombatPartnerExiles(s, site, opts);
    CHECK(opts.size() == 3u);   // {30}, {31}, {30, 31}
    CHECK((opresp::ActiveWindows(s) & WindowBit(Window::AfterBlockers)) != 0);
    // Only one {B}{G}: the pair is not offered.
    GameState one = s;
    SsFind(one, 10)->tapped = true;   // one Swamp
    SsFind(one, 30)->tapped = true;   // one Forest
    std::vector<Option> o1;
    opresp::ActiveCombatPartnerExiles(one, site, o1);
    CHECK(o1.size() == 2u);
    // Paying the pair exiles both, linked to Sisters; Sisters stays.
    const Option* pair = nullptr;
    for (const Option& o : opts) { if (o.label.find(';') != std::string::npos) { pair = &o; } }
    REQUIRE(pair != nullptr);
    GameState g = s;
    pair->pay_active(g);
    CHECK(SsIdx(g, kProjBase + 30) < 0);
    CHECK(SsIdx(g, kProjBase + 31) < 0);
    CHECK(SsIdx(g, 5) >= 0);
    CHECK(ReturnExiledWithOptions(g, 5, false).size() == 2u);
    // The lookahead's fixed answer exiles both too (both payable).
    ctrlblock::Plan plan{ rows };
    CHECK(ctrlblock::SistersBlockAnswer(s, atk, plan).size() == 2u);
    CHECK(ctrlblock::SistersBlockAnswer(one, atk, plan).size() == 1u);
}

TEST_CASE("Gorgons Sisters duel crossing: Project keeps the link; the return crosses as Steal kStealFromExile")
{
    SsDef("Sisters of Stone Death");
    // The owner (o) exiled its real Llanowar Elves (the Exile crossed earlier); our state (r) holds the linked copy.
    GameState o = SsDuel();
    Card oc = SsCard("Llanowar Elves", 30);
    o.exile.push_back(oc);
    GameState r = SsDuel();
    SsPut(r, "Sisters of Stone Death", 5);
    SsMana(r, 3, 0);
    Card pc = SsCard("Llanowar Elves", kProjBase + 30);
    pc.m_staged_expiry = ExiledWithMarker(5, 1);
    r.exile.push_back(pc);
    const duel::Given g = duel::Project(r, duel::Snapshot(o));
    REQUIRE(g.exiled_with == std::vector<int>{ kProjBase + 30 });
    bool kept = false;
    for (const Card& e : r.exile) { if (e.m_number == kProjBase + 30) { kept = true; } }
    CHECK(kept);
    REQUIRE(ResolveReturnExiledWith(r, 0, 5, "Sisters of Stone Death", kProjBase + 30));
    const std::vector<duel::Msg> msgs = duel::Diff(r, g, duel::Channel::Full);
    int steals = 0;
    for (const duel::Msg& m : msgs)
    {
        if (m.kind != duel::MsgKind::Steal) { continue; }
        ++steals;
        CHECK(m.amount == duel::kStealFromExile);
        CHECK(m.number == 30);
    }
    CHECK(steals == 1);
    CHECK(duel::Apply(o, msgs));
    for (const Card& e : o.exile) { CHECK(e.m_number != 30); }
    bool lent = false;
    for (const Permanent& l : o.duel_lent) { if (l.card.m_number == 30) { lent = true; } }
    CHECK(lent);
}

TEST_CASE("Gorgons Sisters responder: the {B}{G} exile of the attacker our blocking Sisters blocks (after blockers)")
{
    SsDef("Sisters of Stone Death");
    GameState X = SsDuel();
    GameState own = SsDuel();
    const int atk_i = SsPut(X, "Llanowar Elves", 7, 0);
    SsPut(own, "Sisters of Stone Death", 50);
    SsMana(own, 1, 1, 60);
    for (const duel::PubPerm& pp : duel::Snapshot(own).perms) { X.battlefield.push_back(pp.perm); }
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterBlockers)) != 0);
    const std::vector<int> atk{ atk_i };
    const std::vector<std::vector<int>> rows{ { kProjBase + 50 } };
    duelresp::MenuCtx c;
    c.window = Window::AfterBlockers;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &rows;
    c.site = &site;
    std::vector<Option> m;
    opresp::Menu(c, m);
    const Option* ex = nullptr;
    for (const Option& o : m) { if (o.label.rfind("Sisters of Stone Death (exile) -> ", 0) == 0) { ex = &o; } }
    REQUIRE(ex != nullptr);
    GameState x2 = X;
    if (ex->pay_active) { ex->pay_active(x2); }
    REQUIRE(ex->resolve);
    ex->resolve(x2);
    CHECK(SsIdx(x2, 7) < 0);
    GameState o2 = own;
    if (ex->pay) { ex->pay(o2); }
    REQUIRE(ex->resolve_own);
    ex->resolve_own(o2);
    CHECK(ReturnExiledWithOptions(o2, 50, false) == std::vector<int>{ kProjBase + 7 });
}
