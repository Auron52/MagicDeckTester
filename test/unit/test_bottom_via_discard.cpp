// London bottoming test levers (USER 2026-12-27, docs/design/bucket-bottoming-test-lever.md):
//
//   MTG_BOTTOM_VIA_DISCARD     each bottom is the deck provider's cleanup-discard shed on a pre-game state;
//                              a provider with no authored policy falls back to HeuristicBottomPick.
//   MTG_BOTTOM_BLIND_ROLLOUTS  the shipped trial games, all played against ONE library re-shuffled from
//                              (game seed, hand), never the real order.
//
// Both are heurarm slots, set here through the thread's arm exactly as a batch job's flags block sets them.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/BottomKeepTarget.h"
#include "ai/DecisionProviders.h"
#include "ai/ExhaustiveKeepPolicy.h"
#include "ai/HeuristicArm.h"
#include "ai/MulliganProfileIO.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HandEntry.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace
{
void EnsureCardsBvd()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

// Sets heurarm slots for the scope, restoring the all-unset arm after (the batch runner's Clear()).
struct ArmScope
{
    ArmScope(std::initializer_list<std::pair<heurarm::Slot, int>> v)
    { for (const auto& p : v) { heurarm::t_arm[p.first] = static_cast<std::int8_t>(p.second); } }
    ~ArmScope() { heurarm::Clear(); }
};

const char* kCtDeck = "decks/Cantrips/Cantrips.cod";
const char* kCtProf = "decks/Cantrips/Cantrips.profile.json";
const char* kWpDeck = "decks/Wild Pair/Wild Pair.cod";
const char* kWpProf = "decks/Wild Pair/Wild Pair.profile.json";
const char* kAaDeck = "decks/Accomplished Alchemist/Accomplished Alchemist.cod";
const char* kAaProf = "decks/Accomplished Alchemist/Accomplished Alchemist.profile.json";

GameState OpeningState(const Decklist& deck, std::uint64_t seed)
{
    GameState s = GoldFishRunner::SetupGame(deck, seed);
    DrawIntoHand(s, s.active_player_index, 7, HandEntryReason::Opening);
    return s;
}

// A set-up game whose opening hand is exactly `names` (pulled from the library, which keeps the rest).
GameState FixedHandState(const Decklist& deck, std::uint64_t seed, const std::vector<std::string>& names)
{
    GameState s = GoldFishRunner::SetupGame(deck, seed);
    Player& ap = s.ActivePlayer();
    ap.hand.clear();
    for (const std::string& name : names)
    {
        auto it = std::find_if(ap.library.begin(), ap.library.end(),
                               [&](const Card& c) { return c.m_name == name; });
        REQUIRE(it != ap.library.end());
        ap.hand.push_back(*it);
        ap.library.erase(it);
    }
    return s;
}

std::vector<int> LibraryNumbers(const Library& lib)
{
    std::vector<int> out;
    for (const Card& c : lib) { out.push_back(c.m_number); }
    return out;
}

// The provider's sequential cleanup picks: shed its top candidate on the pre-game state, remove it, repeat.
std::vector<int> SequentialCleanupPicks(GameState s, const MulliganProfile& prof, int n)
{
    std::vector<int> out;
    // BottomCards shows the policy the size it bottoms TO (ai/BottomKeepTarget.h); so does this reference.
    const ScopedBottomKeepTarget target(static_cast<int>(s.ActivePlayer().hand.size()) - n);
    for (int i = 0; i < n; ++i)
    {
        const GameState pre = AIEngine::BottomPreGameState(s);
        const std::vector<int> cand = ResolveProvider(pre).CleanupDiscardCandidates(pre, &prof.required_pieces);
        REQUIRE_FALSE(cand.empty());
        Player& ap = s.ActivePlayer();
        out.push_back(ap.hand[static_cast<std::size_t>(cand.front())].m_number);
        ap.hand.erase(ap.hand.begin() + cand.front());
    }
    return out;
}

// Bottoms `n` from `s` with a fresh engine; returns the bottomed numbers and counts trial games.
std::vector<int> RunBottom(const MulliganProfile& prof, GameState s, int n, int* trials = nullptr,
                           std::vector<std::vector<int>>* trial_libs = nullptr, GameState* out = nullptr)
{
    AIEngine eng(prof, 1, 1);
    int count = 0;
    eng.SetBottomTrialObserver([&](const GameState& t)
    {
        ++count;
        if (trial_libs) { trial_libs->push_back(LibraryNumbers(t.players[t.active_player_index].library)); }
    });
    eng.TestBottomCards(s, n, 8);
    if (trials) { *trials = count; }
    if (out) { *out = s; }
    return eng.LastBottomedNumbers();
}
}   // namespace

TEST_CASE("MTG_BOTTOM_VIA_DISCARD: Cantrips bottoms are the provider's sequential cleanup picks (N = 1, 2)")
{
    EnsureCardsBvd();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kCtDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kCtProf));
    ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 1}};

    // The fixed hand: one threat, three lands (the mana quota is 3 on an empty board), two strong
    // chain cards and a Lightning Bolt no land in play can pay for -- the buckets shed the Bolt first.
    const std::vector<std::string> fixed = {
        "Guttersnipe", "Island", "Steam Vents", "Sulfur Falls", "Brainstorm", "Ponder", "Lightning Bolt" };
    {
        const GameState s = FixedHandState(deck, 81001, fixed);
        const GameState pre = AIEngine::BottomPreGameState(s);
        REQUIRE(ResolveProvider(pre).HasCleanupDiscardPolicy(pre));
        CHECK(pre.turn_number == 1);
        CHECK(pre.players[pre.active_player_index].lands_played_this_turn == 0);
        for (int n = 1; n <= 2; ++n)
        {
            INFO("fixed hand, N = " << n);
            int trials = -1;
            GameState after;
            const std::vector<int> got = RunBottom(prof, s, n, &trials, nullptr, &after);
            CHECK(got == SequentialCleanupPicks(s, prof, n));
            CHECK(trials == 0);   // no rollouts at all
            REQUIRE(static_cast<int>(got.size()) == n);
            // The bottomed cards really went to the bottom, in pick order.
            const std::vector<int> lib = LibraryNumbers(after.ActivePlayer().library);
            CHECK(std::vector<int>(lib.end() - n, lib.end()) == got);
            CHECK(static_cast<int>(after.ActivePlayer().hand.size()) == 7 - n);
        }
        const std::vector<int> one = RunBottom(prof, s, 1);
        REQUIRE(one.size() == 1);
        const auto& hand = s.players[s.active_player_index].hand;
        const auto it = std::find_if(hand.begin(), hand.end(), [&](const Card& c) { return c.m_number == one[0]; });
        REQUIRE(it != hand.end());
        CHECK(it->m_name == std::string("Lightning Bolt"));
    }
    // ... and on a spread of real opening hands.
    int compared = 0;
    for (std::uint64_t seed = 81001; seed < 81013; ++seed)
    {
        const GameState s = OpeningState(deck, seed);
        for (int n = 1; n <= 2; ++n)
        {
            INFO("seed " << seed << " N = " << n);
            CHECK(RunBottom(prof, s, n) == SequentialCleanupPicks(s, prof, n));
            ++compared;
        }
    }
    CHECK(compared == 24);
}

TEST_CASE("MTG_BOTTOM_VIA_DISCARD: no authored policy falls back to HeuristicBottomPick (= MTG_BOTTOM_ROLLOUTS=0)")
{
    EnsureCardsBvd();
    auto heuristic_picks = [](const MulliganProfile& prof, GameState s, int n)
    {
        AIEngine eng(prof, 1, 1);
        std::vector<int> out;
        Player& ap = s.ActivePlayer();
        for (int i = 0; i < n; ++i)
        {
            const std::vector<char> all(ap.hand.size(), 1);
            const int p = eng.HeuristicBottomPick(ap.hand, all);
            REQUIRE(p >= 0);
            out.push_back(ap.hand[static_cast<std::size_t>(p)].m_number);
            ap.hand.erase(ap.hand.begin() + p);
        }
        return out;
    };
    // A deck whose provider has no cleanup policy at all.
    {
        const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kAaDeck));
        const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kAaProf));
        for (std::uint64_t seed = 82001; seed < 82007; ++seed)
        {
            const GameState s = OpeningState(deck, seed);
            AIEngine eng(prof, 1, 1);
            CHECK(eng.DiscardPolicyBottomPick(s) == -1);
            for (int n = 1; n <= 2; ++n)
            {
                INFO("Accomplished Alchemist seed " << seed << " N = " << n);
                int trials = -1;
                std::vector<int> via, off;
                { ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 1}}; via = RunBottom(prof, s, n, &trials); }
                CHECK(trials == 0);
                CHECK(via == heuristic_picks(prof, s, n));
                { ArmScope arm{{heurarm::BOTTOM_ROLLOUTS, 0}}; off = RunBottom(prof, s, n, &trials); }
                CHECK(trials == 0);
                CHECK(via == off);
            }
        }
    }
    // Cantrips with its bucket rule switched off: the provider reports no policy, so the stopgap again.
    {
        const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kCtDeck));
        const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kCtProf));
        const GameState s = OpeningState(deck, 82101);
        ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 1}, {heurarm::CANTRIPS_BUCKETS, 0}};
        AIEngine eng(prof, 1, 1);
        CHECK(eng.DiscardPolicyBottomPick(s) == -1);
        CHECK(RunBottom(prof, s, 2) == heuristic_picks(prof, s, 2));
    }
}

// Comparison-only opt-ins (2027-01-01): the provider's authored ranking answers the bottom with no trial game, and the
// deck does not SHIP it by that alone (Coin Flip has shipped it since 2027-01-02). Donate's policy follows its own lever (default off). Recursion stays out on purpose: its discard
// buckets shed first what it wants in the graveyard, which a bottom does not deliver.
TEST_CASE("MTG_BOTTOM_VIA_DISCARD: Buyback and Coin Flip ship it, Donate opts in without shipping; Recursion does not")
{
    EnsureCardsBvd();
    auto load = [](const std::string& name)
    { const std::string b = "decks/" + name + "/" + name;
      return std::make_pair(DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath((b + ".cod").c_str())),
                            LoadDeckProfile(ResolveHeuristicDefaultsPath((b + ".profile.json").c_str()))); };
    for (const std::string& name : { std::string("Buyback"), std::string("Coin Flip"), std::string("Donate") })
    {
        const auto [deck, prof] = load(name);
        ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 1}, {heurarm::DONATE_KEEP_BUCKETS, 1}};
        for (std::uint64_t seed = 85001; seed < 85013; ++seed)
        {
            const GameState s = OpeningState(deck, seed);
            const GameState pre = AIEngine::BottomPreGameState(s);
            REQUIRE(ResolveProvider(pre).HasCleanupDiscardPolicy(pre));
            CHECK(ResolveProvider(pre).ShipsBucketBottoming(pre) == (name != "Donate"));
            for (int n = 1; n <= 2; ++n)
            {
                INFO(name << " seed " << seed << " N = " << n);
                int trials = -1;
                CHECK(RunBottom(prof, s, n, &trials) == SequentialCleanupPicks(s, prof, n));
                CHECK(trials == 0);
            }
        }
    }
    {
        const auto [deck, prof] = load("Donate");
        const GameState pre = AIEngine::BottomPreGameState(OpeningState(deck, 85001));
        CHECK_FALSE(ResolveProvider(pre).HasCleanupDiscardPolicy(pre));   // MTG_DONATE_KEEP_BUCKETS default off
    }
    {
        const auto [deck, prof] = load("Recursion");
        const GameState pre = AIEngine::BottomPreGameState(OpeningState(deck, 85001));
        CHECK_FALSE(ResolveProvider(pre).HasCleanupDiscardPolicy(pre));
    }
}

// A hand card is a NAME-ONLY placeholder in a real game, so a ranking that asks the card itself whether it is a land
// hears "no". Coin Flip's did: lands fell to the default rank 300 and this one-land hand (seed 2241018) bottomed it.
TEST_CASE("MTG_BOTTOM_VIA_DISCARD: Coin Flip knows a land in hand when it sees one")
{
    EnsureCardsBvd();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Coin Flip/Coin Flip.cod"));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath("decks/Coin Flip/Coin Flip.profile.json"));
    const GameState s = FixedHandState(deck, 85001, { "Krark, the Thumbless", "Sulfur Falls", "Krark's Thumb", "Fiery Gambit",
                                                      "Braingeyser", "Krark's Thumb", "Muddle the Mixture" });
    REQUIRE_FALSE(s.ActivePlayer().hand[1].IsLand());   // the placeholder real play builds
    ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 1}};
    GameState out = s;
    RunBottom(prof, s, 2, nullptr, nullptr, &out);
    std::vector<std::string> kept;
    for (const Card& c : out.ActivePlayer().hand) { kept.push_back(c.m_name.str()); }
    CHECK(kept == std::vector<std::string>{ "Krark, the Thumbless", "Sulfur Falls", "Krark's Thumb", "Braingeyser",
                                            "Muddle the Mixture" });
}

TEST_CASE("MTG_BOTTOM_BLIND_ROLLOUTS: every trial plays one deterministic blind library, never the real order")
{
    EnsureCardsBvd();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kAaDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kAaProf));

    // The seed is a pure function of (game seed, hand) and moves with either.
    {
        const GameState a = OpeningState(deck, 83001);
        const GameState b = OpeningState(deck, 83002);
        CHECK(AIEngine::BlindBottomSeed(a) == AIEngine::BlindBottomSeed(OpeningState(deck, 83001)));
        CHECK(AIEngine::BlindBottomSeed(a) != AIEngine::BlindBottomSeed(b));
        GameState a2 = a;
        std::swap(a2.ActivePlayer().hand[0], a2.ActivePlayer().library[0]);
        CHECK(AIEngine::BlindBottomSeed(a) != AIEngine::BlindBottomSeed(a2));
    }

    int checked = 0;
    for (std::uint64_t seed = 83001; seed < 83004; ++seed)
    {
        const GameState s = OpeningState(deck, seed);
        const std::vector<int> real = LibraryNumbers(s.players[s.active_player_index].library);
        GameState bs = s;
        bs.ActivePlayer().library.ShuffleUnseen(AIEngine::BlindBottomSeed(s));
        const std::vector<int> blind = LibraryNumbers(bs.ActivePlayer().library);
        REQUIRE(blind.size() == real.size());
        CHECK(blind != real);
        { std::vector<int> x = blind, y = real; std::sort(x.begin(), x.end()); std::sort(y.begin(), y.end()); CHECK(x == y); }

        for (int n = 1; n <= 2; ++n)
        {
            INFO("seed " << seed << " N = " << n);
            // Shipped (lever off): the trials play the REAL order -- the seam sees what the rollouts see.
            {
                std::vector<std::vector<int>> libs;
                int trials = 0;
                RunBottom(prof, s, n, &trials, &libs);
                REQUIRE(trials > 0);
                for (const auto& l : libs)
                { REQUIRE(l.size() == real.size() + static_cast<std::size_t>(n));   // + the bottomed card(s)
                  CHECK(std::vector<int>(l.begin(), l.begin() + static_cast<long>(real.size())) == real); }
            }
            // Blind: every trial of the decision reads the SAME blind library, twice over identically.
            ArmScope arm{{heurarm::BOTTOM_BLIND_ROLLOUTS, 1}};
            std::vector<std::vector<int>> libs1, libs2;
            int t1 = 0, t2 = 0;
            const std::vector<int> b1 = RunBottom(prof, s, n, &t1, &libs1);
            const std::vector<int> b2 = RunBottom(prof, s, n, &t2, &libs2);
            REQUIRE(t1 > 0);
            CHECK(b1 == b2);
            CHECK(libs1 == libs2);
            CHECK(static_cast<int>(b1.size()) == n);
            for (const auto& l : libs1)
            {
                REQUIRE(l.size() > real.size());
                const std::vector<int> prefix(l.begin(), l.begin() + static_cast<long>(real.size()));
                CHECK(prefix == blind);
                CHECK(prefix != real);
            }
            ++checked;
        }
    }
    CHECK(checked == 6);
}

// MTG_CONFOUND_BOTTOM3 (heurarm CONFOUND_BOTTOM3): the per-job MTG_CONFOUND_BOTTOM=3. After the bottoming
// DECISION it reshuffles the remaining library from the game seed and re-salts the mid-game shuffles, on
// every bottoming route. The bottoms themselves never change (the confound runs after the decision); slot
// false and slot unset are both the unconfounded game.
TEST_CASE("MTG_CONFOUND_BOTTOM3: per-job mode 3 runs after every bottoming route; false/unset are unconfounded")
{
    EnsureCardsBvd();
    struct Route { const char* name; const char* deck; const char* prof; heurarm::Slot slot; int value; };
    const Route routes[] = {
        {"bucket (Cantrips)",          kCtDeck, kCtProf, heurarm::BOTTOM_VIA_DISCARD,    1},
        {"stopgap (Alchemist)",        kAaDeck, kAaProf, heurarm::BOTTOM_ROLLOUTS,       0},   // Cantrips ships buckets now
        {"blind rollouts (Alchemist)", kAaDeck, kAaProf, heurarm::BOTTOM_BLIND_ROLLOUTS, 1},
        {"shipped rollouts (Alchemist)", kAaDeck, kAaProf, heurarm::BOTTOM_ROLLOUTS,     1},
    };
    for (const Route& r : routes)
    {
        INFO("route " << r.name);
        const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(r.deck));
        const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(r.prof));
        auto play = [&](std::uint64_t seed, int confound, int* mulls) -> GameState
        {
            heurarm::Clear();
            heurarm::t_arm[r.slot] = static_cast<std::int8_t>(r.value);
            if (confound >= 0) { heurarm::t_arm[heurarm::CONFOUND_BOTTOM3] = static_cast<std::int8_t>(confound); }
            GameState s = GoldFishRunner::SetupGame(deck, seed);
            AIEngine eng(prof, 1, 1);
            eng.HandleMulligan(s, 8);
            if (mulls) { *mulls = eng.LastMulliganCount(); }
            heurarm::Clear();
            return s;
        };
        // The first seed whose opening mulligans (no bottoming, nothing to confound, on a kept 7).
        std::uint64_t seed = 0;
        for (std::uint64_t cand = 84001; cand < 84400 && seed == 0; ++cand)
        {
            int m = 0;
            play(cand, -1, &m);
            if (m > 0) { seed = cand; }
        }
        REQUIRE(seed != 0);
        INFO("seed " << seed);

        int mu = 0, m0 = 0, m3 = 0;
        const GameState u  = play(seed, -1, &mu);   // slot unset: the process env (unset here) = no confound
        const GameState f  = play(seed,  0, &m0);   // slot false
        const GameState c3 = play(seed,  1, &m3);   // slot true: mode 3
        CHECK(mu == m0);
        CHECK(mu == m3);
        const Player& up = u.players[u.active_player_index];
        const Player& fp = f.players[f.active_player_index];
        const Player& cp = c3.players[c3.active_player_index];

        auto hand_numbers = [](const Player& p)
        { std::vector<int> v; for (const Card& c : p.hand) { v.push_back(c.m_number); } return v; };
        // Same decision in all three: the confound is AFTER BottomCards.
        CHECK(hand_numbers(up) == hand_numbers(fp));
        CHECK(hand_numbers(up) == hand_numbers(cp));

        // false == unset, byte for byte on what the confound touches.
        CHECK(LibraryNumbers(up.library) == LibraryNumbers(fp.library));
        CHECK(u.shuffle_salt == f.shuffle_salt);
        CHECK(u.shuffle_salt_search == f.shuffle_salt_search);

        // Mode 3 = the unconfounded post-bottom library reshuffled from game_seed + the confound constant,
        // and both salts re-keyed to the same derived value.
        Library expect = up.library;
        expect.Shuffle(u.game_seed + 0x9E3779B97F4A7C15ULL);
        CHECK(LibraryNumbers(cp.library) == LibraryNumbers(expect));
        CHECK(LibraryNumbers(cp.library) != LibraryNumbers(up.library));
        const std::uint64_t resalt = SaltSeed(u.game_seed, 0xB07704B1E5ULL);
        CHECK(c3.shuffle_salt == resalt);
        CHECK(c3.shuffle_salt_search == resalt);
        CHECK(u.shuffle_salt != resalt);

        // confound_salt: 0 is the confound's own seeds; > 0 re-keys the reshuffle and the re-salt, and
        // leaves the decision alone (the blind-EV probe's N continuations of one hand and bottom).
        struct SaltScope { explicit SaltScope(long long v) { gamesetup::t_setup.confound_salt = v; }
                           ~SaltScope() { gamesetup::t_setup.confound_salt = -1; } };
        {
            SaltScope z(0);
            const GameState c0 = play(seed, 1, nullptr);
            CHECK(LibraryNumbers(c0.players[c0.active_player_index].library) == LibraryNumbers(cp.library));
            CHECK(c0.shuffle_salt == resalt);
        }
        {
            SaltScope z(5);
            const GameState c5 = play(seed, 1, nullptr);
            const Player& p5 = c5.players[c5.active_player_index];
            CHECK(hand_numbers(p5) == hand_numbers(up));
            Library e5 = up.library;
            e5.Shuffle(SaltSeed(u.game_seed + 0x9E3779B97F4A7C15ULL, 5));
            CHECK(LibraryNumbers(p5.library) == LibraryNumbers(e5));
            CHECK(LibraryNumbers(p5.library) != LibraryNumbers(cp.library));
            CHECK(c5.shuffle_salt == SaltSeed(resalt, 5));
            CHECK(c5.shuffle_salt_search == SaltSeed(resalt, 5));
            // With no confound the salt is inert.
            const GameState n5 = play(seed, 0, nullptr);
            CHECK(LibraryNumbers(n5.players[n5.active_player_index].library) == LibraryNumbers(up.library));
        }
    }
}

// SHIPPED BUCKET BOTTOMING (USER 2026-12-27: "we should slowly move to bucket bottoming, starting with Cantrips"):
// a deck whose provider answers ShipsBucketBottoming bottoms by its buckets by DEFAULT when its profile has no
// keep table. MTG_BOTTOM_VIA_DISCARD, when set, overrides that in either direction; the deck's own lever
// (MTG_CANTRIPS_BUCKET_BOTTOM) and the bucket switch (MTG_CANTRIPS_BUCKETS) turn the rollouts back on.
TEST_CASE("Ship opt-in: Cantrips with no keep table bottoms via its buckets by default; overrides restore rollouts")
{
    EnsureCardsBvd();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kCtDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kCtProf));
    REQUIRE_FALSE(prof.HasExhaustiveKeep());
    // The same profile with a keep table attached. It tables nothing in this deck, so every hand falls through
    // the table's bottom route -- what is left to check is that the ship default stands down for it.
    MulliganProfile tabled = prof;
    {
        auto ek = std::make_shared<ExhaustiveKeepPolicy>();
        ek->buckets = {{"No Such Card"}};
        ek->max_mull = 1;
        ek->keep[{7}] = std::vector<char>(4, 1);
        ek->Index();
        tabled.exhaustive_keep = ek;
    }
    REQUIRE(tabled.HasExhaustiveKeep());

    for (std::uint64_t seed = 83001; seed < 83004; ++seed)
    {
        const GameState s = OpeningState(deck, seed);
        REQUIRE(ResolveProvider(s).ShipsBucketBottoming(s));
        for (int n = 1; n <= 2; ++n)
        {
            INFO("Cantrips seed " << seed << " N = " << n);
            int trials = -1;
            // Default: the buckets, no trial games, identical to forcing the lever on.
            const std::vector<int> dflt = RunBottom(prof, s, n, &trials);
            CHECK(trials == 0);
            CHECK(dflt == SequentialCleanupPicks(s, prof, n));
            { ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 1}}; CHECK(RunBottom(prof, s, n) == dflt); }
            // MTG_BOTTOM_VIA_DISCARD=0: the shipped rollouts are back.
            std::vector<int> roll;
            { ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 0}}; roll = RunBottom(prof, s, n, &trials); }
            CHECK(trials > 0);
            // MTG_CANTRIPS_BUCKET_BOTTOM=0 and MTG_CANTRIPS_BUCKETS=0: the same rollouts, never the stopgap.
            { ArmScope arm{{heurarm::CANTRIPS_BUCKET_BOTTOM, 0}};
              CHECK(RunBottom(prof, s, n, &trials) == roll); CHECK(trials > 0); }
            { ArmScope arm{{heurarm::CANTRIPS_BUCKETS, 0}};
              CHECK(RunBottom(prof, s, n, &trials) == roll); CHECK(trials > 0); }
            // A keep table present: the ship default stands down and the rollouts decide.
            CHECK(RunBottom(tabled, s, n, &trials) == roll);
            CHECK(trials > 0);
            // ... but an explicit override still applies to a tabled deck's untabled hand.
            { ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 1}}; CHECK(RunBottom(tabled, s, n, &trials) == dflt); CHECK(trials == 0); }
        }
    }
    // A deck that does not opt in is unaffected: rollouts by default, unchanged by the Cantrips lever.
    {
        const Decklist aa = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kAaDeck));
        const MulliganProfile aprof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kAaProf));
        const GameState s = OpeningState(aa, 83101);
        CHECK_FALSE(ResolveProvider(s).ShipsBucketBottoming(s));
        int trials = -1;
        const std::vector<int> base = RunBottom(aprof, s, 1, &trials);
        CHECK(trials > 0);
        { ArmScope arm{{heurarm::CANTRIPS_BUCKET_BOTTOM, 1}}; CHECK(RunBottom(aprof, s, 1, &trials) == base); CHECK(trials > 0); }
        { ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 0}}; CHECK(RunBottom(aprof, s, 1, &trials) == base); CHECK(trials > 0); }
    }
}

// The same SHIP opt-in for Wild Pair (USER-approved buckets; docs/design/bucket-bottoming-test-lever.md, "Sized A/B:
// Wild Pair"): its own lever MTG_WILDPAIR_BUCKET_BOTTOM, and the bucket switch MTG_WILDPAIR_BUCKET_DISCARD, turn the
// rollouts back on, never the stopgap. The two decks' levers are independent.
TEST_CASE("Ship opt-in: Wild Pair with no keep table bottoms via its buckets by default; overrides restore rollouts")
{
    EnsureCardsBvd();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kWpDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kWpProf));
    REQUIRE_FALSE(prof.HasExhaustiveKeep());
    MulliganProfile tabled = prof;
    {
        auto ek = std::make_shared<ExhaustiveKeepPolicy>();
        ek->buckets = {{"No Such Card"}};
        ek->max_mull = 1;
        ek->keep[{7}] = std::vector<char>(4, 1);
        ek->Index();
        tabled.exhaustive_keep = ek;
    }
    REQUIRE(tabled.HasExhaustiveKeep());

    for (std::uint64_t seed = 83201; seed < 83203; ++seed)
    {
        const GameState s = OpeningState(deck, seed);
        REQUIRE(std::string(ResolveProvider(s).Name()) == "WildPair");
        REQUIRE(ResolveProvider(s).HasCleanupDiscardPolicy(s));
        REQUIRE(ResolveProvider(s).ShipsBucketBottoming(s));
        { ArmScope arm{{heurarm::WILDPAIR_BUCKET_BOTTOM, 0}}; CHECK_FALSE(ResolveProvider(s).ShipsBucketBottoming(s)); }
        { ArmScope arm{{heurarm::WILDPAIR_BUCKET_DISCARD, 0}};
          CHECK_FALSE(ResolveProvider(s).HasCleanupDiscardPolicy(s));
          CHECK_FALSE(ResolveProvider(s).ShipsBucketBottoming(s)); }
        for (int n = 1; n <= 2; ++n)
        {
            INFO("Wild Pair seed " << seed << " N = " << n);
            int trials = -1;
            // Default: the buckets, no trial games, identical to forcing the lever on.
            const std::vector<int> dflt = RunBottom(prof, s, n, &trials);
            CHECK(trials == 0);
            CHECK(dflt == SequentialCleanupPicks(s, prof, n));
            { ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 1}}; CHECK(RunBottom(prof, s, n) == dflt); }
            // MTG_BOTTOM_VIA_DISCARD=0: the shipped rollouts are back.
            std::vector<int> roll;
            { ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 0}}; roll = RunBottom(prof, s, n, &trials); }
            CHECK(trials > 0);
            // MTG_WILDPAIR_BUCKET_BOTTOM=0: the same rollouts, never the stopgap.
            { ArmScope arm{{heurarm::WILDPAIR_BUCKET_BOTTOM, 0}};
              CHECK(RunBottom(prof, s, n, &trials) == roll); CHECK(trials > 0); }
            // MTG_WILDPAIR_BUCKET_DISCARD=0: rollouts too (their trial games then discard by the generic ranking, so
            // only the route is checked, not the pick).
            { ArmScope arm{{heurarm::WILDPAIR_BUCKET_DISCARD, 0}}; RunBottom(prof, s, n, &trials); CHECK(trials > 0); }
            // A keep table present: the ship default stands down and the rollouts decide.
            CHECK(RunBottom(tabled, s, n, &trials) == roll);
            CHECK(trials > 0);
            { ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 1}}; CHECK(RunBottom(tabled, s, n, &trials) == dflt); CHECK(trials == 0); }
        }
    }
    // The levers are per deck: the Wild Pair lever leaves Cantrips shipping, and a non-opted deck stays on rollouts.
    {
        const Decklist ct = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kCtDeck));
        const GameState s = OpeningState(ct, 83211);
        ArmScope arm{{heurarm::WILDPAIR_BUCKET_BOTTOM, 0}};
        CHECK(ResolveProvider(s).ShipsBucketBottoming(s));
    }
    {
        const Decklist aa = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kAaDeck));
        const MulliganProfile aprof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kAaProf));
        const GameState s = OpeningState(aa, 83101);
        ArmScope arm{{heurarm::WILDPAIR_BUCKET_BOTTOM, 1}};
        CHECK_FALSE(ResolveProvider(s).ShipsBucketBottoming(s));
        int trials = -1;
        RunBottom(aprof, s, 1, &trials);
        CHECK(trials > 0);
    }
}

// MTG_CANTRIPS_KAROO_MULL (USER 2026-12-27: "Naturally 2 bouncelands should be a mulligan."). Over real opening hands at
// every mulligan depth, the engine's own keep decision (the external chooser's hint) on hands whose only lands are
// bouncelands: the legacy static path keeps them; the floor mulligans every one at a kept size >= 3.
TEST_CASE("MTG_CANTRIPS_KAROO_MULL: Karoo-only Cantrips hands are kept by the static path and mulliganed by the floor")
{
    EnsureCardsBvd();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kCtDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kCtProf));
    for (int floor_on : {0, 1})
    {
        ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 1}, {heurarm::CANTRIPS_KAROO_MULL, floor_on}};
        int seen[8] = {}, kept[8] = {}, two[8] = {}, two_kept[8] = {};
        for (std::uint64_t seed = 82001; seed < 82601; ++seed)
        {
            GameState s = GoldFishRunner::SetupGame(deck, seed);
            AIEngine eng(prof, 1, 1);
            eng.SetExternalMulliganChooser([&](const std::vector<Card>& hand, int mc, bool, bool keep)
            {
                int karoos = 0, others = 0;
                for (const Card& c : hand)
                {
                    const auto* d = CardDatabase::Instance().LookupCached(c);
                    if (d && d->card.IsLand()) { (d->params.etb_bounce_land ? karoos : others) += 1; }
                }
                const int size = 7 - mc;
                if (karoos > 0 && others == 0 && size >= 1)
                { ++seen[size]; kept[size] += keep; if (karoos >= 2) { ++two[size]; two_kept[size] += keep; } }
                return mc >= 5;   // walk every depth down to two cards
            });
            eng.HandleMulligan(s, 8);
        }
        for (int size = 7; size >= 2; --size)
        {
            MESSAGE("floor=" << floor_on << " size " << size << ": Karoo-only hands " << seen[size] << " kept "
                    << kept[size] << " (two Karoos: " << two[size] << " kept " << two_kept[size] << ")");
            if (floor_on && size >= 3) { CHECK(kept[size] == 0); }
        }
        int total = 0;
        for (int size = 3; size <= 7; ++size) { total += seen[size]; }
        CHECK(total > 0);
    }
}

TEST_CASE("Ship opt-in: Panglacial Ramp with no keep table bottoms via the USER's buckets; overrides restore rollouts")
{
    EnsureCardsBvd();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Panglacial Ramp/Panglacial Ramp.cod"));
    MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath("decks/Panglacial Ramp/Panglacial Ramp.profile.json"));
    prof.exhaustive_keep.reset();   // the pre-keep-table route, whatever the deck ships later

    // USER 2026-12-27: down to four cards with two normal lands and a Krosan Verge, keep them and Mirari's Wake.
    {
        const GameState s = FixedHandState(deck, 84001, { "Forest", "Temple Garden", "Krosan Verge", "Mirari's Wake",
                                                          "Debt to the Deathless", "Panglacial Wurm", "Exploration" });
        GameState after;
        int trials = -1;
        RunBottom(prof, s, 3, &trials, nullptr, &after);
        CHECK(trials == 0);
        std::vector<std::string> kept;
        for (const Card& c : after.ActivePlayer().hand) { kept.push_back(c.m_name.str()); }
        std::sort(kept.begin(), kept.end());
        CHECK(kept == std::vector<std::string>{ "Forest", "Krosan Verge", "Mirari's Wake", "Temple Garden" });
    }
    const GameState s = OpeningState(deck, 84002);
    REQUIRE(ResolveProvider(s).ShipsBucketBottoming(s));
    int trials = -1;
    CHECK(RunBottom(prof, s, 1, &trials) == SequentialCleanupPicks(s, prof, 1));
    CHECK(trials == 0);
    std::vector<int> roll;
    { ArmScope arm{{heurarm::BOTTOM_VIA_DISCARD, 0}}; roll = RunBottom(prof, s, 1, &trials); }
    CHECK(trials > 0);
    { ArmScope arm{{heurarm::PANGLACIAL_BUCKET_BOTTOM, 0}}; CHECK(RunBottom(prof, s, 1, &trials) == roll); CHECK(trials > 0); }
}

// SHRINES (USER 2026-12-28: "enabling the discard heuristic for mulligan bottoming"). The opening hands are the worked
// examples of the bucket draft: what is left after bottoming four of seven, and that hand order never matters.
TEST_CASE("Ship opt-in: Shrines with no keep table bottoms via its buckets; the draft's worked hands; hand order is irrelevant")
{
    EnsureCardsBvd();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Shrines/Shrines.cod"));
    MulliganProfile prof;
    using V = std::vector<std::string>;
    const char* kAll = "Sanctum of All"; const char* kFangs = "Sanctum of Stone Fangs"; const char* kFruit = "Sanctum of Fruitful Harvest";
    const char* kRage = "Honden of Infinite Rage"; const char* kCalm = "Sanctum of Calm Waters"; const char* kLight = "Sanctum of Tranquil Light";
    const std::vector<std::pair<V, V>> cases = {
        { { "Temple Garden", "Verdant Catacombs", "Watery Grave", "Utopia Sprawl", kAll, kFangs, kFruit }, { "Verdant Catacombs", "Watery Grave", "Utopia Sprawl" } },
        { { "Misty Rainforest", "Utopia Sprawl", "Wild Growth", "Sterling Grove", kFangs, kRage, kAll }, { "Misty Rainforest", "Utopia Sprawl", kFangs } },
        { { "Temple Garden", "Swamp", kFangs, kRage, kCalm, "Paradox Haze", "Sterling Grove" }, { "Temple Garden", "Swamp", "Sterling Grove" } },
        { { "Forest", "Island", "Overgrown Tomb", "Wooded Foothills", "Vivid Meadow", kAll, kRage }, { "Wooded Foothills", "Vivid Meadow", kAll } },
        { { "Forest", "Mountain", "Plains", "Breeding Pool", "Windswept Heath", "Verdant Catacombs", "Honden of Cleansing Fire" }, { "Mountain", "Windswept Heath", "Verdant Catacombs" } },
        { { "Island", "Mountain", "Sacred Foundry", "Utopia Sprawl", "Wild Growth", kAll, kFangs }, { "Island", "Sacred Foundry", kAll } },
        { { "Island", "Swamp", "Plains", "Wild Growth", kFangs, kCalm, kLight }, { "Swamp", "Plains", kFangs } },
        { { "Breeding Pool", "Stomping Ground", kAll, kAll, kAll, "Sterling Grove", "Paradox Haze" }, { "Breeding Pool", "Stomping Ground", "Sterling Grove" } },
        { { "Overgrown Tomb", "Temple Garden", "Utopia Sprawl", "Utopia Sprawl", "Wild Growth", "Wild Growth", kFruit }, { "Overgrown Tomb", "Temple Garden", "Utopia Sprawl" } },
        { { "Windswept Heath", "Swamp", "Breeding Pool", "Sphere of Safety", "Sphere of Safety", "Honden of Cleansing Fire", "Honden of Life's Web" }, { "Windswept Heath", "Swamp", "Breeding Pool" } },
        { { "Serra's Sanctum", "Forest", "Wild Growth", "Sterling Grove", kLight, "Honden of Night's Reach", kFruit }, { "Serra's Sanctum", "Forest", "Wild Growth" } },
        { { "Verdant Catacombs", "Misty Rainforest", "Plains", "Paradox Haze", "Paradox Haze", kCalm, "Sanctum of Shattered Heights" }, { "Verdant Catacombs", "Misty Rainforest", "Plains" } },
        { { "Temple Garden", "Stomping Ground", "Plains", kFangs, kRage, "Wild Growth", kCalm }, { "Temple Garden", "Stomping Ground", "Wild Growth" } },
        { { "Forest", "Utopia Sprawl", "Wild Growth", kLight, kFangs, "Honden of Life's Web", kFruit }, { "Forest", "Utopia Sprawl", kFangs } },
    };
    for (std::size_t k = 0; k < cases.size(); ++k)
    {
        V want = cases[k].second;
        std::sort(want.begin(), want.end());
        V hand = cases[k].first;
        for (int turn = 0; turn < 7; ++turn, std::rotate(hand.begin(), hand.begin() + 1, hand.end()))
        {
            INFO("hand " << k + 1 << " rotation " << turn);
            const GameState s = FixedHandState(deck, 85001, hand);
            GameState after;
            int trials = -1;
            RunBottom(prof, s, 4, &trials, nullptr, &after);
            CHECK(trials == 0);
            V kept;
            for (const Card& c : after.ActivePlayer().hand) { kept.push_back(c.m_name.str()); }
            std::sort(kept.begin(), kept.end());
            CHECK(kept == want);
        }
    }
    // Every card of the hand is ranked, once, and the name order is the same for every order of the hand.
    for (std::uint64_t seed = 85100; seed < 85400; ++seed)
    {
        GameState s = AIEngine::BottomPreGameState(OpeningState(deck, seed));
        auto names = [&]
        {
            V out;
            for (const int i : ResolveProvider(s).CleanupDiscardCandidates(s, nullptr))
            { out.push_back(s.ActivePlayer().hand[static_cast<std::size_t>(i)].m_name.str()); }
            return out;
        };
        const V first = names();
        INFO("seed " << seed);
        REQUIRE(first.size() == 7);
        std::vector<Card>& h = s.ActivePlayer().hand;
        for (int turn = 0; turn < 6; ++turn) { std::rotate(h.begin(), h.begin() + 1, h.end()); CHECK(names() == first); }
        std::reverse(h.begin(), h.end());
        CHECK(names() == first);
    }
    const GameState s = OpeningState(deck, 85002);
    REQUIRE(ResolveProvider(s).ShipsBucketBottoming(s));
    CHECK_FALSE(ResolveProvider(s).CleanupDiscardShedStable());
    { ArmScope arm{{heurarm::SHRINES_BUCKET_BOTTOM, 0}}; CHECK_FALSE(ResolveProvider(s).ShipsBucketBottoming(s)); }
    { ArmScope arm{{heurarm::SHRINES_BUCKET_DISCARD, 0}}; CHECK_FALSE(ResolveProvider(s).ShipsBucketBottoming(s)); }
}
