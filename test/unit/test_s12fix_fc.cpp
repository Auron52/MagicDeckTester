// s12fix-fc (logs/duel/s12fix-fc.md): the searching side's model of the OPPONENT'S NEXT TURNS (set11 fix queue items 9
// and 11). Each case builds a forecast by hand and reads it through the lookahead hook (LookaheadOpponentCombat), as
// test_duel_forecast_threat.cpp does.
#include <doctest/doctest.h>

#include "ai/ManaPayment.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& SDef(const std::string& name)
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
Permanent& SPut(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = SDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
const Permanent* SFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
}  // namespace

TEST_CASE("s12fix-fc item 9: a Spreading Seas the forecast puts on our Forest makes it an Island in our lookahead state")
{
    // S11__EE__Merfolk__01 r6: Merfolk's Seas went on EE's Forest #17, which held EE's Utopia Sprawl #45. EE's own deck has
    // no islandizer, so its state's deck_has_islandize stamp is clear until the real channel projects one; the forecast
    // turn's Seas was developed into EE's lookahead with its islandize link, but the land stayed a Forest there.
    (void)SDef("Spreading Seas");
    (void)SDef("Utopia Sprawl");
    (void)SDef("Forest");
    (void)SDef("Island");
    // The forecast side's (Merfolk's) own state: its Island #41, and our Forest projected in as kProjBase + 17.
    GameState ys;
    ys.active_player_index = 0;
    SPut(ys, "Island", 41, 0);
    SPut(ys, "Forest", duel::kProjBase + 17, 1);
    const duel::PublicView start = duel::Snapshot(ys);   // its board when the forecast was made
    Permanent& seas = SPut(ys, "Spreading Seas", 42, 0);   // cast on our Forest in its turn
    seas.aura_attached_to = duel::kProjBase + 17;
    duel::ForecastTurn t;
    t.end = duel::Snapshot(ys);
    bool carried = false;
    for (const duel::PubPerm& pp : t.end.perms)
    {
        if (pp.perm.card.m_number == duel::kProjBase + 42) { carried = pp.perm.islandize_target == 17; }
    }
    REQUIRE(carried);   // Snapshot maps the link into our numbering (the premise of the fix)
    duel::Forecast fc;
    fc.base_turn = 5;
    for (const duel::PubPerm& pp : start.perms) { fc.start.push_back(pp.perm.card.m_number); }
    fc.turns.push_back(t);

    auto run = [&](bool on_expected) {
        GameState s;
        s.active_player_index = 0;
        s.turn_number = 5;
        s.players[0].life = 20;
        s.players[1].life = 20;
        duel::PrepareDuelState(s);
        SPut(s, "Forest", 17, 0);
        Permanent& sprawl = SPut(s, "Utopia Sprawl", 45, 0);
        sprawl.aura_attached_to = 17;
        duel::Project(s, start);
        s.deck_has_islandize = false;   // Enchanted Evening's goldfish setup: no islandizer of its own
        REQUIRE(!LandTypeChangedToIsland(s, *SFind(s, 17)));
        duel::LookaheadCfg saved = duel::t_lookahead;
        duel::t_lookahead = duel::LookaheadCfg{};
        duel::t_lookahead.blocks = duel::Blocks::None;
        duel::t_lookahead.forecast = &fc;
        CHECK(duel::LookaheadOpponentCombat(s));
        duel::t_lookahead = saved;
        REQUIRE(SFind(s, duel::kProjBase + 42) != nullptr);   // the Seas was developed in
        const Permanent* forest = SFind(s, 17);
        REQUIRE(forest != nullptr);
        CHECK(LandTypeChangedToIsland(s, *forest) == on_expected);
        CHECK((SFind(s, 45) == nullptr) == on_expected);      // CR 704.5m: the Sprawl's host is no Forest any more
    };
    run(true);   // MTG_DUEL_LA_ISLANDIZE, default on (=0 leaves the Forest a Forest and the Sprawl attached)
}

bool DuelFcHexCountsOn();   // ManaPayment.cpp (S12FIX-FC item 9; declared here to keep ManaPayment.h untouched)

TEST_CASE("s12fix-fc item 9: a Vodalian Hexcatcher the forecast casts is one our later turns' counter model reads")
{
    // S11__EE__Merfolk__01 r4: Merfolk's forecast casts Hexcatcher on its turn; EE's Parallax Wave on its NEXT turn must
    // meet that counter in the lookahead (it resolved there in every world; the real one was countered).
    (void)SDef("Vodalian Hexcatcher");
    (void)SDef("Silvergill Adept");
    GameState ys;
    ys.active_player_index = 0;
    SPut(ys, "Silvergill Adept", 41, 0);
    const duel::PublicView start = duel::Snapshot(ys);
    SPut(ys, "Vodalian Hexcatcher", 42, 0);   // cast in its turn
    duel::ForecastTurn t;
    t.end = duel::Snapshot(ys);
    duel::Forecast fc;
    fc.base_turn = 5;
    for (const duel::PubPerm& pp : start.perms) { fc.start.push_back(pp.perm.card.m_number); }
    fc.turns.push_back(t);
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    duel::PrepareDuelState(s);
    duel::Project(s, start);
    CHECK(!DuelOtherSideShowsHexcatcher(s));   // the root: no Hexcatcher on its board
    duel::LookaheadCfg saved = duel::t_lookahead;
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.blocks = duel::Blocks::None;
    duel::t_lookahead.forecast = &fc;
    CHECK(duel::LookaheadOpponentCombat(s));
    duel::t_lookahead = saved;
    CHECK(s.duel_fc_hex == 1);                 // the forecast added it
    CHECK(DuelOtherSideShowsHexcatcher(s) == DuelFcHexCountsOn());   // default on: our next turn meets the counter
    if (DuelFcHexCountsOn()) { CHECK(DuelHexcatcherFodderIndex(s) >= 0); }
}

TEST_CASE("s12fix-fc item 11: the forecast side's live Wave + Opalescence loop sweeps a creature our line added")
{
    // S10r__Merfolk__EE__00 r4 (seq 46): Merfolk's Silvergill Adept, cast this turn, is on no forecast board, so EE's loop
    // (live on its public board from its next turn) never met it in Merfolk's lookahead, and 8/8 worlds read wins.
    (void)SDef("Parallax Wave");
    (void)SDef("Opalescence");
    (void)SDef("Silvergill Adept");
    // The forecast side's (Enchanted Evening's) own board: Wave #30 with its five fade counters, Opalescence #26.
    GameState ys;
    ys.active_player_index = 0;
    Permanent& wave = SPut(ys, "Parallax Wave", 30, 0);
    wave.fade_counters = 5;
    SPut(ys, "Opalescence", 26, 0);
    const duel::PublicView start = duel::Snapshot(ys);
    duel::ForecastTurn t;
    t.end = duel::Snapshot(ys);   // its turn changes nothing it shows
    duel::Forecast fc;
    fc.base_turn = 5;
    for (const duel::PubPerm& pp : start.perms) { fc.start.push_back(pp.perm.card.m_number); }
    fc.turns.push_back(t);

    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    duel::PrepareDuelState(s);
    SPut(s, "Silvergill Adept", 39, 0);   // the line's addition
    duel::Project(s, start);
    duel::LookaheadCfg saved = duel::t_lookahead;
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.blocks = duel::Blocks::None;
    duel::t_lookahead.forecast = &fc;
    (void)duel::LookaheadOpponentCombat(s);
    duel::t_lookahead = saved;
    // MTG_DUEL_LA_OPP_LOOP_SWEEP, default on: exiled for good (=0 leaves it on the battlefield, as int13k-b did).
    CHECK(SFind(s, 39) == nullptr);
    bool in_exile = false;
    for (const Card& c : s.exile) { if (c.m_number == 39) { in_exile = true; } }
    CHECK(in_exile);
}

TEST_CASE("s12fix-fc item 11: no loop (no Opalescence on its board) sweeps nothing")
{
    (void)SDef("Parallax Wave");
    (void)SDef("Silvergill Adept");
    GameState ys;
    ys.active_player_index = 0;
    Permanent& wave = SPut(ys, "Parallax Wave", 30, 0);
    wave.fade_counters = 5;
    const duel::PublicView start = duel::Snapshot(ys);
    duel::ForecastTurn t;
    t.end = duel::Snapshot(ys);
    duel::Forecast fc;
    fc.base_turn = 5;
    for (const duel::PubPerm& pp : start.perms) { fc.start.push_back(pp.perm.card.m_number); }
    fc.turns.push_back(t);
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    duel::PrepareDuelState(s);
    SPut(s, "Silvergill Adept", 39, 0);
    duel::Project(s, start);
    duel::LookaheadCfg saved = duel::t_lookahead;
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.blocks = duel::Blocks::None;
    duel::t_lookahead.forecast = &fc;
    (void)duel::LookaheadOpponentCombat(s);
    duel::t_lookahead = saved;
    CHECK(SFind(s, 39) != nullptr);   // a Wave alone is the defender model's business (our attacks), not a sweep
}
