// Discard Land Destruction (2026-12-28), implementation batch b: Hypnotic Specter and Tourach, Dread Cantor.
//   * Hypnotic Specter: "Whenever this creature deals damage to an opponent, that player discards a card at random."
//     (CardParams::damage_to_opp_discard_random; Combat.cpp FireCombatDamageOppDiscardRandom ->
//     oppdiscard::FireDamageTriggerRandomDiscard -> the shared random body ResolveTriggeredRandomDiscard.)
//   * Tourach, Dread Cantor: kicker {B}{B} (the "(Kicked)" face), the kicked ETB random discard 2
//     (kicked_etb_opp_discard_random; ResolveKickedEtbRandomDiscard at both cast-entry sites), "whenever an opponent
//     discards a card, put a +1/+1 counter" (opp_discard_self_plus_counter; FireOpponentDiscardWatchers, called by
//     DiscardCardFromHand / the passive opponent's cleanup / the 2HG second head; duel: a cross-side watcher, quiet
//     replays), protection from white (targeting by Oblivion Ring, blocking, combat damage).
//   * OpponentProfile::hand_disruption counts every P20 card (the EE land-drop prune's exception premise).
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/OpponentDiscard.h"
#include "core/SpellEffects.h"   // also brings core/DamageReflection.h (dmgrx::AttackPw*Code)
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{

constexpr const char* kSpecter = "Hypnotic Specter";
constexpr const char* kTourach = "Tourach, Dread Cantor";
constexpr const char* kTourachK = "Tourach, Dread Cantor (Kicked)";

void EnsureCardsDb()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefDb(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardDb(const std::string& name, int number)
{
    Card c = DefDb(name).card;
    c.m_number = number;
    return c;
}

int PutDb(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = CardDb(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

// A vanilla creature body: white and/or green (neither = colourless), optionally flying.
int BodyDb(GameState& s, const std::string& name, int pw, int tg, int number, int controller, bool white,
           bool green = false, bool flying = false)
{
    Card c;
    c.m_name = "DB " + name;
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = tg;
    c.m_number = number;
    if (white) { c.AddColor(Color::White); }
    if (green) { c.AddColor(Color::Green); }
    if (flying) { c.AddKeyword(Keyword::Flying); }
    Permanent p;
    p.card = c;
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

// Our main phase, `swamps` untapped Swamps, the land drop already made.
GameState BaseDb(int swamps)
{
    EnsureCardsDb();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 12345;
    for (int k = 0; k < swamps; ++k) { PutDb(s, "Swamp", 700 + k); }
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(CardDb("Swamp", 900 + k)); }
    return s;
}

void GiveOppDb(GameState& s, const std::vector<std::string>& names, int base = 100001)
{
    for (std::size_t k = 0; k < names.size(); ++k)
    { s.players[1].hand.push_back(CardDb(names[k], base + static_cast<int>(k))); }
}

std::multiset<int> HandNums(const GameState& s, int who)
{
    std::multiset<int> out;
    for (const Card& c : s.players[static_cast<std::size_t>(who)].hand) { out.insert(c.m_number); }
    return out;
}

const Permanent* ByNumber(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int CountersOf(const GameState& s, int number)
{
    const Permanent* p = ByNumber(s, number);
    REQUIRE(p != nullptr);
    return PlusCountersOn(*p);
}

const std::vector<std::string> kFive = { "Forest", "Lightning Bolt", "Counterspell", "Shivan Dragon", "Llanowar Elves" };

// The control-mode combat harness (test_ctrl_evasion.cpp's EvFresh): blocks are honoured, a forced plan applies.
GameState CtrlFresh()
{
    EnsureCardsDb();
    Decklist deck;
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(DefDb("Forest").card); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None);
    return s;
}

CombatDamageResult CtrlCombat(GameState& s, const std::vector<int>& atk_idx, const std::vector<std::vector<int>>& blocks)
{
    ctrlblock::Plan plan;
    plan.by_atk = blocks;
    ctrlblock::ForcePlanForTest(&plan);
    const CombatDamageResult r = ResolveCombatDamage(s, atk_idx, 0, false);
    ctrlblock::ForcePlanForTest(nullptr);
    return r;
}

std::vector<Action> CastsDb(const GameState& s, const std::string& name)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { out.push_back(a); } }
    return out;
}

GameState DuelFresh()
{
    EnsureCardsDb();
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

int CountKinds(const std::vector<duel::Msg>& m, duel::MsgKind k)
{
    int n = 0;
    for (const duel::Msg& x : m) { if (x.kind == k) { ++n; } }
    return n;
}

}   // namespace

// ==== card data ====================================================================================================

TEST_CASE("Discard LD b: Hypnotic Specter and Tourach card data, the kicked face, the classification")
{
    EnsureCardsDb();
    const CardDefinition& sp = DefDb(kSpecter);
    CHECK(sp.params.damage_to_opp_discard_random == 1);
    CHECK(sp.card.HasKeyword(Keyword::Flying));
    CHECK(sp.card.m_power == 2);
    CHECK(oppdiscard::IsOpponentDiscardCard(sp.params));

    const CardDefinition& t = DefDb(kTourach);
    CHECK(t.params.opp_discard_self_plus_counter == 1);
    CHECK(t.params.kicked_etb_opp_discard_random == 2);
    CHECK(t.params.kicker_cost.has_value());
    CHECK((t.params.protection_from_colors & Card::Bit(Color::White)) != 0);
    CHECK(t.card.HasSupertype(Supertype::Legendary));
    CHECK(oppdiscard::IsOpponentDiscardCard(t.params));
    CHECK(oppdiscard::KickedClauseIsEtbDiscardOnly(t.params));

    const CardDefinition& k = DefDb(kTourachK);
    CHECK(k.params.kicked_base_name == kTourach);
    CHECK(k.card.m_mana_cost.generic == 1);
    CHECK(k.card.m_mana_cost.black == 3);
    CHECK(k.params.kicked_etb_opp_discard_random == 2);

    // The projection keeps its definition in the other side's state (the watcher is cross-side).
    CHECK(duel::CrossSideCard(t));
    CHECK_FALSE(duel::CrossSideCard(sp));   // its trigger never fires in the defender's state
}

// ==== Hypnotic Specter ===============================================================================================

TEST_CASE("Discard LD b: a connecting Hypnotic Specter discards one card at random (canonical, deterministic)")
{
    GameState s = BaseDb(0);
    const int sp = PutDb(s, kSpecter, 50);
    GiveOppDb(s, kFive);

    GameState a = s;
    const CombatDamageResult r = ResolveCombatDamage(a, { sp }, 0, false);
    CHECK(r.total_damage == 2);
    CHECK(a.players[1].life == 18);
    CHECK(a.players[1].hand.size() == 4);
    CHECK(a.players[1].graveyard.size() == 1);

    // The same card whatever the hand's storage order (RandomDiscardIndices' canonical order), and repeatable.
    GameState b = s;
    std::reverse(b.players[1].hand.begin(), b.players[1].hand.end());
    ResolveCombatDamage(b, { sp }, 0, false);
    CHECK(HandNums(a, 1) == HandNums(b, 1));
    GameState c = s;
    ResolveCombatDamage(c, { sp }, 0, false);
    CHECK(HandNums(a, 1) == HandNums(c, 1));

    // It is the shared random body: the same draw as a direct ResolveTriggeredRandomDiscard of one card.
    GameState d = s;
    CHECK(oppdiscard::ResolveTriggeredRandomDiscard(d, 0, 1, 1, kSpecter) == 1);
    CHECK(HandNums(a, 1) == HandNums(d, 1));

    // An empty hand: no crash, nothing discarded.
    GameState e = BaseDb(0);
    const int sp2 = PutDb(e, kSpecter, 50);
    ResolveCombatDamage(e, { sp2 }, 0, false);
    CHECK(e.players[1].life == 18);
    CHECK(e.players[1].graveyard.empty());

    // Two Specters: two damage events, two cards.
    GameState two = BaseDb(0);
    const int x = PutDb(two, kSpecter, 50);
    const int y = PutDb(two, kSpecter, 51);
    GiveOppDb(two, kFive);
    ResolveCombatDamage(two, { x, y }, 0, false);
    CHECK(two.players[1].hand.size() == 3);
}

TEST_CASE("Discard LD b: no Specter trigger when the damage is prevented, goes to a walker, or the hit was lethal")
{
    // Prevented (Kami of False Hope's flag).
    GameState p = BaseDb(0);
    const int sp = PutDb(p, kSpecter, 50);
    GiveOppDb(p, kFive);
    p.combat_damage_prevented_this_turn = true;
    ResolveCombatDamage(p, { sp }, 0, false);
    CHECK(p.players[1].life == 20);
    CHECK(p.players[1].hand.size() == 5);

    // Attacking a planeswalker: damage to the walker is not damage to the player (CR 506.3 / 120.3c).
    GameState w = BaseDb(0);
    const int sw = PutDb(w, kSpecter, 50);
    const int wi = PutDb(w, "Sorin the Mirthless", 60, /*controller=*/1);
    w.battlefield[static_cast<std::size_t>(wi)].loyalty = 4;
    GiveOppDb(w, kFive);
    w.scripted_combat_reflect = { dmgrx::AttackPwWalkerCode(60), dmgrx::AttackPwAttackerCode(50) };
    ResolveCombatDamage(w, { sw }, 0, false);
    CHECK(w.players[1].life == 20);
    CHECK(w.players[1].hand.size() == 5);

    // Lethal: the game is over before the trigger resolves (CR 704.3).
    GameState l = BaseDb(0);
    const int sl = PutDb(l, kSpecter, 50);
    GiveOppDb(l, kFive);
    l.players[1].life = 2;
    ResolveCombatDamage(l, { sl }, 0, false);
    CHECK(l.players[1].life <= 0);
    CHECK(l.players[1].hand.size() == 5);
}

TEST_CASE("Discard LD b: a blocked Hypnotic Specter deals its damage to the blocker -- no discard")
{
    GameState s = CtrlFresh();
    const int sp = PutDb(s, kSpecter, 50);
    BodyDb(s, "wall", 0, 4, 201, 1, /*white=*/false, false, /*flying=*/true);
    GiveOppDb(s, { "Forest", "Counterspell", "Shivan Dragon" });
    GameState open = s;
    CtrlCombat(s, { sp }, { { 201 } });
    CHECK(s.players[1].life == 20);
    CHECK(s.players[1].hand.size() == 3);
    CtrlCombat(open, { sp }, { {} });   // unblocked in the same harness: it connects
    CHECK(open.players[1].life == 18);
    CHECK(open.players[1].hand.size() == 2);
}

TEST_CASE("Discard LD b: the free-turn lock trait and the land-strip certificate see the Specter and Tourach")
{
    EnsureCardsDb();
    for (const char* n : { kSpecter, kTourach })
    {
        Decklist d;
        for (int k = 0; k < 4; ++k) { d.mainboard.push_back(DefDb(n).card); }
        for (int k = 0; k < 20; ++k) { d.mainboard.push_back(DefDb("Swamp").card); }
        CHECK_MESSAGE(GoldFishRunner::DeckMayLockOpponent(d), n);
        CHECK_FALSE_MESSAGE(GoldFishRunner::DeckLockNeedsLandStrip(d), n);
    }
}

TEST_CASE("Discard LD b: OpponentProfile::hand_disruption counts every P20 card (the EE land-drop exception)")
{
    EnsureCardsDb();
    for (const char* n : { "Hymn to Tourach", "Mind Twist", "Thoughtseize", "Inquisition of Kozilek", "Syphon Mind",
                           kSpecter, kTourach })
    {
        Decklist d;
        for (int k = 0; k < 4; ++k) { d.mainboard.push_back(DefDb(n).card); }
        for (int k = 0; k < 20; ++k) { d.mainboard.push_back(DefDb("Swamp").card); }
        const duelprov::OpponentProfile pr = duelprov::DeriveOpponentProfile(d, nullptr);
        CHECK_MESSAGE(pr.hand_disruption, n);
        CHECK_MESSAGE(pr.discard_cards == 4, n);
    }
    Decklist plain;
    for (int k = 0; k < 4; ++k) { plain.mainboard.push_back(DefDb("Dark Ritual").card); }
    for (int k = 0; k < 20; ++k) { plain.mainboard.push_back(DefDb("Swamp").card); }
    CHECK_FALSE(duelprov::DeriveOpponentProfile(plain, nullptr).hand_disruption);
}

// ==== Tourach: the opponent-discard watcher ==========================================================================

TEST_CASE("Discard LD b: Tourach grows once per card an OPPONENT discards (Hymn, Specter, cleanup), never for ours")
{
    // Hymn to Tourach: two cards -> two counters.
    GameState h = BaseDb(2);
    PutDb(h, kTourach, 43);
    GiveOppDb(h, kFive);
    CHECK(oppdiscard::ResolveTargetedDiscard(h, 0, DefDb("Hymn to Tourach"), 1, 0, "") == 2);
    CHECK(CountersOf(h, 43) == 2);

    // A connecting Specter: one.
    GameState s = BaseDb(0);
    PutDb(s, kTourach, 43);
    const int sp = PutDb(s, kSpecter, 50);
    GiveOppDb(s, kFive);
    ResolveCombatDamage(s, { sp }, 0, false);
    CHECK(s.players[1].hand.size() == 4);
    CHECK(CountersOf(s, 43) == 1);

    // Our own discard: none.
    GameState o = BaseDb(0);
    PutDb(o, kTourach, 43);
    o.players[0].hand.push_back(CardDb("Swamp", 801));
    DiscardCardFromHand(o, 0, 0, nullptr, "test");
    CHECK(CountersOf(o, 43) == 0);

    // An OPPONENT's Tourach does not count its own controller's discards (player 1 discarding).
    GameState t1 = BaseDb(0);
    PutDb(t1, kTourach, 44, /*controller=*/1);
    GiveOppDb(t1, { "Forest" });
    DiscardCardFromHand(t1, 1, 0, nullptr, "test");
    CHECK(CountersOf(t1, 44) == 0);

    // The passive opponent's end-step cleanup (a 9-card hand sheds 2): both counted.
    GameState c = BaseDb(0);
    PutDb(c, kTourach, 43);
    c.opponent_library_dealt = true;
    GiveOppDb(c, { "Forest", "Forest", "Forest", "Island", "Island", "Lightning Bolt", "Counterspell",
                   "Shivan Dragon", "Llanowar Elves" });
    FireOpponentDiscardWatchers(c, 1, opponentdeck::EndOfTurnCleanup(c));
    CHECK(c.players[1].hand.size() == 7);
    CHECK(CountersOf(c, 43) == 2);

    // A quiet replay (the duel's Discard op / a responder's discard cost) counts nothing.
    GameState q = BaseDb(0);
    PutDb(q, kTourach, 43);
    GiveOppDb(q, { "Forest" });
    {
        const QuietDiscardScope quiet;
        DiscardCardFromHand(q, 1, 0, nullptr, "test");
    }
    CHECK(CountersOf(q, 43) == 0);
}

TEST_CASE("Discard LD b: the legend rule's doomed Tourach gets no counters")
{
    GameState s = BaseDb(0);
    PutDb(s, kTourach, 43);
    PutDb(s, kTourach, 44);
    FireOpponentDiscardWatchers(s, 1, 2);
    const int a = CountersOf(s, 43), b = CountersOf(s, 44);
    CHECK(a + b == 2);   // exactly one copy (the one the legend rule keeps) is counted
    CHECK((a == 0 || b == 0));
}

// ==== Tourach: kicker and the kicked ETB =============================================================================

TEST_CASE("Discard LD b: the kicked cast is a searched variant, folded away when the opponent's hand is empty")
{
    GameState s = BaseDb(4);
    s.players[0].hand.push_back(CardDb(kTourach, 800));
    GiveOppDb(s, { "Forest", "Counterspell", "Shivan Dragon" });
    int plain = 0, kicked = 0;
    for (const Action& a : CastsDb(s, kTourach)) { (a.kicked ? kicked : plain) += 1; }
    CHECK(plain == 1);
    CHECK(kicked == 1);

    GameState e = s;
    e.players[1].hand.clear();
    plain = kicked = 0;
    for (const Action& a : CastsDb(e, kTourach)) { (a.kicked ? kicked : plain) += 1; }
    CHECK(plain == 1);
    CHECK(kicked == 0);   // the no-op fold
}

TEST_CASE("Discard LD b: kicked Tourach enters, then the opponent discards two at random; executor and rollout agree")
{
    GameState s = BaseDb(4);
    s.players[0].hand.push_back(CardDb(kTourach, 800));
    GiveOppDb(s, { "Forest", "Counterspell", "Shivan Dragon" });

    // Executor: the kicked face resolves; the printed card enters and its own watcher counts both cards.
    GameState ex = s;
    ex.players[0].hand.clear();
    {
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = CardDb(kTourachK, 800);
        e.controller_index = 0;
        EffectHandler::Resolve(ex, e, DefDb(kTourachK));
    }
    CHECK(ex.players[1].hand.size() == 1);
    CHECK(ex.players[1].graveyard.size() == 2);
    const Permanent* t = ByNumber(ex, 800);
    REQUIRE(t != nullptr);
    CHECK(t->card.m_name.str() == kTourach);
    CHECK(PlusCountersOn(*t) == 2);

    // Plain cast: no discard, no counters.
    GameState px = s;
    px.players[0].hand.clear();
    {
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = CardDb(kTourach, 800);
        e.controller_index = 0;
        EffectHandler::Resolve(px, e, DefDb(kTourach));
    }
    CHECK(px.players[1].hand.size() == 3);
    CHECK(CountersOf(px, 800) == 0);

    // Rollout: the kicked plan takes the same cards and grows Tourach the same; the plain plan takes none.
    bool saw_kicked = false, saw_plain = false;
    for (TurnSolver::Plan p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        const Action* cast = nullptr;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == kTourach) { cast = &a; } }
        if (cast == nullptr) { continue; }
        const bool k = cast->kicked;
        GameState c = s;
        TurnSolver::ApplyPlanWithRecordsForTest(c, p, /*is_pre_combat=*/true);
        if (k)
        {
            saw_kicked = true;
            CHECK(HandNums(c, 1) == HandNums(ex, 1));
            CHECK(CountersOf(c, 800) == 2);
        }
        else
        {
            saw_plain = true;
            CHECK(c.players[1].hand.size() == 3);
            CHECK(CountersOf(c, 800) == 0);
        }
    }
    CHECK(saw_kicked);
    CHECK(saw_plain);
}

TEST_CASE("Discard LD b: the kicked ETB has no legal target under hexproof from black")
{
    GameState s = BaseDb(4);
    GiveOppDb(s, { "Forest", "Counterspell", "Shivan Dragon" });
    s.players[1].hexproof_from_colors_this_turn = static_cast<std::uint8_t>(Card::Bit(Color::Black));
    CHECK(oppdiscard::ResolveKickedEtbRandomDiscard(s, 0, DefDb(kTourachK)) == 0);
    CHECK(s.players[1].hand.size() == 3);
    // The printed face (an unkicked cast) never discards: the intervening if.
    GameState u = BaseDb(4);
    GiveOppDb(u, { "Forest", "Counterspell", "Shivan Dragon" });
    CHECK(oppdiscard::ResolveKickedEtbRandomDiscard(u, 0, DefDb(kTourach)) == 0);
    CHECK(u.players[1].hand.size() == 3);
}

// ==== Tourach in the duel ============================================================================================

TEST_CASE("Discard LD b: duel -- the opponent's own discard grows Tourach's projection and crosses as Counters")
{
    GameState cl = DuelFresh(), ee = DuelFresh();
    PutDb(cl, kTourach, 43);
    const duel::Given g = duel::Project(ee, duel::Snapshot(cl));
    const Permanent* proj = ByNumber(ee, duel::kProjBase + 43);
    REQUIRE(proj != nullptr);
    CHECK_FALSE(proj->def_absent);
    // The opponent (player 0 of its own state) discards two cards on its own turn (cleanup, cycling, a loot).
    ee.players[0].hand.push_back(CardDb("Forest", 61));
    ee.players[0].hand.push_back(CardDb("Island", 62));
    DiscardCardFromHand(ee, 0, 0, nullptr, "test");
    DiscardCardFromHand(ee, 0, 0, nullptr, "test");
    CHECK(CountersOf(ee, duel::kProjBase + 43) == 2);
    const std::vector<duel::Msg> m = duel::Diff(ee, g, duel::Channel::Full);
    REQUIRE(CountKinds(m, duel::MsgKind::Counters) == 1);
    CHECK(duel::Apply(cl, m));
    CHECK(CountersOf(cl, 43) == 2);
}

TEST_CASE("Discard LD b: duel -- the owner's replay of the other side's Discard op is quiet for the watcher")
{
    GameState cl = DuelFresh(), ee = DuelFresh();
    PutDb(cl, kTourach, 43);
    (void)duel::Project(ee, duel::Snapshot(cl));
    ee.players[0].hand.push_back(CardDb("Forest", 77));
    std::vector<duel::Msg> ops;
    ops.push_back(duel::Msg{ duel::MsgKind::Discard, 77, 0, "" });
    CHECK(duel::Apply(ee, ops));
    CHECK(ee.players[0].hand.empty());
    CHECK(CountersOf(ee, duel::kProjBase + 43) == 0);   // the active side already counted it on the real Tourach
}

// ==== Tourach: protection from white =================================================================================

TEST_CASE("Discard LD b: protection from white -- Oblivion Ring can't target Tourach")
{
    GameState s = BaseDb(0);
    PutDb(s, kTourach, 43);
    PutDb(s, kSpecter, 50);
    const std::uint32_t white = DefDb("Oblivion Ring").card.m_color_mask;
    REQUIRE(white != 0u);
    const std::vector<int> legal = EtbExileNonlandLegal(s, /*controller=*/1, /*source_number=*/0, white);
    bool tourach = false, specter = false;
    for (int i : legal)
    {
        const int n = s.battlefield[static_cast<std::size_t>(i)].card.m_number;
        if (n == 43) { tourach = true; }
        if (n == 50) { specter = true; }
    }
    CHECK_FALSE(tourach);
    CHECK(specter);
    // The resolution's colour lookup reads the source permanent, else the named card.
    CHECK(EtbExileSourceColors(s, 0, "Oblivion Ring") == white);
}

TEST_CASE("Discard LD: protection from white -- Parallax Wave's fade ability can't target Tourach (CR 702.16b)")
{
    GameState s = BaseDb(0);
    PutDb(s, kTourach, 43);
    PutDb(s, kSpecter, 50);
    const Permanent* tourach = nullptr;
    const Permanent* specter = nullptr;
    for (const Permanent& q : s.battlefield)
    {
        if (q.card.m_number == 43) { tourach = &q; }
        if (q.card.m_number == 50) { specter = &q; }
    }
    REQUIRE(tourach != nullptr);
    REQUIRE(specter != nullptr);
    // The default source colour is the Wave's (white): Tourach is protected, the Specter is not.
    CHECK_FALSE(FadeExileTargetLegal(s, *tourach, /*controller=*/1));
    CHECK(FadeExileTargetLegal(s, *specter, /*controller=*/1));
    CHECK(DefDb("Parallax Wave").card.m_color_mask == (1u << static_cast<unsigned>(Color::White)));
    // A non-white fader (explicit colourless source) may still target it.
    CHECK(FadeExileTargetLegal(s, *tourach, /*controller=*/1, /*src_colors=*/0u));
}

TEST_CASE("Discard LD b: protection from white -- no white blocker; white combat damage to it is prevented")
{
    GameState s = CtrlFresh();
    const int tr = PutDb(s, kTourach, 43);                       // ours, attacking
    const int wb = BodyDb(s, "white wall", 0, 4, 201, 1, true);
    const int gb = BodyDb(s, "green wall", 0, 4, 202, 1, false, true);
    CHECK_FALSE(ctrlblock::CanBlock(s, s.battlefield[static_cast<std::size_t>(wb)], s.battlefield[static_cast<std::size_t>(tr)]));
    CHECK(ctrlblock::CanBlock(s, s.battlefield[static_cast<std::size_t>(gb)], s.battlefield[static_cast<std::size_t>(tr)]));

    // Tourach BLOCKING a white attacker: it may block (blocking is not restricted), and takes none of the damage.
    GameState b = CtrlFresh();
    const int wa = BodyDb(b, "white knight", 2, 2, 101, 0, true);
    const int tb = PutDb(b, kTourach, 44, /*controller=*/1);
    CHECK(ctrlblock::CanBlock(b, b.battlefield[static_cast<std::size_t>(tb)], b.battlefield[static_cast<std::size_t>(wa)]));
    const ctrlblock::Duel d = ctrlblock::OneOnOne(b, b.battlefield[static_cast<std::size_t>(tb)],
                                                  b.battlefield[static_cast<std::size_t>(wa)]);
    CHECK_FALSE(d.b_dies);   // the block planner agrees with the combat core
    CHECK(d.a_dies);
    CtrlCombat(b, { wa }, { { 44 } });
    const Permanent* t = ByNumber(b, 44);
    REQUIRE(t != nullptr);
    CHECK(t->damage == 0);
    CHECK(ByNumber(b, 101) == nullptr);                          // Tourach's 2 killed the 2/2

    // Direct: a white source's 5 is prevented; a green source's 1 kills it.
    GameState h = CtrlFresh();
    PutDb(h, kTourach, 45, 1);
    const int ws = BodyDb(h, "white giant", 5, 5, 301, 0, true);
    const int gs = BodyDb(h, "green elf", 1, 1, 302, 0, false, true);
    ctrlblock::ApplyCombatCreatureDamage(h, { ctrlblock::CreatureHit{ h.battlefield[static_cast<std::size_t>(ws)].card, 0, 45, 5, false } });
    REQUIRE(ByNumber(h, 45) != nullptr);
    CHECK(ByNumber(h, 45)->damage == 0);
    ctrlblock::ApplyCombatCreatureDamage(h, { ctrlblock::CreatureHit{ h.battlefield[static_cast<std::size_t>(gs)].card, 0, 45, 1, false } });
    CHECK(ByNumber(h, 45) == nullptr);
}
