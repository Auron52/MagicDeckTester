// P14 (control decks, 2026-12-24): "ENCHANT PLAYER" AURAS -- Curse of Death's Hold, Curse of Misfortunes,
// Overwhelming Splendor, Paradox Haze (CardParams::enchant_player; the attached player in Permanent::chosen_player).
// These pin:
//   * the cast fans BOTH players (Action::player_target), neither pruned, the provider only ordering them (a Curse
//     opponent-first, Paradox Haze self-first), and human play gets one cast asked at resolution;
//   * the rollout (apply_one) and the executor (EffectHandler + GameEngine's SBA) attach the same player, and Curse of
//     Death's Hold's -1/-1 kills the enchanted player's X/1s and shrinks the rest, ours untouched;
//   * a creature entering later dies at the shared SBA checkpoint; the per-game stamp gates all of it;
//   * Opalescence never animates a player Aura (it is an Aura: IsAuraDef);
//   * Curse of Misfortunes' upkeep put rides the Defense of the Heart axis: the menu (decline + every eligible name,
//     attached names excluded), the same rank in the rollout's and the executor's upkeep, decline skips the shuffle,
//     a put is not a cast (no Enchantress's Presence draw), and the boundary fan crosses every menu entry;
//   * the duel: the Curse crosses attached to the mapped player and is never counted twice;
//   * the P15 / P16 / P17 hooks report their clauses (nothing applies them yet).
// Every TEST_CASE name starts "P14 " (filter: -tc='P14*').
#include <doctest/doctest.h>
#include "mtg_test_seam.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/KeepModel.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "runner/GoldFishRunner.h"
#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{

void EnsureCardsP14()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefP14(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardP14(const std::string& name, int number)
{
    Card c = DefP14(name).card;
    c.m_number = number;
    return c;
}

// A NAME-ONLY placeholder, the way real play builds library cards (DeckLoader::MakePlaceholder).
Card PhP14(const std::string& name, int number)
{
    (void)DefP14(name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

Permanent& PutP14(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = CardP14(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// An "Enchant player" Aura we control, attached to `player`.
void CurseP14(GameState& s, const std::string& name, int number, int player, int controller = 0)
{
    PutP14(s, name, number, controller).chosen_player = static_cast<int8_t>(player);
}

GameState BaseP14()
{
    EnsureCardsP14();
    GameState s;
    s.active_player_index   = 0;
    s.turn_number           = 4;
    s.phase                 = Phase::PreCombatMain;
    s.players[0].life       = 20;
    s.players[1].life       = 20;
    s.deck_has_player_auras = true;
    return s;
}

const Permanent* FindNum(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

std::vector<Action> CastsOf(const GameState& s, const std::string& name)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { out.push_back(a); } }
    return out;
}

TurnSolver::Plan OnePlanP14(const Action& a)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions.push_back(a);
    return p;
}

// Five untapped Swamps, a land already played, the card in hand; the opponent holds a 1/1 and a 2/2, we hold a 1/1.
GameState CastBoardP14(const std::string& name)
{
    GameState s = BaseP14();
    for (int k = 0; k < 5; ++k) { PutP14(s, "Swamp", 700 + k); }
    for (int k = 0; k < 3; ++k) { PutP14(s, "Island", 710 + k); }
    for (int k = 0; k < 3; ++k) { PutP14(s, "Plains", 720 + k); }
    s.players[0].lands_played_this_turn = 1;
    s.players[0].hand.push_back(CardP14(name, 800));
    PutP14(s, "Llanowar Elves", 300, 0);    // ours
    PutP14(s, "Llanowar Elves", 400, 1);    // theirs, X/1
    PutP14(s, "Diregraf Ghoul", 401, 1);    // theirs, 2/2
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(PhP14("Swamp", 900 + k)); }
    return s;
}

struct ArmP14
{
    int slot;
    ArmP14(int sl, int v) : slot(sl) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmP14() { heurarm::t_arm[slot] = -1; }
};

}   // namespace

TEST_CASE("P14 enchant player: the cast fans both players -- a Curse opponent-first, Paradox Haze self-first")
{
    {
        const GameState s = CastBoardP14("Curse of Death's Hold");
        const std::vector<Action> casts = CastsOf(s, "Curse of Death's Hold");
        REQUIRE(casts.size() >= 2);
        CHECK(casts.front().player_target == 1);   // the provider's first: the opponent (the base slot)
        const auto self_n = std::count_if(casts.begin(), casts.end(), [](const Action& a) { return a.player_target == 0; });
        const auto opp_n  = std::count_if(casts.begin(), casts.end(), [](const Action& a) { return a.player_target == 1; });
        CHECK(self_n >= 1);                        // ourselves: legal, offered, never pruned
        CHECK(self_n == opp_n);                    // one variant per player for every base cast
    }
    {
        const GameState s = CastBoardP14("Paradox Haze");
        const std::vector<Action> casts = CastsOf(s, "Paradox Haze");
        REQUIRE(casts.size() >= 2);
        CHECK(casts.front().player_target == 0);   // a non-Curse: ourselves first
        CHECK(std::any_of(casts.begin(), casts.end(), [](const Action& a) { return a.player_target == 1; }));
    }
    // The default ordering hook itself.
    const DecisionProvider& prov = DefaultProvider();
    const GameState s = BaseP14();
    CHECK(prov.EnchantPlayerOpponentFirst(s, DefP14("Curse of Death's Hold")));
    CHECK(prov.EnchantPlayerOpponentFirst(s, DefP14("Curse of Misfortunes")));
    CHECK(prov.EnchantPlayerOpponentFirst(s, DefP14("Overwhelming Splendor")));
    CHECK_FALSE(prov.EnchantPlayerOpponentFirst(s, DefP14("Paradox Haze")));
    // Not is_aura: no creature-host reader ever sees one; the rules-level Aura question does.
    CHECK_FALSE(DefP14("Curse of Death's Hold").params.is_aura);
    CHECK(IsAuraDef(DefP14("Curse of Death's Hold").params));
}

TEST_CASE("P14 Curse of Death's Hold: rollout and executor attach the same player; X/1s die, ours untouched")
{
    const GameState s = CastBoardP14("Curse of Death's Hold");
    const std::vector<Action> all = CastsOf(s, "Curse of Death's Hold");
    std::vector<Action> casts;   // one cast per target player
    for (const int t : { 1, 0 })
    {
        const auto it = std::find_if(all.begin(), all.end(), [t](const Action& a) { return a.player_target == t; });
        REQUIRE(it != all.end());
        casts.push_back(*it);
    }
    for (const Action& a : casts)
    {
        const int target = a.player_target != 0 ? 1 : 0;
        // The rollout: the plan apply (apply_one's enter branch, then its SBA checkpoint).
        GameState ro = s;
        TurnSolver::Plan plan = OnePlanP14(a);
        TurnSolver::ApplyPlanWithRecordsForTest(ro, plan, /*is_pre_combat=*/true);
        const Permanent* curse = FindNum(ro, 800);
        REQUIRE(curse != nullptr);
        CHECK(curse->controller_index == 0);
        CHECK(EnchantedPlayerOf(*curse) == target);
        CHECK((FindNum(ro, 400) == nullptr) == (target == 1));   // their Elves die only under their Curse
        CHECK((FindNum(ro, 300) == nullptr) == (target == 0));   // ours only under ours
        if (target == 1)
        {
            REQUIRE(FindNum(ro, 401) != nullptr);
            CHECK(LethalToughness(*FindNum(ro, 401), ro) == 1);   // the 2/2 is a 1/1
            CHECK(CombatPowerOf(*FindNum(ro, 401), ro) == 1);
        }
        // The executor: the resolved stack entry (EffectHandler) and GameEngine's toughness SBA.
        GameState ex = s;
        StackEntry e;
        e.type             = StackEntry::EntryType::Spell;
        e.source           = CardP14("Curse of Death's Hold", 800);
        e.controller_index = 0;
        e.player_target    = a.player_target;
        EffectHandler::Resolve(ex, e, DefP14("Curse of Death's Hold"));
        AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
        GameEngine ge(eng);
        MtgTestSeam::GeCheckSba(ge, ex);
        const Permanent* ecurse = FindNum(ex, 800);
        REQUIRE(ecurse != nullptr);
        CHECK(EnchantedPlayerOf(*ecurse) == target);
        CHECK((FindNum(ex, 400) == nullptr) == (FindNum(ro, 400) == nullptr));
        CHECK((FindNum(ex, 300) == nullptr) == (FindNum(ro, 300) == nullptr));
        CHECK((FindNum(ex, 401) == nullptr) == (FindNum(ro, 401) == nullptr));
    }
}

TEST_CASE("P14 Curse of Death's Hold: an entrant dies at the SBA checkpoint; two Holds stack; the stamp gates it")
{
    GameState s = BaseP14();
    CurseP14(s, "Curse of Death's Hold", 800, 1);
    PutP14(s, "Diregraf Ghoul", 401, 1);
    PutP14(s, "Llanowar Elves", 300, 0);
    CHECK(PlayerCursePT(s, 1) == std::pair<int, int>{ -1, -1 });
    CHECK(PlayerCursePT(s, 0) == std::pair<int, int>{ 0, 0 });
    CHECK(PlayerToughnessStaticMayBeNegative(s, 1));
    CHECK_FALSE(PlayerToughnessStaticMayBeNegative(s, 0));
    // A 1/1 entering under the cursed player dies at the shared checkpoint (both worlds call it); ours stays.
    PutP14(s, "Llanowar Elves", 402, 1);
    TypeStaticsSbaCheckpoint(s);
    CHECK(FindNum(s, 402) == nullptr);
    CHECK(FindNum(s, 401) != nullptr);
    CHECK(FindNum(s, 300) != nullptr);
    // A second Hold: -2/-2 -- the 2/2 dies too.
    CurseP14(s, "Curse of Death's Hold", 801, 1);
    CHECK(PlayerCursePT(s, 1) == std::pair<int, int>{ -2, -2 });
    TypeStaticsSbaCheckpoint(s);
    CHECK(FindNum(s, 401) == nullptr);
    // THE GATE (every other deck): with the stamp clear nothing reads the Curse at all.
    GameState g = BaseP14();
    CurseP14(g, "Curse of Death's Hold", 800, 1);
    PutP14(g, "Llanowar Elves", 402, 1);
    g.deck_has_player_auras = false;
    g.deck_has_type_statics = false;
    CHECK(PlayerCursePT(g, 1) == std::pair<int, int>{ 0, 0 });
    TypeStaticsSbaCheckpoint(g);
    CHECK(FindNum(g, 402) != nullptr);
}

TEST_CASE("P14 the deck stamp: set by a player Aura in the list, clear otherwise; Misfortunes arms the DotH gate")
{
    EnsureCardsP14();
    Decklist plain;
    for (int k = 0; k < 20; ++k) { plain.mainboard.push_back(CardP14("Swamp", 1 + k)); }
    plain.mainboard.push_back(CardP14("Llanowar Elves", 50));
    GameState a;
    GoldFishRunner::StampDeckTraits(a, plain);
    CHECK_FALSE(static_cast<bool>(a.deck_has_player_auras));   // a bit-field: doctest cannot bind it to bool& on GCC
    Decklist cursed = plain;
    cursed.mainboard.push_back(CardP14("Curse of Misfortunes", 60));
    GameState b;
    GoldFishRunner::StampDeckTraits(b, cursed);
    CHECK(static_cast<bool>(b.deck_has_player_auras));
    CHECK(b.deck_has_sac_tutor);
}

TEST_CASE("P14 Opalescence never animates an Enchant-player Aura")
{
    GameState s = BaseP14();
    s.deck_has_type_statics = true;
    PutP14(s, "Opalescence", 10);
    CurseP14(s, "Curse of Death's Hold", 800, 1);
    CurseP14(s, "Paradox Haze", 801, 0);
    RefreshTypeStatics(s);
    CHECK_FALSE(FindNum(s, 800)->card.IsCreature());
    CHECK_FALSE(FindNum(s, 801)->card.IsCreature());
}

namespace
{
// End of turn 3: our Curse of Misfortunes on the opponent; the library holds Death's Hold, Splendor and a second
// Misfortunes above Swamps; Enchantress's Presence (a put must NOT draw); the opponent holds a 1/1.
GameState MisfortunesBoard()
{
    GameState s = BaseP14();
    s.turn_number = 3;
    s.deck_has_sac_tutor = true;
    // No lands: the executor's played-out turn 4 can cast nothing, so only the upkeep put differs between arms.
    PutP14(s, "Enchantress's Presence", 20);
    CurseP14(s, "Curse of Misfortunes", 800, 1);
    PutP14(s, "Llanowar Elves", 400, 1);
    s.players[0].library.push_back(PhP14("Curse of Death's Hold", 40));
    s.players[0].library.push_back(PhP14("Overwhelming Splendor", 41));
    s.players[0].library.push_back(PhP14("Curse of Misfortunes", 42));
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(PhP14("Swamp", 50 + k)); }
    return s;
}
int AttachedNamed(const GameState& s, const std::string& name, int player)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.card.m_name.str() == name && EnchantedPlayerOf(p) == player && p.controller_index == 0) { ++n; } }
    return n;
}
}   // namespace

TEST_CASE("P14 Curse of Misfortunes: the menu excludes attached names; decline is offered; the provider orders")
{
    const GameState s = MisfortunesBoard();
    const std::vector<std::string> menu = UpkeepCursePutMenu(s, 0, 1);
    // Default order: the first eligible Curse, the rest, decline, then (P17) the search that finds nothing, last.
    // Misfortunes is attached to the player: excluded.
    REQUIRE(menu.size() == 4);
    CHECK(menu[0] == "Curse of Death's Hold");
    CHECK(menu[1] == "Overwhelming Splendor");
    CHECK(menu[2].empty());
    CHECK(menu[3] == CursePutFailToFind());
    // A Death's Hold already on the player (anyone's) removes that name too.
    GameState h = s;
    CurseP14(h, "Curse of Death's Hold", 801, 1);
    const std::vector<std::string> m2 = UpkeepCursePutMenu(h, 0, 1);
    CHECK(std::find(m2.begin(), m2.end(), std::string("Curse of Death's Hold")) == m2.end());
    CHECK(std::find(m2.begin(), m2.end(), std::string()) != m2.end());
    // Paradox Haze is not a Curse: never a put candidate.
    GameState z = s;
    z.players[0].library.push_back(PhP14("Paradox Haze", 70));
    const std::vector<std::string> m3 = UpkeepCursePutMenu(z, 0, 1);
    CHECK(std::find(m3.begin(), m3.end(), std::string("Paradox Haze")) == m3.end());
}

TEST_CASE("P14 Curse of Misfortunes: the rollout's and the executor's upkeep resolve the same rank; put is not cast")
{
    const GameState board = MisfortunesBoard();
    const std::vector<std::string> menu = UpkeepCursePutMenu(board, 0, 1);
    REQUIRE(menu.size() == 4);   // P17: + the fail-to-find (a shuffle, nothing put)
    const std::size_t hand0 = board.players[0].hand.size();
    for (int r = 0; r < 4; ++r)
    {
        const int rr[1] = { r };
        GameState ro = board;
        ro.scripted_doth_put = DothPinPack(1, rr);
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
        CHECK(ro.scripted_doth_put == -1);   // consumed
        const std::string& pick = menu[static_cast<std::size_t>(r)];
        CHECK(AttachedNamed(ro, "Curse of Death's Hold", 1) == (pick == "Curse of Death's Hold" ? 1 : 0));
        CHECK(AttachedNamed(ro, "Overwhelming Splendor", 1) == (pick == "Overwhelming Splendor" ? 1 : 0));
        CHECK(ro.players[0].hand.size() == hand0 + 1);   // the draw step only: no Presence draw off a PUT
        if (pick == "Curse of Death's Hold") { CHECK(FindNum(ro, 400) == nullptr); }   // killed at once
        if (pick.empty())
        {
            // Decline: no search, no shuffle -- the library is the board's minus the draw step's top card.
            REQUIRE(ro.players[0].library.size() == board.players[0].library.size() - 1);
            for (std::size_t i = 0; i < ro.players[0].library.size(); ++i)
            { CHECK(ro.players[0].library[i].m_number == board.players[0].library[i + 1].m_number); }
        }
        // The executor: GameEngine's real upkeep (resumed at the upkeep tail of turn 4, the turn played out).
        GameState ex = board;
        ex.turn_number       = 4;
        ex.scripted_doth_put = DothPinPack(1, rr);
        AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
        GameEngine ge(eng);
        ge.PlayOutFrom(ex, ex.turn_number, GameEngine::ResumeAt::UpkeepTail);
        CHECK(ex.scripted_doth_put == -1);
        CHECK(AttachedNamed(ex, "Curse of Death's Hold", 1) == AttachedNamed(ro, "Curse of Death's Hold", 1));
        CHECK(AttachedNamed(ex, "Overwhelming Splendor", 1) == AttachedNamed(ro, "Overwhelming Splendor", 1));
    }
    // Unpinned (the playout beyond the horizon): the menu's entry 0.
    GameState ro = board;
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(ro));
    CHECK(AttachedNamed(ro, menu[0], 1) == 1);
}

TEST_CASE("P14 Curse of Misfortunes: the boundary fan crosses every menu entry, entry 0 first")
{
    ArmP14 on(heurarm::DOTH_AXIS, 1);
    const GameState board = MisfortunesBoard();
    const std::vector<int> pins = TurnSolver::DothBoundaryPinsForTest(board);
    REQUIRE(pins.size() == 4);   // P17: the fail-to-find is the fourth entry
    for (std::size_t i = 0; i < pins.size(); ++i)
    {
        REQUIRE(pins[i] >= 0);
        CHECK(DothPinCover(pins[i]) == 1);
        CHECK(DothPinRank(pins[i], 0) == static_cast<int>(i));
    }
    CHECK(UpkeepSacTutorsOnBattlefield(board) == 1);
}

TEST_CASE("P17 no-greedy: Curse of Misfortunes can search and find nothing -- a shuffle, nothing put, searched")
{
    // No eligible Curse left in the library: the menu used to be the decline alone (no decision). Now it is the
    // decline and the fail-to-find, and the boundary fan crosses both.
    GameState s = MisfortunesBoard();
    Library lib;
    for (int k = 0; k < 10; ++k) { lib.push_back(PhP14("Swamp", 50 + k)); }
    s.players[0].library = lib;
    const std::vector<std::string> menu = UpkeepCursePutMenu(s, 0, 1);
    REQUIRE(menu.size() == 2);
    CHECK(menu[0].empty());
    CHECK(menu[1] == CursePutFailToFind());
    {
        ArmP14 on(heurarm::DOTH_AXIS, 1);
        CHECK(TurnSolver::DothBoundaryPinsForTest(s).size() == 2);
    }
    // Rank 1 on the full board (Curses in the library): searched, nothing put, the library shuffled (one search).
    const GameState board = MisfortunesBoard();
    const std::vector<std::string> m4 = UpkeepCursePutMenu(board, 0, 1);
    REQUIRE(m4.size() == 4);
    const int rr[1] = { 3 };
    DothUpkeepCursor cur;
    cur.pin = DothPinPack(1, rr);
    GameState g = board;
    PerformUpkeepCursePuts(g, cur);
    CHECK(cur.ord == 1);
    CHECK(AttachedNamed(g, "Curse of Death's Hold", 1) == 0);
    CHECK(AttachedNamed(g, "Overwhelming Splendor", 1) == 0);
    CHECK(g.players[0].library.size() == board.players[0].library.size());   // nothing left the library
    CHECK(g.search_count == board.search_count + 1);                         // ... but it was searched (shuffled)
    // The decline (rank 2) does not search.
    const int rd[1] = { 2 };
    DothUpkeepCursor cd;
    cd.pin = DothPinPack(1, rd);
    GameState d = board;
    PerformUpkeepCursePuts(d, cd);
    CHECK(d.search_count == board.search_count);
}

TEST_CASE("P14 human play: one cast, the player asked at resolution, default = the provider's first")
{
    const GameState s = CastBoardP14("Curse of Death's Hold");
    const std::vector<Action> casts = CastsOf(s, "Curse of Death's Hold");
    REQUIRE(!casts.empty());
    int asked = 0;
    std::vector<ChosenTarget> seen_default;
    TargetChooser choose = [&](const GameState&, const CardDefinition& d, int ctrl, int max_t, int,
                               const std::vector<ChosenTarget>& heur) {
        ++asked;
        CHECK(d.card.m_name.str() == "Curse of Death's Hold");
        CHECK(ctrl == 0);
        CHECK(max_t == 1);
        seen_default = heur;
        return std::vector<ChosenTarget>{ { 0, 0, 0 } };   // the person curses themself
    };
    TargetChooser* saved = g_play_target_chooser;
    g_play_target_chooser = &choose;
    GameState c = s;
    TurnSolver::Plan plan = OnePlanP14(casts[0]);   // the opponent-first base cast
    TurnSolver::ApplyPlanWithRecordsForTest(c, plan, /*is_pre_combat=*/true);
    g_play_target_chooser = saved;
    CHECK(asked == 1);
    REQUIRE(seen_default.size() == 1);
    CHECK(seen_default[0].index == 1);   // the plan's: the opponent
    REQUIRE(FindNum(c, 800) != nullptr);
    CHECK(EnchantedPlayerOf(*FindNum(c, 800)) == 0);
    CHECK(FindNum(c, 300) == nullptr);   // our Elves died to our own Curse
}

TEST_CASE("P14 duel: the Curse crosses attached to the mapped player and is never counted twice")
{
    EnsureCardsP14();
    auto fresh = []
    {
        GameState s;
        s.players[0].life = 20;
        s.players[1].life = 20;
        s.turn_number = 5;
        duel::PrepareDuelState(s);
        s.deck_has_player_auras = true;
        return s;
    };
    GameState own = fresh();   // the Curse's controller (player 0 in its own state)
    GameState act = fresh();   // the other side (player 0 in ITS state)
    CHECK(duel::CrossSideCard(DefP14("Curse of Death's Hold")));
    CurseP14(own, "Curse of Death's Hold", 30, /*player=*/1);
    PutP14(act, "Llanowar Elves", 40, 0);
    PutP14(act, "Diregraf Ghoul", 41, 0);
    act.deck_has_player_auras = false;
    duel::ArmCrossSide(act, { CardP14("Curse of Death's Hold", 90) });
    CHECK(static_cast<bool>(act.deck_has_player_auras));
    // Our Curse into their state: controlled by player 1 there, attached to THEM (player 0 there).
    duel::Project(act, duel::Snapshot(own));
    const Permanent* proj = nullptr;
    for (const Permanent& p : act.battlefield) { if (p.controller_index == 1 && !p.card.IsLand()) { proj = &p; } }
    REQUIRE(proj != nullptr);
    CHECK(EnchantedPlayerOf(*proj) == 0);
    TypeStaticsSbaCheckpoint(act);
    CHECK(FindNum(act, 40) == nullptr);                 // their Elves die in their own process
    REQUIRE(FindNum(act, 41) != nullptr);
    CHECK(LethalToughness(*FindNum(act, 41), act) == 1);
    // Their (cursed) Ghoul into our state: baked WITHOUT the curse, so our real Curse applies it exactly once.
    act.active_player_index = 0;
    duel::Project(own, duel::Snapshot(act));
    const Permanent* ghoul = nullptr;
    for (const Permanent& p : own.battlefield) { if (p.controller_index == 1 && p.card.IsCreature()) { ghoul = &p; } }
    REQUIRE(ghoul != nullptr);
    CHECK(LethalToughness(*ghoul, own) == 1);
    CHECK(CombatPowerOf(*ghoul, own) == 1);
}

TEST_CASE("P14 hooks: Splendor's and Haze's clauses are reported for P15 / P16 / P17 (nothing applies them yet)")
{
    GameState s = BaseP14();
    CurseP14(s, "Overwhelming Splendor", 800, 1);
    CurseP14(s, "Paradox Haze", 801, 0);
    CurseP14(s, "Paradox Haze", 802, 0);
    CHECK(PlayerHasCreatureHumilityCurse(s, 1));
    CHECK_FALSE(PlayerHasCreatureHumilityCurse(s, 0));
    CHECK(PlayerActivationLocked(s, 1));
    CHECK_FALSE(PlayerActivationLocked(s, 0));
    CHECK(ExtraUpkeepStepsFor(s, 0) == 2);
    CHECK(ExtraUpkeepStepsFor(s, 1) == 0);
    // Splendor carries no P/T modifier of its own (its 1/1 base is P15's layer 7b).
    CHECK(PlayerCursePT(s, 1) == std::pair<int, int>{ 0, 0 });
    s.deck_has_player_auras = false;
    CHECK_FALSE(PlayerActivationLocked(s, 1));
    CHECK(ExtraUpkeepStepsFor(s, 0) == 0);
}
