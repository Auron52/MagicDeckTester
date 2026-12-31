// prunes-cyc (USER prune rulings 2026-12-31, items 4/5/6/12; logs/duel/prunes-cyc.md). Every lever DEFAULT OFF.
//   item 1: MTG_DUEL_RETURN_COUNTER_TOP -- a returning counter (Remand) strikes only a forecast turn's top-threat cast:
//           opresp::ReturnCounterThreatScore (lethal fixed burn, then mana value, then the declared tier) and
//           duel::hold::TopReturnCounterIndex (the highest, ties earliest).
//   item 2: MTG_DUEL_DELUGE_PRESSURE (the Deluge read counts creature power vs a life-pressure deck) and
//           MTG_DUEL_CYC_PB_BUCKETS (a duel side's keep needs from the bucket model; goldfish never).
//   item 3: MTG_CYCLONE_KEEP_LAST_CYCLONE -- the only Cyclone in hand is no cycle source while none is on the battlefield.
//   item 4: MTG_DUEL_INSTANT_WINDOWS -- the shared instant-window category (ai/duel/InstantWindows.h) and Cyclone's facts.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/CycloneDuel.h"
#include "ai/duel/InstantWindows.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"   // PrintedSpellManaValue
#include "duel/DuelHold.h"

#include <string>
#include <vector>

namespace
{
void PcCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card PcCard(const std::string& name, int number)
{
    PcCards();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
const CardDefinition& PcDef(const std::string& name)
{
    PcCards();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
}
struct PcArm
{
    heurarm::Arm saved;
    PcArm() : saved(heurarm::t_arm) {}
    PcArm& Set(heurarm::Slot slot, int v) { heurarm::t_arm[static_cast<int>(slot)] = static_cast<std::int8_t>(v); return *this; }
    ~PcArm() { heurarm::t_arm = saved; }
};
void PcPut(GameState& s, const std::string& n, int num, int ctl, bool tapped = false)
{
    Permanent p;
    p.card = PcCard(n, num);
    p.controller_index = ctl;
    p.owner_index = ctl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}
// Player 0's main phase: `bf` ours, `hand`, `lib` (top first), `opp_bf` theirs.
GameState PcState(const std::vector<std::string>& bf, const std::vector<std::string>& hand,
                  const std::vector<std::string>& lib = {}, const std::vector<std::string>& opp_bf = {})
{
    PcCards();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    int num = 100;
    for (const std::string& n : bf) { PcPut(s, n, num++, 0); }
    for (const std::string& n : opp_bf) { PcPut(s, n, num++, 1); }
    for (const std::string& n : hand) { s.players[0].hand.push_back(PcCard(n, num++)); }
    std::vector<Card> l;
    for (const std::string& n : lib) { l.push_back(PcCard(n, num++)); }
    s.players[0].library.assign(l.begin(), l.end());
    return s;
}
// A spell of `name` cast by player 0 (the forecast side in the walk's mirror) at player 1 (`life`).
StackEntry PcSpell(const std::string& name, int x = 0)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = PcCard(name, 900);
    e.controller_index = 0;
    if (x > 0) { e.chosen_x = x; }
    return e;
}
// A declared tier for one name (the owner layer's read), every other card 0.
struct PcTiers : GenericProvider
{
    std::string name;
    int tier = 0;
    int ThreatTier(const GameState& s, int perm_index, const ThreatCtx&) const override
    {
        return s.battlefield[static_cast<std::size_t>(perm_index)].card.m_name.str() == name ? tier : 0;
    }
};
}   // namespace

TEST_CASE("prunes-cyc item 1: the top threat index -- highest score, ties keep the earliest, -1 is never picked")
{
    CHECK(duel::hold::TopReturnCounterIndex({}) == -1);
    CHECK(duel::hold::TopReturnCounterIndex({ -1, -1 }) == -1);
    CHECK(duel::hold::TopReturnCounterIndex({ 8, 48, 24 }) == 1);
    CHECK(duel::hold::TopReturnCounterIndex({ 24, 24, 8 }) == 0);
    CHECK(duel::hold::TopReturnCounterIndex({ -1, 8, -1, 16 }) == 3);
}

TEST_CASE("prunes-cyc item 1: the returning-counter score -- mana value first, the declared tier second, lethal burn above all")
{
    GameState s = PcState({}, {});
    s.players[1].life = 20;
    // Mana value first: a 6-drop over a 1-drop ("they can replay cheap spells").
    const int bolt = opresp::ReturnCounterThreatScore(s, PcSpell("Lightning Bolt"), nullptr, nullptr);
    const int blast = opresp::ReturnCounterThreatScore(s, PcSpell("Fireblast"), nullptr, nullptr);
    CHECK(blast > bolt);
    CHECK(bolt == 8 * PrintedSpellManaValue(PcDef("Lightning Bolt")));
    // Lethal fixed burn at the responder outranks everything.
    s.players[1].life = 3;
    CHECK(opresp::LethalFixedBurnAt(s, PcSpell("Lightning Bolt")));
    CHECK(opresp::ReturnCounterThreatScore(s, PcSpell("Lightning Bolt"), nullptr, nullptr)
          > opresp::ReturnCounterThreatScore(s, PcSpell("Emrakul, the Aeons Torn"), nullptr, nullptr));
    s.players[1].life = 20;
    CHECK_FALSE(opresp::LethalFixedBurnAt(s, PcSpell("Lightning Bolt")));
    // The declared tier breaks a mana-value tie between two permanents (never overturns mana value).
    PcTiers t;
    t.name = "Parallax Wave";
    t.tier = 3 * DecisionProvider::kThreatTierStep;
    const int wave = opresp::ReturnCounterThreatScore(s, PcSpell("Parallax Wave"), &t, nullptr);
    CHECK(wave == 8 * PrintedSpellManaValue(PcDef("Parallax Wave")) + 3);
    // Parallax Wave is {2}{W}{W} = MV 4 (int13j fix: the test assumed MV 3). Opalescence (MV 4, undeclared here) ties
    // it on mana value and loses on the tier; a higher mana value (Craterhoof, MV 8) beats the declared T1 Wave.
    CHECK(opresp::ReturnCounterThreatScore(s, PcSpell("Opalescence"), &t, nullptr) < wave);
    CHECK(opresp::ReturnCounterThreatScore(s, PcSpell("Craterhoof Behemoth"), &t, nullptr) > wave);
}

TEST_CASE("prunes-cyc item 2: MTG_DUEL_DELUGE_PRESSURE -- a life-pressure opponent's creature power makes Deluge live")
{
    heurarm::Clear();
    duelprov::OpponentProfile burn;
    burn.pressures_life = true;
    burn.creature_cards = 7;
    duelprov::OpponentProfile quiet = burn;
    quiet.pressures_life = false;
    // Grim Lavamancer on three Mountains (S10__MBurn__Cyclone__01 seq 41 / 47): 1 mana over 3 lands reads DEAD.
    GameState s = PcState({ "Island" }, { "Toxic Deluge" }, {}, { "Mountain", "Mountain", "Mountain", "Grim Lavamancer" });
    {
        PcArm a;
        a.Set(heurarm::DUEL_DELUGE_PRESSURE, 0);
        CHECK(CycloneDuel::ReadDelugePower(s, 0, burn).level == 0);
    }
    {
        PcArm a;
        a.Set(heurarm::DUEL_DELUGE_PRESSURE, 1);
        const CycloneDuel::DelugeRead r = CycloneDuel::ReadDelugePower(s, 0, burn);
        CHECK(r.pressure_power == 1);
        CHECK(r.level == 1);
        CHECK(CycloneDuel::ReadDelugePower(s, 0, quiet).level == 0);   // the pressure read is Burn-class only
        GameState w = PcState({ "Island" }, {}, {}, { "Mountain", "Mountain", "Mountain", "Grim Lavamancer",
                                                      "Monastery Swiftspear", "Monastery Swiftspear" });
        CHECK(CycloneDuel::ReadDelugePower(w, 0, burn).level == 2);   // 3 power: TOP
        GameState e = PcState({ "Island" }, {}, {}, { "Mountain", "Mountain" });
        CHECK(CycloneDuel::ReadDelugePower(e, 0, burn).level == 0);   // no creature: unchanged
    }
}

TEST_CASE("prunes-cyc item 2: MTG_DUEL_CYC_PB_BUCKETS never turns the bucket keep needs on for a goldfish side")
{
    heurarm::Clear();
    static const CycloneProvider gold;
    GameState s = PcState({ "Island" }, { "Remand", "Island" });
    s.m_provider = &gold;
    PcArm a;
    a.Set(heurarm::DUEL_CYC_PB_BUCKETS, 1).Set(heurarm::CYCLONE_BUCKET_KEEPNEED, 0);
    CHECK_FALSE(gold.DuelPutBackBuckets(s, 0));
    CHECK_FALSE(CycloneBucketKeepNeedLive(s, 0));
    a.Set(heurarm::CYCLONE_BUCKET_KEEPNEED, 1);
    CHECK(CycloneBucketKeepNeedLive(s, 0) == CycloneBucketKeepNeedOn());
}

TEST_CASE("prunes-cyc item 3: the last Cyclone is not cycled while none is on the battlefield")
{
    heurarm::Clear();
    const std::vector<std::string> names0 = { "Street Wraith", "Unpredictable Cyclone" };
    GameState one = PcState({ "Island", "Mountain" }, { "Unpredictable Cyclone", "Street Wraith" });
    {
        PcArm a;
        a.Set(heurarm::CYCLONE_KEEP_LAST_CYCLONE, 0);
        std::vector<std::string> n = names0;
        CHECK_FALSE(CycloneDropLastCycloneCycle(one, 0, n));   // lever off: nothing dropped
        CHECK(n == names0);
    }
    PcArm a;
    a.Set(heurarm::CYCLONE_KEEP_LAST_CYCLONE, 1);
    std::vector<std::string> n = names0;
    CHECK(CycloneDropLastCycloneCycle(one, 0, n));             // S10__MBurn__Cyclone__00 seq 34-37's shape
    CHECK(n == std::vector<std::string>{ "Street Wraith" });
    // Two in hand: neither is the last.
    GameState two = PcState({ "Island" }, { "Unpredictable Cyclone", "Unpredictable Cyclone", "Street Wraith" });
    n = names0;
    CHECK_FALSE(CycloneDropLastCycloneCycle(two, 0, n));
    // One on the battlefield: cycling the spare stays searched (the USER's removal-insurance doubt).
    GameState out = PcState({ "Island", "Unpredictable Cyclone" }, { "Unpredictable Cyclone", "Street Wraith" });
    n = names0;
    CHECK_FALSE(CycloneDropLastCycloneCycle(out, 0, n));
    CHECK(n == names0);
}

TEST_CASE("prunes-cyc item 4: the walk's hit chance reads known positions, then the library's contents")
{
    auto creature = [](const CardDefinition& d) { return d.card.IsCreature(); };
    auto extra = [](const CardDefinition& d) { return d.params.cast_trigger_extra_turns > 0; };
    bool (*stop)(const CardDefinition&) = creature;
    bool (*want)(const CardDefinition&) = extra;
    // Unknown order: 1 Emrakul among 3 creatures -> 1/3.
    GameState s = PcState({}, {}, { "Island", "Curator of Mysteries", "Mountain", "Emrakul, the Aeons Torn", "Street Wraith" });
    CHECK(instwin::WalkHitChance(s, 0, stop, want) == doctest::Approx(1.0 / 3.0));
    // A KNOWN Emrakul on top: certain. A known Curator on top: none.
    GameState k = PcState({}, {}, { "Emrakul, the Aeons Torn", "Curator of Mysteries", "Street Wraith" });
    k.players[0].library.NoteKnownAt(0);
    CHECK(instwin::WalkHitChance(k, 0, stop, want) == doctest::Approx(1.0));
    GameState c = PcState({}, {}, { "Curator of Mysteries", "Emrakul, the Aeons Torn" });
    c.players[0].library.NoteKnownAt(0);
    CHECK(instwin::WalkHitChance(c, 0, stop, want) == doctest::Approx(0.0));
    // A known land on top is walked past; the rest is the contents' share.
    GameState l = PcState({}, {}, { "Island", "Emrakul, the Aeons Torn", "Curator of Mysteries" });
    l.players[0].library.NoteKnownAt(0);
    CHECK(instwin::WalkHitChance(l, 0, stop, want) == doctest::Approx(0.5));
}

TEST_CASE("prunes-cyc item 4: the shared category's premise and exceptions")
{
    // Brainstorm is in scope (an end-step draw), Ponder is not (a sorcery: no other window).
    CHECK(instwin::InScope(PcDef("Brainstorm"), instwin::Use::InstantCast));
    CHECK_FALSE(instwin::InScope(PcDef("Ponder"), instwin::Use::InstantCast));
    CHECK(instwin::InScope(PcDef("Street Wraith"), instwin::Use::Cycle));
    instwin::Facts none;
    // A land in hand, land drop open: no exception -> restricted.
    GameState s = PcState({ "Island", "Island" }, { "Brainstorm", "Island" });
    s.players[0].lands_played_this_turn = 0;
    CHECK_FALSE(instwin::AdmitOwnTurnUse(s, 0, PcDef("Brainstorm"), instwin::Use::InstantCast, none));
    // E2: the land drop is open and no land is in hand.
    GameState dig = PcState({ "Island", "Island" }, { "Brainstorm", "Remand" });
    dig.players[0].lands_played_this_turn = 0;
    CHECK(instwin::LandDropDig(dig, 0));
    CHECK(instwin::AdmitOwnTurnUse(dig, 0, PcDef("Brainstorm"), instwin::Use::InstantCast, none));
    // E1 win-now and E4 no end-step route admit; the opponent's turn and an out-of-scope card are never restricted.
    instwin::Facts win;
    win.win_now = true;
    CHECK(instwin::AdmitOwnTurnUse(s, 0, PcDef("Brainstorm"), instwin::Use::InstantCast, win));
    instwin::Facts noroute;
    noroute.end_step_offers = false;
    CHECK(instwin::AdmitOwnTurnUse(s, 0, PcDef("Street Wraith"), instwin::Use::Cycle, noroute));
    CHECK(instwin::AdmitOwnTurnUse(s, 0, PcDef("Ponder"), instwin::Use::InstantCast, none));
    GameState opp = s;
    opp.active_player_index = 1;
    CHECK(instwin::AdmitOwnTurnUse(opp, 0, PcDef("Brainstorm"), instwin::Use::InstantCast, none));
}

TEST_CASE("prunes-cyc item 4: Cyclone's cycle facts -- a decent chance at Emrakul under a live Cyclone is win-now")
{
    heurarm::Clear();
    // Cyclone out, 1 Emrakul among 2 creatures: 1/2 >= 1/3 -> win-now; 1 among 4 -> not (deferred to the end step).
    GameState hi = PcState({ "Unpredictable Cyclone", "Island" }, { "Street Wraith" },
                           { "Island", "Emrakul, the Aeons Torn", "Curator of Mysteries", "Mountain" });
    CHECK(CycloneInstantWindowFacts(hi, 0, PcDef("Street Wraith"), true).win_now);
    GameState lo = PcState({ "Unpredictable Cyclone", "Island" }, { "Street Wraith" },
                           { "Curator of Mysteries", "Emrakul, the Aeons Torn", "Curator of Mysteries", "Street Wraith" });
    const CycloneWindowFacts f = CycloneInstantWindowFacts(lo, 0, PcDef("Street Wraith"), true);
    CHECK_FALSE(f.win_now);
    CHECK(f.end_step_offers);
    std::vector<std::string> names = { "Street Wraith" };
    lo.players[0].lands_played_this_turn = 1;   // drop made: no land-drop dig
    CHECK(CycloneInstantWindowCycleFilter(lo, 0, names));
    CHECK(names.empty());
    // No Cyclone out: the end step offers no cycle (MTG_DUEL_CYCLE_NEEDS_REPLACER, DEFAULT ON) -> no restriction.
    GameState none = PcState({ "Island" }, { "Street Wraith" }, { "Island", "Curator of Mysteries" });
    CHECK_FALSE(CycloneInstantWindowFacts(none, 0, PcDef("Street Wraith"), true).end_step_offers);
}
