// K JOINT SAMPLES PER NC DECISION (src/ai/NcK.h; docs/design/duel-nc.md section 7). USER 2026-12-11: "we sample all
// unknown cards at once a certain number of times in order to make our decisions", and "How does one potential future
// make sense for our decision making? ... if against a deck with sweepers you might sample a hand with none and assume
// you can go wide, but the real hand has sweepers."
//
//   * The aggregate: samples won first, then the mean win turn, then the candidate order (sample 0's answer wins exact
//     ties, so K = 1 is the single-sample decision). The USER's sweeper shape: going wide wins fastest in the samples
//     without a sweeper and not at all in the one with it; holding back wins a turn later in every sample. One sample
//     without the sweeper picks going wide; the K-sample aggregate picks holding back.
//   * The root key names the root decision, not the continuation re-solved after a draw; every idle pass is one key.
//   * The root filter: include / exclude by key.
//   * The opponent's joint samples: sample 0 is Determinise; sample k's hand is the k-th disjoint segment of sample 0's
//     permutation (stratified), the library the rest re-shuffled; the multiset is preserved and every sample's hand is
//     uniformly random (checked in frequency).
//   * The turn search with K = 3 is deterministic and still invariant to the order of the unseen library.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/NcK.h"
#include "ai/WaveTie.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameSetup.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HandEntry.h"
#include "core/HeuristicDefaults.h"
#include "ai/Blocking.h"
#include "ai/HeuristicArm.h"
#include "duel/DuelChannel.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
void EnsureCardsNck()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CardNck(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c     = d->card;
    c.m_number = number;
    return c;
}

std::vector<int> HandNumbers(const GameState& s, int pl)
{
    std::vector<int> v;
    for (const Card& c : s.players[static_cast<std::size_t>(pl)].hand) { v.push_back(c.m_number); }
    return v;
}
std::vector<int> AllHidden(const GameState& s, int pl)
{
    std::vector<int> v = HandNumbers(s, pl);
    const Library& lib = s.players[static_cast<std::size_t>(pl)].library;
    for (std::size_t i = 0; i < lib.size(); ++i) { v.push_back(lib.RawAt(i).m_number); }
    std::sort(v.begin(), v.end());
    return v;
}

// The opponent (player 1) holding 7 of a 40-card hidden pool.
GameState OppState()
{
    EnsureCardsNck();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.game_seed = 91;
    static const char* kNames[] = { "Forest", "Mountain", "Lightning Bolt", "Llanowar Elves" };
    std::vector<Card> pool;
    for (int i = 0; i < 40; ++i) { pool.push_back(CardNck(kNames[i % 4], 2000 + i)); }
    Player& o = s.players[1];
    for (int i = 0; i < 7; ++i) { o.hand.push_back(pool[static_cast<std::size_t>(i)]); }
    o.library.assign(pool.begin() + 7, pool.end());
    return s;
}

struct BlindOnNck
{
    long long saved;
    BlindOnNck() : saved(gamesetup::t_setup.blind_salt) { gamesetup::t_setup.blind_salt = 1; }
    ~BlindOnNck() { gamesetup::t_setup.blind_salt = saved; }
};
struct CanonOn
{
    bool saved;
    CanonOn() : saved(duel::t_nc_canon) { duel::t_nc_canon = true; }
    ~CanonOn() { duel::t_nc_canon = saved; }
};
struct KScope
{
    int saved;
    explicit KScope(int k) : saved(nck::t_k) { nck::t_k = k; }
    ~KScope() { nck::t_k = saved; }
};

void ResolveAllNck(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
}   // namespace

TEST_CASE("duel NC K: the aggregate prefers the plan that survives every sample (the USER's sweeper example)")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    // Sample 3 is the world where the opponent holds a sweeper: going wide loses everything there (no win).
    const std::vector<int> wide = { 5, 5, 5, kNoWin };
    const std::vector<int> hold = { 6, 6, 6, 7 };
    // One sample (sample 0, no sweeper): going wide is faster, so a single-sample engine goes wide.
    CHECK(nck::Pick({ { wide[0] }, { hold[0] } }, kMax) == 0);
    // All four joint samples: holding back wins in 4 of 4, going wide in 3 of 4.
    CHECK(nck::Pick({ wide, hold }, kMax) == 1);
    // Equal sample wins: the lower mean win turn decides.
    CHECK(nck::Pick({ { 6, 6, 7, 7 }, { 5, 6, 7, 7 } }, kMax) == 1);
    // Exact ties keep the earlier candidate (sample 0's answer is first: K = 1's choice).
    CHECK(nck::Pick({ { 6, 7 }, { 7, 6 } }, kMax) == 0);
    // A win turn past the horizon is a no-win, whatever number the search left in it.
    CHECK(nck::Aggregate({ 99, 5 }, kMax).wins == doctest::Approx(1.0));
    CHECK(nck::Aggregate({ 99, 5 }, kMax).sum == doctest::Approx(kNoWin + 5));
    // Likelihood weights scale each sample's contribution (behavioural inference hook; all 1 today).
    CHECK(nck::Pick({ wide, hold }, kMax, { 1.0, 1.0, 1.0, 0.0 }) == 0);
    CHECK(nck::Pick({}, kMax) == -1);
}

TEST_CASE("duel NC K: an exact tie keeps the root's land-drop order, never more (duel-nc.md 6.10)")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    // Candidate 0 = the idle pass (sample 0's answer), candidate 1 = the same turn with the land drop: equal on every key.
    const std::vector<int> pass = { 8, kNoWin, 10, kNoWin };
    const std::vector<int> land = { 10, kNoWin, 8, kNoWin };
    const int dev_pass = nck::LandTieKey(-1, false, false, true);
    const int dev_land = nck::LandTieKey(-1, true, false, true);
    CHECK(dev_land < dev_pass);                                            // develop first, as EnumeratePlansWithLand
    CHECK(nck::Pick({ pass, land }, kMax) == 0);                           // no tie keys: candidate order
    CHECK(nck::Pick({ pass, land }, kMax, {}, { dev_pass, dev_land }) == 1);   // exact tie: the land drop
    // The order never outranks a real difference: one turn better in one sample keeps the pass.
    CHECK(nck::Pick({ { 8, kNoWin, 9, kNoWin }, land }, kMax, {}, { dev_pass, dev_land }) == 0);
    // ...nor a sample won.
    CHECK(nck::Pick({ { 8, 12, 10, kNoWin }, land }, kMax, {}, { dev_pass, dev_land }) == 0);
    // A deck that banks the drop (PreferHoldLandDrop) keeps the hold first; a provider key replaces the rule.
    CHECK(nck::LandTieKey(-1, false, true, true) < nck::LandTieKey(-1, true, true, true));
    CHECK(nck::Pick({ land, pass }, kMax, {}, { nck::LandTieKey(-1, true, true, true),
                                              nck::LandTieKey(-1, false, true, true) }) == 1);
    CHECK(nck::LandTieKey(3, true, false, true) == 3);
    // MTG_NO_DEVELOP_TIEBREAK (the root's rule off): no order, the candidate order alone.
    CHECK(nck::LandTieKey(-1, true, false, false) == nck::LandTieKey(-1, false, false, false));
    // Equal keys keep the lower index.
    CHECK(nck::Pick({ land, land }, kMax, {}, { dev_land, dev_land }) == 0);
}

TEST_CASE("duel NC K: the root key names the root decision, not its re-solved continuation")
{
    EnsureCardsNck();
    TurnSolver::Plan pass;
    CHECK(nck::RootKey(pass) == "<pass>");
    TurnSolver::Plan pass_land_decided;
    pass_land_decided.land_decided = true;
    CHECK(nck::RootKey(pass_land_decided) == "<pass>");
    TurnSolver::Plan a;
    a.land_decided = true;
    a.land_to_play = "Forest";
    Action cast;
    cast.kind = Action::Kind::CastFromHand;
    cast.card_name = CardNck("Llanowar Elves", 1).m_name;
    a.actions.push_back(cast);
    TurnSolver::Plan b = a;
    Action cont;
    cont.kind = Action::Kind::CastFromHand;
    cont.card_name = CardNck("Lightning Bolt", 2).m_name;
    b.breakpoint_actions.push_back(cont);   // a continuation chosen after a draw (re-solved under NC)
    b.bp_choice = 1;
    CHECK(nck::RootKey(a) == nck::RootKey(b));
    TurnSolver::Plan c = a;
    c.actions[0].enchant_target = 77;       // a different target is a different root decision
    CHECK(nck::RootKey(c) != nck::RootKey(a));
    TurnSolver::Plan land_only;
    land_only.land_decided = true;
    land_only.land_to_play = "Forest";
    CHECK(nck::RootKey(land_only) != "<pass>");
    CHECK(nck::RootKey(TurnSolver::SearchLine{}) == "<none>");

    // The filter.
    CHECK(nck::t_filter.Admit(a));   // inactive: everything
    {
        nck::FilterScope f(true, { nck::RootKey(a) });
        CHECK(nck::t_filter.Admit(b));
        CHECK_FALSE(nck::t_filter.Admit(c));
        CHECK_FALSE(nck::t_filter.Admit(pass));
        {
            nck::FilterScope g(false, { nck::RootKey(a), "<pass>" });
            CHECK_FALSE(nck::t_filter.Admit(a));
            CHECK_FALSE(nck::t_filter.Admit(pass));
            CHECK(nck::t_filter.Admit(c));
        }
        CHECK(nck::t_filter.include);
    }
    CHECK_FALSE(nck::t_filter.active);
}

// logs/duel/rootkey-unpayable.md section 1: every root dimension the plan carries and both worlds execute as pinned is
// part of the key (S7__Cyclone__Merfolk__00 seq 43: ~30 in-plan fetch variants were ONE candidate and the vote played an
// arbitrary one -- a tapped Xander's Lounge that stranded Brainsurge). Post-reveal and later-window pins stay merged.
TEST_CASE("duel NC K: the root key splits every root decision the plan pins (fetch pick, crack slot, shock pay, ...)")
{
    EnsureCardsNck();
    TurnSolver::Plan base;
    base.land_decided = true;
    base.land_to_play = "Forest";
    Action cast;
    cast.kind = Action::Kind::CastFromHand;
    cast.card_name = CardNck("Llanowar Elves", 1).m_name;
    base.actions.push_back(cast);
    const std::string k0 = nck::RootKey(base);
    auto differs = [&](auto edit) { TurnSolver::Plan v = base; edit(v); return nck::RootKey(v) != k0; };
    // Plan-level root decisions: each one splits.
    CHECK(differs([](TurnSolver::Plan& v) { v.land_search_pins = { 3 }; }));          // which land the in-plan fetch takes
    CHECK(differs([](TurnSolver::Plan& v) { v.land_search_act_slot = 0; }));          // crack before the casts
    CHECK(differs([](TurnSolver::Plan& v) { v.land_search_before_land = true; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.rad_mode = 0; }));                      // a shock land tapped ...
    CHECK(differs([](TurnSolver::Plan& v) { v.rad_mode = 1; }));                      // ... or paid
    CHECK(differs([](TurnSolver::Plan& v) { v.land_slot = -1; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.sac_pins = { 1 }; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.tutor_choice = 2; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.bounce_choice = 1; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.landfall_target_choice = 1; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.cast_trigger_target_choice = 1; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.searched_order = true; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.soulbond_decline = true; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.etbcounter_choice = 0; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.sweep_choice = 1; }));
    // World War Hulk chapter I (s8fix-pin item 2, S8__Stompy__EE__00 seq 48): a rank AND the decline (-2) each split
    // from the heuristic pick (-1, the base plan), and from each other.
    CHECK(differs([](TurnSolver::Plan& v) { v.saga_ch1_choice = 1; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.saga_ch1_choice = -2; }));
    {
        TurnSolver::Plan d = base, r = base;
        d.saga_ch1_choice = -2;
        r.saga_ch1_choice = 0;
        CHECK(nck::RootKey(d) != nck::RootKey(r));
        CHECK(nck::RootKey(d).find("#sch1-2") != std::string::npos);
    }
    // Two different picks are two candidates; the same pick is one.
    TurnSolver::Plan p1 = base, p2 = base, p3 = base;
    p1.land_search_pins = { 0 };
    p2.land_search_pins = { 3 };
    p3.land_search_pins = { 3 };
    CHECK(nck::RootKey(p1) != nck::RootKey(p2));
    CHECK(nck::RootKey(p2) == nck::RootKey(p3));
    // Action-level root decisions the old key merged.
    CHECK(differs([](TurnSolver::Plan& v) { v.actions[0].untap_pin = 1; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.actions[0].remand_discard = 1; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.actions[0].asc_copies = 0; }));
    CHECK(differs([](TurnSolver::Plan& v) { v.actions[0].land_fetch_target = CardNck("Forest", 3).m_name; }));
    // Post-reveal pins (re-decided after the reveal) and later-window pins stay ONE candidate.
    CHECK_FALSE(differs([](TurnSolver::Plan& v) { v.scry_choice = 1; }));
    CHECK_FALSE(differs([](TurnSolver::Plan& v) { v.ponder_choice = 1; }));
    CHECK_FALSE(differs([](TurnSolver::Plan& v) { v.putback_choice = 1; }));
    CHECK_FALSE(differs([](TurnSolver::Plan& v) { v.look_top_pins = { 1 }; }));
    CHECK_FALSE(differs([](TurnSolver::Plan& v) { v.actions[0].scry_pin = 1; }));
    CHECK_FALSE(differs([](TurnSolver::Plan& v) { v.lackey_choice = 1; }));
    CHECK_FALSE(differs([](TurnSolver::Plan& v) { v.discard_choice = 1; }));
    // The idle pass stays one key whatever its axes; the dig token stays LAST (NoDigTwinKey).
    TurnSolver::Plan pass;
    pass.land_decided = true;
    pass.sweep_choice = 1;
    CHECK(nck::RootKey(pass) == "<pass>");
    TurnSolver::Plan dig = p2, twin = p2;
    dig.dig_choice = 2;
    twin.dig_choice = 0;
    CHECK(nck::NoDigTwinKey(nck::RootKey(dig)) == nck::RootKey(twin));
}

// logs/duel/rootkey-unpayable.md section 3: the vote kept a candidate only with a line, and only on every world.
TEST_CASE("duel NC K: a line the own view offers is never dropped by one world; the idle pass always has a line")
{
    const int mt = 20;
    // Absent on world k > 0 while world 0 (the side's own view) offers it: that world's no-win, not a drop.
    CHECK(nck::AbsentAsNoWin(-1, 3, true, 7, mt) == mt + 1);
    CHECK(nck::AbsentAsNoWin(-1, 3, true, mt + 1, mt) == mt + 1);
    // Absent on the own view itself, or world 0 not yet known: stays absent.
    CHECK(nck::AbsentAsNoWin(-1, 0, true, -1, mt) == -1);
    CHECK(nck::AbsentAsNoWin(-1, 3, true, -1, mt) == -1);
    CHECK(nck::AbsentAsNoWin(-1, 3, false, 7, mt) == -1);
    // A scored value passes through.
    CHECK(nck::AbsentAsNoWin(9, 3, true, 7, mt) == 9);
    // The pass line: one phase, no land, no cast, keyed "<pass>", no win.
    const TurnSolver::SearchLine pl = nck::PassLine(true, mt);
    REQUIRE(pl.phases.size() == 1);
    CHECK(pl.phases.front().is_pre_combat);
    CHECK(pl.phases.front().plan.actions.empty());
    CHECK(pl.phases.front().plan.land_decided);
    CHECK(pl.phases.front().plan.land_to_play.empty());
    CHECK(pl.win_turn == mt + 1);
    CHECK(nck::RootKey(pl) == "<pass>");
    CHECK_FALSE(nck::PassLine(false, mt).phases.front().is_pre_combat);
}

TEST_CASE("duel NC K: an Aura on a land fetched this turn is one root decision on every sample (target keyed by name)")
{
    // The defect the nck A/B exposed (duel-nc.md 6.9): fetch -> Utopia Sprawl on the fetched land named the fetched
    // copy's card number, which is a fact of the sample's library order (@44 on one sample, @43 / @42 on the others),
    // so the plan was "not playable on every sample" and dropped. Keyed against its root state, a target that is a card
    // of the side's own library is keyed by name; a target on the battlefield or in hand keeps its number.
    EnsureCardsNck();
    GameState s0;
    s0.active_player_index = 0;
    std::vector<Card> lib;
    for (int i = 0; i < 6; ++i) { lib.push_back(CardNck(i % 2 == 0 ? "Forest" : "Lightning Bolt", 40 + i)); }
    s0.players[0].library.assign(lib.begin(), lib.end());   // Forests 40, 42, 44
    Permanent onb;
    onb.card = CardNck("Forest", 7);
    s0.battlefield.push_back(onb);
    auto plan = [](int target)
    {
        TurnSolver::Plan p;
        p.land_decided = true;
        p.land_to_play = "Windswept Heath";
        Action aura;
        aura.kind = Action::Kind::CastFromHand;
        aura.card_name = CardNck("Llanowar Elves", 3).m_name;   // any card: only the key's target field matters here
        aura.enchant_target = target;
        p.actions.push_back(aura);
        return p;
    };
    // By number (no root): three keys for one decision.
    CHECK(nck::RootKey(plan(44)) != nck::RootKey(plan(42)));
    // Against the root state: one key; and a battlefield target keeps its number.
    CHECK(nck::RootKey(plan(44), &s0) == nck::RootKey(plan(42), &s0));
    CHECK(nck::RootKey(plan(44), &s0) == nck::RootKey(plan(40), &s0));
    CHECK(nck::RootKey(plan(44), &s0) != nck::RootKey(plan(7), &s0));
    CHECK(nck::RootKey(plan(7), &s0) == nck::RootKey(plan(7)));
    // The filter keyed against a root admits any copy.
    {
        nck::FilterScope f(true, { nck::RootKey(plan(44), &s0) }, &s0);
        CHECK(nck::t_filter.Admit(plan(42)));
        CHECK_FALSE(nck::t_filter.Admit(plan(7)));
    }
    // The fetch target and the land face are root sub-decisions: different targets are different keys.
    TurnSolver::Plan f1 = plan(7), f2 = plan(7);
    f1.fetch_target = "Forest";
    f2.fetch_target = "Temple Garden";
    CHECK(nck::RootKey(f1) != nck::RootKey(f2));
}

TEST_CASE("duel NC K: a playable plan that wins nowhere on a sample scores no-win there, not absent")
{
    // The defect the fixed-key K = 4 runs exposed (duel-nc.md 6.9): FSLineWin keeps a line only for a plan that wins, so
    // the search restricted to a playable candidate that loses on a sample returned no line ("<none>"), which was scored
    // -1 = absent and dropped the candidate. In a decision where one sample loses whatever it does, every candidate was
    // dropped. The root filter now counts the plans it admitted: admitted + no line = no win on that sample.
    EnsureCardsNck();
    constexpr int kMax = 15;
    const std::string want = "land=Forest";
    CHECK(nck::SampleValue(want, want, 7, 1, kMax) == 7);                // the candidate's own line
    CHECK(nck::SampleValue(want, "<none>", 0, 1, kMax) == kMax + 1);     // playable, no win: no-win
    CHECK(nck::SampleValue(want, "<none>", 0, 0, kMax) == -1);           // never admitted: not playable here
    CHECK(nck::SampleValue(want, "land=Island", 6, 1, kMax) == -1);      // a different root came back: absent
    // The aggregate then counts that sample as lost: the plan that wins on every sample is picked over one that does not.
    const std::vector<int> loses_one = { 5, 5, 5, nck::SampleValue(want, "<none>", 0, 1, kMax) };
    CHECK(nck::Pick({ loses_one, { 6, 6, 6, 6 } }, kMax) == 1);

    // The filter counts what it admitted, and a new scope starts from zero.
    TurnSolver::Plan forest;
    forest.land_decided = true;
    forest.land_to_play = "Forest";
    TurnSolver::Plan island = forest;
    island.land_to_play = "Island";
    {
        nck::FilterScope f(true, { nck::RootKey(forest) });
        CHECK(nck::t_filter.admitted == 0);
        CHECK_FALSE(nck::t_filter.Admit(island));
        CHECK(nck::t_filter.admitted == 0);
        CHECK(nck::t_filter.Admit(forest));
        CHECK(nck::t_filter.Admit(forest));
        CHECK(nck::t_filter.admitted == 2);
        {
            nck::FilterScope g(true, { nck::RootKey(island) });
            CHECK(nck::t_filter.admitted == 0);
            CHECK(nck::t_filter.Admit(island));
            CHECK(nck::t_filter.admitted == 1);
        }
        CHECK(nck::t_filter.admitted == 2);   // the outer scope's count is restored
    }
    CHECK_FALSE(nck::t_filter.active);
}

TEST_CASE("duel NC K: the opponent's joint samples are stratified, unbiased and keep the multiset")
{
    CanonOn canon;
    const GameState base = OppState();
    GameState s0 = base, d0 = base;
    duel::DeterminiseSample(s0, 1, 555, 0);
    duel::Determinise(d0, 1, 555);
    CHECK(HandNumbers(s0, 1) == HandNumbers(d0, 1));   // sample 0 IS the single-sample determinisation
    std::set<int> seen;
    for (int k = 0; k < 4; ++k)
    {
        GameState sk = base;
        duel::DeterminiseSample(sk, 1, 555, k);
        CHECK(sk.players[1].hand.size() == 7u);
        CHECK(AllHidden(sk, 1) == AllHidden(base, 1));      // the same hidden multiset
        for (int x : HandNumbers(sk, 1)) { CHECK(seen.insert(x).second); }   // 4 x 7 <= 40: disjoint hands
        CHECK(sk.players[0].hand.size() == base.players[0].hand.size());   // the other player is untouched
    }
    // Unbiased: over many seeds, each card is in sample 2's hand with probability 7/40.
    std::map<int, int> freq;
    constexpr int kSeeds = 4000;
    for (int seed = 1; seed <= kSeeds; ++seed)
    {
        GameState sk = base;
        duel::DeterminiseSample(sk, 1, static_cast<std::uint64_t>(seed) * 7919u, 2);
        for (int x : HandNumbers(sk, 1)) { ++freq[x]; }
    }
    const double expect = kSeeds * 7.0 / 40.0;   // 700
    for (int i = 0; i < 40; ++i)
    {
        const double f = freq[2000 + i];
        CHECK(f > expect * 0.8);
        CHECK(f < expect * 1.2);
    }
}

TEST_CASE("duel NC K: the K-sample turn search is deterministic and invariant to the unseen library order")
{
    EnsureCardsNck();
    BlindOnNck blind;
    KScope k3(3);
    auto play = [](std::uint64_t perm)
    {
        GameState s;
        s.active_player_index = 0;
        s.turn_number = 2;
        s.game_seed = 77;
        int num = 100;
        for (const char* n : { "Forest", "Llanowar Elves", "Elvish Mystic", "Lightning Bolt", "Mountain" })
        { s.players[0].hand.push_back(CardNck(n, num++)); }
        static const char* kNames[] = { "Forest", "Island", "Elvish Mystic", "Llanowar Elves", "Lightning Bolt", "Mountain" };
        std::vector<Card> v;
        for (int i = 0; i < 24; ++i) { v.push_back(CardNck(kNames[i % 6], 1000 + i)); }
        std::uint64_t x = perm;
        for (int i = 23; perm != 0 && i > 0; --i)
        {
            x = x * 6364136223846793005ull + 1442695040888963407ull;
            std::swap(v[static_cast<std::size_t>(i)], v[static_cast<std::size_t>((x >> 33) % static_cast<std::uint64_t>(i + 1))]);
        }
        s.players[0].library.assign(v.begin(), v.end());
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 10);
        eng.TakeTurn(s, /*is_pre_combat=*/true, ResolveAllNck);
        std::vector<std::string> board;
        for (const Permanent& p : s.battlefield) { board.push_back(p.card.m_name.str() + (p.tapped ? "*" : "")); }
        std::sort(board.begin(), board.end());
        return board;
    };
    const auto base = play(0);
    CHECK(!base.empty());
    CHECK(play(0) == base);   // deterministic
    for (std::uint64_t perm : { 0x1ull, 0x22ull, 0x333ull })
    { CHECK(play(perm) == base); }
}

// KNOWN HAND CARDS (docs/design/duel-nc.md 7.5). USER: "what we see from discard or other things that reveal the
// opponents hand should be remembered and not resampled."
namespace
{
struct KnownOn
{
    bool saved;
    explicit KnownOn(bool on) : saved(duel::t_nc_known) { duel::t_nc_known = on; }
    ~KnownOn() { duel::t_nc_known = saved; }
};
struct TrackOn
{
    bool saved;
    TrackOn() : saved(duelhook::t_track_public) { duelhook::t_track_public = true; }
    ~TrackOn() { duelhook::t_track_public = saved; }
};
}   // namespace

TEST_CASE("duel NC K: a card entering the hand publicly is marked; a private entry clears the mark")
{
    EnsureCardsNck();
    GameState s;
    EnterHand(s, 1, CardNck("Forest", 1), HandEntryReason::Bounce);
    CHECK_FALSE(bool(s.players[1].hand.back().m_public_known));   // not tracking (goldfish / control): never marked
    TrackOn track;
    for (HandEntryReason r : { HandEntryReason::Bounce, HandEntryReason::Recur, HandEntryReason::Countered,
                               HandEntryReason::Reveal, HandEntryReason::Tutor, HandEntryReason::Stage })
    {
        EnterHand(s, 1, CardNck("Forest", 2), r);
        CHECK(bool(s.players[1].hand.back().m_public_known));
    }
    for (HandEntryReason r : { HandEntryReason::Draw, HandEntryReason::DrawStep, HandEntryReason::Opening, HandEntryReason::Dig })
    {
        Card c = CardNck("Forest", 3);
        c.m_public_known = true;   // e.g. it was public once, went back to the library and is drawn again
        EnterHand(s, 1, std::move(c), r);
        CHECK_FALSE(bool(s.players[1].hand.back().m_public_known));
    }
}

TEST_CASE("duel NC K: publicly known hand cards and a revealed top stay put in every joint sample")
{
    CanonOn canon;
    GameState base = OppState();
    Player& o = base.players[1];
    o.hand[2].m_public_known = true;                  // e.g. a Karoo land bounced to hand
    o.hand[5].m_is_staged = true;                     // a staged (face-up exiled) card
    const int known = o.hand[2].m_number, staged = o.hand[5].m_number;
    // A revealed tutor-to-top: public, and its owner knows it is on top.
    Card top = o.library.RawAt(0);
    o.library.erase(o.library.begin());
    top.m_public_known = true;
    o.library.insert(o.library.begin(), top);
    REQUIRE(o.library.KnownTopRun() >= 1);
    const auto has = [](const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); };
    {
        KnownOn on(true);
        for (int k = 0; k < 4; ++k)
        {
            for (std::uint64_t seed : { 11ull, 222ull, 3333ull })
            {
                GameState sk = base;
                duel::DeterminiseSample(sk, 1, seed, k);
                const std::vector<int> hand = HandNumbers(sk, 1);
                CHECK(hand.size() == 7u);
                CHECK(has(hand, known));
                CHECK(has(hand, staged));
                CHECK(sk.players[1].library.RawAt(0).m_number == top.m_number);
                CHECK(AllHidden(sk, 1) == AllHidden(base, 1));
            }
        }
    }
    {
        // The control arm (nc_known off): the 996f4817c determinisation, which resamples them.
        KnownOn off(false);
        int kept = 0;
        for (std::uint64_t seed = 1; seed <= 40; ++seed)
        {
            GameState sk = base;
            duel::Determinise(sk, 1, seed);
            kept += has(HandNumbers(sk, 1), known) ? 1 : 0;
        }
        CHECK(kept < 40);
    }
    // With nothing known, nc_known on is the same determinisation as off.
    {
        GameState plain = OppState(), a = plain, b = plain;
        { KnownOn on(true);  duel::Determinise(a, 1, 99); }
        { KnownOn off(false); duel::Determinise(b, 1, 99); }
        CHECK(HandNumbers(a, 1) == HandNumbers(b, 1));
        CHECK(AllHidden(a, 1) == AllHidden(b, 1));
        std::vector<int> la, lb;
        for (std::size_t i = 0; i < a.players[1].library.size(); ++i) { la.push_back(a.players[1].library.RawAt(i).m_number); }
        for (std::size_t i = 0; i < b.players[1].library.size(); ++i) { lb.push_back(b.players[1].library.RawAt(i).m_number); }
        CHECK(la == lb);
    }
}

// THE SOUND BOUND (nck::BestCase / nck::CannotBeat; MTG_NCK_BOUND, AIEngine's cross-evaluation; logs/duel/slow-cases.md).
// A candidate is dropped before its remaining samples are scored only when even its best case (every unscored sample a
// win on the current turn) is strictly worse than a fully scored leader, so the played plan never changes.
TEST_CASE("duel NC K: the sound bound drops only candidates that can never be picked")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    constexpr int kNow = 3;
    const nck::Agg lead = nck::Aggregate({ 5, 5, 6, 6 }, kMax);   // 4 wins, sum 22
    // Two samples known as no-wins: at most 2 wins, strictly fewer than the leader's 4.
    CHECK(nck::CannotBeat(lead, { kNoWin, kNoWin, 0, 0 }, { 1, 1, 0, 0 }, kNow, kMax));
    // One no-win known: 3 wins at most -- still strictly fewer.
    CHECK(nck::CannotBeat(lead, { kNoWin, 0, 0, 0 }, { 1, 0, 0, 0 }, kNow, kMax));
    // Two wins known, two unscored: could still win all 4 with sum 7 + 7 + 3 + 3 = 20 < 22, so it is kept.
    CHECK_FALSE(nck::CannotBeat(lead, { 7, 7, 0, 0 }, { 1, 1, 0, 0 }, kNow, kMax));
    // Every sample known, an EXACT tie with the leader: kept (the land-drop / value tie keys decide it).
    CHECK_FALSE(nck::CannotBeat(lead, { 6, 6, 5, 5 }, { 1, 1, 1, 1 }, kNow, kMax));
    // Every sample known, one turn slower in total: dropped.
    CHECK(nck::CannotBeat(lead, { 6, 6, 6, 5 }, { 1, 1, 1, 1 }, kNow, kMax));
    // Absent on a known sample: the aggregate drops it anyway.
    CHECK(nck::CannotBeat(lead, { -1, 0, 0, 0 }, { 1, 0, 0, 0 }, kNow, kMax));
    // The best case reads only known samples; unknown ones are a win on the current turn.
    CHECK(nck::BestCase({ 99, 9, 0 }, { 1, 1, 0 }, kNow, kMax).wins == doctest::Approx(2.0));
    CHECK(nck::BestCase({ 99, 9, 0 }, { 1, 1, 0 }, kNow, kMax).sum == doctest::Approx(kNoWin + 9 + kNow));

    // PROPERTY: on random tables the bound (leader = the most-proposed candidate, scored first on every sample; the
    // rest sample-major, dropped once CannotBeat) never changes Pick's choice, with random land-drop tie keys.
    std::uint64_t rng = 0x9E3779B97F4A7C15ull;
    auto next = [&](int m) { rng = rng * 6364136223846793005ull + 1442695040888963407ull; return static_cast<int>((rng >> 33) % static_cast<std::uint64_t>(m)); };
    int pruned_total = 0;
    for (int trial = 0; trial < 4000; ++trial)
    {
        const int K = 2 + next(7);
        const int n = 2 + next(6);
        std::vector<std::vector<int>> vals(static_cast<std::size_t>(n), std::vector<int>(static_cast<std::size_t>(K)));
        std::vector<std::vector<char>> own(static_cast<std::size_t>(n), std::vector<char>(static_cast<std::size_t>(K), 0));
        std::vector<int> tie(static_cast<std::size_t>(n));
        for (int c = 0; c < n; ++c)
        {
            tie[static_cast<std::size_t>(c)] = next(3);
            for (int k = 0; k < K; ++k)
            {
                const int r = next(20);
                vals[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)] = r == 0 ? -1 : r < 8 ? kNoWin : kNow + next(6);
            }
        }
        for (int k = 0; k < K; ++k)   // each sample proposed one candidate (its own search's answer)
        {
            const int c = next(n);
            own[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)] = 1;
            if (vals[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)] < 0) { vals[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)] = kNoWin; }
        }
        // Reference: every candidate fully scored; absent ones dropped.
        std::vector<std::vector<int>> ref_v;
        std::vector<int> ref_i, ref_t;
        for (int c = 0; c < n; ++c)
        {
            const auto& v = vals[static_cast<std::size_t>(c)];
            if (std::find_if(v.begin(), v.end(), [](int x) { return x < 0; }) != v.end()) { continue; }
            ref_v.push_back(v); ref_i.push_back(c); ref_t.push_back(tie[static_cast<std::size_t>(c)]);
        }
        const int ref = nck::Pick(ref_v, kMax, {}, ref_t);
        // The bounded walk.
        std::vector<std::vector<char>> known = own;
        std::vector<char> bounded(static_cast<std::size_t>(n), 0);
        auto absent_known = [&](int c)
        {
            for (int k = 0; k < K; ++k)
            { if (known[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)] && vals[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)] < 0) { return true; } }
            return false;
        };
        int L = 0, most = -1;
        for (int c = 0; c < n; ++c)
        {
            int m = 0;
            for (char x : own[static_cast<std::size_t>(c)]) { m += x; }
            if (m > most) { most = m; L = c; }
        }
        for (int k = 0; k < K && !absent_known(L); ++k) { known[static_cast<std::size_t>(L)][static_cast<std::size_t>(k)] = 1; }
        bool have_lead = !absent_known(L);
        for (int k = 0; k < K && have_lead; ++k) { have_lead = known[static_cast<std::size_t>(L)][static_cast<std::size_t>(k)] != 0; }
        const nck::Agg lead_l = nck::Aggregate(vals[static_cast<std::size_t>(L)], kMax);
        for (int k = 0; k < K; ++k)
        {
            for (int c = 0; c < n; ++c)
            {
                if (c == L || bounded[static_cast<std::size_t>(c)] || known[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)]) { continue; }
                if (absent_known(c) || (have_lead && nck::CannotBeat(lead_l, vals[static_cast<std::size_t>(c)], known[static_cast<std::size_t>(c)], kNow, kMax)))
                { bounded[static_cast<std::size_t>(c)] = 1; ++pruned_total; continue; }
                known[static_cast<std::size_t>(c)][static_cast<std::size_t>(k)] = 1;
            }
        }
        std::vector<std::vector<int>> got_v;
        std::vector<int> got_i, got_t;
        for (int c = 0; c < n; ++c)
        {
            if (bounded[static_cast<std::size_t>(c)]) { continue; }
            const auto& v = vals[static_cast<std::size_t>(c)];
            if (std::find_if(v.begin(), v.end(), [](int x) { return x < 0; }) != v.end()) { continue; }
            got_v.push_back(v); got_i.push_back(c); got_t.push_back(tie[static_cast<std::size_t>(c)]);
        }
        const int got = nck::Pick(got_v, kMax, {}, got_t);
        REQUIRE((ref < 0) == (got < 0));
        if (ref >= 0) { CHECK(ref_i[static_cast<std::size_t>(ref)] == got_i[static_cast<std::size_t>(got)]); }
    }
    CHECK(pruned_total > 0);   // the property is not vacuous
}

// THE K-SAMPLE RESOLUTION PICK (nck::PickOverSamples; AIEngine::BlindChooseDrawSpell under MTG_DUEL_CHOOSER_K, s7fix-cyc
// item 2). S7__MBurn__Cyclone__00 seq 44: Brainstorm put Street Wraith on top right before a same-turn Unpredictable
// Cyclone walk. On the one blind sample the chooser used, the Wraith put-back (candidate 0, the provider's order) and the
// non-creature put-back tied, so the default took it. Over K samples the non-creature put-back wins wherever the walk's
// sampled next creature is an Eldrazi; the Wraith put-back never wins this turn.
TEST_CASE("duel NC K: a resolution choice is picked on K samples by win probability, candidate 0 keeping exact ties")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    constexpr int kNow = 4;
    // candidate 0: Wraith on top (the walk misses); 1: Deluge + Landscape on top (the walk hits the sampled creature).
    const std::vector<std::vector<int>> table = {
        { kNoWin, kNoWin, 6, kNoWin, kNoWin, kNoWin, 7, kNoWin },
        { kNoWin, 5, 5, kNoWin, 5, 5, 5, kNoWin },
    };
    auto val = [&](int r, int k) { return table[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)]; };
    // One sample (sample 0: both no win): the old rule's answer, candidate 0.
    CHECK(nck::PickOverSamples(2, 1, kNow, kMax, val) == 0);
    // Eight samples: candidate 1 wins 5 of 8, candidate 0 2 of 8.
    CHECK(nck::PickOverSamples(2, 8, kNow, kMax, val) == 1);
    // An exact tie on every key keeps candidate 0 (the provider's order), whatever K.
    const std::vector<std::vector<int>> tied = { { 5, kNoWin, 6 }, { 6, kNoWin, 5 } };
    CHECK(nck::PickOverSamples(2, 3, kNow, kMax, [&](int r, int k) { return tied[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)]; }) == 0);
    // K = 1 is the single-sample rule exactly: the earliest win, ties to the first.
    const std::vector<int> one = { kNoWin, 7, 6, 6, kNoWin };
    CHECK(nck::PickOverSamples(5, 1, kNow, kMax, [&](int r, int) { return one[static_cast<std::size_t>(r)]; }) == 2);
    // v00 is used for (0, 0): the value callback is never asked for it.
    int asked00 = 0;
    (void)nck::PickOverSamples(2, 8, kNow, kMax, [&](int r, int k) { asked00 += (r == 0 && k == 0) ? 1 : 0; return val(r, k); },
                               table[0][0]);
    CHECK(asked00 == 0);

    // PROPERTY: the bound inside PickOverSamples never changes the answer of Pick over the fully scored table.
    std::uint64_t rng = 0xC2B2AE3D27D4EB4Full;
    auto next = [&](int m) { rng = rng * 6364136223846793005ull + 1442695040888963407ull; return static_cast<int>((rng >> 33) % static_cast<std::uint64_t>(m)); };
    int bounded = 0;
    for (int trial = 0; trial < 4000; ++trial)
    {
        const int K = 1 + next(8);
        const int n = 1 + next(8);
        std::vector<std::vector<int>> vals(static_cast<std::size_t>(n), std::vector<int>(static_cast<std::size_t>(K)));
        for (auto& row : vals) { for (int& x : row) { x = next(3) == 0 ? kNoWin : kNow + next(5); } }
        int calls = 0;
        std::vector<std::vector<int>> seen;
        const int got = nck::PickOverSamples(n, K, kNow, kMax, [&](int r, int k)
        { ++calls; return vals[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)]; }, -1, &seen);
        CHECK(got == nck::Pick(vals, kMax));
        bounded += n * K - calls;
        for (std::size_t r = 0; r < seen.size(); ++r)
        {
            for (std::size_t k = 0; k < seen[r].size(); ++k)
            { if (seen[r][k] >= 0) { CHECK(seen[r][k] == vals[r][k]); } }
        }
    }
    CHECK(bounded > 0);   // the bound did skip samples on some tables
}

// WAVE MEASURED TIES (wavetie::Takes; TurnSolver::SolveWithLookahead's deferred waves, MTG_WAVE_MEASURED_TIE, s7fix-cyc
// item 1). S7__Cyclone__Merfolk__02 seq 63: Brainstorm was scored as a breakpoint-wave variant beside Ponder, both no
// win; the wave rule took a variant only on a strictly earlier win, so the no-win fallback's pick was the enumeration
// order (Ponder), and the replay's v=300 / v=100 (the plans' static values) read as a preference the search never had.
TEST_CASE("wave measured ties: a wave variant takes an equal win turn only by a strictly better measured key")
{
    constexpr long long kInv = roottrace::kInvalidTb;
    constexpr long long kDead = roottrace::kOwnDeathTb;
    constexpr int kNoWin = 16;
    const wavetie::Best none{};
    // No best yet: anything takes.
    CHECK(wavetie::Takes(none, kNoWin, kInv, false, true, true, false));
    // A strictly earlier win always takes, a later one never (flag on or off, tie-forbidden or not).
    const wavetie::Best b5{ true, 5, 100 };
    CHECK(wavetie::Takes(b5, 4, kInv, true, false, true, true));
    CHECK_FALSE(wavetie::Takes(b5, 6, 0, false, true, true, true));
    // Flag off: the old rule -- an equal win turn never takes, whatever it measured.
    CHECK_FALSE(wavetie::Takes(b5, 5, 0, false, false, true, true));
    const wavetie::Best dead{ true, kNoWin, kDead };
    CHECK_FALSE(wavetie::Takes(dead, kNoWin, kInv, false, false, true, true));
    // Flag on, equal win turn: own death ranks last (the variant lives, the best dies) -- even with the leaf ungraded.
    CHECK(wavetie::Takes(dead, kNoWin, kInv, false, true, true, false));
    CHECK_FALSE(wavetie::Takes(wavetie::Best{ true, kNoWin, kInv }, kNoWin, kDead, false, true, true, true));
    // ...unless MTG_OWN_DEATH_RANKS_LAST is off.
    CHECK_FALSE(wavetie::Takes(dead, kNoWin, kInv, false, true, false, false));
    // The graded leaf decides an equal win turn only where it is the tie key and both are graded; strictly lower takes.
    const wavetie::Best graded{ true, kNoWin, 500 };
    CHECK(wavetie::Takes(graded, kNoWin, 400, false, true, true, true));
    CHECK_FALSE(wavetie::Takes(graded, kNoWin, 500, false, true, true, true));   // exact tie: the incumbent stays
    CHECK_FALSE(wavetie::Takes(graded, kNoWin, 600, false, true, true, true));
    CHECK_FALSE(wavetie::Takes(graded, kNoWin, 400, false, true, true, false));  // leaf not the tie key here
    CHECK_FALSE(wavetie::Takes(graded, kNoWin, kInv, false, true, true, true));  // unmeasured: no reason
    CHECK_FALSE(wavetie::Takes(wavetie::Best{ true, kNoWin, kInv }, kNoWin, 400, false, true, true, true));
    // A variant the main loop forbids a tie (FB banked-hold flip, Soulstoke-hold twin) never takes one here either.
    CHECK_FALSE(wavetie::Takes(dead, kNoWin, kInv, true, true, true, true));
    CHECK_FALSE(wavetie::Takes(graded, kNoWin, 400, true, true, true, true));
    // Never on the plan's static value: an equal win turn with nothing measured stays with the incumbent (the seq 63
    // shape: Ponder v=100 in wave 0, Brainstorm v=300 in a deferred wave, both no win, no leaf graded).
    CHECK_FALSE(wavetie::Takes(wavetie::Best{ true, kNoWin, kInv }, kNoWin, kInv, false, true, true, true));
}

// logs/duel/s7fix-vote.md item 1: the vote's exact-tie order prices the root plan's realised cost.
TEST_CASE("duel NC K: an exact tie ranks a dropped cast, then life spent for nothing, after an honest twin")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    // The land key decides first: a clean plan with a worse land key still sorts after a dropping one with a better key.
    CHECK(nck::CostTieKey(0, true, false, true, true) < nck::CostTieKey(1, false, false, true, true));
    // Within one land key: clean < wasted life < dropped cast < both.
    CHECK(nck::CostTieKey(0, false, false, true, true) < nck::CostTieKey(0, false, true, true, true));
    CHECK(nck::CostTieKey(0, false, true, true, true) < nck::CostTieKey(0, true, false, true, true));
    CHECK(nck::CostTieKey(0, true, false, true, true) < nck::CostTieKey(0, true, true, true, true));
    // Levers off: the land key alone (the old order).
    CHECK(nck::CostTieKey(1, true, true, false, false) == nck::CostTieKey(1, false, false, false, false));
    // Wasted life: life lost, no spell cast, nothing else done. Not measured (casts < 0) is never wasted.
    CHECK(nck::WastedLife(3, 0, 0));
    CHECK_FALSE(nck::WastedLife(3, 1, 0));    // the life bought a spell
    CHECK_FALSE(nck::WastedLife(3, 0, 1));    // ...or another action (Curator cycling)
    CHECK_FALSE(nck::WastedLife(0, 0, 0));    // the pass
    CHECK_FALSE(nck::WastedLife(3, -1, 0));   // unmeasured
    // S7__Cyclone__Stompy__02 r2 seq 23: eight candidates, every aggregate equal (nw nw T5 nw nw T5 nw nw). Candidate 0
    // cracks the Tarn for an untapped Steam Vents, paid (3 life), in front of an unpayable Seething Song (dropped); 1 is
    // the idle pass; 2 cracks and cycles Curator. Before, candidate 0 won on index; now the pass does.
    const std::vector<int> row = { kNoWin, kNoWin, 5, kNoWin, kNoWin, 5, kNoWin, kNoWin };
    const std::vector<std::vector<int>> vals = { row, row, row };
    const std::vector<int> tie = { nck::CostTieKey(0, true, nck::WastedLife(3, 0, 0), true, true),
                                   nck::CostTieKey(0, false, nck::WastedLife(0, 0, 0), true, true),
                                   nck::CostTieKey(0, false, nck::WastedLife(1, 0, 1), true, true) };
    CHECK(nck::Pick(vals, kMax) == 0);
    CHECK(nck::Pick(vals, kMax, {}, tie) == 1);
    // A difference in samples won still decides first: the dropping plan with one more winning world is played.
    std::vector<std::vector<int>> v2 = vals;
    v2[0][0] = 9;
    CHECK(nck::Pick(v2, kMax, {}, tie) == 0);
}

// logs/duel/s7fix-vote.md item 3: a no-win world that decides the vote is re-scored at a larger budget.
TEST_CASE("duel NC K: only a deciding no-win cell is re-scored, once")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    constexpr int kNow = 3;
    // S7__EE__Stompy__01 seq 28: the pass wins 8/8 at T4-T7, Archdruid + Llanowar 7/8 at T4-T5 with world 0 "nw".
    const std::vector<std::vector<int>> v = { { 7, 5, 4, 5, 6, 7, 5, 5 },
                                              { kNoWin, 4, 4, 4, 4, 5, 4, 4 } };
    std::vector<std::vector<char>> redone(2, std::vector<char>(8, 0));
    const std::vector<char> keep = { 1, 1 };
    REQUIRE(nck::Pick(v, kMax) == 0);
    auto cells = nck::RescoreTargets(v, keep, redone, kNow, kMax, 2, 2);
    REQUIRE(cells.size() == 1);
    CHECK(cells[0].c == 1);
    CHECK(cells[0].k == 0);
    // Re-scored once: never again.
    redone[1][0] = 1;
    CHECK(nck::RescoreTargets(v, keep, redone, kNow, kMax, 2, 2).empty());
    redone[1][0] = 0;
    // Not kept (bounded / absent somewhere): never.
    CHECK(nck::RescoreTargets(v, { 1, 0 }, redone, kNow, kMax, 2, 2).empty());
    // More no-win worlds than MTG_NCK_RESCORE_CELLS: not an outlier, not re-scored.
    std::vector<std::vector<int>> v3 = v;
    v3[1][1] = kNoWin; v3[1][2] = kNoWin;
    CHECK(nck::RescoreTargets(v3, keep, redone, kNow, kMax, 2, 2).empty());
    CHECK(nck::RescoreTargets(v3, keep, redone, kNow, kMax, 3, 2).size() == 3);
    // A no-win that cannot change the pick even as a win this turn: not re-scored.
    const std::vector<std::vector<int>> v4 = { { 4, 4, 4, 4, 4, 4, 4, 4 },
                                               { kNoWin, 12, 12, 12, 12, 12, 12, 12 } };
    CHECK(nck::RescoreTargets(v4, keep, redone, kNow, kMax, 2, 2).empty());
    // The pick's own no-win worlds are never re-scored (they can only make it better).
    const std::vector<std::vector<int>> v5 = { { kNoWin, 4, 4, 4, 4, 4, 4, 4 },
                                               { kNoWin, kNoWin, 9, 9, 9, 9, 9, 9 } };
    for (const nck::Cell& cc : nck::RescoreTargets(v5, keep, redone, kNow, kMax, 2, 2)) { CHECK(cc.c == 1); }
    // At most `max_cands` candidates, the best best case first.
    const std::vector<std::vector<int>> v6 = { { 5, 5, 5, 5 }, { kNoWin, 4, 4, 4 }, { kNoWin, 5, 5, 5 }, { kNoWin, 6, 6, 6 } };
    std::vector<std::vector<char>> r6(4, std::vector<char>(4, 0));
    auto c6 = nck::RescoreTargets(v6, { 1, 1, 1, 1 }, r6, kNow, kMax, 2, 2);
    REQUIRE(c6.size() == 2);
    CHECK(c6[0].c == 1);
    CHECK(c6[1].c == 2);
}

// logs/duel/s8fix-vote.md item a: a re-scored no-win cell names the pick (whose FIT depth floors the re-score), and the
// re-score's FIT floor may pass the candidate's own probe depth.
TEST_CASE("duel NC K: a re-scored cell names the pick, and the re-score floor may pass the probe")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    // S8__Cyclone__Stompy__01 seq 25 (shape): the idle pass (cand 1) wins world 6 alone; the land-only twin (cand 0)
    // is no-win there and everywhere else the pass is no-win too.
    const std::vector<std::vector<int>> v = { { kNoWin, kNoWin, kNoWin, kNoWin, kNoWin, kNoWin, kNoWin, kNoWin },
                                              { kNoWin, kNoWin, kNoWin, kNoWin, kNoWin, kNoWin, 7, kNoWin } };
    std::vector<std::vector<char>> redone(2, std::vector<char>(8, 0));
    const std::vector<char> keep = { 1, 1 };
    REQUIRE(nck::Pick(v, kMax) == 1);
    const auto cells = nck::RescoreTargets(v, keep, redone, 3, kMax, 2, 2);
    REQUIRE(cells.size() == 1);
    CHECK(cells[0].c == 0);
    CHECK(cells[0].k == 6);
    CHECK(cells[0].pick == 1);
    // The FIT floor: clamped to the probe's depth unless the re-score allows past it, and then to the search depth.
    CHECK(nck::FloorFitDepthPast(2, 2, 6, 3) == 2);
    {
        nck::FitFloorPastScope _p(true);
        CHECK(nck::FloorFitDepthPast(2, 2, 6, 3) == 3);
        CHECK(nck::FloorFitDepthPast(2, 2, 2, 3) == 2);   // never past the search's own depth
        CHECK(nck::FloorFitDepthPast(4, 2, 6, 3) == 4);   // never shallower than the affordable depth
        CHECK(nck::FloorFitDepthPast(2, 2, 6, 0) == 2);   // no floor: unchanged
    }
    CHECK_FALSE(nck::t_fit_floor_past_probe);
}

// THE DEATH-TURN TIE-BREAK (NcK.h Agg::surv; part of MTG_DUEL_DEATH_RANK -- USER ruled DR ON 2026-12-26: "We should try
// to survive as long as possible."). The aggregate counted every no-win sample as max_turns + 1 whatever the death
// turn, so the K = 1 root's DR ordering never reached the K-sample choice (CEN__MBurn__Merfolk__09, duel-death-rank.md).
TEST_CASE("duel NC K: the death-turn tie-break orders exact ties by how late each candidate dies, never more")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    // The survival turn of one no-win sample, from the committed lookahead's graded leaf.
    CHECK(nck::SurvivalTurn(nck::kTbOwnDeath, kMax) == 0);                 // dies in our own turn: the worst
    CHECK(nck::SurvivalTurn(nck::kTbOppDeathBase - 4, kMax) == 4);          // DR: dies on the opponent's turn after T4
    CHECK(nck::SurvivalTurn(nck::kTbOppDeathBase - 9, kMax) == 9);
    CHECK(nck::SurvivalTurn(nck::kTbOppDeathBase - 40, kMax) == kNoWin);    // past the horizon: alive at it
    CHECK(nck::SurvivalTurn(nck::kTbInvalid, kMax) == kNoWin);              // no measurement: no evidence of a death
    CHECK(nck::SurvivalTurn(12345, kMax) == kNoWin);                        // a graded live leaf: alive at the horizon
    // Two candidates tied on samples won (2) and summed win turn (5 + 6 + 2 x no-win): candidate 1 dies later.
    const std::vector<int> a = { 5, kNoWin, 6, kNoWin };
    const std::vector<int> b = { 6, kNoWin, 5, kNoWin };
    CHECK(nck::TiedOnWinTurns(nck::Aggregate(a, kMax), nck::Aggregate(b, kMax)));
    const std::vector<std::vector<int>> surv = { { 0, 3, 0, 3 }, { 0, 7, 0, kNoWin } };   // won samples are not read
    CHECK(nck::Pick({ a, b }, kMax) == 0);                    // without survival: the candidate order
    CHECK(nck::Pick({ a, b }, kMax, {}, {}, surv) == 1);      // with it: the one that dies later
    // It sits ABOVE the land-drop order (a valuation difference, not an order among equals)...
    CHECK(nck::Pick({ a, b }, kMax, {}, { 0, 1 }, surv) == 1);
    // ...and the land-drop order still breaks a tie on survival too.
    CHECK(nck::Pick({ a, b }, kMax, {}, { 1, 0 }, { { 0, 5, 0, 5 }, { 0, 5, 0, 5 } }) == 1);
    // The realised-cost key (a dropped cast, then wasted life) sits BELOW it...
    CHECK(nck::Pick({ a, b }, kMax, {}, {}, surv, { 0, nck::CostTieKey(0, true, true, true, true) }) == 1);
    // ...and decides only on an equal land key and an equal survival.
    CHECK(nck::Pick({ a, b }, kMax, {}, { 0, 0 }, { { 0, 5, 0, 5 }, { 0, 5, 0, 5 } },
                    { nck::CostTieKey(0, true, false, true, true), 0 }) == 1);
    CHECK(nck::Pick({ a, b }, kMax, {}, { 0, 0 }, { { 0, 5, 0, 5 }, { 0, 5, 0, 5 } }, { 0, 0 }) == 0);
    // It never outranks a mean win turn: one turn faster in one sample wins over surviving to the horizon.
    CHECK(nck::Pick({ { 5, kNoWin, 5, kNoWin }, b }, kMax, {}, {}, { { 0, 1, 0, 1 }, { 0, kNoWin, 0, kNoWin } }) == 0);
    // ...nor a sample won.
    CHECK(nck::Pick({ { 6, 6, 6, kNoWin }, { 4, 4, kNoWin, kNoWin } }, kMax, {}, {},
                    { { 0, 0, 0, 1 }, { 0, 0, kNoWin, kNoWin } }) == 0);
    // A candidate without survival data (empty / short) is alive everywhere: never ranked down for missing data.
    CHECK(nck::Pick({ a, b }, kMax, {}, {}, { {}, { 0, 7, 0, 7 } }) == 0);
    CHECK(nck::Pick({ a, b }, kMax, {}, {}, { { 0, 7, 0, 7 } }) == 1);
    // Likelihood weights scale the survival sum like the other two.
    CHECK(nck::Pick({ a, b }, kMax, { 1.0, 0.0, 1.0, 1.0 }, {}, { { 0, 9, 0, 3 }, { 0, 3, 0, 4 } }) == 1);
}

// DECKED IS A DEATH (NcK.h DeckedLeafKey, MTG_DECKED_IS_DEATH, DEFAULT ON; logs/duel/dr-horizon.md). A rollout handed a
// line that already lost us the game by a draw from an empty library published kInvalid at its loop head, ahead of the
// own-death check, and SurvivalTurn read that as "alive at the cap" -- the best survival there is.
TEST_CASE("duel NC K: a line that decks us reads as our own death, not as alive at the cap (dr-horizon)")
{
    constexpr int kMax = 15;
    constexpr int kNoWin = kMax + 1;
    // The decision table: own death live, the loss stands, the opponent has not lost too.
    CHECK(nck::DeckedLeafKey(true, true, true, false) == nck::kTbOwnDeath);
    CHECK(nck::SurvivalTurn(nck::DeckedLeafKey(true, true, true, false), kMax) == 0);
    // =0 restores the old reading: no measurement, i.e. alive at the cap.
    CHECK(nck::DeckedLeafKey(false, true, true, false) == nck::kTbInvalid);
    CHECK(nck::SurvivalTurn(nck::DeckedLeafKey(false, true, true, false), kMax) == kNoWin);
    // Own death not live (most goldfish decks), a can't-lose lock (SelfHasLost false), or the opponent lost as well:
    // unchanged (kInvalid).
    CHECK(nck::DeckedLeafKey(true, false, true, false) == nck::kTbInvalid);
    CHECK(nck::DeckedLeafKey(true, true, false, false) == nck::kTbInvalid);
    CHECK(nck::DeckedLeafKey(true, true, true, true) == nck::kTbInvalid);
    // The reader: DEFAULT ON, and the per-job arm overrides it both ways.
    heurarm::Clear();
    CHECK(nck::DeckedIsDeathOn());
    heurarm::t_arm[static_cast<std::size_t>(heurarm::DECKED_IS_DEATH)] = 0;
    CHECK_FALSE(nck::DeckedIsDeathOn());
    heurarm::t_arm[static_cast<std::size_t>(heurarm::DECKED_IS_DEATH)] = 1;
    CHECK(nck::DeckedIsDeathOn());
    heurarm::Clear();
    CHECK(std::string(heurarm::Name(heurarm::DECKED_IS_DEATH)) == "MTG_DECKED_IS_DEATH");
    // In the K-sample pick: two candidates tied on win turns (no win anywhere); candidate 0 decks itself on sample 1,
    // candidate 1 dies on the opponent's turn after T4 there. Read as a death, the self-decking line ranks below.
    const std::vector<int> nowin = { kNoWin, kNoWin };
    const int decked_on = nck::SurvivalTurn(nck::DeckedLeafKey(true, true, true, false), kMax);
    const int decked_off = nck::SurvivalTurn(nck::DeckedLeafKey(false, true, true, false), kMax);
    const int dies_t4 = nck::SurvivalTurn(nck::kTbOppDeathBase - 4, kMax);
    CHECK(nck::Pick({ nowin, nowin }, kMax, {}, {}, { { 6, decked_on }, { 6, dies_t4 } }) == 1);
    CHECK(nck::Pick({ nowin, nowin }, kMax, {}, {}, { { 6, decked_off }, { 6, dies_t4 } }) == 0);   // the old defect
}

namespace
{
// The opponent's notional turn kills us once its turn number reaches our life (so gaining life now delays the death).
bool KillsAtTurnUnderLife(GameState& s)
{
    if (s.turn_number >= s.players[0].life) { s.players[0].life = 0; return false; }
    return true;
}
struct OppCombatNck
{
    duelhook::OppCombatFn saved;
    explicit OppCombatNck(duelhook::OppCombatFn f) : saved(duelhook::t_opp_combat) { duelhook::t_opp_combat = f; }
    ~OppCombatNck() { duelhook::t_opp_combat = saved; }
};
// A duel side at 3 life on T4 with two Forests and Nourish (gain 6) in hand; nothing can win (no damage source). The
// idle pass dies on the opponent's turn after T4 (4 >= 3); Nourish now dies after T9 (9 >= 9).
GameState NourishAtThree()
{
    EnsureCardsNck();
    Decklist deck;
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(CardNck("Forest", 0)); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 3;
    s.players[1].life = 20;
    s.own_death_live = true;
    s.ctrl_block = static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
    s.duel_hex_search = true;   // duel::PrepareDuelState's stamp
    for (int n : { 10, 11 })
    {
        Permanent p;
        p.card = CardNck("Forest", n);
        p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    s.players[0].hand.push_back(CardNck("Nourish", 20));
    return s;
}
struct DeathRankArm
{
    explicit DeathRankArm(int v) { heurarm::t_arm[static_cast<std::size_t>(heurarm::DUEL_DEATH_RANK)] = static_cast<std::int8_t>(v); }
    ~DeathRankArm() { heurarm::Clear(); }
};
}   // namespace

TEST_CASE("duel NC K: the lookahead root filter scores only the admitted root decision and measures its death turn")
{
    constexpr int kMax = 15;
    OppCombatNck opp(&KillsAtTurnUnderLife);
    // Unfiltered: the pass dies on the first notional turn (it leaves the ranking), Nourish commits with DR's death turn.
    const GameState s = NourishAtThree();
    const TurnSolver::Plan best = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/2, kMax);
    const std::string nourish = nck::RootKey(best, &s);
    REQUIRE(nourish.find("Nourish") != std::string::npos);
    CHECK(nck::SurvivalTurn(TurnSolver::LastCommittedTieBreak(), kMax) == 9);
    CHECK_FALSE(nck::t_swl_filter.active);
    {
        nck::SwlFilterScope f({ nourish }, &s);
        const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, true, 2, kMax);
        CHECK(nck::RootKey(p, &s) == nourish);
        CHECK(nck::t_swl_filter.admitted >= 1);
        CHECK(nck::t_swl_filter.active);   // the solve took it and gave it back
        CHECK(nck::SurvivalTurn(TurnSolver::LastCommittedTieBreak(), kMax) == 9);
    }
    {
        // "Do nothing more", restricted: it is scored (not returned unscored), and its death on the opponent's turn
        // right after this one -- which leaves the ranking at the root -- is still measured.
        nck::SwlFilterScope f({ "<pass>" }, &s);
        const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, true, 2, kMax);
        CHECK(nck::RootKey(p, &s) == "<pass>");
        CHECK(nck::t_swl_filter.admitted >= 1);
        CHECK(nck::SurvivalTurn(TurnSolver::LastCommittedTieBreak(), kMax) == 4);
    }
    {
        // A key no root plan has: nothing admitted, nothing scored, no death measured.
        nck::SwlFilterScope f({ "land=Island" }, &s);
        const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, true, 2, kMax);
        CHECK(nck::t_swl_filter.admitted == 0);
        CHECK(p.actions.empty());
        CHECK(TurnSolver::LastCommittedTieBreak() == nck::kTbInvalid);
    }
    CHECK_FALSE(nck::t_swl_filter.active);
    {
        // MTG_DUEL_DEATH_RANK=0: no death turn is published anywhere, so survival reads "alive" for both.
        DeathRankArm off(0);
        { nck::SwlFilterScope f({ "<pass>" }, &s); (void)TurnSolver::SolveWithLookahead(s, true, 2, kMax);
          CHECK(nck::SurvivalTurn(TurnSolver::LastCommittedTieBreak(), kMax) == kMax + 1); }
    }
}

TEST_CASE("duel NC K: common fidelity re-scores only the candidates valued shallower than their sample's deepest")
{
    // The floor: at least the floor, never deeper than the probe, never shallower than what the walk could afford.
    CHECK(nck::FloorFitDepth(1, 4, 0) == 1);    // off
    CHECK(nck::FloorFitDepth(1, 4, -2) == 1);
    CHECK(nck::FloorFitDepth(1, 4, 3) == 3);    // CEN__MBurn__Merfolk__09 sample 5: Swiftspear d1 -> the pass's d3
    CHECK(nck::FloorFitDepth(1, 2, 3) == 2);    // clamped to the probe's depth
    CHECK(nck::FloorFitDepth(3, 4, 2) == 3);    // never lowers an affordable depth
    CHECK(nck::FloorFitDepth(2, 4, 2) == 2);

    constexpr int kNw = 16;   // no win (max_turns 15)
    // Three candidates on three samples, written one ROW PER SAMPLE (values[k][c], fdepth[k][c]) and transposed below.
    //  k0: depths 1, 1, 3 -> c0 and c1 floored at 3.
    //  k1: depths 2, 2, 2 -> nothing (one fidelity already).
    //  k2: c1 absent (-1) at depth 5 -> it neither sets the bar nor is re-scored; c0 unknown (0) -> not re-scored;
    //      c2 is the only known present depth -> nothing.
    const std::vector<std::vector<int>> values = { { kNw, 8, 5 }, { 4, 4, 5 }, { 5, -1, 6 } };
    const std::vector<std::vector<int>> fdepth = { { 1, 1, 3 }, { 2, 2, 2 }, { 0, 5, 2 } };
    // Transpose to the aggregate's [c][k].
    std::vector<std::vector<int>> v(3, std::vector<int>(3)), d(3, std::vector<int>(3));
    for (int c = 0; c < 3; ++c) { for (int k = 0; k < 3; ++k) { v[c][k] = values[k][c]; d[c][k] = fdepth[k][c]; } }
    const std::vector<nck::FidelityTarget> t = nck::FidelityTargets(d, v);
    REQUIRE(t.size() == 2);
    CHECK(t[0].c == 0); CHECK(t[0].k == 0); CHECK(t[0].floor == 3);
    CHECK(t[1].c == 1); CHECK(t[1].k == 0); CHECK(t[1].floor == 3);
    // "Do nothing more" is a candidate like any other: when it is the shallow one it is re-scored, never removed.
    const std::vector<nck::FidelityTarget> t2 = nck::FidelityTargets({ { 3 }, { 1 } }, { { 5 }, { kNw } });
    REQUIRE(t2.size() == 1);
    CHECK(t2[0].c == 1); CHECK(t2[0].floor == 3);
    // Sample-major order across several samples, and ragged / empty inputs are safe.
    const std::vector<nck::FidelityTarget> t3 = nck::FidelityTargets({ { 1, 1 }, { 2, 3 } }, { { 4, 4 }, { 4, 4 } });
    REQUIRE(t3.size() == 2);
    CHECK(t3[0].k == 0); CHECK(t3[0].c == 0); CHECK(t3[0].floor == 2);
    CHECK(t3[1].k == 1); CHECK(t3[1].c == 0); CHECK(t3[1].floor == 3);
    CHECK(nck::FidelityTargets({}, {}).empty());
    CHECK(nck::FidelityTargets({ { 1 } }, { { 4, 4 }, { 4, 4 } }).empty());   // missing depths read unknown

    // The scopes: the floor is restored and the record cleared; the nest counter balances.
    CHECK(nck::t_fit_floor == 0);
    nck::t_fit_depth = 7;
    {
        nck::FitFloorScope f(3);
        CHECK(nck::t_fit_floor == 3);
        CHECK(nck::t_fit_depth == 0);
        { nck::FitFloorScope g(5); CHECK(nck::t_fit_floor == 5); }
        CHECK(nck::t_fit_floor == 3);
    }
    CHECK(nck::t_fit_floor == 0);
    CHECK(nck::t_fsh_nest == 0);
    { nck::FshNestScope a; CHECK(nck::t_fsh_nest == 1); { nck::FshNestScope b; CHECK(nck::t_fsh_nest == 2); } CHECK(nck::t_fsh_nest == 1); }
    CHECK(nck::t_fsh_nest == 0);

    // Inert off FIT: a hybrid search with no FIT shape attached records no rollout depth, even under a floor, and the
    // nest counter is balanced when it returns.
    const GameState s = NourishAtThree();
    {
        nck::FitFloorScope f(3);
        SearchBudget b(90000);
        int cd = 2;
        const TurnSolver::SearchLine l = TurnSolver::FullSearchLineHybrid(s, 2, 15, false, nullptr, &b, &cd, 0, 100);
        (void)l;
        CHECK(nck::t_fit_depth == 0);
        CHECK(nck::t_fsh_nest == 0);
    }
}

// logs/duel/s8fix-vote.md item f (MTG_NCK_RESCORE_DEEPEN): the deciding-cell re-score asks for a depth beyond its world's
// own search, and a re-run that cannot change is recognised.
TEST_CASE("duel NC K: the re-score searches past its world's own depth, and skips a provably identical re-run")
{
    // S8__MBurn__EE__02 seq 6: the worlds' own searches reached d2 d2 d1 d1 d1 d1 d2 d2 at play depth 5; world 2's
    // deciding White cell was searched at d1 and re-scored at d1.
    const std::vector<int> depths = { 2, 2, 1, 1, 1, 1, 2, 2 };
    CHECK(nck::RescoreDepth(depths, 2, 5) == 2);   // the deepest world's depth
    CHECK(nck::RescoreDepth(depths, 0, 5) == 3);   // already the deepest: one more
    CHECK(nck::RescoreDepth(depths, 0, 2) == 2);   // never past the play depth
    CHECK(nck::RescoreDepth({ 6, 3, 1 }, 2, 5) == 5);   // the deepest world's depth, capped at the play depth
    CHECK(nck::RescoreDepth({ 7, 3 }, 0, 5) == 7);      // never shallower than the world's own depth
    CHECK(nck::RescoreDepth({ 20 }, 0, 30) == 20);      // own depth kept; the cap of 15 never lowers it
    CHECK(nck::RescoreDepth({ 2, 4 }, 0, 30) == 4);
    CHECK(nck::RescoreDepth(depths, 8, 5) == 0);        // out of range
    CHECK(nck::RescoreDepth(depths, -1, 5) == 0);
    // Identical at another budget: probe committed the asked depth, FIT pass at that depth, budget not exhausted.
    CHECK(nck::RescoreSameSearch(1, 1, 1, 275, 90000));
    CHECK_FALSE(nck::RescoreSameSearch(1, 1, 0, 275, 90000));       // no FIT depth recorded (ladder / failed pass)
    CHECK_FALSE(nck::RescoreSameSearch(3, 2, 2, 8844, 90000));      // probe stopped short (S8__Cyclone__Stompy__01's twin)
    CHECK_FALSE(nck::RescoreSameSearch(3, 3, 2, 30000, 90000));     // FIT pass shallower than the search
    CHECK_FALSE(nck::RescoreSameSearch(2, 2, 2, 90000, 90000));     // the budget ran out
    CHECK_FALSE(nck::RescoreSameSearch(2, 2, 2, 100, 0));           // unlimited: the re-score never runs there
    CHECK_FALSE(nck::RescoreSameSearch(0, 0, 0, 0, 90000));
}
