// SET7 FIX GROUP v12 (logs/duel/s7fix-v12.md): the FAILs and new misplays found verifying the int12d build.
//   1  Spreading Seas resolving in the EXECUTOR: EffectHandler::EnterBattlefield's land-type sweep ran before the Aura
//      was attached, filed the unattached Seas as an orphan, skipped its draw, and the caller attached the permanent
//      that was then last (an opposing Parallax Wave projection) to the Forest (S7__Merfolk__EE__02 r6 seq 91).
//   2  The defender-hand hook (core/DuelHooks.h g_defender_hand) returned null in every duel whose active list holds no
//      hand reader: the forecast recorded its dealt hand only for the hidden-hand readers (S7__EE__Stompy__01 r4).
//   3  Cyclone's put-back (S7__MBurn__Cyclone__00 T4 seq 44): the go-off estimate ignored the floating Song mana (k = 1
//      at a resolution about to cast the Cyclone), and with no Eldrazi held the plan admission left the JUNK pair alone
//      -- a Street Wraith on top of this turn's walk. The walk-safe JUNK plan widens the admission.
//   4  FSLineWin's first-kill return committed a value-costing lethal plan (Parallax Wave exiling our own Wave) before
//      the cast-nothing plans, which never carry wins_this_turn (S7__EE__MBurn__00 r6 seq 106).
//   5  DefenderLeaf raced this turn's until-end-of-turn pumps (three prowess triggers on a Swiftspear) on every future
//      turn (S7__MBurn__EE__02 r3 seq 39-40).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void V12LoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState V12Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 6;
    duel::PrepareDuelState(s);
    return s;
}

Card V12Card(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

Permanent& V12Real(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = V12Card(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int V12Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
}   // namespace

TEST_CASE("v12 item 1: the executor resolves Spreading Seas onto the Sprawls' Forest -- attached, draws, Sprawls die, "
          "no other permanent is attached")
{
    V12LoadCards();
    // EE's r6 board (S7__Merfolk__EE__02 seq 91): Forest #17 with two Utopia Sprawls, Opalescence, Sterling Grove, and a
    // Parallax Wave LAST on the battlefield (the permanent the old code attached to the Forest).
    GameState ee = V12Fresh();
    V12Real(ee, "Forest", 17);
    V12Real(ee, "Utopia Sprawl", 45).aura_attached_to = 17;
    V12Real(ee, "Temple Garden", 44);
    V12Real(ee, "Opalescence", 26);
    V12Real(ee, "Utopia Sprawl", 48).aura_attached_to = 17;
    V12Real(ee, "Sterling Grove", 36);
    V12Real(ee, "Parallax Wave", 30);

    GameState mer = V12Fresh();
    V12Real(mer, "Island", 14);
    mer.players[0].library.push_back(V12Card("Island", 70));
    mer.players[0].library.push_back(V12Card("Island", 71));
    (void)duel::Project(mer, duel::Snapshot(ee));
    const int forest = duel::kProjBase + 17;
    REQUIRE(V12Find(mer, forest) >= 0);
    REQUIRE(V12Find(mer, duel::kProjBase + 45) >= 0);
    REQUIRE(V12Find(mer, duel::kProjBase + 30) >= 0);
    const std::size_t hand0 = mer.players[0].hand.size();
    const std::size_t lib0  = mer.players[0].library.size();

    // The Seas is a legal target at the cast (CR 601.2c) ...
    const CardDefinition* seas = CardDatabase::Instance().Lookup("Spreading Seas");
    REQUIRE(seas != nullptr);
    const std::vector<int> legal = LegalEnchantTargets(mer, 0, seas->params);
    REQUIRE(std::find(legal.begin(), legal.end(), forest) != legal.end());

    // ... and resolves (CR 608.2b agrees: the same predicate holds at resolution).
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = V12Card("Spreading Seas", 46);
    e.controller_index = 0;
    e.enchant_target   = forest;
    EffectHandler::Resolve(mer, e, *seas);

    const int si = V12Find(mer, 46);
    REQUIRE(si >= 0);                                                          // on the battlefield, not the graveyard
    CHECK(mer.battlefield[static_cast<std::size_t>(si)].aura_attached_to == forest);
    CHECK(mer.players[0].hand.size() == hand0 + 1);                            // its enters trigger drew
    CHECK(mer.players[0].library.size() == lib0 - 1);
    CHECK(V12Find(mer, duel::kProjBase + 45) < 0);                             // "Enchant Forest" on an Island (704.5m)
    CHECK(V12Find(mer, duel::kProjBase + 48) < 0);
    for (const Permanent& p : mer.battlefield)                                 // nothing else got attached to the land
    {
        if (p.card.m_number == 46) { continue; }
        CHECK_MESSAGE(p.aura_attached_to != forest, p.card.m_name.str(), " attached to the Forest");
    }
    const int wi = V12Find(mer, duel::kProjBase + 30);
    REQUIRE(wi >= 0);
    CHECK(mer.battlefield[static_cast<std::size_t>(wi)].aura_attached_to == 0);
}

TEST_CASE("v12 item 2: the defender-hand model reads the dealt hand of every main forecast, hand reader or not")
{
    V12LoadCards();
    REQUIRE(duelhook::g_defender_hand != nullptr);   // DuelChannel.cpp registers DefenderHandForModel
    GameState s = V12Fresh();
    s.turn_number = 4;
    duel::Forecast fc;
    fc.base_turn = 4;
    fc.det_hand = { V12Card("Force of Vigor", 5), V12Card("Force of Vigor", 6), V12Card("Utopia Sprawl", 7) };
    const duel::Forecast* old = duel::t_lookahead.forecast;
    duel::t_lookahead.forecast = &fc;

    // Recorded, no hand reader on the other side (det_hand_on false, as MakeForecast leaves it without `hh`): read.
    fc.det_hand_dealt = true;
    fc.det_hand_on = false;
    const std::vector<Card>* h = duelhook::g_defender_hand(s);
    REQUIRE(h != nullptr);
    CHECK(h->size() == 3);
    // Another turn than the forecast's: nothing (the hook's own-turn rule is unchanged).
    s.turn_number = 5;
    CHECK(duelhook::g_defender_hand(s) == nullptr);
    s.turn_number = 4;
    // Never recorded: nothing.
    fc.det_hand_dealt = false;
    CHECK(duelhook::g_defender_hand(s) == nullptr);
    // The hidden-hand route alone still reads (unit tests and old forecasts set only det_hand_on).
    fc.det_hand_on = true;
    CHECK(duelhook::g_defender_hand(s) != nullptr);

    duel::t_lookahead.forecast = old;
}

namespace
{
const CycloneProvider& V12Cyc() { static const CycloneProvider cp; return cp; }

struct V12Arm
{
    heurarm::Arm saved;
    V12Arm() : saved(heurarm::t_arm) {}
    V12Arm& Set(heurarm::Slot slot, int v) { heurarm::t_arm[static_cast<int>(slot)] = static_cast<std::int8_t>(v); return *this; }
    ~V12Arm() { heurarm::t_arm = saved; }
};

GameState V12CycState(const std::vector<std::pair<std::string, bool>>& bf, const std::vector<std::string>& hand)
{
    V12LoadCards();
    GameState s;
    s.m_provider          = &V12Cyc();
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.on_the_play         = true;
    s.players[0].life     = 18;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    s.deck_has_extra_turn = true;
    s.deck_has_cycle_draw_replacement = true;
    int num = 100;
    for (const auto& [n, tapped] : bf)
    {
        Permanent p;
        p.card             = V12Card(n, num++);
        p.controller_index = 0;
        p.owner_index      = 0;
        p.tapped           = tapped;
        s.battlefield.push_back(p);
    }
    for (const std::string& n : hand) { s.players[0].hand.push_back(V12Card(n, num++)); }
    std::vector<Card> l;
    for (int k = 0; k < 12; ++k) { l.push_back(V12Card("Island", 900 + k)); }
    s.players[0].library.assign(l.begin(), l.end());
    return s;
}

std::vector<std::vector<std::string>> V12Fan(const GameState& s)
{
    std::vector<std::vector<std::string>> out;
    const int n = PutBackPickAt(s, 0, 2, 0).count;
    for (int r = 0; r < n; ++r)
    {
        const PutBackPick pk = PutBackPickAt(s, 0, 2, r);
        std::vector<std::string> names;
        for (int j = 0; j < pk.take; ++j) { names.push_back(s.players[0].hand[static_cast<std::size_t>(pk.idx[j])].m_name.str()); }
        out.push_back(names);
    }
    return out;
}

bool V12HasCreature(const std::vector<std::string>& names)
{
    for (const std::string& n : names)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(n);
        if (d != nullptr && d->card.IsCreature()) { return true; }
    }
    return false;
}
}   // namespace

TEST_CASE("v12 item 3a: the Cyclone go-off estimate counts this turn's floating mana (a resolved Seething Song)")
{
    // T4 of S7__MBurn__Cyclone__00 at the Brainstorm's resolution: every land tapped (Song + Brainstorm paid), the Song's
    // five red floating, Cyclone and two Street Wraiths in hand.
    GameState s = V12CycState({ { "Myriad Landscape", true }, { "Mountain", true }, { "Island", true }, { "Steam Vents", true } },
                              { "Unpredictable Cyclone", "Ponder", "Street Wraith", "Brainstorm", "Myriad Landscape",
                                "Street Wraith", "Toxic Deluge" });
    V12Arm arm;
    arm.Set(heurarm::CYCLONE_CANTRIP_ORDER, 1);
    CantripReadiness before;
    REQUIRE(V12Cyc().CantripReadinessOf(s, 0, before));
    CHECK(before.k >= 1);              // nothing untapped, nothing floating: the Cyclone is next turn's
    s.floating_mana.red = 5;
    CantripReadiness after;
    REQUIRE(V12Cyc().CantripReadinessOf(s, 0, after));
    CHECK(after.k == 0);               // the floating five pay the Cyclone now
    CHECK(after.c >= 1);
    CHECK_FALSE(after.missing_piece);
    // The rank cache key carries the floating count (the estimate reads it).
    std::vector<std::uint64_t> k0, k1;
    GameState t = s;
    t.floating_mana.red = 0;
    if (V12Cyc().CantripOrderKey(s, 0, k0) && V12Cyc().CantripOrderKey(t, 0, k1)) { CHECK(k0 != k1); }
}

TEST_CASE("v12 item 3b: going off this turn with no Eldrazi held, a JUNK pair holding a walk-stopping creature is "
          "joined by the walk-safe put-back")
{
    // Cyclone on the battlefield, three untapped Islands (k = 0, a Wraith cycle payable), no Eldrazi in hand. The core
    // keeps one cycler, the land and Ponder, so JUNK = the second Street Wraith + Toxic Deluge: the Wraith would be the
    // walk's hit.
    const GameState s = V12CycState({ { "Unpredictable Cyclone", false }, { "Island", false }, { "Island", false }, { "Island", false } },
                                    { "Street Wraith", "Street Wraith", "Toxic Deluge", "Ponder", "Myriad Landscape" });
    V12Arm arm;
    arm.Set(heurarm::CYCLONE_CANTRIP_ORDER, 1).Set(heurarm::CYCLONE_PB_PLANS, 1).Set(heurarm::CYCLONE_CANTRIP_SITUATIONAL, 0);
    CantripReadiness r;
    REQUIRE(V12Cyc().CantripReadinessOf(s, 0, r));
    REQUIRE(r.k == 0);
    const std::vector<std::vector<std::string>> fan = V12Fan(s);
    REQUIRE(fan.size() == 2);
    CHECK(V12Cyc().CantripFanCap(s, true) == 2);   // the fan stays at most two wide
    int stopper = 0, safe = 0;
    for (const auto& p : fan) { (V12HasCreature(p) ? stopper : safe) += 1; }
    CHECK(stopper == 1);   // the JUNK pick (kept: nothing the old admission held is dropped)
    CHECK(safe == 1);      // the walk-safe pick: no creature above the walk
    // The reference enumeration agrees rank for rank.
    const std::vector<std::vector<int>> ref = PutBackCandidates(s, 0, 2);
    REQUIRE(ref.size() == fan.size());
    for (std::size_t q = 0; q < ref.size(); ++q)
    {
        std::vector<std::string> rn;
        for (int hi : ref[q]) { rn.push_back(s.players[0].hand[static_cast<std::size_t>(hi)].m_name.str()); }
        CHECK(rn == fan[q]);
    }
}

TEST_CASE("v12 item 3b: the walk-safe plan stays out when the go-off is not this turn or JUNK already holds no creature")
{
    V12Arm arm;
    arm.Set(heurarm::CYCLONE_CANTRIP_ORDER, 1).Set(heurarm::CYCLONE_PB_PLANS, 1).Set(heurarm::CYCLONE_CANTRIP_SITUATIONAL, 0);
    SUBCASE("k >= 1 (no Cyclone castable this turn): JUNK alone, as before")
    {
        const GameState s = V12CycState({ { "Island", true }, { "Island", true }, { "Island", true } },
                                        { "Unpredictable Cyclone", "Street Wraith", "Street Wraith", "Toxic Deluge", "Ponder",
                                          "Myriad Landscape" });
        CHECK(V12Fan(s).size() == 1);
    }
    SUBCASE("k = 0 but the JUNK pair holds no creature: JUNK alone")
    {
        const GameState s = V12CycState({ { "Unpredictable Cyclone", false }, { "Island", false }, { "Island", false }, { "Island", false } },
                                        { "Street Wraith", "Toxic Deluge", "Remand", "Ponder", "Myriad Landscape" });
        const std::vector<std::vector<std::string>> fan = V12Fan(s);
        REQUIRE(fan.size() == 1);
        CHECK_FALSE(V12HasCreature(fan[0]));
    }
}

TEST_CASE("v12 item 4: do nothing more is tried before a lethal-looking plan of negative value (order only)")
{
    using P = TurnSolver::Plan;
    auto plan = [](const std::string& tag, int value, bool wins, bool cast)
    {
        P p;
        p.value = value;
        p.wins_this_turn = wins;
        p.land_decided = true;
        p.land_to_play = tag == "land" ? "Temple Garden" : "";
        if (cast) { Action a; a.card_name = InternedName(tag); p.actions.push_back(a); }
        return p;
    };
    auto tags = [](const std::vector<P>& v)
    {
        std::vector<std::string> out;
        for (const P& p : v)
        {
            if (!p.actions.empty()) { out.push_back(p.actions.front().card_name.str()); }
            else { out.push_back(p.land_to_play.empty() ? "pass" : "land"); }
        }
        return out;
    };
    SUBCASE("EE's kill turn: every lethal plan is an own-target Wave (-1); the cast-nothing plans move ahead of it")
    {
        // MoveOrderPlans' order: the wins tier first (both Waves), then the cast-nothing plans (value 0, no flag).
        std::vector<P> v = { plan("WaveSelf", -1, true, true), plan("WaveGrove", -1, true, true),
                             plan("pass", 0, false, false), plan("land", 0, false, false), plan("Verse", -3, false, true) };
        TurnSolver::IdleBeforeNegativeWinnerForTest(v);
        CHECK(tags(v) == std::vector<std::string>{ "pass", "land", "WaveSelf", "WaveGrove", "Verse" });
    }
    SUBCASE("a positive lethal plan keeps its place ahead of the pass; only the negative ones go behind it")
    {
        std::vector<P> v = { plan("Bolt", 3, true, true), plan("WaveSelf", -1, true, true), plan("pass", 0, false, false) };
        TurnSolver::IdleBeforeNegativeWinnerForTest(v);
        CHECK(tags(v) == std::vector<std::string>{ "Bolt", "pass", "WaveSelf" });
    }
    SUBCASE("no negative lethal plan: unchanged")
    {
        std::vector<P> v = { plan("Bolt", 3, true, true), plan("Shock", 1, false, true), plan("pass", 0, false, false) };
        TurnSolver::IdleBeforeNegativeWinnerForTest(v);
        CHECK(tags(v) == std::vector<std::string>{ "Bolt", "Shock", "pass" });
    }
    SUBCASE("bp_base back-pointers follow the move")
    {
        std::vector<P> v = { plan("WaveSelf", -1, true, true), plan("WaveVariant", -1, true, true), plan("pass", 0, false, false) };
        v[1].bp_base = 0;   // a variant of plan 0
        TurnSolver::IdleBeforeNegativeWinnerForTest(v);
        REQUIRE(tags(v) == std::vector<std::string>{ "pass", "WaveSelf", "WaveVariant" });
        CHECK(v[2].bp_base == 1);
    }
}

namespace
{
// S7__MBurn__EE__02 r3, after combat damage, in the attacker's (Burn's) state: a Swiftspear pumped to 4/5 by three
// prowess triggers attacked; the defender (player 1) either blocked with its 3/3 (life 7, the 3/3 dead) or took 4 (life
// 3, the 3/3 alive). Burn holds one card.
GameState V12RaceState(bool blocked)
{
    V12LoadCards();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = blocked ? 7 : 3;
    s.players[0].hand.push_back(V12Card("Lightning Bolt", 60));
    Permanent& sw = V12Real(s, "Monastery Swiftspear", 10, 0);
    sw.temp_power_bonus = 3;
    sw.temp_tough_bonus = 3;
    sw.tapped = true;
    if (!blocked) { V12Real(s, "Krenko, Mob Boss", 20, 1); }
    return s;
}
}   // namespace

TEST_CASE("v12 item 5: the defender's race leaf counts future attacks at end-of-turn power (no until-EOT pumps)")
{
    SUBCASE("an unblocked pumped attacker: 7 life lasts 7 turns against its base power 1, not 2 against this turn's 4")
    {
        const duel::LeafScore b = duel::DefenderLeaf(V12RaceState(/*blocked=*/true));
        CHECK(b.tier == 1);
        CHECK(b.clock == 7);
    }
    SUBCASE("with the burn race on, blocking now beats taking 4 and keeping the chump blocker")
    {
        // The burn rate is the leaf's per-card estimate (MTG_DUEL_LEAF_BURN's LeafBurn, hundredths); any positive rate
        // shows the shape: at 3 life the burn finishes the defender at once, at 7 it needs a second turn.
        const duel::LeafBurn burn{ 250, 0 };
        const duel::LeafBurn* saved = duel::t_leaf_burn;
        duel::t_leaf_burn = &burn;
        const duel::LeafScore blk = duel::DefenderLeaf(V12RaceState(true));
        const duel::LeafScore nob = duel::DefenderLeaf(V12RaceState(false));
        duel::t_leaf_burn = saved;
        CHECK(nob < blk);
    }
    SUBCASE("without the burn race the leaf still prefers not blocking (the 3/3 walls a 1-power Swiftspear forever): the "
            "flip needs MTG_DUEL_LEAF_BURN, a USER A/B")
    {
        const duel::LeafScore blk = duel::DefenderLeaf(V12RaceState(true));
        const duel::LeafScore nob = duel::DefenderLeaf(V12RaceState(false));
        CHECK(blk < nob);
    }
}
