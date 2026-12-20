// WP19e (docs/design/duel-audit-round2.md R2-37, USER Q3 2026-12-06 "Yes, enable it."): Unexpectedly Absent in the
// Critter Lifegain duel class -- the cast is offered against every opposing nonland permanent (identity-folded) with X
// searched over {0, 1, the owner's library size}; the tuck crosses the duel channel as TUCK at its library depth (no
// longer as an exile); the shared tuck body fires leave triggers (a tucked Wave returns what it exiled).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/CritterLifegainDuel.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
void EnsureCardsLoadedW19e()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CardE(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int PutE(GameState& s, const std::string& name, int controller, int number)
{
    Permanent p;
    p.card             = CardE(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

int FindE(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

int LibPos(const GameState& s, int player, int number)
{
    const Library& lib = s.players[static_cast<std::size_t>(player)].library;
    for (std::size_t i = 0; i < lib.size(); ++i) { if (lib.RawAt(i).m_number == number) { return static_cast<int>(i); } }
    return -1;
}

GameState FreshE()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

constexpr int kProj = GameState::kDuelProjectionBase;
}  // namespace

TEST_CASE("WP19e Critter Lifegain duel: Unexpectedly Absent is offered over every opposing nonland class, X in {0, 1, deep}")
{
    EnsureCardsLoadedW19e();
    const CritterLifegainProvider gold;
    const CritterLifegainDuel duel(duelprov::OpponentProfile{});
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    for (int k = 0; k < 5; ++k) { PutE(s, "Plains", 0, 20 + k); }   // {X}{W}{W}: X <= 3
    s.players[0].hand.push_back(CardE("Unexpectedly Absent", 30));
    PutE(s, "Forest", 1, kProj + 1);           // a land: never a target
    PutE(s, "Parallax Wave", 1, kProj + 5);    // a noncreature enchantment: a target
    PutE(s, "Opalescence", 1, kProj + 6);
    PutE(s, "Opalescence", 1, kProj + 7);      // identical to #6: one class
    for (int k = 0; k < 10; ++k) { s.players[1].library.push_back(CardE("Forest", kProj + 100 + k)); }
    auto tucks = [&](const DecisionProvider& p)
    {
        GameState t = s;
        t.m_provider = &p;
        std::set<std::pair<int, int>> out;   // (X, target)
        for (const Action& a : TurnSolver::CollectActionsForTest(t, /*is_pre_combat=*/true))
        {
            if (a.kind == Action::Kind::CastFromHand && a.hand_index == 0) { out.insert({ a.chosen_x, a.enchant_target }); }
        }
        return out;
    };
    CHECK(tucks(gold).empty());   // the goldfish doctrine: never cast autonomously
    const std::set<std::pair<int, int>> want{ { 0, kProj + 5 }, { 1, kProj + 5 }, { 3, kProj + 5 },
                                              { 0, kProj + 6 }, { 1, kProj + 6 }, { 3, kProj + 6 } };
    CHECK(tucks(duel) == want);
    CHECK(duel.OffersTuckRemovalCast(s, *CardDatabase::Instance().Lookup("Unexpectedly Absent"), false));
    CHECK_FALSE(duel.OffersTuckRemovalCast(s, *CardDatabase::Instance().Lookup("Unexpectedly Absent"), true));

    // X: the owner's library size when payable (bottom), else the deepest payable.
    std::vector<int> xs{ 0 };
    duel.TuckRemovalX(s, 0, *CardDatabase::Instance().Lookup("Unexpectedly Absent"), 20, xs);
    CHECK(xs == std::vector<int>{ 0, 1, 10 });
    // Not a real duel (the mulligan rollouts against the goldfish pool): the base prune, no widening.
    GameState g = s;
    for (Permanent& p : g.battlefield) { if (p.controller_index == 1) { p.card.m_number -= kProj - 500; } }
    CHECK_FALSE(duel.OffersTuckRemovalCast(g, *CardDatabase::Instance().Lookup("Unexpectedly Absent"), false));
    std::vector<int> gx{ 0 };
    duel.TuckRemovalX(g, 0, *CardDatabase::Instance().Lookup("Unexpectedly Absent"), 20, gx);
    CHECK(gx == std::vector<int>{ 0 });

    // The searched target resolves: TuckTargetIndex reads the pin; a hexproof (Grove-shrouded) permanent is illegal.
    CHECK(TuckTargetIndex(s, 0, kProj + 6) == FindE(s, kProj + 6));
    GameState h = s;
    h.battlefield[static_cast<std::size_t>(FindE(h, kProj + 5))].card.AddKeyword(Keyword::Hexproof);
    CHECK(TuckTargetIndex(h, 0, kProj + 5) < 0);
}

TEST_CASE("WP19e tuck: a card goes min(X, size) deep, a token ceases, attachments fall off")
{
    EnsureCardsLoadedW19e();
    GameState s = FreshE();
    for (int k = 0; k < 4; ++k) { s.players[1].library.push_back(CardE("Forest", 800 + k)); }
    PutE(s, "Opalescence", 1, 41);
    PutE(s, "Opalescence", 1, 42);
    const int tok = PutE(s, "Opalescence", 1, 43);
    s.battlefield[static_cast<std::size_t>(tok)].is_token = true;
    CHECK(TuckPermanentIntoLibrary(s, FindE(s, 41), 2));
    CHECK(LibPos(s, 1, 41) == 2);
    CHECK(TuckPermanentIntoLibrary(s, FindE(s, 42), 99));   // X beyond the library: the bottom
    CHECK(LibPos(s, 1, 42) == 5);
    CHECK(TuckPermanentIntoLibrary(s, FindE(s, 43), 0));    // a token ceases to exist (CR 111.7)
    CHECK(LibPos(s, 1, 43) < 0);
    CHECK(FindE(s, 43) < 0);
    CHECK(s.players[1].library.size() == 6);
}

TEST_CASE("WP19e duel channel: a tuck crosses as TUCK at its library depth, and the owner's real card goes there")
{
    EnsureCardsLoadedW19e();
    GameState a = FreshE(), b = FreshE();   // a = Critter Lifegain (the tucker), b = the owner
    PutE(b, "Opalescence", 0, 3);
    for (int k = 0; k < 6; ++k) { b.players[0].library.push_back(CardE("Forest", 50 + k)); }
    CHECK(duel::ReadsOpponentLibrary(std::vector<Card>{ CardE("Unexpectedly Absent", 1) }));
    duel::PublicView v = duel::Snapshot(b);
    v.has_library = true;
    v.library = duel::HiddenLibrary(b, 12345);
    const duel::Given g = duel::Project(a, v);
    REQUIRE(a.players[1].library.size() == 6);
    const int pi = FindE(a, kProj + 3);
    REQUIRE(pi >= 0);
    CHECK(TuckPermanentIntoLibrary(a, pi, 2));
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full);
    int tucks = 0;
    for (const duel::Msg& x : m)
    {
        CHECK(x.kind != duel::MsgKind::Exile);   // the old approximation
        if (x.kind == duel::MsgKind::Tuck) { ++tucks; CHECK(x.number == 3); CHECK(x.amount == 2); }
    }
    CHECK(tucks == 1);
    b.active_player_index = 0;
    CHECK(duel::Apply(b, m));
    CHECK(FindE(b, 3) < 0);
    CHECK(LibPos(b, 0, 3) == 2);
    CHECK(b.players[0].library.size() == 7);
    CHECK(b.exile.empty());
}

TEST_CASE("WP19e duel channel: tucking the Wave's projection returns the card it exiled at once")
{
    EnsureCardsLoadedW19e();
    GameState a = FreshE(), b = FreshE();   // a = the Wave's side (exiler), b = the owner of Bear #1 (the tucker)
    const int wave = 30;
    {
        Permanent q;
        q.card = CardE("Parallax Wave", wave);
        q.controller_index = 0;
        q.owner_index = 0;
        q.fade_counters = 5;
        a.battlefield.push_back(q);
    }
    PutE(b, "Ajani's Pridemate", 0, 1);
    duel::Project(b, duel::Snapshot(a));
    const duel::Given ga = duel::Project(a, duel::Snapshot(b));
    REQUIRE(FadeExilePermanent(a, 0, wave, "Parallax Wave", kProj + 1, /*linked=*/true));
    REQUIRE(duel::Apply(b, duel::Diff(a, ga, duel::Channel::Full)));
    REQUIRE(FindE(b, 1) < 0);
    // b's turn: its view still shows the Wave; b tucks the Wave's projection -> the Pridemate is back at once.
    duel::PublicView v = duel::Snapshot(a);
    v.has_library = true;
    v.library = duel::HiddenLibrary(a, 7);
    const duel::Given gb = duel::Project(b, v);
    const int wi = FindE(b, kProj + wave);
    REQUIRE(wi >= 0);
    CHECK(TuckPermanentIntoLibrary(b, wi, 0));
    REQUIRE(FindE(b, 1) >= 0);
    CHECK(b.battlefield[static_cast<std::size_t>(FindE(b, 1))].controller_index == 0);
    // ...and the Wave's owner puts the real Wave on top of its library.
    const std::vector<duel::Msg> m = duel::Diff(b, gb, duel::Channel::Full);
    int tucks = 0;
    for (const duel::Msg& x : m) { if (x.kind == duel::MsgKind::Tuck) { ++tucks; CHECK(x.number == wave); CHECK(x.amount == 0); } }
    CHECK(tucks == 1);
    a.active_player_index = 0;
    CHECK(duel::Apply(a, m));
    CHECK(FindE(a, wave) < 0);
    CHECK(LibPos(a, 0, wave) == 0);
}

// WP-B item 3 (duel review set 1, burn audit F4): Goblin Guide's attack trigger reveals the DEFENDER's top card, a library
// the attacker's duel state does not hold. Each trigger is recorded and crosses as one RevealTopLand count, which the
// owner resolves on its REAL library: a land goes to its hand, a nonland stays on top (so the next reveal shows it again).
// In a goldfish state (no duel, no dealt library) the trigger is still a no-op and nothing is recorded.
TEST_CASE("WP-B 3: Goblin Guide's reveal crosses to the defender's real library as RevealTopLand")
{
    EnsureCardsLoadedW19e();
    GameState a = FreshE(), b = FreshE();   // a = Burn (the attacker), b = the defender (the owner of the library)
    b.players[0].library.push_back(CardE("Forest", 50));
    b.players[0].library.push_back(CardE("Opalescence", 51));
    b.players[0].library.push_back(CardE("Forest", 52));
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    REQUIRE_FALSE(a.opponent_library_dealt);
    const int g1 = PutE(a, "Goblin Guide", 0, 7);
    const int g2 = PutE(a, "Goblin Guide", 0, 8);
    ApplyGoblinGuideAttackTriggers(a, 0, { g1, g2 });
    CHECK(a.duel_guide_reveals == 2);
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full);
    int reveals = 0;
    for (const duel::Msg& x : m)
    { if (x.kind == duel::MsgKind::RevealTopLand) { reveals += x.amount; } }
    CHECK(reveals == 2);
    b.active_player_index = 0;
    const std::size_t hand0 = b.players[0].hand.size();
    duel::Apply(b, m);
    // First reveal: the Forest (a land) goes to the hand. Second: Opalescence stays on top.
    REQUIRE(b.players[0].hand.size() == hand0 + 1);
    CHECK(b.players[0].hand.back().m_number == 50);
    REQUIRE(b.players[0].library.size() == 2);
    CHECK(LibPos(b, 0, 51) == 0);
    // The next Project starts the count again.
    duel::Project(a, duel::Snapshot(b));
    CHECK(a.duel_guide_reveals == 0);

    // Goldfish: no duel side, no dealt library -- nothing happens and nothing is recorded.
    GameState gf;
    gf.players[0].life = 20;
    gf.players[1].life = 20;
    const int gi = PutE(gf, "Goblin Guide", 0, 7);
    CHECK_FALSE(ApplyGoblinGuideAttackTriggers(gf, 0, { gi }));
    CHECK(gf.duel_guide_reveals == 0);
}
