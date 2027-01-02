// Flicker rules fixes (docs/design/analysis-Flicker.md, "Approved deferrals" -- the USER rejected deferring these,
// 2026-12-20: "ignoring how the rules are meant to function is pretty much guaranteed to bite us sooner or later").
//
//   12a  a blinked permanent returns as a NEW OBJECT (CR 400.7): an Aura on it goes to the graveyard (CR 303.4d /
//        704.5m), an Equipment on it stays on the battlefield unattached (CR 704.5n), a soulbond pair breaks
//        (CR 702.95e), an Athreos coin mark does not survive; a blinked AURA is a hard stop (CR 303.4f host choice).
//   12b  Extraplanar Lens's imprint is an exile from the battlefield: exile watchers (Soulherder), Athreos, LTBs,
//        attachments.
//   12c  the saved game log records the END step (a log-only phase: the play digest does not move).
//   13   a human chooses every end-step blink target as the triggers go on the stack (CR 603.3d), before any resolves.
//   10/15 a human orders the end-step triggers (CR 603.3b): Venser's delayed returns and the blinks.
//   19   Venser exiling a coin-marked creature runs Athreos's exile rule (and every other exile route does too).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameLogger.h"
#include "core/EndStepHuman.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"
#include "name_only.h"

#include <algorithm>
#include <stdexcept>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace
{

void EnsureCardsFr()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefFr(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardFr(const std::string& name, int number)
{
    Card c     = DefFr(name).card;
    c.m_number = number;
    c.RehashName();
    return c;
}

int PutFr(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = CardFr(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

Permanent* FindFr(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int PlusCountersFr(const Permanent& p)
{
    int n = 0;
    for (const Counter& c : p.counters) { if (c.type == Counter::Type::PlusOnePlusOne) { n += c.count; } }
    return n;
}

bool InZone(const std::vector<Card>& z, int number)
{
    return std::any_of(z.begin(), z.end(), [number](const Card& c) { return c.m_number == number; });
}

GameState BaseState()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardFr("Forest", 900 + k)); }
    return s;
}

}   // namespace

// ---- 12a -------------------------------------------------------------------------------------------------------

TEST_CASE("Flicker 12a: a blinked creature's Aura goes to the graveyard, its Equipment stays unattached")
{
    EnsureCardsFr();
    GameState s = BaseState();
    PutFr(s, "Birds of Paradise", 10);
    FindFr(s, 10)->counters.Add(Counter{Counter::Type::PlusOnePlusOne, 2});
    FindFr(s, 10)->damage = 1;
    PutFr(s, "Ethereal Armor", 11);
    FindFr(s, 11)->aura_attached_to = 10;
    PutFr(s, "Bonesplitter", 12);
    FindFr(s, 12)->equipped_to = 10;

    ApplyBlink(s, 0, -1, 10, /*returns_tapped=*/false);

    Permanent* bird = FindFr(s, 10);
    REQUIRE(bird != nullptr);
    CHECK(bird->counters.empty());                     // a new object: no counters
    CHECK(bird->damage == 0);
    CHECK(bird->entered_this_turn);
    CHECK(FindFr(s, 11) == nullptr);                   // the Aura: graveyard (CR 704.5m)
    CHECK(InZone(s.players[0].graveyard, 11));
    REQUIRE(FindFr(s, 12) != nullptr);                 // the Equipment: battlefield, unattached (CR 704.5n)
    CHECK(FindFr(s, 12)->equipped_to == 0);
}

TEST_CASE("Flicker 12a: a soulbond pair and an Athreos coin mark do not survive a blink")
{
    EnsureCardsFr();
    GameState s = BaseState();
    PutFr(s, "Silverblade Paladin", 20);
    PutFr(s, "Birds of Paradise", 21);
    FindFr(s, 20)->paired_with = 21;
    FindFr(s, 21)->counters.Add(Counter{Counter::Type::Coin, 1});
    s.athreos_coin_ids.push_back(21);

    {
        // The returned Birds is a new object the Paladin's soulbond Trigger B may pair afresh (CR 702.95); decline
        // that fresh pairing so what is left shows whether the OLD link survived.
        PlanSoulbondDeclineScope decline(true);
        ApplyBlink(s, 0, -1, 21, false);
    }

    REQUIRE(FindFr(s, 21) != nullptr);                 // the blink's own return (no Athreos on the board)
    CHECK(FindFr(s, 20)->paired_with == 0);
    CHECK(s.athreos_coin_ids.empty());
    CHECK(FindFr(s, 21)->counters.empty());
}

namespace
{
// Forest 60 (tapped, carries Wild Growth 70), Forest 61 (untapped), Island 62 (untapped), Felidar Guardian 30.
GameState AuraBoardFr(const char* aura)
{
    GameState s = BaseState();
    PutFr(s, "Forest", 60);
    FindFr(s, 60)->tapped = true;
    PutFr(s, "Forest", 61);
    PutFr(s, "Island", 62);
    PutFr(s, aura, 70);
    FindFr(s, 70)->aura_attached_to = 60;
    return s;
}
int EnterFelidarFr(GameState& s, int kx)
{
    const int slot = PutFr(s, "Felidar Guardian", 30);
    FireOwnEtbTriggers(s, 0, slot, std::string(), kx);
    return slot;
}
}   // namespace

TEST_CASE("Blinked Aura: it returns attached to the searched host, every legal host reachable (CR 303.4f)")
{
    EnsureCardsFr();
    std::set<int> hosts;
    for (int r = 0; r < 6; ++r)
    {
        GameState s = AuraBoardFr("Wild Growth");
        EnterFelidarFr(s, 70 + kBlinkedAuraRankStride * r);
        REQUIRE(FindFr(s, 70) != nullptr);
        CHECK(FindFr(s, 70)->entered_this_turn);
        hosts.insert(FindFr(s, 70)->aura_attached_to);
        if (r == 0) { CHECK(FindFr(s, 70)->aura_attached_to != 60); }   // the front is an untapped land
    }
    CHECK(hosts == std::set<int>{ 60, 61, 62 });
}

TEST_CASE("Blinked Aura: Utopia Sprawl returns on a Forest only, with every colour reachable")
{
    EnsureCardsFr();
    std::set<std::pair<int, int>> got;
    for (int r = 0; r < 12; ++r)
    {
        GameState s = AuraBoardFr("Utopia Sprawl");
        FindFr(s, 70)->chosen_color = static_cast<int8_t>(Color::Green);
        EnterFelidarFr(s, 70 + kBlinkedAuraRankStride * r);
        REQUIRE(FindFr(s, 70) != nullptr);
        got.insert({ FindFr(s, 70)->aura_attached_to, static_cast<int>(FindFr(s, 70)->chosen_color) });
    }
    CHECK(got.size() == 10u);   // two Forests x five colours, never the Island
    for (const auto& g : got) { CHECK(g.first != 62); CHECK(g.second >= 0); CHECK(g.second < 5); }
}

TEST_CASE("Blinked Aura: with no legal host it stays in exile")
{
    EnsureCardsFr();
    GameState s = BaseState();
    PutFr(s, "Utopia Sprawl", 70);
    PutFr(s, "Island", 62);
    ApplyBlink(s, 0, -1, 70, false, /*permanents_ok=*/true);
    CHECK(FindFr(s, 70) == nullptr);
    CHECK(InZone(s.exile, 70));
    CHECK_FALSE(InZone(s.players[0].graveyard, 70));
}

TEST_CASE("Blinked Aura: Venser's delayed return searches the host at the end step, wide choices included")
{
    EnsureCardsFr();
    // Every rank 0..n-1 of a choice wider than one ETB digit is reached exactly once by the digits the probe reports.
    for (int n = 1; n <= 40; ++n)
    {
        std::set<int> ranks;
        std::function<void(std::vector<int>)> walk = [&](std::vector<int> digits)
        {
            GameState s = BaseState();
            EndStepChoiceCtx ctx;
            ctx.pin = 0;
            for (std::size_t e = 0; e < digits.size(); ++e)
            { ctx.pin |= std::int64_t{ digits[e] } << EndStepPinShift(kEndStepPinSlots - 1 - static_cast<int>(e)); }
            EndStepBlinkProbe probe;
            EndStepChoiceCtx* const pc = t_endstep_choice_ctx;
            EndStepBlinkProbe* const pp = t_endstep_blink_probe;
            t_endstep_choice_ctx = &ctx;
            t_endstep_blink_probe = &probe;
            const int r = EndStepWideChoiceRank(s, n);
            t_endstep_choice_ctx = pc;
            t_endstep_blink_probe = pp;
            if (static_cast<int>(digits.size()) == ctx.etb_next) { CHECK(ranks.insert(r).second); return; }
            const int width = probe.size[kEndStepPinSlots - 1 - static_cast<int>(digits.size())];
            for (int d = 0; d < width; ++d) { std::vector<int> x = digits; x.push_back(d); walk(x); }
        };
        walk({});
        CHECK(static_cast<int>(ranks.size()) == n);
        CHECK(*ranks.rbegin() == n - 1);
    }

    std::set<int> hosts;
    for (int d = 0; d < 3; ++d)
    {
        GameState s = AuraBoardFr("Wild Growth");
        REQUIRE(ExileOwnPermanentUntilEndStep(s, 0, 70, "Venser, the Sojourner"));
        CHECK(FindFr(s, 70) == nullptr);
        s.scripted_endstep_blink = std::int64_t{ d } << EndStepPinShift(kEndStepPinSlots - 1);
        PerformEndStepBlinks(s, SnapshotEndStepBlinks(s));
        REQUIRE(FindFr(s, 70) != nullptr);
        hosts.insert(FindFr(s, 70)->aura_attached_to);
    }
    CHECK(hosts == std::set<int>{ 60, 61, 62 });
}

TEST_CASE("Blinked Aura: a deck holding a permanent blinker and an Aura is accepted, and the end-step choice is armed")
{
    EnsureCardsFr();
    Decklist own;
    own.mainboard.push_back(CardFr("Venser, the Sojourner", 1));
    own.mainboard.push_back(CardFr("Wild Growth", 2));
    GameState s;
    GoldFishRunner::StampDeckTraits(s, own);
    CHECK(s.deck_has_endstep_blink);
}

TEST_CASE("Flicker 12a: a bounced coin-marked creature loses its mark and its soulbond partner")
{
    EnsureCardsFr();
    GameState s = BaseState();
    PutFr(s, "Silverblade Paladin", 40);
    const int bi = PutFr(s, "Birds of Paradise", 41);
    FindFr(s, 40)->paired_with = 41;
    s.athreos_coin_ids.push_back(41);
    ReturnPermanentToOwnersHand(s, bi, "");
    CHECK(s.athreos_coin_ids.empty());
    CHECK(FindFr(s, 40)->paired_with == 0);
    CHECK(InZone(s.players[0].hand, 41));
}

// ---- 19 --------------------------------------------------------------------------------------------------------

TEST_CASE("Flicker 19: Venser exiling a coin-marked creature runs Athreos's exile rule (it returns at once)")
{
    EnsureCardsFr();
    GameState s = BaseState();
    PutFr(s, "Athreos, Shroud-Veiled", 50);
    PutFr(s, "Birds of Paradise", 51);
    FindFr(s, 51)->counters.Add(Counter{Counter::Type::Coin, 1});
    s.athreos_coin_ids.push_back(51);

    REQUIRE(ExileOwnPermanentUntilEndStep(s, 0, 51, "Venser, the Sojourner"));

    CHECK(s.exiled_until_end_step.empty());           // Athreos took the card out of exile
    REQUIRE(FindFr(s, 51) != nullptr);                 // back on the battlefield now, a new object
    CHECK(FindFr(s, 51)->counters.empty());
    CHECK(s.athreos_coin_ids.empty());
    PerformEndStepVenserReturns(s);                    // nothing left to return
    CHECK(std::count_if(s.battlefield.begin(), s.battlefield.end(),
                        [](const Permanent& p) { return p.card.m_number == 51; }) == 1);
}

TEST_CASE("Flicker 19: without Athreos, Venser's exile still clears the mark; the card waits for the end step")
{
    EnsureCardsFr();
    GameState s = BaseState();
    PutFr(s, "Birds of Paradise", 52);
    s.athreos_coin_ids.push_back(52);
    REQUIRE(ExileOwnPermanentUntilEndStep(s, 0, 52, "Venser, the Sojourner"));
    CHECK(s.athreos_coin_ids.empty());
    CHECK(s.exiled_until_end_step.size() == 1);
    CHECK(FindFr(s, 52) == nullptr);
}

TEST_CASE("Flicker residual: a coin mark never survives a trip through a library (CR 400.7)")
{
    EnsureCardsFr();
    // (a) The library replacement itself (Progenitus: "shuffle it into its owner's library instead") ends the mark.
    {
        GameState s = BaseState();
        PutFr(s, "Athreos, Shroud-Veiled", 60);
        const Card prog = CardFr("Progenitus", 61);
        s.athreos_coin_ids.push_back(61);
        REQUIRE(MaybeReplaceGraveyardWithLibraryShuffle(s, 0, prog));
        CHECK(s.athreos_coin_ids.empty());
        CHECK(std::any_of(s.players[0].library.begin(), s.players[0].library.end(),
                          [](const Card& c) { return c.m_number == 61; }));
    }
    // (b) The backstop: whatever route took a marked card off the battlefield without clearing its mark, the object
    // that ENTERS later with that card number is new -- it carries no mark, so its death returns nothing.
    {
        GameState s = BaseState();
        PutFr(s, "Athreos, Shroud-Veiled", 62);
        const Card bird = CardFr("Birds of Paradise", 63);
        s.athreos_coin_ids.push_back(63);                 // a stale mark: the card is not on the battlefield
        const int idx = PutCardOntoBattlefield(s, 0, bird, "test put");
        REQUIRE(idx >= 0);
        CHECK(s.athreos_coin_ids.empty());
        Permanent dead = s.battlefield[static_cast<std::size_t>(idx)];
        s.battlefield.erase(s.battlefield.begin() + idx);
        s.players[0].graveyard.push_back(dead.card);
        ResolveAthreosDeath(s, dead.card, /*dead_was_token=*/false);
        CHECK(InZone(s.players[0].graveyard, 63));         // no coin counter: it stays dead
        CHECK(FindFr(s, 63) == nullptr);
    }
}

// ---- 23a -------------------------------------------------------------------------------------------------------

// The cast-trigger tuple axis (Aether Channeler's per-instance mode) used to clone only plans no other axis had
// varied, "one axis at a time": a Karoo bounce variant (bounce_choice >= 1) kept the provider's front mode (draw),
// so "return the OTHER land AND make the Bird" was never a candidate. The tuple block now runs after every axis
// and crosses them all (bp_choice rank variants excepted: the deferred breakpoint wave crosses those).
TEST_CASE("Flicker 23a: a Karoo bounce variant carries the Channeler's mode tuple (the cross product)")
{
    EnsureCardsFr();
    GameState s = BaseState();
    s.on_the_play                  = true;
    s.players[0].life              = 20;
    s.players[1].life              = 20;
    s.deck_has_cast_target_trigger = true;
    PutFr(s, "Island", 10);
    PutFr(s, "Island", 11);
    PutFr(s, "Plains", 12);
    s.players[0].hand.push_back(NameOnly("Aether Channeler", 20));
    s.players[0].hand.push_back(NameOnly("Azorius Chancery", 21));
    s.players[0].hand.push_back(NameOnly("Forest", 22));   // a land in hand: the tapped lands do not fold by replay
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
    int bounce_front_tuple = 0, bounce_variant = 0, bounce_variant_tuple = 0;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.land_to_play != "Azorius Chancery") { continue; }
        bool channeler = false;
        for (const Action& a : p.actions) { channeler = channeler || a.card_name.str() == "Aether Channeler"; }
        if (!channeler) { continue; }
        if (p.bounce_choice < 1 && p.cast_trigger_target_choice >= 0) { ++bounce_front_tuple; }
        if (p.bounce_choice >= 1 && p.cast_trigger_target_choice < 0) { ++bounce_variant; }
        if (p.bounce_choice >= 1 && p.cast_trigger_target_choice >= 0) { ++bounce_variant_tuple; }
    }
    CHECK(bounce_front_tuple >= 1);     // the front bounce with the Bird (always findable)
    REQUIRE(bounce_variant >= 1);       // the bounce axis is live on this board (else the test proves nothing)
    CHECK(bounce_variant_tuple >= 1);   // the OTHER bounce with the Bird: unfindable before the cross product
}

// ---- 12b -------------------------------------------------------------------------------------------------------

TEST_CASE("Flicker 12b: Extraplanar Lens imprinting an animated land is an exile from the battlefield")
{
    EnsureCardsFr();
    GameState s = BaseState();
    PutFr(s, "Soulherder", 60);
    PutFr(s, "Mutavault", 61);
    FindFr(s, 61)->is_animated = true;                 // a 2/2 creature land
    PutFr(s, "Wild Growth", 62);
    FindFr(s, 62)->aura_attached_to = 61;
    const int lens = PutFr(s, "Extraplanar Lens", 63);
    s.battlefield[static_cast<std::size_t>(lens)].entered_this_turn = true;

    FireOwnEtbTriggers(s, 0, lens, std::string(), /*etb_kx=*/61);

    CHECK(FindFr(s, 61) == nullptr);
    CHECK(InZone(s.exile, 61));
    CHECK(FindFr(s, 63)->lens_imprinted_land.str() == "Mutavault");
    CHECK(PlusCountersFr(*FindFr(s, 60)) == 1);   // Soulherder saw the exile
    CHECK(FindFr(s, 62) == nullptr);                   // Wild Growth: graveyard
    CHECK(InZone(s.players[0].graveyard, 62));
    CHECK(s.permanent_left_under_control_this_turn);
}

// ---- 12c -------------------------------------------------------------------------------------------------------

TEST_CASE("Flicker 12c: a log-only END phase records actions without moving the play digest")
{
    GameLogger a, b;
    a.StartGame("r", 0, "d", 1, {});
    b.StartGame("r", 0, "d", 1, {});
    b.StartLogOnlyPhase(3, "END", 0);
    b.LogAbility(7, "Soulherder", "exile and return Wall of Omens");   // fold_digest default true: suppressed
    b.LogDraw(12, "Forest");
    b.LogDrawLine(12, "Forest");    // GameEngine::EndStep's library->hand scan: already on a DRAW line, not repeated
    b.LogDrawLine(13, "Island");    // a draw no LogDraw recorded (a blinked Wall's enter draw)
    CHECK(b.PhaseHasActions());
    b.CommitPhase(20, 20, {}, {});
    CHECK(a.Digest() == b.Digest());
    const std::vector<std::string> lines = b.ActionLines();
    REQUIRE(lines.size() == 3);
    CHECK(lines[2].find("DRAW Island") != std::string::npos);
    CHECK(lines[0].find("T3 END ABILITY Soulherder") == 0);
    // An empty log-only phase is dropped (no entry); the next phase folds normally.
    b.StartLogOnlyPhase(3, "END", 0);
    b.DropPhase();
    CHECK_FALSE(b.InPhase());
    a.StartPhase(4, "MAIN_1"); b.StartPhase(4, "MAIN_1");
    CHECK(a.Digest() == b.Digest());
}

// ---- 13 + 10/15: human end-step targets up front, then the order ---------------------------------------------

TEST_CASE("Flicker 13/10/15: a human picks every end-step target before any trigger resolves, then orders them")
{
    EnsureCardsFr();
    GameState s = BaseState();
    s.deck_has_endstep_blink = true;
    PutFr(s, "Teleportation Circle", 70);
    PutFr(s, "Teleportation Circle", 71);
    PutFr(s, "Wall of Omens", 72);
    PutFr(s, "Wall of Blossoms", 73);
    s.exiled_until_end_step.push_back(GameState::EndStepReturn{ CardFr("Birds of Paradise", 74), 0, 0, false });
    const EndStepBlinkSnapshot snap = SnapshotEndStepBlinks(s);
    REQUIRE(snap.src.size() == 2);

    std::vector<std::size_t> hand_at_ask;
    std::vector<bool>        birds_back_at_ask;
    int asked = 0;
    BounceChooser flick = [&](const GameState& st, int, const std::string&, const std::vector<int>& legal, int)
    {
        hand_at_ask.push_back(st.players[0].hand.size());
        birds_back_at_ask.push_back(std::any_of(st.battlefield.begin(), st.battlefield.end(),
                                                [](const Permanent& p) { return p.card.m_number == 74; }));
        const int want = asked++ == 0 ? 72 : 73;       // first Circle -> Wall of Omens, second -> Wall of Blossoms
        for (std::size_t i = 0; i < legal.size(); ++i)
        { if (st.battlefield[static_cast<std::size_t>(legal[i])].card.m_number == want) { return static_cast<int>(i); } }
        return -1;
    };
    // The order: the SECOND Circle's blink first, then Venser's return, then the first Circle's blink.
    std::vector<std::vector<std::string>> order_menus;
    DigChooser order = [&](const GameState&, int, const std::string& src, const std::vector<Card>& ex,
                           const std::vector<int>&, int) -> int
    {
        REQUIRE(src.find(kEndStepOrderPromptTag) != std::string::npos);
        std::vector<std::string> names;
        for (const Card& c : ex) { names.push_back(c.m_name.str()); }
        order_menus.push_back(names);
        if (order_menus.size() == 1) { return 2; }     // [return Birds, Circle#70, Circle#71] -> Circle#71
        return 0;                                      // then the Venser return
    };
    std::vector<PlayEvent> events;
    auto* pf = g_play_flicker_chooser; auto* pd = g_play_dig_chooser; auto* pe = g_play_event_sink;
    g_play_flicker_chooser = &flick; g_play_dig_chooser = &order; g_play_event_sink = &events;
    PerformEndStepHuman(s, std::vector<int>{}, snap, 0, SnapshotEndStepIfTriggers(s), nullptr);   // the human end step (GameEngine routes it)
    g_play_flicker_chooser = pf; g_play_dig_chooser = pd; g_play_event_sink = pe;

    REQUIRE(hand_at_ask.size() == 2);
    CHECK(hand_at_ask[0] == 0);                        // no draw had resolved when either target was chosen
    CHECK(hand_at_ask[1] == 0);
    CHECK_FALSE(birds_back_at_ask[0]);                 // ...nor had Venser's return
    CHECK_FALSE(birds_back_at_ask[1]);
    REQUIRE(order_menus.size() == 2);                  // asked until one is left
    CHECK(order_menus[0].size() == 3);
    CHECK(order_menus[1].size() == 2);
    CHECK(s.players[0].hand.size() == 2);              // both walls drew
    CHECK(FindFr(s, 74) != nullptr);                   // the Birds returned
    std::vector<std::string> seq;
    for (const PlayEvent& e : events)
    {
        if (e.text.find("trigger order") != std::string::npos) { continue; }   // the order summary line
        if (e.text.find("exile and return") != std::string::npos || e.text.find("returns Birds") != std::string::npos)
        { seq.push_back(e.text); }
    }
    REQUIRE(seq.size() == 3);
    CHECK(seq[0].find("Wall of Blossoms") != std::string::npos);
    CHECK(seq[1].find("Birds of Paradise") != std::string::npos);
    CHECK(seq[2].find("Wall of Omens") != std::string::npos);
}

TEST_CASE("Flicker 13: two triggers on one target -- the second fizzles (the object is new, CR 400.7 / 608.2b)")
{
    EnsureCardsFr();
    GameState s = BaseState();
    s.deck_has_endstep_blink = true;
    PutFr(s, "Teleportation Circle", 80);
    PutFr(s, "Teleportation Circle", 81);
    PutFr(s, "Wall of Omens", 82);
    const EndStepBlinkSnapshot snap = SnapshotEndStepBlinks(s);
    BounceChooser flick = [&](const GameState& st, int, const std::string&, const std::vector<int>& legal, int)
    {
        for (std::size_t i = 0; i < legal.size(); ++i)
        { if (st.battlefield[static_cast<std::size_t>(legal[i])].card.m_number == 82) { return static_cast<int>(i); } }
        return -1;
    };
    auto* pf = g_play_flicker_chooser; auto* pd = g_play_dig_chooser;
    g_play_flicker_chooser = &flick; g_play_dig_chooser = nullptr;
    PerformEndStepHuman(s, std::vector<int>{}, snap, 0, SnapshotEndStepIfTriggers(s), nullptr);   // the human end step (GameEngine routes it)
    g_play_flicker_chooser = pf; g_play_dig_chooser = pd;
    CHECK(s.players[0].hand.size() == 1);              // one draw, not two
}

TEST_CASE("Flicker situational blink: a colour-missing hand still needs a draw wall")
{
    EnsureCardsFr();
    static const FlickerProvider provider;
    const std::int8_t old = heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK];
    heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK] = 1;
    GameState s = BaseState();
    s.m_provider = &provider;
    PutFr(s, "Forest", 70);
    PutFr(s, "Forest", 71);
    PutFr(s, "Wall of Omens", 72);
    s.players[0].hand.push_back(NameOnly("Aether Channeler", 80));
    s.players[0].hand.push_back(NameOnly("Plains", 81));
    std::vector<int> opts{72, DecisionProvider::kEndStepBlinkDeclineOption};
    provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
    CHECK(std::find(opts.begin(), opts.end(), 72) != opts.end());

    s.players[0].hand.back() = NameOnly("Island", 81);
    opts = {72, DecisionProvider::kEndStepBlinkDeclineOption};
    provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
    CHECK(opts == std::vector<int>{72});   // dropped as not needed, but the only target and drawback-free: blink it
    heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK] = old;
}

TEST_CASE("Flicker situational blink: Channeler draw remains useful beside Thragtusk")
{
    EnsureCardsFr();
    static const FlickerProvider provider;
    const std::int8_t old = heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK];
    heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK] = 1;
    GameState s = BaseState();
    s.m_provider = &provider;
    PutFr(s, "Thragtusk", 70);
    PutFr(s, "Aether Channeler", 71);
    std::vector<int> opts{70, 71, DecisionProvider::kEndStepBlinkDeclineOption};
    provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
    CHECK(std::find(opts.begin(), opts.end(), 71) != opts.end());
    heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK] = old;
}

TEST_CASE("Flicker situational blink: Slime advances a visible near lock before bounce")
{
    EnsureCardsFr();
    static const FlickerProvider provider;
    const std::int8_t old = heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK];
    heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK] = 1;
    GameState s = BaseState();
    s.m_provider = &provider;
    s.deck_has_free_turn = true;
    s.opponent_plays_lands = true;
    PutFr(s, "Acidic Slime", 70);
    PutFr(s, "Plains", 71, 1);
    PutFr(s, "Plains", 72, 1);
    PutFr(s, "Llanowar Elves", 73, 1);
    s.players[1].hand.push_back(NameOnly("Plains", 80));

    std::vector<int> opts{70, DecisionProvider::kEndStepBlinkDeclineOption};
    provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
    CHECK(opts == std::vector<int>{70});   // far from the lock, but the only target and its blink hits an opponent land

    s.players[0].hand.push_back(NameOnly("Reflector Mage", 81));
    opts = {70, DecisionProvider::kEndStepBlinkDeclineOption};
    provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
    CHECK(std::find(opts.begin(), opts.end(), 70) != opts.end());
    heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK] = old;
}

TEST_CASE("Flicker situational blink decline prune (USER 2026-12-28): decline only when no drawback-free target")
{
    EnsureCardsFr();
    static const FlickerProvider provider;
    const std::int8_t old = heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK];
    heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK] = 1;
    // Soulherder + Birds (seed 98017 gi 16): Birds is drawback-free, so decline is dropped.
    {
        GameState s = BaseState();
        s.m_provider = &provider;
        PutFr(s, "Forest", 60);
        PutFr(s, "Soulherder", 70);
        PutFr(s, "Birds of Paradise", 71);
        std::vector<int> opts{71, DecisionProvider::kEndStepBlinkDeclineOption};
        provider.EndStepBlinkOptions(s, 0, 70, opts, 0);
        CHECK(opts == std::vector<int>{71});
    }
    // Soulherder + a wall while no card is needed (a land and an affordable spell in hand): the wall is dropped as low
    // value, but it is the only drawback-free target, so it comes back (the fallback that replaced amendment (b)).
    {
        GameState s = BaseState();
        s.m_provider = &provider;
        PutFr(s, "Forest", 60);
        PutFr(s, "Forest", 61);
        PutFr(s, "Soulherder", 70);
        PutFr(s, "Wall of Omens", 72);
        s.players[0].hand.push_back(NameOnly("Plains", 81));
        s.players[0].hand.push_back(NameOnly("Wall of Blossoms", 82));
        std::vector<int> opts{72, DecisionProvider::kEndStepBlinkDeclineOption};
        provider.EndStepBlinkOptions(s, 0, 70, opts, 0);
        CHECK(opts == std::vector<int>{72});
    }
    // Without the watcher: the same (no drawback to blinking it).
    {
        GameState s = BaseState();
        s.m_provider = &provider;
        PutFr(s, "Forest", 60);
        PutFr(s, "Forest", 61);
        PutFr(s, "Wall of Omens", 72);
        s.players[0].hand.push_back(NameOnly("Plains", 81));
        s.players[0].hand.push_back(NameOnly("Wall of Blossoms", 82));
        std::vector<int> opts{72, DecisionProvider::kEndStepBlinkDeclineOption};
        provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
        CHECK(opts == std::vector<int>{72});
    }
    // Beside Thragtusk (always kept, first) the unneeded wall stays dropped, and decline is gone.
    {
        GameState s = BaseState();
        s.m_provider = &provider;
        PutFr(s, "Forest", 60);
        PutFr(s, "Forest", 61);
        PutFr(s, "Thragtusk", 70);
        PutFr(s, "Wall of Omens", 72);
        s.players[0].hand.push_back(NameOnly("Plains", 81));
        s.players[0].hand.push_back(NameOnly("Wall of Blossoms", 82));
        std::vector<int> opts{72, 70, DecisionProvider::kEndStepBlinkDeclineOption};
        provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
        CHECK(opts == std::vector<int>{70});
    }
    // Corner cases that KEEP decline: a token (exiled, it ceases to exist) and a creature with counters.
    {
        GameState s = BaseState();
        s.m_provider = &provider;
        PutFr(s, "Forest", 60);
        PutFr(s, "Birds of Paradise", 71);
        PutFr(s, "Wall of Omens", 72);
        FindFr(s, 71)->is_token = true;
        FindFr(s, 71)->def_absent = true;
        FindFr(s, 72)->counters.Add(Counter{Counter::Type::PlusOnePlusOne, 1});
        std::vector<int> opts{71, 72, DecisionProvider::kEndStepBlinkDeclineOption};
        provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
        CHECK(std::find(opts.begin(), opts.end(), DecisionProvider::kEndStepBlinkDeclineOption) != opts.end());
    }
    // A Slime whose mandatory enter would destroy one of OUR lands (no opponent target) keeps decline.
    {
        GameState s = BaseState();
        s.m_provider = &provider;
        PutFr(s, "Forest", 60);
        PutFr(s, "Acidic Slime", 70);
        std::vector<int> opts{70, DecisionProvider::kEndStepBlinkDeclineOption};
        provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
        CHECK(std::find(opts.begin(), opts.end(), DecisionProvider::kEndStepBlinkDeclineOption) != opts.end());
    }
    heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK] = old;
}

TEST_CASE("Flicker situational blink amendment (c): a battlefield Channeler is the lock's bounce follow-up")
{
    EnsureCardsFr();
    static const FlickerProvider provider;
    const std::int8_t old = heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK];
    heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK] = 1;
    GameState s = BaseState();
    s.m_provider = &provider;
    s.deck_has_free_turn = true;
    s.opponent_plays_lands = true;
    PutFr(s, "Acidic Slime", 70);
    PutFr(s, "Plains", 71, 1);
    PutFr(s, "Plains", 72, 1);
    PutFr(s, "Llanowar Elves", 73, 1);
    s.players[1].hand.push_back(NameOnly("Plains", 80));
    PutFr(s, "Thragtusk", 75);   // a drawback-free target the Slime's drop is measured beside
    std::vector<int> opts{70, 75, DecisionProvider::kEndStepBlinkDeclineOption};
    provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
    CHECK(opts == std::vector<int>{75});   // no follow-up: far from the lock, the Slime is dropped
    PutFr(s, "Aether Channeler", 74);   // on OUR battlefield: a later end-step blink bounces the last creature
    opts = {70, 75, DecisionProvider::kEndStepBlinkDeclineOption};
    provider.EndStepBlinkOptions(s, 0, 10, opts, 0);
    CHECK(opts == std::vector<int>{75, 70});
    heurarm::t_arm[heurarm::FLICKER_SITUATIONAL_BLINK] = old;
}

TEST_CASE("Flicker sweep 99101: Venser +2 may target a token we own; exiled, it ceases to exist (CR 111.2 / 111.7)")
{
    EnsureCardsFr();
    GameState s = BaseState();
    PutFr(s, "Birds of Paradise", 60);
    Permanent* tok = FindFr(s, 60);
    REQUIRE(tok != nullptr);
    tok->is_token = true;
    tok->def_absent = true;   // a Bird / Beast token: no CardDefinition (the case the predicate used to refuse)
    CHECK(VenserBlinkTargetLegal(s, 0, *tok));
    CHECK_FALSE(VenserBlinkTargetLegal(s, 1, *tok));   // not ours
    REQUIRE(VenserBlinkTargetIndex(s, 0, 60) >= 0);
    REQUIRE(ExileOwnPermanentUntilEndStep(s, 0, 60, "Venser, the Sojourner"));
    CHECK(FindFr(s, 60) == nullptr);
    CHECK(s.exiled_until_end_step.empty());           // nothing returns at the end step
}
