// DUEL WP4 (docs/design/duel-audit-round2.md R2-4, R2-7, R2-8; logs/duel/audit2/VERIFY8.md bugs 1 and 2):
//   * a linked exile re-made by a SECOND source in the same turn crosses as Return + Exile (the link is (number, source));
//   * until-end-of-turn effects set by a card put onto a side's battlefield between its turns end with the other turn;
//   * protection from colours / from coloured spells stops the duel's targeting of a side's own real permanents;
//   * annihilator is the DEFENDER's searched edict, with its Wave window first (the trigger on the stack).
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void LoadCards()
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

Permanent& Body(GameState& s, const std::string& name, int number, int power, int toughness, int controller = 0)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

Card CardOf(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

Permanent& Real(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardOf(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

int Count(const std::vector<duel::Msg>& m, duel::MsgKind k)
{
    int n = 0;
    for (const duel::Msg& x : m) { if (x.kind == k) { ++n; } }
    return n;
}

const Card* ExiledCard(const GameState& s, int number)
{
    for (const Card& c : s.exile) { if (c.m_number == number) { return &c; } }
    return nullptr;
}
}  // namespace

TEST_CASE("Duel WP4 (VERIFY8 bug 1): a card re-exiled by a second Wave crosses as Return then Exile with the new link")
{
    LoadCards();
    GameState a = Fresh(), b = Fresh();   // a = the Waves' side (exiler), b = the owner of Bear #1
    Real(a, "Parallax Wave", 30).fade_counters = 1;
    Real(a, "Parallax Wave", 31).fade_counters = 5;
    Body(b, "Bear", 1, 2, 2);
    duel::Project(b, duel::Snapshot(a));
    duel::Given ga = duel::Project(a, duel::Snapshot(b));
    // a's turn: Wave A (#30) exiles the Bear until it leaves.
    REQUIRE(FadeExilePermanent(a, 0, 30, "Parallax Wave", duel::kProjBase + 1, /*linked=*/true));
    REQUIRE(duel::Apply(b, duel::Diff(a, ga, duel::Channel::Full)));
    REQUIRE(ExiledCard(b, 1) != nullptr);
    // b's turn passes; a's next turn: Wave A leaves (the Bear is back in a's state), Wave B (#31) exiles it again.
    duel::Project(b, duel::Snapshot(a));
    ga = duel::Project(a, duel::Snapshot(b));
    REQUIRE(ga.linked.size() == 1);
    CHECK(ga.linked[0].second == 30);
    REQUIRE(ctrlinject::ApplyOwnerOp(a, ctrlinject::OwnerOp::Destroy, { 30 }) == 1);
    REQUIRE(Find(a, duel::kProjBase + 1) >= 0);
    REQUIRE(FadeExilePermanent(a, 0, 31, "Parallax Wave", duel::kProjBase + 1, /*linked=*/true));
    const std::vector<duel::Msg> m = duel::Diff(a, ga, duel::Channel::Full);
    CHECK(Count(m, duel::MsgKind::Return) == 1);
    REQUIRE(Count(m, duel::MsgKind::Exile) == 1);
    for (const duel::Msg& x : m) { if (x.kind == duel::MsgKind::Exile) { CHECK(x.link == 31); } }
    duel::Apply(b, m);
    const Card* c = ExiledCard(b, 1);
    REQUIRE(c != nullptr);
    CHECK(ExileUntilLeavesSource(*c) == duel::kProjBase + 31);
    // b's next projection: Wave A is gone, Wave B is not -- the Bear stays exiled (it used to come back here).
    duel::Project(b, duel::Snapshot(a));
    CHECK(Find(b, 1) < 0);
    CHECK(ExiledCard(b, 1) != nullptr);
}

TEST_CASE("Duel WP4 (VERIFY8 bug 2): a card put onto the battlefield between turns ends the until-end-of-turn effects")
{
    LoadCards();
    // Apply: a Life message alone leaves our state as it is; a Gift (a card entered) ends the turn's temporary effects.
    GameState b = Fresh();
    Body(b, "Pumped", 2, 2, 2).temp_power_bonus = 3;
    duel::Apply(b, { duel::Msg{ duel::MsgKind::Life, 0, -1, "" } });
    CHECK(b.battlefield[static_cast<std::size_t>(Find(b, 2))].temp_power_bonus == 3);
    duel::Msg g{ duel::MsgKind::Gift, 900, 0, "Spirit" };
    g.gift.card.m_name = "Spirit";
    g.gift.card.RehashName();
    g.gift.card.AddType(CardType::Creature);
    g.gift.card.m_power = 1;
    g.gift.card.m_toughness = 1;
    g.gift.is_token = true;
    g.gift.def_absent = true;
    REQUIRE(duel::Apply(b, { g }));
    CHECK(b.battlefield[static_cast<std::size_t>(Find(b, 2))].temp_power_bonus == 0);
    // Project's safety net (ReturnUnlinked) returning a card is the same: the return happened in the other turn.
    GameState a = Fresh(), o = Fresh();
    Real(a, "Parallax Wave", 30).fade_counters = 5;
    Body(o, "Bear", 1, 2, 2);
    Body(o, "Pumped", 2, 2, 2);
    duel::Project(o, duel::Snapshot(a));
    const duel::Given ga = duel::Project(a, duel::Snapshot(o));
    REQUIRE(FadeExilePermanent(a, 0, 30, "Parallax Wave", duel::kProjBase + 1, /*linked=*/true));
    duel::Apply(o, duel::Diff(a, ga, duel::Channel::Full));
    o.battlefield[static_cast<std::size_t>(Find(o, 2))].temp_power_bonus = 4;
    duel::Project(o, duel::Snapshot(a));   // the Wave is still there: nothing returns, nothing is reset
    CHECK(o.battlefield[static_cast<std::size_t>(Find(o, 2))].temp_power_bonus == 4);
    a.battlefield.erase(a.battlefield.begin() + Find(a, 30));   // the Wave vanished without a message
    duel::Project(o, duel::Snapshot(a));
    CHECK(Find(o, 1) >= 0);
    CHECK(o.battlefield[static_cast<std::size_t>(Find(o, 2))].temp_power_bonus == 0);
}

TEST_CASE("Duel WP4 (R2-4): protection from colours and from coloured spells stops the duel's targeting")
{
    LoadCards();
    GameState s = Fresh();
    const Permanent& emrakul = Real(s, "Emrakul, the Aeons Torn", 5);
    CHECK(ProtectedFromSource(emrakul, Card::Bit(Color::Green), /*is_spell=*/true));
    CHECK_FALSE(ProtectedFromSource(emrakul, Card::Bit(Color::White), /*is_spell=*/false));   // an ability
    CHECK(duel::WaveTargetable(s.battlefield[0], s));
    GameState c = Fresh();
    const Permanent& champ = Real(c, "Auriok Champion", 6);
    CHECK(ProtectedFromSource(champ, Card::Bit(Color::Red), true));
    CHECK(ProtectedFromSource(champ, Card::Bit(Color::Black), false));
    CHECK_FALSE(ProtectedFromSource(champ, Card::Bit(Color::Green), true));
    CHECK_FALSE(ProtectedFromSource(champ, Card::Bit(Color::White), false));
    // Force of Vigor under Enchanted Evening (every permanent an enchantment): a vanilla 15/15 is its best target; Emrakul
    // (protection from coloured spells) is not a legal one.
    const CardDefinition* cyc = CardDatabase::Instance().Lookup("Emrakul, the Aeons Torn");
    REQUIRE(cyc != nullptr);
    GameState v = Fresh();
    Body(v, "Big Vanilla", 7, 15, 15);
    CHECK(duel::SearchFov(v, *cyc, 1, 1, /*every_permanent_enchantment=*/true) == std::vector<int>{ 7 });
    GameState e = Fresh();
    Real(e, "Emrakul, the Aeons Torn", 5);
    CHECK(duel::SearchFov(e, *cyc, 1, 1, /*every_permanent_enchantment=*/true).empty());
}

TEST_CASE("Duel WP4 (R2-7): the defender's searched sacrifice keeps its creature over a land")
{
    LoadCards();
    GameState s = Fresh();   // the attacker's state; the defender is player 1 (projections)
    Body(s, "Attacker", 5, 3, 3);
    const int p10 = duel::kProjBase + 10, p11 = duel::kProjBase + 11, p12 = duel::kProjBase + 12;
    Real(s, "Plains", p10, 1);
    Real(s, "Plains", p11, 1);
    Body(s, "Bear (opp)", p12, 2, 2, 1);
    s.players[1].life = 6;
    const std::vector<int> atk{ Find(s, 5) };
    // The order puts the creature FIRST: the search still keeps it (it is the only blocker; losing it costs the race).
    const duel::SacChoice ch = duel::SearchAnnihilator(s, atk, 1, 1, { { p12 }, { p10, p11 } }, {}, 0, true, nullptr);
    REQUIRE(ch.sacrifice.size() == 1);
    CHECK(ch.sacrifice[0] != p12);
    CHECK(ch.cands == 2);   // {Bear}, {Plains}: the two Plains are one class
    // Fewer permanents than N: every one of them.
    const duel::SacChoice all = duel::SearchAnnihilator(s, atk, 1, 6, { { p10, p11 }, { p12 } }, {}, 0, true, nullptr);
    CHECK(all.sacrifice.size() == 3);
}

TEST_CASE("Duel WP4 (R2-8): a Wave sacrificed to annihilator spends its counters first, so the attacker comes back")
{
    LoadCards();
    GameState s = Fresh();
    Real(s, "Emrakul, the Aeons Torn", 5);
    const int wave = duel::kProjBase + 30;
    Permanent w;
    w.card.m_name = "Parallax Wave (opp)";
    w.card.RehashName();
    w.card.AddType(CardType::Enchantment);
    w.card.m_number = wave;
    w.def_absent = true;
    w.controller_index = 1;
    w.owner_index = 1;
    s.battlefield.push_back(w);
    s.players[1].life = 20;
    const std::vector<int> atk{ Find(s, 5) };
    const duel::SacChoice ch = duel::SearchAnnihilator(s, atk, 1, 6, { { wave } }, { { wave, 2 } }, 2, true, nullptr);
    REQUIRE(ch.sacrifice == std::vector<int>{ wave });
    REQUIRE(ch.pre_exile.size() == 1);
    CHECK(ch.pre_exile[0].first == 5);
    CHECK(ch.pre_exile[0].second == wave);
    // Replayed on the state: the exile, then the sacrifice -> Emrakul is back, untapped and out of combat.
    REQUIRE(FadeExilePermanent(s, 1, wave, "Parallax Wave", 5, /*linked=*/true));
    SacrificePermanentAt(s, 1, Find(s, wave));
    REQUIRE(Find(s, 5) >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(Find(s, 5))].controller_index == 0);
}

// WP-B item 5 (duel review set 1, cyclone audit A2 / P1): the defender's annihilator candidates.
//  * An Aura of the defender's on one of its lands is its own class and travels as an attachment (the owner's state
//    says which Aura is on which land; the attacker's projections do not).
//  * THE AURA-HOST DOMINANCE (sound): a set that sacrifices the enchanted land but not its Aura loses both (CR 704.5m),
//    so the same set with the Aura in the land's place is never worse -- the land-without-Aura sets are not candidates.
//    Off when the owner's deck reads a graveyard projection a land card can change.
//  * The candidate count scales with the defender's budget (complete at unlimited, kSacCap per 100 ms otherwise).
TEST_CASE("WP-B 5: annihilator sacrifice classes, the Aura-host dominance fold and the budget-scaled cap")
{
    LoadCards();
    CHECK(duel::SacCandidateCap(0) >= (1 << 20));
    CHECK(duel::SacCandidateCap(30) == duel::kSacCap);
    CHECK(duel::SacCandidateCap(100) == duel::kSacCap);
    CHECK(duel::SacCandidateCap(1000) == 10 * duel::kSacCap);

    GameState owner = Fresh();   // the defender's real state (player 0 = the defender)
    owner.deck_gy_readers = 0;
    Real(owner, "Forest", 10);
    Real(owner, "Plains", 11);
    Real(owner, "Wild Growth", 20).aura_attached_to = 10;
    GameState s = Fresh();       // the attacker's state: the defender's permanents are projections (controller 1)
    Body(s, "Attacker", 5, 3, 3);
    const int pf = duel::kProjBase + 10, pp = duel::kProjBase + 11, pw = duel::kProjBase + 20;
    Real(s, "Forest", pf, 1);
    Real(s, "Plains", pp, 1);
    Body(s, "Wild Growth (opp)", pw, 0, 0, 1).card.m_type_mask = 0;
    s.battlefield.back().card.AddType(CardType::Enchantment);
    const duel::SacClasses sc = duel::DefenderSacClasses(s, owner, nullptr);
    REQUIRE(sc.attach.size() == 1);
    CHECK(sc.attach[0].aura == pw);
    CHECK(sc.attach[0].host == pf);
    CHECK(sc.attach[0].fold);
    CHECK(sc.classes.size() == 3);   // Plains | the enchanted Forest | the attached Wild Growth: all singletons
    const std::vector<int> atk{ Find(s, 5) };
    auto holds = [](const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); };
    {   // one sacrifice: {Plains} and {Wild Growth}; {Forest} (losing the Forest AND the Wild Growth) is dominated
        const duel::SacChoice ch = duel::SearchAnnihilator(s, atk, 1, 1, sc.classes, {}, 0, true, nullptr, &sc.attach);
        CHECK(ch.cands == 2);
        CHECK_FALSE(holds(ch.sacrifice, pf));
    }
    {   // two: {Plains, Wild Growth} and {Forest, Wild Growth}; {Plains, Forest} is dominated
        const duel::SacChoice ch = duel::SearchAnnihilator(s, atk, 1, 2, sc.classes, {}, 0, true, nullptr, &sc.attach);
        CHECK(ch.cands == 2);
        CHECK((!holds(ch.sacrifice, pf) || holds(ch.sacrifice, pw)));
    }
    {   // without the attachments (the old call): all three single sacrifices are candidates
        const duel::SacChoice ch = duel::SearchAnnihilator(s, atk, 1, 1, sc.classes, {}, 0, true, nullptr);
        CHECK(ch.cands == 3);
    }
    {   // a graveyard reader that sees land cards: the dominance is not proven, so no fold (the attachment remains)
        GameState o2 = owner;
        o2.deck_gy_readers = GyR_TypeCounts;
        const duel::SacClasses s2 = duel::DefenderSacClasses(s, o2, nullptr);
        REQUIRE(s2.attach.size() == 1);
        CHECK_FALSE(s2.attach[0].fold);
        const duel::SacChoice ch = duel::SearchAnnihilator(s, atk, 1, 1, s2.classes, {}, 0, true, nullptr, &s2.attach);
        CHECK(ch.cands == 3);
    }
}
