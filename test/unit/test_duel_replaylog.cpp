// DUEL REPLAY LOG GAPS (set6 review row B, 2026-12-26; logs/duel/duel-replaylog.md). The merged duel replay
// (tools/replay/duel.html) is built from each side's GameLogger. These tests pin the log-only records added for it and,
// above all, that NONE of them moves the play digest (the regression fingerprint): every new record is gated on the
// logger's replay-detail flag (set only by the duel recorder) and folded nowhere.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

#include <map>
#include <string>
#include <vector>

namespace
{
void LoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card CardOf(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

void Begin(GameLogger& g)
{
    g.StartGame("t", 0, "d", 1, std::map<std::string, std::vector<int>>{});
}

// The same real-phase actions on any logger.
void MainPhase(GameLogger& g)
{
    g.StartPhase(3, "MAIN_1");
    g.LogPlayLand(5, "Mountain");
    g.LogCastSpell(6, "Lightning Bolt", "R");
    g.CommitPhase(20, 17, {}, {});
}

int Count(const std::vector<std::string>& lines, const std::string& sub)
{
    int n = 0;
    for (const std::string& l : lines) { n += l.find(sub) != std::string::npos ? 1 : 0; }
    return n;
}

struct RevealAs
{
    GameLogger* prev;
    explicit RevealAs(GameLogger* l) : prev(g_reveal_logger) { g_reveal_logger = l; }
    ~RevealAs() { g_reveal_logger = prev; }
};
}   // namespace

TEST_CASE("Replay log B5: an off-phase records upkeep / response actions and folds nothing")
{
    GameLogger plain(false), detail(false);
    Begin(plain);
    detail.SetReplayDetail(true);
    Begin(detail);
    // Without detail an off-phase is declined (goldfish, untraced duels log exactly as before).
    CHECK_FALSE(plain.BeginOffPhase(3, "UPKEEP"));
    plain.LogCastSpell(9, "Worldly Tutor", "G");   // dropped by the phase guard, as before
    REQUIRE(detail.BeginOffPhase(3, "UPKEEP"));
    CHECK(detail.InOffPhase());
    detail.LogCastSpell(9, "Worldly Tutor", "G");
    detail.LogDraw(10, "Quirion Ranger");
    detail.EndOffPhase();
    CHECK_FALSE(detail.InOffPhase());
    MainPhase(plain);
    MainPhase(detail);
    CHECK(plain.Digest() == detail.Digest());
    const std::vector<std::string> l = detail.ActionLines();
    CHECK(Count(l, "T3 UPKEEP CAST_SPELL Worldly Tutor") == 1);
    CHECK(Count(l, "T3 UPKEEP DRAW Quirion Ranger") == 1);
    CHECK(Count(plain.ActionLines(), "Worldly Tutor") == 0);
    // An empty off-phase leaves no phase behind; a real StartPhase closes an open one (and still folds).
    GameLogger d2(false), p2(false);
    d2.SetReplayDetail(true);
    Begin(d2);
    Begin(p2);
    REQUIRE(d2.BeginOffPhase(3, "RESPONSE"));
    d2.EndOffPhase();
    REQUIRE(d2.BeginOffPhase(3, "UPKEEP"));
    MainPhase(d2);
    MainPhase(p2);
    CHECK(d2.Digest() == p2.Digest());
    CHECK(d2.ActionLines().size() == p2.ActionLines().size());
}

TEST_CASE("Replay log B3: a resolution's hand diff does not repeat a draw its trigger logged; the fold is unchanged")
{
    GameLogger once(false), twice(false);
    Begin(once);
    Begin(twice);
    once.StartPhase(3, "MAIN_1");
    twice.StartPhase(3, "MAIN_1");
    once.LogCastSpell(6, "Silvergill Adept", "1U");
    twice.LogCastSpell(6, "Silvergill Adept", "1U");
    const std::size_t mark = once.ActionMark();
    once.LogDraw(12, "Island");            // the enter trigger's own draw (TriggeredDraw)
    twice.LogDraw(12, "Island");
    once.LogDrawUnlessLogged(mark, 12, "Island");   // ResolveStack's hand diff
    twice.LogDraw(12, "Island");                    // the old double record
    once.LogDrawUnlessLogged(mark, 13, "Forest");   // a card no trigger logged is still recorded
    twice.LogDraw(13, "Forest");
    once.CommitPhase(20, 20, {}, {});
    twice.CommitPhase(20, 20, {}, {});
    CHECK(once.Digest() == twice.Digest());
    CHECK(Count(once.ActionLines(), "DRAW Island") == 1);
    CHECK(Count(twice.ActionLines(), "DRAW Island") == 2);
    CHECK(Count(once.ActionLines(), "DRAW Forest") == 1);
}

TEST_CASE("Replay log B6: a sacrifice-to-draw land is an ABILITY on a replay logger, a DISCARD elsewhere; same fold")
{
    const std::string sac = "sacrifice it: draw a card";
    GameLogger plain(false), detail(false);
    Begin(plain);
    detail.SetReplayDetail(true);
    Begin(detail);
    for (GameLogger* g : { &plain, &detail })
    {
        g->StartPhase(3, "MAIN_1");
        g->LogDiscard(7, "Waterlogged Grove", &sac);
        g->CommitPhase(20, 20, {}, {});
    }
    CHECK(plain.Digest() == detail.Digest());
    CHECK(Count(plain.ActionLines(), "DISCARD Waterlogged Grove") == 1);
    CHECK(Count(detail.ActionLines(), "ABILITY Waterlogged Grove") == 1);
    CHECK(Count(detail.ActionLines(), "DISCARD") == 0);
}

TEST_CASE("Replay log B1/B2: LogOnly suppresses the fold of a record made for the replay")
{
    GameLogger a(false), b(false);
    Begin(a);
    b.SetReplayDetail(true);
    Begin(b);
    a.StartPhase(3, "MAIN_1");
    b.StartPhase(3, "MAIN_1");
    {
        const GameLogger::LogOnly lo(&b);
        b.LogCastSpell(8, "Rift Bolt", "free (suspend)");
    }
    a.CommitPhase(20, 20, {}, {});
    b.CommitPhase(20, 20, {}, {});
    CHECK(a.Digest() == b.Digest());
    CHECK(Count(b.ActionLines(), "CAST_SPELL Rift Bolt") == 1);
}

TEST_CASE("Replay log B2: a suspend is logged only on the duel's real state with a replay logger")
{
    LoadCards();
    GameLogger lg(false);
    lg.SetReplayDetail(true);
    Begin(lg);
    lg.StartPhase(3, "MAIN_1");
    {
        // A search copy (not the duel's real state): the suspend happens, nothing is logged.
        GameState copy = Fresh();
        copy.players[0].hand.push_back(CardOf("Lotus Bloom", 21));
        const RevealAs reveal(&lg);
        ApplySuspend(copy, 0, "Lotus Bloom");
        REQUIRE(copy.players[0].suspended_cards.size() == 1);
    }
    CHECK(Count(lg.ActionLines(), "Lotus Bloom") == 0);
    GameState real = Fresh();
    real.players[0].hand.push_back(CardOf("Lotus Bloom", 22));
    {
        const duel::DuelLifeScope life(real);
        const RevealAs reveal(&lg);
        ApplySuspend(real, 0, "Lotus Bloom");
    }
    REQUIRE(real.players[0].suspended_cards.size() == 1);
    CHECK(real.players[0].suspended_cards[0].arrive_turn == real.TurnSeq() + 3);
    lg.CommitPhase(20, 20, {}, {});
    CHECK(Count(lg.ActionLines(), "T3 MAIN_1 ABILITY Lotus Bloom") == 1);
    GameLogger untraced(false);
    Begin(untraced);
    untraced.StartPhase(3, "MAIN_1");
    untraced.CommitPhase(20, 20, {}, {});
    CHECK(untraced.Digest() == lg.Digest());   // the suspend record folded nothing
}

TEST_CASE("Replay log B4: an ability's noncombat damage to the other side is ONE duel life event (armed or not)")
{
    LoadCards();
    const CardDefinition* d = CardDatabase::Instance().Lookup("Scourge of Valkas");
    REQUIRE(d != nullptr);
    for (const bool armed : { false, true })
    {
        CAPTURE(armed);
        GameState s = Fresh();
        s.dmg_events_armed = armed;
        s.deck_tracks_noncombat_damage = true;   // the RecordNoncombatDamage* tail runs in full
        {
            const duel::DuelLifeScope rec(s);
            DealPermanentAbilityDamage(s, 0, *d, 2, /*target=*/0, /*ask_human=*/false);
        }
        CHECK(s.players[1].life == 18);
        const std::vector<DuelLifeEv> ev_s = duel::RealLifeEvents(s.duel_life);   // S10FIX-RULES: order markers stripped
        REQUIRE(ev_s.size() == 1);
        CHECK(ev_s[0].kind == DuelLifeEv::Damage);
        CHECK(ev_s[0].amount == 2);
        CHECK(s.noncombat_damage_received_this_turn[1] == 2);
    }
}

// S10FIX-RULES item 6 (set10 Cyclone-EE review, R14__EE__Cyclone__02 seq 30-32): Ponder left Remand on top, then
// Brainstorm drew Remand, Ponder, Brainstorm (in that order) and put Remand + Cyclone back. The hand diff listed the cards
// still in hand first and the put-back draw last ("Ponder, Brainstorm, Remand"). LogResolutionDraws records the DRAW lines
// in library order; the digest fold is the old per-card hand-diff fold, byte for byte.
TEST_CASE("S10FIX-RULES 6: a Brainstorm's DRAW lines follow the library order; the put-back draw is not moved last")
{
    GameLogger oldl(false), newl(false);
    Begin(oldl);
    Begin(newl);
    oldl.StartPhase(3, "MAIN_1");
    newl.StartPhase(3, "MAIN_1");
    oldl.LogCastSpell(4, "Brainstorm", "U");
    newl.LogCastSpell(4, "Brainstorm", "U");
    const std::vector<int> hand_before = { 56, 11, 41 };              // Cyclone, Curator, Tarn (Brainstorm is on the stack)
    const std::vector<int> library_before = { 38, 34, 2, 51, 60 };    // Remand on top, then Ponder, Brainstorm #2
    const std::vector<std::pair<int, std::string>> new_in_hand = { { 34, "Ponder" }, { 2, "Brainstorm" } };
    // The resolver notes the put-back (top first): Remand, Cyclone.
    oldl.NotePutBack("Brainstorm", { 38, 56 }, { "Remand", "Unpredictable Cyclone" });
    newl.NotePutBack("Brainstorm", { 38, 56 }, { "Remand", "Unpredictable Cyclone" });
    // The old ResolveStack tail: hand-diff draws, then FlushPutBack.
    const std::size_t mark_o = oldl.ActionMark();
    for (const auto& nc : new_in_hand) { oldl.LogDrawUnlessLogged(mark_o, nc.first, nc.second); }
    oldl.FlushPutBack(hand_before);
    // The new one.
    newl.LogResolutionDraws(newl.ActionMark(), hand_before, new_in_hand, library_before);
    oldl.CommitPhase(20, 20, {}, {});
    newl.CommitPhase(20, 20, {}, {});

    CHECK(oldl.Digest() == newl.Digest());   // log only
    const std::vector<std::string> want = {
        "T3 MAIN_1 CAST_SPELL Brainstorm",
        "T3 MAIN_1 DRAW Remand",
        "T3 MAIN_1 DRAW Ponder",
        "T3 MAIN_1 DRAW Brainstorm",
        "T3 MAIN_1 REVEAL Brainstorm (put back): Remand, Unpredictable Cyclone",
    };
    CHECK(newl.ActionLines() == want);
    // The old order, for the record: the put-back draw came last.
    const std::vector<std::string> was = oldl.ActionLines();
    REQUIRE(was.size() == 5);
    CHECK(was[1] == "T3 MAIN_1 DRAW Ponder");
    CHECK(was[3] == "T3 MAIN_1 DRAW Remand");
}

TEST_CASE("S10FIX-RULES 6: with a drawn card outside the pre-resolution library the old record order stands")
{
    GameLogger l(false);
    Begin(l);
    l.StartPhase(3, "MAIN_1");
    const std::vector<std::pair<int, std::string>> new_in_hand = { { 7, "Island" }, { 8, "Forest" } };
    l.LogResolutionDraws(l.ActionMark(), { 1 }, new_in_hand, /*library_before=*/{ 8 });   // #7 came from elsewhere
    l.CommitPhase(20, 20, {}, {});
    const std::vector<std::string> lines = l.ActionLines();
    REQUIRE(lines.size() == 2);
    CHECK(lines[0] == "T3 MAIN_1 DRAW Island");
    CHECK(lines[1] == "T3 MAIN_1 DRAW Forest");
}
