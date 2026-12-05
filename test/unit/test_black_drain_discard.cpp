// Unit tests for Black Drain's discard package (2026-12-04): Tourach, Dread Cantor, Thoughtseize, Hymn to Tourach.
//   * FireOpponentDiscardWatchers -- Tourach's "Whenever an opponent discards a card, put a +1/+1 counter" fires on the
//     passive opponent's OWN cleanup discard (core/OpponentDeck.h EndOfTurnCleanup) in BOTH worlds.
//   * Tourach's kicked ETB -- "target opponent discards two cards at random" -- read on the "(Kicked)" face after the
//     entrant is on the battlefield, so its own watcher counts both cards (executor and rollout).
//   * Thoughtseize / Hymn -- "target player" offered both ways (Action::player_target), the opponent's nonland card,
//     the 2 life, the seeded random pick.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& DdDef(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card DdCard(const char* name, int number)
{
    Card c = DdDef(name).card;
    c.m_number = number;
    return c;
}
int DdPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = DdCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
const Permanent* DdNum(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
// Our board, a dealt opponent: `opp_hand` nonland cards (Lightning Bolt) plus `opp_lands` Swamps, a 10-card library.
GameState DdBase(int opp_hand, int opp_lands = 0)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 12345;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(DdCard("Swamp", 900 + k)); }
    s.opponent_library_dealt = true;
    for (int k = 0; k < opp_lands; ++k) { s.players[1].hand.push_back(DdCard("Swamp", 700 + k)); }
    for (int k = 0; k < opp_hand; ++k) { s.players[1].hand.push_back(DdCard("Lightning Bolt", 600 + k)); }
    for (int k = 0; k < 10; ++k) { s.players[1].library.push_back(DdCard("Lightning Bolt", 800 + k)); }
    return s;
}
struct DdSearchedScope
{
    bool saved = g_searched_play;
    explicit DdSearchedScope(bool on) { TurnSolver::SetSearchedPlay(on); }
    ~DdSearchedScope() { TurnSolver::SetSearchedPlay(saved); }
};
int CountName(const std::vector<Card>& zone, const char* name)
{
    int n = 0;
    for (const Card& c : zone) { if (c.m_name.str() == name) { ++n; } }
    return n;
}
}   // namespace

TEST_CASE("Tourach, Dread Cantor: params, the kicked face ({1}{B}{B}{B}) and the legend supertype")
{
    const CardDefinition& t = DdDef("Tourach, Dread Cantor");
    CHECK(t.params.opponent_discard_plus_counters == 1);
    CHECK(t.params.kicked_etb_opponent_discards_random == 2);
    CHECK(t.card.HasSupertype(Supertype::Legendary));
    const CardDefinition& k = DdDef("Tourach, Dread Cantor (Kicked)");
    CHECK(k.params.kicked_base_name == "Tourach, Dread Cantor");
    CHECK(k.card.m_mana_cost.ManaValue() == 4);
    CHECK(k.card.m_mana_cost.black == 3);
    CHECK(DdDef("Thoughtseize").params.lose_life_on_resolve == 2);
    CHECK(DdDef("Hymn to Tourach").params.discard_target_player_random == 2);
}

TEST_CASE("Tourach: the opponent's own cleanup discard puts a +1/+1 counter on it per card -- both worlds")
{
    // The opponent holds 8 nonland cards, draws to 9 on its turn, plays no land, and discards 2 at its cleanup.
    GameState base = DdBase(8);
    DdPut(base, "Tourach, Dread Cantor", 50);
    DdPut(base, "Swamp", 51);

    GameState roll = base;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));

    GameState exec = base;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    MtgTestSeam::GeRunTurnFromEnd(ge, exec);
    exec.phase = Phase::Beginning;
    MtgTestSeam::GeUntapStep(ge, exec);
    MtgTestSeam::GeUpkeepStep(ge, exec);

    for (const GameState* g : { &roll, &exec })
    {
        INFO("world: " << std::string(g == &roll ? "rollout" : "executor"));
        CHECK(g->players[1].hand.size() == 7u);
        CHECK(g->players[1].graveyard.size() == 2u);
        const Permanent* t = DdNum(*g, 50);
        REQUIRE(t != nullptr);
        CHECK(PlusCountersOn(*t) == 2);
    }
}

TEST_CASE("Tourach: no opponent discard, no counter (a 7-card opponent hand after its draw)")
{
    GameState s = DdBase(6);
    DdPut(s, "Tourach, Dread Cantor", 50);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(s.players[1].hand.size() == 7u);
    CHECK(PlusCountersOn(*DdNum(s, 50)) == 0);
}

TEST_CASE("Tourach kicked: the ETB makes the opponent discard 2 at random and Tourach gets +2 counters (executor)")
{
    for (int kicked = 0; kicked < 2; ++kicked)
    {
        CAPTURE(kicked);
        GameState s = DdBase(5);
        const CardDefinition& def = DdDef(kicked ? "Tourach, Dread Cantor (Kicked)" : "Tourach, Dread Cantor");
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = def.card;
        e.source.m_number = 40;
        e.controller_index = 0;
        EffectHandler::Resolve(s, e, def);
        const Permanent* t = DdNum(s, 40);
        REQUIRE(t != nullptr);
        CHECK(t->card.m_name.str() == "Tourach, Dread Cantor");   // the printed card enters, never the face
        CHECK(s.players[1].hand.size() == (kicked ? 3u : 5u));
        CHECK(s.players[1].graveyard.size() == (kicked ? 2u : 0u));
        CHECK(PlusCountersOn(*t) == (kicked ? 2 : 0));
    }
}

TEST_CASE("Tourach kicked: the rollout's kicked plan variant discards the SAME two cards and gets +2 counters")
{
    GameState s = DdBase(0);
    // A distinguishable opponent hand so the random victims can be compared across the worlds.
    const char* names[] = { "Lightning Bolt", "Hymn to Tourach", "Thoughtseize", "Swamp", "Phyrexian Arena" };
    for (int k = 0; k < 5; ++k) { s.players[1].hand.push_back(DdCard(names[k], 600 + k)); }
    for (int k = 0; k < 4; ++k) { DdPut(s, "Swamp", 300 + k); }
    s.players[0].hand.push_back(DdCard("Tourach, Dread Cantor", 40));

    // Executor resolution of the kicked face on the same state (minus the hand card: the cast took it).
    GameState exec = s;
    exec.players[0].hand.clear();
    {
        const CardDefinition& def = DdDef("Tourach, Dread Cantor (Kicked)");
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = def.card;
        e.source.m_number = 40;
        e.controller_index = 0;
        EffectHandler::Resolve(exec, e, def);
    }
    REQUIRE(exec.players[1].graveyard.size() == 2u);

    DdSearchedScope on(true);
    bool saw_kicked = false, saw_plain = false;
    for (const TurnSolver::Plan& plan : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* cast = nullptr;
        for (const Action& a : plan.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name == "Tourach, Dread Cantor") { cast = &a; } }
        if (cast == nullptr) { continue; }
        GameState t = s;
        TurnSolver::ApplyPlan(t, plan, true);
        const Permanent* p = DdNum(t, 40);
        REQUIRE(p != nullptr);
        if (cast->kicked)
        {
            saw_kicked = true;
            CHECK(PlusCountersOn(*p) == 2);
            REQUIRE(t.players[1].graveyard.size() == 2u);
            for (std::size_t i = 0; i < 2; ++i)
            { CHECK(t.players[1].graveyard[i].m_number == exec.players[1].graveyard[i].m_number); }
        }
        else
        {
            saw_plain = true;
            CHECK(PlusCountersOn(*p) == 0);
            CHECK(t.players[1].hand.size() == 5u);
        }
    }
    CHECK(saw_kicked);
    CHECK(saw_plain);
}

TEST_CASE("Thoughtseize at the opponent: a nonland card is discarded and we lose 2 life (executor and rollout)")
{
    // Opponent: two Swamps and two Bolts. The discard must take a Bolt, never a land.
    GameState s = DdBase(2, 2);
    DdPut(s, "Swamp", 300);
    s.players[0].hand.push_back(DdCard("Thoughtseize", 40));

    // Executor: the stack entry the cast makes (player_target 1 + the player Target).
    {
        GameState exec = s;
        exec.players[0].hand.clear();
        const CardDefinition& def = DdDef("Thoughtseize");
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = def.card;
        e.source.m_number = 40;
        e.controller_index = 0;
        e.player_target = 1;
        Target t;
        t.type = Target::Type::Player;
        t.player_index = 1;
        e.targets.push_back(t);
        EffectHandler::Resolve(exec, e, def);
        CHECK(exec.players[1].hand.size() == 3u);
        CHECK(CountName(exec.players[1].hand, "Swamp") == 2);
        CHECK(CountName(exec.players[1].graveyard, "Lightning Bolt") == 1);
        CHECK(exec.players[0].life == 18);
        CHECK(CountName(exec.players[0].graveyard, "Thoughtseize") == 1);
    }

    // Rollout: both targets are enumerated; the opponent one discards a Bolt, the self one (no other nonland in our
    // hand) discards nothing; both cost 2 life.
    DdSearchedScope on(true);
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    int self_casts = 0, opp_casts = 0;
    for (const Action& a : acts)
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name != "Thoughtseize") { continue; }
        (a.player_target == 1 ? opp_casts : self_casts) += 1;
    }
    CHECK(opp_casts == 1);
    CHECK(self_casts == 1);
    bool saw_opp = false, saw_self = false;
    for (const TurnSolver::Plan& plan : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* cast = nullptr;
        for (const Action& a : plan.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name == "Thoughtseize") { cast = &a; } }
        if (cast == nullptr) { continue; }
        GameState t = s;
        TurnSolver::ApplyPlan(t, plan, true);
        CHECK(t.players[0].life == 18);
        if (cast->player_target == 1)
        {
            saw_opp = true;
            CHECK(t.players[1].hand.size() == 3u);
            CHECK(CountName(t.players[1].graveyard, "Lightning Bolt") == 1);
        }
        else
        {
            saw_self = true;
            CHECK(t.players[1].hand.size() == 4u);
        }
    }
    CHECK(saw_opp);
    CHECK(saw_self);
}

TEST_CASE("Thoughtseize at ourselves: one searched variant per distinct nonland name we hold, each discards its pin")
{
    GameState s = DdBase(2);
    DdPut(s, "Swamp", 300);
    s.players[0].hand.push_back(DdCard("Thoughtseize", 40));
    s.players[0].hand.push_back(DdCard("Lightning Bolt", 41));
    s.players[0].hand.push_back(DdCard("Lightning Bolt", 42));
    s.players[0].hand.push_back(DdCard("Gray Merchant of Asphodel", 43));
    s.players[0].hand.push_back(DdCard("Swamp", 44));
    DdSearchedScope on(true);
    std::vector<std::string> pins;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name != "Thoughtseize" || a.player_target != 0) { continue; }
        pins.push_back(a.tutor_target.str());
    }
    std::sort(pins.begin(), pins.end());
    CHECK(pins == std::vector<std::string>{ "Gray Merchant of Asphodel", "Lightning Bolt" });

    // The resolution takes exactly the pinned card.
    GameState t = s;
    t.players[0].hand.erase(t.players[0].hand.begin());   // the Thoughtseize is on the stack
    ResolveDiscardTargetPlayerSpell(t, 0, DdDef("Thoughtseize"), 0, "Gray Merchant of Asphodel");
    CHECK(CountName(t.players[0].hand, "Gray Merchant of Asphodel") == 0);
    CHECK(CountName(t.players[0].hand, "Lightning Bolt") == 2);
    CHECK(t.players[0].life == 18);
}

TEST_CASE("Thoughtseize at an opponent holding only lands: nothing is discarded, the 2 life is still lost")
{
    GameState s = DdBase(0, 3);
    ResolveDiscardTargetPlayerSpell(s, 0, DdDef("Thoughtseize"), 1, std::string());
    CHECK(s.players[1].hand.size() == 3u);
    CHECK(s.players[0].life == 18);
}

TEST_CASE("Hymn to Tourach: two cards at random, deterministically seeded; Tourach counts both")
{
    GameState s = DdBase(0);
    const char* names[] = { "Lightning Bolt", "Hymn to Tourach", "Thoughtseize", "Swamp", "Phyrexian Arena",
                            "Gray Merchant of Asphodel" };
    for (int k = 0; k < 6; ++k) { s.players[1].hand.push_back(DdCard(names[k], 600 + k)); }
    DdPut(s, "Tourach, Dread Cantor", 50);

    GameState a = s, b = s;
    ResolveDiscardTargetPlayerSpell(a, 0, DdDef("Hymn to Tourach"), 1, std::string());
    ResolveDiscardTargetPlayerSpell(b, 0, DdDef("Hymn to Tourach"), 1, std::string());
    REQUIRE(a.players[1].graveyard.size() == 2u);
    REQUIRE(b.players[1].graveyard.size() == 2u);
    for (std::size_t i = 0; i < 2; ++i)
    { CHECK(a.players[1].graveyard[i].m_number == b.players[1].graveyard[i].m_number); }
    CHECK(a.players[1].hand.size() == 4u);
    CHECK(PlusCountersOn(*DdNum(a, 50)) == 2);
    CHECK(a.players[0].life == 20);   // no life loss on Hymn

    // The pick is a function of the seed: across a spread of seeds both victims vary (not a fixed index).
    std::vector<int> firsts;
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        GameState c = s;
        c.game_seed = seed;
        ResolveDiscardTargetPlayerSpell(c, 0, DdDef("Hymn to Tourach"), 1, std::string());
        REQUIRE(c.players[1].graveyard.size() == 2u);
        CHECK(c.players[1].graveyard[0].m_number != c.players[1].graveyard[1].m_number);
        firsts.push_back(c.players[1].graveyard[0].m_number);
    }
    std::sort(firsts.begin(), firsts.end());
    firsts.erase(std::unique(firsts.begin(), firsts.end()), firsts.end());
    CHECK(firsts.size() >= 3u);
}

TEST_CASE("Hymn to Tourach at ourselves discards two of our cards; an empty opponent hand is a clean no-op")
{
    GameState s = DdBase(0);
    s.players[0].hand.push_back(DdCard("Lightning Bolt", 41));
    s.players[0].hand.push_back(DdCard("Swamp", 42));
    s.players[0].hand.push_back(DdCard("Gray Merchant of Asphodel", 43));
    GameState self = s;
    ResolveDiscardTargetPlayerSpell(self, 0, DdDef("Hymn to Tourach"), 0, std::string());
    CHECK(self.players[0].hand.size() == 1u);
    CHECK(self.players[0].graveyard.size() == 2u);

    GameState opp = s;
    ResolveDiscardTargetPlayerSpell(opp, 0, DdDef("Hymn to Tourach"), 1, std::string());
    CHECK(opp.players[0].hand.size() == 3u);
    CHECK(opp.players[1].graveyard.empty());
}

TEST_CASE("Black Drain provider: discard-spell fold -- never at ourselves; at the opponent only with Tourach in reach")
{
    const BlackDrainProvider bd;
    const CardDefinition& hymn = DdDef("Hymn to Tourach");
    const CardDefinition& seize = DdDef("Thoughtseize");
    GameState s = DdBase(3);
    // No watcher anywhere: both targets folded away (holding the card weakly dominates casting it).
    CHECK_FALSE(bd.OffersDiscardSpellTarget(s, hymn, false));
    CHECK_FALSE(bd.OffersDiscardSpellTarget(s, hymn, true));
    CHECK_FALSE(bd.OffersDiscardSpellTarget(s, seize, true));
    // Tourach in hand: a same-main plan may land it first, so the opponent target stays.
    s.players[0].hand.push_back(DdCard("Tourach, Dread Cantor", 50));
    CHECK(bd.OffersDiscardSpellTarget(s, hymn, true));
    CHECK_FALSE(bd.OffersDiscardSpellTarget(s, seize, false));
    // Tourach on the battlefield: the opponent target pays a counter per card.
    s.players[0].hand.clear();
    DdPut(s, "Tourach, Dread Cantor", 51);
    CHECK(bd.OffersDiscardSpellTarget(s, seize, true));
    CHECK_FALSE(bd.OffersDiscardSpellTarget(s, seize, false));
    // The base provider prunes nothing.
    CHECK(GenericProvider().OffersDiscardSpellTarget(s, hymn, false));
}

// HUMAN PLAY's "target player" for Hymn / Thoughtseize (viewer bug 2026-12-05, Black Drain seed 1 gi0 T6: the queued
// `land=Swamp; cast Hymn to Tourach; cast Geralf's Messenger` -- the menu's own plan -- was rejected with "Geralf's
// Messenger is not in hand at that point"). Human play enumerates only the BASE cast (player_target 0) and asks the
// target player at resolution, default the opponent. The viewer's validation and commit previews (PrepareHumanCommit's
// trial applies) run with the target chooser nulled, and the no-chooser path returned the plan's raw player_target --
// OURSELVES -- so the preview Hymn discarded our own Messenger. HumanDiscardTargetPlayerFor pins every branch with the
// process-static HumanPlayActive() read passed in.
TEST_CASE("Hymn / Thoughtseize target player: human play's no-chooser preview resolves at the opponent; a pick is honoured")
{
    GameState s = DdBase(2);
    for (const char* name : { "Hymn to Tourach", "Thoughtseize" })
    {
        CAPTURE(name);
        const CardDefinition& def = DdDef(name);
        TargetChooser* const saved = g_play_target_chooser;
        g_play_target_chooser = nullptr;
        // Autonomous (and every search scope outside human play): the searched variant's target, unchanged.
        CHECK(HumanDiscardTargetPlayerFor(s, def, 0, 0, /*human=*/false) == 0);
        CHECK(HumanDiscardTargetPlayerFor(s, def, 0, 1, /*human=*/false) == 1);
        // Human play, no chooser (the validation / commit trial applies): the base cast is not a target choice, so it
        // resolves at the default the person is offered -- the opponent.
        CHECK(HumanDiscardTargetPlayerFor(s, def, 0, 0, /*human=*/true) == 1);
        CHECK(HumanDiscardTargetPlayerFor(s, def, 0, 1, /*human=*/true) == 1);
        // The real resolution asks: players only, the opponent offered as the default, and the pick is honoured --
        // ourselves stays a reachable, distinguishable answer.
        for (const int pick : { 0, 1 })
        {
            int asked = 0;
            std::vector<ChosenTarget> offered;
            TargetChooser choose = [&](const GameState&, const CardDefinition&, int ctrl, int max_t, int,
                                       const std::vector<ChosenTarget>& dflt) {
                ++asked;
                CHECK(ctrl == 0);
                CHECK(max_t == 1);
                offered = dflt;
                return std::vector<ChosenTarget>{ { 0, pick, 0 } };
            };
            g_play_target_chooser = &choose;
            CHECK(HumanDiscardTargetPlayerFor(s, def, 0, 0, /*human=*/true) == pick);
            CHECK(asked == 1);
            REQUIRE(offered.size() == 1u);
            CHECK(offered[0].kind == 0);
            CHECK(offered[0].index == 1);
        }
        g_play_target_chooser = saved;
    }
}
