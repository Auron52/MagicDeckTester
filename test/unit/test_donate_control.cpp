// THE DONATE CONTROL-EXCHANGE CLUSTER (Stage 2, 2026-12-09; docs/design/donate-control-exchange.md section 7).
//   * Abyssal Persecutor's lock folded into THE win predicate (OpponentHasLost / SelfHasLost / OpponentLostRaw),
//     derived from control, and inert for an unstamped deck;
//   * Donate's resolution (control moves, owner and counters kept, no ETB) and its searched targets (battlefield +
//     a same-plan hand Illusions, lands dropped by DonateProvider);
//   * Illusions of Grandeur: ETB +20, LTB "you lose 20" for its LAST controller, the cumulative upkeep on the echo
//     family in both worlds (age counter first, {2} per counter, the searched pin), and the OPPONENT's upkeep
//     (the passive opponent does not pay -> sacrificed -> it loses 20, credited to OUR turn in the rollout);
//   * Innocent Blood through the Fleshbag resolver with a spell source and a pinned own victim;
//   * DonateProvider: Toxic Deluge offered only with our Persecutor out, the Donate lethal projection, routing;
//   * DeckUsesSecondMain for the Persecutor + lock-breaker pair.
// Every negative case has a positive control arm.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"   // brings core/DamageEvents.h in at the point where it can compile
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& DnDef(const std::string& name)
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

int g_ndn = 52000;
int DnPut(GameState& s, const std::string& name, int controller = 0, int owner = -1)
{
    Permanent p;
    p.card             = DnDef(name).card;
    p.card.m_number    = g_ndn++;
    p.controller_index = controller;
    p.owner_index      = owner < 0 ? controller : owner;
    s.battlefield.push_back(p);
    return p.card.m_number;
}
int DnHand(GameState& s, const std::string& name)
{
    Card c = DnDef(name).card;
    c.m_number = g_ndn++;
    s.players[0].hand.push_back(c);
    return c.m_number;
}
GameState DnBoard(int islands = 0)
{
    DnDef("Island");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.deck_has_cant_lose_lock         = true;
    s.deck_has_cumulative_upkeep_cost = true;
    s.deck_has_echo                   = true;
    for (int k = 0; k < islands; ++k) { DnPut(s, "Island"); }
    for (int k = 0; k < 6; ++k) { Card c = DnDef("Island").card; c.m_number = 60000 + k; s.players[0].library.push_back(c); }
    return s;
}
const Permanent* DnFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int DnCount(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { ++n; } }
    return n;
}
bool DnInGraveyard(const GameState& s, int player, const std::string& name)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard) { if (c.m_name.str() == name) { return true; } }
    return false;
}

struct PayingOpponentProvider : public GenericProvider
{
    bool OpponentPaysCumulativeUpkeep(const GameState&, int) const override { return true; }
};
}   // namespace

TEST_CASE("Persecutor lock: the opponent at <= 0 is alive while WE control it, and loses once it leaves")
{
    GameState s = DnBoard();
    s.players[1].life = -3;
    const int ap = DnPut(s, "Abyssal Persecutor");
    CHECK_FALSE(OpponentHasLost(s));
    CHECK_FALSE(dmgev::OpponentLostRaw(s));
    // Under the opponent's control (owner us) the lock no longer stops OUR win.
    for (Permanent& p : s.battlefield) { if (p.card.m_number == ap) { p.controller_index = 1; } }
    CHECK(OpponentHasLost(s));
    CHECK(dmgev::OpponentLostRaw(s));
    // Control arm: removed entirely -> lost.
    GameState t = DnBoard();
    t.players[1].life = -3;
    DnPut(t, "Abyssal Persecutor");
    SacrificePermanentAt(t, 0, static_cast<int>(t.battlefield.size()) - 1);
    CHECK(OpponentHasLost(t));
    CHECK(DnInGraveyard(t, 0, "Abyssal Persecutor"));
}

TEST_CASE("Persecutor lock: an opponent-controlled Persecutor stops OUR loss; ours does not")
{
    GameState s = DnBoard();
    s.players[0].life = 0;
    s.own_death_live  = true;
    DnPut(s, "Abyssal Persecutor", /*controller=*/1, /*owner=*/0);
    CHECK_FALSE(SelfHasLost(s));
    GameState t = DnBoard();
    t.players[0].life = 0;
    t.own_death_live  = true;
    DnPut(t, "Abyssal Persecutor");
    CHECK(SelfHasLost(t));
    // ...and with the opponent also dead and the opponent's Persecutor protecting us, it is a win, not a draw.
    s.players[1].life = 0;
    CHECK(OpponentHasLost(s));
}

TEST_CASE("Persecutor lock: an unstamped deck is byte-identical (the gate)")
{
    GameState s = DnBoard();
    s.deck_has_cant_lose_lock = false;
    s.players[1].life = 0;
    DnPut(s, "Abyssal Persecutor");
    CHECK(OpponentHasLost(s));   // no lock without the stamp: today's `life <= 0`
}

TEST_CASE("Donate: control moves, the owner and counters are kept, no ETB; a later sacrifice goes to OUR graveyard")
{
    GameState s = DnBoard();
    const int il = DnPut(s, "Illusions of Grandeur");
    for (Permanent& p : s.battlefield) { if (p.card.m_number == il) { p.age_counters = 2; } }
    ResolveDonate(s, 0, 1, il, DnDef("Donate"));
    const Permanent* p = DnFind(s, il);
    REQUIRE(p != nullptr);
    CHECK(p->controller_index == 1);
    CHECK(p->owner_index == 0);
    CHECK(p->age_counters == 2);
    CHECK_FALSE(p->gained_control_this_turn);   // the opponent's sickness is never marked
    CHECK(s.players[0].life == 20);             // no ETB fired (no +20)
    // Sacrificed under the opponent: the OPPONENT loses 20 (last controller), the card lands in OUR graveyard.
    SacrificePermanentAt(s, 1, static_cast<int>(s.battlefield.size()) - 1);
    CHECK(s.players[1].life == 0);
    CHECK(s.players[0].life == 20);
    CHECK(DnInGraveyard(s, 0, "Illusions of Grandeur"));
    CHECK(OpponentHasLost(s));
    // A target that is gone at resolution: nothing happens.
    GameState t = DnBoard();
    DnPut(t, "Illusions of Grandeur");
    ResolveDonate(t, 0, 1, /*target_number=*/999999, DnDef("Donate"));
    CHECK(t.battlefield.back().controller_index == 0);
}

TEST_CASE("Donate human target defaults to Illusions, or to a lock-breaking Persecutor")
{
    int offered = 0;
    int default_number = 0;
    LoyaltyTargetChooser choose = [&](const GameState& st, int, const std::string& source,
                                      const std::string&, const std::vector<int>& legal, int dflt) -> int
    {
        CHECK(source == "Donate");
        offered = static_cast<int>(legal.size());
        default_number = st.battlefield[static_cast<std::size_t>(legal[static_cast<std::size_t>(dflt)])].card.m_number;
        return dflt;
    };
    struct RestoreChooser
    {
        LoyaltyTargetChooser* saved = g_play_loyalty_chooser;
        ~RestoreChooser() { g_play_loyalty_chooser = saved; }
    } restore;
    g_play_loyalty_chooser = &choose;

    GameState s = DnBoard();
    const int land = DnPut(s, "Watery Grave");
    DnPut(s, "Abyssal Persecutor");
    const int illusions = DnPut(s, "Illusions of Grandeur");
    ResolveDonate(s, 0, 1, 0, DnDef("Donate"));
    CHECK(offered == 3);  // A human can still give away any of the three permanents.
    CHECK(default_number == illusions);
    CHECK(DnFind(s, illusions)->controller_index == 1);
    CHECK(DnFind(s, land)->controller_index == 0);

    GameState t = DnBoard();
    DnPut(t, "Watery Grave");
    const int persecutor = DnPut(t, "Abyssal Persecutor");
    DnPut(t, "Illusions of Grandeur");
    t.players[1].life = -1;
    ResolveDonate(t, 0, 1, 0, DnDef("Donate"));
    CHECK(default_number == persecutor);
    CHECK(DnFind(t, persecutor)->controller_index == 1);
    CHECK(OpponentHasLost(t));
}

TEST_CASE("Illusions: ETB gains 20; leaving under OUR control loses us 20")
{
    GameState s = DnBoard(4);
    const CardDefinition& il = DnDef("Illusions of Grandeur");
    Card c = il.card; c.m_number = 70001;
    PutCardOntoBattlefield(s, 0, c, "test");
    CHECK(s.players[0].life == 40);
    int idx = -1;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == 70001) { idx = i; } }
    REQUIRE(idx >= 0);
    SacrificePermanentAt(s, 0, idx);
    CHECK(s.players[0].life == 20);
    CHECK(s.players[1].life == 20);
}

TEST_CASE("Illusions at OUR upkeep: +1 age, pay {2} per age counter (rollout and executor agree), pinned decline loses 20")
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    // Unpinned: the provider pays (age 1 -> {2}), rollout and executor alike.
    {
        GameState ro = DnBoard(2);
        const int il = DnPut(ro, "Illusions of Grandeur");
        GameState ex = ro;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
        eng.ResolveEchoUpkeep(ex);
        for (const GameState* g : { &ro, &ex })
        {
            const Permanent* p = DnFind(*g, il);
            REQUIRE(p != nullptr);
            CHECK(p->age_counters == 1);
            CHECK(g->players[0].life == 20);
            int tapped = 0;
            for (const Permanent& q : g->battlefield) { if (q.card.m_name.str() == "Island" && q.tapped) { ++tapped; } }
            CHECK(tapped == 2);
        }
    }
    // Pinned invert (ordinal 0): declined -> sacrificed -> we lose 20, in both worlds.
    {
        GameState ro = DnBoard(2);
        DnPut(ro, "Illusions of Grandeur");
        ro.scripted_echo = static_cast<std::int16_t>(EchoPinPack(1, 1));
        GameState ex = ro;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
        eng.ResolveEchoUpkeep(ex);
        for (const GameState* g : { &ro, &ex })
        {
            CHECK(DnCount(*g, "Illusions of Grandeur") == 0);
            CHECK(g->players[0].life == 0);
        }
    }
    // Age 1 already -> the next upkeep costs {4}: two Islands cannot pay -> sacrificed; four can.
    for (const int islands : { 2, 4 })
    {
        GameState ro = DnBoard(islands);
        const int il = DnPut(ro, "Illusions of Grandeur");
        for (Permanent& p : ro.battlefield) { if (p.card.m_number == il) { p.age_counters = 1; p.echo_resolved = true; } }
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
        if (islands == 2) { CHECK(DnCount(ro, "Illusions of Grandeur") == 0); CHECK(ro.players[0].life == 0); }
        else
        {
            REQUIRE(DnFind(ro, il) != nullptr);
            CHECK(DnFind(ro, il)->age_counters == 2);
            CHECK(ro.players[0].life == 20);
        }
    }
}

TEST_CASE("Echo axis: Illusions is an obligation every turn (it repeats), and a plan casting it is searched both ways")
{
    GameState s = DnBoard(4);
    const int il = DnPut(s, "Illusions of Grandeur");
    for (Permanent& p : s.battlefield) { if (p.card.m_number == il) { p.echo_resolved = true; } }
    CHECK(PendingEchoObligations(s) == 1);   // resolved this upkeep, still due at the next one
    GameState h = DnBoard(4);
    DnHand(h, "Illusions of Grandeur");
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(h, true);
    int with = 0;
    bool follow = false, invert = false;
    for (const TurnSolver::Plan& p : plans)
    {
        bool casts = false;
        for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Illusions of Grandeur") { casts = true; } }
        if (!casts) { continue; }
        ++with;
        if (p.echo_choice == EchoPinPack(1, 0)) { follow = true; }
        if (p.echo_choice == EchoPinPack(1, 1)) { invert = true; }
    }
    CHECK(with >= 2);
    CHECK(follow);
    CHECK(invert);
}

TEST_CASE("Opponent's upkeep: a donated Illusions is sacrificed, the opponent loses 20, and the rollout credits OUR turn")
{
    GameState s = DnBoard(2);
    DnPut(s, "Illusions of Grandeur", /*controller=*/1, /*owner=*/0);
    const int turn = s.turn_number;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(s));
    CHECK(s.players[1].life == 0);
    CHECK(OpponentHasLost(s));
    CHECK(s.turn_number == turn);   // NOT advanced: the kill is credited to our turn N, as the executor does
    CHECK(s.opponent_lost_in_own_turn);
    CHECK(DnInGraveyard(s, 0, "Illusions of Grandeur"));
    // Control arm: an opponent that pays keeps it (age 2 after two upkeeps), and nothing is lost.
    PayingOpponentProvider pay;
    GameState t = DnBoard(2);
    t.m_provider = &pay;
    const int il = DnPut(t, "Illusions of Grandeur", 1, 0);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(t));
    CHECK(t.turn_number == turn + 1);
    CHECK_FALSE(OpponentHasLost(t));
    REQUIRE(DnFind(t, il) != nullptr);
    CHECK(DnFind(t, il)->age_counters == 1);
    // ...and the deck gate: unstamped, nothing processes the opponent's upkeep.
    GameState u = DnBoard(2);
    u.deck_has_cumulative_upkeep_cost = false;
    DnPut(u, "Illusions of Grandeur", 1, 0);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(u));
    CHECK(u.players[1].life == 20);
}

TEST_CASE("Innocent Blood: our pinned victim; the opponent sacrifices too; the Persecutor sacrifice breaks the lock")
{
    GameState s = DnBoard();
    s.players[1].life = -2;
    const int ap = DnPut(s, "Abyssal Persecutor");
    const int other = DnPut(s, "Abyssal Persecutor");   // a second body of ours (a stand-in for a stolen spawn)
    (void)other;
    DnPut(s, "Fleshbag Marauder", /*controller=*/1);
    CHECK_FALSE(OpponentHasLost(s));
    // Pin the first Persecutor: one of ours and the opponent's creature go; the other Persecutor keeps the lock.
    ResolveEachPlayerSacrificeCreatureEtb(s, 0, 0, ap, "Innocent Blood");
    CHECK(DnFind(s, ap) == nullptr);
    CHECK(DnCount(s, "Abyssal Persecutor") == 1);
    CHECK(DnCount(s, "Fleshbag Marauder") == 0);
    CHECK_FALSE(OpponentHasLost(s));
    // Again: the last Persecutor goes -> the lock breaks -> the opponent at -2 has lost.
    ResolveEachPlayerSacrificeCreatureEtb(s, 0, 0, 0, "Innocent Blood");
    CHECK(DnCount(s, "Abyssal Persecutor") == 0);
    CHECK(OpponentHasLost(s));
}

TEST_CASE("Innocent Blood: human sacrifice chooser selects between two own creatures")
{
    GameState s = DnBoard();
    const int first = DnPut(s, "Abyssal Persecutor");
    const int second = DnPut(s, "Abyssal Persecutor");
    int prompts = 0;
    BounceChooser chooser = [&](const GameState&, int who, const std::string& source,
                                const std::vector<int>& legal, int) -> int
    {
        CHECK(who == 0);
        CHECK(source == "Innocent Blood");
        CHECK(legal.size() == 2);
        ++prompts;
        return 1;
    };
    struct RestoreChooser
    {
        BounceChooser* saved = g_play_sacrifice_chooser;
        ~RestoreChooser() { g_play_sacrifice_chooser = saved; }
    } restore;
    g_play_sacrifice_chooser = &chooser;
    ResolveEachPlayerSacrificeCreatureEtb(s, 0, 0, -1, "Innocent Blood");
    CHECK(prompts == 1);
    CHECK(DnFind(s, first) != nullptr);
    CHECK(DnFind(s, second) == nullptr);
}

TEST_CASE("Donate enumeration: a battlefield Illusions, a same-plan hand Illusions (7 mana), lands dropped by the provider")
{
    DonateProvider prov;
    {
        GameState s = DnBoard(5);
        s.m_provider = &prov;
        const int il = DnPut(s, "Illusions of Grandeur");
        DnHand(s, "Donate");
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
        bool to_illusions = false, to_land = false;
        for (const TurnSolver::Plan& p : plans)
        {
            for (const Action& a : p.actions)
            {
                if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Donate") { continue; }
                CHECK(a.player_target == 1);
                if (a.enchant_target == il) { to_illusions = true; }
                const Permanent* t = DnFind(s, a.enchant_target);
                if (t != nullptr && t->card.IsLand()) { to_land = true; }
            }
        }
        CHECK(to_illusions);
        CHECK_FALSE(to_land);
        // Applying the Donate-on-Illusions plan, then crossing: the opponent loses at its upkeep, credited this turn.
        for (const TurnSolver::Plan& p : plans)
        {
            bool hit = false;
            for (const Action& a : p.actions) { if (a.card_name.str() == "Donate" && a.enchant_target == il) { hit = true; } }
            if (!hit) { continue; }
            GameState ro = s;
            TurnSolver::ApplyPlan(ro, p, true);
            REQUIRE(DnFind(ro, il) != nullptr);
            CHECK(DnFind(ro, il)->controller_index == 1);
            const int turn = ro.turn_number;
            REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
            CHECK(OpponentHasLost(ro));
            CHECK(ro.turn_number == turn);
            break;
        }
    }
    {
        GameState s = DnBoard(7);
        s.m_provider = &prov;
        DnHand(s, "Illusions of Grandeur");
        DnHand(s, "Donate");
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
        bool both = false;
        for (const TurnSolver::Plan& p : plans)
        {
            bool il = false, dn = false;
            for (const Action& a : p.actions)
            {
                if (a.kind != Action::Kind::CastFromHand) { continue; }
                if (a.card_name.str() == "Illusions of Grandeur") { il = true; }
                if (a.card_name.str() == "Donate" && a.trick_hand_target == "Illusions of Grandeur") { dn = true; }
            }
            if (!(il && dn)) { continue; }
            both = true;
            GameState ro = s;
            TurnSolver::ApplyPlan(ro, p, true);
            CHECK(DnCount(ro, "Illusions of Grandeur") == 1);
            for (const Permanent& q : ro.battlefield)
            { if (q.card.m_name.str() == "Illusions of Grandeur") { CHECK(q.controller_index == 1); } }
            CHECK(ro.players[0].life == 40);   // its ETB gained us 20 before it was given away
            break;
        }
        CHECK(both);
    }
}

TEST_CASE("DonateProvider: Toxic Deluge only with our Persecutor out; Donate's lethal projection; routing")
{
    DonateProvider prov;
    const CardDefinition& deluge = DnDef("Toxic Deluge");
    CHECK(prov.CastsModelledInertCard(deluge));
    GameState s = DnBoard();
    CHECK_FALSE(prov.OffersCastNow(s, 0, deluge));
    DnPut(s, "Abyssal Persecutor");
    CHECK(prov.OffersCastNow(s, 0, deluge));
    // ExtraLethalDamage: 20 for a Donate with an Illusions out, 0 without the Donate.
    GameState t = DnBoard();
    DnPut(t, "Illusions of Grandeur");
    CHECK(prov.ExtraLethalDamage(t, { &DnDef("Donate") }) == 20);
    CHECK(prov.ExtraLethalDamage(t, {}) == 0);
    // ...and with the Illusions cast in the same plan.
    GameState u = DnBoard();
    CHECK(prov.ExtraLethalDamage(u, { &DnDef("Illusions of Grandeur"), &DnDef("Donate") }) == 20);
    // Routing and the second main.
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Donate/Donate.cod"));
    CHECK(std::string(DetectDecisionProvider(deck).Name()) == "Donate");
    CHECK(GoldFishRunner::DeckUsesSecondMain(deck));
}

namespace
{
int DnToken(GameState& s, int controller, int pw, int tg)
{
    Permanent p;
    p.card.m_name = std::to_string(pw) + "/" + std::to_string(tg) + " Token";
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power     = pw;
    p.card.m_toughness = tg;
    p.card.m_number    = g_ndn++;
    p.is_token         = true;
    p.def_absent       = true;
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return p.card.m_number;
}
}   // namespace

TEST_CASE("Puca's Mischief: the option list (decline + legal MV pairs), the front, the pin, and the order before echo")
{
    DonateProvider prov;
    GameState s = DnBoard();
    s.m_provider = &prov;
    s.deck_has_upkeep_exchange = true;
    DnPut(s, "Puca's Mischief");
    const int il = DnPut(s, "Illusions of Grandeur");
    // No opponent nonland permanent: decline is the only option.
    CHECK(UpkeepExchangeOptions(s, 0).size() == 1);
    const int small = DnToken(s, 1, 1, 1);
    const int big   = DnToken(s, 1, 2, 2);
    const std::vector<std::pair<int, int>> opts = UpkeepExchangeOptions(s, 0);
    // The Pareto fold drops the 1/1 for every one of our sides; the front is Illusions for the 2/2.
    for (const auto& o : opts) { CHECK(o.second != small); }
    REQUIRE(opts.size() >= 2);
    CHECK(opts.front() == std::make_pair(il, big));
    bool decline = false;
    for (const auto& o : opts) { if (o.first == 0) { decline = true; } }
    CHECK(decline);
    // MV check: an opponent Illusions (MV 4) is not a legal partner for our MV-0 token.
    GameState m = DnBoard();
    m.deck_has_upkeep_exchange = true;
    const int ours = DnToken(m, 0, 3, 3);
    const int theirs = DnPut(m, "Illusions of Grandeur", 1, 1);
    CHECK_FALSE(UpkeepExchangePairLegal(m, 0, ours, theirs));
    CHECK(UpkeepExchangePairLegal(m, 1, theirs, ours));
    // Unpinned: the front -- the exchange happens; the 2/2 we receive is summoning sick (CR 302.6).
    GameState a = s;
    PerformUpkeepExchange(a);
    REQUIRE(DnFind(a, il) != nullptr);
    CHECK(DnFind(a, il)->controller_index == 1);
    CHECK(DnFind(a, big)->controller_index == 0);
    CHECK(DnFind(a, big)->gained_control_this_turn);
    // Pinned to the decline's rank: nothing moves.
    int decline_rank = -1;
    for (int k = 0; k < static_cast<int>(opts.size()); ++k) { if (opts[static_cast<std::size_t>(k)].first == 0) { decline_rank = k; } }
    GameState b = s;
    b.scripted_upkeep_land_search = decline_rank;
    PerformUpkeepExchange(b);
    CHECK(DnFind(b, il)->controller_index == 0);
    CHECK(DnFind(b, big)->controller_index == 1);
    // The rollout's crossing: the exchange resolves BEFORE Illusions' cumulative upkeep (age 1 -> {4}, no lands),
    // so it is not sacrificed and we lose nothing; the opponent now holds it.
    GameState r = s;
    for (Permanent& p : r.battlefield) { if (p.card.m_number == il) { p.age_counters = 1; p.echo_resolved = true; } }
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(r));
    REQUIRE(DnFind(r, il) != nullptr);
    CHECK(DnFind(r, il)->controller_index == 1);
    CHECK(DnFind(r, il)->age_counters == 1);
    CHECK(r.players[0].life == 20);
    // The same crossing with the decline PINNED: the suspend arrivals run first and must not eat the pin. Nothing is
    // exchanged, and the pin is spent by the time the upkeep is over.
    GameState d = s;
    for (Permanent& p : d.battlefield) { if (p.card.m_number == il) { p.age_counters = 0; p.echo_resolved = true; } }
    d.scripted_upkeep_land_search = decline_rank;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(d));
    REQUIRE(DnFind(d, big) != nullptr);
    CHECK(DnFind(d, big)->controller_index == 1);
    CHECK((DnFind(d, il) == nullptr || DnFind(d, il)->controller_index == 0));
    CHECK(d.scripted_upkeep_land_search == -1);
}

TEST_CASE("Puca's Mischief: human exchange asks yes then both permanent targets")
{
    GameState s = DnBoard();
    DnPut(s, "Puca's Mischief");
    const int il = DnPut(s, "Illusions of Grandeur");
    const int theirs = DnToken(s, 1, 2, 2);
    int asked = 0, targets = 0;
    FreeCastChooser yes = [&](const GameState&, int who, const std::string& source,
                              const std::vector<Card>& offered, int,
                              const std::vector<std::string>&) -> int
    {
        CHECK(who == 0);
        CHECK(source == "Puca's Mischief (exchange?)");
        CHECK(offered.size() == 1);
        ++asked;
        return 0;
    };
    LoyaltyTargetChooser choose = [&](const GameState& st, int who, const std::string& source,
                                      const std::string&, const std::vector<int>& legal, int) -> int
    {
        CHECK(who == 0);
        CHECK(source == "Puca's Mischief");
        ++targets;
        for (int i = 0; i < static_cast<int>(legal.size()); ++i)
        {
            if (st.battlefield[static_cast<std::size_t>(legal[static_cast<std::size_t>(i)])].card.m_number
                == (targets == 1 ? il : theirs)) { return i; }
        }
        return -1;
    };
    struct RestoreChoosers
    {
        FreeCastChooser* free = g_play_free_cast_chooser;
        LoyaltyTargetChooser* target = g_play_loyalty_chooser;
        ~RestoreChoosers()
        { g_play_free_cast_chooser = free; g_play_loyalty_chooser = target; }
    } restore;
    g_play_free_cast_chooser = &yes;
    g_play_loyalty_chooser = &choose;
    PerformUpkeepExchange(s);
    CHECK(asked == 1);
    CHECK(targets == 2);
    CHECK(DnFind(s, il)->controller_index == 1);
    CHECK(DnFind(s, theirs)->controller_index == 0);
}

TEST_CASE("Toxic Deluge X=6 kills our Persecutor and the lock releases")
{
    GameState s = DnBoard();
    s.players[1].life = -1;
    DnPut(s, "Abyssal Persecutor");
    CHECK_FALSE(OpponentHasLost(s));
    // Control arm: X=5 leaves the 6/6 alive -- still locked.
    GameState t = s;
    CHECK(ResolveAllCreaturesMinusX(t, 0, DnDef("Toxic Deluge"), 5) == 0);
    CHECK_FALSE(OpponentHasLost(t));
    CHECK(ResolveAllCreaturesMinusX(s, 0, DnDef("Toxic Deluge"), 6) == 1);
    CHECK(DnCount(s, "Abyssal Persecutor") == 0);
    CHECK(OpponentHasLost(s));
}
