// WK engine items (docs/design/duel-idea-wk-engine.md; the White Knights stage-2 audit D1-D3):
//   D1 -- Dauntless Bodyguard: "As this creature enters, choose another creature you control. Sacrifice this creature:
//         The chosen creature gains indestructible until end of turn." The choice is a SEARCHED ETB axis
//         (EtbChoicePinsFor -> GuardChoicePinCandidates), live only in a duel (GuardChoiceLive, MTG_DUEL_BODYGUARD);
//         the sacrifice is a response option on both turns (opresp section 4c).
//   D2 -- Swords to Plowshares in a duel: a plain creature removal with a searched target (MTG_DUEL_SWORDS_CAST),
//         the goldfish Tainted Remedy gate unchanged.
//   D3 -- Silverblade Paladin's soulbond partner: a searched axis plus the decline (MTG_SOULBOND_DS_SEARCH), no longer
//         the provider's single highest-power pick.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelBase.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "deck/DeckLoader.h"
#include "core/DuelResponseHooks.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

namespace
{
const CardDefinition& WkDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

GameState WkFresh()
{
    WkDef("Plains");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;   // no land drop: keeps the plan space small
    for (int k = 0; k < 10; ++k)
    {
        Card c = WkDef("Plains").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}

// A duel side's state (duel::PrepareDuelState: GameState::duel_hex_search, the duel flag GuardChoiceLive reads).
GameState WkDuel()
{
    GameState s = WkFresh();
    duel::PrepareDuelState(s);
    return s;
}

int WkPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = WkDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

void WkHand(GameState& s, const std::string& name, int number)
{
    Card c = WkDef(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}

// An opposing creature as a duel projection carries it (no definition read).
int WkTheirs(GameState& s, const std::string& name, int number, int power, int toughness)
{
    Permanent p;
    p.card.m_name = name + " (opp)";
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_color_mask = 0;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = p.owner_index = 1;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

int WkIdx(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

const Action* WkCastOf(const TurnSolver::Plan& p, const std::string& name)
{
    for (const Action& a : p.actions)
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { return &a; } }
    return nullptr;
}

// White Knights' goldfish provider and its duel class.
const DecisionProvider& WkGold()
{
    static const DecisionProvider* g = []
    {
        const Decklist dl = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/White Knights/White Knights.cod"));
        return &DetectDecisionProvider(dl);
    }();
    return *g;
}
const DecisionProvider& WkDuelProvider()
{
    const DecisionProvider* d = duelprov::DuelProviderFor(WkGold(), duelprov::OpponentProfile{});
    REQUIRE(d != nullptr);
    return *d;
}

// Our state `own` and the other side's `X` holding our permanent as its projection (the test_gorgons_reaper shape).
void WkOurs(GameState& own, GameState& X, const std::string& name, int number, int guard_chosen = 0)
{
    const int i = WkPut(own, name, number);
    own.battlefield[static_cast<std::size_t>(i)].guard_chosen = guard_chosen;
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    { if (pp.perm.card.m_number == kProjBase + number) { X.battlefield.push_back(pp.perm); } }
}

std::vector<Option> WkMenu(const GameState& X, const GameState& own, const duelhook::PrioritySite& site)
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

const Option* WkLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}
}   // namespace

// ==== D2: Swords to Plowshares in a duel ============================================================================

TEST_CASE("WK-D2: the duel class offers Swords as a plain removal only on a REAL duel state; goldfish never")
{
    const DecisionProvider& duel = WkDuelProvider();
    GameState s = WkFresh();
    CHECK_FALSE(WkGold().OffersLifegainRemovalCast(s));
    CHECK_FALSE(duel.OffersLifegainRemovalCast(s));        // no opposing projection: a goldfish rollout of the duel class
    WkTheirs(s, "Bear", kProjBase + 5, 2, 2);
    CHECK_FALSE(WkGold().OffersLifegainRemovalCast(s));    // the goldfish provider keeps its Remedy rule
    CHECK(duel.OffersLifegainRemovalCast(s) == EnvOn("MTG_DUEL_SWORDS_CAST", true));
}

TEST_CASE("WK-D2: LifegainRemovalTargetLegal -- opposing creatures it can target, never our own")
{
    const CardDefinition& sw = WkDef("Swords to Plowshares");
    GameState s = WkFresh();
    const int own = WkPut(s, "Kor Duelist", 11);
    const int bear = WkTheirs(s, "Bear", kProjBase + 5, 2, 2);
    const int hex = WkTheirs(s, "Hexproof", kProjBase + 6, 1, 1);
    s.battlefield[static_cast<std::size_t>(hex)].card.AddKeyword(Keyword::Hexproof);
    const int pro = WkTheirs(s, "Emrakul", kProjBase + 7, 15, 15);
    s.battlefield[static_cast<std::size_t>(pro)].card.AddKeyword(Keyword::ProtectionFromColoredSpells);
    CHECK_FALSE(LifegainRemovalTargetLegal(s, 0, sw, s.battlefield[static_cast<std::size_t>(own)]));
    CHECK(LifegainRemovalTargetLegal(s, 0, sw, s.battlefield[static_cast<std::size_t>(bear)]));
    CHECK_FALSE(LifegainRemovalTargetLegal(s, 0, sw, s.battlefield[static_cast<std::size_t>(hex)]));
    CHECK_FALSE(LifegainRemovalTargetLegal(s, 0, sw, s.battlefield[static_cast<std::size_t>(pro)]));
    CHECK(HasLifegainRemovalDuelTarget(s, 0, sw));
    CHECK(LifegainRemovalPinnedIndex(s, 0, sw, kProjBase + 5) == bear);
    CHECK(LifegainRemovalPinnedIndex(s, 0, sw, kProjBase + 6) == -1);   // not a legal target -> the spell does nothing
    CHECK(LifegainRemovalPinnedIndex(s, 0, sw, kProjBase + 99) == -1);  // gone
    CHECK(LifegainRemovalPinnedIndex(s, 0, sw, 0) == -1);
}

TEST_CASE("WK-D2: a duel main phase fans Swords over every legal opposing creature; the rollout exiles the pinned one")
{
    if (!EnvOn("MTG_DUEL_SWORDS_CAST", true)) { return; }
    GameState s = WkFresh();
    s.m_provider = &WkDuelProvider();
    WkPut(s, "Plains", 1);
    WkHand(s, "Swords to Plowshares", 20);
    WkTheirs(s, "Bear", kProjBase + 5, 2, 2);
    WkTheirs(s, "Giant", kProjBase + 6, 4, 4);
    std::set<int> targets;
    TurnSolver::Plan giant;
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = WkCastOf(p, "Swords to Plowshares");
        if (a == nullptr) { continue; }
        targets.insert(a->enchant_target);
        if (a->enchant_target == kProjBase + 6) { giant = p; found = true; }
    }
    CHECK(targets == std::set<int>{ kProjBase + 5, kProjBase + 6 });   // the target is searched, never one pick
    REQUIRE(found);
    GameState t = s;
    TurnSolver::ApplyPlan(t, giant, true);
    CHECK(WkIdx(t, kProjBase + 6) < 0);        // exiled
    CHECK(WkIdx(t, kProjBase + 5) >= 0);       // the other one untouched
    CHECK(t.players[1].life == 24);            // its controller gains life equal to its power (the printed rider)
}

TEST_CASE("WK-D2: goldfish keeps the Tainted Remedy gate (no Swords cast against a creature without the enabler)")
{
    GameState s = WkFresh();
    s.m_provider = &WkGold();
    WkPut(s, "Plains", 1);
    WkHand(s, "Swords to Plowshares", 20);
    WkTheirs(s, "Bear", kProjBase + 5, 2, 2);
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    { CHECK(WkCastOf(p, "Swords to Plowshares") == nullptr); }
}

// ==== D3: Silverblade Paladin's partner ==============================================================================

TEST_CASE("WK-D3: Silverblade's partner is a searched axis -- every unpaired creature plus the decline")
{
    if (!EnvOn("MTG_SOULBOND_DS_SEARCH", true)) { return; }
    const CardDefinition& sb = WkDef("Silverblade Paladin");
    CHECK(SoulbondPartnerSearched(sb.params));
    GameState s = WkFresh();
    WkPut(s, "Kor Duelist", 11);
    WkPut(s, "Knight of Meadowgrain", 12);
    WkHand(s, "Silverblade Paladin", 20);
    std::vector<int> pins = TurnSolver::EtbChoicePinsFor(s, 0, sb);
    std::sort(pins.begin(), pins.end());
    CHECK(pins == std::vector<int>{ 11, 12, kSoulbondDeclinePin });   // its own hand card is not a candidate
    WkHand(s, "Silverblade Paladin", 21);                              // a SECOND copy is a real (cast-first) partner
    pins = TurnSolver::EtbChoicePinsFor(s, 0, sb);
    CHECK(std::find(pins.begin(), pins.end(), 20) != pins.end());
}

TEST_CASE("WK-D3: a pinned Silverblade cast pairs with the pinned creature, not the highest power")
{
    if (!EnvOn("MTG_SOULBOND_DS_SEARCH", true)) { return; }
    GameState s = WkFresh();
    for (int k = 0; k < 3; ++k) { WkPut(s, "Plains", 1 + k); }
    WkPut(s, "Kor Duelist", 11);              // 1 power
    WkPut(s, "Knight of Meadowgrain", 12);    // 2 power: the provider's old single pick
    WkHand(s, "Silverblade Paladin", 20);
    std::set<int> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = WkCastOf(p, "Silverblade Paladin");
        if (a == nullptr) { continue; }
        pins.insert(a->chosen_x);
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, true);
        const int si = WkIdx(t, 20);
        REQUIRE(si >= 0);
        if (a->chosen_x == kSoulbondDeclinePin) { CHECK(t.battlefield[static_cast<std::size_t>(si)].paired_with == 0); }
        else { CHECK(t.battlefield[static_cast<std::size_t>(si)].paired_with == a->chosen_x); }
    }
    CHECK(pins == std::set<int>{ 11, 12, kSoulbondDeclinePin });
}

// ==== D1: Dauntless Bodyguard ========================================================================================

TEST_CASE("WK-D1: the choice is live only in a duel; goldfish makes none (byte-identical)")
{
    const CardDefinition& bg = WkDef("Dauntless Bodyguard");
    CHECK(bg.params.as_enters_choose_guarded_creature);
    GameState g = WkFresh();
    WkPut(g, "Knight of Meadowgrain", 12);
    const int gi = WkPut(g, "Dauntless Bodyguard", 30);
    CHECK(TurnSolver::EtbChoicePinsFor(g, 0, bg).empty());
    EtbChooseGuardedCreature(g, 0, gi, bg, 12);
    CHECK(g.battlefield[static_cast<std::size_t>(gi)].guard_chosen == 0);
}

TEST_CASE("WK-D1: the duel pin list is every own creature (identity-folded) plus creature cards in hand")
{
    if (!EnvOn("MTG_DUEL_BODYGUARD", true)) { return; }
    const CardDefinition& bg = WkDef("Dauntless Bodyguard");
    GameState s = WkDuel();
    WkPut(s, "Kor Duelist", 11);
    WkPut(s, "Kor Duelist", 13);              // interchangeable with #11: one pin
    WkPut(s, "Knight of Meadowgrain", 12);
    WkHand(s, "Dauntless Bodyguard", 30);     // the card being cast: not a candidate
    WkHand(s, "Silverblade Paladin", 20);     // a creature the plan may cast first
    std::vector<int> pins = TurnSolver::EtbChoicePinsFor(s, 0, bg);
    std::sort(pins.begin(), pins.end());
    CHECK(pins == std::vector<int>{ 11, 12, 20 });
}

TEST_CASE("WK-D1: EtbChooseGuardedCreature honours a legal pin, falls back on an illegal one, never picks itself")
{
    if (!EnvOn("MTG_DUEL_BODYGUARD", true)) { return; }
    const CardDefinition& bg = WkDef("Dauntless Bodyguard");
    {
        GameState s = WkDuel();
        WkPut(s, "Kor Duelist", 11);
        WkPut(s, "Knight of Meadowgrain", 12);
        const int gi = WkPut(s, "Dauntless Bodyguard", 30);
        EtbChooseGuardedCreature(s, 0, gi, bg, 11);
        CHECK(s.battlefield[static_cast<std::size_t>(gi)].guard_chosen == 11);
        CHECK(GuardChosenIndex(s.battlefield[static_cast<std::size_t>(gi)], s) == WkIdx(s, 11));
    }
    {
        GameState s = WkDuel();
        WkPut(s, "Kor Duelist", 11);
        const int gi = WkPut(s, "Dauntless Bodyguard", 30);
        EtbChooseGuardedCreature(s, 0, gi, bg, 999);   // a hand card the plan did not cast: the default
        CHECK(s.battlefield[static_cast<std::size_t>(gi)].guard_chosen == 11);
    }
    {
        GameState s = WkDuel();
        const int gi = WkPut(s, "Dauntless Bodyguard", 30);
        EtbChooseGuardedCreature(s, 0, gi, bg, 30);    // "another creature": nothing to choose
        CHECK(s.battlefield[static_cast<std::size_t>(gi)].guard_chosen == 0);
    }
    {   // The enter cascade reaches it (FireOwnEtbTriggers' etb_kx is the cast's chosen_x).
        GameState s = WkDuel();
        WkPut(s, "Kor Duelist", 11);
        WkPut(s, "Knight of Meadowgrain", 12);
        const int gi = WkPut(s, "Dauntless Bodyguard", 30);
        FireOwnEtbTriggers(s, 0, gi, "", 12);
        CHECK(s.battlefield[static_cast<std::size_t>(WkIdx(s, 30))].guard_chosen == 12);
    }
}

TEST_CASE("WK-D1: GuardChosenIndex is read-time verified (left the battlefield / changed controller -> none)")
{
    GameState s = WkDuel();
    WkPut(s, "Kor Duelist", 11);
    const int gi = WkPut(s, "Dauntless Bodyguard", 30);
    s.battlefield[static_cast<std::size_t>(gi)].guard_chosen = 11;
    CHECK(GuardChosenIndex(s.battlefield[static_cast<std::size_t>(gi)], s) == WkIdx(s, 11));
    s.battlefield[static_cast<std::size_t>(WkIdx(s, 11))].controller_index = 1;
    CHECK(GuardChosenIndex(s.battlefield[static_cast<std::size_t>(WkIdx(s, 30))], s) == -1);
    s.battlefield.erase(s.battlefield.begin() + WkIdx(s, 11));
    CHECK(GuardChosenIndex(s.battlefield[static_cast<std::size_t>(WkIdx(s, 30))], s) == -1);
}

TEST_CASE("WK-D1: a Bolt at the chosen creature is answered by the Bodyguard's sacrifice; a Bolt at our face is not")
{
    GameState own = WkDuel(), X = WkDuel();
    WkOurs(own, X, "Knight of Meadowgrain", 12);
    WkOurs(own, X, "Dauntless Bodyguard", 30, /*guard_chosen=*/12);
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = WkDef("Lightning Bolt").card;
    e.source.m_number = 60;
    e.controller_index = 0;
    Target t;
    t.type = Target::Type::Permanent;
    t.permanent_index = WkIdx(X, kProjBase + 12);
    e.targets.push_back(t);
    duelhook::PrioritySite site;
    site.window = Window::AfterCast;
    site.spell = &e;
    const std::vector<Option> m = WkMenu(X, own, site);
    const Option* o = WkLabelled(m, "Dauntless Bodyguard sacrificed");
    REQUIRE(o != nullptr);
    REQUIRE(o->pay);
    REQUIRE(o->pay_active);
    REQUIRE(o->resolve);
    GameState own2 = own, x2 = X;
    o->pay(own2);
    CHECK(WkIdx(own2, 30) < 0);                 // the Bodyguard is the cost
    o->pay_active(x2);
    CHECK(WkIdx(x2, kProjBase + 30) < 0);
    o->resolve(x2);
    const int ki = WkIdx(x2, kProjBase + 12);
    REQUIRE(ki >= 0);
    CHECK(x2.battlefield[static_cast<std::size_t>(ki)].temp_indestructible);
    {   // A Bolt at our face: nothing to protect.
        StackEntry f = e;
        f.targets.clear();
        Target pt;
        pt.type = Target::Type::Player;
        pt.player_index = 1;
        f.targets.push_back(pt);
        duelhook::PrioritySite s2;
        s2.window = Window::AfterCast;
        s2.spell = &f;
        CHECK(WkLabelled(WkMenu(X, own, s2), "Dauntless Bodyguard sacrificed") == nullptr);
    }
}

TEST_CASE("WK-D1: our attacking chosen creature blocked by a killer is offered the sacrifice; a harmless block is not")
{
    GameState X = WkDuel();
    WkPut(X, "Kor Duelist", 11);                       // 1/1, attacking
    X.battlefield[static_cast<std::size_t>(WkIdx(X, 11))].tapped = true;
    const int gi = WkPut(X, "Dauntless Bodyguard", 30);
    X.battlefield[static_cast<std::size_t>(gi)].guard_chosen = 11;
    WkTheirs(X, "Big Blocker", kProjBase + 50, 3, 3);
    WkTheirs(X, "Wall", kProjBase + 51, 0, 4);
    CHECK((opresp::ActiveWindows(X) & duelhook::WindowBit(Window::AfterBlockers)) != 0u);
    const std::vector<int> atk{ WkIdx(X, 11) };
    {
        const std::vector<std::vector<int>> blocks{ { kProjBase + 50 } };
        duelhook::PrioritySite site;
        site.window = Window::AfterBlockers;
        site.atk_idx = &atk;
        site.blocks = &blocks;
        std::vector<Option> out;
        opresp::GuardActiveOptions(X, site, out);
        REQUIRE(out.size() == 1u);
        GameState x2 = X;
        REQUIRE(out[0].pay_active);
        out[0].pay_active(x2);
        CHECK(WkIdx(x2, 30) < 0);
        REQUIRE(out[0].resolve);
        out[0].resolve(x2);
        CHECK(x2.battlefield[static_cast<std::size_t>(WkIdx(x2, 11))].temp_indestructible);
    }
    {
        const std::vector<std::vector<int>> blocks{ { kProjBase + 51 } };   // 0 power: nothing to save it from
        duelhook::PrioritySite site;
        site.window = Window::AfterBlockers;
        site.atk_idx = &atk;
        site.blocks = &blocks;
        std::vector<Option> out;
        opresp::GuardActiveOptions(X, site, out);
        CHECK(out.empty());
    }
    {   // Already indestructible: the grant adds nothing.
        GameState x3 = X;
        x3.battlefield[static_cast<std::size_t>(WkIdx(x3, 11))].temp_indestructible = true;
        const std::vector<std::vector<int>> blocks{ { kProjBase + 50 } };
        duelhook::PrioritySite site;
        site.window = Window::AfterBlockers;
        site.atk_idx = &atk;
        site.blocks = &blocks;
        std::vector<Option> out;
        opresp::GuardActiveOptions(x3, site, out);
        CHECK(out.empty());
    }
}
