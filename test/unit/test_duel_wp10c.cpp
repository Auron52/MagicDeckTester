// WP10c (docs/design/duel-audit-round2.md R2-14, WP10): the opponents' response menus on the other side's turn
// (ai/duel/OpponentResponses.h). Per window and per card: Aether Vial and Incandescent Soulstoke puts, instant burn
// (Lightning Bolt, Lightning Helix, Searing Blood, Skullcrack, Needle Drop, Fireblast, Shard Volley), Pyrohemia and
// Grim Lavamancer; the windows a side names; the prunes; and that an action's three closures agree (what `pay` taps in
// our state is what `pay_active` taps in X's).
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "ai/duel/MerfolkDuel.h"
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
using duelhook::WindowBit;
using duelresp::Option;

void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// A permanent of ours (the responder: player 0 of `own`) and its projection in X's state (controller 1).
Permanent& Ours(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false, int charge = 0)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.tapped = tapped;
    p.charge_counters = charge;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    { if (pp.perm.card.m_number == kProjBase + number) { X.battlefield.push_back(pp.perm); } }
    return own.battlefield.back();
}

// X's own creature (player 0 of X's state).
Permanent& Theirs(GameState& X, const std::string& name, int number, int power, int toughness)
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
    return X.battlefield.back();
}

std::vector<Option> MenuAt(const GameState& X, const GameState& own, Window w, const duelhook::PrioritySite* site = nullptr)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite def;
    def.window = w;
    c.site = site != nullptr ? site : &def;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* Labelled(const std::vector<Option>& m, const std::string& label)
{
    for (const Option& o : m) { if (o.label == label) { return &o; } }
    return nullptr;
}

std::string Labels(const std::vector<Option>& m)
{
    std::string s;
    for (const Option& o : m) { s += o.label + "; "; }
    return s;
}

bool Tapped(const GameState& s, int number)
{
    const int i = Find(s, number);
    return i >= 0 && s.battlefield[static_cast<std::size_t>(i)].tapped;
}

// Apply an option the way the driver does on X's state (pay_active, resolve, the creature SBA) and on ours (pay).
void Take(const Option& o, GameState& X, GameState& own)
{
    if (o.pay_active) { o.pay_active(X); }
    if (o.resolve) { o.resolve(X); }
    (void)SbaKillDeadCreatures(X, "unit");
    if (o.pay) { o.pay(own); }
}
}  // namespace

TEST_CASE("Duel WP10c: Aether Vial puts a creature of matching mana value -- a flash blocker after attackers, a deploy "
          "at the end step; the projection enters X's state and the Vial is tapped on both sides")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Aether Vial", 5, /*tapped=*/false, /*charge=*/2);
    own.players[0].hand.push_back(Real("Silvergill Adept", 11));     // MV 2
    own.players[0].hand.push_back(Real("Kumena's Speaker", 12));      // MV 1: wrong level
    own.players[0].hand.push_back(Real("Phantasmal Image", 13));      // MV 2, copies on entering: not offered yet
    own.players[0].library.push_back(Real("Island", 40));             // Silvergill's enter draw
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterAttackers)) != 0u);
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    Theirs(X, "Attacker", 1, 2, 2);
    const std::vector<int> atk{ Find(X, 1) };
    duelhook::PrioritySite site;
    site.window = Window::AfterAttackers;
    site.atk_idx = &atk;
    const std::vector<Option> m = MenuAt(X, own, Window::AfterAttackers, &site);
    INFO(Labels(m));
    REQUIRE(m.size() == 1u);
    CHECK(m[0].label == "Aether Vial -> Silvergill Adept");
    CHECK(m[0].answerable);   // an activated ability: X may answer it
    // No attack, no after-attackers put (nothing to block); always at the end step.
    duelhook::PrioritySite none;
    none.window = Window::AfterAttackers;
    const std::vector<int> no_atk;
    none.atk_idx = &no_atk;
    CHECK(MenuAt(X, own, Window::AfterAttackers, &none).empty());
    CHECK(MenuAt(X, own, Window::EndStep).size() == 1u);
    CHECK(MenuAt(X, own, Window::BeginCombat).empty());
    GameState x2 = X, own2 = own;
    Take(m[0], x2, own2);
    CHECK(Tapped(x2, kProjBase + 5));
    const int pi = Find(x2, kProjBase + 11);
    REQUIRE(pi >= 0);
    CHECK(x2.battlefield[static_cast<std::size_t>(pi)].controller_index == 1);
    CHECK(x2.battlefield[static_cast<std::size_t>(pi)].card.IsCreature());
    CHECK(Tapped(own2, 5));
    const int oi = Find(own2, 11);
    REQUIRE(oi >= 0);
    CHECK(own2.battlefield[static_cast<std::size_t>(oi)].entered_this_turn);   // untaps with us: it attacks next turn
    CHECK(own2.players[0].hand.size() == 3u);   // Speaker, Image, and Silvergill's enter draw
    // A tapped Vial (or one whose projection X removed) offers nothing.
    GameState x3 = X;
    x3.battlefield.erase(x3.battlefield.begin() + Find(x3, kProjBase + 5));
    CHECK(MenuAt(x3, own, Window::EndStep).empty());
}

TEST_CASE("Duel WP10c: a Vial put after blockers is offered only for a lord, and the lord's pump reaches the blocking "
          "projections in X's state")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Aether Vial", 5, false, 2);
    Ours(own, X, "Silvergill Adept", 7);
    own.players[0].hand.push_back(Real("Merfolk Mistbinder", 11));   // a Merfolk lord, MV 2
    own.players[0].hand.push_back(Real("Tide Shaper", 12));          // MV 2, no pump
    Theirs(X, "Attacker", 1, 3, 3);
    const std::vector<int> atk{ Find(X, 1) };
    const std::vector<std::vector<int>> blocks{ { kProjBase + 7 } };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    const std::vector<Option> m = MenuAt(X, own, Window::AfterBlockers, &site);
    INFO(Labels(m));
    REQUIRE(m.size() == 1u);
    CHECK(m[0].label == "Aether Vial -> Merfolk Mistbinder");
    const int bi = Find(X, kProjBase + 7);
    const int p0 = X.battlefield[static_cast<std::size_t>(bi)].card.m_power.value_or(0);
    GameState x2 = X, own2 = own;
    Take(m[0], x2, own2);
    const int bj = Find(x2, kProjBase + 7);
    REQUIRE(bj >= 0);
    CHECK(x2.battlefield[static_cast<std::size_t>(bj)].card.m_power.value_or(0) == p0 + 1);
    // No block: no after-blockers put at all.
    const std::vector<std::vector<int>> unblocked{ {} };
    site.blocks = &unblocked;
    CHECK(MenuAt(X, own, Window::AfterBlockers, &site).empty());
}

TEST_CASE("Duel WP10c: Incandescent Soulstoke puts an Elemental after attackers only, for {1}{R}; the projection is "
          "sacrificed at this turn's end step")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Incandescent Soulstoke", 5);
    Ours(own, X, "Mountain", 20);
    Ours(own, X, "Mountain", 21);
    own.players[0].hand.push_back(Real("Brushfire Elemental", 11));
    own.players[0].hand.push_back(Real("Lightning Bolt", 12));   // not an Elemental
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterAttackers)) != 0u);
    Theirs(X, "Attacker", 1, 2, 2);
    const std::vector<int> atk{ Find(X, 1) };
    duelhook::PrioritySite site;
    site.window = Window::AfterAttackers;
    site.atk_idx = &atk;
    const std::vector<Option> m = MenuAt(X, own, Window::AfterAttackers, &site);
    INFO(Labels(m));
    const Option* o = Labelled(m, "Incandescent Soulstoke -> Brushfire Elemental");
    REQUIRE(o != nullptr);
    GameState x2 = X, own2 = own;
    Take(*o, x2, own2);
    CHECK(Tapped(x2, kProjBase + 5));
    CHECK(Tapped(x2, kProjBase + 20));
    CHECK(Tapped(x2, kProjBase + 21));
    const int pi = Find(x2, kProjBase + 11);
    REQUIRE(pi >= 0);
    CHECK(static_cast<bool>(x2.battlefield[static_cast<std::size_t>(pi)].sac_at_end_step));
    CHECK(Find(own2, 11) >= 0);
    CHECK(Tapped(own2, 5));
    // A summoning-sick Soulstoke cannot tap; no put at the end step.
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "Incandescent Soulstoke -> Brushfire Elemental") == nullptr);
    GameState own3 = own;
    own3.battlefield[static_cast<std::size_t>(Find(own3, 5))].entered_this_turn = true;
    CHECK(Labelled(MenuAt(X, own3, Window::AfterAttackers, &site), "Incandescent Soulstoke -> Brushfire Elemental")
          == nullptr);
}

TEST_CASE("Duel WP10c: a Vial-put Flamekin Harbinger's tutor is a branched axis (one option per candidate name), "
          "never the provider's unbranched front")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Aether Vial", 5, /*tapped=*/false, /*charge=*/1);
    own.players[0].hand.push_back(Real("Flamekin Harbinger", 11));
    own.players[0].library.push_back(Real("Mountain", 40));
    own.players[0].library.push_back(Real("Mossborn Hydra", 41));
    own.players[0].library.push_back(Real("Brushfire Elemental", 42));
    own.players[0].library.push_back(Real("Brushfire Elemental", 43));   // a second copy: one option per NAME
    const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
    INFO(Labels(m));
    const Option* hy = Labelled(m, "Aether Vial -> Flamekin Harbinger (tutor Mossborn Hydra)");
    const Option* br = Labelled(m, "Aether Vial -> Flamekin Harbinger (tutor Brushfire Elemental)");
    REQUIRE(hy != nullptr);
    REQUIRE(br != nullptr);
    int harb = 0;
    for (const Option& o : m) { if (o.label.rfind("Aether Vial -> Flamekin Harbinger", 0) == 0) { ++harb; } }
    CHECK(harb >= 2);
    CHECK(harb <= 3);   // the two names, plus the decline when the search is optional
    for (const auto& [opt, want] : { std::pair<const Option*, const char*>{ hy, "Mossborn Hydra" },
                                     std::pair<const Option*, const char*>{ br, "Brushfire Elemental" } })
    {
        GameState x2 = X, own2 = own;
        Take(*opt, x2, own2);
        CHECK(Find(own2, 11) >= 0);
        REQUIRE(!own2.players[0].library.empty());
        CHECK(own2.players[0].library.front().m_name.str() == want);
    }
}

TEST_CASE("Duel WP10c: Lightning Bolt -- a lethal attacker in combat, X's face only at the end step; the mana is tapped "
          "on both sides and the card goes to our graveyard")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Mountain", 20);
    own.players[0].hand.push_back(Real("Lightning Bolt", 12));
    own.players[0].hand.push_back(Real("Lightning Bolt", 13));   // the same card twice: one set of options
    CHECK(opresp::Windows(own) != 0u);
    Theirs(X, "Small", 1, 2, 2);
    Theirs(X, "Big", 2, 5, 5);      // not killed by 3: not a target in combat unless blocked
    Theirs(X, "Home", 3, 2, 2);     // not attacking: waits for the end step
    const std::vector<int> atk{ Find(X, 1), Find(X, 2) };
    duelhook::PrioritySite site;
    site.window = Window::AfterAttackers;
    site.atk_idx = &atk;
    std::vector<Option> m = MenuAt(X, own, Window::AfterAttackers, &site);
    INFO(Labels(m));
    REQUIRE(m.size() == 1u);
    CHECK(m[0].label == "Lightning Bolt -> Small");
    // After blockers a blocked attacker is a target even when 3 does not kill it alone.
    const std::vector<std::vector<int>> blocks{ {}, { kProjBase + 99 } };
    site.window = Window::AfterBlockers;
    site.blocks = &blocks;
    m = MenuAt(X, own, Window::AfterBlockers, &site);
    CHECK(Labelled(m, "Lightning Bolt -> Big") != nullptr);
    CHECK(Labelled(m, "Lightning Bolt -> Small") != nullptr);
    CHECK(Labelled(m, "Lightning Bolt -> face") == nullptr);
    // The end step: the face and every creature it kills.
    m = MenuAt(X, own, Window::EndStep);
    CHECK(Labelled(m, "Lightning Bolt -> face") != nullptr);
    CHECK(Labelled(m, "Lightning Bolt -> Small") != nullptr);
    CHECK(Labelled(m, "Lightning Bolt -> Home") != nullptr);
    CHECK(Labelled(m, "Lightning Bolt -> Big") == nullptr);
    GameState x2 = X, own2 = own;
    Take(*Labelled(m, "Lightning Bolt -> face"), x2, own2);
    CHECK(x2.players[0].life == 17);
    CHECK(Tapped(x2, kProjBase + 20));
    CHECK(Tapped(own2, 20));
    CHECK(own2.players[0].hand.size() == 1u);
    CHECK(own2.players[0].graveyard.size() == 1u);
    GameState x3 = X, own3 = own;
    Take(*Labelled(m, "Lightning Bolt -> Home"), x3, own3);
    CHECK(Find(x3, 3) < 0);   // dead
    // No untapped red source: nothing.
    GameState own4 = own;
    own4.battlefield[static_cast<std::size_t>(Find(own4, 20))].tapped = true;
    CHECK(MenuAt(X, own4, Window::EndStep).empty());
    // Our land tapped in X's state (spent at an earlier window this turn): nothing either.
    GameState x4 = X;
    x4.battlefield[static_cast<std::size_t>(Find(x4, kProjBase + 20))].tapped = true;
    CHECK(MenuAt(x4, own, Window::EndStep).empty());
}

TEST_CASE("Duel WP10c: Searing Blood, Lightning Helix, Skullcrack and Needle Drop resolve as printed")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Mountain", 20);
    Ours(own, X, "Mountain", 21);
    Ours(own, X, "Plains", 22);
    own.players[0].hand.push_back(Real("Searing Blood", 12));
    own.players[0].hand.push_back(Real("Lightning Helix", 13));
    own.players[0].hand.push_back(Real("Skullcrack", 14));
    own.players[0].hand.push_back(Real("Needle Drop", 15));
    own.players[0].library.push_back(Real("Mountain", 40));
    Theirs(X, "Two", 1, 2, 2);
    const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
    INFO(Labels(m));
    // Searing Blood: creature only, kills it, then 3 to its controller.
    CHECK(Labelled(m, "Searing Blood -> face") == nullptr);
    {
        GameState x2 = X, own2 = own;
        Take(*Labelled(m, "Searing Blood -> Two"), x2, own2);
        CHECK(Find(x2, 1) < 0);
        CHECK(x2.players[0].life == 17);
    }
    {
        GameState x2 = X, own2 = own;
        Take(*Labelled(m, "Lightning Helix -> face"), x2, own2);
        CHECK(x2.players[0].life == 17);
        CHECK(x2.players[1].life == 23);   // our gain, in X's view (crosses through the channel)
    }
    {
        GameState x2 = X, own2 = own;
        REQUIRE(Labelled(m, "Skullcrack -> Two") == nullptr);   // player only
        Take(*Labelled(m, "Skullcrack -> face"), x2, own2);
        CHECK(x2.players[0].life == 17);
        CHECK(x2.players_cant_gain_life_this_turn);
        CHECK(x2.damage_cant_be_prevented_this_turn);
    }
    // Needle Drop: only a target dealt damage this turn.
    CHECK(Labelled(m, "Needle Drop -> face") == nullptr);
    CHECK(Labelled(m, "Needle Drop -> Two") == nullptr);
    GameState xd = X;
    xd.battlefield[static_cast<std::size_t>(Find(xd, 1))].damage = 1;
    xd.MarkPlayerDealtDamage(0, 2);
    const std::vector<Option> md = MenuAt(xd, own, Window::EndStep);
    INFO(Labels(md));
    REQUIRE(Labelled(md, "Needle Drop -> face") != nullptr);
    REQUIRE(Labelled(md, "Needle Drop -> Two") != nullptr);
    GameState x2 = xd, own2 = own;
    Take(*Labelled(md, "Needle Drop -> Two"), x2, own2);
    CHECK(Find(x2, 1) < 0);
    CHECK(own2.players[0].hand.size() == 4u);   // three left + the draw
}

TEST_CASE("Duel WP10c: Fireblast's alternative cost sacrifices two Mountains (tapped ones first); Shard Volley "
          "sacrifices a land; a land-sacrificing face shot is offered only when it kills")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Mountain", 20, /*tapped=*/true);
    Ours(own, X, "Mountain", 21, true);
    Ours(own, X, "Mountain", 22, false);
    own.players[0].hand.push_back(Real("Fireblast", 12));
    // A land-sacrificing face shot that does not kill is not offered (the sac-land hold); at 4 life it is.
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "Fireblast (sacrificing two Mountains) -> face") == nullptr);
    X.players[0].life = 4;
    const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
    INFO(Labels(m));
    const Option* o = Labelled(m, "Fireblast (sacrificing two Mountains) -> face");
    REQUIRE(o != nullptr);
    GameState x2 = X, own2 = own;
    Take(*o, x2, own2);
    CHECK(x2.players[0].life == 0);
    CHECK(Find(own2, 20) < 0);
    CHECK(Find(own2, 21) < 0);
    CHECK(Find(own2, 22) >= 0);   // the untapped one kept
    CHECK_FALSE(Tapped(own2, 22));
    GameState own3 = Fresh(), X3 = Fresh();
    Ours(own3, X3, "Mountain", 20);
    Ours(own3, X3, "Mountain", 21);
    own3.players[0].hand.push_back(Real("Shard Volley", 12));
    CHECK(Labelled(MenuAt(X3, own3, Window::EndStep), "Shard Volley -> face") == nullptr);
    X3.players[0].life = 3;
    const std::vector<Option> m3 = MenuAt(X3, own3, Window::EndStep);
    INFO(Labels(m3));
    const Option* v = Labelled(m3, "Shard Volley -> face");
    REQUIRE(v != nullptr);
    GameState x4 = X3, own4 = own3;
    Take(*v, x4, own4);
    CHECK(x4.players[0].life == 0);
    // One Mountain paid the {R} and was then sacrificed (the tapped one first); the other is untouched.
    int lands = 0, untapped = 0;
    for (const Permanent& p : own4.battlefield) { if (p.card.IsLand()) { ++lands; untapped += p.tapped ? 0 : 1; } }
    CHECK(lands == 1);
    CHECK(untapped == 1);
}

TEST_CASE("Duel WP10c: Pyrohemia -- k activations for k up to our red mana, after blockers and at the end step")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Pyrohemia", 5);
    Ours(own, X, "Mountain", 20);
    Ours(own, X, "Mountain", 21);
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    Theirs(X, "Two", 1, 2, 2);
    const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
    INFO(Labels(m));
    REQUIRE(Labelled(m, "Pyrohemia x1") != nullptr);
    REQUIRE(Labelled(m, "Pyrohemia x2") != nullptr);
    CHECK(Labelled(m, "Pyrohemia x3") == nullptr);
    GameState x2 = X, own2 = own;
    Take(*Labelled(m, "Pyrohemia x2"), x2, own2);
    CHECK(Find(x2, 1) < 0);
    CHECK(x2.players[0].life == 18);
    CHECK(x2.players[1].life == 18);   // each player: crosses to us as damage through the channel
    CHECK(Tapped(own2, 20));
    CHECK(Tapped(own2, 21));
    CHECK(MenuAt(X, own, Window::BeginCombat).empty());
}

TEST_CASE("Duel WP10c: Grim Lavamancer -- {R}, {T}, two graveyard cards: 2 to any target; not while summoning sick")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Grim Lavamancer", 5);
    Ours(own, X, "Mountain", 20);
    own.players[0].graveyard.push_back(Real("Lightning Bolt", 30));
    own.players[0].graveyard.push_back(Real("Lava Spike", 31));
    own.players[0].graveyard.push_back(Real("Rift Bolt", 32));
    Theirs(X, "Two", 1, 2, 2);
    const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
    INFO(Labels(m));
    REQUIRE(Labelled(m, "Grim Lavamancer -> face") != nullptr);
    REQUIRE(Labelled(m, "Grim Lavamancer -> Two") != nullptr);
    GameState x2 = X, own2 = own;
    Take(*Labelled(m, "Grim Lavamancer -> face"), x2, own2);
    CHECK(x2.players[0].life == 18);
    CHECK(Tapped(x2, kProjBase + 5));
    CHECK(Tapped(own2, 5));
    CHECK(own2.players[0].graveyard.size() == 1u);
    GameState own3 = own;
    own3.battlefield[static_cast<std::size_t>(Find(own3, 5))].entered_this_turn = true;
    CHECK(MenuAt(X, own3, Window::EndStep).empty());
    GameState own4 = own;
    own4.players[0].graveyard.resize(1);
    CHECK(MenuAt(X, own4, Window::EndStep).empty());
}

TEST_CASE("Duel Midrange Burn: Price of Progress is an end-step response and damages both players by their nonbasics")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    own.players[0].hand.push_back(Real("Price of Progress", 30));
    Ours(own, X, "Mountain", 20);
    Ours(own, X, "Mountain", 21);
    Ours(own, X, "Fiery Islet", 22, /*tapped=*/true);
    Permanent nonbasic;
    nonbasic.card = Real("Botanical Sanctum", 1);
    nonbasic.controller_index = 0;
    nonbasic.owner_index = 0;
    X.battlefield.push_back(nonbasic);
    for (int n : {2, 3})
    {
        Permanent island;
        island.card = Real("Island", n);
        island.controller_index = 0;
        island.owner_index = 0;
        X.battlefield.push_back(island);
    }
    X.players[0].hand.push_back(Real("Counterspell", 31));
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    CHECK(Labelled(MenuAt(X, own, Window::AfterAttackers), "Price of Progress -> each player") == nullptr);
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* price = Labelled(menu, "Price of Progress -> each player");
    INFO(Labels(menu));
    REQUIRE(price != nullptr);
    duelresp::CounterCtx answer;
    answer.active = &X;
    answer.answering = price;
    answer.responder = &own;
    std::vector<Option> counters;
    opresp::Answers(answer, counters);
    CHECK(Labelled(counters, "Counterspell -> Price of Progress") != nullptr);
    const GameState holding = own;
    Take(*price, X, own);
    CHECK(X.players[0].life == 18);   // Botanical Sanctum
    CHECK(X.players[1].life == 18);   // projected Fiery Islet
    CHECK(own.players[0].hand.empty());
    CHECK(own.players[0].graveyard.size() == 1u);
    CHECK(own.players[0].graveyard.front().m_name.str() == "Price of Progress");

    GameState no_nonbasic = Fresh();
    CHECK(Labelled(MenuAt(no_nonbasic, holding, Window::EndStep), "Price of Progress -> each player") == nullptr);
}

TEST_CASE("Duel Midrange Burn: off-turn Searing Blaze searches paired targets and reads live landfall")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    own.players[0].hand.push_back(Real("Searing Blaze", 30));
    Ours(own, X, "Mountain", 20);
    Ours(own, X, "Mountain", 21);
    Theirs(X, "Elf", 1, 1, 1);
    Theirs(X, "Bear", 2, 2, 2);
    Permanent walker;
    walker.card = Real("Chandra, Torch of Defiance", 3);
    walker.controller_index = 0;
    walker.owner_index = 0;
    walker.loyalty = 4;
    X.battlefield.push_back(walker);

    CHECK((opresp::Windows(own) & WindowBit(Window::AfterAttackers)) != 0u);
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    INFO(Labels(menu));
    REQUIRE(Labelled(menu, "Searing Blaze -> face + Elf") != nullptr);
    REQUIRE(Labelled(menu, "Searing Blaze -> face + Bear") != nullptr);
    REQUIRE(Labelled(menu, "Searing Blaze -> Chandra, Torch of Defiance + Elf") != nullptr);
    REQUIRE(Labelled(menu, "Searing Blaze -> Chandra, Torch of Defiance + Bear") != nullptr);
    CHECK(Labelled(MenuAt(X, own, Window::BeginCombat), "Searing Blaze -> face + Elf") == nullptr);
    GameState same_name = X;
    Theirs(same_name, "Elf", 4, 1, 1);
    const std::vector<Option> physical = MenuAt(same_name, own, Window::EndStep);
    CHECK(Labelled(physical, "Searing Blaze -> face + Elf #1") != nullptr);
    CHECK(Labelled(physical, "Searing Blaze -> face + Elf #4") != nullptr);

    GameState ordinary = X, ordinary_own = own;
    Take(*Labelled(menu, "Searing Blaze -> face + Bear"), ordinary, ordinary_own);
    CHECK(ordinary.players[0].life == 19);
    REQUIRE(Find(ordinary, 2) >= 0);
    CHECK(ordinary.battlefield[static_cast<std::size_t>(Find(ordinary, 2))].damage == 1);
    CHECK(ordinary_own.players[0].hand.empty());
    REQUIRE(ordinary_own.players[0].graveyard.size() == 1u);
    CHECK(ordinary_own.players[0].graveyard.front().m_name.str() == "Searing Blaze");

    // The responder's own state may still remember its previous turn's land; only X's live turn counts.
    GameState stale = X, stale_own = own;
    stale_own.players[0].land_entered_this_turn = true;
    Take(*Labelled(menu, "Searing Blaze -> face + Bear"), stale, stale_own);
    REQUIRE(Find(stale, 2) >= 0);
    CHECK(stale.battlefield[static_cast<std::size_t>(Find(stale, 2))].damage == 1);

    GameState landfall = X, landfall_own = own;
    landfall.players[1].land_entered_this_turn = true;
    Take(*Labelled(menu, "Searing Blaze -> Chandra, Torch of Defiance + Bear"), landfall, landfall_own);
    CHECK(landfall.players[0].life == 20);
    CHECK(Find(landfall, 2) < 0);
    REQUIRE(Find(landfall, 3) >= 0);
    CHECK(landfall.battlefield[static_cast<std::size_t>(Find(landfall, 3))].loyalty == 1);

    // A lost target leaves the other target live; the two-target spell does not fizzle as a whole.
    GameState no_creature = X, no_creature_own = own;
    no_creature.battlefield.erase(no_creature.battlefield.begin() + Find(no_creature, 1));
    Take(*Labelled(menu, "Searing Blaze -> face + Elf"), no_creature, no_creature_own);
    CHECK(no_creature.players[0].life == 19);

    GameState no_walker = X, no_walker_own = own;
    no_walker.battlefield.erase(no_walker.battlefield.begin() + Find(no_walker, 3));
    Take(*Labelled(menu, "Searing Blaze -> Chandra, Torch of Defiance + Bear"), no_walker, no_walker_own);
    REQUIRE(Find(no_walker, 2) >= 0);
    CHECK(no_walker.battlefield[static_cast<std::size_t>(Find(no_walker, 2))].damage == 1);
}

TEST_CASE("Duel Midrange Burn: Searing Blaze's player hit records one Incinerator damage event")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    own.players[0].hand.push_back(Real("Searing Blaze", 30));
    Ours(own, X, "Mountain", 20);
    Ours(own, X, "Mountain", 21);
    Ours(own, X, "Chandra's Incinerator", 22);
    Theirs(X, "Bear", 2, 2, 2);
    const CardDefinition* incinerator = CardDatabase::Instance().Lookup("Chandra's Incinerator");
    REQUIRE(incinerator != nullptr);
    CHECK(duel::CrossSideCard(*incinerator));
    CHECK_FALSE(X.deck_tracks_noncombat_damage);
    (void)duel::Project(X, duel::Snapshot(own));
    CHECK(X.deck_tracks_noncombat_damage);
    REQUIRE(Find(X, kProjBase + 22) >= 0);
    CHECK_FALSE(X.battlefield[static_cast<std::size_t>(Find(X, kProjBase + 22))].def_absent);
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* blaze = Labelled(menu, "Searing Blaze -> face + Bear");
    INFO(Labels(menu));
    REQUIRE(blaze != nullptr);
    Take(*blaze, X, own);
    CHECK(X.players[0].life == 19);
    CHECK(X.noncombat_damage_received_this_turn[0] == 1);
    CHECK(Find(X, 2) < 0);   // Blaze's 1, then Incinerator's trigger finishes the creature
}

TEST_CASE("Duel Midrange Burn: responder prowess triggers on the active projection when an instant is countered")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Monastery Swiftspear", 5);
    Ours(own, X, "Mountain", 20);
    own.players[0].hand.push_back(Real("Lightning Bolt", 30));
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* bolt = Labelled(menu, "Lightning Bolt -> face");
    INFO(Labels(menu));
    REQUIRE(bolt != nullptr);
    // A counter skips resolve, but the cast and its prowess trigger stand.
    GameState x2 = X, own2 = own;
    REQUIRE(static_cast<bool>(bolt->pay_active));
    REQUIRE(static_cast<bool>(bolt->pay));
    bolt->pay_active(x2);
    bolt->pay(own2);
    CHECK(x2.players[0].life == 20);
    REQUIRE(Find(x2, kProjBase + 5) >= 0);
    REQUIRE(Find(own2, 5) >= 0);
    CHECK(x2.battlefield[static_cast<std::size_t>(Find(x2, kProjBase + 5))].temp_power_bonus == 1);
    CHECK(x2.battlefield[static_cast<std::size_t>(Find(x2, kProjBase + 5))].temp_tough_bonus == 1);
    // Costs replay in the responder's own state after this turn; this temporary boost must not
    // persist into its next turn. The active projection above owns the combat-relevant bonus.
    CHECK(own2.battlefield[static_cast<std::size_t>(Find(own2, 5))].temp_power_bonus == 0);
    CHECK(own2.battlefield[static_cast<std::size_t>(Find(own2, 5))].temp_tough_bonus == 0);
}

TEST_CASE("Duel WP10c: a firebreathing blocker pumps just enough to kill the attacker it blocks, after blockers only")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Scourge of Valkas", 5);
    for (int n = 20; n < 24; ++n) { Ours(own, X, "Mountain", n); }
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterBlockers)) != 0u);
    Theirs(X, "Six", 1, 6, 6);
    Theirs(X, "Three", 2, 3, 3);
    const std::vector<int> atk{ Find(X, 1), Find(X, 2) };
    const std::vector<std::vector<int>> blocks{ { kProjBase + 5 }, {} };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    const std::vector<Option> m = MenuAt(X, own, Window::AfterBlockers, &site);
    INFO(Labels(m));
    REQUIRE(m.size() == 1u);
    CHECK(m[0].label == "Scourge of Valkas +2/+0");   // 4 power + 2 = the 6 toughness
    GameState x2 = X, own2 = own;
    Take(m[0], x2, own2);
    CHECK(x2.battlefield[static_cast<std::size_t>(Find(x2, kProjBase + 5))].temp_power_bonus == 2);
    int tapped = 0;
    for (int n = 20; n < 24; ++n) { tapped += Tapped(own2, n) ? 1 : 0; }
    CHECK(tapped == 2);
    // Blocking the 3/3 it already kills: nothing to gain.
    const std::vector<std::vector<int>> blocks2{ {}, { kProjBase + 5 } };
    site.blocks = &blocks2;
    CHECK(MenuAt(X, own, Window::AfterBlockers, &site).empty());
    CHECK(MenuAt(X, own, Window::EndStep).empty());
}

TEST_CASE("Duel WP10c: nothing to do -- no window named, an empty menu; every duel provider carries the menus")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Mountain", 20);
    own.players[0].hand.push_back(Real("Lava Spike", 12));   // a sorcery
    CHECK(opresp::Windows(own) == 0u);
    CHECK(MenuAt(X, own, Window::EndStep).empty());
    const MerfolkDuel p{ duelprov::OpponentProfile{} };
    const DecisionProvider& base = p;
    const auto* r = dynamic_cast<const duelresp::Responder*>(&base);
    REQUIRE(r != nullptr);
    GameState own2 = own;
    own2.players[0].hand.push_back(Real("Lightning Bolt", 13));
    CHECK(r->DuelResponseWindows(own2) == opresp::Windows(own2));
    CHECK(r->DuelResponseWindows(own2) != 0u);
}
