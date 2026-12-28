// Triple Triad: the USER-approved cast order (MTG_TRIPLE_CAST_ORDER), the tutor-stack prune (MTG_TRIPLE_TUTOR_NO_BURY,
// DEFAULT ON by USER ruling 2026-12-27), the tutor-to-top reset while a One with the Multiverse is ours
// (MTG_TRIPLE_TOP_RESOLVE) and the free-cast permission arming (FreeHandOrTopCastNewlyLive, the same-main One with the
// Multiverse -> free hand cast hole). docs/design/triple-tutor-sequencing-investigation.md;
// docs/design/cast-order-drafts-cantrips-pw-triple.md (USER answers 12 and 13). Scenarios:
// test/scenarios/triple_owtm_free_*_same_main_landtop.json, test/scenarios/triple_owtm_tutor_chain_two_topcasts.json.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <string>
#include <vector>

namespace
{
void EnsureCardsTts()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefTts(const char* name)
{
    EnsureCardsTts();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardTts(const char* name, int number)
{
    Card c = DefTts(name).card;
    c.m_number = number;
    return c;
}

Permanent PermTts(const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardTts(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    return p;
}

GameState FreshTts()
{
    EnsureCardsTts();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (int i = 0; i < 10; ++i) { s.players[0].library.push_back(CardTts("Forest", 500 + i)); }
    return s;
}

// A stacked library top: the tutor put card `number` on top this turn.
void StackTopTts(GameState& s, const char* name, int number)
{
    s.players[0].library.insert(s.players[0].library.begin(), CardTts(name, number));
    s.top_stacked_turn = s.TurnSeq();
    s.top_stacked_card_number = number;
}

Action CastTts(const char* name, bool from_top = false)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = name;
    a.def = &DefTts(name);
    a.cast_from_top = from_top;
    return a;
}

struct ArmTts
{
    int slot;
    explicit ArmTts(int sl, int v) : slot(sl) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmTts() { heurarm::t_arm[slot] = -1; }
};

std::vector<char> AdmitTts(const GameState& s, const std::vector<std::vector<Action>>& plans)
{
    std::vector<DecisionProvider::PlanView> views;
    std::vector<std::string> land(plans.size());
    for (std::size_t i = 0; i < plans.size(); ++i) { views.push_back({ &plans[i], &land[i] }); }
    std::vector<char> admit(plans.size(), 1);
    TripleTriadProvider().PlanListAdmit(s, views, admit);
    return admit;
}
}   // namespace

// ---- THE CAST ORDER --------------------------------------------------------------------------------------------------

// The USER-approved FULL order (2026-12-27, "Cantrips and Triple orders OK as drafted"): every nonland card of the list on
// its own rank, strictly increasing in the draft's order, each with a tier name.
TEST_CASE("Triple cast order: the approved 15-card order is total and strictly increasing")
{
    const GameState s = FreshTts();
    TripleTriadProvider tp;
    const char* const order[] = { "Utopia Sprawl", "Wild Growth", "Overgrowth", "Arbor Elf", "Voyaging Satyr",
                                  "One with the Multiverse", "Triple Triad", "Kozilek, Butcher of Truth",
                                  "Emrakul, the Aeons Torn", "Ulamog, the Ceaseless Hunger", "Platinum Emperion",
                                  "Terastodon", "Enlightened Tutor", "Worldly Tutor", "Congregation at Dawn" };
    int prev = -1;
    for (const char* nm : order)
    {
        const int r = tp.CastOrderRank(s, DefTts(nm));
        CHECK_MESSAGE(r > prev, nm);
        CHECK_MESSAGE(tp.CastOrderTierName(r) != nullptr, nm);
        prev = r;
    }
    CHECK(tp.CastOrderTotalByName());
    // An off-list card lands after the list.
    CHECK(tp.CastOrderRank(s, DefTts("Lightning Bolt")) > tp.CastOrderRank(s, DefTts("Congregation at Dawn")));
}

TEST_CASE("Triple cast order: =0 is the generic rank")
{
    const GameState s = FreshTts();
    ArmTts off(heurarm::TRIPLE_CAST_ORDER, 0);
    TripleTriadProvider tp;
    for (const char* nm : { "Utopia Sprawl", "Triple Triad", "Kozilek, Butcher of Truth", "Worldly Tutor" })
    { CHECK_MESSAGE(tp.CastOrderRank(s, DefTts(nm)) == tp.DeckProvider::CastOrderRank(s, DefTts(nm)), nm); }
    CHECK_FALSE(tp.CastOrderTotalByName());
}

// ---- THE TUTOR-STACK PRUNE ---------------------------------------------------------------------------------------------

TEST_CASE("Triple no-bury: a stacked top is unconsumed until something takes it")
{
    GameState s = FreshTts();
    CHECK_FALSE(TripleTriadProvider::StackedTopUnconsumed(s));
    StackTopTts(s, "Emrakul, the Aeons Torn", 77);
    CHECK(TripleTriadProvider::StackedTopUnconsumed(s));
    s.players[0].library.erase(s.players[0].library.begin());   // drawn / exiled by Triad / cast from the top: consumed
    CHECK_FALSE(TripleTriadProvider::StackedTopUnconsumed(s));
}

// R1: one tutor before Triad's exile; the next only after the stacked card is used. And no tutor in response to our own
// tutor-to-top (it resolves first; the one below then shuffles its card away).
TEST_CASE("Triple no-bury: the priority host refuses a tutor that would bury an unused stacked card")
{
    GameState s = FreshTts();
    TripleTriadProvider tp;
    const Action et = CastTts("Enlightened Tutor");
    const Action wt = CastTts("Worldly Tutor");
    const Action cong = CastTts("Congregation at Dawn");
    const Action bolt = CastTts("Lightning Bolt");
    CHECK(tp.OffersPriorityInstantCast(s, et));          // nothing stacked: offered
    StackTopTts(s, "Emrakul, the Aeons Torn", 77);
    CHECK_FALSE(tp.OffersPriorityInstantCast(s, et));
    CHECK_FALSE(tp.OffersPriorityInstantCast(s, wt));
    CHECK_FALSE(tp.OffersPriorityInstantCast(s, cong));
    CHECK(tp.OffersPriorityInstantCast(s, bolt));        // not a tutor-to-top: never restricted
    {
        ArmTts off(heurarm::TRIPLE_TUTOR_NO_BURY, 0);
        CHECK(tp.OffersPriorityInstantCast(s, et));      // =0: every tutor offered
    }
    s.players[0].library.erase(s.players[0].library.begin());                    // Triad's upkeep exile took it: the next tutor is fine
    CHECK(tp.OffersPriorityInstantCast(s, wt));
    // Our own Worldly Tutor is the top stack object: no second tutor in response.
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = CardTts("Worldly Tutor", 91);
    e.controller_index = 0;
    s.stack.push_back(e);
    CHECK_FALSE(tp.OffersPriorityInstantCast(s, et));
    // A Triad trigger above it (not a tutor spell) does not refuse.
    StackEntry trig;
    trig.type = StackEntry::EntryType::Triggered;
    trig.source = CardTts("Triple Triad", 92);
    trig.controller_index = 0;
    s.stack.push_back(trig);
    CHECK(tp.OffersPriorityInstantCast(s, et));
}

// R2: no base plan holding two tutor-to-top casts (or one over an unconsumed stacked top) with no consumer in the plan.
TEST_CASE("Triple no-bury: the plan-list filter removes only plans whose tutors bury an unused card")
{
    GameState s = FreshTts();
    TripleTriadProvider tp;
    s.players[0].hand = { CardTts("Worldly Tutor", 1), CardTts("Enlightened Tutor", 2) };
    CHECK(tp.PlanListFilterLive(s));
    const std::vector<std::vector<Action>> plans = {
        {},                                                                          // 0 do nothing: kept
        { CastTts("Worldly Tutor") },                                                // 1 one tutor: kept
        { CastTts("Worldly Tutor"), CastTts("Enlightened Tutor") },                  // 2 back to back: removed
        { CastTts("Wild Growth"), CastTts("Worldly Tutor"), CastTts("Enlightened Tutor") },   // 3 aura is no consumer: removed
        { CastTts("Kozilek, Butcher of Truth"), CastTts("Worldly Tutor"), CastTts("Enlightened Tutor") },   // 4 draw 4: kept
        { CastTts("Emrakul, the Aeons Torn", true), CastTts("Worldly Tutor"), CastTts("Enlightened Tutor") }, // 5 top cast: kept
    };
    CHECK(AdmitTts(s, plans) == std::vector<char>{ 1, 1, 0, 0, 1, 1 });

    // With a stacked card unconsumed on top, one tutor alone buries it unless the plan consumes the top first.
    StackTopTts(s, "Emrakul, the Aeons Torn", 77);
    s.players[0].hand = { CardTts("Worldly Tutor", 1) };
    CHECK(tp.PlanListFilterLive(s));
    const std::vector<std::vector<Action>> plans2 = {
        {},                                                                          // kept
        { CastTts("Worldly Tutor") },                                                // removed
        { CastTts("Emrakul, the Aeons Torn", true), CastTts("Worldly Tutor") },      // top cast first: kept
        { CastTts("Triple Triad") },                                                 // no tutor: kept
    };
    CHECK(AdmitTts(s, plans2) == std::vector<char>{ 1, 0, 1, 1 });

    ArmTts off(heurarm::TRIPLE_TUTOR_NO_BURY, 0);
    CHECK_FALSE(tp.PlanListFilterLive(s));
}

TEST_CASE("Triple no-bury: the filter is not live with one tutor and nothing stacked")
{
    GameState s = FreshTts();
    s.players[0].hand = { CardTts("Worldly Tutor", 1), CardTts("Triple Triad", 2) };
    CHECK_FALSE(TripleTriadProvider().PlanListFilterLive(s));
}

// ---- THE TUTOR-TO-TOP RESET WHILE ONE WITH THE MULTIVERSE IS OURS --------------------------------------------------------

TEST_CASE("Triple top reset: armed only while a One with the Multiverse is ours on the battlefield")
{
    GameState s = FreshTts();
    TripleTriadProvider tp;
    CHECK_FALSE(tp.TopResolveOptIn());
    CHECK_FALSE(tp.TopResolveOptInAt(s));
    s.players[0].hand.push_back(CardTts("One with the Multiverse", 1));
    CHECK_FALSE(tp.TopResolveOptInAt(s));   // in hand only: its own cast arms the re-solve (site 10)
    s.players[0].hand.clear();
    s.battlefield.push_back(PermTts("One with the Multiverse", 2, 1));   // the opponent's: not ours
    CHECK_FALSE(tp.TopResolveOptInAt(s));
    s.battlefield.push_back(PermTts("One with the Multiverse", 3, 0));
    CHECK(tp.TopResolveOptInAt(s));
}

// ---- THE FREE-CAST PERMISSION ARMING (site 10) -----------------------------------------------------------------------------

TEST_CASE("FreeHandOrTopCastNewlyLive: a One with the Multiverse that just resolved is a new permission")
{
    GameState s = FreshTts();
    const std::vector<int> before = FreeHandOrTopCastSourceNumbers(s);
    CHECK(before.empty());
    s.battlefield.push_back(PermTts("One with the Multiverse", 40));
    CHECK(FreeHandOrTopCastNewlyLive(before, s));
    CHECK_FALSE(FreeHandOrTopCastNewlyLive(FreeHandOrTopCastSourceNumbers(s), s));   // already live before: not new
    s.battlefield.back().multiverse_free_cast_used = true;                           // spent: no permission
    CHECK_FALSE(FreeHandOrTopCastNewlyLive(before, s));
    s.battlefield.back().multiverse_free_cast_used = false;
    s.battlefield.back().controller_index = 1;                                       // not the active player's
    CHECK_FALSE(FreeHandOrTopCastNewlyLive(before, s));
}
