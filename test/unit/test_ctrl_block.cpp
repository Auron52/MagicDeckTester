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

#include <algorithm>
#include <climits>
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

// The hold-back's provider oracle for hand-made boards: every creature would attack, none always attacks.
ctrlblock::AttackOracle CbOracle()
{
    return { [](const Permanent&) { return true; }, [](const Permanent&) { return false; } };
}
bool CbHold(const GameState& s, int idx)
{
    return ctrlblock::HoldBackAttacker(s, s.battlefield[static_cast<std::size_t>(idx)], CbOracle());
}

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
    SUBCASE("survive first: a free kill that leaves the defender dead becomes the chump that saves it (game 17)")
    {
        // Duel X-3b triage game 17: defender at 5 with a 2/2 (Lord of Atlantis); attackers a 5/6 (Swiftspear after four
        // prowess triggers) and a 1/1 (Grim Lavamancer). Steps 1-4 gave the 2/2 its free kill of the 1/1 and let the 5/6
        // through for exactly lethal; step 5 moves the 2/2 onto the 5/6 (1 damage through, the defender lives).
        GameState s = CbFresh(kCbRule);
        const int big = CbCreature(s, "5/6", 5, 6, 101, 0);
        const int small = CbCreature(s, "1/1", 1, 1, 102, 0);
        CbCreature(s, "2/2 blk", 2, 2, 201, 1);
        s.players[1].life = 5;
        const ctrlblock::Plan p = ctrlblock::RulePlan(s, { big, small });
        CHECK(p.by_atk[0] == std::vector<int>{ 201 });
        CHECK(p.by_atk[1].empty());
        // Not lethal (life 7): the free kill stays.
        s.players[1].life = 7;
        const ctrlblock::Plan q = ctrlblock::RulePlan(s, { big, small });
        CHECK(q.by_atk[0].empty());
        CHECK(q.by_atk[1] == std::vector<int>{ 201 });
        // Dead whatever it does (life 1: the 1/1 alone kills): the declaration is left as steps 1-4 made it.
        s.players[1].life = 1;
        const ctrlblock::Plan r = ctrlblock::RulePlan(s, { big, small });
        CHECK(r.by_atk[0].empty());
        CHECK(r.by_atk[1] == std::vector<int>{ 201 });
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
        CHECK(CbHold(s, a));
        CHECK_FALSE(GenericProvider().AttackWith(s, s.battlefield[static_cast<std::size_t>(a)]));
        s.ctrl_block = kCbRule | ctrlblock::kAttackAll;
        CHECK_FALSE(CbHold(s, a));
        CHECK(GenericProvider().AttackWith(s, s.battlefield[static_cast<std::size_t>(a)]));
        s.ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None);
        CHECK_FALSE(CbHold(s, a));
        s.ctrl_block = 0;
        CHECK(GenericProvider().AttackWith(s, s.battlefield[static_cast<std::size_t>(a)]));
    }
    SUBCASE("a wall that kills nothing holds nothing back; a trade is not 'for nothing'")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "2/2", 2, 2, 101, 0);
        CbCreature(s, "0/5 wall", 0, 5, 201, 1);
        CHECK_FALSE(CbHold(s, a));
        GameState t = CbFresh(kCbRule);
        const int b = CbCreature(t, "2/2", 2, 2, 101, 0);
        CbCreature(t, "2/2 blk", 2, 2, 201, 1);
        CHECK_FALSE(CbHold(t, b));
    }
    SUBCASE("a flier is not held by a ground blocker; a trampler that gets damage through is not held")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "2/2 flier", 2, 2, 101, 0, { Keyword::Flying });
        CbCreature(s, "4/4", 4, 4, 201, 1);
        CHECK_FALSE(CbHold(s, a));
        GameState t = CbFresh(kCbRule);
        const int b = CbCreature(t, "5/3 trample", 5, 3, 101, 0, { Keyword::Trample });
        CbCreature(t, "3/4", 3, 4, 201, 1);
        CHECK_FALSE(CbHold(t, b));
    }
    SUBCASE("hold_old (the superseded 2:1 rule, a measurement arm): two to one attacks; lethal through attacks")
    {
        GameState s = CbFresh(kCbRule | ctrlblock::kAttackOld);
        const int a = CbCreature(s, "1/1 a", 1, 1, 101, 0);
        CbCreature(s, "1/1 b", 1, 1, 102, 0);
        CbCreature(s, "3/3", 3, 3, 201, 1);
        CHECK_FALSE(CbHold(s, a));   // 2 vs 1
        GameState t = CbFresh(kCbRule | ctrlblock::kAttackOld);
        const int b = CbCreature(t, "2/2 a", 2, 2, 101, 0);
        CbCreature(t, "3/3", 3, 3, 201, 1);
        CbCreature(t, "3/3 c", 3, 3, 202, 1);
        CbCreature(t, "2/2 b", 2, 2, 102, 0);
        CbCreature(t, "2/2 c", 2, 2, 103, 0);
        CHECK(CbHold(t, b));         // 3 vs 2
        t.players[1].life = 2;                                                                       // 1 gets through: lethal
        CHECK_FALSE(CbHold(t, b));
    }
}

namespace {
int CbGoblin(GameState& s, const std::string& name, int pw, int tg, int number, const char* sub = "Goblin")
{
    const int i = CbCreature(s, name, pw, tg, number, 0);
    s.battlefield[static_cast<std::size_t>(i)].card.m_subtypes.push_back(sub);
    return i;
}
}  // namespace

TEST_CASE("ctrl_block attack clock: the USER's 2x killers case holds; the old 2:1 rule attacked")
{
    // Four 2/2s into two 3/3 killers at 20: this turn two die and 4 gets through, next turn the other two are blocked
    // and die -- no kill, half the attack lost per turn ("they can kill half our creatures and the other half can be
    // blocked next turn").
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "2/2 a", 2, 2, 101, 0);
    const int b = CbCreature(s, "2/2 b", 2, 2, 102, 0);
    CbCreature(s, "2/2 c", 2, 2, 103, 0);
    CbCreature(s, "2/2 d", 2, 2, 104, 0);
    CbCreature(s, "3/3 x", 3, 3, 201, 1);
    CbCreature(s, "3/3 y", 3, 3, 202, 1);
    const ctrlblock::ClockProjection pr = ctrlblock::ProjectAttack(s, 0, { 101, 102, 103, 104 });
    CHECK(pr.kill == -1);
    REQUIRE(pr.through.size() >= 2);
    CHECK(pr.through[0] == 4);
    CHECK(pr.through[1] == 0);
    CHECK(pr.lost[0] == 2);
    CHECK(CbHold(s, a));
    CHECK(CbHold(s, b));
    GameState o = s;
    o.ctrl_block = kCbRule | ctrlblock::kAttackOld;
    CHECK_FALSE(CbHold(o, a));                        // 4 threatened >= 2 x 2 killers
    SUBCASE("an unthreatened attacker still attacks beside the held ones")
    {
        const int f = CbCreature(s, "2/2 flier", 2, 2, 105, 0, { Keyword::Flying });
        CHECK_FALSE(CbHold(s, f));
        CHECK(CbHold(s, a));
    }
}

TEST_CASE("ctrl_block attack clock: two-turn lethal attacks; the life total decides it")
{
    // Six 2/2s into two 3/3 killers: 8 through now, 4 next turn. At 12 life that is lethal by next turn's combat; at
    // 20 the third swing stalls (two left vs two killers), and half-or-more losses are not light attrition.
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "2/2 a", 2, 2, 101, 0);
    for (int i = 1; i < 6; ++i) { CbCreature(s, "2/2 " + std::to_string(i), 2, 2, 101 + i, 0); }
    CbCreature(s, "3/3 x", 3, 3, 201, 1);
    CbCreature(s, "3/3 y", 3, 3, 202, 1);
    s.players[1].life = 12;
    const ctrlblock::ClockProjection pr = ctrlblock::ProjectAttack(s, 0, { 101, 102, 103, 104, 105, 106 });
    CHECK(pr.kill == 1);
    CHECK_FALSE(CbHold(s, a));
    s.players[1].life = 20;
    CHECK(CbHold(s, a));
    s.players[1].life = 4;                            // lethal this turn
    CHECK_FALSE(CbHold(s, a));
}

TEST_CASE("ctrl_block attack clock: the clock holds when the killers cannot grind the board down")
{
    // Ten 2/2s into one 3/3 killer at 40: 18, 16, then 14 -- the kill comes on the third swing, losing one in ten,
    // one in nine: light attrition, so attack (the 2-turn limit is "usually").
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "2/2 a", 2, 2, 101, 0);
    for (int i = 1; i < 10; ++i) { CbCreature(s, "2/2 " + std::to_string(i), 2, 2, 101 + i, 0); }
    CbCreature(s, "3/3 x", 3, 3, 201, 1);
    s.players[1].life = 40;
    std::vector<int> nums;
    for (int i = 0; i < 10; ++i) { nums.push_back(101 + i); }
    const ctrlblock::ClockProjection pr = ctrlblock::ProjectAttack(s, 0, nums);
    CHECK(pr.kill == 2);
    CHECK(pr.light);
    CHECK_FALSE(CbHold(s, a));
}

TEST_CASE("ctrl_block attack clock: a hopeless grind holds (a killer and a wall vs three 1/1s)")
{
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "1/1 a", 1, 1, 101, 0);
    CbCreature(s, "1/1 b", 1, 1, 102, 0);
    CbCreature(s, "1/1 c", 1, 1, 103, 0);
    CbCreature(s, "3/3 x", 3, 3, 201, 1);
    CbCreature(s, "0/4 wall", 0, 4, 202, 1);
    CHECK(CbHold(s, a));
    GameState o = s;
    o.ctrl_block = kCbRule | ctrlblock::kAttackOld;
    CHECK_FALSE(CbHold(o, a));                        // the old rule: 3 threatened >= 2 x 1 killer
}

TEST_CASE("ctrl_block attack clock: on-board evasion next turn (Rogue's Passage) makes the clock")
{
    // Two 2/2s into one 3/3 killer at 4: one dies, 2 gets through; next turn the survivor is blocked -- unless the
    // deck can make it unblockable. With Rogue's Passage and four more lands ({4}, {T}) it connects: lethal by next
    // turn's combat.
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "2/2 a", 2, 2, 101, 0);
    CbCreature(s, "2/2 b", 2, 2, 102, 0);
    CbCreature(s, "3/3 x", 3, 3, 201, 1);
    s.players[1].life = 4;
    CHECK(CbHold(s, a));
    CbReal(s, "Rogue's Passage", 301, 0);
    for (int i = 0; i < 3; ++i) { CbReal(s, "Forest", 302 + i, 0); }
    CHECK(CbHold(s, a));                              // {4} not affordable from 3 other lands
    CbReal(s, "Forest", 305, 0);
    const ctrlblock::ClockProjection pr = ctrlblock::ProjectAttack(s, 0, { 101, 102 });
    CHECK(pr.kill == 1);
    CHECK_FALSE(CbHold(s, a));
}

TEST_CASE("ctrl_block keyword audit: first strike, deathtouch, flying / reach, menace in the threat test")
{
    SUBCASE("a first-striking attacker that kills its blocker first is not threatened")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "2/1 first strike", 2, 1, 101, 0, { Keyword::FirstStrike });
        CbCreature(s, "2/2 blk", 2, 2, 201, 1);
        CHECK_FALSE(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
        CHECK_FALSE(CbHold(s, a));
        GameState t = CbFresh(kCbRule);               // the same attacker without first strike dies and kills: a trade
        const int b = CbCreature(t, "2/1", 2, 1, 101, 0);
        CbCreature(t, "2/3 blk", 2, 3, 201, 1);
        CHECK(ctrlblock::Threatened(t, t.battlefield[static_cast<std::size_t>(b)]));
    }
    SUBCASE("a first-striking blocker is a killer of what it kills first")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "3/2", 3, 2, 101, 0);
        CbCreature(s, "2/1 first strike", 2, 1, 201, 1, { Keyword::FirstStrike });
        CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
        CHECK(CbHold(s, a));
    }
    SUBCASE("deathtouch: a surviving deathtouch blocker kills anything it can block; one that dies only trades")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "6/6", 6, 6, 101, 0);
        CbCreature(s, "1/7 deathtouch", 1, 7, 201, 1, { Keyword::Deathtouch });
        CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
        GameState t = CbFresh(kCbRule);
        const int b = CbCreature(t, "6/6", 6, 6, 101, 0);
        CbCreature(t, "1/1 deathtouch", 1, 1, 201, 1, { Keyword::Deathtouch });
        CHECK_FALSE(ctrlblock::Threatened(t, t.battlefield[static_cast<std::size_t>(b)]));   // both die
        GameState u = CbFresh(kCbRule);               // first strike + deathtouch: kills first, survives
        const int c = CbCreature(u, "6/6", 6, 6, 101, 0);
        CbCreature(u, "1/1 fs dt", 1, 1, 201, 1, { Keyword::FirstStrike, Keyword::Deathtouch });
        CHECK(ctrlblock::Threatened(u, u.battlefield[static_cast<std::size_t>(c)]));
        GameState w = CbFresh(kCbRule);               // indestructible shrugs deathtouch off
        const int d = CbCreature(w, "2/2 indestructible", 2, 2, 101, 0, { Keyword::Indestructible });
        CbCreature(w, "1/7 deathtouch", 1, 7, 201, 1, { Keyword::Deathtouch });
        CHECK_FALSE(ctrlblock::Threatened(w, w.battlefield[static_cast<std::size_t>(d)]));
    }
    SUBCASE("a flier is never threatened by a killer without flying or reach")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "2/2 flier", 2, 2, 101, 0, { Keyword::Flying });
        CbCreature(s, "5/5", 5, 5, 201, 1);
        CHECK_FALSE(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
        CHECK_FALSE(CbHold(s, a));
        CbCreature(s, "3/3 reach", 3, 3, 202, 1, { Keyword::Reach });
        CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
        CHECK(CbHold(s, a));
    }
    SUBCASE("menace: one killer is no threat (two blockers are needed); the old rule counted it")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "2/2 menace", 2, 2, 101, 0, { Keyword::Menace });
        CbCreature(s, "4/4", 4, 4, 201, 1);
        CHECK_FALSE(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
        CHECK_FALSE(CbHold(s, a));
        s.ctrl_block = kCbRule | ctrlblock::kAttackOld;
        CHECK_FALSE(CbHold(s, a));
    }
    SUBCASE("the trade value counts keywords: a deathtouch 1/1 is worth trading a 2/1 for")
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "1/1 deathtouch", 1, 1, 101, 0, { Keyword::Deathtouch });
        CbCreature(s, "2/1 blk", 2, 1, 201, 1);          // value 3 vs the attacker's 1 + 1 + 1 (deathtouch) = 3
        CHECK(ctrlblock::RulePlan(s, { a }).by_atk[0] == std::vector<int>{ 201 });
    }
}

TEST_CASE("ctrl_block attack clock: attack-trigger self-pumps are applied (Goblin Piledriver)")
{
    // Piledriver is 1/2 on the board: a 2/2 blocker kills it and survives. Attacking beside two other Goblins it is
    // 5/2: the same blocker only trades, so in the full attack it is not threatened -- the projection sees 5 + 1
    // through, not 1 + 1 + 1. The clock still does not pay at 20, so the two 1/1 Goblins the 2/2s kill stay home;
    // and then Piledriver would attack ALONE as a 1/2, threatened again, so the fixpoint holds it too.
    GameState s = CbFresh(kCbRule);
    const int pd = CbReal(s, "Goblin Piledriver", 101, 0);
    const int g1 = CbGoblin(s, "1/1 goblin a", 1, 1, 102);
    CbGoblin(s, "1/1 goblin b", 1, 1, 103);
    CbCreature(s, "2/2 x", 2, 2, 201, 1);
    CbCreature(s, "2/2 y", 2, 2, 202, 1);
    CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(pd)]));
    const ctrlblock::ClockProjection pr = ctrlblock::ProjectAttack(s, 0, { 101, 102, 103 });
    REQUIRE_FALSE(pr.through.empty());
    CHECK(pr.through[0] == 5);                        // Piledriver 5/2 unblocked (the 2/2s take the 1/1s), pumped
    CHECK(CbHold(s, g1));
    CHECK(CbHold(s, pd));
    // At 5 the pumped attack is NOT lethal any more: RulePlan step 5 (SurviveReassign, duel X-3b game 17) moves a 2/2
    // off a free kill onto the 5/2 Piledriver, and only one 1/1 connects. Before step 5 the rule spent both 2/2s on the
    // 1/1s and let 5 through, a block no defender at 5 makes.
    s.players[1].life = 5;
    const ctrlblock::ClockProjection p5 = ctrlblock::ProjectAttack(s, 0, { 101, 102, 103 });
    REQUIRE_FALSE(p5.through.empty());
    CHECK(p5.through[0] == 1);
    s.players[1].life = 1;                            // lethal whatever the blocks (one attacker is always unblocked)
    CHECK_FALSE(CbHold(s, pd));
    CHECK_FALSE(CbHold(s, g1));
}

TEST_CASE("ctrl_block attack clock: battle cry is in the projection (the White Knights gi 28 defect)")
{
    // Accorder Paladin's battle cry gives each other attacker +1/+0. Two 2/1s and the Paladin into one 5/5 at 9: with
    // battle cry 6 gets through now and 3 next turn -- lethal by next turn's combat. Read without it (the first build
    // of the clock), it was 4-5 then 2-3 and the attack was held for the rest of the game (White Knights gi 28 went
    // from a turn-5 kill to unwon).
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "2/1 a", 2, 1, 101, 0);
    CbCreature(s, "2/1 b", 2, 1, 102, 0);
    CbReal(s, "Accorder Paladin", 103, 0);
    CbCreature(s, "5/5", 5, 5, 201, 1);
    s.players[1].life = 9;
    const ctrlblock::ClockProjection pr = ctrlblock::ProjectAttack(s, 0, { 101, 102, 103 });
    CHECK(pr.kill == 1);
    CHECK_FALSE(CbHold(s, a));
}

TEST_CASE("ctrl_block attack clock: a creature safe only beside the held ones stays home too (Pirates gi 22)")
{
    // Dire Fleet Captain gets +1/+1 per other attacking Pirate: 5/5 beside three 2/2 Pirates, so a 5/5 body only trades
    // with it. The three Pirates are threatened and the clock does not pay (20 life), so they stay home -- and then the
    // Captain would swing alone as a 2/2 into the 5/5. It is held too.
    GameState s = CbFresh(kCbRule);
    const int cap = CbReal(s, "Dire Fleet Captain", 101, 0);
    const int p1 = CbGoblin(s, "2/2 pirate a", 2, 2, 102, "Pirate");
    CbGoblin(s, "2/2 pirate b", 2, 2, 103, "Pirate");
    CbGoblin(s, "2/2 pirate c", 2, 2, 104, "Pirate");
    CbCreature(s, "5/5", 5, 5, 201, 1);
    CHECK(CbHold(s, p1));
    CHECK(CbHold(s, cap));
}

TEST_CASE("ctrl_block attack pin: attack:R:M holds candidate bits at round R's first REAL declaration only")
{
    GameState s = CbFresh(kCbRule);
    s.turn_number = 4;
    const int a0 = CbCreature(s, "2/2 a", 2, 2, 101, 0);
    const int a1 = CbCreature(s, "2/2 b", 2, 2, 102, 0);
    CbCreature(s, "3/3 x", 3, 3, 201, 1);
    CbArm arm("attack:4:1", s);
    {
        GameState copy = s;                          // a search copy: never pinned
        CHECK(ctrlblock::RealGameAttackDeclaration(copy, { a0, a1 }, { a1 }) == std::vector<int>{ a1 });
    }
    CHECK(ctrlblock::RealGameAttackDeclaration(s, { a0, a1 }, { a1 }) == std::vector<int>{ a1 });   // hold bit 0
    CHECK(ctrlinject::AttackPin(s) == -1);           // consumed
    CHECK(ctrlblock::RealGameAttackDeclaration(s, { a0, a1 }, { a1 }) == std::vector<int>{ a1 });   // unpinned: as declared
    CbArm arm2("attack:4:0", s);
    CHECK(ctrlblock::RealGameAttackDeclaration(s, { a0, a1 }, { a1 }) == std::vector<int>{ a0, a1 }); // attack-all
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
    CHECK_FALSE(CbHold(s, a));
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

// ---- 2026-12-02 launch blockers: stale attacker indices after a blocked combat; the enumeration blow-up ----------

TEST_CASE("ctrl_block: attackers are re-found by identity after a blocked combat (RefindAttackersAfterCombat)")
{
    GameState s = CbFresh(kCbRule);
    CbCreature(s, "1/1 blk", 1, 1, 201, 1);              // [0] dies blocking A
    const int a = CbCreature(s, "3/3 A", 3, 3, 101, 0);  // [1] survives
    const int b = CbCreature(s, "2/2 B", 2, 2, 102, 0);  // [2]
    CbCreature(s, "2/2 blk2", 2, 2, 202, 1);             // [3] trades with B
    std::vector<int> idx{ a, b };
    const std::vector<int> ids{ 101, 102 };
    (void)CbCombat(s, idx, { { 201 }, { 202 } });
    REQUIRE(s.battlefield.size() == 1);                   // the 1/1, B and the 2/2 died; A shifted to 0
    RefindAttackersAfterCombat(s, idx, ids);
    CHECK(idx == std::vector<int>{ 0 });
    CHECK(s.battlefield[0].card.m_number == 101);
}

TEST_CASE("ctrl_block: the firebreathing hold's next-turn projection after a blocked combat (angels gi 6 segfault)")
{
    // v2 screen 2026-12-02: FbHoldBankedThisCombat projects this combat on a copy (FbProbeCombat ->
    // ResolveCombatDamage), then swings the SAME attackers next turn (FbNextTurnLethal). With blocks the first combat
    // killed the attacker and erased battlefield entries, and the projection read the stale index past the end of
    // the battlefield. Here the only attacker trades with the only blocker: the next-turn swing has no attacker.
    GameState s = CbFresh(kCbRule);
    CbReal(s, "Remote Farm", 301, 0);                     // a depletion land: the banked source that arms the hold
    s.battlefield.back().counters.Add(Counter::Type::Depletion, 2);
    CbCreature(s, "2/2 blk", 2, 2, 201, 1);
    const int a = CbCreature(s, "2/2 A", 2, 2, 101, 0);   // last on the battlefield: its stale index is past the end
    REQUIRE(FbBankedSourceMask(s) != 0);
    const FbPayer payer = +[](GameState&, const ManaCost&) -> bool { return false; };
    // The spend world's combat is not lethal (contested); its next turn has no attacker left, so it is not lethal
    // either and the bank is held.
    CHECK(FbHoldBankedThisCombat(s, { a }, payer, -1));
    // ... and nothing was touched on the real state.
    CHECK(CbFind(s, 101) != nullptr);
    CHECK(CbFind(s, 201) != nullptr);
}

namespace {
// Every assignment of blockers to attackers (brute force), legal ones only.
std::vector<ctrlblock::Plan> CbBrute(const GameState& s, const std::vector<int>& atk)
{
    std::vector<int> bl;
    for (const Permanent& p : s.battlefield) { if (ctrlblock::IsPotentialBlocker(p, 1)) { bl.push_back(p.card.m_number); } }
    std::vector<ctrlblock::Plan> out;
    std::vector<int> pos(bl.size(), 0);   // 0 = none, k+1 = attacker k
    for (;;)
    {
        ctrlblock::Plan p;
        p.by_atk.resize(atk.size());
        for (std::size_t j = 0; j < bl.size(); ++j) { if (pos[j] > 0) { p.by_atk[static_cast<std::size_t>(pos[j] - 1)].push_back(bl[j]); } }
        if (ctrlblock::LegalDeclaration(s, atk, p)) { out.push_back(p); }
        std::size_t j = 0;
        while (j < bl.size() && ++pos[j] == static_cast<int>(atk.size()) + 1) { pos[j] = 0; ++j; }
        if (j == bl.size()) { break; }
    }
    return out;
}
}  // namespace

TEST_CASE("ctrl_block enumerate: the folds are exact -- every legal declaration is covered by exactly one candidate")
{
    // Small boards with interchangeable and distinct attackers and blockers, menace, flying / reach, Alpha-style
    // restrictions absent: brute force against the folded list.
    unsigned rng = 12345;
    auto next = [&rng](unsigned m) { rng = rng * 1103515245u + 12345u; return (rng >> 16) % m; };
    for (int trial = 0; trial < 60; ++trial)
    {
        GameState s = CbFresh(kCbRule);
        std::vector<int> atk;
        const int na = 1 + static_cast<int>(next(4));
        for (int k = 0; k < na; ++k)
        {
            const unsigned kind = next(4);   // 0,1: a plain 2/2 (interchangeable), 2: a flier, 3: menace
            if (kind <= 1) { atk.push_back(CbCreature(s, "atk 2/2", 2, 2, 100 + k, 0)); }
            else if (kind == 2) { atk.push_back(CbCreature(s, "atk flier", 2, 2, 100 + k, 0, { Keyword::Flying })); }
            else { atk.push_back(CbCreature(s, "atk menace", 3, 3, 100 + k, 0, { Keyword::Menace })); }
        }
        const int nb = static_cast<int>(next(6));
        for (int j = 0; j < nb; ++j)
        {
            const unsigned kind = next(4);   // 0,1: an interchangeable 1/1 token, 2: a reach 2/4, 3: a distinct 3/3
            if (kind <= 1) { CbCreature(s, "blk 1/1", 1, 1, 200 + j, 1); }
            else if (kind == 2) { CbCreature(s, "blk reach", 2, 4, 200 + j, 1, { Keyword::Reach }); }
            else { CbCreature(s, "blk 3/3 #" + std::to_string(j), 3, 3, 200 + j, 1); }
        }
        int total = 0;
        bool capped = true;
        const std::vector<ctrlblock::Plan> c = ctrlblock::EnumerateDeclarations(s, atk, 100000, &total, &capped);
        CHECK_FALSE(capped);
        CHECK(total == static_cast<int>(c.size()));
        REQUIRE_FALSE(c.empty());
        CHECK_FALSE(c[0].Any());
        std::size_t prev = 0;
        for (std::size_t i = 0; i < c.size(); ++i)
        {
            CHECK(ctrlblock::LegalDeclaration(s, atk, c[i]));
            CHECK(ctrlblock::MatchDeclaration(s, atk, c, c[i]) == static_cast<int>(i));   // distinct
            std::size_t n = 0;
            for (const std::vector<int>& v : c[i].by_atk) { n += v.size(); }
            CHECK(n >= prev);                                                           // fewest blockers first
            prev = n;
        }
        for (const ctrlblock::Plan& p : CbBrute(s, atk)) { CHECK(ctrlblock::MatchDeclaration(s, atk, c, p) >= 0); }
        // and the rule's declaration is always one of the candidates
        CHECK(ctrlblock::MatchDeclaration(s, atk, c, ctrlblock::RulePlan(s, atk)) >= 0);
    }
}

TEST_CASE("ctrl_block enumerate: interchangeable attackers fold; the rule's choice is matched through the folds")
{
    GameState s = CbFresh(kCbRule);
    const int a0 = CbCreature(s, "1/1", 1, 1, 101, 0);
    const int a1 = CbCreature(s, "1/1", 1, 1, 102, 0);
    CbCreature(s, "2/2", 2, 2, 201, 1);
    CbCreature(s, "2/2", 2, 2, 202, 1);
    int total = 0;
    const std::vector<ctrlblock::Plan> c = ctrlblock::EnumerateDeclarations(s, { a0, a1 }, 64, &total);
    // per attacker 0, 1 or 2 blockers, unordered across the two identical attackers: {0,0} {1,0} {2,0} {1,1}
    CHECK(total == 4);
    // the rule: two free kills (201 on a0, 202 on a1) -- the {1,1} candidate
    const ctrlblock::Plan rule = ctrlblock::RulePlan(s, { a0, a1 });
    CHECK(rule.by_atk[0] == std::vector<int>{ 201 });
    CHECK(rule.by_atk[1] == std::vector<int>{ 202 });
    const int m = ctrlblock::MatchDeclaration(s, { a0, a1 }, c, rule);
    REQUIRE(m >= 0);
    CHECK(c[static_cast<std::size_t>(m)].by_atk[0].size() == 1);
    CHECK(c[static_cast<std::size_t>(m)].by_atk[1].size() == 1);
}

TEST_CASE("ctrl_block enumerate: a wide token board stays small; a wide distinct board reports its cap")
{
    {
        // 20 identical 1/1 spirits (gifted tokens) against 6 identical 2/2 attackers: the distinct declarations are
        // the ways to split up to 20 blockers over 6 unordered attackers.
        GameState s = CbFresh(kCbRule);
        std::vector<int> atk;
        for (int k = 0; k < 6; ++k) { atk.push_back(CbCreature(s, "2/2", 2, 2, 100 + k, 0)); }
        for (int j = 0; j < 20; ++j) { CbCreature(s, "1/1 Spirit", 1, 1, 200 + j, 1); }
        int total = 0;
        bool capped = true;
        const std::vector<ctrlblock::Plan> c = ctrlblock::EnumerateDeclarations(s, atk, 64, &total, &capped);
        CHECK_FALSE(capped);
        CHECK(c.size() == 64);
        CHECK(total > 64);
        CHECK(total < 20000);
    }
    {
        // 14 distinct blockers against 8 distinct attackers: 9^14 assignments; the limits bind and say so, and the
        // list returned is still the fewest-blocker declarations, all legal.
        GameState s = CbFresh(kCbRule);
        std::vector<int> atk;
        for (int k = 0; k < 8; ++k) { atk.push_back(CbCreature(s, "atk " + std::to_string(k), 2 + k, 2 + k, 100 + k, 0)); }
        for (int j = 0; j < 14; ++j) { CbCreature(s, "blk " + std::to_string(j), 1 + j, 1 + j, 200 + j, 1); }
        int total = 0;
        bool capped = false;
        const std::vector<ctrlblock::Plan> c = ctrlblock::EnumerateDeclarations(s, atk, 64, &total, &capped);
        CHECK(capped);
        CHECK(total > 64);                                // a lower bound when capped
        REQUIRE(c.size() == 64);
        CHECK_FALSE(c[0].Any());
        for (std::size_t i = 1; i < c.size(); ++i)
        {
            std::size_t n = 0;
            for (const std::vector<int>& v : c[i].by_atk) { n += v.size(); }
            CHECK(n == 1);                                // 1 + 14 * 8 single blocks > 64: all single blocks
            CHECK(ctrlblock::LegalDeclaration(s, atk, c[i]));
        }
    }
}

namespace {
// The rule exactly as it was before the 2026-12-02 memoisation (ctrl_block launch blockers), kept verbatim as the
// reference: the memoised RulePlan must declare the same blocks on every board. (Unblockable() is internal to
// Blocking.cpp; the boards below hold no unblockable attacker, where it is false.)
namespace refold
{
int NeedToKill(const GameState& s, const Permanent& victim, bool source_deathtouch)
{
    if (victim.HasKeyword(Keyword::Indestructible)) { return INT_MAX; }
    if (source_deathtouch) { return 1; }
    return std::max(1, LethalToughness(victim, s) - victim.damage);
}
// The rule's value as of the 2026-12-02 keyword audit (the memoisation reference only checks the memoisation, so it
// reads the same value as the rule).
int ValueOf(const GameState& s, const Permanent& p)
{
    const bool ds = CreatureHasDoubleStrike(p, s);
    int v = std::max(0, CombatPowerOf(p, s)) * (ds ? 2 : 1) + std::max(0, LethalToughness(p, s) - p.damage);
    const std::uint16_t ev = ctrlblock::EvasionOf(s, p);
    if (!ds && CreatureHasFirstStrike(p, s)) { ++v; }
    if (CreatureHasDeathtouch(p, s)) { ++v; }
    if ((ev & CardParams::kEvFlying) != 0) { ++v; }
    if ((ev & CardParams::kEvTrample) != 0) { ++v; }
    if ((ev & CardParams::kEvMenace) != 0) { ++v; }
    if (CreatureHasLifelink(p, s)) { ++v; }
    if (p.HasKeyword(Keyword::Indestructible)) { v += 2; }
    return v;
}
int FindByNumber(const GameState& s, int num)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { return i; } }
    return -1;
}
struct BlkInfo { int num; int value; };
ctrlblock::Plan RulePlan(const GameState& s, const std::vector<int>& atk_idx)
{
    using namespace ctrlblock;
    Plan plan;
    plan.by_atk.resize(atk_idx.size());
    if (atk_idx.empty()) { return plan; }
    const int defender = 1 - s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    std::vector<BlkInfo> blk;
    for (const Permanent& p : s.battlefield)
    {
        if (IsPotentialBlocker(p, defender)) { blk.push_back({ p.card.m_number, ValueOf(s, p) }); }
    }
    if (blk.empty()) { return plan; }
    std::stable_sort(blk.begin(), blk.end(), [](const BlkInfo& x, const BlkInfo& y) { return x.value < y.value; });
    const std::size_t na = atk_idx.size();
    std::vector<int> aval(na), dmg(na);
    std::vector<char> menace(na), blockable(na);
    for (std::size_t k = 0; k < na; ++k)
    {
        const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        aval[k] = ValueOf(s, a);
        dmg[k] = UnblockedDamage(s, a);
        menace[k] = HasMenace(a, s) ? 1 : 0;
        blockable[k] = (false || (menace[k] && MaxOneBlocker(s, a))) ? 0 : 1;
    }
    std::vector<std::size_t> by_value(na);
    for (std::size_t k = 0; k < na; ++k) { by_value[k] = k; }
    std::stable_sort(by_value.begin(), by_value.end(), [&](std::size_t x, std::size_t y) { return aval[x] > aval[y]; });
    std::vector<char> used(blk.size(), 0);
    auto bperm = [&](std::size_t j) -> const Permanent& { return s.battlefield[static_cast<std::size_t>(FindByNumber(s, blk[j].num))]; };
    auto aperm = [&](std::size_t k) -> const Permanent& { return s.battlefield[static_cast<std::size_t>(atk_idx[k])]; };
    auto open = [&](std::size_t k) { return blockable[k] && plan.by_atk[k].empty(); };
    for (int pass = 0; pass < 2; ++pass)
    {
        for (std::size_t k : by_value)
        {
            if (!open(k) || menace[k]) { continue; }
            for (std::size_t j = 0; j < blk.size(); ++j)
            {
                if (used[j] || !CanBlock(s, bperm(j), aperm(k))) { continue; }
                const Duel d = OneOnOne(s, bperm(j), aperm(k));
                if (!d.a_dies) { continue; }
                if (pass == 0 && d.b_dies) { continue; }
                if (pass == 1 && (!d.b_dies || blk[j].value > aval[k])) { continue; }
                if (IsReflector(s, aperm(k)) && d.b_dealt > d.stopped) { continue; }
                plan.by_atk[k].push_back(blk[j].num);
                used[j] = 1;
                break;
            }
        }
    }
    // 2b (2026-12-03): gang blocks, unmemoised, through the public BestGang.
    for (std::size_t k : by_value)
    {
        if (!open(k)) { continue; }
        std::vector<int> cands;
        for (std::size_t j = 0; j < blk.size(); ++j)
        { if (!used[j] && CanBlock(s, bperm(j), aperm(k))) { cands.push_back(blk[j].num); } }
        const Gang g = BestGang(s, aperm(k), cands);
        if (!g.found) { continue; }
        for (int num : g.nums)
        {
            plan.by_atk[k].push_back(num);
            for (std::size_t j = 0; j < blk.size(); ++j) { if (blk[j].num == num) { used[j] = 1; } }
        }
    }
    for (std::size_t j = 0; j < blk.size(); ++j)
    {
        if (used[j]) { continue; }
        int best = -1, best_stop = 0;
        for (std::size_t k = 0; k < na; ++k)
        {
            if (!open(k) || menace[k] || !CanBlock(s, bperm(j), aperm(k))) { continue; }
            const Duel d = OneOnOne(s, bperm(j), aperm(k));
            if (d.b_dies) { continue; }
            const int net = d.stopped - (IsReflector(s, aperm(k)) ? d.b_dealt : 0);
            if (net > best_stop) { best_stop = net; best = static_cast<int>(k); }
        }
        if (best >= 0) { plan.by_atk[static_cast<std::size_t>(best)].push_back(blk[j].num); used[j] = 1; }
    }
    const int life = s.players[defender].life;
    auto incoming = [&]() {
        int t = 0;
        for (std::size_t k = 0; k < na; ++k)
        {
            if (plan.by_atk[k].empty()) { t += dmg[k]; continue; }
            if (plan.by_atk[k].size() == 1)
            { t += OneOnOne(s, s.battlefield[static_cast<std::size_t>(FindByNumber(s, plan.by_atk[k][0]))], aperm(k)).to_player; }
            else if (HasTrample(aperm(k), s))
            {
                int need = 0;
                for (int num : plan.by_atk[k])
                { need += NeedToKill(s, s.battlefield[static_cast<std::size_t>(FindByNumber(s, num))], CreatureHasDeathtouch(aperm(k), s)); }
                t += std::max(0, dmg[k] + ctrlblock::RampageOf(aperm(k)) * static_cast<int>(plan.by_atk[k].size() - 1) - need);
            }
        }
        return t;
    };
    while (incoming() >= life)
    {
        int best_k = -1, best_stop = 0;
        std::vector<std::size_t> best_js;
        for (std::size_t k = 0; k < na; ++k)
        {
            if (!open(k)) { continue; }
            std::vector<std::size_t> js;
            for (std::size_t j = 0; j < blk.size(); ++j)
            { if (!used[j] && CanBlock(s, bperm(j), aperm(k))) { js.push_back(j); } }
            if (js.empty() || (menace[k] && js.size() < 2)) { continue; }
            int stop = 0;
            std::vector<std::size_t> pick;
            if (!menace[k])
            {
                for (std::size_t j : js)
                {
                    const int st = OneOnOne(s, bperm(j), aperm(k)).stopped;
                    if (st > stop) { stop = st; pick = { j }; }
                }
            }
            else
            {
                pick = { js[0], js[1] };
                int need = 0;
                for (std::size_t j : pick) { need += NeedToKill(s, bperm(j), CreatureHasDeathtouch(aperm(k), s)); }
                stop = HasTrample(aperm(k), s) ? std::min(dmg[k], need) : dmg[k];
            }
            if (stop > best_stop) { best_stop = stop; best_k = static_cast<int>(k); best_js = pick; }
        }
        if (best_k < 0) { break; }
        for (std::size_t j : best_js) { plan.by_atk[static_cast<std::size_t>(best_k)].push_back(blk[j].num); used[j] = 1; }
    }
    // Step 5 (2026-12-26) is one shared post-pass on the declaration, not part of the memoisation under test.
    ctrlblock::SurviveReassign(s, atk_idx, plan);
    return plan;
}
}  // namespace refold
}  // namespace

TEST_CASE("ctrl_block rule: the memoised RulePlan declares exactly what the unmemoised rule did (random boards)")
{
    unsigned rng = 777;
    auto next = [&rng](unsigned m) { rng = rng * 1103515245u + 12345u; return (rng >> 16) % m; };
    const Keyword akw[] = { Keyword::Flying, Keyword::Trample, Keyword::Deathtouch, Keyword::FirstStrike,
                            Keyword::DoubleStrike, Keyword::Menace, Keyword::Indestructible, Keyword::Lifelink };
    const Keyword bkw[] = { Keyword::Flying, Keyword::Reach, Keyword::Deathtouch, Keyword::FirstStrike,
                            Keyword::DoubleStrike, Keyword::Indestructible, Keyword::Lifelink };
    int with_blocks = 0;
    for (int trial = 0; trial < 3000; ++trial)
    {
        GameState s = CbFresh(kCbRule);
        s.players[1].life = 1 + static_cast<int>(next(20));
        std::vector<int> atk;
        const int na = 1 + static_cast<int>(next(5));
        const int nb = static_cast<int>(next(7));
        // interleave attackers and blockers on the battlefield
        int ka = 0, kb = 0;
        while (ka < na || kb < nb)
        {
            const bool put_a = kb >= nb || (ka < na && next(2) == 0);
            const int pw = static_cast<int>(next(7)), tg = 1 + static_cast<int>(next(6));
            if (put_a)
            {
                const int i = CbCreature(s, "a" + std::to_string(next(3)), pw, tg, 100 + ka, 0);
                if (next(3) == 0) { s.battlefield[static_cast<std::size_t>(i)].card.AddKeyword(akw[next(8)]); }
                if (next(6) == 0) { s.battlefield[static_cast<std::size_t>(i)].card.AddKeyword(akw[next(8)]); }
                atk.push_back(i);
                ++ka;
            }
            else
            {
                const int i = CbCreature(s, "b" + std::to_string(next(3)), pw, tg, 200 + kb, 1);
                if (next(3) == 0) { s.battlefield[static_cast<std::size_t>(i)].card.AddKeyword(bkw[next(7)]); }
                if (next(5) == 0) { s.battlefield[static_cast<std::size_t>(i)].damage = static_cast<int>(next(static_cast<unsigned>(tg))); }
                if (next(8) == 0) { s.battlefield[static_cast<std::size_t>(i)].tapped = true; }
                ++kb;
            }
        }
        const ctrlblock::Plan now = ctrlblock::RulePlan(s, atk);
        const ctrlblock::Plan ref = refold::RulePlan(s, atk);
        CHECK(now.by_atk == ref.by_atk);
        if (now.Any()) { ++with_blocks; }
    }
    CHECK(with_blocks > 1000);   // the boards exercise the rule, not just empty declarations
}

TEST_CASE("ctrl_block: Policy::None keeps every 'the opponent never blocks' premise (CtrlDefenderBlocks)")
{
    // Arm (c) of the v2 replay: bodies on the battlefield, never blocking. An evasion grant is inert there, exactly as
    // in goldfish, so it is not written (no sim-key split) and the never-blocks prunes (Rogue's Passage, Merfolk
    // Sovereign, the Wolf Run fold) stay on. Only a blocking policy lifts them.
    GameState s = CbFresh(0);
    CHECK_FALSE(CtrlDefenderBlocks(s));
    s.ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None);
    CHECK_FALSE(CtrlDefenderBlocks(s));
    s.ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None) | ctrlblock::kAttackAll;
    CHECK_FALSE(CtrlDefenderBlocks(s));
    const int a = CbCreature(s, "2/2", 2, 2, 101, 0);
    GrantTempEvasion(s, s.battlefield[static_cast<std::size_t>(a)], CardParams::kEvTrample);
    CHECK(s.battlefield[static_cast<std::size_t>(a)].temp_evasion == 0);
    s.ctrl_block = kCbRule;
    CHECK(CtrlDefenderBlocks(s));
    CbCreature(s, "blocker", 1, 1, 201, 1);   // a possible blocker (CtrlBlockerPossible), so the grant is live
    GrantTempEvasion(s, s.battlefield[static_cast<std::size_t>(a)], CardParams::kEvTrample);
    CHECK(s.battlefield[static_cast<std::size_t>(a)].temp_evasion == CardParams::kEvTrample);
}

// ============================================================================================================
// GANG blocks (design 5.6.1, "Gang blocks"; USER 2026-12-03: "sometimes multi-blocking to kill something is the best
// move. Particularly if you have smaller creatures than the opponent."): the rule's step 2b and the threat test.
// ============================================================================================================
namespace {
std::vector<int> CbSorted(std::vector<int> v) { std::sort(v.begin(), v.end()); return v; }
}  // namespace

TEST_CASE("ctrl_block gang: two blockers kill with combined damage; the real combat agrees")
{
    // A 4/4 (value 8) into two 2/3s (value 5 each): neither kills alone; together 4 damage. The 4/4 kills one of them
    // (3 lethal) and puts 1 on the other: 5 lost <= 8.
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "4/4", 4, 4, 101, 0);
    CbCreature(s, "2/3 x", 2, 3, 201, 1);
    CbCreature(s, "2/3 y", 2, 3, 202, 1);
    const ctrlblock::Plan p = ctrlblock::RulePlan(s, { a });
    CHECK(CbSorted(p.by_atk[0]) == std::vector<int>{ 201, 202 });
    CHECK(ctrlblock::LegalDeclaration(s, { a }, p));
    const ctrlblock::GangOutcome o = ctrlblock::ResolveBlock(s, s.battlefield[static_cast<std::size_t>(a)], { 201, 202 });
    CHECK(o.a_dies);
    CHECK(static_cast<int>(o.b_dies[0]) + static_cast<int>(o.b_dies[1]) == 1);
    CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
    const int life = s.players[1].life;
    CbCombat(s, { a }, p.by_atk);
    CHECK(CbFind(s, 101) == nullptr);
    CHECK(static_cast<int>(CbFind(s, 201) != nullptr) + static_cast<int>(CbFind(s, 202) != nullptr) == 1);
    CHECK(s.players[1].life == life);
}

TEST_CASE("ctrl_block gang: three 1/1s kill a 3/3 (USER: smaller creatures than the opponent)")
{
    // Two 1/1s deal 2 < 3; three deal 3. The 3/3 (value 6) kills all three 1/1s (value 2 each): 6 lost <= 6, even.
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "3/3", 3, 3, 101, 0);
    CbCreature(s, "1/1 a", 1, 1, 201, 1);
    CbCreature(s, "1/1 b", 1, 1, 202, 1);
    CHECK_FALSE(ctrlblock::RulePlan(s, { a }).Any());
    CHECK_FALSE(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
    CbCreature(s, "1/1 c", 1, 1, 203, 1);
    const ctrlblock::Plan p = ctrlblock::RulePlan(s, { a });
    CHECK(CbSorted(p.by_atk[0]) == std::vector<int>{ 201, 202, 203 });
    CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
    CHECK(CbHold(s, a));                         // alone into three 1/1s it dies and nothing gets through
    CbCombat(s, { a }, p.by_atk);
    CHECK(CbFind(s, 101) == nullptr);
}

TEST_CASE("ctrl_block gang: the loss gate refuses a gang that loses more than the attacker is worth")
{
    // A 4/3 (value 7) into two 2/2s (value 4 each): they kill it, but it kills both (2 + 2): 8 lost > 7.
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "4/3", 4, 3, 101, 0);
    CbCreature(s, "2/2 x", 2, 2, 201, 1);
    CbCreature(s, "2/2 y", 2, 2, 202, 1);
    CHECK_FALSE(ctrlblock::RulePlan(s, { a }).Any());
    CHECK_FALSE(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
    CHECK_FALSE(CbHold(s, a));
    const ctrlblock::Gang ung = ctrlblock::BestGang(s, s.battlefield[static_cast<std::size_t>(a)], { 201, 202 }, false);
    CHECK(ung.found);                            // a gang CAN kill it (the ungated upper bound)
    SUBCASE("four 1/1s would kill it too, but the smallest killing k is what counts: three 1/1s lose 6 <= 7")
    {
        GameState t = CbFresh(kCbRule);
        const int b = CbCreature(t, "4/3", 4, 3, 101, 0);
        for (int i = 0; i < 4; ++i) { CbCreature(t, "1/1 " + std::to_string(i), 1, 1, 201 + i, 1); }
        const ctrlblock::Plan p = ctrlblock::RulePlan(t, { b });
        CHECK(p.by_atk[0].size() == 3);
    }
}

TEST_CASE("ctrl_block gang: among killing sets of the smallest k, the least value lost wins over the smaller total")
{
    // A 4/4 (value 8) vs 2/2 A, 2/2 B (value 4 each), 2/5 C (value 7). {A, B} kills it but loses both (8, total 8);
    // {A, C} kills it and loses only A (4, total 11).
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "4/4", 4, 4, 101, 0);
    CbCreature(s, "2/2 A", 2, 2, 201, 1);
    CbCreature(s, "2/2 B", 2, 2, 202, 1);
    CbCreature(s, "2/5 C", 2, 5, 203, 1);
    const ctrlblock::Plan p = ctrlblock::RulePlan(s, { a });
    CHECK(CbSorted(p.by_atk[0]) == std::vector<int>{ 201, 203 });
}

TEST_CASE("ctrl_block gang: a first striker kills one of the pair before it deals damage")
{
    // A 3/3 first strike (value 7) into two 2/2s: it kills one in the first-strike step, the other deals 2 < 3. Not a
    // kill, so no gang; a third 2/2 makes it one (two survive the first step and deal 4).
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "3/3 fs", 3, 3, 101, 0, { Keyword::FirstStrike });
    CbCreature(s, "2/2 x", 2, 2, 201, 1);
    CbCreature(s, "2/2 y", 2, 2, 202, 1);
    const ctrlblock::GangOutcome o = ctrlblock::ResolveBlock(s, s.battlefield[static_cast<std::size_t>(a)], { 201, 202 });
    CHECK_FALSE(o.a_dies);
    CHECK(static_cast<int>(o.b_dies[0]) + static_cast<int>(o.b_dies[1]) == 1);
    CHECK(o.dealt_to_a == 2);
    CHECK_FALSE(ctrlblock::RulePlan(s, { a }).Any());
    CHECK_FALSE(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
    CbCreature(s, "2/2 z", 2, 2, 203, 1);
    const ctrlblock::Plan p = ctrlblock::RulePlan(s, { a });
    CHECK(p.by_atk[0].size() == 3);
    GameState t = s;
    CbCombat(t, { a }, p.by_atk);
    CHECK(CbFind(t, 101) == nullptr);
    int alive = 0;
    for (int n : { 201, 202, 203 }) { if (CbFind(t, n) != nullptr) { ++alive; } }
    CHECK(alive == 2);
}

TEST_CASE("ctrl_block gang: a deathtouch attacker splits 1 + 1 and kills both blockers")
{
    // A 3/3 deathtouch (value 7): two 2/2s (8) kill it but both die -> refused; a 2/2 and a 1/1 (6) -> taken.
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "3/3 dt", 3, 3, 101, 0, { Keyword::Deathtouch });
    CbCreature(s, "2/2 x", 2, 2, 201, 1);
    CbCreature(s, "2/2 y", 2, 2, 202, 1);
    const ctrlblock::GangOutcome o = ctrlblock::ResolveBlock(s, s.battlefield[static_cast<std::size_t>(a)], { 201, 202 });
    CHECK(o.a_dies);
    CHECK(o.b_dies[0]);
    CHECK(o.b_dies[1]);
    CHECK_FALSE(ctrlblock::RulePlan(s, { a }).Any());
    GameState t = CbFresh(kCbRule);
    const int b = CbCreature(t, "3/3 dt", 3, 3, 101, 0, { Keyword::Deathtouch });
    CbCreature(t, "2/2", 2, 2, 201, 1);
    CbCreature(t, "1/1", 1, 1, 202, 1);
    const ctrlblock::Plan p = ctrlblock::RulePlan(t, { b });
    CHECK(CbSorted(p.by_atk[0]) == std::vector<int>{ 201, 202 });
    CbCombat(t, { b }, p.by_atk);
    CHECK(CbFind(t, 101) == nullptr);
    CHECK(CbFind(t, 201) == nullptr);
    CHECK(CbFind(t, 202) == nullptr);
}

TEST_CASE("ctrl_block gang: a trampler assigns lethal to each blocker and the rest to the player")
{
    // A 5/4 trample (value 10) into two 2/2s: 4 kills it; it puts 2 + 2 and tramples 1 over. 8 lost <= 10.
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "5/4 trample", 5, 4, 101, 0, { Keyword::Trample });
    CbCreature(s, "2/2 x", 2, 2, 201, 1);
    CbCreature(s, "2/2 y", 2, 2, 202, 1);
    const ctrlblock::Plan p = ctrlblock::RulePlan(s, { a });
    CHECK(p.by_atk[0].size() == 2);
    const ctrlblock::GangOutcome o = ctrlblock::ResolveBlock(s, s.battlefield[static_cast<std::size_t>(a)], p.by_atk[0]);
    CHECK(o.to_player == 1);
    const int life = s.players[1].life;
    CbCombat(s, { a }, p.by_atk);
    CHECK(s.players[1].life == life - 1);
    CHECK(CbFind(s, 101) == nullptr);
}

TEST_CASE("ctrl_block gang: menace is gang-blocked to kill; a flier with one reach blocker is not")
{
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "3/3 menace", 3, 3, 101, 0, { Keyword::Menace });
    CbCreature(s, "2/2 x", 2, 2, 201, 1);
    CbCreature(s, "2/2 y", 2, 2, 202, 1);
    const ctrlblock::Plan p = ctrlblock::RulePlan(s, { a });
    CHECK(p.by_atk[0].size() == 2);
    CHECK(ctrlblock::LegalDeclaration(s, { a }, p));
    CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
    GameState t = CbFresh(kCbRule);
    const int f = CbCreature(t, "3/3 flier", 3, 3, 101, 0, { Keyword::Flying });
    CbCreature(t, "2/2 reach", 2, 2, 201, 1, { Keyword::Reach });
    CbCreature(t, "2/2 ground", 2, 2, 202, 1);
    CbCreature(t, "2/2 ground b", 2, 2, 203, 1);
    CHECK_FALSE(ctrlblock::RulePlan(t, { f }).Any());
    CHECK_FALSE(ctrlblock::Threatened(t, t.battlefield[static_cast<std::size_t>(f)]));
    CbCreature(t, "2/2 reach b", 2, 2, 204, 1, { Keyword::Reach });
    CHECK(CbSorted(ctrlblock::RulePlan(t, { f }).by_atk[0]) == std::vector<int>{ 201, 204 });
}

TEST_CASE("ctrl_block gang: the projection resolves a gang with the combat's ordering (light-attrition count)")
{
    // One 3/3 into three 1/1s: the projected combat loses the attacker (lost 1 of 1 sent) and gets nothing through.
    GameState s = CbFresh(kCbRule);
    CbCreature(s, "3/3", 3, 3, 101, 0);
    for (int i = 0; i < 3; ++i) { CbCreature(s, "1/1 " + std::to_string(i), 1, 1, 201 + i, 1); }
    const ctrlblock::ClockProjection pr = ctrlblock::ProjectAttack(s, 0, { 101 });
    REQUIRE(!pr.lost.empty());
    CHECK(pr.lost[0] == 1);
    CHECK(pr.through[0] == 0);
    CHECK(pr.kill == -1);
}

TEST_CASE("ctrl_block gang: ResolveBlock matches the combat core on random gangs")
{
    unsigned rng = 4242;
    auto next = [&rng](unsigned m) { rng = rng * 1103515245u + 12345u; return (rng >> 16) % m; };
    const Keyword akw[] = { Keyword::Trample, Keyword::Deathtouch, Keyword::FirstStrike, Keyword::DoubleStrike,
                            Keyword::Indestructible, Keyword::Lifelink };
    const Keyword bkw[] = { Keyword::Deathtouch, Keyword::FirstStrike, Keyword::DoubleStrike, Keyword::Indestructible,
                            Keyword::Lifelink };
    int a_died = 0, some_b_died = 0;
    for (int trial = 0; trial < 2000; ++trial)
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "a", static_cast<int>(next(8)), 1 + static_cast<int>(next(7)), 101, 0);
        if (next(2) == 0) { s.battlefield[static_cast<std::size_t>(a)].card.AddKeyword(akw[next(6)]); }
        if (next(4) == 0) { s.battlefield[static_cast<std::size_t>(a)].card.AddKeyword(akw[next(6)]); }
        const int nb = 2 + static_cast<int>(next(3));
        std::vector<int> bl;
        for (int j = 0; j < nb; ++j)
        {
            const int tg = 1 + static_cast<int>(next(5));
            const int i = CbCreature(s, "b" + std::to_string(j), static_cast<int>(next(5)), tg, 201 + j, 1);
            if (next(3) == 0) { s.battlefield[static_cast<std::size_t>(i)].card.AddKeyword(bkw[next(5)]); }
            if (next(5) == 0) { s.battlefield[static_cast<std::size_t>(i)].damage = static_cast<int>(next(static_cast<unsigned>(tg))); }
            bl.push_back(201 + j);
        }
        const ctrlblock::GangOutcome o = ctrlblock::ResolveBlock(s, s.battlefield[static_cast<std::size_t>(a)], bl);
        const int life = s.players[1].life;
        GameState t = s;
        CbCombat(t, { a }, { bl });
        CHECK(o.a_dies == (CbFind(t, 101) == nullptr));
        for (std::size_t j = 0; j < bl.size(); ++j) { CHECK(static_cast<bool>(o.b_dies[j]) == (CbFind(t, bl[j]) == nullptr)); }
        CHECK(t.players[1].life == life - o.to_player + o.lifelink);
        if (o.a_dies) { ++a_died; }
        for (char d : o.b_dies) { if (d) { ++some_b_died; break; } }
    }
    CHECK(a_died > 300);
    CHECK(some_b_died > 300);
}

TEST_CASE("ctrl_block gang: no threat where the rule would trade one-on-one (a trade is not dying for nothing)")
{
    // A 1/1 into two 1/1s: a gang of both kills it losing one (2 <= 2), but the rule's step 2 trades one 1/1 for it
    // first, and a single trade never threatens. (Census 2026-12-03: Stuffy Doll's Nomads en-Kor was held from round 2.)
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "1/1", 1, 1, 101, 0);
    CbCreature(s, "1/1 x", 1, 1, 201, 1);
    CbCreature(s, "1/1 y", 1, 1, 202, 1);
    CHECK(ctrlblock::RulePlan(s, { a }).by_atk[0].size() == 1);
    CHECK_FALSE(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));
    CHECK_FALSE(CbHold(s, a));
    // a worse single trade (the blocker worth more) is not taken by the rule, so the gang threat stands
    GameState t = CbFresh(kCbRule);
    const int b = CbCreature(t, "3/2", 3, 2, 101, 0);           // value 5
    CbCreature(t, "3/3 flier", 3, 3, 201, 1, { Keyword::Flying }); // value 7: kills it, dies, worse trade
    CbCreature(t, "1/1 a", 1, 1, 202, 1);
    CbCreature(t, "1/1 b", 1, 1, 203, 1);
    const ctrlblock::Plan p = ctrlblock::RulePlan(t, { b });
    // {1/1, 3/3 flier} kills it and loses only the 1/1 (2), beating {1/1, 1/1} (it kills both: 4)
    CHECK(CbSorted(p.by_atk[0]) == std::vector<int>{ 201, 202 });
    CHECK(ctrlblock::Threatened(t, t.battlefield[static_cast<std::size_t>(b)]));
}

TEST_CASE("ctrl_block gang: rampage pumps the attacker per blocker beyond the first (CR 702.23, Varchild's War-Riders)")
{
    // Census 2026-12-04 (Creature Giving): rampage was an inert tag, so four 1/1 Survivors "killed" the 3/4 War-Riders
    // (4 damage); with rampage 1 four blockers make it 6/7 and it kills all four, trampling 2 over.
    CbLoadDb();
    {
        GameState r = CbFresh(kCbRule);
        const int w = CbReal(r, "Varchild's War-Riders", 101, 0);
        CHECK(ctrlblock::RampageOf(r.battlefield[static_cast<std::size_t>(w)]) == 1);
    }
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "3/4 rampager", 3, 4, 101, 0, { Keyword::Trample, Keyword::Rampage });
    for (int i = 0; i < 4; ++i) { CbCreature(s, "1/1 " + std::to_string(i), 1, 1, 201 + i, 1); }
    const Permanent& ap = s.battlefield[static_cast<std::size_t>(a)];
    const ctrlblock::GangOutcome o = ctrlblock::ResolveBlock(s, ap, { 201, 202, 203, 204 });
    CHECK_FALSE(o.a_dies);
    CHECK(std::count(o.b_dies.begin(), o.b_dies.end(), 1) == 4);
    CHECK(o.to_player == 2);
    CHECK_FALSE(ctrlblock::BestGang(s, ap, { 201, 202, 203, 204 }, /*gated=*/false).found);   // no gang can kill it
    CHECK_FALSE(ctrlblock::RulePlan(s, { a }).Any());
    CHECK_FALSE(ctrlblock::Threatened(s, ap));
    CHECK_FALSE(CbHold(s, a));
    // the real combat agrees: forced four-blocker declaration, the rampager survives as a 6/7 for the turn
    const int life = s.players[1].life;
    GameState t = s;
    CbCombat(t, { a }, { { 201, 202, 203, 204 } });
    REQUIRE(CbFind(t, 101) != nullptr);
    CHECK(CbFind(t, 101)->temp_power_bonus == 3);
    CHECK(CbFind(t, 101)->temp_tough_bonus == 3);
    for (int i = 0; i < 4; ++i) { CHECK(CbFind(t, 201 + i) == nullptr); }
    CHECK(t.players[1].life == life - 2);
    // one blocker: no rampage bonus (nothing beyond the first)
    GameState u = s;
    CbCombat(u, { a }, { { 201 } });
    REQUIRE(CbFind(u, 101) != nullptr);
    CHECK(CbFind(u, 101)->temp_power_bonus == 0);
    // without rampage the same two 2/2s kill a 3/4 (4 damage); with it, 4 < 5 and it survives
    GameState v = CbFresh(kCbRule);
    const int b = CbCreature(v, "3/4 rampager", 3, 4, 101, 0, { Keyword::Rampage });
    CbCreature(v, "2/2 x", 2, 2, 201, 1);
    CbCreature(v, "2/2 y", 2, 2, 202, 1);
    CHECK_FALSE(ctrlblock::ResolveBlock(v, v.battlefield[static_cast<std::size_t>(b)], { 201, 202 }).a_dies);
    CHECK_FALSE(ctrlblock::Threatened(v, v.battlefield[static_cast<std::size_t>(b)]));
    GameState x = CbFresh(kCbRule);
    const int c = CbCreature(x, "3/4 plain", 3, 4, 101, 0);
    CbCreature(x, "2/2 x", 2, 2, 201, 1);
    CbCreature(x, "2/2 y", 2, 2, 202, 1);
    CHECK(ctrlblock::ResolveBlock(x, x.battlefield[static_cast<std::size_t>(c)], { 201, 202 }).a_dies);
}

TEST_CASE("ctrl_block gang: ResolveBlock matches the combat core on random gangs against a rampager")
{
    unsigned rng = 977;
    auto next = [&rng](unsigned m) { rng = rng * 1103515245u + 12345u; return (rng >> 16) % m; };
    const Keyword akw[] = { Keyword::Trample, Keyword::Deathtouch, Keyword::FirstStrike, Keyword::DoubleStrike,
                            Keyword::Lifelink };
    const Keyword bkw[] = { Keyword::Deathtouch, Keyword::FirstStrike, Keyword::DoubleStrike, Keyword::Lifelink };
    int a_died = 0, a_lived = 0;
    for (int trial = 0; trial < 600; ++trial)
    {
        GameState s = CbFresh(kCbRule);
        const int a = CbCreature(s, "a", static_cast<int>(next(6)), 1 + static_cast<int>(next(5)), 101, 0, { Keyword::Rampage });
        if (next(2) == 0) { s.battlefield[static_cast<std::size_t>(a)].card.AddKeyword(akw[next(5)]); }
        const int nb = 2 + static_cast<int>(next(3));
        std::vector<int> bl;
        for (int j = 0; j < nb; ++j)
        {
            const int i = CbCreature(s, "b" + std::to_string(j), static_cast<int>(next(5)), 1 + static_cast<int>(next(4)), 201 + j, 1);
            if (next(3) == 0) { s.battlefield[static_cast<std::size_t>(i)].card.AddKeyword(bkw[next(4)]); }
            bl.push_back(201 + j);
        }
        const ctrlblock::GangOutcome o = ctrlblock::ResolveBlock(s, s.battlefield[static_cast<std::size_t>(a)], bl);
        const int life = s.players[1].life;
        GameState t = s;
        CbCombat(t, { a }, { bl });
        CHECK(o.a_dies == (CbFind(t, 101) == nullptr));
        for (std::size_t j = 0; j < bl.size(); ++j) { CHECK(static_cast<bool>(o.b_dies[j]) == (CbFind(t, bl[j]) == nullptr)); }
        CHECK(t.players[1].life == life - o.to_player + o.lifelink);
        if (o.a_dies) { ++a_died; } else { ++a_lived; }
    }
    CHECK(a_died > 50);
    CHECK(a_lived > 50);
}

// ---- the keyword audit (2026-12-04; logs/control-mode/ctrl-keyword-audit.md): combat text the goldfish never needed ----
namespace {
int CbLand(GameState& s, const std::string& name, int number, int controller = 0)
{
    const int i = CbReal(s, name, number, controller);
    s.battlefield[static_cast<std::size_t>(i)].entered_this_turn = false;
    return i;
}
int CbAttach(GameState& s, const std::string& aura, int number, int host, bool equipment = false)
{
    const int i = CbReal(s, aura, number, 0);
    if (equipment) { s.battlefield[static_cast<std::size_t>(i)].equipped_to = host; }
    else { s.battlefield[static_cast<std::size_t>(i)].aura_attached_to = host; }
    return i;
}
}  // namespace

TEST_CASE("ctrl_block audit: fear -- only artifact and/or black creatures block it (Shriekmaw, Dimir House Guard)")
{
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "fear 2/2", 2, 2, 101, 0, { Keyword::Fear });
    const int body = CbCreature(s, "colourless 3/3", 3, 3, 201, 1);
    const int blk = CbCreature(s, "black 3/3", 3, 3, 202, 1);
    s.battlefield[static_cast<std::size_t>(blk)].card.AddColor(Color::Black);
    const int art = CbCreature(s, "artifact 3/3", 3, 3, 203, 1);
    s.battlefield[static_cast<std::size_t>(art)].card.AddType(CardType::Artifact);
    const Permanent& ap = s.battlefield[static_cast<std::size_t>(a)];
    CHECK_FALSE(ctrlblock::CanBlock(s, s.battlefield[static_cast<std::size_t>(body)], ap));
    CHECK(ctrlblock::CanBlock(s, s.battlefield[static_cast<std::size_t>(blk)], ap));
    CHECK(ctrlblock::CanBlock(s, s.battlefield[static_cast<std::size_t>(art)], ap));
    GameState t = CbFresh(kCbRule);
    const int a2 = CbReal(t, "Shriekmaw", 101, 0);
    CbCreature(t, "colourless 3/3", 3, 3, 201, 1);
    CHECK_FALSE(ctrlblock::RulePlan(t, { a2 }).Any());
    CHECK_FALSE(ctrlblock::Threatened(t, t.battlefield[static_cast<std::size_t>(a2)]));
}

TEST_CASE("ctrl_block audit: Jump (Cid) flies on its controller's turn; Colossus Hammer removes flying")
{
    GameState s = CbFresh(kCbRule);
    const int cid = CbReal(s, "Cid, Freeflier Pilot", 101, 0);
    const int ground = CbCreature(s, "ground 3/3", 3, 3, 201, 1);
    CHECK(ctrlblock::HasFlying(s.battlefield[static_cast<std::size_t>(cid)], s));
    CHECK_FALSE(ctrlblock::CanBlock(s, s.battlefield[static_cast<std::size_t>(ground)], s.battlefield[static_cast<std::size_t>(cid)]));
    GameState o = s;
    o.active_player_index = 1;
    CHECK_FALSE(ctrlblock::HasFlying(o.battlefield[static_cast<std::size_t>(cid)], o));
    GameState h = CbFresh(kCbRule);
    const int fl = CbCreature(h, "flyer 1/1", 1, 1, 101, 0, { Keyword::Flying });
    const int g2 = CbCreature(h, "ground 3/3", 3, 3, 201, 1);
    CHECK_FALSE(ctrlblock::CanBlock(h, h.battlefield[static_cast<std::size_t>(g2)], h.battlefield[static_cast<std::size_t>(fl)]));
    CbAttach(h, "Colossus Hammer", 301, 101, /*equipment=*/true);
    CHECK_FALSE(ctrlblock::HasFlying(h.battlefield[static_cast<std::size_t>(fl)], h));
    CHECK(ctrlblock::CanBlock(h, h.battlefield[static_cast<std::size_t>(g2)], h.battlefield[static_cast<std::size_t>(fl)]));
}

TEST_CASE("ctrl_block audit: umbra armor -- the Aura is destroyed instead, the projection agrees (Hyena Umbra)")
{
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "2/2", 2, 2, 101, 0);
    CbAttach(s, "Hyena Umbra", 301, 101);   // +1/+1 and first strike: a 3/3 first striker
    CbCreature(s, "5/5", 5, 5, 201, 1);
    const Permanent& ap = s.battlefield[static_cast<std::size_t>(a)];
    CHECK(ctrlblock::UmbraArmorOn(s, ap) == 301);
    CHECK(ctrlblock::SurvivesCombatDeath(s, ap));
    CHECK_FALSE(ctrlblock::ResolveBlock(s, ap, { 201 }).a_dies);
    CHECK_FALSE(ctrlblock::OneOnOne(s, *CbFind(s, 201), ap).a_dies);
    CHECK_FALSE(ctrlblock::Threatened(s, ap));
    GameState t = s;
    CbCombat(t, { a }, { { 201 } });
    REQUIRE(CbFind(t, 101) != nullptr);          // survived
    CHECK(CbFind(t, 101)->damage == 0);           // damage removed
    CHECK(CbFind(t, 301) == nullptr);             // the Umbra went instead
    CHECK(CbFind(t, 201) != nullptr);
    // a deathtouch blocker: still saved by the umbra
    GameState u = CbFresh(kCbRule);
    const int b = CbCreature(u, "2/2", 2, 2, 101, 0);
    CbAttach(u, "Spider Umbra", 301, 101);
    CbCreature(u, "1/1 deathtouch", 1, 1, 201, 1, { Keyword::Deathtouch });
    CbCombat(u, { b }, { { 201 } });
    REQUIRE(CbFind(u, 101) != nullptr);
    CHECK(CbFind(u, 301) == nullptr);
    CHECK(CbFind(u, 201) == nullptr);
}

TEST_CASE("ctrl_block audit: regeneration is bought when the mana is there (Deathbellow Raider, Ezuri, Krosan Warchief)")
{
    GameState s = CbFresh(kCbRule);
    const int a = CbReal(s, "Deathbellow Raider", 101, 0);   // 2/3
    s.battlefield[static_cast<std::size_t>(a)].entered_this_turn = false;
    CbCreature(s, "4/4", 4, 4, 201, 1);
    // no mana: it dies, and the projection says so
    {
        GameState t = s;
        CHECK_FALSE(ctrlblock::SurvivesCombatDeath(t, t.battlefield[static_cast<std::size_t>(a)]));
        CHECK(ctrlblock::ResolveBlock(t, t.battlefield[static_cast<std::size_t>(a)], { 201 }).a_dies);
        CbCombat(t, { a }, { { 201 } });
        CHECK(CbFind(t, 101) == nullptr);
    }
    // {2}{B} available: it regenerates (tapped, damage removed, the mana spent)
    CbLand(s, "Swamp", 401);
    CbLand(s, "Swamp", 402);
    CbLand(s, "Swamp", 403);
    {
        GameState t = s;
        const Permanent& ap = t.battlefield[static_cast<std::size_t>(a)];
        CHECK(ctrlblock::RegenerationFor(t, ap).found);
        CHECK(ctrlblock::SurvivesCombatDeath(t, ap));
        CHECK_FALSE(ctrlblock::ResolveBlock(t, ap, { 201 }).a_dies);
        CHECK_FALSE(ctrlblock::Threatened(t, ap));
        CbCombat(t, { a }, { { 201 } });
        REQUIRE(CbFind(t, 101) != nullptr);
        CHECK(CbFind(t, 101)->damage == 0);
        CHECK(CbFind(t, 101)->tapped);
        int tapped = 0;
        for (int n : { 401, 402, 403 }) { if (CbFind(t, n)->tapped) { ++tapped; } }
        CHECK(tapped == 3);
    }
    // another permanent's shield: Krosan Warchief regenerates a Beast (itself included), Ezuri only ANOTHER Elf
    GameState w = CbFresh(kCbRule);
    const int kw = CbReal(w, "Krosan Warchief", 101, 0);
    CbLand(w, "Forest", 401);
    CbLand(w, "Forest", 402);
    CHECK(ctrlblock::RegenerationFor(w, w.battlefield[static_cast<std::size_t>(kw)]).found);
    GameState e = CbFresh(kCbRule);
    const int ez = CbReal(e, "Ezuri, Renegade Leader", 101, 0);
    const int elf = CbReal(e, "Llanowar Elves", 102, 0);
    CbLand(e, "Forest", 401);
    CHECK_FALSE(ctrlblock::RegenerationFor(e, e.battlefield[static_cast<std::size_t>(ez)]).found);
    CHECK(ctrlblock::RegenerationFor(e, e.battlefield[static_cast<std::size_t>(elf)]).source == 101);
}

TEST_CASE("ctrl_block audit: lure -- every creature able to block it does (Taunting Elf)")
{
    GameState s = CbFresh(kCbRule);
    const int elf = CbReal(s, "Taunting Elf", 101, 0);   // 0/1
    const int big = CbCreature(s, "5/5", 5, 5, 102, 0);
    CbCreature(s, "1/1 a", 1, 1, 201, 1);
    CbCreature(s, "1/1 b", 1, 1, 202, 1);
    CbCreature(s, "6/6 wall", 6, 6, 203, 1);
    const ctrlblock::Plan p = ctrlblock::RulePlan(s, { elf, big });
    CHECK(CbSorted(p.by_atk[0]) == std::vector<int>{ 201, 202, 203 });
    CHECK(p.by_atk[1].empty());
    CHECK(ctrlblock::LureObeyed(s, { elf, big }, p));
    ctrlblock::Plan bad;
    bad.by_atk = { { 201, 202 }, { 203 } };
    CHECK_FALSE(ctrlblock::LureObeyed(s, { elf, big }, bad));
    CHECK_FALSE(ctrlblock::LegalDeclaration(s, { elf, big }, bad));
    int total = 0;
    const std::vector<ctrlblock::Plan> all = ctrlblock::EnumerateDeclarations(s, { elf, big }, 64, &total);
    REQUIRE(!all.empty());
    for (const ctrlblock::Plan& q : all) { CHECK(ctrlblock::LureObeyed(s, { elf, big }, q)); }
    CHECK(total == static_cast<int>(all.size()));
    CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(elf)]));
    // Indrik Umbra grants lure, and its umbra armor keeps the host alive against the whole gang
    GameState u = CbFresh(kCbRule);
    const int h = CbCreature(u, "2/2", 2, 2, 101, 0);
    CbAttach(u, "Indrik Umbra", 301, 101);
    CbCreature(u, "3/3 a", 3, 3, 201, 1);
    CbCreature(u, "3/3 b", 3, 3, 202, 1);
    CHECK(ctrlblock::HasLure(u, u.battlefield[static_cast<std::size_t>(h)]));
    CHECK(CbSorted(ctrlblock::RulePlan(u, { h }).by_atk[0]) == std::vector<int>{ 201, 202 });
    CHECK_FALSE(ctrlblock::Threatened(u, u.battlefield[static_cast<std::size_t>(h)]));
}

TEST_CASE("ctrl_block audit: Knight Exemplar's indestructible, Iroas's prevention, Stinkweed Imp's destroy")
{
    GameState s = CbFresh(kCbRule);
    CbReal(s, "Knight Exemplar", 100, 0);
    const int kn = CbReal(s, "Venerable Knight", 101, 0);   // a Knight, 2/1 (+1/+1)
    s.battlefield[static_cast<std::size_t>(kn)].entered_this_turn = false;
    CbCreature(s, "5/5", 5, 5, 201, 1);
    CHECK(ctrlblock::IsIndestructible(s, s.battlefield[static_cast<std::size_t>(kn)]));
    CHECK_FALSE(ctrlblock::ResolveBlock(s, s.battlefield[static_cast<std::size_t>(kn)], { 201 }).a_dies);
    GameState t = s;
    CbCombat(t, { kn }, { { 201 } });
    REQUIRE(CbFind(t, 101) != nullptr);
    CHECK(CbFind(t, 101)->damage == 5);   // indestructible: the damage stays marked
    CHECK_FALSE(ctrlblock::IsIndestructible(s, *CbFind(s, 100)));   // "other" Knights only
    // Iroas: damage to our attackers is prevented
    GameState i = CbFresh(kCbRule);
    CbReal(i, "Iroas, God of Victory", 100, 0);
    const int a = CbCreature(i, "2/2", 2, 2, 101, 0);
    CbCreature(i, "4/4 a", 4, 4, 201, 1);
    CbCreature(i, "4/4 b", 4, 4, 202, 1);
    CHECK(ctrlblock::CombatDamageToItPrevented(i, i.battlefield[static_cast<std::size_t>(a)]));
    CHECK_FALSE(ctrlblock::ResolveBlock(i, i.battlefield[static_cast<std::size_t>(a)], { 201, 202 }).a_dies);
    GameState j = i;
    CbCombat(j, { a }, { { 201, 202 } });
    REQUIRE(CbFind(j, 101) != nullptr);
    CHECK(CbFind(j, 101)->damage == 0);
    // Stinkweed Imp destroys the creature it damages
    GameState k = CbFresh(kCbRule);
    const int imp = CbReal(k, "Stinkweed Imp", 101, 0);   // 1/2 flier
    k.battlefield[static_cast<std::size_t>(imp)].entered_this_turn = false;
    CbCreature(k, "5/5 reach", 5, 5, 201, 1, { Keyword::Reach });
    CHECK(ctrlblock::KillsByDamage(k, k.battlefield[static_cast<std::size_t>(imp)]));
    const ctrlblock::GangOutcome o = ctrlblock::ResolveBlock(k, k.battlefield[static_cast<std::size_t>(imp)], { 201 });
    CHECK(o.a_dies);
    CHECK(o.b_dies[0] == 1);
    GameState m = k;
    CbCombat(m, { imp }, { { 201 } });
    CHECK(CbFind(m, 201) == nullptr);
    CHECK(CbFind(m, 101) == nullptr);
}

// ============================================================================================================
// v5 (USER defaults 2026-12-04): Q3 -- the threat test is the rule's ONE declaration against the whole projected
// attack (RuleKills); Q6 -- the clock may take 3 attacking turns regardless of attrition.
// ============================================================================================================
TEST_CASE("ctrl_block v5 Q3: one blocker threatens one attacker, not every attacker it could kill alone")
{
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "2/2 a", 2, 2, 101, 0);
    const int b = CbCreature(s, "2/2 b", 2, 2, 102, 0);
    CbCreature(s, "3/3 x", 3, 3, 201, 1);
    CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]));   // alone, each is killed
    CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(b)]));
    CHECK(ctrlblock::RuleKills(s, { a, b }).size() == 1);                            // together, the 3/3 kills one
    // Holding the killed one leaves the other attacking into the same 3/3, which kills it: the fixpoint holds both.
    CHECK(CbHold(s, a));
    CHECK(CbHold(s, b));
}

TEST_CASE("ctrl_block v5 Q3: a gang the rule never forms (its blockers trade elsewhere) threatens nothing")
{
    // A 3/3 and a 2/2 into two 2/2s. Alone, the 3/3 meets a qualifying gang (both 2/2s deal 4 and kill it; it kills
    // one of them: 4 lost <= 6), so the old per-attacker test called it threatened. The rule's declaration trades a
    // 2/2 with the 2/2 attacker first (step 2), so one blocker is left and no gang forms.
    GameState s = CbFresh(kCbRule);
    const int x = CbCreature(s, "3/3 x", 3, 3, 101, 0);
    const int y = CbCreature(s, "2/2 y", 2, 2, 102, 0);
    CbCreature(s, "2/2 p", 2, 2, 201, 1);
    CbCreature(s, "2/2 q", 2, 2, 202, 1);
    CHECK(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(x)]));     // alone: the gang kills it
    const ctrlblock::Plan p = ctrlblock::RulePlan(s, { x, y });
    CHECK(p.by_atk[0].empty());                                                      // no gang on the 3/3
    CHECK(p.by_atk[1].size() == 1);                                                  // the 2/2 is traded with
    CHECK(ctrlblock::RuleKills(s, { x, y }).empty());                                // a trade is not "for nothing"
    CHECK_FALSE(CbHold(s, x));
    CHECK_FALSE(CbHold(s, y));
}

TEST_CASE("ctrl_block v5 Q3: a lossy gang the rule declares counts (Q2 superseded); a single trade does not")
{
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "3/3", 3, 3, 101, 0);   // value 6
    CbCreature(s, "1/1 a", 1, 1, 201, 1);
    CbCreature(s, "1/1 b", 1, 1, 202, 1);
    CbCreature(s, "1/1 c", 1, 1, 203, 1);
    REQUIRE(ctrlblock::RulePlan(s, { a }).by_atk[0].size() == 3);                     // all three die (6 <= 6)
    CHECK(ctrlblock::RuleKills(s, { a }) == std::vector<int>{ 101 });
    GameState t = CbFresh(kCbRule);
    const int b = CbCreature(t, "2/2", 2, 2, 101, 0);
    CbCreature(t, "2/2 blk", 2, 2, 201, 1);
    CHECK(ctrlblock::RulePlan(t, { b }).by_atk[0].size() == 1);
    CHECK(ctrlblock::RuleKills(t, { b }).empty());
}

TEST_CASE("ctrl_block v5 Q6: a kill on the third swing attacks despite heavy attrition; one more life holds")
{
    // Seven 2/2s into two 3/3 killers: 10 through, then 6, then 2 (two die per combat). At 18 life the kill is the
    // third swing (combat 2) with the second combat losing 2 of 5 (heavy): Q6's 3 swings attack (2 swings held).
    GameState s = CbFresh(kCbRule);
    const int a = CbCreature(s, "2/2 a", 2, 2, 101, 0);
    for (int i = 1; i < 7; ++i) { CbCreature(s, "2/2 " + std::to_string(i), 2, 2, 101 + i, 0); }
    CbCreature(s, "3/3 x", 3, 3, 201, 1);
    CbCreature(s, "3/3 y", 3, 3, 202, 1);
    s.players[1].life = 18;
    const ctrlblock::ClockProjection pr = ctrlblock::ProjectAttack(s, 0, { 101, 102, 103, 104, 105, 106, 107 });
    REQUIRE(pr.through.size() >= 3);
    CHECK(pr.through[0] == 10);
    CHECK(pr.through[1] == 6);
    CHECK(pr.kill == 2);
    CHECK_FALSE(pr.light);
    CHECK_FALSE(CbHold(s, a));
    GameState t = s;
    t.players[1].life = 19;   // 18 is all three swings get through; the fourth meets two killers with one attacker
    CHECK(CbHold(t, a));
}
