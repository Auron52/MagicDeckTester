// Unit tests for the Black Drain onboarding (2026-12-04), lane 2: Exquisite Blood, Sanguine Bond and
// Geralf's Messenger. Every number is a RULES number read off the cards' Oracle text:
//   * Exquisite Blood: "Whenever an opponent loses life, you gain that much life."
//   * Sanguine Bond:   "Whenever you gain life, target opponent loses that much life."
//   * Geralf's Messenger: enters tapped; ETB "target opponent loses 2 life"; undying.
// Blood + Bond (or Vito) is a mandatory loop that runs until the opponent is at 0 or less
// (FireOppLifeLossWatchers / DrainOppLossGains in SpellEffects.h).
#include <doctest/doctest.h>

#include "ai/Combat.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{

void EnsureCardsBd()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefBd(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

GameState BoardBd()
{
    EnsureCardsBd();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;   // no land drop: keeps the plan space small
    return s;
}

int g_nbd = 7000;
int PutBd(GameState& s, const std::string& name, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card              = DefBd(name).card;
    p.card.m_number     = g_nbd++;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    p.tapped            = tapped;
    s.battlefield.push_back(p);
    return p.card.m_number;
}
void HandBd(GameState& s, const std::string& name)
{
    Card c = DefBd(name).card; c.m_number = g_nbd++; s.players[0].hand.push_back(c);
}
int IdxBd(const GameState& s, int num)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[i].card.m_number == num) { return i; } }
    return -1;
}
int CountBf(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { n += p.card.m_name.str() == name ? 1 : 0; }
    return n;
}
const Permanent* FindBf(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return &p; } }
    return nullptr;
}

struct ScopedHeadsBd
{
    int saved;
    explicit ScopedHeadsBd(int n) : saved(gamesetup::t_setup.opponent_heads)
    { gamesetup::t_setup.opponent_heads = n; }
    ~ScopedHeadsBd() { gamesetup::t_setup.opponent_heads = saved; }
};

}   // namespace

TEST_CASE("Black Drain cards: params parsed")
{
    EnsureCardsBd();
    CHECK(DefBd("Exquisite Blood").params.opp_loses_life_gain_that_much);
    CHECK(DefBd("Sanguine Bond").params.lifegain_target_opp_loses_that_much);
    const CardParams& m = DefBd("Geralf's Messenger").params;
    CHECK(m.undying);
    CHECK(m.enters_tapped);
    CHECK(m.etb_target_opp_loses_life == 2);
    CHECK(DefBd("Geralf's Messenger").card.HasKeyword(Keyword::Undying));
}

TEST_CASE("Exquisite Blood alone: Gray Merchant's drain is mirrored as a gain, no loop")
{
    GameState s = BoardBd();
    PutBd(s, "Exquisite Blood");
    const int gm = PutBd(s, "Gray Merchant of Asphodel");
    const int dev = DevotionTo(s, 0, "B");
    REQUIRE(dev == 3);   // Merchant {B}{B} + Blood {B}
    FireOwnEtbTriggers(s, 0, IdxBd(s, gm), std::string(), kEtbKxHeuristic);
    CHECK(s.players[1].life == 20 - dev);
    CHECK(s.players[0].life == 20 + dev + dev);   // Merchant's gain, then Blood's
    CHECK(g_opp_loss_gains.empty());
}

TEST_CASE("Exquisite Blood + Sanguine Bond: a 1-power lifelinker's combat damage loops to lethal")
{
    GameState s = BoardBd();
    PutBd(s, "Exquisite Blood");
    PutBd(s, "Sanguine Bond");
    const int v = PutBd(s, "Vampire of the Dire Moon");
    ResolveCombatDamage(s, { IdxBd(s, v) }, /*exalted_bonus=*/0, /*collect_descs=*/false);
    CHECK(s.players[1].life <= 0);
    CHECK(s.players[1].life == 0);   // every step is exactly 1, so the loop stops on 0
    // We gained 1 (lifelink) + 1 per Blood trigger resolved before the opponent died.
    CHECK(s.players[0].life > 20);
    CHECK(g_opp_loss_gains.empty());

    // Control: without Blood the drain is one pass (1 combat + 1 Bond).
    GameState t = BoardBd();
    PutBd(t, "Sanguine Bond");
    const int w = PutBd(t, "Vampire of the Dire Moon");
    ResolveCombatDamage(t, { IdxBd(t, w) }, 0, false);
    CHECK(t.players[1].life == 18);
    CHECK(t.players[0].life == 21);
}

TEST_CASE("Exquisite Blood + Vito in 2HG: the shared team pool is drained to 0")
{
    ScopedHeadsBd heads(2);
    GameState s = BoardBd();
    s.players[1].life = 30;
    PutBd(s, "Exquisite Blood");
    PutBd(s, "Vito, Thorn of the Dusk Rose");
    GainLife(s, 0, 3);
    CHECK(s.players[1].life <= 0);
    CHECK(g_opp_loss_gains.empty());
}

TEST_CASE("Exquisite Blood + Sanguine Bond: 'can't gain life' breaks the loop")
{
    GameState s = BoardBd();
    PutBd(s, "Exquisite Blood");
    PutBd(s, "Sanguine Bond");
    const int v = PutBd(s, "Vampire of the Dire Moon");
    s.cant_gain_life_rest_of_game_mask = 1u;   // we can't gain life
    ResolveCombatDamage(s, { IdxBd(s, v) }, 0, false);
    CHECK(s.players[1].life == 19);   // the combat damage only: no lifelink gain, no Blood gain
    CHECK(s.players[0].life == 20);
    CHECK(g_opp_loss_gains.empty());
}

TEST_CASE("Geralf's Messenger: dies -> returns tapped with a +1/+1 counter and drains 2; dies again -> stays dead")
{
    GameState s = BoardBd();
    const int m = PutBd(s, "Geralf's Messenger");
    SacrificePermanentAt(s, 0, IdxBd(s, m));
    REQUIRE(CountBf(s, "Geralf's Messenger") == 1);
    const Permanent* back = FindBf(s, "Geralf's Messenger");
    CHECK(back->tapped);
    CHECK(PlusCountersOn(*back) == 1);
    CHECK(back->EffectivePower() == 4);
    CHECK(s.players[1].life == 18);
    CHECK(s.players[0].graveyard.empty());
    // Second death: it had a +1/+1 counter, so undying does not return it.
    SacrificePermanentAt(s, 0, IdxBd(s, back->card.m_number));
    CHECK(CountBf(s, "Geralf's Messenger") == 0);
    CHECK(s.players[0].graveyard.size() == 1);
    CHECK(s.players[1].life == 18);
}

TEST_CASE("Geralf's Messenger: with Exquisite Blood + Sanguine Bond the ETB kills; executor == rollout")
{
    GameState s = BoardBd();
    for (int k = 0; k < 3; ++k) { PutBd(s, "Swamp"); }
    PutBd(s, "Exquisite Blood");
    PutBd(s, "Sanguine Bond");
    HandBd(s, "Geralf's Messenger");

    // Rollout: the plan that casts Messenger, through TurnSolver::ApplyPlan.
    GameState ro = s;
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool casts = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Geralf's Messenger") { casts = true; } }
        if (!casts) { continue; }
        TurnSolver::ApplyPlan(ro, p, true);
        found = true;
        break;
    }
    REQUIRE(found);
    CHECK(ro.players[1].life <= 0);
    const Permanent* rm = FindBf(ro, "Geralf's Messenger");
    REQUIRE(rm != nullptr);
    CHECK(rm->tapped);

    // Executor: the stack entry the cast site builds, through EffectHandler::Resolve.
    GameState ex = s;
    const CardDefinition& def = DefBd("Geralf's Messenger");
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = ex.players[0].hand.back();
    ex.players[0].hand.pop_back();
    e.controller_index = 0;
    EffectHandler::Resolve(ex, e, def);
    CHECK(ex.players[1].life <= 0);
    const Permanent* em = FindBf(ex, "Geralf's Messenger");
    REQUIRE(em != nullptr);
    CHECK(em->tapped);

    // Same final life totals in both worlds.
    CHECK(ex.players[1].life == ro.players[1].life);
    CHECK(ex.players[0].life == ro.players[0].life);
    CHECK(g_opp_loss_gains.empty());
}

// ---- Exquisite Blood at EVERY opponent-loss site (USER 2026-12-04: "Exquisite Blood must be modelled
// because it can combo with Sanguine Bond or Vito") -- burn, Land's Edge, and our own payments. ----------

namespace
{
StackEntry BoltAt(GameState& s, int player)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = DefBd("Lightning Bolt").card;
    e.source.m_number = g_nbd++;
    e.controller_index = 0;
    Target t; t.type = Target::Type::Player; t.player_index = player;
    e.targets.push_back(t);
    (void)s;
    return e;
}
// The rollout's Bolt: the first enumerated plan that casts it (face is the only target on this board).
GameState RolloutBolt(const GameState& s)
{
    GameState ro = s;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool casts = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Lightning Bolt") { casts = true; } }
        if (!casts) { continue; }
        TurnSolver::ApplyPlan(ro, p, true);
        return ro;
    }
    FAIL("no plan casts Lightning Bolt");
    return ro;
}
}   // namespace

TEST_CASE("Exquisite Blood: Lightning Bolt to the opponent's face gains that much (executor and rollout)")
{
    GameState s = BoardBd();
    PutBd(s, "Exquisite Blood");
    PutBd(s, "Mountain");
    HandBd(s, "Lightning Bolt");

    // Executor: EffectHandler's player-target loop.
    GameState ex = s;
    ex.players[0].hand.pop_back();
    StackEntry e = BoltAt(ex, 1);
    REQUIRE(EffectHandler::Resolve(ex, e, DefBd("Lightning Bolt")));
    CHECK(ex.players[1].life == 17);
    CHECK(ex.players[0].life == 23);
    CHECK(g_opp_loss_gains.empty());

    // Rollout: TurnSolver's apply_one burn twin.
    const GameState ro = RolloutBolt(s);
    CHECK(ro.players[1].life == 17);
    CHECK(ro.players[0].life == 23);
    CHECK(g_opp_loss_gains.empty());

    // Control: no Blood, no gain.
    GameState c = BoardBd();
    StackEntry ce = BoltAt(c, 1);
    REQUIRE(EffectHandler::Resolve(c, ce, DefBd("Lightning Bolt")));
    CHECK(c.players[1].life == 17);
    CHECK(c.players[0].life == 20);
}

TEST_CASE("Exquisite Blood + Sanguine Bond: a Lightning Bolt to the face starts the loop to 0 (both worlds)")
{
    GameState s = BoardBd();
    PutBd(s, "Exquisite Blood");
    PutBd(s, "Sanguine Bond");
    PutBd(s, "Mountain");
    HandBd(s, "Lightning Bolt");

    GameState ex = s;
    ex.players[0].hand.pop_back();
    StackEntry e = BoltAt(ex, 1);
    REQUIRE(EffectHandler::Resolve(ex, e, DefBd("Lightning Bolt")));
    // 20 -> 17 (Bolt), then 3 per Blood -> Bond pass: 14, 11, 8, 5, 2, -1.
    CHECK(ex.players[1].life == -1);
    CHECK(g_opp_loss_gains.empty());

    const GameState ro = RolloutBolt(s);
    CHECK(ro.players[1].life == ex.players[1].life);
    CHECK(ro.players[0].life == ex.players[0].life);
    CHECK(g_opp_loss_gains.empty());
}

TEST_CASE("Exquisite Blood: Land's Edge discards (TurnSolver) gain once per activation")
{
    GameState s = BoardBd();
    PutBd(s, "Exquisite Blood");
    PutBd(s, "Land's Edge");
    HandBd(s, "Mountain");
    HandBd(s, "Mountain");
    Action le;
    le.kind = Action::Kind::DiscardToLandsEdge;
    le.card_name = "Land's Edge";
    le.discard_lands = 2;
    TurnSolver::Plan p;
    p.actions.push_back(le);
    TurnSolver::ApplyPlan(s, p, true);
    CHECK(s.players[1].life == 16);   // 2 x 2 damage
    CHECK(s.players[0].life == 24);   // 2 Blood triggers of 2
    CHECK(s.players[0].hand.empty());
    CHECK(g_opp_loss_gains.empty());
}

TEST_CASE("Exquisite Blood: OUR OWN life loss does not trigger our Blood")
{
    GameState s = BoardBd();
    PutBd(s, "Exquisite Blood");
    PutBd(s, "Sanguine Bond");
    // A Bolt at our own face: the routed site passes us as the loser; Blood watches OUR opponents only.
    StackEntry e = BoltAt(s, 0);
    REQUIRE(EffectHandler::Resolve(s, e, DefBd("Lightning Bolt")));
    CHECK(s.players[0].life == 17);
    CHECK(s.players[1].life == 20);
    // A life PAYMENT (the fetch's 1 life): no gain either.
    PerformFetch(s, 0, DefBd("Bloodstained Mire").params);
    CHECK(s.players[0].life == 16);
    CHECK(s.players[1].life == 20);
    // The hook itself, called with us as the loser, finds no opponent-controlled Blood.
    FireOppLifeLossWatchers(s, 0, 5);
    CHECK(s.players[0].life == 16);
    CHECK(s.players[1].life == 20);
    CHECK(g_opp_loss_gains.empty());
}
