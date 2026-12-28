// Bucket keep (USER 2026-12-28, docs/design/keep-table-discard-buckets.md): MTG_KEEP_VIA_BUCKETS lets a deck
// with no keep table decide keep vs mulligan by its own bucket keep rule (DecisionProvider::BucketKeep), judged
// on the hand its discard buckets would keep after bottoming. DEFAULT OFF for every deck (ShipsBucketKeep).
// The Cantrips rule here is a DRAFT for USER review; these cases pin the draft as written.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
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
void EnsureCardsKvb()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

struct KvbArm
{
    KvbArm(std::initializer_list<std::pair<heurarm::Slot, int>> v)
    { for (const auto& p : v) { heurarm::t_arm[p.first] = static_cast<std::int8_t>(p.second); } }
    ~KvbArm() { heurarm::Clear(); }
};

const char* kKvbCtDeck = "decks/Cantrips/Cantrips.cod";
const char* kKvbCtProf = "decks/Cantrips/Cantrips.profile.json";
const char* kKvbAaDeck = "decks/Accomplished Alchemist/Accomplished Alchemist.cod";
const char* kKvbAaProf = "decks/Accomplished Alchemist/Accomplished Alchemist.profile.json";

GameState KvbHand(const Decklist& deck, std::uint64_t seed, const std::vector<std::string>& names)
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

const char* G(KeepGuard g)
{ return g == KeepGuard::ForceKeep ? "keep" : g == KeepGuard::ForceMulligan ? "mull" : "undecided"; }
}   // namespace

TEST_CASE("MTG_KEEP_VIA_BUCKETS: off by default for every deck; =0 and a keep table stand it down")
{
    EnsureCardsKvb();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kKvbCtDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kKvbCtProf));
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
    const GameState s = KvbHand(deck, 84001,
        {"Island", "Island", "Island", "Island", "Island", "Brainstorm", "Ponder"});   // the rule mulligans it
    AIEngine eng(prof, 1, 1);
    CHECK_FALSE(ResolveProvider(s).ShipsBucketKeep(s));
    CHECK(eng.BucketKeepDecision(s, 0) == KeepGuard::Undecided);
    { KvbArm a{{heurarm::KEEP_VIA_BUCKETS, 0}}; CHECK(eng.BucketKeepDecision(s, 0) == KeepGuard::Undecided); }
    { KvbArm a{{heurarm::KEEP_VIA_BUCKETS, 1}}; CHECK(eng.BucketKeepDecision(s, 0) == KeepGuard::ForceMulligan); }
    // A keep table owns the decision.
    AIEngine teng(tabled, 1, 1);
    { KvbArm a{{heurarm::KEEP_VIA_BUCKETS, 1}}; CHECK(teng.BucketKeepDecision(s, 0) == KeepGuard::Undecided); }
    // The buckets switched off: no rule.
    { KvbArm a{{heurarm::KEEP_VIA_BUCKETS, 1}, {heurarm::CANTRIPS_BUCKETS, 0}};
      CHECK(eng.BucketKeepDecision(s, 0) == KeepGuard::Undecided); }

    // A deck with no bucket policy (Accomplished Alchemist): no rule even with the lever forced on.
    const Decklist aa = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kKvbAaDeck));
    const MulliganProfile aap = LoadDeckProfile(ResolveHeuristicDefaultsPath(kKvbAaProf));
    AIEngine aeng(aap, 1, 1);
    GameState as = GoldFishRunner::SetupGame(aa, 84002);
    DrawIntoHand(as, as.active_player_index, 7, HandEntryReason::Opening);
    { KvbArm a{{heurarm::KEEP_VIA_BUCKETS, 1}}; CHECK(aeng.BucketKeepDecision(as, 0) == KeepGuard::Undecided); }
}

TEST_CASE("MTG_KEEP_VIA_BUCKETS: unset and =0 give the same mulligan count and kept hand (Cantrips, 40 seeds)")
{
    EnsureCardsKvb();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kKvbCtDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kKvbCtProf));
    int on_differs = 0;
    for (std::uint64_t seed = 84100; seed < 84140; ++seed)
    {
        auto run = [&](int lever, int& count, std::vector<std::string>& kept)
        {
            KvbArm a{{heurarm::KEEP_VIA_BUCKETS, lever}};
            AIEngine eng(prof, 1, 1);
            GameState s = GoldFishRunner::SetupGame(deck, seed);
            eng.HandleMulligan(s, 8);
            count = eng.LastMulliganCount();
            kept  = eng.GetKeptOpeningHand();
        };
        int c_unset = 0, c_off = 0, c_on = 0;
        std::vector<std::string> k_unset, k_off, k_on;
        run(-1, c_unset, k_unset);
        run(0, c_off, k_off);
        run(1, c_on, k_on);
        INFO("seed " << seed);
        CHECK(c_unset == c_off);
        CHECK(k_unset == k_off);
        on_differs += c_on != c_off;
    }
    MESSAGE("lever on changes the mulligan count on " << on_differs << " of 40 seeds");
}

TEST_CASE("Cantrips bucket keep rule (DRAFT): fixed hands at every kept size")
{
    EnsureCardsKvb();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kKvbCtDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kKvbCtProf));
    AIEngine eng(prof, 1, 1);
    KvbArm a{{heurarm::KEEP_VIA_BUCKETS, 1}};
    struct Row { std::vector<std::string> hand; int m; KeepGuard want; const char* why; };
    const std::vector<Row> rows = {
        {{"Island", "Steam Vents", "Guttersnipe", "Brainstorm", "Ponder", "Opt", "Lightning Bolt"}, 0,
         KeepGuard::ForceKeep, "7: two lands, a blue starter, cantrips"},
        {{"Island", "Island", "Sulfur Falls", "Island", "Brainstorm", "Ponder", "Guttersnipe"}, 0,
         KeepGuard::ForceKeep, "7: four lands is the ceiling"},
        {{"Island", "Island", "Sulfur Falls", "Island", "Island", "Brainstorm", "Ponder"}, 0,
         KeepGuard::ForceMulligan, "7: five lands"},
        {{"Island", "Brainstorm", "Ponder", "Opt", "Preordain", "Guttersnipe", "Lightning Bolt"}, 0,
         KeepGuard::ForceMulligan, "7: one land"},
        {{"Cascade Bluffs", "Izzet Boilerworks", "Brainstorm", "Ponder", "Opt", "Guttersnipe", "Lightning Bolt"}, 0,
         KeepGuard::ForceMulligan, "7: no land makes blue by itself"},
        {{"Island", "Island", "Guttersnipe", "Fiery Inscription", "Talrand, Sky Summoner", "Lightning Bolt",
          "Lightning Bolt"}, 0, KeepGuard::ForceMulligan, "7: no cantrip"},
        {{"Island", "Island", "Sulfur Falls", "Island", "Island", "Brainstorm", "Ponder"}, 1,
         KeepGuard::ForceKeep, "6: the buckets bottom a land, keeping four"},
        {{"Island", "Brainstorm", "Ponder", "Opt", "Preordain", "Guttersnipe", "Lightning Bolt"}, 2,
         KeepGuard::ForceMulligan, "5: one land"},
        {{"Island", "Island", "Island", "Island", "Brainstorm", "Ponder", "Guttersnipe"}, 2,
         KeepGuard::ForceKeep, "5: bottoms two lands, keeps two lands, the threat and two cantrips"},
        {{"Island", "Brainstorm", "Ponder", "Opt", "Preordain", "Guttersnipe", "Lightning Bolt"}, 3,
         KeepGuard::ForceKeep, "4: one blue starter"},
        {{"Cascade Bluffs", "Brainstorm", "Ponder", "Opt", "Preordain", "Guttersnipe", "Lightning Bolt"}, 3,
         KeepGuard::ForceMulligan, "4: one land that cannot make blue alone"},
        {{"Brainstorm", "Ponder", "Opt", "Preordain", "Guttersnipe", "Lightning Bolt", "Lightning Bolt"}, 3,
         KeepGuard::ForceMulligan, "4: no land"},
        {{"Brainstorm", "Ponder", "Opt", "Preordain", "Guttersnipe", "Lightning Bolt", "Lightning Bolt"}, 4,
         KeepGuard::ForceKeep, "3: always kept"},
    };
    for (const Row& r : rows)
    {
        const GameState s = KvbHand(deck, 84200, r.hand);
        const std::vector<Card> before = s.ActivePlayer().hand;
        const KeepGuard got = eng.BucketKeepDecision(s, r.m);
        INFO(r.why << ": got " << G(got) << ", want " << G(r.want));
        CHECK(got == r.want);
        CHECK(s.ActivePlayer().hand.size() == before.size());   // the real hand is untouched
    }
}

TEST_CASE("Cantrips bucket keep rule (DRAFT): complete -- every drawn hand at every depth gets a decision")
{
    EnsureCardsKvb();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kKvbCtDeck));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kKvbCtProf));
    AIEngine eng(prof, 1, 1);
    KvbArm a{{heurarm::KEEP_VIA_BUCKETS, 1}};
    for (std::uint64_t seed = 84300; seed < 84400; ++seed)
    {
        GameState s = GoldFishRunner::SetupGame(deck, seed);
        DrawIntoHand(s, s.active_player_index, 7, HandEntryReason::Opening);
        for (int m = 0; m <= 6; ++m)
        {
            INFO("seed " << seed << " m " << m);
            const KeepGuard g = eng.BucketKeepDecision(s, m);
            CHECK(g != KeepGuard::Undecided);
            if (m >= 4) { CHECK(g == KeepGuard::ForceKeep); }
        }
    }
}

TEST_CASE("Wild Pair bucket keep rule (DRAFT): complete -- every drawn hand at every depth gets a decision")
{
    EnsureCardsKvb();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Wild Pair/Wild Pair.cod"));
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath("decks/Wild Pair/Wild Pair.profile.json"));
    REQUIRE_FALSE(prof.HasExhaustiveKeep());
    AIEngine eng(prof, 1, 1);
    {
        GameState s = GoldFishRunner::SetupGame(deck, 84500);
        DrawIntoHand(s, s.active_player_index, 7, HandEntryReason::Opening);
        CHECK(eng.BucketKeepDecision(s, 0) == KeepGuard::Undecided);   // default OFF
    }
    KvbArm a{{heurarm::KEEP_VIA_BUCKETS, 1}};
    int keeps7 = 0;
    for (std::uint64_t seed = 84500; seed < 84600; ++seed)
    {
        GameState s = GoldFishRunner::SetupGame(deck, seed);
        DrawIntoHand(s, s.active_player_index, 7, HandEntryReason::Opening);
        for (int m = 0; m <= 6; ++m)
        {
            INFO("seed " << seed << " m " << m);
            const KeepGuard g = eng.BucketKeepDecision(s, m);
            CHECK(g != KeepGuard::Undecided);
            if (m >= 3) { CHECK(g == KeepGuard::ForceKeep); }
            if (m == 0) { keeps7 += g == KeepGuard::ForceKeep; }
        }
    }
    MESSAGE("Wild Pair rule keeps " << keeps7 << " of 100 sevens");
    // The buckets switched off: no rule.
    KvbArm b{{heurarm::KEEP_VIA_BUCKETS, 1}, {heurarm::WILDPAIR_BUCKET_DISCARD, 0}};
    GameState s = GoldFishRunner::SetupGame(deck, 84500);
    DrawIntoHand(s, s.active_player_index, 7, HandEntryReason::Opening);
    CHECK(eng.BucketKeepDecision(s, 0) == KeepGuard::Undecided);
}
