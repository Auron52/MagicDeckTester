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
    CHECK_FALSE(s.players[1].hand.back().m_public_known);   // not tracking (goldfish / control): never marked
    TrackOn track;
    for (HandEntryReason r : { HandEntryReason::Bounce, HandEntryReason::Recur, HandEntryReason::Countered,
                               HandEntryReason::Reveal, HandEntryReason::Tutor, HandEntryReason::Stage })
    {
        EnterHand(s, 1, CardNck("Forest", 2), r);
        CHECK(s.players[1].hand.back().m_public_known);
    }
    for (HandEntryReason r : { HandEntryReason::Draw, HandEntryReason::DrawStep, HandEntryReason::Opening, HandEntryReason::Dig })
    {
        Card c = CardNck("Forest", 3);
        c.m_public_known = true;   // e.g. it was public once, went back to the library and is drawn again
        EnterHand(s, 1, std::move(c), r);
        CHECK_FALSE(s.players[1].hand.back().m_public_known);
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
