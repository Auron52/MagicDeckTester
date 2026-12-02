// BLOCKING in control-mode replays (ai/Blocking.h; docs/design/control-scoring-mode.md 5.6.1). Each case is one rule
// from the mtg-rules skill (CR 509-510, 702.2 / 702.15 / 702.19 / 702.111), driven through the SHARED combat core
// (ResolveCombatDamage, both worlds) with a forced block declaration.
#include <doctest/doctest.h>
#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "core/ControlInject.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"

#include <initializer_list>
#include <string>
#include <vector>

namespace {

void CbLoadDb()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState CbFresh(std::uint8_t ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None))
{
    CbLoadDb();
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
int CbCreature(GameState& s, const std::string& name, int pw, int tg, int number, int controller,
               std::initializer_list<Keyword> kws = {})
{
    Card c;
    c.m_name = "CB " + name;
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

int CbReal(GameState& s, const std::string& name, int number, int controller)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Permanent p;
    p.card = d->card;
    p.card.m_number = number;
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

const Permanent* CbFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

// Run one combat with the given attackers (battlefield indices) and a forced declaration (blocker numbers per attacker).
CombatDamageResult CbCombat(GameState& s, const std::vector<int>& atk_idx, const std::vector<std::vector<int>>& blocks)
{
    ctrlblock::Plan plan;
    plan.by_atk = blocks;
    ctrlblock::ForcePlanForTest(&plan);
    const CombatDamageResult r = ResolveCombatDamage(s, atk_idx, 0, false);
    ctrlblock::ForcePlanForTest(nullptr);
    return r;
}

}  // namespace

TEST_CASE("ctrl_block: off (0) never blocks, whatever is forced (Q11: goldfish games are blocker-free)")
{
    GameState s = CbFresh(0);
    const int a = CbCreature(s, "attacker", 3, 3, 101, 0);
    CbCreature(s, "wall", 0, 5, 201, 1);
    const int life = s.players[1].life;
    const CombatDamageResult r = CbCombat(s, { a }, { { 201 } });
    CHECK(r.total_damage == 3);
    CHECK(s.players[1].life == life - 3);
    CHECK(CbFind(s, 201)->damage == 0);
}

TEST_CASE("ctrl_block: a blocked attacker deals its damage to the blocker, none to the player (CR 510.1)")
{
    GameState s = CbFresh();
    const int a = CbCreature(s, "3/3", 3, 3, 101, 0);
    CbCreature(s, "2/2", 2, 2, 201, 1);
    const int life = s.players[1].life;
    const CombatDamageResult r = CbCombat(s, { a }, { { 201 } });
    CHECK(r.total_damage == 0);
    CHECK(s.players[1].life == life);
    CHECK(CbFind(s, 201) == nullptr);              // 3 damage on a 2/2: dies (SBA)
    REQUIRE(CbFind(s, 101) != nullptr);
    CHECK(CbFind(s, 101)->damage == 2);            // the blocker's damage on the attacker
    CHECK(s.players[0].graveyard.empty());
    CHECK(s.players[1].graveyard.size() == 1);     // into its OWNER's graveyard
}

TEST_CASE("ctrl_block: an even trade kills both; an unblocked attacker still connects")
{
    GameState s = CbFresh();
    const int a1 = CbCreature(s, "2/2 a", 2, 2, 101, 0);
    const int a2 = CbCreature(s, "4/4 b", 4, 4, 102, 0);
    CbCreature(s, "2/2 blk", 2, 2, 201, 1);
    const int life = s.players[1].life;
    const CombatDamageResult r = CbCombat(s, { a1, a2 }, { { 201 }, {} });
    CHECK(r.total_damage == 4);
    CHECK(s.players[1].life == life - 4);
    CHECK(CbFind(s, 101) == nullptr);
    CHECK(CbFind(s, 201) == nullptr);
    CHECK(CbFind(s, 102) != nullptr);
}

TEST_CASE("ctrl_block: flying needs flying or reach; each blocker blocks one attacker (CR 509.1a, 702.9b)")
{
    GameState s = CbFresh();
    const int flyer = CbCreature(s, "flyer", 2, 2, 101, 0, { Keyword::Flying });
    const int ground = CbCreature(s, "ground", 2, 2, 102, 0);
    CbCreature(s, "plain", 1, 4, 201, 1);
    CbCreature(s, "reach", 1, 4, 202, 1, { Keyword::Reach });
    CbCreature(s, "bird", 1, 1, 203, 1, { Keyword::Flying });
    const Permanent& F = s.battlefield[static_cast<std::size_t>(flyer)];
    CHECK_FALSE(ctrlblock::CanBlock(s, *CbFind(s, 201), F));
    CHECK(ctrlblock::CanBlock(s, *CbFind(s, 202), F));
    CHECK(ctrlblock::CanBlock(s, *CbFind(s, 203), F));
    CHECK(ctrlblock::CanBlock(s, *CbFind(s, 203), s.battlefield[static_cast<std::size_t>(ground)]));   // a flyer blocks anything
    ctrlblock::Plan bad;
    bad.by_atk = { { 201 }, {} };
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, { flyer, ground }, bad));
    ctrlblock::Plan twice;
    twice.by_atk = { { 202 }, { 202 } };                       // one creature blocking two attackers
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, { flyer, ground }, twice));
    ctrlblock::Plan ok;
    ok.by_atk = { { 202, 203 }, { 201 } };                     // two blockers on one attacker is fine
    CHECK(ctrlblock::LegalDeclaration(s, { flyer, ground }, ok));
    // A tapped creature cannot block.
    for (Permanent& p : s.battlefield) { if (p.card.m_number == 201) { p.tapped = true; } }
    CHECK_FALSE(ctrlblock::CanBlock(s, *CbFind(s, 201), s.battlefield[static_cast<std::size_t>(ground)]));
}

TEST_CASE("ctrl_block: menace needs two or more blockers, checked on the whole declaration (CR 702.111b)")
{
    GameState s = CbFresh();
    const int m = CbCreature(s, "menace", 3, 3, 101, 0, { Keyword::Menace });
    CbCreature(s, "x", 1, 1, 201, 1);
    CbCreature(s, "y", 1, 1, 202, 1);
    ctrlblock::Plan one;
    one.by_atk = { { 201 } };
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, { m }, one));
    const int life = s.players[1].life;
    // Two 1/1s: the attacker divides 3 freely (no damage assignment order, CR 510.1c) and kills both.
    const CombatDamageResult r = CbCombat(s, { m }, { { 201, 202 } });
    CHECK(r.total_damage == 0);
    CHECK(s.players[1].life == life);
    CHECK(CbFind(s, 201) == nullptr);
    CHECK(CbFind(s, 202) == nullptr);
    REQUIRE(CbFind(s, 101) != nullptr);
    CHECK(CbFind(s, 101)->damage == 2);
}

TEST_CASE("ctrl_block: trample assigns lethal first, the rest to the player; deathtouch makes 1 lethal (CR 702.19b, 702.2c)")
{
    {
        GameState s = CbFresh();
        const int t = CbCreature(s, "trampler", 5, 5, 101, 0, { Keyword::Trample });
        CbCreature(s, "2/2", 2, 2, 201, 1);
        const int life = s.players[1].life;
        const CombatDamageResult r = CbCombat(s, { t }, { { 201 } });
        CHECK(r.total_damage == 3);
        CHECK(s.players[1].life == life - 3);
        CHECK(CbFind(s, 201) == nullptr);
    }
    {
        GameState s = CbFresh();
        const int t = CbCreature(s, "dt trampler", 5, 5, 101, 0, { Keyword::Trample, Keyword::Deathtouch });
        CbCreature(s, "4/4", 4, 4, 201, 1);
        const int life = s.players[1].life;
        const CombatDamageResult r = CbCombat(s, { t }, { { 201 } });
        CHECK(r.total_damage == 4);                 // 1 to the 4/4 is lethal with deathtouch
        CHECK(s.players[1].life == life - 4);
        CHECK(CbFind(s, 201) == nullptr);
    }
    {
        // Without trample, a big attacker's excess stays on the blocker.
        GameState s = CbFresh();
        const int a = CbCreature(s, "big", 6, 6, 101, 0);
        CbCreature(s, "1/1", 1, 1, 201, 1);
        const int life = s.players[1].life;
        CbCombat(s, { a }, { { 201 } });
        CHECK(s.players[1].life == life);
    }
}

TEST_CASE("ctrl_block: a blocked creature whose blockers are gone deals no damage unless it has trample (CR 509.1h)")
{
    GameState s = CbFresh();
    const int a = CbCreature(s, "plain", 4, 4, 101, 0);
    const int t = CbCreature(s, "trampler", 4, 4, 102, 0, { Keyword::Trample });
    const ctrlblock::Split sa = ctrlblock::AssignAttackerDamage(s, s.battlefield[static_cast<std::size_t>(a)], 4, true, {});
    CHECK(sa.to_player == 0);
    CHECK(sa.Total() == 0);
    const ctrlblock::Split st = ctrlblock::AssignAttackerDamage(s, s.battlefield[static_cast<std::size_t>(t)], 4, true, {});
    CHECK(st.to_player == 4);
    const ctrlblock::Split su = ctrlblock::AssignAttackerDamage(s, s.battlefield[static_cast<std::size_t>(a)], 4, false, {});
    CHECK(su.to_player == 4);
}

TEST_CASE("ctrl_block: a first-striking blocker kills first and takes no damage back (CR 510.4)")
{
    GameState s = CbFresh();
    const int a = CbCreature(s, "3/2", 3, 2, 101, 0);
    CbCreature(s, "fs 2/1", 2, 1, 201, 1, { Keyword::FirstStrike });
    const int life = s.players[1].life;
    CbCombat(s, { a }, { { 201 } });
    CHECK(s.players[1].life == life);
    CHECK(CbFind(s, 101) == nullptr);              // died in the first-strike step
    REQUIRE(CbFind(s, 201) != nullptr);            // so it dealt nothing in the regular step
    CHECK(CbFind(s, 201)->damage == 0);
}

TEST_CASE("ctrl_block: double strike deals damage in both steps; the blocker strikes back in the regular step")
{
    GameState s = CbFresh();
    const int a = CbCreature(s, "ds 2/2", 2, 2, 101, 0, { Keyword::DoubleStrike });
    CbCreature(s, "3/3", 3, 3, 201, 1);
    const int life = s.players[1].life;
    CbCombat(s, { a }, { { 201 } });
    CHECK(s.players[1].life == life);
    CHECK(CbFind(s, 201) == nullptr);              // 2 + 2 on a 3/3
    CHECK(CbFind(s, 101) == nullptr);              // the 3/3 survived the first step and dealt 3
}

TEST_CASE("ctrl_block: lifelink counts damage to creatures; a blocker's lifelink gains the defender life (CR 702.15b)")
{
    {
        GameState s = CbFresh();
        const int a = CbCreature(s, "ll 3/3", 3, 3, 101, 0, { Keyword::Lifelink });
        CbCreature(s, "1/1", 1, 1, 201, 1);
        const int own = s.players[0].life;
        CbCombat(s, { a }, { { 201 } });
        CHECK(s.players[0].life == own + 3);       // all 3 dealt to the blocker
    }
    {
        GameState s = CbFresh();
        const int a = CbCreature(s, "3/3", 3, 3, 101, 0);
        CbCreature(s, "ll 2/2", 2, 2, 201, 1, { Keyword::Lifelink });
        const int opp = s.players[1].life;
        CbCombat(s, { a }, { { 201 } });
        CHECK(s.players[1].life == opp + 2);
    }
}

TEST_CASE("ctrl_block: deathtouch destroys, but not an indestructible creature (CR 702.2b, 702.12b)")
{
    {
        GameState s = CbFresh();
        const int a = CbCreature(s, "dt 1/1", 1, 1, 101, 0, { Keyword::Deathtouch });
        CbCreature(s, "5/5", 5, 5, 201, 1);
        CbCombat(s, { a }, { { 201 } });
        CHECK(CbFind(s, 201) == nullptr);
        CHECK(CbFind(s, 101) == nullptr);
    }
    {
        GameState s = CbFresh();
        const int a = CbCreature(s, "dt 1/1", 1, 1, 101, 0, { Keyword::Deathtouch });
        CbCreature(s, "indestructible 5/5", 5, 5, 201, 1, { Keyword::Indestructible });
        CbCombat(s, { a }, { { 201 } });
        CHECK(CbFind(s, 201) != nullptr);
    }
}

TEST_CASE("ctrl_block: a combat-damage-to-a-player trigger needs damage to the player (Maelstrom Archangel)")
{
    {
        GameState s = CbFresh();
        const int a = CbReal(s, "Maelstrom Archangel", 101, 0);
        CbCreature(s, "reach wall", 0, 8, 201, 1, { Keyword::Reach });
        CbCombat(s, { a }, { { 201 } });
        CHECK(s.free_casts_available == 0);
    }
    {
        GameState s = CbFresh();
        const int a = CbReal(s, "Maelstrom Archangel", 101, 0);
        CbCreature(s, "reach wall", 0, 8, 201, 1, { Keyword::Reach });
        CbCombat(s, { a }, { {} });
        CHECK(s.free_casts_available == 1);
    }
}

TEST_CASE("ctrl_block: landwalk and protection from everything are unblockable")
{
    GameState s = CbFresh();
    const int w = CbCreature(s, "islandwalker", 2, 2, 101, 0, { Keyword::Islandwalk });
    CbCreature(s, "blk", 1, 1, 201, 1);
    const Permanent& W = s.battlefield[static_cast<std::size_t>(w)];
    CHECK(ctrlblock::CanBlock(s, *CbFind(s, 201), W));          // the defender controls no Island
    CbReal(s, "Island", 301, 1);
    CHECK_FALSE(ctrlblock::CanBlock(s, *CbFind(s, 201), s.battlefield[static_cast<std::size_t>(w)]));
    const int pg = CbReal(s, "Progenitus", 102, 0);
    CHECK_FALSE(ctrlblock::CanBlock(s, *CbFind(s, 201), s.battlefield[static_cast<std::size_t>(pg)]));
}

// ============================================================================================================
// Step 2: our creatures (`body` effect), step 3: the defender's rule / enumeration / pin, step 4: the attacker's
// hold-back rule (design 5.6.1).
// ============================================================================================================
namespace {
constexpr std::uint8_t kCbRule = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::Rule);

struct CbArm
{
    CbArm(const std::string& spec, const GameState& s) { ctrlinject::Install(ctrlinject::Parse(spec), false, "unit", 0, s); }
    ~CbArm() { ctrlinject::Clear(); }
};

const Permanent* CbBody(const GameState& s)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str().rfind("Body: ", 0) == 0) { return &p; } }
    return nullptr;
}

bool CbParses(const std::string& spec)
{
    try { (void)ctrlinject::Parse(spec); return true; } catch (const std::exception&) { return false; }
}
}  // namespace

TEST_CASE("ctrl_block body: grammar and refusals")
{
    const ctrlinject::Spec a = ctrlinject::Parse("body:3-5:4/4:flying:first_strike:name=Parallax Wave");
    REQUIRE(a.size() == 1);
    CHECK(a[0].kind == ctrlinject::Kind::Body);
    CHECK(a[0].from == 3);
    CHECK(a[0].to == 5);
    CHECK(a[0].body_power == 4);
    CHECK(a[0].body_tough == 4);
    CHECK(a[0].body_kws.size() == 2);
    CHECK(a[0].name == "Parallax Wave");
    CHECK(std::string(ctrlinject::KindName(a[0].kind)) == "body");
    CHECK(CbParses("body:2:0/3"));
    CHECK_FALSE(CbParses("body:2"));               // no P/T
    CHECK_FALSE(CbParses("body:2:3/0"));           // toughness >= 1
    CHECK_FALSE(CbParses("body:2:2/2:shroud"));    // not a body keyword
    CHECK(CbParses("block:4:2"));
    CHECK_FALSE(CbParses("block:4"));              // needs its index
    CHECK_FALSE(CbParses("block:4-5:0"));          // one round
    CHECK_FALSE(CbParses("block:4:-1"));
}

TEST_CASE("ctrl_block body: enters at R under the passive opponent with a synthetic name, leaves at R2+1")
{
    GameState s = CbFresh(kCbRule);
    s.turn_number = 3;
    CbArm arm("body:3-4:5/5:name=Enchanted Evening", s);
    CHECK(CbBody(s) == nullptr);
    ctrlinject::OnRoundStart(s);
    const Permanent* b = CbBody(s);
    REQUIRE(b != nullptr);
    CHECK(b->card.m_name.str() == "Body: Enchanted Evening 5/5");
    CHECK(b->controller_index == 1);
    CHECK(b->card.IsCreature());
    CHECK(b->card.m_power == 5);
    CHECK(b->card.m_toughness == 5);
    CHECK(b->card.m_number >= GameState::kFirstOppSpawnNumber);
    CHECK_FALSE(b->tapped);
    CHECK(ctrlinject::BenefitPending(s));          // a blocker still due to leave: the search cannot see it
    s.turn_number = 4;
    ctrlinject::OnRoundStart(s);
    CHECK(CbBody(s) != nullptr);
    s.turn_number = 5;
    ctrlinject::OnRoundStart(s);
    CHECK(CbBody(s) == nullptr);
    CHECK(s.players[1].graveyard.empty());         // it left our game; it did not die
    CHECK_FALSE(ctrlinject::BenefitPending(s));
}

TEST_CASE("ctrl_block body: a body killed in the replay stays dead (open loop, design 5.6)")
{
    GameState s = CbFresh(kCbRule);
    s.turn_number = 3;
    CbArm arm("body:3-6:2/2", s);
    ctrlinject::OnRoundStart(s);
    const Permanent* b = CbBody(s);
    REQUIRE(b != nullptr);
    const int a = CbCreature(s, "3/3", 3, 3, 101, 0);
    const int life = s.players[1].life;
    // the rule blocks: the 2/2 cannot kill the 3/3 and survives nothing, so it chumps only when lethal -- force it
    const CombatDamageResult r = CbCombat(s, { a }, { { b->card.m_number } });
    CHECK(r.total_damage == 0);
    CHECK(s.players[1].life == life);
    CHECK(CbBody(s) == nullptr);
    for (int t = 4; t <= 7; ++t) { s.turn_number = t; ctrlinject::OnRoundStart(s); CHECK(CbBody(s) == nullptr); }
}

TEST_CASE("ctrl_block body: zero_toughness never kills a body (it locks only the goldfisher's permanents)")
{
    GameState s = CbFresh(kCbRule);
    s.turn_number = 3;
    CbArm arm("zero_toughness:3-5:perm;body:3-5:4/4", s);
    ctrlinject::OnRoundStart(s);
    REQUIRE(CbBody(s) != nullptr);
    CtrlZeroToughnessSweep(s);
    CHECK(CbBody(s) != nullptr);
}

TEST_CASE("ctrl_block body: the rule blocks with it in the real game, and logs the declaration")
{
    GameState s = CbFresh(kCbRule);
    s.turn_number = 3;
    CbArm arm("body:3-5:4/4", s);
    ctrlinject::OnRoundStart(s);
    const int a = CbCreature(s, "3/3", 3, 3, 101, 0);
    const int life = s.players[1].life;
    const CombatDamageResult r = ResolveCombatDamage(s, { a }, 0, false);
    CHECK(r.total_damage == 0);
    CHECK(s.players[1].life == life);
    CHECK(CbFind(s, 101) == nullptr);              // a free kill: the 4/4 survives
    REQUIRE(CbBody(s) != nullptr);
    CHECK(CbBody(s)->damage == 3);
}

TEST_CASE("ctrl_block rule: free kill, even trade, no bad trade, wall soaks the non-trampler, chump only vs lethal")
{
    SUBCASE("a blocker that kills and survives blocks")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "3/3", 3, 3, 101, 0);
        CbCreature(s, "4/4", 4, 4, 201, 1);
        const ctrlblock::Plan p = ctrlblock::RulePlan(s, { a });
        CHECK(p.by_atk[0] == std::vector<int>{ 201 });
    }
    SUBCASE("an even trade is taken, a worse one is not")
    {
        GameState s = CbFresh(kCbRule);
        const int a1 = CbCreature(s, "2/2", 2, 2, 101, 0);
        CbCreature(s, "2/2 blk", 2, 2, 201, 1);
        CHECK(ctrlblock::RulePlan(s, { a1 }).by_atk[0] == std::vector<int>{ 201 });
        GameState t = CbFresh(kCbRule);
        const int a2 = CbCreature(t, "3/1", 3, 1, 101, 0);
        CbCreature(t, "3/3 blk", 3, 3, 201, 1);        // both die; the attacker is worth 4, the blocker 6
        CHECK(ctrlblock::RulePlan(t, { a2 }).by_atk[0].empty());
    }
    SUBCASE("a wall soaks where it stops the most: a trampler loses only the wall's toughness")
    {
        GameState s = CbFresh(kCbRule);
        const int tr = CbCreature(s, "5/5 trample", 5, 5, 101, 0, { Keyword::Trample });
        const int nt = CbCreature(s, "3/3", 3, 3, 102, 0);
        CbCreature(s, "0/2 wall", 0, 2, 201, 1);
        // the 0/2 dies to either -> no wall; it chumps only vs lethal (20 life): no block
        CHECK_FALSE(ctrlblock::RulePlan(s, { tr, nt }).Any());
        GameState w = CbFresh(kCbRule);
        const int tr2 = CbCreature(w, "6/6 trample", 6, 6, 101, 0, { Keyword::Trample });
        const int nt2 = CbCreature(w, "4/4", 4, 4, 102, 0);
        CbCreature(w, "0/5 wall", 0, 5, 201, 1);       // survives the 4/4 (stops 4); dies to the trampler
        const ctrlblock::Plan p = ctrlblock::RulePlan(w, { tr2, nt2 });
        CHECK(p.by_atk[0].empty());
        CHECK(p.by_atk[1] == std::vector<int>{ 201 });
    }
    SUBCASE("a chump only when the damage coming is lethal")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "5/5", 5, 5, 101, 0);
        CbCreature(s, "1/1", 1, 1, 201, 1);
        CHECK_FALSE(ctrlblock::RulePlan(s, { a }).Any());
        s.players[1].life = 5;
        CHECK(ctrlblock::RulePlan(s, { a }).by_atk[0] == std::vector<int>{ 201 });
    }
    SUBCASE("a menace attacker takes two chump blockers when lethal; one is not enough")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "5/5 menace", 5, 5, 101, 0, { Keyword::Menace });
        CbCreature(s, "1/1 a", 1, 1, 201, 1);
        s.players[1].life = 5;
        CHECK_FALSE(ctrlblock::RulePlan(s, { a }).Any());
        CbCreature(s, "1/1 b", 1, 1, 202, 1);
        const ctrlblock::Plan p = ctrlblock::RulePlan(s, { a });
        CHECK(p.by_atk[0].size() == 2);
        CHECK(ctrlblock::LegalDeclaration(s, { a }, p));
    }
    SUBCASE("first strike: a first-striking blocker that kills first survives (a free kill)")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "3/2", 3, 2, 101, 0);
        CbCreature(s, "2/1 first strike", 2, 1, 201, 1, { Keyword::FirstStrike });
        const ctrlblock::Duel d = ctrlblock::OneOnOne(s, *CbFind(s, 201), *CbFind(s, 101));
        CHECK(d.a_dies);
        CHECK_FALSE(d.b_dies);
        CHECK(ctrlblock::RulePlan(s, { a }).by_atk[0] == std::vector<int>{ 201 });
    }
    SUBCASE("flying: a ground blocker is never assigned to a flier")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "2/2 flier", 2, 2, 101, 0, { Keyword::Flying });
        CbCreature(s, "4/4", 4, 4, 201, 1);
        s.players[1].life = 1;
        CHECK_FALSE(ctrlblock::RulePlan(s, { a }).Any());
    }
}

TEST_CASE("ctrl_block enumerate: canonical, no block first, identical blockers folded, illegal ones dropped")
{
    GameState s = CbFresh(kCbRule);
    const int a0 = CbCreature(s, "2/2 a", 2, 2, 101, 0);
    const int a1 = CbCreature(s, "3/3 b", 3, 3, 102, 0);
    CbCreature(s, "1/1", 1, 1, 201, 1);
    CbCreature(s, "1/1", 1, 1, 202, 1);
    int total = 0;
    const std::vector<ctrlblock::Plan> c = ctrlblock::EnumerateDeclarations(s, { a0, a1 }, 64, &total);
    CHECK(total == 6);                              // {n,a0,a1} for two identical blockers, unordered: 3*4/2
    REQUIRE(c.size() == 6);
    CHECK_FALSE(c[0].Any());
    for (const ctrlblock::Plan& p : c) { CHECK(ctrlblock::LegalDeclaration(s, { a0, a1 }, p)); }
    SUBCASE("a capped list keeps the fewest-blocker plans")
    {
        int t2 = 0;
        const std::vector<ctrlblock::Plan> c2 = ctrlblock::EnumerateDeclarations(s, { a0, a1 }, 3, &t2);
        CHECK(t2 == 6);
        REQUIRE(c2.size() == 3);
        CHECK_FALSE(c2[0].Any());
    }
    SUBCASE("menace: single blocks are not candidates")
    {
        GameState m = CbFresh(kCbRule);
        const int am = CbCreature(m, "2/2 menace", 2, 2, 101, 0, { Keyword::Menace });
        CbCreature(m, "1/1 x", 1, 1, 201, 1);
        CbCreature(m, "1/1 y", 1, 1, 202, 2 - 1);
        int t3 = 0;
        const std::vector<ctrlblock::Plan> c3 = ctrlblock::EnumerateDeclarations(m, { am }, 64, &t3);
        CHECK(t3 == 2);                             // none, or both
    }
}

TEST_CASE("ctrl_block pin: block:R:i declares candidate i at round R's first combat of the REAL game only")
{
    GameState s = CbFresh(kCbRule);
    s.turn_number = 4;
    const int a = CbCreature(s, "3/3", 3, 3, 101, 0);
    CbCreature(s, "1/1", 1, 1, 201, 1);
    CbArm arm("block:4:1", s);                      // candidate 1 = the 1/1 chumps the 3/3 (the rule would not)
    {
        GameState copy = s;                         // a search / rollout copy: the pin is not its
        const CombatDamageResult rc = ResolveCombatDamage(copy, { a }, 0, false);
        CHECK(rc.total_damage == 3);
    }
    const int life = s.players[1].life;
    const CombatDamageResult r = ResolveCombatDamage(s, { a }, 0, false);
    CHECK(r.total_damage == 0);
    CHECK(s.players[1].life == life);
    CHECK(CbFind(s, 201) == nullptr);
    CHECK(ctrlinject::BlockPin(s) == -1);           // consumed
}

TEST_CASE("ctrl_block attack: hold back an attacker that would die to a block for nothing (Q10 (b))")
{
    SUBCASE("held vs a killing blocker; attack-all, policy none and blocking off never hold")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "2/2", 2, 2, 101, 0);
        CbCreature(s, "4/4", 4, 4, 201, 1);
        CHECK(ctrlblock::HoldBackAttacker(s, s.battlefield[static_cast<std::size_t>(a)]));
        CHECK_FALSE(GenericProvider().AttackWith(s, s.battlefield[static_cast<std::size_t>(a)]));
        s.ctrl_block = kCbRule | ctrlblock::kAttackAll;
        CHECK_FALSE(ctrlblock::HoldBackAttacker(s, s.battlefield[static_cast<std::size_t>(a)]));
        CHECK(GenericProvider().AttackWith(s, s.battlefield[static_cast<std::size_t>(a)]));
        s.ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None);
        CHECK_FALSE(ctrlblock::HoldBackAttacker(s, s.battlefield[static_cast<std::size_t>(a)]));
        s.ctrl_block = 0;
        CHECK(GenericProvider().AttackWith(s, s.battlefield[static_cast<std::size_t>(a)]));
    }
    SUBCASE("a wall that kills nothing holds nothing back; a trade is not 'for nothing'")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "2/2", 2, 2, 101, 0);
        CbCreature(s, "0/5 wall", 0, 5, 201, 1);
        CHECK_FALSE(ctrlblock::HoldBackAttacker(s, s.battlefield[static_cast<std::size_t>(a)]));
        GameState t = CbFresh(kCbRule);
        const int b = CbCreature(t, "2/2", 2, 2, 101, 0);
        CbCreature(t, "2/2 blk", 2, 2, 201, 1);
        CHECK_FALSE(ctrlblock::HoldBackAttacker(t, t.battlefield[static_cast<std::size_t>(b)]));
    }
    SUBCASE("a flier is not held by a ground blocker; a trampler that gets damage through is not held")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "2/2 flier", 2, 2, 101, 0, { Keyword::Flying });
        CbCreature(s, "4/4", 4, 4, 201, 1);
        CHECK_FALSE(ctrlblock::HoldBackAttacker(s, s.battlefield[static_cast<std::size_t>(a)]));
        GameState t = CbFresh(kCbRule);
        const int b = CbCreature(t, "5/3 trample", 5, 3, 101, 0, { Keyword::Trample });
        CbCreature(t, "3/4", 3, 4, 201, 1);
        CHECK_FALSE(ctrlblock::HoldBackAttacker(t, t.battlefield[static_cast<std::size_t>(b)]));
    }
    SUBCASE("a wide board outnumbering the killers two to one attacks; lethal through attacks")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "1/1 a", 1, 1, 101, 0);
        CbCreature(s, "1/1 b", 1, 1, 102, 0);
        CbCreature(s, "3/3", 3, 3, 201, 1);
        CHECK_FALSE(ctrlblock::HoldBackAttacker(s, s.battlefield[static_cast<std::size_t>(a)]));   // 2 vs 1
        GameState t = CbFresh(kCbRule);
        const int b = CbCreature(t, "2/2 a", 2, 2, 101, 0);
        CbCreature(t, "3/3", 3, 3, 201, 1);
        CbCreature(t, "3/3 c", 3, 3, 202, 1);
        CbCreature(t, "2/2 b", 2, 2, 102, 0);
        CbCreature(t, "2/2 c", 2, 2, 103, 0);
        CHECK(ctrlblock::HoldBackAttacker(t, t.battlefield[static_cast<std::size_t>(b)]));         // 3 vs 2
        t.players[1].life = 2;                                                                       // 1 gets through: lethal
        CHECK_FALSE(ctrlblock::HoldBackAttacker(t, t.battlefield[static_cast<std::size_t>(b)]));
    }
}

TEST_CASE("ctrl_block: the goldfish opponent's scheduled spawns never block (removal targets, not our creatures)")
{
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "3/3", 3, 3, 101, 0);
    Card sp;
    sp.m_name = "4/4 Creature";                    // GameEngine's spawn site: "<P>/<T> Creature", a spawn number
    sp.RehashName();
    sp.AddType(CardType::Creature);
    sp.m_power = 4;
    sp.m_toughness = 4;
    sp.m_number = s.next_opp_spawn_number++;
    Permanent p;
    p.card = sp;
    p.controller_index = 1;
    p.owner_index = 1;
    s.battlefield.push_back(p);
    CHECK(ctrlblock::IsGoldfishSpawn(s.battlefield.back()));
    CHECK_FALSE(ctrlblock::IsPotentialBlocker(s.battlefield.back(), 1));
    CHECK_FALSE(ctrlblock::RulePlan(s, { a }).Any());
    CHECK_FALSE(ctrlblock::HoldBackAttacker(s, s.battlefield[static_cast<std::size_t>(a)]));
    int total = 0;
    (void)ctrlblock::EnumerateDeclarations(s, { a }, 64, &total);
    CHECK(total == 1);
    // a body is not a spawn, whatever its number
    s.turn_number = 3;
    CbArm arm("body:3:4/4", s);
    ctrlinject::OnRoundStart(s);
    REQUIRE(CbBody(s) != nullptr);
    CHECK_FALSE(ctrlblock::IsGoldfishSpawn(*CbBody(s)));
    CHECK(ctrlblock::IsPotentialBlocker(*CbBody(s), 1));
}
