// s12fix-levers (logs/duel/s12fix-levers.md; set-11 A/B analysis part 2, logs/duel/set11-review/AB-analysis-2.md):
//   #43 cIW  -- a creature cycle under a live Cyclone keeps its main-phase use while the walk may stop on a hit the
//              end-step window declines (both Ulamogs).
//   #44 cPH  -- the Ponder hint gives no verdict with a known-bottomed live answer or a short opposing clock.
//   #45 bMK  -- any mana creature vs <= 2 lands; a Wave only with no fade counter; suspended burn honours the list.
//   #46 cPB  -- MTG_DUEL_CYC_PB_SHUFFLE: with a shuffle reachable, an Eldrazi's bucket keep need drops below Remand.
//   #42      -- MTG_DUEL_ENDSTEP_USE_TIE: an untap-restored option wins an exact race-key tie with pass.
//   #47      -- a blink-dodging opposing Parallax Wave is no single-target burn target; Searing Blaze's creature pins in
//              the threat order.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/DeckPrunes.h"
#include "ai/duel/InstantWindows.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelExchange.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void LvCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& LvDef(const std::string& name)
{
    LvCards();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card LvCard(const std::string& name, int number)
{
    Card c = LvDef(name).card;
    c.m_number = number;
    return c;
}
struct LvArm
{
    heurarm::Arm saved;
    LvArm() : saved(heurarm::t_arm) {}
    LvArm& Set(heurarm::Slot slot, int v) { heurarm::t_arm[static_cast<int>(slot)] = static_cast<std::int8_t>(v); return *this; }
    ~LvArm() { heurarm::t_arm = saved; }
};
Permanent& LvPut(GameState& s, const std::string& n, int num, int ctl, bool projection = false)
{
    Permanent p;
    p.card = LvCard(n, num);
    if (projection) { p.card.m_name = n + " (opp)"; p.def_absent = true; }
    p.controller_index = ctl;
    p.owner_index = ctl;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
// Player 0's main phase: `bf` ours, `hand`, `lib` (top first), `opp_bf` theirs.
GameState LvState(const std::vector<std::string>& bf, const std::vector<std::string>& hand,
                  const std::vector<std::string>& lib = {}, const std::vector<std::string>& opp_bf = {})
{
    LvCards();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    int num = 100;
    for (const std::string& n : bf) { LvPut(s, n, num++, 0); }
    for (const std::string& n : opp_bf) { LvPut(s, n, num++, 1); }
    for (const std::string& n : hand) { s.players[0].hand.push_back(LvCard(n, num++)); }
    std::vector<Card> l;
    for (const std::string& n : lib) { l.push_back(LvCard(n, num++)); }
    s.players[0].library.assign(l.begin(), l.end());
    return s;
}
std::vector<int> Firsts(const std::vector<FixedBurnPin>& v)
{
    std::vector<int> out;
    for (const FixedBurnPin& p : v) { out.push_back(p.first); }
    return out;
}
bool HasInt(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }

// A provider with Midrange Burn's must-kill list live (the MidrangeBurnDuel hooks with MTG_DUEL_MBURN_MUSTKILL on).
struct LvMustKill : GenericProvider
{
    bool RestrictsFixedBurnCreatureTargets() const override { return true; }
    bool FixedBurnCreatureTargetAdmitted(const GameState& s, int caster, const CardDefinition&, const Permanent& t) const override
    { return deckprune::BurnCreatureTargetAdmitted(s, caster, t); }
};
// A remover whose threat order reverses the opposing indices (stands in for DuelBase::ThreatOrderTargets).
struct LvReverseThreat : GenericProvider
{
    void ThreatOrderTargets(const GameState&, int, std::vector<int>& idx, bool) const override
    { std::reverse(idx.begin(), idx.end()); }
};
// A duel Cyclone side with the put-back bucket needs live (CycloneDuel::DuelPutBackBuckets with the lever on).
struct LvCycDuel : CycloneProvider
{
    bool DuelPutBackBuckets(const GameState&, int) const override { return true; }
};
}   // namespace

// ---- #43 ------------------------------------------------------------------------------------------------------------
TEST_CASE("s12fix-levers #43: the end-step window declines both Ulamogs, so a walk that may hit one keeps its main-phase use")
{
    heurarm::Clear();
    CHECK_FALSE(instwin::WalkHitEndStepCastable(LvDef("Ulamog, the Infinite Gyre")));
    CHECK_FALSE(instwin::WalkHitEndStepCastable(LvDef("Ulamog, the Ceaseless Hunger")));
    CHECK(instwin::WalkHitEndStepCastable(LvDef("Emrakul, the Aeons Torn")));
    CHECK(instwin::WalkHitEndStepCastable(LvDef("Street Wraith")));
    // Stompy__Cyclone__00 r6 seq78's shape: Cyclone out, Curator in hand, 1 Emrakul among many creatures (E1 fails),
    // an Ulamog reachable -> no equivalent end-step use (E4) -> the main-phase cycle stays.
    GameState s = LvState({ "Unpredictable Cyclone", "Island" }, { "Curator of Mysteries" },
                          { "Island", "Street Wraith", "Ulamog, the Infinite Gyre", "Emrakul, the Aeons Torn",
                            "Street Wraith", "Curator of Mysteries" });
    s.players[0].lands_played_this_turn = 1;   // no land-drop dig (E2)
    const CycloneWindowFacts f = CycloneInstantWindowFacts(s, 0, LvDef("Curator of Mysteries"), true);
    CHECK_FALSE(f.win_now);
    CHECK_FALSE(f.end_step_offers);
    std::vector<std::string> names = { "Curator of Mysteries" };
    CHECK_FALSE(CycloneInstantWindowCycleFilter(s, 0, names));
    CHECK(names.size() == 1);
    // A KNOWN castable first creature (a Street Wraith on top): the end step takes the same walk -> deferred, as before.
    GameState k = s;
    k.players[0].library.NoteKnownAt(0);
    k.players[0].library.NoteKnownAt(1);
    const CycloneWindowFacts fk = CycloneInstantWindowFacts(k, 0, LvDef("Curator of Mysteries"), true);
    CHECK(fk.end_step_offers);
    names = { "Curator of Mysteries" };
    CHECK(CycloneInstantWindowCycleFilter(k, 0, names));
    CHECK(names.empty());
    // No window-declined creature left in the library: deferred (the prunes-cyc test's own shape).
    GameState none = LvState({ "Unpredictable Cyclone", "Island" }, { "Street Wraith" },
                             { "Curator of Mysteries", "Emrakul, the Aeons Torn", "Curator of Mysteries", "Street Wraith" });
    CHECK(CycloneInstantWindowFacts(none, 0, LvDef("Street Wraith"), true).end_step_offers);
}

// ---- #44 ------------------------------------------------------------------------------------------------------------
TEST_CASE("s12fix-levers #44: the Ponder hint is distrusted with a known-bottomed live answer or a short opposing clock")
{
    heurarm::Clear();
    const std::vector<Card> look = { LvCard("Brainstorm", 900), LvCard("Island", 901), LvCard("Emrakul, the Aeons Torn", 902) };
    // Stompy__Cyclone__00 r3 seq29's shape: a Toxic Deluge bottomed at the mulligan, Priest + Llanowar on the other side.
    GameState s = LvState({ "Island", "Island", "Mountain" }, { "Long-Term Plans", "Ponder", "Unpredictable Cyclone" },
                          { "Island", "Mountain", "Street Wraith", "Toxic Deluge" },
                          { "Forest", "Forest", "Priest of Titania", "Llanowar Elves" });
    s.players[0].life = 19;
    s.players[0].library.NoteBottomed();   // the Deluge (the last card) is known
    CHECK(CycPonderHintDistrusted(s, 0, look));
    static const CycloneProvider cyc;
    CHECK(cyc.PonderHintVerdict(s, 0, look) == -1);
    // A live Deluge already in hand: nothing to recover.
    GameState held = s;
    held.players[0].hand.push_back(LvCard("Toxic Deluge", 950));
    CHECK_FALSE(CycPonderHintDistrusted(held, 0, look));
    // No opposing creature: the Deluge is not live.
    GameState empty = LvState({ "Island" }, { "Ponder" }, { "Island", "Toxic Deluge" }, { "Forest", "Forest" });
    empty.players[0].library.NoteBottomed();
    CHECK_FALSE(CycPonderHintDistrusted(empty, 0, look));
    // Nothing bottomed: not distrusted (2 power vs 19 life is no short clock).
    GameState plain = s;
    {
        const std::vector<Card> pl = { LvCard("Island", 960), LvCard("Toxic Deluge", 961) };
        plain.players[0].library.assign(pl.begin(), pl.end());
    }
    CHECK_FALSE(CycPonderHintDistrusted(plain, 0, look));
    // A short clock: opposing power x 2 >= our life.
    GameState clock = LvState({ "Island" }, { "Ponder" }, { "Island" },
                              { "Forest", "Craterhoof Behemoth" });
    clock.players[0].life = 10;
    CHECK(CycPonderHintDistrusted(clock, 0, look));
}

// ---- #45 ------------------------------------------------------------------------------------------------------------
TEST_CASE("s12fix-levers #45: any mana creature vs <= 2 lands; a Wave only without fade counters; suspend honours the list")
{
    heurarm::Clear();
    GameState st = LvState({ "Mountain" }, {}, {}, {});
    LvPut(st, "Forest", 201, 1, true);
    LvPut(st, "Forest", 202, 1, true);
    const Permanent elf1 = LvPut(st, "Llanowar Elves", 203, 1, true);
    const Permanent elf2 = LvPut(st, "Fyndhorn Elves", 204, 1, true);
    // Stompy__MBurn__00 r3 seq25: 2 dorks + 2 Forests -- both now admitted (the old clause admitted only a lone dork).
    CHECK(deckprune::BurnCreatureTargetAdmitted(st, 0, elf1));
    CHECK(deckprune::BurnCreatureTargetAdmitted(st, 0, elf2));
    LvPut(st, "Forest", 205, 1, true);
    CHECK_FALSE(deckprune::BurnCreatureTargetAdmitted(st, 0, elf1));   // a third land ends it
    // Parallax Wave: admitted only with no fade counter.
    GameState ee = LvState({ "Mountain" }, {}, {}, {});
    Permanent& wave = LvPut(ee, "Parallax Wave", 301, 1, true);
    wave.is_animated = true;
    wave.fade_counters = 0;
    CHECK(deckprune::BurnCreatureTargetAdmitted(ee, 0, wave));
    wave.fade_counters = 3;
    CHECK_FALSE(deckprune::BurnCreatureTargetAdmitted(ee, 0, wave));
    const Permanent silver = LvPut(ee, "Silvergill Adept", 302, 1, true);
    CHECK_FALSE(deckprune::BurnCreatureTargetAdmitted(ee, 0, silver));
    // Suspended Rift Bolt (MBurn__Stompy__01 seq31): 3 lands + 2 Fyndhorn + Priest -- the elves are refused, Priest (on
    // the list) and face stay.
    static const LvMustKill mk;
    GameState sb = LvState({ "Mountain" }, {}, {}, {});
    sb.m_provider = &mk;
    for (int i = 0; i < 3; ++i) { LvPut(sb, "Forest", 400 + i, 1, true); }
    LvPut(sb, "Fyndhorn Elves", 410, 1, true);
    LvPut(sb, "Fyndhorn Elves", 411, 1, true);
    LvPut(sb, "Priest of Titania", 412, 1, true);
    const std::vector<int> all = Firsts(FixedBurnCandidates(sb, 0, LvDef("Rift Bolt"), false, /*all_legal=*/true));
    CHECK(HasInt(all, 410));   // the all-legal list itself is unchanged
    const std::vector<int> sus = Firsts(SuspendBurnCandidates(sb, 0, LvDef("Rift Bolt")));
    CHECK(HasInt(sus, 0));
    CHECK(HasInt(sus, 412));
    CHECK_FALSE(HasInt(sus, 410));
    CHECK_FALSE(HasInt(sus, 411));
    // A goldfish provider (no restriction): the suspend menu is the all-legal list.
    GameState gold = sb;
    gold.m_provider = nullptr;
    CHECK(Firsts(SuspendBurnCandidates(gold, 0, LvDef("Rift Bolt"))) == all);
}

// ---- #46 ------------------------------------------------------------------------------------------------------------
TEST_CASE("s12fix-levers #46: MTG_DUEL_CYC_PB_SHUFFLE -- a reachable shuffle drops an Eldrazi's bucket keep need below Remand")
{
    heurarm::Clear();
    static const LvCycDuel duel;
    static const CycloneProvider gold;
    GameState s = LvState({ "Island", "Island" },
                          { "Scalding Tarn", "Ulamog, the Ceaseless Hunger", "Remand", "Brainstorm" });
    s.players[0].lands_played_this_turn = 0;   // the fetch can be played and cracked after the cantrip
    s.m_provider = &duel;
    auto need_of = [&](const GameState& g, const std::string& name)
    {
        CantripReadiness r;
        REQUIRE(ResolveProvider(g).CantripReadinessOf(g, 0, r));
        for (std::size_t i = 0; i < g.players[0].hand.size(); ++i)
        { if (g.players[0].hand[i].m_name.str() == name) { return r.keep_need[i]; } }
        return -1;
    };
    {
        LvArm a;
        a.Set(heurarm::DUEL_CYC_PB_SHUFFLE, 0);
        CHECK_FALSE(CyclonePbShuffleLive(s, 0));
        CHECK(need_of(s, "Ulamog, the Ceaseless Hunger") > need_of(s, "Remand"));   // the bucket order: Eldrazi kept
    }
    LvArm a;
    a.Set(heurarm::DUEL_CYC_PB_SHUFFLE, 1);
    CHECK(CyclonePbShuffleLive(s, 0));
    CHECK(need_of(s, "Ulamog, the Ceaseless Hunger") == kCycPbShuffleEldraziNeed);
    CHECK(need_of(s, "Ulamog, the Ceaseless Hunger") < need_of(s, "Remand"));
    // No shuffle reachable (the land drop made): the bucket order stands.
    GameState made = s;
    made.players[0].lands_played_this_turn = 1;
    CHECK(need_of(made, "Ulamog, the Ceaseless Hunger") > need_of(made, "Remand"));
    // A goldfish side: never live.
    GameState g = s;
    g.m_provider = &gold;
    CHECK_FALSE(CyclonePbShuffleLive(g, 0));
    // The two cPB levers are separate per-job slots (the split arms of the next A/B).
    CHECK(std::string(heurarm::Name(heurarm::DUEL_CYC_PB_BUCKETS)) == "MTG_DUEL_CYC_PB_BUCKETS");
    CHECK(std::string(heurarm::Name(heurarm::DUEL_DELUGE_PRESSURE)) == "MTG_DUEL_DELUGE_PRESSURE");
    CHECK(std::string(heurarm::Name(heurarm::DUEL_CYC_PB_SHUFFLE)) == "MTG_DUEL_CYC_PB_SHUFFLE");
    CHECK(std::string(heurarm::Name(heurarm::DUEL_ENDSTEP_USE_TIE)) == "MTG_DUEL_ENDSTEP_USE_TIE");
}

// ---- #42 ------------------------------------------------------------------------------------------------------------
TEST_CASE("s12fix-levers #42: an untap-restored option takes an exact race-key tie with pass, nothing else")
{
    using duel::exch::Cand;
    using duel::FovScore;
    auto score = [](int tier, int board)
    {
        FovScore f;
        f.outcome = 1;
        f.leaf.tier = tier;
        f.leaf.board = board;
        return f;
    };
    // Cyclone__Merfolk__01 r5 seq69: pass 8/0/16/0/8000/353 vs Vial -> Hexcatcher .../403 (race keys equal).
    std::vector<Cand> cands(3);
    cands[1].act = 0;   // "Aether Vial -> Vodalian Hexcatcher" (untap-restored)
    cands[2].act = 1;   // "Lightning Bolt -> face" (spends a card)
    std::vector<FovScore> vals = { score(16, 353), score(16, 403), score(16, 500) };
    auto untap = [](int act) { return act == 0; };
    CHECK(duel::exch::UntapUseTiePick(cands, vals, 0, untap) == 1);
    // Rule off (no predicate), or the selection did not keep pass: nothing.
    CHECK(duel::exch::UntapUseTiePick(cands, vals, 0, {}) == 0);
    CHECK(duel::exch::UntapUseTiePick(cands, vals, 2, untap) == 0);
    // Below pass in the full order: not taken. Better on the race keys: the ordinary selection's business, not this rule's.
    vals[1] = score(16, 300);
    CHECK(duel::exch::UntapUseTiePick(cands, vals, 0, untap) == 0);
    vals[1] = score(17, 353);
    CHECK(duel::exch::UntapUseTiePick(cands, vals, 0, untap) == 0);
    // An exact full tie is taken too (pass would otherwise keep it).
    vals[1] = score(16, 353);
    CHECK(duel::exch::UntapUseTiePick(cands, vals, 0, untap) == 1);
}

// ---- #47 ------------------------------------------------------------------------------------------------------------
TEST_CASE("s12fix-levers #47: a blink-dodging opposing Wave is no single-target burn target; Blaze pins in threat order")
{
    heurarm::Clear();
    // EE__MBurn__01 r5 seq80's shape: an animated Wave with fade counters under Opalescence.
    GameState s = LvState({ "Mountain", "Mountain" }, {}, {}, {});
    Permanent& wave = LvPut(s, "Parallax Wave", 700030, 1, true);
    wave.is_animated = true;
    wave.fade_counters = 4;
    Permanent& pres = LvPut(s, "Enchantress's Presence", 700008, 1, true);
    pres.is_animated = true;
    CHECK(BurnTargetBlinkDodges(s, 0, s.battlefield[2]));
    CHECK_FALSE(BurnTargetBlinkDodges(s, 0, s.battlefield[3]));
    const std::vector<int> fb = Firsts(FixedBurnCandidates(s, 0, LvDef("Fireblast")));
    CHECK(HasInt(fb, 0));
    CHECK(HasInt(fb, 700008));
    CHECK_FALSE(HasInt(fb, 700030));
    CHECK_FALSE(HasInt(Firsts(SuspendBurnCandidates(s, 0, LvDef("Rift Bolt"))), 700030));
    // Searing Blaze keeps it (its player half resolves; it needs a creature target).
    bool blaze_wave = false;
    for (const FixedBurnPin& p : FixedBurnCandidates(s, 0, LvDef("Searing Blaze"))) { if (p.second == 700030) { blaze_wave = true; } }
    CHECK(blaze_wave);
    // No fade counter left: it cannot dodge. A card exiled "until it leaves": forcing it to leave matters -> kept.
    GameState zero = s;
    zero.battlefield[2].fade_counters = 0;
    CHECK(HasInt(Firsts(FixedBurnCandidates(zero, 0, LvDef("Fireblast"))), 700030));
    GameState linked = s;
    Card ex = LvCard("Monastery Swiftspear", 28);
    ex.m_staged_expiry = -0x40000000 - (2 * 30);   // kExileUntilLeavesBase - (2 * source + owner 0)
    linked.exile.push_back(ex);
    REQUIRE(CardIsExileUntilLeaves(linked.exile.back()));
    CHECK(HasInt(Firsts(FixedBurnCandidates(linked, 0, LvDef("Fireblast"))), 700030));

    // Blaze order (Merfolk__MBurn__01 r3 seq44): the remover's threat order decides which tied pin comes first.
    GameState m = LvState({ "Mountain", "Mountain" }, {}, {}, {});
    LvPut(m, "Silvergill Adept", 700040, 1, true);
    LvPut(m, "Master of the Pearl Trident", 700026, 1, true);
    LvPut(m, "Lord of Atlantis", 700021, 1, true);
    auto first_creature = [&](const GameState& g)
    {
        for (const FixedBurnPin& p : FixedBurnCandidates(g, 0, LvDef("Searing Blaze"))) { if (p.second > 0) { return p.second; } }
        return -1;
    };
    CHECK(first_creature(m) == 700040);   // a goldfish provider: battlefield order, unchanged
    static const LvReverseThreat rev;
    m.m_provider = &rev;
    CHECK(first_creature(m) == 700021);   // the remover's order (here: reversed) leads
    const std::size_t n_gold = [&] { GameState g = m; g.m_provider = nullptr; return FixedBurnCandidates(g, 0, LvDef("Searing Blaze")).size(); }();
    CHECK(FixedBurnCandidates(m, 0, LvDef("Searing Blaze")).size() == n_gold);   // an order only: nothing removed
}
