// Atsushi, the Blazing Sky (Dragons, 2027-01-02): "When Atsushi dies, choose one -- exile the top two cards of your library,
// until the end of your next turn you may play those cards; or create three Treasure tokens." The legend rule is what kills
// one (CR 704.5j): a second copy is cast beside the first. Action::dies_tuck carries the searched mode, 1 = Treasures,
// 2 = exile; Action::legend_keep which copy stays. Hand and library cards are name-only placeholders, as DeckLoader makes them.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
using Names = std::vector<std::string>;
constexpr const char* kAtsushi = "Atsushi, the Blazing Sky";
constexpr int kOld = 10;   // the copy on the battlefield
constexpr int kNew = 20;   // the copy in hand

const CardDefinition& AtDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card AtCard(const std::string& name, int number)
{
    AtDef(name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

void AtPut(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card              = AtDef(name).card;
    p.card.m_number     = number;
    p.controller_index  = p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}

// Atsushi #10 in play, `lands` Mountains, Atsushi #20 (then `hand`) in hand, `library` from the top.
GameState AtBoard(const Names& hand = {}, const Names& library = { "Lightning Bolt", "Mountain", "Utvara Hellkite", "Utvara Hellkite",
                                                                     "Utvara Hellkite", "Utvara Hellkite" }, int lands = 4)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life = s.players[1].life = 20;
    AtPut(s, kAtsushi, kOld);
    for (int k = 0; k < lands; ++k) { AtPut(s, "Mountain", 50 + k); }
    s.players[0].hand.push_back(AtCard(kAtsushi, kNew));
    int num = 30;
    for (const std::string& n : hand) { s.players[0].hand.push_back(AtCard(n, num++)); }
    num = 900;
    for (const std::string& n : library) { s.players[0].library.push_back(AtCard(n, num++)); }
    return s;
}

Action AtCast(int mode, int keep = 0)
{
    Action a;
    a.kind        = Action::Kind::CastFromHand;
    a.card_name   = kAtsushi;
    a.def         = &AtDef(kAtsushi);
    a.hand_index  = -1;
    a.cost        = AtDef(kAtsushi).card.m_mana_cost;
    a.card_mv     = a.cost.ManaValue();
    a.dies_tuck   = static_cast<std::int8_t>(mode);
    a.legend_keep = static_cast<std::int8_t>(keep);
    return a;
}

TurnSolver::Plan AtPlan(const std::vector<Action>& acts) { TurnSolver::Plan p; p.actions = acts; return p; }

GameState AtRollout(GameState s, int mode, int keep = 0)
{
    TurnSolver::ApplyPlan(s, AtPlan({ AtCast(mode, keep) }), /*is_pre_combat=*/true);
    return s;
}

GameState AtExecutor(GameState s, int mode, int keep = 0)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    ManaPool avail = AvailableManaPool(s);
    auto& hand = s.players[0].hand;
    const auto it = std::find_if(hand.begin(), hand.end(), [](const Card& c) { return c.m_number == kNew; });
    REQUIRE(it != hand.end());
    MtgTestSeam::CastWithDiesTuck(eng, s, *it, avail, mode, false, 0, keep);
    REQUIRE_FALSE(s.stack.empty());
    while (!s.stack.empty())
    {
        const StackEntry e = s.stack.back();
        s.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        REQUIRE(d != nullptr);
        EffectHandler::Resolve(s, e, *d);
    }
    return s;
}

int Treasures(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && p.card.m_name == "Treasure Token") { ++n; } }
    return n;
}
bool OnBoard(const GameState& s, int num)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(), [&](const Permanent& p) { return p.card.m_number == num; });
}
template <class Zone> bool In(const Zone& zone, int num)
{
    for (std::size_t i = 0; i < zone.size(); ++i) { if (zone[i].m_number == num) { return true; } }
    return false;
}

struct AtSearched
{
    bool saved = g_searched_play;
    explicit AtSearched(bool on) { TurnSolver::SetSearchedPlay(on); }
    ~AtSearched() { TurnSolver::SetSearchedPlay(saved); }
};

// The (mode, keep) pair of every offered cast of Atsushi.
std::vector<int> Offered(const GameState& s)
{
    std::vector<int> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name == kAtsushi) { out.push_back(a.dies_tuck * 10 + a.legend_keep); } }
    std::sort(out.begin(), out.end());
    return out;
}
}   // namespace

TEST_CASE("Atsushi: card data")
{
    const CardParams& p = AtDef(kAtsushi).params;
    CHECK(p.dies_choice_exile_play == 2);
    CHECK(p.dies_choice_treasures == 3);
    CHECK(AtDef("Lathliss, Dragon Queen").params.dies_choice_treasures == 0);
}

TEST_CASE("Atsushi: the Treasure mode makes three Treasures, spendable at once -- both worlds, either copy dying")
{
    for (int keep : { 1, 2 })
    {
        CAPTURE(keep);
        const GameState worlds[] = { AtRollout(AtBoard(), 1, keep), AtExecutor(AtBoard(), 1, keep) };
        for (const GameState& s : worlds)
        {
            CHECK(Treasures(s) == 3);
            CHECK(OnBoard(s, keep == 1 ? kOld : kNew));
            CHECK_FALSE(OnBoard(s, keep == 1 ? kNew : kOld));
            CHECK(In(s.players[0].graveyard, keep == 1 ? kNew : kOld));
            CHECK(s.players[0].library.size() == 6u);
            CHECK(s.players[0].hand.empty());
            CHECK(AvailableManaPool(s).Total() == 3);   // four Mountains paid for the cast
            CHECK(s.dies_tuck_pin == 0);
        }
    }
}

TEST_CASE("Atsushi: the exile mode stages the top two until the end of our next turn -- both worlds")
{
    for (int keep : { 1, 2 })
    {
        CAPTURE(keep);
        const Names big = { "Utvara Hellkite", "Utvara Hellkite", "Utvara Hellkite", "Utvara Hellkite", "Utvara Hellkite", "Utvara Hellkite" };   // nothing the re-planned turn can play
        const GameState worlds[] = { AtRollout(AtBoard({}, big), 2, keep), AtExecutor(AtBoard({}, big), 2, keep) };
        for (const GameState& s : worlds)
        {
            CHECK(Treasures(s) == 0);
            CHECK(OnBoard(s, keep == 1 ? kOld : kNew));
            REQUIRE(s.players[0].hand.size() == 2u);
            for (const Card& c : s.players[0].hand)
            {
                CHECK(c.m_is_staged);
                CHECK_FALSE(c.m_impulse_no_land);
                CHECK(c.m_staged_expiry == s.TurnSeq() + 1);
            }
            CHECK(In(s.players[0].hand, 900));
            CHECK(In(s.players[0].hand, 901));
            CHECK(s.players[0].library.size() == 4u);
        }
    }
}

TEST_CASE("Atsushi: an exiled card is there on our next turn and gone the turn after")
{
    GameState s = AtRollout(AtBoard({}, { "Utvara Hellkite", "Utvara Hellkite", "Mountain", "Mountain", "Mountain", "Mountain" }), 2);
    REQUIRE(In(s.players[0].hand, 900));
    TurnSolver::SimulateEndAndStartNextTurnForTest(s);
    CHECK(s.turn_number == 6);
    CHECK(In(s.players[0].hand, 900));
    CHECK(In(s.players[0].hand, 901));
    TurnSolver::SimulateEndAndStartNextTurnForTest(s);
    CHECK(s.turn_number == 7);
    // the search drops it in the step after this one (ExpireStagedCards: last playable turn < this turn)
    for (const Card& c : s.players[0].hand) { if (c.m_number >= 900) { CHECK((!c.m_is_staged || c.m_staged_expiry < s.TurnSeq())); } }
}

TEST_CASE("Atsushi: a library of one card exiles one, an empty one none")
{
    CHECK(AtRollout(AtBoard({}, { "Utvara Hellkite" }), 2).players[0].hand.size() == 1u);
    CHECK(AtRollout(AtBoard({}, Names{}), 2).players[0].hand.empty());
}

TEST_CASE("Atsushi: a land among the exiled cards can be the land drop, and its mana casts the other one")
{
    const GameState s = AtRollout(AtBoard(), 2);   // Lightning Bolt and a Mountain; no mana left: the re-planned turn does both
    CHECK(s.players[0].lands_played_this_turn == 1);
    CHECK(OnBoard(s, 901));
    CHECK(In(s.players[0].graveyard, 900));
    CHECK(s.players[1].life == 17);
}

TEST_CASE("Atsushi: unpinned (beyond the horizon, depth 0) takes Treasures only when they pay for a hand card now")
{
    const GameState shaman = AtRollout(AtBoard({ "Dragonspeaker Shaman" }), 0);   // three mana, none left: the Treasures cast it
    CHECK(OnBoard(shaman, 30));
    CHECK(Treasures(shaman) == 0);
    CHECK(shaman.players[0].library.size() == 6u);
    CHECK(Treasures(AtRollout(AtBoard({ "Utvara Hellkite" }), 0)) == 0);        // eight is out of reach
    CHECK(Treasures(AtRollout(AtBoard({ "Mountain" }), 0)) == 0);               // a land costs nothing
    CHECK(Treasures(AtRollout(AtBoard({ "Lightning Bolt" }, { "Mountain", "Mountain" }, 5), 0)) == 0);   // payable already
}

TEST_CASE("Atsushi: the search is offered the second copy in both modes, and depth 0 is not")
{
    {
        AtSearched on(true);
        CHECK(Offered(AtBoard()) == std::vector<int>{ 11, 21 });   // the old copy can attack: keep-newest is dominated
        GameState sick = AtBoard();
        sick.battlefield[0].tapped = true;                          // now the fresh copy may be the better one to keep
        CHECK(Offered(sick) == std::vector<int>{ 11, 12, 21, 22 });
        GameState none = AtBoard();
        none.battlefield.erase(none.battlefield.begin());           // no copy in play: nothing dies, nothing to choose
        CHECK(Offered(none) == std::vector<int>{ 0 });
    }
    {
        AtSearched off(false);
        CHECK(Offered(AtBoard()).empty());
    }
}

TEST_CASE("Atsushi: the cast that kills a copy marks the put-in-hand breakpoint (site 10); a lone copy does not")
{
    AtSearched on(true);
    const GameState s = AtBoard();
    for (int mode : { 1, 2 }) { CHECK((TurnSolver::PlanOpensBreakpointForTest(s, AtPlan({ AtCast(mode) })) & (1 << 10)) != 0); }
    GameState none = AtBoard();
    none.battlefield.erase(none.battlefield.begin());
    CHECK((TurnSolver::PlanOpensBreakpointForTest(none, AtPlan({ AtCast(0) })) & (1 << 10)) == 0);
}

TEST_CASE("Atsushi: a human is asked for the mode and the answer is used")
{
    for (int answer : { 0, 1 })
    {
        CAPTURE(answer);
        int asked = 0;
        AttackModeChooser chooser = [&](const GameState&, int controller, const std::string& source, int)
        {
            ++asked;
            CHECK(controller == 0);
            CHECK(source == kAtsushi);
            return answer;
        };
        g_play_attack_mode_chooser = &chooser;
        const GameState s = AtExecutor(AtBoard(), 0);
        g_play_attack_mode_chooser = nullptr;
        CHECK(asked == 1);
        CHECK(Treasures(s) == (answer == 1 ? 3 : 0));
        CHECK(s.players[0].hand.size() == (answer == 1 ? 0u : 2u));
    }
}

TEST_CASE("Atsushi: a second copy still fires the Dragon enter triggers")
{
    GameState s = AtBoard();
    AtPut(s, "Scourge of Valkas", 60);
    const GameState r = AtRollout(s, 1);
    CHECK(r.players[1].life < 20);
    CHECK(Treasures(r) == 3);
}
