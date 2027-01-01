// DUEL DEVELOPMENT FORECAST: THE OPPONENT'S THREAT (duel forecast fix agent, 2026-12-27; logs/duel/duel-forecast.md).
// The development forecast (DuelChannel.h Forecast) plays the other side's next turns with a copy of that side's engine on
// one determinisation of its hidden zones; the side's lookahead (LookaheadOpponentCombat) reads it turn by turn. These
// tests pin what the forecast must show from public information plus the sampled hidden hand:
//   * a KNOWN castable bomb (Craterhoof Behemoth revealed in Stompy's hand) is cast in the forecast and its attack is
//     recorded (the opponent-model agent's owed question);
//   * the forecast of Unpredictable Cyclone shows its combo turn (see the cases below).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/MulliganProfileIO.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/EnvFlags.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelHold.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace duel
{
std::vector<ForecastTurn> DuelPlayForecastForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns,
                                                  std::uint64_t seed, int gi);   // DuelRunner.cpp
void DuelFcEotWindowForTest(int v);   // DuelRunner.cpp (s11fix-fcast): -1 flags, 0 off, 1 on
void DuelForecastViewLibraryForTest(PublicView& xv, const GameState& xst, bool y_reads_lib, std::uint64_t fseed);
bool DuelCtrResumeCheckForTest(const SideConfig& ycfg, const AIEngine& yai, const GameState& st, int turns,
                               std::uint64_t seed, int gi, std::string fp[3], long long units[2], int& resume_at);   // DuelRunner.cpp
}

namespace
{
const CardDefinition& FDef(const std::string& name)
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
Card FCard(const std::string& name, int number)
{
    Card c = FDef(name).card;
    c.m_number = number;
    return c;
}
void FPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = FCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
}
duel::SideConfig FCfg(const char* name, const Decklist& deck, std::uint64_t seed, int gi)
{
    duel::SideConfig c;
    c.name = name;
    c.deck = &deck;
    c.profile = std::make_shared<MulliganProfile>(MulliganProfile::DefaultProfile());
    c.depth = 2;
    c.budget_ms = 20;
    c.seed = seed;
    c.game_index = gi;
    c.nc = true;         // the forecaster's model of a hidden hand: known cards stay, the rest is sampled
    c.nc_known = true;
    c.develop = false;
    c.race = true;
    return c;
}
// A side's duel state right after its mulligan (its own engine took it), as RunDuel prepares one; then the hand is
// emptied and the library left as dealt.
GameState FState(const Decklist& deck, std::uint64_t seed, int gi, AIEngine& ai)
{
    GameState st = GoldFishRunner::SetupGame(deck, seed, gi);
    GoldFishRunner::PopulateOpponentSpawns(st, gi);
    {
        GameEngine eng(ai);
        eng.BeginDuelGame(st, 15);
    }
    duel::PrepareDuelState(st);
    for (Card& c : st.players[0].hand) { st.players[0].library.push_back(std::move(c)); }
    st.players[0].hand.clear();
    st.turn_number = 5;
    return st;
}
}  // namespace

TEST_CASE("Duel forecast: a known castable Craterhoof Behemoth is cast in the forecast and its attack recorded")
{
    (void)FDef("Craterhoof Behemoth");
    const Decklist stompy = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    constexpr int kGi = 11;
    duel::SideConfig y = FCfg("B", stompy, 77, kGi);
    AIEngine ai(*y.profile, y.depth, y.budget_ms);
    GameState st = FState(stompy, y.seed, kGi, ai);
    // Eight Forests and three Llanowar Elves (not summoning sick); the hand is one KNOWN Craterhoof (revealed: the
    // other side saw it), so the determinisation keeps it and samples nothing else.
    for (int k = 0; k < 8; ++k) { FPut(st, "Forest", 900 + k); }
    for (int k = 0; k < 3; ++k) { FPut(st, "Llanowar Elves", 920 + k); }
    // The library must not hold the cards just put (the deck's own numbers are below 900; nothing collides).
    Card hoof = FCard("Craterhoof Behemoth", 950);
    hoof.m_public_known = true;
    st.players[0].hand.push_back(hoof);
    st.players[1].life = 20;   // the forecasting side (player 1 here) has no creature: nothing blocks
    const std::vector<duel::ForecastTurn> f = duel::DuelPlayForecastForTest(y, ai, st, 3, 1234, kGi);
    REQUIRE(!f.empty());
    const duel::ForecastTurn& t1 = f[0];
    std::string casts;
    bool hoof_cast = false;
    for (const duel::ForecastEvent& e : t1.events)
    {
        casts += e.card.m_name.str() + "; ";
        if (e.card.m_name.str() == "Craterhoof Behemoth") { hoof_cast = true; }
    }
    MESSAGE("forecast turn 1 casts: ", casts, " attackers: ", t1.attackers.size(), " turns: ", f.size());
    CHECK(hoof_cast);
    CHECK(t1.had_combat);
    CHECK(t1.attackers.size() >= 4);   // the three Elves and the Behemoth itself (haste)
    CHECK(f.size() == 1);              // the attack is lethal: the forecast game ends on its first turn
}

// UNPREDICTABLE CYCLONE, FROM ITS KEPT HAND, with the set6 side configuration (the deck's profile and duel provider, b20 /
// turn b100). A forecast of a side that neither wins nor loses plays every turn it was asked for. (The set6 census --
// Cyclone's forecast one turn long in 66 of 74 forecasts -- was the in-duel view's missing library: the E8 case below.)
TEST_CASE("Duel forecast: Unpredictable Cyclone's forecast from its kept hand plays every requested turn")
{
    (void)FDef("Unpredictable Cyclone");
    const Decklist cyc = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Unpredictable Cyclone/Unpredictable Cyclone.cod"));
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    for (const int gi : { 7091 })
    for (const bool real_cfg : { true })
    {
        CAPTURE(gi);
        CAPTURE(real_cfg);
        duel::SideConfig y = FCfg("A", cyc, 9510000 + static_cast<std::uint64_t>(gi), gi);
        if (real_cfg)
        {
            // The set6 side: the deck's profile and duel provider, play depth from the profile, b20 / turn b100.
            y.profile = std::make_shared<MulliganProfile>(
                LoadDeckProfile(ResolveHeuristicDefaultsPath("decks/Unpredictable Cyclone/Unpredictable Cyclone.profile.json")));
            y.depth = 0;
            y.budget_ms = 20;
            y.turn_budget_ms = 100;
            y.provider = &duelprov::SelectDuelProvider(SelectDecisionProvider(cyc), ee, DetectDecisionProvider(ee));
        }
        AIEngine ai(*y.profile, y.depth, y.budget_ms);
        if (real_cfg) { ai.SetSearchSettings(y.depth, y.turn_budget_ms); }
        GameState st = GoldFishRunner::SetupGame(cyc, y.seed, gi);
        GoldFishRunner::PopulateOpponentSpawns(st, gi);
        if (y.provider != nullptr) { st.m_provider = y.provider; }
        {
            GameEngine eng(ai);
            eng.BeginDuelGame(st, 15);
        }
        duel::PrepareDuelState(st);
        st.players[1].life = 20;
        const std::vector<duel::ForecastTurn> f = duel::DuelPlayForecastForTest(y, ai, st, 3, 4321 + static_cast<std::uint64_t>(gi), gi);
        std::string desc;
        for (const duel::ForecastTurn& t : f)
        {
            desc += "[casts:";
            for (const duel::ForecastEvent& e : t.events) { desc += " " + e.card.m_name.str(); }
            desc += " atk=" + std::to_string(t.attackers.size()) + " burn=" + std::to_string(t.burn)
                  + " perms=" + std::to_string(t.end.perms.size()) + "] ";
        }
        MESSAGE("Cyclone forecast gi=", gi, " real_cfg=", real_cfg, ": ", f.size(), " turns ", desc);
        CHECK(f.size() == 3);
    }
}

// DIAGNOSTIC (run with MTG_DUEL_STOP_AFTER_ROUND=<n> MTG_DUEL_FC_TRACE=1; skipped unless MTG_FC_DIAG_DUEL=1): the set6
// side configuration in a real duel (Stompy Surprise vs Unpredictable Cyclone, CEN__Stompy__Cyclone__00's seeds), so the
// [duel-dev] / [fc-trace] lines of the in-duel forecast route can be read.
TEST_CASE("Duel forecast: diagnostic set6 duel (MTG_FC_DIAG_DUEL)")
{
    if (!EnvOn("MTG_FC_DIAG_DUEL")) { return; }
    (void)FDef("Unpredictable Cyclone");
    const char* an = std::getenv("MTG_FC_DIAG_A");
    const char* bn = std::getenv("MTG_FC_DIAG_B");
    const std::string a_name = an != nullptr ? an : "Stompy Surprise";
    const std::string b_name = bn != nullptr ? bn : "Unpredictable Cyclone";
    const Decklist da = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/" + a_name + "/" + a_name + ".cod"));
    const Decklist db = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/" + b_name + "/" + b_name + ".cod"));
    const int gi = EnvInt("MTG_FC_DIAG_GI", 7050);
    auto side = [&](duel::SideConfig& c, const char* nm, const Decklist& d, const std::string& dn, const Decklist& opp,
                    std::uint64_t seed, bool is_b)
    {
        c.name = nm;
        c.deck = &d;
        c.profile = std::make_shared<MulliganProfile>(
            LoadDeckProfile(ResolveHeuristicDefaultsPath("decks/" + dn + "/" + dn + ".profile.json")));
        c.depth = 0;
        c.budget_ms = 20;
        c.turn_budget_ms = 100;
        c.seed = seed;
        c.game_index = gi;
        c.nc = true;
        c.nc_known = true;
        c.nc_k = 8;
        c.fetch_mode = 3;
        const DecisionProvider& self_gold = is_b ? DetectDecisionProvider(d) : SelectDecisionProvider(d);
        const DecisionProvider& opp_gold = is_b ? SelectDecisionProvider(opp) : DetectDecisionProvider(opp);
        c.provider = &duelprov::SelectDuelProvider(self_gold, opp, opp_gold);
    };
    duel::DuelConfig c;
    side(c.a, "A", da, a_name, db, static_cast<std::uint64_t>(EnvInt("MTG_FC_DIAG_SA", 9500051)), false);
    side(c.b, "B", db, b_name, da, static_cast<std::uint64_t>(EnvInt("MTG_FC_DIAG_SB", 9510051)), true);
    c.game_index = gi;
    c.max_turns = 15;
    c.log = true;
    c.job = "fc-diag";
    const duel::DuelResult r = duel::RunDuel(c);
    MESSAGE("diag duel: winner ", r.winner, " round ", r.round);
}

// E8 IN THE DEVELOPMENT FORECAST (the set6 root cause; DuelRunner.cpp ForecastViewLibrary). A library READER (Cyclone's
// Ulamog, the Ceaseless Hunger exiles the defender's top twenty) keeps opponent_library_dealt once a real view carried the
// other side's library. The forecast projected the forecaster's board WITHOUT its library, so the forecast side's first
// end-of-turn opponent draw decked the forecaster: the game "ended" after one turn, and the reader's searches inside it
// saw every line win, so it developed nothing. With the forecaster's hidden library in the view it plays every turn.
TEST_CASE("Duel forecast: a library reader's forecast carries the forecaster's library and plays every turn")
{
    (void)FDef("Unpredictable Cyclone");
    const Decklist cyc = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Unpredictable Cyclone/Unpredictable Cyclone.cod"));
    const Decklist stompy = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stompy Surprise/Stompy Surprise.cod"));
    REQUIRE(duel::ReadsOpponentLibrary(cyc.mainboard));
    REQUIRE_FALSE(duel::ReadsOpponentLibrary(stompy.mainboard));
    constexpr int kGi = 7050;
    duel::SideConfig y = FCfg("B", cyc, 9510051, kGi);
    AIEngine ai(*y.profile, y.depth, y.budget_ms);
    GameState st = GoldFishRunner::SetupGame(cyc, y.seed, kGi);
    GoldFishRunner::PopulateOpponentSpawns(st, kGi);
    {
        GameEngine eng(ai);
        eng.BeginDuelGame(st, 15);
    }
    duel::PrepareDuelState(st);
    st.opponent_library_dealt = true;   // as after the reader's first real view (sticky: DuelWire opponent_library_dealt)
    // The forecaster (Stompy, its own state) and its view.
    AIEngine xai(MulliganProfile::DefaultProfile(), 1, 5);
    GameState xst = FState(stompy, 9500051, kGi, xai);
    const std::size_t x_hidden = xst.players[0].library.size() + xst.players[0].hand.size();
    duel::PublicView bare = duel::Snapshot(xst);
    duel::PublicView xv = bare;
    duel::DuelForecastViewLibraryForTest(bare, xst, /*y_reads_lib=*/false, 99);
    CHECK_FALSE(bare.has_library);   // a non-reader's view carries no library (unchanged)
    duel::DuelForecastViewLibraryForTest(xv, xst, /*y_reads_lib=*/true, 99);
    REQUIRE(xv.has_library);
    CHECK(xv.library.size() == xst.players[0].library.size());   // its size is public; the hand's share is drawn
    CHECK(xv.library.size() <= x_hidden);

    GameState without = st;
    (void)duel::Project(without, bare);
    GameState with = st;
    (void)duel::Project(with, xv);
    CHECK(without.players[1].library.empty());
    CHECK(with.players[1].library.size() == xv.library.size());
    const std::vector<duel::ForecastTurn> f0 = duel::DuelPlayForecastForTest(y, ai, without, 3, 4242, kGi);
    const std::vector<duel::ForecastTurn> f1 = duel::DuelPlayForecastForTest(y, ai, with, 3, 4242, kGi);
    MESSAGE("reader forecast: without the library ", f0.size(), " turn(s)", std::string((f0.empty() || !f0[0].opp_alt_loss) ? "" : " (a deck-out)"),
            "; with it ", f1.size(), " turns");
    REQUIRE(!f0.empty());
    CHECK(f0.size() == 1);           // the defect: decked at the first notional draw
    CHECK(f0[0].opp_alt_loss);
    CHECK(f1.size() == 3);           // the fix: every requested turn
    for (const duel::ForecastTurn& t : f1) { CHECK_FALSE(t.opp_alt_loss); }
}

// EXTRA TURNS IN THE SAME ROUND (ForecastTurn::extra). Unpredictable Cyclone on the battlefield and a known Street Wraith:
// cycling the Wraith walks to the next creature -- the only one in the library is Emrakul, the Aeons Torn -- cast free,
// whose cast trigger gives an extra turn, in which Emrakul attacks. That attack belongs to the forecast's FIRST round
// (RunDuel takes the extra turn at once, before the other side's turn), so it is the first entry's extra turn, and the
// forecast still covers three rounds.
TEST_CASE("Duel forecast: an extra turn (Emrakul via Unpredictable Cyclone) is part of the same forecast round")
{
    (void)FDef("Unpredictable Cyclone");
    const Decklist cyc = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Unpredictable Cyclone/Unpredictable Cyclone.cod"));
    constexpr int kGi = 5;
    duel::SideConfig y = FCfg("A", cyc, 321, kGi);
    AIEngine ai(*y.profile, y.depth, y.budget_ms);
    GameState st = FState(cyc, y.seed, kGi, ai);
    // The library: Emrakul and twenty Islands (no other creature). The hand: one KNOWN Street Wraith.
    st.players[0].library = Library{};
    st.players[0].library.push_back(FCard("Emrakul, the Aeons Torn", 700));
    for (int k = 0; k < 20; ++k) { st.players[0].library.push_back(FCard("Island", 710 + k)); }
    Card wraith = FCard("Street Wraith", 760);
    wraith.m_public_known = true;
    st.players[0].hand.push_back(wraith);
    FPut(st, "Unpredictable Cyclone", 770);
    for (int k = 0; k < 3; ++k) { FPut(st, "Island", 780 + k); FPut(st, "Mountain", 790 + k); }
    st.players[0].life = 20;
    st.players[1].life = 40;   // two 15-point Emrakul attacks are not lethal, so the forecast runs every round
    // s11fix-fcast: with the forecast side's end-step window (MTG_DUEL_FC_EOT_WINDOW, default on) the Wraith may be cycled
    // at the other side's end step, before round 1 (a real line: Emrakul then attacks in the round itself). This case
    // checks the extra turn's INDEXING, so it pins the window off; the window-on run below only checks Emrakul attacks in
    // the first round either way.
    {
        duel::DuelFcEotWindowForTest(1);
        const std::vector<duel::ForecastTurn> fw = duel::DuelPlayForecastForTest(y, ai, st, 3, 77, kGi);
        duel::DuelFcEotWindowForTest(-1);
        REQUIRE(!fw.empty());
        std::size_t atk = fw[0].attackers.size();
        for (const duel::ForecastTurn& e : fw[0].extra) { atk += e.attackers.size(); }
        MESSAGE("Cyclone combo forecast with the end-step window: ", fw.size(), " rounds, round-1 attackers ", atk);
        CHECK(atk >= 1);
    }
    duel::DuelFcEotWindowForTest(0);
    const std::vector<duel::ForecastTurn> f = duel::DuelPlayForecastForTest(y, ai, st, 3, 77, kGi);
    duel::DuelFcEotWindowForTest(-1);
    std::string desc;
    for (const duel::ForecastTurn& t : f)
    {
        desc += "[casts:";
        for (const duel::ForecastEvent& e : t.events) { desc += " " + e.card.m_name.str(); }
        desc += " atk=" + std::to_string(t.attackers.size()) + " extra=" + std::to_string(t.extra.size());
        for (const duel::ForecastTurn& e : t.extra) { desc += " (extra atk=" + std::to_string(e.attackers.size()) + ")"; }
        desc += "] ";
    }
    MESSAGE("Cyclone combo forecast: ", f.size(), " rounds ", desc);
    REQUIRE(!f.empty());
    bool emrakul = false;
    for (const duel::ForecastEvent& e : f[0].events) { emrakul = emrakul || e.card.m_name.str() == "Emrakul, the Aeons Torn"; }
    CHECK(emrakul);
    REQUIRE(f[0].extra.size() == 1);
    CHECK(f[0].extra[0].had_combat);
    CHECK(f[0].extra[0].attackers.size() == 1);   // Emrakul, in the first round
    CHECK(f.size() == 3);                         // the extra turn did not take a round's place
}

// THE LOOKAHEAD READS A ROUND'S EXTRA TURNS (DuelChannel.cpp LookaheadOpponentCombat): a forecast whose first round is a
// turn with no combat followed by an extra turn in which a 15/15 attacks takes 15 from us in the FIRST notional turn.
// And a round recorded as a non-damage loss (a deck-out) kills us there.
TEST_CASE("Duel forecast: the lookahead applies a round's extra turn and a non-damage loss")
{
    (void)FDef("Emrakul, the Aeons Torn");
    // The forecast side's board (its own state): Emrakul on the battlefield, not summoning sick, as its extra turn attacks.
    GameState ys;
    ys.active_player_index = 0;
    FPut(ys, "Emrakul, the Aeons Torn", 40);
    duel::ForecastTurn main_turn;
    main_turn.end = duel::Snapshot(ys);           // the turn cast it (no combat)
    duel::ForecastTurn ex;
    ex.had_combat = true;
    ex.combat = duel::Snapshot(ys);
    ex.attackers.push_back(duel::kProjBase + 40);
    ex.end = duel::Snapshot(ys);
    main_turn.extra.push_back(ex);
    duel::Forecast fc;
    // Our state: no creature, 20 life; the forecast was made for our turn 5, so its turn after it is round 1.
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    duel::PrepareDuelState(s);
    fc.base_turn = 5;
    fc.turns.push_back(main_turn);
    duel::LookaheadCfg saved = duel::t_lookahead;
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.blocks = duel::Blocks::None;
    duel::t_lookahead.forecast = &fc;
    const bool alive = duel::LookaheadOpponentCombat(s);
    CHECK(alive);
    CHECK(s.players[0].life == 5);                 // Emrakul's 15, in the first notional turn
    CHECK(duel::t_lookahead.dev_extra == 1);
    // A non-damage loss in that round.
    duel::Forecast fl;
    fl.base_turn = 5;
    duel::ForecastTurn decked;
    decked.opp_alt_loss = true;
    fl.turns.push_back(decked);
    GameState s2 = GameState{};
    s2.active_player_index = 0;
    s2.turn_number = 5;
    s2.players[0].life = 20;
    s2.players[1].life = 20;
    duel::PrepareDuelState(s2);
    duel::t_lookahead.forecast = &fl;
    CHECK_FALSE(duel::LookaheadOpponentCombat(s2));
    CHECK(duel::t_lookahead.dev_alt_loss == 1);
    duel::t_lookahead = saved;
}

// MTG_DUEL_CTR_RESUME (DuelRunner.cpp FcSnap; logs/duel/slow-cases.md P2): a counter counterfactual's replay resumed from
// the recorded forecast game's turn-start snapshot is the replay from the forecast's start, byte for byte (its turns'
// fingerprint and its game units), under the per-turn cache scope the flag turns on. Enchanted Evening's forecast from its
// kept hand (it casts in its later forecast turns), the first spell of the first later turn returned to its owner's hand.
TEST_CASE("Duel forecast: a counter replay resumed from the turn snapshot equals the replay from the start")
{
    (void)FDef("Enchantress's Presence");
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    bool any = false;
    for (const int gi : { 7020, 7021, 7022, 7023 })
    {
        CAPTURE(gi);
        duel::SideConfig y = FCfg("B", ee, 9520000 + static_cast<std::uint64_t>(gi), gi);
        AIEngine ai(*y.profile, y.depth, y.budget_ms);
        GameState st = GoldFishRunner::SetupGame(ee, y.seed, gi);
        GoldFishRunner::PopulateOpponentSpawns(st, gi);
        {
            GameEngine eng(ai);
            eng.BeginDuelGame(st, 15);
        }
        duel::PrepareDuelState(st);
        st.players[1].life = 20;
        std::string fp[3];
        long long units[2] = { 0, 0 };
        int resume_at = -1;
        if (!duel::DuelCtrResumeCheckForTest(y, ai, st, 3, 6100 + static_cast<std::uint64_t>(gi), gi, fp, units, resume_at))
        { continue; }
        any = true;
        MESSAGE("gi=", gi, " resumed at loop index ", resume_at, " units ", units[0], " / ", units[1]);
        CHECK(resume_at >= 1);
        CHECK(fp[1] == fp[2]);           // the resumed replay is the replay from the start
        CHECK(units[0] == units[1]);     // ...and cost the same game units (the meter resumed where it stood)
        CHECK(fp[1] != fp[0]);           // the strike took effect (the countered event differs from the recorded game)
        break;
    }
    CHECK_MESSAGE(any, "no Enchanted Evening forecast cast a spell after its first turn: nothing was struck");
}

// MTG_DUEL_CTR_REPLAY_CHARGE (DuelHold.h ChargeCtrReplay; logs/duel/slow-cases.md P1): a replay's game units travel with it,
// on the read that played it and on every memoised read after (the reader's price does not depend on who played it).
TEST_CASE("Duel forecast: a counter replay reports its game units on every read")
{
    duel::ForecastCounterAlts c;
    int made = 0;
    c.make = [&made](const std::vector<int>& chain)
    {
        ++made;
        duel::ForecastCounterAlts::Made m;
        m.turns.resize(chain.size());
        m.units = 1000 + static_cast<long long>(chain.size());
        return m;
    };
    const std::vector<int> key{ duel::PackStrike(2, 0, 1) };
    long long u1 = -1, u2 = -1;
    const std::vector<duel::ForecastTurn>& t1 = c.Turns(key, &u1);
    const std::vector<duel::ForecastTurn>& t2 = c.Turns(key, &u2);
    CHECK(made == 1);
    CHECK(&t1 == &t2);
    CHECK(u1 == 1001);
    CHECK(u2 == 1001);
    CHECK(c.Turns(key).size() == 1);   // the units are optional
    // No decision frame is open here (TurnSolver::DecisionBudget() is null, as at an unlimited budget): the price is inert.
    duel::hold::ChargeCtrReplay(&c, key, u1);
}

// S10FIX FORECAST item 1 (DuelChannel.cpp LaPrecombatBoardOn, MTG_DUEL_LA_PRECOMBAT_BOARD DEFAULT ON; logs/duel/
// s10fix-forecast.md): the forecast turn's combat view is the board AS IT ATTACKED. A lord it cast in main 1 is on the
// battlefield during its combat and pumps the attack, but (summoning sick) does not attack itself. R14__EE__Merfolk__02 seq
// 40-44: every forecast world held Merfolk's lethal Lord of Atlantis turn (4 attackers + Lord = 15 against EE's 14), and the
// lookahead dropped the Lord until the turn's end, so the attack hit for its unpumped 11 and EE "survived" in 6 of 8 worlds.
// Here two Silvergill Adepts (2/1) attack with a Lord of Atlantis cast before combat: 3 + 3 = 6 (the lookahead before the
// fix: 2 + 2 = 4; the Lord attacking too would make it 8).
TEST_CASE("Duel forecast: a lord cast before the forecast side's combat pumps that combat and does not attack")
{
    (void)FDef("Lord of Atlantis");
    (void)FDef("Silvergill Adept");
    GameState ys;   // the forecast side's own state
    ys.active_player_index = 0;
    FPut(ys, "Silvergill Adept", 41);
    FPut(ys, "Silvergill Adept", 42);
    const duel::PublicView start = duel::Snapshot(ys);   // its board when the forecast was made
    FPut(ys, "Lord of Atlantis", 43);                     // cast in its main 1
    duel::ForecastTurn t;
    t.had_combat = true;
    t.combat = duel::Snapshot(ys);
    t.attackers = { duel::kProjBase + 41, duel::kProjBase + 42 };   // the Lord is summoning sick
    t.end = duel::Snapshot(ys);
    // The projections carry the Lord's bonus live (Snapshot's LiveLordPT), not baked into the Adepts.
    for (const duel::PubPerm& pp : t.combat.perms)
    {
        if (pp.perm.card.m_number == duel::kProjBase + 41) { CHECK(pp.perm.card.m_power.value_or(0) == 2); }
    }
    duel::Forecast fc;
    fc.base_turn = 5;
    for (const duel::PubPerm& pp : start.perms) { fc.start.push_back(pp.perm.card.m_number); }
    fc.turns.push_back(t);
    // Our state: no creature, 7 life; the forecast was made for our turn 5, so its turn after it is round 1.
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 7;
    s.players[1].life = 20;
    duel::PrepareDuelState(s);
    duel::Project(s, start);
    duel::LookaheadCfg saved = duel::t_lookahead;
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.blocks = duel::Blocks::None;
    duel::t_lookahead.forecast = &fc;
    const bool alive = duel::LookaheadOpponentCombat(s);
    CHECK(alive);
    CHECK(s.players[0].life == 1);   // 3 + 3: pumped by the Lord, which stayed home
    bool lord_there = false;
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == duel::kProjBase + 43) { lord_there = true; } }
    CHECK(lord_there);                // on their battlefield at the turn's end
    duel::t_lookahead = saved;
}

TEST_CASE("Duel forecast: a removal after the first notional turn reads the alternative's board as new, not as already there")
{
    // S10FIX FORECAST item 4 (MTG_DUEL_LA_SWITCH_PREV, default on; S10__Stompy__MBurn__01 r2). The forecast side starts
    // with Adepts #41 and #42. The forecast as made develops Adept #44 on its turn 1 and attacks with #42 + #44 on turn 2.
    // The forecast played WITHOUT #41 (its removal alternative) develops Adepts #45 + #46 on turn 1 and attacks with
    // #42 + #45 + #46 on turn 2. Our line reads turn 1 from the forecast as made, then removes #41, then reads turn 2 from the
    // alternative: #45 and #46 were never on our board, so they must come in now, not count as "already there".
    (void)FDef("Silvergill Adept");
    GameState ys;
    ys.active_player_index = 0;
    FPut(ys, "Silvergill Adept", 41);
    FPut(ys, "Silvergill Adept", 42);
    const duel::PublicView start = duel::Snapshot(ys);
    GameState ym = ys;   // the forecast as made
    FPut(ym, "Silvergill Adept", 44);
    duel::ForecastTurn m1;
    m1.end = duel::Snapshot(ym);
    duel::ForecastTurn m2;
    m2.had_combat = true;
    m2.combat = duel::Snapshot(ym);
    m2.attackers = { duel::kProjBase + 42, duel::kProjBase + 44 };
    m2.end = duel::Snapshot(ym);
    GameState ya;        // the alternative: no #41
    ya.active_player_index = 0;
    FPut(ya, "Silvergill Adept", 42);
    FPut(ya, "Silvergill Adept", 45);
    FPut(ya, "Silvergill Adept", 46);
    duel::ForecastTurn a1;
    a1.end = duel::Snapshot(ya);
    duel::ForecastTurn a2;
    a2.had_combat = true;
    a2.combat = duel::Snapshot(ya);
    a2.attackers = { duel::kProjBase + 42, duel::kProjBase + 45, duel::kProjBase + 46 };
    a2.end = duel::Snapshot(ya);
    duel::Forecast fc;
    fc.base_turn = 5;
    for (const duel::PubPerm& pp : start.perms) { fc.start.push_back(pp.perm.card.m_number); }
    fc.turns = { m1, m2 };
    fc.alt.push_back(duel::ForecastAlt{ duel::kProjBase + 41, std::vector<duel::ForecastTurn>{ a1, a2 } });

    GameState s;   // our state: no creature, 10 life; nothing blocks
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 10;
    s.players[1].life = 20;
    duel::PrepareDuelState(s);
    duel::Project(s, start);
    duel::LookaheadCfg saved = duel::t_lookahead;
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.blocks = duel::Blocks::None;
    duel::t_lookahead.forecast = &fc;
    // Notional turn 1 (the forecast as made): every untapped creature attacks (#41 + #42 = 4), then #44 is developed.
    REQUIRE(duel::LookaheadOpponentCombat(s));
    CHECK(s.players[0].life == 6);
    CHECK(s.duel_fc_src == GameState::kFcSrcMain);
    // Our next turn removes #41.
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        if (s.battlefield[i].card.m_number == duel::kProjBase + 41) { s.battlefield.erase(s.battlefield.begin() + static_cast<std::ptrdiff_t>(i)); break; }
    }
    for (Permanent& p : s.battlefield) { if (p.controller_index == 1) { p.tapped = false; } }
    s.turn_number = 6;
    // Notional turn 2 (the alternative): #45 and #46 attack beside #42 and #44: 8 damage kills us at 6. Before the fix they
    // were in the alternative's turn-1 board (`prev`) and never came in: #42 + #44 hit for 4 and we lived at 2.
    const bool alive = duel::LookaheadOpponentCombat(s);
    CHECK_FALSE(alive);
    CHECK(s.duel_fc_src == 0);
    duel::t_lookahead = saved;
}
