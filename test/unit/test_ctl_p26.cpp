// P26 (control decks, 2026-12-25): THE ENCHANTED-PLAYER UPKEEP (EPU) SET + THE CURSE DRAW HOOK -- Curse of Thirst,
// Cruel Reality, Curse of Surveillance, Curse of Unbinding (goldfish half), Curse of Fool's Wisdom; Supreme Verdict
// (data only) for the owner routing of a stolen creature (E55). These pin:
//   * CursesAttachedTo counts Curses only (Paradox Haze is no Curse), any controller;
//   * Thirst fires at the passive opponent's notional upkeep with N read on resolution, identically in the rollout's
//     crossing and the executor's opponent_turn; a self-curse fires at OUR upkeep; Paradox Haze re-fires it;
//   * Cruel Reality: the passive opponent sacrifices (model), else loses 5; on US the victim is a searched rank on the
//     Defense of the Heart upkeep axis over identity classes, the same rank in both worlds; a creature we stole from the
//     enchanted player is not its to sacrifice;
//   * Surveillance: draw / decline is a searched rank taken at the opponent's upkeep WITHOUT consuming the pin; our next
//     upkeep continues the ordinal stream (GameState::doth_opp_upkeep_ord);
//   * Unbinding: reveal until a creature, it enters under OUR control with its owner unchanged, the rest milled; a
//     Supreme Verdict puts it into its OWNER's graveyard; no creature left mills everything;
//   * Fool's Wisdom drains per card drawn, through GainLife; in a duel only the drawer's own process fires it;
//   * the duel scope: each trigger resolves in exactly one process (EpuResolvesHere);
//   * madness: an enchant-player permanent takes the pinned player; E57: the discard self target is offered only when a
//     madness card in hand could be taken.
// Every TEST_CASE name starts "P26 " (filter: -tc='P26*').
#include <doctest/doctest.h>
#include "mtg_test_seam.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include <algorithm>
#include <string>
#include <vector>

namespace
{

void EnsureCardsP26()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefP26(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardP26(const std::string& name, int number)
{
    Card c = DefP26(name).card;
    c.m_number = number;
    return c;
}

// A NAME-ONLY placeholder, the way real play builds library cards (DeckLoader::MakePlaceholder).
Card PhP26(const std::string& name, int number)
{
    (void)DefP26(name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

Permanent& PutP26(GameState& s, const std::string& name, int number, int controller = 0, int owner = -1)
{
    Permanent p;
    p.card             = CardP26(name, number);
    p.controller_index = controller;
    p.owner_index      = owner < 0 ? controller : owner;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// An "Enchant player" Aura controlled by `controller`, attached to `player`.
void CurseP26(GameState& s, const std::string& name, int number, int player, int controller = 0)
{
    PutP26(s, name, number, controller).chosen_player = static_cast<int8_t>(player);
}

GameState BaseP26()
{
    EnsureCardsP26();
    GameState s;
    s.active_player_index   = 0;
    s.turn_number           = 3;
    s.phase                 = Phase::PreCombatMain;
    s.players[0].life       = 20;
    s.players[1].life       = 20;
    s.deck_has_player_auras = true;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(PhP26("Swamp", 50 + k)); }
    return s;
}

const Permanent* FindNum(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int CreaturesOf(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == controller && p.card.IsCreature()) { ++n; } }
    return n;
}

bool InGraveyard(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}

// The executor's end of OUR turn `s.turn_number` and the passive opponent's turn after it (RunTurnFrom's opponent_turn);
// the round cap stops it before our next turn.
GameState ExecutorEndOfTurn(const GameState& board)
{
    GameState ex = board;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    ge.PlayOutFrom(ex, ex.turn_number, GameEngine::ResumeAt::End);
    return ex;
}

// The executor's upkeep tail of turn `s.turn_number` (the turn then played out, and the opponent's after it).
GameState ExecutorFromUpkeep(const GameState& board)
{
    GameState ex = board;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    ge.PlayOutFrom(ex, ex.turn_number, GameEngine::ResumeAt::UpkeepTail);
    return ex;
}

}   // namespace

TEST_CASE("P26 CursesAttachedTo counts Curses only, any controller; Paradox Haze is no Curse")
{
    GameState s = BaseP26();
    CurseP26(s, "Curse of Thirst", 800, 1);
    CurseP26(s, "Paradox Haze", 801, 1);
    CurseP26(s, "Curse of Death's Hold", 802, 1, /*controller=*/1);   // their own Curse on themselves counts too
    CurseP26(s, "Curse of Surveillance", 803, 0);                     // on us: not theirs
    CHECK(CursesAttachedTo(s, 1) == 2);
    CHECK(CursesAttachedTo(s, 0) == 1);
    GameState off = s;
    off.deck_has_player_auras = false;   // the per-game stamp gates the walk
    CHECK(CursesAttachedTo(off, 1) == 0);
}

TEST_CASE("P26 Curse of Thirst: the opponent's notional upkeep deals N; the rollout and the executor agree")
{
    GameState board = BaseP26();
    CurseP26(board, "Curse of Thirst", 800, 1);
    CurseP26(board, "Curse of Death's Hold", 801, 1);   // N = 2
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(ro.players[1].life == 18);
    CHECK(ro.players[0].life == 20);   // our upkeep walks the Auras on US: none
    const GameState ex = ExecutorEndOfTurn(board);
    CHECK(ex.players[1].life == 18);
    // A self-curse fires at OUR upkeep instead (searched, ordered last -- P14; legal).
    GameState self = BaseP26();
    CurseP26(self, "Curse of Thirst", 800, 0);
    GameState rs = self;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(rs));
    CHECK(rs.players[0].life == 19);
    CHECK(rs.players[1].life == 20);
}

TEST_CASE("P26 Paradox Haze on the enchanted player re-fires the EPU set; it does not raise Thirst's count")
{
    GameState s = BaseP26();
    CurseP26(s, "Curse of Thirst", 800, 1);
    CurseP26(s, "Paradox Haze", 801, 1);   // ours, on them: one additional upkeep step
    PerformOpponentUpkeepCurses(s);
    CHECK(s.players[1].life == 18);        // two steps x N = 1
}

TEST_CASE("P26 Cruel Reality on the passive opponent: a sacrifice per upkeep, else 5 life; both worlds")
{
    GameState board = BaseP26();
    CurseP26(board, "Cruel Reality", 800, 1);
    PutP26(board, "Llanowar Elves", 400, 1);
    PutP26(board, "Diregraf Ghoul", 401, 1);
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(CreaturesOf(ro, 1) == 1);
    CHECK(FindNum(ro, 400) == nullptr);    // the model's front: the lowest power
    CHECK(ro.players[1].life == 20);
    const GameState ex = ExecutorEndOfTurn(board);
    CHECK(CreaturesOf(ex, 1) == 1);
    CHECK(FindNum(ex, 400) == nullptr);
    // Nothing to sacrifice: they lose 5 (life loss).
    GameState empty = BaseP26();
    CurseP26(empty, "Cruel Reality", 800, 1);
    GameState re = empty;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(re));
    CHECK(re.players[1].life == 15);
    CHECK(ExecutorEndOfTurn(empty).players[1].life == 15);
}

TEST_CASE("P26 Cruel Reality: legal victims are what the enchanted player CONTROLS; identical bodies fold")
{
    GameState s = BaseP26();
    PutP26(s, "Llanowar Elves", 400, 1);
    PutP26(s, "Goblin Guide", 100002, /*controller=*/0, /*owner=*/1);   // stolen from them: ours to lose, not theirs
    const std::vector<int> theirs = EdictVictimClasses(s, 1, /*fold=*/false);
    REQUIRE(theirs.size() == 1);
    CHECK(theirs[0] == 400);
    const std::vector<int> ours = EdictVictimClasses(s, 0, /*fold=*/false);
    REQUIRE(ours.size() == 1);
    CHECK(ours[0] == 100002);
    GameState twin = BaseP26();
    PutP26(twin, "Llanowar Elves", 300, 0);
    PutP26(twin, "Llanowar Elves", 301, 0);
    PutP26(twin, "Diregraf Ghoul", 302, 0);
    CHECK(EdictVictimClasses(twin, 0, /*fold=*/true).size() == 2);
    CHECK(EdictVictimClasses(twin, 0, /*fold=*/false).size() == 3);
}

TEST_CASE("P26 Cruel Reality on US: the victim is a searched upkeep-axis rank, the same in the rollout and the executor")
{
    GameState board = BaseP26();
    board.turn_number = 4;
    board.deck_has_sac_tutor = true;
    CurseP26(board, "Cruel Reality", 800, 0, /*controller=*/1);   // the other side's Curse on us
    PutP26(board, "Llanowar Elves", 300, 0);
    PutP26(board, "Diregraf Ghoul", 301, 0);
    CHECK(UpkeepSacTutorsOnBattlefield(board) >= 1);   // the boundary fan opens
    for (int r = 0; r < 2; ++r)
    {
        const int rr[1] = { r };
        GameState ro = board;
        ro.turn_number = 3;
        ro.scripted_doth_put = DothPinPack(1, rr);
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
        CHECK(ro.scripted_doth_put == -1);   // consumed by our upkeep
        // Default order (OpponentEdictVictimOrder): the lowest power first -- rank 0 = Elves, rank 1 = Ghoul.
        CHECK((FindNum(ro, 300) == nullptr) == (r == 0));
        CHECK((FindNum(ro, 301) == nullptr) == (r == 1));
        GameState pin = board;
        pin.scripted_doth_put = DothPinPack(1, rr);
        const GameState ex = ExecutorFromUpkeep(pin);
        CHECK((FindNum(ex, 300) == nullptr) == (r == 0));
        CHECK((FindNum(ex, 301) == nullptr) == (r == 1));
    }
}

TEST_CASE("P26 Curse of Surveillance: draw / decline is a searched rank taken at the opponent's upkeep; both worlds")
{
    GameState board = BaseP26();
    board.deck_has_sac_tutor = true;
    CurseP26(board, "Curse of Surveillance", 800, 1);
    CurseP26(board, "Curse of Death's Hold", 801, 1);   // N = 2
    CHECK(UpkeepSacTutorsOnBattlefield(board) >= 1);
    for (int r = 0; r < 2; ++r)
    {
        const int rr[1] = { r };
        const int pin = DothPinPack(1, rr);
        GameState ro = board;
        ro.scripted_doth_put = pin;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
        // Default order (SurveillanceDrawOrder): rank 0 = draw N, rank 1 = decline; plus the draw step.
        CHECK(ro.players[0].hand.size() == static_cast<std::size_t>(r == 0 ? 3 : 1));
        CHECK(ro.scripted_doth_put == -1);   // our upkeep consumed the pin...
        CHECK(ro.doth_opp_upkeep_ord == 0);  // ...and reset the opponent-upkeep ordinal count
        GameState in = board;
        in.scripted_doth_put = pin;
        const GameState ex = ExecutorEndOfTurn(in);
        CHECK(ex.players[0].hand.size() == static_cast<std::size_t>(r == 0 ? 2 : 0));
        CHECK(ex.scripted_doth_put == pin);   // the opponent's upkeep reads the pin WITHOUT consuming it
        CHECK(ex.doth_opp_upkeep_ord == 1);
    }
    // Unpinned (beyond the horizon): the front, draw.
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(ro.players[0].hand.size() == 3);
}

TEST_CASE("P26 the upkeep axis's ordinal stream continues from the opponent's upkeep into ours")
{
    GameState board = BaseP26();
    board.deck_has_sac_tutor = true;
    CurseP26(board, "Curse of Surveillance", 800, 1);                 // ordinal 0: at THEIR upkeep (N = 1)
    CurseP26(board, "Cruel Reality", 801, 0, /*controller=*/1);       // ordinal 1: at OUR upkeep
    PutP26(board, "Llanowar Elves", 300, 0);
    PutP26(board, "Diregraf Ghoul", 301, 0);
    {
        const int rr[2] = { 1, 0 };   // decline; sacrifice the Elves (rank 0)
        GameState ro = board;
        ro.scripted_doth_put = DothPinPack(2, rr);
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
        CHECK(ro.players[0].hand.size() == 1);   // the draw step only
        CHECK(FindNum(ro, 300) == nullptr);      // a restarted stream would have read rank 1 here (the Ghoul)
        CHECK(FindNum(ro, 301) != nullptr);
    }
    {
        const int rr[2] = { 0, 1 };   // draw 1; sacrifice the Ghoul
        GameState ro = board;
        ro.scripted_doth_put = DothPinPack(2, rr);
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
        CHECK(ro.players[0].hand.size() == 2);
        CHECK(FindNum(ro, 300) != nullptr);
        CHECK(FindNum(ro, 301) == nullptr);
    }
}

TEST_CASE("P26 Curse of Unbinding (goldfish): the creature enters under our control, owner kept; the rest milled")
{
    GameState board = BaseP26();
    CurseP26(board, "Curse of Unbinding", 800, 1);
    board.opponent_library_dealt = true;
    board.players[1].library.push_back(PhP26("Lightning Bolt", 100000));
    board.players[1].library.push_back(PhP26("Island", 100001));
    board.players[1].library.push_back(PhP26("Goblin Guide", 100002));
    board.players[1].library.push_back(PhP26("Island", 100003));
    board.players[1].library.push_back(PhP26("Island", 100004));
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    const Permanent* gg = FindNum(ro, 100002);
    REQUIRE(gg != nullptr);
    CHECK(gg->controller_index == 0);
    CHECK(gg->owner_index == 1);
    CHECK(InGraveyard(ro, 1, 100000));
    CHECK(InGraveyard(ro, 1, 100001));
    CHECK(ro.players[1].library.size() == 1);   // Island 100003 drawn by their notional draw after the upkeep
    // E55: a Supreme Verdict sends it to its OWNER's graveyard.
    ResolveDestroyAll(ro, 0, DefP26("Supreme Verdict"), std::string());
    CHECK(FindNum(ro, 100002) == nullptr);
    CHECK(InGraveyard(ro, 1, 100002));
    CHECK_FALSE(InGraveyard(ro, 0, 100002));
    // The executor's opponent_turn steals the same card.
    const GameState ex = ExecutorEndOfTurn(board);
    const Permanent* eg = FindNum(ex, 100002);
    REQUIRE(eg != nullptr);
    CHECK(eg->controller_index == 0);
    CHECK(eg->owner_index == 1);
    // No creature left: everything is revealed and milled, nothing enters; their next draw decks them.
    GameState dry = BaseP26();
    CurseP26(dry, "Curse of Unbinding", 800, 1);
    dry.opponent_library_dealt = true;
    for (int k = 0; k < 3; ++k) { dry.players[1].library.push_back(PhP26("Island", 100010 + k)); }
    PerformOpponentUpkeepCurses(dry);
    CHECK(dry.players[1].library.empty());
    CHECK(dry.players[1].graveyard.size() == 3);
    CHECK(CreaturesOf(dry, 0) == 0);
}

TEST_CASE("P26 Curse of Fool's Wisdom: each card the enchanted player draws drains 2 through GainLife")
{
    GameState s = BaseP26();
    CurseP26(s, "Curse of Fool's Wisdom", 800, 1);
    s.opponent_library_dealt = true;
    for (int k = 0; k < 5; ++k) { s.players[1].library.push_back(PhP26("Island", 100000 + k)); }
    CHECK(opponentdeck::ForcedDraw(s, 3) == 3);
    CHECK(s.players[1].life == 14);
    CHECK(s.players[0].life == 26);
    CHECK(s.players[0].life_gained_this_turn == 6);   // three GainLife events
    // The other side's Curse on us (the lookahead's model): our own draw costs us 2 and gains them 2.
    GameState on_us = BaseP26();
    CurseP26(on_us, "Curse of Fool's Wisdom", 800, 0, /*controller=*/1);
    REQUIRE(AttemptDrawIntoHand(on_us, 0, HandEntryReason::Draw).satisfied);
    CHECK(on_us.players[0].life == 18);
    CHECK(on_us.players[1].life == 22);
    // A self-curse (legal, searched last): we lose 2 and gain 2 -- net 0, but the gain is still an event.
    GameState self = BaseP26();
    CurseP26(self, "Curse of Fool's Wisdom", 800, 0);
    REQUIRE(AttemptDrawIntoHand(self, 0, HandEntryReason::Draw).satisfied);
    CHECK(self.players[0].life == 20);
    CHECK(self.players[0].life_gained_this_turn == 2);
}

TEST_CASE("P26 Curse of Fool's Wisdom in a duel: only the drawer's own process drains; the gain crosses as an event")
{
    // The enchanted side's REAL state: the other side's Curse is a projection on player 0; player 0 draws.
    GameState y = BaseP26();
    CurseP26(y, "Curse of Fool's Wisdom", GameState::kDuelProjectionBase + 800, 0, /*controller=*/1);
    {
        duel::DuelLifeScope rec(y);
        REQUIRE(AttemptDrawIntoHand(y, 0, HandEntryReason::Draw).satisfied);
    }
    CHECK(y.players[0].life == 18);
    CHECK(y.players[1].life == 22);
    const std::vector<DuelLifeEv> ev_y = duel::RealLifeEvents(y.duel_life);   // S10FIX-RULES: order markers stripped
    REQUIRE(ev_y.size() == 1);
    CHECK(ev_y[0].kind == DuelLifeEv::Gain);
    CHECK(ev_y[0].amount == 2);
    // The controller's REAL state: a projected opponent draw there must not drain (their process already did).
    GameState x = BaseP26();
    CurseP26(x, "Curse of Fool's Wisdom", 800, 1);
    x.opponent_library_dealt = true;
    for (int k = 0; k < 3; ++k) { x.players[1].library.push_back(PhP26("Island", 100000 + k)); }
    {
        duel::DuelLifeScope rec(x);
        opponentdeck::ForcedDraw(x, 1);
    }
    CHECK(x.players[1].life == 20);
    CHECK(x.players[0].life == 20);
}

TEST_CASE("P26 duel scope: each EPU trigger resolves in exactly one process")
{
    // X controls the Curses on Y (real in X's state); in Y's state they are projections attached to player 0.
    const int proj = GameState::kDuelProjectionBase;
    GameState x = BaseP26();
    CurseP26(x, "Curse of Thirst", 800, 1);
    CurseP26(x, "Curse of Surveillance", 801, 1);
    CurseP26(x, "Curse of Unbinding", 802, 1);
    GameState y = BaseP26();
    CurseP26(y, "Curse of Thirst", proj + 800, 0, /*controller=*/1);
    CurseP26(y, "Curse of Surveillance", proj + 801, 0, /*controller=*/1);
    CurseP26(y, "Curse of Unbinding", proj + 802, 0, /*controller=*/1);
    auto here = [](const GameState& s, int number, int enchanted)
    {
        const Permanent* p = FindNum(s, number);
        REQUIRE(p != nullptr);
        return EpuResolvesHere(s, *p, DefP26(p->card.m_name.str()).params, enchanted);
    };
    // Outside a real duel state (goldfish, every rollout / lookahead): everything resolves.
    CHECK(here(x, 800, 1));
    CHECK(here(x, 801, 1));
    CHECK(here(x, 802, 1));
    {
        duel::DuelLifeScope rec(x);
        CHECK_FALSE(here(x, 800, 1));   // Thirst: the enchanted side's process
        CHECK(here(x, 801, 1));         // Surveillance: the controller's process (ours)
        CHECK_FALSE(here(x, 802, 1));   // Unbinding: the enchanted side's process (W3-CC: its library is there)
    }
    {
        duel::DuelLifeScope rec(y);
        CHECK(here(y, proj + 800, 0));
        CHECK_FALSE(here(y, proj + 801, 0));
        CHECK(here(y, proj + 802, 0));   // W3-CC: Unbinding resolves in the enchanted side's process
    }
    // End to end: X's notional opponent upkeep and Y's own upkeep together deal Thirst's damage ONCE.
    GameState xt = BaseP26();
    CurseP26(xt, "Curse of Thirst", 800, 1);
    GameState yt = BaseP26();
    CurseP26(yt, "Curse of Thirst", proj + 800, 0, /*controller=*/1);
    {
        duel::DuelLifeScope rec(xt);
        PerformOpponentUpkeepCurses(xt);
    }
    {
        duel::DuelLifeScope rec(yt);
        PerformEnchantedPlayerUpkeepCurses(yt, 0, nullptr, /*opp_turn=*/false);
    }
    CHECK(xt.players[1].life == 20);
    CHECK(yt.players[0].life == 19);
}

TEST_CASE("P26 madness: an enchant-player permanent enters attached to the pinned player")
{
    GameState s = BaseP26();
    CastFromMadness(s, 0, CardP26("Curse of Fool's Wisdom", 900), "test", 4, /*target=*/-1);
    const Permanent* self = FindNum(s, 900);
    REQUIRE(self != nullptr);
    CHECK(EnchantedPlayerOf(*self) == 0);
    GameState t = BaseP26();
    CastFromMadness(t, 0, CardP26("Curse of Fool's Wisdom", 901), "test", 4, /*target=*/0);
    const Permanent* opp = FindNum(t, 901);
    REQUIRE(opp != nullptr);
    CHECK(EnchantedPlayerOf(*opp) == 1);
}

TEST_CASE("P26 E57: the discard self target is offered only when a madness card in hand could be taken")
{
    GameState s = BaseP26();
    s.players[0].hand.push_back(CardP26("Curse of Fool's Wisdom", 900));
    const DecisionProvider& prov = ResolveProvider(s);
    CHECK(prov.OffersDiscardSelfTarget(s, DefP26("Thoughtseize")));
    CHECK_FALSE(prov.OffersDiscardSelfTarget(s, DefP26("Inquisition of Kozilek")));   // MV 6 > 3
    GameState none = BaseP26();
    none.players[0].hand.push_back(CardP26("Swamp", 901));
    CHECK_FALSE(ResolveProvider(none).OffersDiscardSelfTarget(none, DefP26("Thoughtseize")));
}

TEST_CASE("P26 the boundary fan crosses both Surveillance options (draw first) at the opponent's upkeep")
{
    struct Arm
    {
        Arm() { heurarm::t_arm[heurarm::DOTH_AXIS] = 1; }
        ~Arm() { heurarm::t_arm[heurarm::DOTH_AXIS] = -1; }
    } on;
    GameState board = BaseP26();
    board.deck_has_sac_tutor = true;
    CurseP26(board, "Curse of Surveillance", 800, 1);
    const std::vector<int> pins = TurnSolver::DothBoundaryPinsForTest(board);
    REQUIRE(pins.size() == 2);
    for (std::size_t i = 0; i < pins.size(); ++i)
    {
        REQUIRE(pins[i] >= 0);
        CHECK(DothPinCover(pins[i]) == 1);
        CHECK(DothPinRank(pins[i], 0) == static_cast<int>(i));
    }
}
