// P9: THE REGENERATION SHIELD (CR 701.15; docs/design/control-decks-integration-plan.md P9). A shield set up by
// "Regenerate [permanent]" replaces the NEXT destruction this turn (a destroy, or a lethal-damage death, CR 704.5g):
// the permanent is tapped, all damage is removed and it leaves combat. For EITHER player, in or out of combat. Never a
// toughness-0 death (704.5f), and never under "can't be regenerated" (701.15c). Every case below fails on the base
// (no shield state exists there) and passes with the P9 core.
#include <doctest/doctest.h>
#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/DuelResponseHooks.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "runner/GoldFishRunner.h"
#include "ai/AIEngine.h"
#include "ai/TurnSolver.h"
#include "core/GameEngine.h"
#include "mtg_test_seam.h"

#include <initializer_list>
#include <string>
#include <vector>

namespace {

void P9LoadDb()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState P9Fresh(std::uint8_t ctrl_block = 0)
{
    P9LoadDb();
    Decklist deck;
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(forest != nullptr);
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(forest->card); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.ctrl_block = ctrl_block;
    return s;
}

// A synthetic creature (a name no card has, so no card definition applies).
int P9Creature(GameState& s, const std::string& name, int pw, int tg, int number, int controller,
               std::initializer_list<Keyword> kws = {})
{
    Card c;
    c.m_name = "P9 " + name;
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = tg;
    c.m_number = number;
    for (Keyword k : kws) { c.AddKeyword(k); }
    Permanent p;
    p.card = c;
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

Permanent* P9Find(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int P9Destroy(GameState& s, const std::vector<int>& numbers, bool may_regenerate = true)
{
    std::vector<DestroyedTogether> gone;
    std::vector<Permanent> unearth_left;
    const int n = DestroyRemoveTogether(s, numbers, "P9 test", gone, unearth_left, /*sba=*/false, may_regenerate);
    DestroyFireTogether(s, s.active_player_index, gone, unearth_left);
    return n;
}

constexpr std::uint8_t kP9Rule = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::Rule);

CombatDamageResult P9Combat(GameState& s, const std::vector<int>& atk_idx, const std::vector<std::vector<int>>& blocks)
{
    ctrlblock::Plan plan;
    plan.by_atk = blocks;
    ctrlblock::ForcePlanForTest(&plan);
    const CombatDamageResult r = ResolveCombatDamage(s, atk_idx, 0, false);
    ctrlblock::ForcePlanForTest(nullptr);
    return r;
}

}  // namespace

TEST_CASE("P9 shield: GrantRegenShield stacks (saturating at 3) and reports a gone target")
{
    GameState s = P9Fresh();
    P9Creature(s, "bear", 2, 2, 101, 0);
    CHECK(P9Find(s, 101)->RegenShields() == 0);
    CHECK(GrantRegenShield(s, 101));
    CHECK(P9Find(s, 101)->RegenShields() == 1);
    CHECK(GrantRegenShield(s, 101));
    CHECK(GrantRegenShield(s, 101));
    CHECK(GrantRegenShield(s, 101));
    CHECK(P9Find(s, 101)->RegenShields() == 3);
    CHECK_FALSE(GrantRegenShield(s, 999));   // not on the battlefield: the ability does nothing (CR 608.2b)
}

TEST_CASE("P9 shield: a destroy is replaced -- tapped, damage removed, kept; the next destroy kills (CR 701.15a)")
{
    GameState s = P9Fresh();
    P9Creature(s, "their bear", 2, 2, 201, 1);   // the NON-active player's creature: shields are for both players
    P9Find(s, 201)->damage = 1;
    REQUIRE(GrantRegenShield(s, 201));
    CHECK(P9Destroy(s, { 201 }) == 0);
    Permanent* q = P9Find(s, 201);
    REQUIRE(q != nullptr);
    CHECK(q->tapped);
    CHECK(q->damage == 0);
    CHECK(q->RegenShields() == 0);
    CHECK(P9Destroy(s, { 201 }) == 1);   // no shield left
    CHECK(P9Find(s, 201) == nullptr);
}

TEST_CASE("P9 shield: \"can't be regenerated\" skips it; indestructible saves without using it (CR 701.15c, 702.12b)")
{
    GameState s = P9Fresh();
    P9Creature(s, "bear", 2, 2, 101, 0);
    P9Creature(s, "wall", 0, 4, 102, 0, { Keyword::Indestructible });
    REQUIRE(GrantRegenShield(s, 101));
    REQUIRE(GrantRegenShield(s, 102));
    {
        GameState t = s;
        CHECK(P9Destroy(t, { 101, 102 }, /*may_regenerate=*/false) == 1);   // Wrath of God
        CHECK(P9Find(t, 101) == nullptr);
        REQUIRE(P9Find(t, 102) != nullptr);
        CHECK(P9Find(t, 102)->RegenShields() == 1);   // indestructible: not destroyed, so no shield used
        CHECK_FALSE(P9Find(t, 102)->tapped);
    }
    {
        GameState t = s;
        CantBeRegeneratedScope nr(true);
        CHECK(RegenerationBlocked());
        CHECK_FALSE(RegenShieldUp(*P9Find(t, 101)));
        CHECK_FALSE(SurvivesDestroy(t, *P9Find(t, 101)));
    }
    CHECK_FALSE(RegenerationBlocked());   // the scope ended
    CHECK(SurvivesDestroyPredict(s, *P9Find(s, 101)));
    CHECK(P9Find(s, 101)->RegenShields() == 1);   // the prediction used nothing
}

TEST_CASE("P9 shield: a lethal-damage death uses it; a toughness-0 death does not (CR 704.5g / 704.5f)")
{
    GameState s = P9Fresh();
    P9Creature(s, "bear", 2, 2, 101, 1);
    P9Creature(s, "shrunk", 1, 1, 102, 1);
    REQUIRE(GrantRegenShield(s, 101));
    REQUIRE(GrantRegenShield(s, 102));
    P9Find(s, 101)->damage = 3;
    P9Find(s, 102)->temp_tough_bonus = -1;   // toughness 0
    // the prediction: lethal damage with a shield survives, toughness 0 does not
    CHECK_FALSE(CounterPingSbaDead(*P9Find(s, 101), s));
    CHECK(CounterPingSbaDead(*P9Find(s, 102), s));
    CHECK(CounterPingSbaLethal(*P9Find(s, 101), s));   // the raw SBA still reads it as lethal
    CHECK(SbaKillDeadCreatures(s, "P9 test") == 1);
    Permanent* q = P9Find(s, 101);
    REQUIRE(q != nullptr);
    CHECK(q->damage == 0);
    CHECK(q->tapped);
    CHECK(q->RegenShields() == 0);
    CHECK(P9Find(s, 102) == nullptr);
}

TEST_CASE("P9 shield: a targeted destroy (Ravenous Chupacabra's ETB) is replaced")
{
    GameState s = P9Fresh();
    P9Creature(s, "their 3/3", 3, 3, 201, 1);
    REQUIRE(GrantRegenShield(s, 201));
    DestroyLargestOppCreature(s, 0);
    REQUIRE(P9Find(s, 201) != nullptr);
    CHECK(P9Find(s, 201)->tapped);
    DestroyLargestOppCreature(s, 0);
    CHECK(P9Find(s, 201) == nullptr);
}

TEST_CASE("P9 shield: a duel Destroy that crossed from the other side is never regenerated again")
{
    GameState s = P9Fresh();
    P9Creature(s, "bear", 2, 2, 101, 0);
    REQUIRE(GrantRegenShield(s, 101));
    CHECK(ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Destroy, { 101 }) == 1);
    CHECK(P9Find(s, 101) == nullptr);
}

TEST_CASE("P9 combat: a blocker regenerated in the first-strike step leaves combat and deals no regular damage")
{
    GameState s = P9Fresh(kP9Rule);
    const int a = P9Creature(s, "3/3 first strike", 3, 3, 101, 0, { Keyword::FirstStrike });
    P9Creature(s, "2/2", 2, 2, 201, 1);
    REQUIRE(GrantRegenShield(s, 201));   // the DEFENDER's shield
    P9Combat(s, { a }, { { 201 } });
    REQUIRE(P9Find(s, 201) != nullptr);
    CHECK(P9Find(s, 201)->tapped);
    CHECK(P9Find(s, 201)->damage == 0);
    REQUIRE(P9Find(s, 101) != nullptr);
    CHECK(P9Find(s, 101)->damage == 0);   // removed from combat: its regular-step damage is never dealt
}

TEST_CASE("P9 combat: an attacker regenerated in the first-strike step deals no regular damage")
{
    GameState s = P9Fresh(kP9Rule);
    const int a = P9Creature(s, "2/2", 2, 2, 101, 0);
    P9Find(s, 101)->entered_this_turn = false;
    P9Creature(s, "3/3 first strike", 3, 3, 201, 1, { Keyword::FirstStrike });
    REQUIRE(GrantRegenShield(s, 101));
    P9Combat(s, { a }, { { 201 } });
    REQUIRE(P9Find(s, 101) != nullptr);
    CHECK(P9Find(s, 101)->damage == 0);
    REQUIRE(P9Find(s, 201) != nullptr);
    CHECK(P9Find(s, 201)->damage == 0);
}

TEST_CASE("P9 combat: an existing shield is used before a regeneration is bought (no mana spent)")
{
    GameState s = P9Fresh(kP9Rule);
    const int a = P9Creature(s, "2/2", 2, 2, 101, 0);
    P9Find(s, 101)->entered_this_turn = false;
    P9Creature(s, "4/4", 4, 4, 201, 1);
    REQUIRE(GrantRegenShield(s, 101));
    CHECK(ctrlblock::SurvivesCombatDeath(s, *P9Find(s, 101)));
    P9Combat(s, { a }, { { 201 } });
    REQUIRE(P9Find(s, 101) != nullptr);
    CHECK(P9Find(s, 101)->RegenShields() == 0);
}

TEST_CASE("P9 keys: a shield distinguishes two otherwise identical boards (fold keys are shield-aware)")
{
    GameState s = P9Fresh();
    P9Creature(s, "bear", 2, 2, 101, 0);
    const std::string before = RemovalSelfTargetFoldKey(s, *P9Find(s, 101));
    REQUIRE(GrantRegenShield(s, 101));
    CHECK(RemovalSelfTargetFoldKey(s, *P9Find(s, 101)) != before);
}

TEST_CASE("P9 E17: Kami of False Hope's prevention yields to \"damage can't be prevented\" (Skullcrack; CR 615.12)")
{
    GameState s = P9Fresh();
    const int a = P9Creature(s, "3/3", 3, 3, 101, 0);
    P9Find(s, 101)->entered_this_turn = false;
    s.combat_damage_prevented_this_turn = true;   // a Kami was sacrificed this turn
    {
        GameState t = s;
        const int life = t.players[1].life;
        CHECK(CombatDamagePreventedNow(t));
        CHECK(ResolveCombatDamage(t, { a }, 0, false).total_damage == 0);
        CHECK(t.players[1].life == life);
    }
    {
        GameState t = s;
        t.damage_cant_be_prevented_this_turn = true;   // Skullcrack resolved this turn
        const int life = t.players[1].life;
        CHECK_FALSE(CombatDamagePreventedNow(t));
        CHECK(ResolveCombatDamage(t, { a }, 0, false).total_damage == 3);
        CHECK(t.players[1].life == life - 3);
    }
}

// ==== E16: regeneration for BOTH players, in and out of combat (the duel response menus; the combat removal) =========
namespace {
using duel::kProjBase;
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

GameState P9Duel()
{
    P9LoadDb();
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

int P9Idx(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

Card P9RealCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void P9Ours(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = P9RealCard(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    { if (pp.perm.card.m_number == kProjBase + number) { X.battlefield.push_back(pp.perm); } }
}

void P9Theirs(GameState& X, const std::string& name, int number, int power, int toughness)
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

std::vector<Option> P9Menu(const GameState& X, const GameState& own, const duelhook::PrioritySite& site)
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

const Option* P9Labelled(const std::vector<Option>& m, const std::string& label)
{
    for (const Option& o : m) { if (o.label == label) { return &o; } }
    return nullptr;
}
}  // namespace

TEST_CASE("P9 E16: RegenerationAbilities serves either player; RegenerationFor stays the active player's")
{
    GameState s = P9Fresh(kP9Rule);
    s.active_player_index = 0;
    Permanent e; e.card = P9RealCard("Ezuri, Renegade Leader", 301); e.controller_index = 1; e.owner_index = 1;
    Permanent l; l.card = P9RealCard("Llanowar Elves", 302); l.controller_index = 1; l.owner_index = 1;
    s.battlefield.push_back(e);
    s.battlefield.push_back(l);
    const Permanent& elf = s.battlefield[static_cast<std::size_t>(P9Idx(s, 302))];
    CHECK_FALSE(ctrlblock::RegenerationFor(s, elf).found);   // the defender's: the active-player test (unchanged)
    const std::vector<ctrlblock::Regeneration> rs = ctrlblock::RegenerationAbilities(s, elf);
    REQUIRE(rs.size() == 1u);
    CHECK(rs[0].source == 301);
    CHECK(ctrlblock::RegenerationAbilities(s, s.battlefield[static_cast<std::size_t>(P9Idx(s, 301))]).empty());   // another
    // two Krosan Warchiefs: interchangeable, one entry
    GameState w = P9Fresh(kP9Rule);
    Permanent k1; k1.card = P9RealCard("Krosan Warchief", 401); k1.controller_index = 1; k1.owner_index = 1;
    Permanent k2 = k1; k2.card.m_number = 402;
    w.battlefield.push_back(k1);
    w.battlefield.push_back(k2);
    CHECK(ctrlblock::RegenerationAbilities(w, w.battlefield[0]).size() == 1u);
}

TEST_CASE("P9 E16: a regeneration bought in combat removes the attacker from combat (no regular-step damage)")
{
    GameState s = P9Fresh(kP9Rule);
    Permanent r; r.card = P9RealCard("Deathbellow Raider", 101); r.controller_index = 0; r.owner_index = 0;   // 2/3
    s.battlefield.push_back(r);
    for (int n : { 401, 402, 403 })
    {
        Permanent sw; sw.card = P9RealCard("Swamp", n); sw.controller_index = 0; sw.owner_index = 0;
        s.battlefield.push_back(sw);
    }
    P9Creature(s, "3/3 first strike", 3, 3, 201, 1, { Keyword::FirstStrike });
    P9Combat(s, { P9Idx(s, 101) }, { { 201 } });
    REQUIRE(P9Find(s, 101) != nullptr);   // regenerated in the first-strike step
    CHECK(P9Find(s, 101)->tapped);
    REQUIRE(P9Find(s, 201) != nullptr);
    CHECK(P9Find(s, 201)->damage == 0);   // ...and out of combat: its 2 regular-step damage is never dealt
}

TEST_CASE("P9 E16: duel, after blockers -- our blocker an attacker can kill is offered a regeneration")
{
    GameState own = P9Duel(), X = P9Duel();
    P9Ours(own, X, "Deathbellow Raider", 7);   // 2/3, {2}{B}
    P9Ours(own, X, "Swamp", 1);
    P9Ours(own, X, "Swamp", 2);
    P9Ours(own, X, "Swamp", 3);
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterBlockers)) != 0u);
    P9Theirs(X, "Attacker", 50, 4, 4);
    const std::vector<int> atk{ P9Idx(X, 50) };
    const std::vector<std::vector<int>> blocks{ { kProjBase + 7 } };
    duelhook::PrioritySite site;
    site.window = Window::AfterBlockers;
    site.atk_idx = &atk;
    site.blocks = &blocks;
    const std::vector<Option> m = P9Menu(X, own, site);
    const Option* o = P9Labelled(m, "Regenerate Deathbellow Raider");
    REQUIRE(o != nullptr);
    GameState x2 = X, own2 = own;
    if (o->pay_active) { o->pay_active(x2); }
    if (o->resolve) { o->resolve(x2); }
    if (o->pay) { o->pay(own2); }
    CHECK(x2.battlefield[static_cast<std::size_t>(P9Idx(x2, kProjBase + 7))].RegenShields() == 1);
    int tapped = 0;
    for (int n : { 1, 2, 3 }) { if (own2.battlefield[static_cast<std::size_t>(P9Idx(own2, n))].tapped) { ++tapped; } }
    CHECK(tapped == 3);
    // a 1/1 attacker cannot kill it: not offered (the after-blockers prune)
    GameState X1 = P9Duel(), own1 = P9Duel();
    P9Ours(own1, X1, "Deathbellow Raider", 7);
    P9Ours(own1, X1, "Swamp", 1);
    P9Ours(own1, X1, "Swamp", 2);
    P9Ours(own1, X1, "Swamp", 3);
    P9Theirs(X1, "Small", 50, 1, 1);
    const std::vector<int> atk1{ P9Idx(X1, 50) };
    site.atk_idx = &atk1;
    CHECK(P9Labelled(P9Menu(X1, own1, site), "Regenerate Deathbellow Raider") == nullptr);
}

TEST_CASE("P9 E16: duel, after a cast -- a sweeper that damages our creatures opens a regeneration")
{
    GameState own = P9Duel(), X = P9Duel();
    P9Ours(own, X, "Deathbellow Raider", 7);
    P9Ours(own, X, "Swamp", 1);
    P9Ours(own, X, "Swamp", 2);
    P9Ours(own, X, "Swamp", 3);
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = P9RealCard("Blasphemous Act", 60);
    duelhook::PrioritySite site;
    site.window = Window::AfterCast;
    site.spell = &e;
    CHECK(P9Labelled(P9Menu(X, own, site), "Regenerate Deathbellow Raider") != nullptr);
    StackEntry quiet;   // a spell that touches no creature: nothing to regenerate against
    quiet.type = StackEntry::EntryType::Spell;
    quiet.source = P9RealCard("Swamp", 61);
    site.spell = &quiet;
    CHECK(P9Labelled(P9Menu(X, own, site), "Regenerate Deathbellow Raider") == nullptr);
}

TEST_CASE("P9 E16: as the active side, a regeneration answers a destroy aimed at our creature, never an exile")
{
    GameState X = P9Duel();
    Permanent r; r.card = P9RealCard("Deathbellow Raider", 7); r.controller_index = 0; r.owner_index = 0;
    X.battlefield.push_back(r);
    for (int n : { 1, 2, 3 })
    {
        Permanent sw; sw.card = P9RealCard("Swamp", n); sw.controller_index = 0; sw.owner_index = 0;
        X.battlefield.push_back(sw);
    }
    Option destroy;
    destroy.label = "a destroy";
    destroy.resolve = [](GameState& g)
    {
        std::vector<DestroyedTogether> gone;
        std::vector<Permanent> ul;
        DestroyRemoveTogether(g, { 7 }, "unit", gone, ul);
        DestroyFireTogether(g, 1, gone, ul);
    };
    duelresp::CounterCtx cc;
    cc.window = Window::EndStep;
    cc.active = &X;
    cc.answering = &destroy;
    std::vector<Option> a;
    opresp::Answers(cc, a);
    const Option* o = P9Labelled(a, "Regenerate Deathbellow Raider");
    REQUIRE(o != nullptr);
    GameState x2 = X;
    if (o->pay_active) { o->pay_active(x2); }
    if (o->resolve) { o->resolve(x2); }
    destroy.resolve(x2);
    (void)SbaKillDeadCreatures(x2, "unit");
    REQUIRE(P9Idx(x2, 7) >= 0);   // it regenerated
    CHECK(x2.battlefield[static_cast<std::size_t>(P9Idx(x2, 7))].tapped);
    Option exile;
    exile.label = "an exile";
    exile.resolve = [](GameState& g)
    {
        const int i = P9Idx(g, 7);
        if (i >= 0) { g.battlefield.erase(g.battlefield.begin() + i); }
    };
    cc.answering = &exile;
    a.clear();
    opresp::Answers(cc, a);
    CHECK(P9Labelled(a, "Regenerate Deathbellow Raider") == nullptr);   // a shield cannot save it: not offered
}

// ---- P9 rules closure (wip/ctl-nogreedy, 2026-12-25): Jaya Ballard's "can't be regenerated this turn" and Terror ----
namespace {
const CardParams::TapDiscardAbilityParam& P9JayaDamage()
{
    P9LoadDb();
    const CardDefinition* j = CardDatabase::Instance().Lookup("Jaya Ballard, Task Mage");
    REQUIRE(j != nullptr);
    for (const CardParams::TapDiscardAbilityParam& ab : j->params.tap_discard_abilities)
    { if (ab.effect == "damage_any_target") { REQUIRE(ab.no_regen); return ab; } }
    FAIL("Jaya has no damage_any_target ability");
    return j->params.tap_discard_abilities.front();
}
const CardDefinition& P9JayaDef() { return *CardDatabase::Instance().Lookup("Jaya Ballard, Task Mage"); }
}   // namespace

TEST_CASE("P9 Jaya: a creature dealt her 3 damage can't be regenerated -- a shield does not save it from that damage")
{
    GameState s = P9Fresh();
    P9Creature(s, "their 2/2", 2, 2, 301, 1);
    REQUIRE(GrantRegenShield(s, 301));
    ResolveTapDiscardEffect(s, 0, P9JayaDef(), P9JayaDamage(), 301, "Jaya");
    SbaKillDeadCreatures(s, "P9 test");
    CHECK(P9Find(s, 301) == nullptr);                       // lethal damage, the shield unused (CR 701.15c)
    // Control: the same lethal damage with no no_regen mark is replaced by the shield.
    GameState c = P9Fresh();
    P9Creature(c, "their 2/2", 2, 2, 302, 1);
    REQUIRE(GrantRegenShield(c, 302));
    P9Find(c, 302)->damage = 3;
    SbaKillDeadCreatures(c, "P9 test");
    REQUIRE(P9Find(c, 302) != nullptr);
    CHECK(P9Find(c, 302)->damage == 0);
}

TEST_CASE("P9 Jaya: the mark lasts the turn -- a later destroy ignores the shield; cleared at cleanup in both worlds")
{
    GameState s = P9Fresh();
    P9Creature(s, "their 5/5", 5, 5, 311, 1);
    REQUIRE(GrantRegenShield(s, 311));
    ResolveTapDiscardEffect(s, 0, P9JayaDef(), P9JayaDamage(), 311, "Jaya");
    Permanent* q = P9Find(s, 311);
    REQUIRE(q != nullptr);                                  // 3 damage on a 5/5: survives
    CHECK(static_cast<bool>(q->cant_regen_this_turn));
    CHECK_FALSE(RegenShieldUp(*q));
    CHECK(q->RegenShields() == 1);                          // the shield exists but cannot be used
    // A paid regeneration is not offered either (ctrlblock's abilities read the same mark).
    GameState d = s;
    P9Destroy(d, { 311 });
    CHECK(P9Find(d, 311) == nullptr);
    // Cleanup: executor (GameEngine::CleanupStep) and rollout (SimulateEndAndStartNextTurn) both clear it.
    GameState exec = s;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    MtgTestSeam::GeCleanupStep(ge, exec);
    REQUIRE(P9Find(exec, 311) != nullptr);
    CHECK_FALSE(static_cast<bool>(P9Find(exec, 311)->cant_regen_this_turn));
    GameState roll = s;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
    REQUIRE(P9Find(roll, 311) != nullptr);
    CHECK_FALSE(static_cast<bool>(P9Find(roll, 311)->cant_regen_this_turn));
}

TEST_CASE("P9 Jaya: face / player targets mark nothing; a creature with a regeneration ability offers none while marked")
{
    GameState s = P9Fresh();
    P9Creature(s, "their 5/5", 5, 5, 321, 1);
    ResolveTapDiscardEffect(s, 0, P9JayaDef(), P9JayaDamage(), 0, "Jaya");   // the opponent's face
    CHECK_FALSE(static_cast<bool>(P9Find(s, 321)->cant_regen_this_turn));
    const CardDefinition* raider = CardDatabase::Instance().Lookup("Deathbellow Raider");
    REQUIRE(raider != nullptr);
    Permanent p;
    p.card = raider->card;
    p.card.m_number = 322;
    p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
    CHECK_FALSE(ctrlblock::RegenerationAbilities(s, s.battlefield.back()).empty());
    s.battlefield.back().cant_regen_this_turn = true;
    CHECK(ctrlblock::RegenerationAbilities(s, s.battlefield.back()).empty());
}

TEST_CASE("P9 Terror: \"It can't be regenerated\" -- the Garth copy's destroy ignores a regeneration shield")
{
    GameState s = P9Fresh();
    const CardDefinition* terror = CardDatabase::Instance().Lookup("Terror");
    REQUIRE(terror != nullptr);
    CHECK(terror->params.destroy_target_no_regenerate);
    const CardDefinition* garth = CardDatabase::Instance().Lookup("Garth One-Eye");
    REQUIRE(garth != nullptr);
    Permanent g;
    g.card = garth->card;
    g.card.m_number = 330;
    g.controller_index = g.owner_index = 0;
    s.battlefield.push_back(g);
    P9Creature(s, "their 3/3", 3, 3, 331, 1);
    REQUIRE(GrantRegenShield(s, 331));
    ApplyGarthActivate(s, 0, 330, "Terror", 0);
    CHECK(P9Find(s, 331) == nullptr);                       // destroyed: the shield is not used (CR 701.15c)
}
