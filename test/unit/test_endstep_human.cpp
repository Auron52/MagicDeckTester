// The human end step, all kinds (core/EndStepHuman.h; docs/design/analysis-Flicker.md "Human end-step trigger order,
// all kinds"). A person controls the beginning of the end step as the rules run it: every pending trigger is one item,
// its targets and modes are chosen as it goes on the stack (CR 603.3d), the ORDER is the person's (CR 603.3b), and each
// resolves with its intervening-if (CR 603.4) and its target (CR 608.2b) checked again.
//
//   * one fixture per trigger kind: with every default answer the human end step plays exactly the autonomous one
//     (GameEngine::EndStepBody's fixed sequence), and a lone trigger raises no order prompt;
//   * two kinds whose order changes the board (Sire of Insanity + an end-step blink of Wall of Omens);
//   * an intervening-if re-checked on resolution (Pyrohemia after Venser returns a creature);
//   * a target that became a new object (Reaper's target blinked first) and identical triggers (no prompt).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EndStepHuman.h"
#include "core/GameEngine.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace
{

void EnsureCardsEh()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CardEh(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c     = d->card;
    c.m_number = number;
    c.RehashName();
    return c;
}

Permanent& PutEh(GameState& s, const std::string& name, int number, bool tapped = false)
{
    Permanent p;
    p.card             = CardEh(name, number);
    p.controller_index = 0;
    p.owner_index      = 0;
    p.tapped           = tapped;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

Permanent* FindEh(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool InZoneEh(const std::vector<Card>& z, int number)
{
    return std::any_of(z.begin(), z.end(), [number](const Card& c) { return c.m_number == number; });
}

// A state with every deck stamp OFF; each fixture turns on the one its kind reads.
GameState BaseEh()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.deck_has_demon_triggers      = false;
    s.deck_has_crossing_land_put   = false;
    s.deck_has_endstep_reanimate   = false;
    s.deck_has_endstep_blink       = false;
    s.deck_has_endstep_self_sac    = false;
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardEh("Forest", 900 + k)); }
    return s;
}

// Everything the step can touch, as one comparable string.
std::string Fingerprint(const GameState& s)
{
    std::string f;
    for (const Permanent& p : s.battlefield)
    {
        int coins = 0;
        for (const Counter& c : p.counters) { if (c.type == Counter::Type::Coin) { coins += c.count; } }
        f += "bf:" + std::to_string(p.card.m_number) + (p.tapped ? "T" : "") + (p.is_token ? "t" : "")
           + "c" + std::to_string(coins) + " ";
    }
    for (const Card& c : s.players[0].hand)      { f += "h:" + std::to_string(c.m_number) + " "; }
    for (const Card& c : s.players[0].graveyard) { f += "g:" + std::to_string(c.m_number) + " "; }
    for (const Card& c : s.exile)                { f += "x:" + std::to_string(c.m_number) + " "; }
    f += "life:" + std::to_string(s.players[0].life) + "/" + std::to_string(s.players[1].life);
    f += " lib:" + std::to_string(s.players[0].library.size());
    return f;
}

// The person's choosers. Every one answers the AI's default unless a test overrides it; `order_pick` answers the
// order prompt (default: the AI's pick, index 0).
struct HumanSeat
{
    int order_prompts = 0;
    std::vector<std::vector<std::string>> order_menus;
    std::function<int(const std::vector<std::string>&)> order_pick;
    std::function<int(const GameState&, const std::vector<int>&, int)> flicker_pick;
    std::function<int(const GameState&, const std::string&, const std::vector<int>&, int)> loyalty_pick;
    std::vector<PlayEvent> events;

    BounceChooser        flick;
    DigChooser           dig;
    LoyaltyTargetChooser loyal;
    GyReturnOneChooser   gy;

    HumanSeat()
    {
        flick = [this](const GameState& st, int, const std::string&, const std::vector<int>& legal, int heur)
        { return flicker_pick ? flicker_pick(st, legal, heur) : heur; };
        dig = [this](const GameState&, int, const std::string& src, const std::vector<Card>& ex,
                     const std::vector<int>&, int heur) -> int
        {
            if (src.find(kEndStepOrderPromptTag) == std::string::npos) { return heur; }   // Manabond's yes / no
            ++order_prompts;
            std::vector<std::string> names;
            for (const Card& c : ex) { names.push_back(c.m_name.str()); }
            order_menus.push_back(names);
            return order_pick ? order_pick(names) : heur;
        };
        loyal = [this](const GameState& st, int, const std::string& src, const std::string&,
                       const std::vector<int>& legal, int heur)
        { return loyalty_pick ? loyalty_pick(st, src, legal, heur) : heur; };
        gy = [](const GameState&, int, const std::string&, const std::string&, const std::vector<Card>&, int heur)
        { return heur; };
    }
};

struct SeatScope
{
    BounceChooser* f; DigChooser* d; LoyaltyTargetChooser* l; GyReturnOneChooser* g; std::vector<PlayEvent>* e;
    explicit SeatScope(HumanSeat& seat)
        : f(g_play_flicker_chooser), d(g_play_dig_chooser), l(g_play_loyalty_chooser),
          g(g_play_gy_return_one_chooser), e(g_play_event_sink)
    {
        g_play_flicker_chooser = &seat.flick; g_play_dig_chooser = &seat.dig; g_play_loyalty_chooser = &seat.loyal;
        g_play_gy_return_one_chooser = &seat.gy; g_play_event_sink = &seat.events;
    }
    ~SeatScope()
    {
        g_play_flicker_chooser = f; g_play_dig_chooser = d; g_play_loyalty_chooser = l;
        g_play_gy_return_one_chooser = g; g_play_event_sink = e;
    }
};

void RunEndStep(GameState& s, HumanSeat* seat)
{
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine engine(ai);
    if (seat == nullptr) { engine.EndStepForTest(s); return; }
    SeatScope scope(*seat);
    engine.EndStepForTest(s);
}

// The autonomous end step and the human one with every default: the same end state, and no order prompt when the
// fixture holds one trigger (or only interchangeable ones).
void CheckDefaultsMatch(const GameState& start, int expect_prompts = 0)
{
    GameState autonomous = start;
    RunEndStep(autonomous, nullptr);
    GameState human = start;
    HumanSeat seat;
    RunEndStep(human, &seat);
    CHECK(Fingerprint(human) == Fingerprint(autonomous));
    if (expect_prompts >= 0) { CHECK(seat.order_prompts == expect_prompts); }
}

// A blink chooser that aims at the permanent numbered `num`.
std::function<int(const GameState&, const std::vector<int>&, int)> AimAt(int num)
{
    return [num](const GameState& st, const std::vector<int>& legal, int heur)
    {
        for (std::size_t i = 0; i < legal.size(); ++i)
        { if (st.battlefield[static_cast<std::size_t>(legal[i])].card.m_number == num) { return static_cast<int>(i); } }
        return heur;
    };
}

int IndexOfName(const std::vector<std::string>& names, const std::string& want)
{
    for (std::size_t i = 0; i < names.size(); ++i) { if (names[i] == want) { return static_cast<int>(i); } }
    return -1;
}

}   // namespace

// ---- One fixture per kind --------------------------------------------------------------------------------------

TEST_CASE("Human end step, each kind with every default = the autonomous end step")
{
    EnsureCardsEh();
    SUBCASE("Athreos, Shroud-Veiled: a coin counter")
    {
        GameState s = BaseEh();
        PutEh(s, "Athreos, Shroud-Veiled", 10);
        PutEh(s, "Llanowar Elves", 11);
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        REQUIRE(FindEh(s, 11) != nullptr);
        CHECK(std::find(s.athreos_coin_ids.begin(), s.athreos_coin_ids.end(), 11) != s.athreos_coin_ids.end());
    }
    SUBCASE("a token copy's delayed exile (Twinflame)")
    {
        GameState s = BaseEh();
        Permanent& t = PutEh(s, "Llanowar Elves", 12);
        t.is_token = true; t.exile_at_end = true;
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(FindEh(s, 12) == nullptr);
    }
    SUBCASE("unearth's exile (Hellspark Elemental, its own sacrifice off)")
    {
        GameState s = BaseEh();
        PutEh(s, "Hellspark Elemental", 13).unearthed = true;
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(FindEh(s, 13) == nullptr);
        CHECK(InZoneEh(s.exile, 13));
    }
    SUBCASE("a delayed sacrifice (Incandescent Soulstoke's put)")
    {
        GameState s = BaseEh();
        PutEh(s, "Ball Lightning", 14).sac_at_end_step = true;
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(InZoneEh(s.players[0].graveyard, 14));
    }
    SUBCASE("a delayed return to hand (Ilharg's put)")
    {
        GameState s = BaseEh();
        PutEh(s, "Llanowar Elves", 15).return_at_end_step = true;
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(InZoneEh(s.players[0].hand, 15));
    }
    SUBCASE("Berserk's destroy (the creature attacked)")
    {
        GameState s = BaseEh();
        s.deck_tracks_attacks = true;
        Permanent& p = PutEh(s, "Llanowar Elves", 16);
        p.destroy_at_end_if_attacked = true;
        p.SetAttacksThisTurn(1);
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(InZoneEh(s.players[0].graveyard, 16));
    }
    SUBCASE("a self-sacrifice (Ball Lightning / Blistering Firecat)")
    {
        GameState s = BaseEh();
        s.deck_has_endstep_self_sac = true;
        PutEh(s, "Ball Lightning", 17);
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(InZoneEh(s.players[0].graveyard, 17));
    }
    SUBCASE("Ocelot Pride (gained life this turn)")
    {
        GameState s = BaseEh();
        PutEh(s, "Ocelot Pride", 18);
        s.players[0].life_gained_this_turn = 1;
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(s.battlefield.size() == 2);   // the Cat
    }
    SUBCASE("Pyrohemia (no creatures)")
    {
        GameState s = BaseEh();
        PutEh(s, "Pyrohemia", 19);
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(InZoneEh(s.players[0].graveyard, 19));
    }
    SUBCASE("Venser, the Sojourner's delayed return")
    {
        GameState s = BaseEh();
        s.exiled_until_end_step.push_back(GameState::EndStepReturn{ CardEh("Llanowar Elves", 20), 0, 0, false });
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(FindEh(s, 20) != nullptr);
    }
    SUBCASE("an end-step blink (Teleportation Circle on Wall of Omens)")
    {
        GameState s = BaseEh();
        s.deck_has_endstep_blink = true;
        PutEh(s, "Teleportation Circle", 21);
        PutEh(s, "Wall of Omens", 22);
        CheckDefaultsMatch(s);
    }
    SUBCASE("Manabond (puts the lands, discards the rest)")
    {
        GameState s = BaseEh();
        s.deck_has_crossing_land_put = true;
        PutEh(s, "Manabond", 23);
        s.players[0].hand.push_back(CardEh("Forest", 24));
        s.players[0].hand.push_back(CardEh("Llanowar Elves", 25));
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(FindEh(s, 24) != nullptr);
        CHECK(InZoneEh(s.players[0].graveyard, 25));
    }
    SUBCASE("Abiding Grace (returns the mana value 1 creature card)")
    {
        GameState s = BaseEh();
        s.deck_has_endstep_reanimate = true;
        PutEh(s, "Abiding Grace", 26);
        s.players[0].graveyard.push_back(CardEh("Llanowar Elves", 27));
        CheckDefaultsMatch(s);
    }
    SUBCASE("Reaper from the Abyss (morbid destroy)")
    {
        GameState s = BaseEh();
        s.deck_has_demon_triggers = true;
        s.creature_died_this_turn = true;
        PutEh(s, "Reaper from the Abyss", 28);
        PutEh(s, "Llanowar Elves", 29);
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(InZoneEh(s.players[0].graveyard, 29));
    }
    SUBCASE("Sire of Insanity (each player discards their hand)")
    {
        GameState s = BaseEh();
        s.deck_has_demon_triggers = true;
        PutEh(s, "Sire of Insanity", 30);
        s.players[0].hand.push_back(CardEh("Llanowar Elves", 31));
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK(s.players[0].hand.empty());
    }
    SUBCASE("Wilderness Reclamation (untap all lands)")
    {
        GameState s = BaseEh();
        PutEh(s, "Wilderness Reclamation", 32);
        PutEh(s, "Forest", 33, /*tapped=*/true);
        CheckDefaultsMatch(s);
        HumanSeat seat;
        RunEndStep(s, &seat);
        CHECK_FALSE(FindEh(s, 33)->tapped);
    }
    SUBCASE("identical triggers are interchangeable: two Ball Lightnings raise no order prompt")
    {
        GameState s = BaseEh();
        s.deck_has_endstep_self_sac = true;
        PutEh(s, "Ball Lightning", 34);
        PutEh(s, "Ball Lightning", 35);
        CheckDefaultsMatch(s, 0);
    }
    SUBCASE("Hellspark Elemental unearthed: its unearth exile and its own sacrifice are ordered; both end in exile")
    {
        GameState s = BaseEh();
        s.deck_has_endstep_self_sac = true;
        PutEh(s, "Hellspark Elemental", 36).unearthed = true;
        CheckDefaultsMatch(s, 1);
        GameState sac_first = s;
        HumanSeat seat;
        seat.order_pick = [](const std::vector<std::string>&) { return 1; };   // its own sacrifice first
        RunEndStep(sac_first, &seat);
        CHECK(seat.order_prompts == 1);
        CHECK(InZoneEh(sac_first.exile, 36));
        CHECK_FALSE(InZoneEh(sac_first.players[0].graveyard, 36));
    }
}

// ---- The order changes the board --------------------------------------------------------------------------------

TEST_CASE("Human end step: Sire of Insanity and an end-step blink of Wall of Omens -- the order decides the hand")
{
    EnsureCardsEh();
    GameState s = BaseEh();
    s.deck_has_demon_triggers = true;
    s.deck_has_endstep_blink  = true;
    PutEh(s, "Sire of Insanity", 40);
    PutEh(s, "Teleportation Circle", 41);
    PutEh(s, "Wall of Omens", 42);
    CheckDefaultsMatch(s, -1);   // every default = the autonomous end step
    // The AI's order: the blink (the Wall draws), then Sire discards the hand.
    {
        GameState h = s;
        HumanSeat seat;
        seat.flicker_pick = AimAt(42);
        RunEndStep(h, &seat);
        REQUIRE(seat.order_menus.size() == 1);
        CHECK(seat.order_menus[0].size() == 2);
        CHECK(h.players[0].hand.empty());
    }
    // A person resolves Sire first: the Wall's draw stays in hand.
    GameState h = s;
    HumanSeat seat;
    seat.flicker_pick = AimAt(42);
    seat.order_pick = [](const std::vector<std::string>& names) { return IndexOfName(names, "Sire of Insanity"); };
    RunEndStep(h, &seat);
    REQUIRE(seat.order_menus.size() == 1);
    CHECK(h.players[0].hand.size() == 1);
    CHECK(FindEh(h, 42) != nullptr);
}

// ---- The intervening-if, again on resolution (CR 603.4) ---------------------------------------------------------

TEST_CASE("Human end step: Pyrohemia's 'if no creatures' is checked again when it resolves")
{
    EnsureCardsEh();
    GameState s = BaseEh();
    PutEh(s, "Pyrohemia", 50);
    s.exiled_until_end_step.push_back(GameState::EndStepReturn{ CardEh("Llanowar Elves", 51), 0, 0, false });
    // The AI's order: Pyrohemia first (no creature yet) -- sacrificed; then the Elves return.
    CheckDefaultsMatch(s, 1);
    // Venser's return first: a creature is on the battlefield when Pyrohemia resolves -> it does nothing.
    GameState h = s;
    HumanSeat seat;
    seat.order_pick = [](const std::vector<std::string>& names) { return IndexOfName(names, "Llanowar Elves"); };
    RunEndStep(h, &seat);
    CHECK(FindEh(h, 50) != nullptr);
    CHECK(FindEh(h, 51) != nullptr);
    // And a trigger whose condition fails as the step begins never exists: Ocelot Pride without life gained adds no
    // item, so Ball Lightning's lone sacrifice raises no prompt.
    GameState o = BaseEh();
    o.deck_has_endstep_self_sac = true;
    PutEh(o, "Ocelot Pride", 52);
    PutEh(o, "Ball Lightning", 53);
    CheckDefaultsMatch(o, 0);
}

// ---- A target that left and came back is a new object (CR 400.7 / 608.2b) -------------------------------------

TEST_CASE("Human end step: Reaper's target blinked first is a new object -- the destroy does nothing")
{
    EnsureCardsEh();
    GameState s = BaseEh();
    s.deck_has_demon_triggers = true;
    s.deck_has_endstep_blink  = true;
    s.creature_died_this_turn = true;
    PutEh(s, "Reaper from the Abyss", 60);
    PutEh(s, "Teleportation Circle", 61);
    PutEh(s, "Wall of Omens", 62);
    HumanSeat aim;   // Reaper's one legal target is the Wall (Reaper is a Demon); the Circle aims at the Wall too
    aim.flicker_pick = AimAt(62);
    SUBCASE("blink first (the AI's order): the Wall returns as a new object, Reaper's destroy does nothing")
    {
        GameState h = s;
        RunEndStep(h, &aim);
        CHECK(aim.order_prompts == 1);
        CHECK(FindEh(h, 62) != nullptr);
        CHECK(h.players[0].hand.size() == 1);   // the blinked Wall drew
    }
    SUBCASE("Reaper first: the Wall is destroyed and the blink then has no target")
    {
        GameState h = s;
        aim.order_pick = [](const std::vector<std::string>& names) { return IndexOfName(names, "Reaper from the Abyss"); };
        RunEndStep(h, &aim);
        CHECK(FindEh(h, 62) == nullptr);
        CHECK(InZoneEh(h.players[0].graveyard, 62));
        CHECK(h.players[0].hand.empty());
    }
}

// ---- The intervening-if as the step BEGINS, in the autonomous end step and its rollout twin (CR 603.4) ------------
// "At the beginning of the end step, if <condition>, ..." triggers only if the condition holds as the step begins; it
// is checked again on resolution. The fixed resolver used to test each condition at its own position in the sequence,
// so an earlier trigger's creature leaving / life gained / token maker entering changed whether it triggered
// (SnapshotEndStepIfTriggers, SpellEffects.h). Each case runs the executor (GameEngine::EndStepBody), the rollout
// (TurnSolver::SimulateEndAndStartNextTurn) and the human end step with every default.

namespace
{
// Runs `check` on the executor's, the human's (defaults) and the rollout's end state.
void EachWorld(const GameState& start, const std::function<void(const GameState&, const char*)>& check)
{
    GameState a = start;
    RunEndStep(a, nullptr);
    check(a, "executor");
    GameState h = start;
    HumanSeat seat;
    RunEndStep(h, &seat);
    check(h, "human (defaults)");
    GameState r = start;
    TurnSolver::SimulateEndAndStartNextTurnForTest(r);
    check(r, "rollout");
}
bool OnBf(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [number](const Permanent& p) { return p.card.m_number == number; });
}
int CatsEh(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.is_token && p.card.IsCreature()) { ++n; } }
    return n;
}
}   // namespace

TEST_CASE("End step: Pyrohemia's 'if no creatures' is read as the step begins -- a creature leaving earlier keeps it")
{
    EnsureCardsEh();
    SUBCASE("Ball Lightning's own end-step sacrifice resolves first: a creature was there as the step began")
    {
        GameState s = BaseEh();
        s.deck_has_endstep_self_sac = true;
        PutEh(s, "Pyrohemia", 60);
        PutEh(s, "Ball Lightning", 61);
        EachWorld(s, [](const GameState& e, const char* w)
        {
            INFO(std::string(w));
            CHECK(InZoneEh(e.players[0].graveyard, 61));    // the Lightning is gone...
            CHECK(OnBf(e, 60));   // ...but Pyrohemia never triggered
        });
    }
    SUBCASE("a delayed sacrifice (Soulstoke's put) and a token copy's exile, the same")
    {
        GameState s = BaseEh();
        PutEh(s, "Pyrohemia", 62);
        PutEh(s, "Ball Lightning", 63).sac_at_end_step = true;
        Permanent& t = PutEh(s, "Llanowar Elves", 64);
        t.is_token = true; t.exile_at_end = true;
        EachWorld(s, [](const GameState& e, const char* w)
        {
            INFO(std::string(w));
            CHECK(!OnBf(e, 63));
            CHECK(!OnBf(e, 64));
            CHECK(OnBf(e, 62));
        });
    }
    SUBCASE("no creature as the step began and none on resolution: sacrificed (unchanged)")
    {
        GameState s = BaseEh();
        PutEh(s, "Pyrohemia", 65);
        EachWorld(s, [](const GameState& e, const char* w)
        {
            INFO(std::string(w));
            CHECK(InZoneEh(e.players[0].graveyard, 65));
        });
    }
}

TEST_CASE("End step: the intervening-if snapshot and its re-check on resolution, both directions (CR 603.4)")
{
    EnsureCardsEh();
    SUBCASE("Pyrohemia: no creature at the snapshot, one entered before resolution -> the re-check keeps it")
    {
        GameState s = BaseEh();
        PutEh(s, "Pyrohemia", 70);
        const EndStepIfSnapshot snap = SnapshotEndStepIfTriggers(s);
        REQUIRE(snap.no_creature.size() == 1);
        PutEh(s, "Llanowar Elves", 71);   // an earlier trigger's creature
        PerformEndStepNoCreatureSacrifice(s, snap);
        CHECK(FindEh(s, 70) != nullptr);
    }
    SUBCASE("Pyrohemia: a creature at the snapshot, gone before resolution -> no trigger, kept")
    {
        GameState s = BaseEh();
        PutEh(s, "Pyrohemia", 72);
        PutEh(s, "Llanowar Elves", 73);
        const EndStepIfSnapshot snap = SnapshotEndStepIfTriggers(s);
        CHECK(snap.no_creature.empty());
        s.battlefield.pop_back();          // an earlier trigger removed it
        PerformEndStepNoCreatureSacrifice(s, snap);
        CHECK(FindEh(s, 72) != nullptr);
        PerformEndStepNoCreatureSacrifice(s);   // a fresh snapshot (a later end step) would trigger
        CHECK(FindEh(s, 72) == nullptr);
    }
    SUBCASE("Ocelot Pride: no life gained at the snapshot, gained before resolution -> no trigger, no Cat")
    {
        GameState s = BaseEh();
        PutEh(s, "Ocelot Pride", 74);
        const EndStepIfSnapshot snap = SnapshotEndStepIfTriggers(s);
        CHECK(snap.tokens.empty());
        s.players[0].life_gained_this_turn = 1;
        PerformEndStepLifegainTokens(s, snap);
        CHECK(CatsEh(s) == 0);
    }
    SUBCASE("Ocelot Pride: a token maker that entered after the snapshot has no trigger this step")
    {
        GameState s = BaseEh();
        s.players[0].life_gained_this_turn = 1;
        PutEh(s, "Ocelot Pride", 75);
        const EndStepIfSnapshot snap = SnapshotEndStepIfTriggers(s);
        REQUIRE(snap.tokens.size() == 1);
        PutEh(s, "Ocelot Pride", 76);      // e.g. returned by an earlier trigger: a new object
        PerformEndStepLifegainTokens(s, snap);
        CHECK(CatsEh(s) == 1);
    }
}

TEST_CASE("End step: Ocelot Pride's trigger exists as the step begins and resolves even if the Pride left first")
{
    EnsureCardsEh();
    // Life gained this turn; the Pride itself is sacrificed by an earlier delayed trigger (put onto the battlefield
    // this turn by a Soulstoke-style effect). Its trigger was put on the stack as the step began and resolves on its
    // own (CR 113.7a): the Cat is made. The old fixed sweep scanned the board at its own position and made none.
    GameState s = BaseEh();
    s.players[0].life_gained_this_turn = 1;
    PutEh(s, "Ocelot Pride", 80).sac_at_end_step = true;
    EachWorld(s, [](const GameState& e, const char* w)
    {
        INFO(std::string(w));
        CHECK(InZoneEh(e.players[0].graveyard, 80));
        CHECK(CatsEh(e) == 1);
    });
}

TEST_CASE("End step: life an earlier trigger gains does not arm Ocelot Pride (Athreos returns a coin creature)")
{
    EnsureCardsEh();
    // No life gained as the step begins. The delayed sacrifice kills a coin-marked Elves; Athreos returns it; Soul
    // Warden gains 1 as it enters. Ocelot Pride's "if you gained life this turn" was false as the step began, so it
    // never triggered (the old fixed sweep read the counter at its own position and made a Cat).
    GameState s = BaseEh();
    PutEh(s, "Athreos, Shroud-Veiled", 85);
    PutEh(s, "Soul Warden", 86);
    PutEh(s, "Ocelot Pride", 87);
    Permanent& elves = PutEh(s, "Llanowar Elves", 88);
    elves.sac_at_end_step = true;
    PutAthreosCoinOn(s, elves);
    EachWorld(s, [](const GameState& e, const char* w)
    {
        INFO(std::string(w));
        // The return did gain life (the fixture is live); the rollout has crossed into the next turn, which resets it.
        if (std::string(w) != "rollout") { CHECK(e.players[0].life_gained_this_turn >= 1); }
        CHECK(OnBf(e, 88));                                // the Elves came back
        CHECK(CatsEh(e) == 0);
    });
}
