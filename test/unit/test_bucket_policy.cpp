// Unit cover for the per-deck BUCKET POLICY (src/analyzer/BucketPolicy.h) -- the stored human ruling
// about which cards equivalence discovery may put in one bucket.
//
// What these lock down is the file's CONTRACT, because the failure mode this exists to prevent is a
// silent one: a ruling that stops applying (renamed card, reordered file, missing reason) and nobody
// notices until a table has been generated on buckets the user rejected. Every case below fails if
// the corresponding guard is removed.
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>
#include "../../src/analyzer/BucketPolicy.h"

namespace
{
// Write a policy file for a throwaway deck stem and return the deck path LoadBucketPolicy expects.
std::filesystem::path WritePolicy(const std::string& stem, const std::string& body)
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "mtg_bucketpolicy_test";
    std::filesystem::create_directories(dir);
    const std::filesystem::path deck = dir / (stem + ".cod");
    { std::ofstream f(deck); f << "decklist placeholder\n"; }
    { std::ofstream f(dir / (stem + ".buckets.json")); f << body; }
    return deck;
}
}  // namespace

TEST_CASE("bucket policy: a deck with no file behaves exactly as before")
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "mtg_bucketpolicy_test";
    std::filesystem::create_directories(dir);
    const std::filesystem::path deck = dir / "no_policy_here.cod";
    { std::ofstream f(deck); f << "x\n"; }
    std::filesystem::remove(dir / "no_policy_here.buckets.json");

    const BucketPolicy pol = LoadBucketPolicy(deck);
    CHECK(pol.Empty());
    CHECK(pol.path.empty());
    CHECK(pol.MergeSpec().empty());
    // The whole point of Empty(): the call sites pass nullptr, so discovery is untouched.
    CHECK_FALSE(pol.MustKeepApart("Colossus Hammer", "O-Naginata"));
}

TEST_CASE("bucket policy: keep_apart is symmetric and does not leak to other pairs")
{
    const auto deck = WritePolicy("kept_apart", R"({
      "keep_apart": [ { "cards": ["Colossus Hammer", "O-Naginata"], "why": "opposite enablers" } ]
    })");
    const BucketPolicy pol = LoadBucketPolicy(deck);

    REQUIRE_FALSE(pol.Empty());
    CHECK(pol.MustKeepApart("Colossus Hammer", "O-Naginata"));
    CHECK(pol.MustKeepApart("O-Naginata", "Colossus Hammer"));   // order must not matter
    // A card named in a group is not thereby kept apart from everything.
    CHECK_FALSE(pol.MustKeepApart("Colossus Hammer", "Bonesplitter"));
    CHECK_FALSE(pol.MustKeepApart("Bonesplitter", "Grafted Wargear"));
    // A card is never kept apart from itself (it would veto its own class).
    CHECK_FALSE(pol.MustKeepApart("Colossus Hammer", "Colossus Hammer"));
}

TEST_CASE("bucket policy: a 3+ card keep_apart group separates every pair in it")
{
    const auto deck = WritePolicy("triple", R"({
      "keep_apart": [ { "cards": ["A", "B", "C"], "why": "all distinct roles" } ]
    })");
    const BucketPolicy pol = LoadBucketPolicy(deck);
    CHECK(pol.MustKeepApart("A", "B"));
    CHECK(pol.MustKeepApart("B", "C"));
    CHECK(pol.MustKeepApart("A", "C"));
}

TEST_CASE("bucket policy: Canonical ignores formatting but not content")
{
    // Same ruling, written two ways: cards swapped inside the group, groups swapped, different
    // reason text. Fingerprint-equal, because reformatting a file or improving a comment must not
    // invalidate hours of generated cells.
    const auto a = WritePolicy("canon_a", R"({
      "keep_apart": [ { "cards": ["Colossus Hammer", "O-Naginata"], "why": "reason one" },
                      { "cards": ["X", "Y"], "why": "reason two" } ]
    })");
    const auto b = WritePolicy("canon_b", R"({
      "keep_apart": [ { "cards": ["Y", "X"], "why": "COMPLETELY different prose" },
                      { "cards": ["O-Naginata", "Colossus Hammer"], "why": "and here too" } ]
    })");
    CHECK(LoadBucketPolicy(a).Canonical() == LoadBucketPolicy(b).Canonical());

    // But a real change to the ruling MUST move the fingerprint, or a stale cache survives it.
    const auto c = WritePolicy("canon_c", R"({
      "keep_apart": [ { "cards": ["Colossus Hammer", "O-Naginata"], "why": "reason one" } ]
    })");
    CHECK(LoadBucketPolicy(a).Canonical() != LoadBucketPolicy(c).Canonical());

    // keep_apart and merge are different rulings even over the same cards.
    const auto d = WritePolicy("canon_d", R"({
      "merge": [ { "cards": ["Colossus Hammer", "O-Naginata"], "why": "reason one" } ]
    })");
    CHECK(LoadBucketPolicy(c).Canonical() != LoadBucketPolicy(d).Canonical());
}

TEST_CASE("bucket policy: merge groups reach the force-merge path in its own wire format")
{
    const auto deck = WritePolicy("merged", R"({
      "merge": [ { "cards": ["Flooded Strand", "Windswept Heath"], "why": "fetch cycle" },
                 { "cards": ["P", "Q"], "why": "same dead draw" } ]
    })");
    const BucketPolicy pol = LoadBucketPolicy(deck);
    CHECK(pol.MergeSpec() == "Flooded Strand,Windswept Heath;P,Q");
    // merge is NOT keep_apart -- the two lists must not bleed into each other.
    CHECK_FALSE(pol.MustKeepApart("Flooded Strand", "Windswept Heath"));
}

TEST_CASE("bucket policy: a ruling with no reason is rejected")
{
    const auto deck = WritePolicy("noreason", R"({
      "keep_apart": [ { "cards": ["A", "B"] } ]
    })");
    CHECK_THROWS_AS(LoadBucketPolicy(deck), std::runtime_error);
}

TEST_CASE("bucket policy: comma full names merge distinct Ulamogs after discovery")
{
    const auto deck = WritePolicy("ulamogs", R"({
      "merge": [{"cards": ["Ulamog, the Ceaseless Hunger", "Ulamog, the Infinite Gyre"],
                 "why": "user-approved Cyclone bucket ruling"}]
    })");
    const BucketPolicy pol = LoadBucketPolicy(deck);
    const std::vector<std::string> names = {
        "Ulamog, the Ceaseless Hunger", "Ulamog, the Infinite Gyre", "Emrakul, the Aeons Torn",
        "Island", "Watery Grave", "Mountain"
    };
    CHECK_NOTHROW(ValidateBucketPolicy(pol, names));
    const std::string spec = pol.MergeSpec();
    CHECK(nlohmann::json::parse(spec) == nlohmann::json::array({pol.merge[0].cards}));
    // Feed raw discovery classes through the actual production post-pass. It must preserve
    // an unrelated automatic group and Emrakul's separate class, not flatten every Eldrazi.
    EquivReport eq;
    eq.classes = {{{names[0]}, {1}}, {{names[1]}, {2}}, {{names[2]}, {3}},
                  {{names[3], names[4]}, {4}}, {{names[5]}, {5}}};
    std::ostringstream log;
    ApplyBucketMergeSpec(eq, spec, log);
    REQUIRE(eq.classes.size() == 4);
    CHECK(eq.classes[0].members == pol.merge[0].cards);
    CHECK(eq.classes[0].signature == std::vector<int>{1});
    CHECK(eq.classes[1].members == std::vector<std::string>{names[2]});
    CHECK(eq.classes[2].members == std::vector<std::string>{names[3], names[4]});
    CHECK(eq.classes[3].members == std::vector<std::string>{names[5]});
    CHECK(log.str().empty());
    // A cached raw discovery result takes the same post-pass; repeated merges are idempotent.
    ApplyBucketMergeSpec(eq, spec, log);
    CHECK(eq.classes.size() == 4);
}

TEST_CASE("bucket policy: structured merges compose with legacy environment groups")
{
    BucketPolicy pol;
    pol.merge = {{{"A, first", "A, second"}, "distinct full names"},
                 {{"P", "Q"}, "ordinary group"}};
    EquivReport eq;
    eq.classes = {{{"A, first"}, {}}, {{"A, second"}, {}}, {{"P"}, {}},
                  {{"Q"}, {}}, {{"R"}, {}}, {{"Untouched"}, {}}};
    std::ostringstream log;
    // main.cpp appends the env spec with a semicolon, including overlapping merge groups.
    ApplyBucketMergeSpec(eq, pol.MergeSpec() + "; Q, R ; missing ", log);
    REQUIRE(eq.classes.size() == 3);
    CHECK(eq.classes[0].members == std::vector<std::string>{"A, first", "A, second"});
    CHECK(eq.classes[1].members == std::vector<std::string>{"P", "Q", "R"});
    CHECK(eq.classes[2].members == std::vector<std::string>{"Untouched"});
    CHECK(log.str().find("card not found: 'missing'") != std::string::npos);
}

TEST_CASE("bucket policy: legacy unique prefixes and comma-free wire stay compatible")
{
    EquivReport eq;
    eq.classes = {{{"Karrthus, Tyrant of Jund"}, {}}, {{"Lathliss, Dragon Queen"}, {}},
                  {{"Other"}, {}}};
    std::ostringstream log;
    ApplyBucketMergeSpec(eq, " Karrthus, Lathliss ; missing ", log);
    REQUIRE(eq.classes.size() == 2);
    CHECK(eq.classes[0].members == std::vector<std::string>{
        "Karrthus, Tyrant of Jund", "Lathliss, Dragon Queen"});
    CHECK(eq.classes[1].members == std::vector<std::string>{"Other"});
    CHECK(log.str().find("card not found: 'missing'") != std::string::npos);
}

TEST_CASE("bucket policy: structured full names never fall back to ambiguous prefixes")
{
    EquivReport eq;
    eq.classes = {{{"Ulamog, the Ceaseless Hunger"}, {}},
                  {{"Ulamog, the Infinite Gyre"}, {}}};
    std::ostringstream log;
    CHECK_THROWS_AS(ApplyBucketMergeSpec(eq, R"([["Ulamog","Ulamog, the Infinite Gyre"]])", log),
                    std::runtime_error);
    CHECK(eq.classes.size() == 2);
    CHECK_THROWS_AS(ApplyBucketMergeSpec(eq, R"([["Ulamog, the Infinite Gyre"]])", log),
                    std::runtime_error);
    CHECK_THROWS_AS(ApplyBucketMergeSpec(eq, R"([["Ulamog, the Infinite Gyre",3]])", log),
                    std::runtime_error);
    CHECK_THROWS_AS(ApplyBucketMergeSpec(eq, R"([["A","B"]]trailing)", log), std::runtime_error);
}

TEST_CASE("bucket policy: the shipped Cyclone ruling names only the approved Ulamog pair")
{
    const std::filesystem::path deck = "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod";
    if (!std::filesystem::exists(deck)) { return; }
    const BucketPolicy pol = LoadBucketPolicy(deck);
    REQUIRE(pol.merge.size() == 1);
    CHECK(pol.keep_apart.empty());
    CHECK(pol.merge[0].cards == std::vector<std::string>{
        "Ulamog, the Ceaseless Hunger", "Ulamog, the Infinite Gyre"});
}

TEST_CASE("bucket policy: a one-card group is rejected")
{
    // A group of one expresses nothing and is almost certainly a typo for a real pairing.
    const auto deck = WritePolicy("single", R"({
      "keep_apart": [ { "cards": ["A"], "why": "..." } ]
    })");
    CHECK_THROWS_AS(LoadBucketPolicy(deck), std::runtime_error);
}

TEST_CASE("bucket policy: naming a card the deck does not contain is an ERROR, not a no-op")
{
    // THE failure this file exists to prevent: a rename or a decklist edit quietly turns a
    // deliberate decision into no decision at all, and the next generation merges the pair again.
    const auto deck = WritePolicy("unknown_card", R"({
      "keep_apart": [ { "cards": ["Colossus Hammer", "O-Naginatta"], "why": "typo in the second name" } ]
    })");
    const BucketPolicy pol = LoadBucketPolicy(deck);
    const std::vector<std::string> deck_cards = { "Colossus Hammer", "O-Naginata", "Bonesplitter" };
    CHECK_THROWS_AS(ValidateBucketPolicy(pol, deck_cards), std::runtime_error);

    // The correctly-spelled ruling validates against the same decklist.
    const auto ok_deck = WritePolicy("known_card", R"({
      "keep_apart": [ { "cards": ["Colossus Hammer", "O-Naginata"], "why": "opposite enablers" } ]
    })");
    CHECK_NOTHROW(ValidateBucketPolicy(LoadBucketPolicy(ok_deck), deck_cards));

    // An empty policy validates against any decklist (nothing to check).
    CHECK_NOTHROW(ValidateBucketPolicy(BucketPolicy{}, {}));
}

TEST_CASE("bucket policy: the shipped KittyEquipment ruling loads and keeps the pair apart")
{
    // The real file, not a fixture -- so an edit that breaks the format fails the suite rather than
    // a generation hours later.
    const std::filesystem::path deck = "decks/Kitty Equipment/v1-kemba-balan/Kitty Equipment.cod";
    if (!std::filesystem::exists(deck)) { return; }   // running outside the repo root
    const BucketPolicy pol = LoadBucketPolicy(deck);
    REQUIRE_FALSE(pol.Empty());
    CHECK(pol.MustKeepApart("Colossus Hammer", "O-Naginata"));
    REQUIRE(pol.keep_apart.size() == 1);
    CHECK_FALSE(pol.keep_apart[0].why.empty());
}

// ---- conditional_merge (2026-12-02, Walls) ------------------------------------------------------

namespace
{
// The Walls K=19 physical bucketing (tier-1 merges + the by-construction fetch class), in a fixed
// order so the tests can name indices.
const std::vector<std::vector<std::string>> kWallsBuckets = {
    {"Wall of Omens"},                               // 0
    {"Wall of Blossoms"},                            // 1
    {"Plains"},                                      // 2
    {"Temple Garden", "Razorverge Thicket"},         // 3
    {"Forest", "Boseiju, Who Endures"},              // 4
    {"Birds of Paradise"},                           // 5
    {"Hallowed Fountain"},                           // 6
    {"Breeding Pool"},                               // 7
    {"Spara's Headquarters"},                        // 8
    {"Windswept Heath", "Flooded Strand"},           // 9
    {"Wall of Denial"},                              // 10
    {"Shield Sphere"},                               // 11
    {"Assault Formation"},                           // 12
    {"Green Sun's Zenith"},                          // 13
    {"Perimeter Captain"},                           // 14
    {"Arcades, the Strategist"},                     // 15
    {"Overgrown Battlement"},                        // 16
    {"Tree of Redemption"},                          // 17
    {"Jaddi Offshoot"},                              // 18
};

std::vector<std::string> WallsNames()
{
    std::vector<std::string> n;
    for (const auto& b : kWallsBuckets) { n.insert(n.end(), b.begin(), b.end()); }
    return n;
}

const char* kWallsRule = R"({
  "conditional_merge": [
    { "cards": ["Wall of Omens", "Wall of Blossoms"],
      "requires": {
        "W": ["Plains", "Temple Garden", "Razorverge Thicket", "Hallowed Fountain",
              "Spara's Headquarters", "Windswept Heath", "Flooded Strand", "Birds of Paradise"],
        "G": ["Forest", "Boseiju, Who Endures", "Temple Garden", "Razorverge Thicket",
              "Breeding Pool", "Spara's Headquarters", "Windswept Heath", "Flooded Strand"] },
      "why": "test" }
  ]
})";

std::vector<int> Hand(std::initializer_list<std::pair<int, int>> bc)
{
    std::vector<int> h(kWallsBuckets.size(), 0);
    for (auto [b, c] : bc) { h[static_cast<std::size_t>(b)] = c; }
    return h;
}
}  // namespace

TEST_CASE("bucket policy: conditional_merge parses, validates and resolves onto physical buckets")
{
    const BucketPolicy pol = LoadBucketPolicy(WritePolicy("cond_walls", kWallsRule));
    REQUIRE_FALSE(pol.Empty());   // a conditional-only policy must still reach the generator
    REQUIRE(pol.conditional_merge.size() == 1);
    CHECK(pol.MergeSpec().empty());   // never an unconditional merge
    CHECK_NOTHROW(ValidateBucketPolicy(pol, WallsNames()));
    const auto rules = ResolveConditionalMerge(pol, kWallsBuckets);
    REQUIRE(rules.size() == 1);
    CHECK(rules[0].members == std::vector<int>{0, 1});
    REQUIRE(rules[0].reqs.size() == 2);   // std::map order: "G" then "W"
    CHECK(rules[0].reqs[0] == std::vector<int>{3, 4, 7, 8, 9});
    CHECK(rules[0].reqs[1] == std::vector<int>{2, 3, 5, 6, 8, 9});
}

TEST_CASE("bucket policy: conditional_merge eligibility key on Walls hands")
{
    const BucketPolicy pol = LoadBucketPolicy(WritePolicy("cond_walls_key", kWallsRule));
    const auto rules = ResolveConditionalMerge(pol, kWallsBuckets);
    auto eligible = [&](const std::vector<int>& h) { return ConditionalAliasEligible(rules[0], h); };

    // Omens + Plains only: white but no green -> NOT eligible (Blossoms would be uncastable).
    CHECK_FALSE(eligible(Hand({{0, 1}, {2, 1}})));
    // Omens + Temple Garden: the dual satisfies both keys -> eligible.
    CHECK(eligible(Hand({{0, 1}, {3, 1}})));
    // Blossoms + Birds + Forest: Forest is G, Birds is W -> eligible.
    CHECK(eligible(Hand({{1, 1}, {5, 1}, {4, 1}})));
    // Omens + Birds alone: Birds counts for W only (casting it needs G) -> NOT eligible.
    CHECK_FALSE(eligible(Hand({{0, 1}, {5, 1}})));
    // Both colours but no wall -> nothing to fold, not eligible.
    CHECK_FALSE(eligible(Hand({{3, 2}, {12, 1}})));
    // A fetch alone reaches both colours.
    CHECK(eligible(Hand({{1, 2}, {9, 1}})));

    // Keys: eligible hands that differ only in the Omens/Blossoms split share a key...
    const auto k_omens    = ConditionalAliasKey(rules, Hand({{0, 2}, {3, 1}, {11, 1}}));
    const auto k_split    = ConditionalAliasKey(rules, Hand({{0, 1}, {1, 1}, {3, 1}, {11, 1}}));
    const auto k_blossoms = ConditionalAliasKey(rules, Hand({{1, 2}, {3, 1}, {11, 1}}));
    CHECK(k_omens == k_split);
    CHECK(k_split == k_blossoms);
    CHECK(k_omens.size() == kWallsBuckets.size() + 1);   // + one eligibility bit
    CHECK(k_omens.back() == 1);
    CHECK(k_omens[0] == 2);
    CHECK(k_omens[1] == 0);
    // ...but ineligible ones stay exact.
    const auto k_o = ConditionalAliasKey(rules, Hand({{0, 1}, {2, 1}}));
    const auto k_b = ConditionalAliasKey(rules, Hand({{1, 1}, {2, 1}}));
    CHECK(k_o != k_b);
    CHECK(k_o.back() == 0);
    CHECK(k_o == [] { auto h = Hand({{0, 1}, {2, 1}}); h.push_back(0); return h; }());
    // A different non-rule bucket never shares.
    CHECK(ConditionalAliasKey(rules, Hand({{0, 1}, {3, 1}}))
          != ConditionalAliasKey(rules, Hand({{1, 1}, {4, 1}})));
}

TEST_CASE("bucket policy: conditional_merge Canonical is order-insensitive, why-blind, and additive")
{
    const auto a = WritePolicy("cond_canon_a", R"({
      "merge": [ { "cards": ["P", "Q"], "why": "x" } ],
      "conditional_merge": [ { "cards": ["A", "B"], "requires": { "W": ["L1", "L2"], "G": ["L3"] },
                               "why": "one" } ] })");
    const auto b = WritePolicy("cond_canon_b", R"({
      "conditional_merge": [ { "cards": ["B", "A"], "requires": { "G": ["L3"], "W": ["L2", "L1"] },
                               "why": "completely different prose" } ],
      "merge": [ { "cards": ["Q", "P"], "why": "y" } ] })");
    CHECK(LoadBucketPolicy(a).Canonical() == LoadBucketPolicy(b).Canonical());
    const auto c = WritePolicy("cond_canon_c", R"({
      "merge": [ { "cards": ["P", "Q"], "why": "x" } ],
      "conditional_merge": [ { "cards": ["A", "B"], "requires": { "W": ["L1"], "G": ["L3"] },
                               "why": "one" } ] })");
    CHECK(LoadBucketPolicy(a).Canonical() != LoadBucketPolicy(c).Canonical());
    // Without conditional rules the canonical text is exactly what it was before the feature.
    const auto d = WritePolicy("cond_canon_d", R"({ "merge": [ { "cards": ["P", "Q"], "why": "x" } ] })");
    CHECK(LoadBucketPolicy(d).Canonical() == "merge|P|Q\n");
    CHECK(LoadBucketPolicy(d).ConditionalCanonical().empty());
    CHECK(LoadBucketPolicy(a).Canonical() == "merge|P|Q\n" + LoadBucketPolicy(a).ConditionalCanonical());
}

TEST_CASE("bucket policy: malformed conditional_merge rules are rejected")
{
    // No why.
    CHECK_THROWS_AS(LoadBucketPolicy(WritePolicy("cond_nowhy", R"({ "conditional_merge": [
        { "cards": ["A", "B"], "requires": { "W": ["L"] } } ] })")), std::runtime_error);
    // No requires (that is an unconditional merge) / misspelled key / empty object / empty list.
    CHECK_THROWS_AS(LoadBucketPolicy(WritePolicy("cond_noreq", R"({ "conditional_merge": [
        { "cards": ["A", "B"], "require": { "W": ["L"] }, "why": "x" } ] })")), std::runtime_error);
    CHECK_THROWS_AS(LoadBucketPolicy(WritePolicy("cond_emptyreq", R"({ "conditional_merge": [
        { "cards": ["A", "B"], "requires": {}, "why": "x" } ] })")), std::runtime_error);
    CHECK_THROWS_AS(LoadBucketPolicy(WritePolicy("cond_emptylist", R"({ "conditional_merge": [
        { "cards": ["A", "B"], "requires": { "W": [] }, "why": "x" } ] })")), std::runtime_error);
    // One card.
    CHECK_THROWS_AS(LoadBucketPolicy(WritePolicy("cond_one", R"({ "conditional_merge": [
        { "cards": ["A"], "requires": { "W": ["L"] }, "why": "x" } ] })")), std::runtime_error);

    const std::vector<std::string> names = WallsNames();
    // A name the deck does not contain (in cards, then in requires).
    CHECK_THROWS_AS(ValidateBucketPolicy(LoadBucketPolicy(WritePolicy("cond_unk1", R"({ "conditional_merge": [
        { "cards": ["Wall of Omens", "Wall of Blosoms"], "requires": { "W": ["Plains"] }, "why": "x" } ] })")),
        names), std::runtime_error);
    CHECK_THROWS_AS(ValidateBucketPolicy(LoadBucketPolicy(WritePolicy("cond_unk2", R"({ "conditional_merge": [
        { "cards": ["Wall of Omens", "Wall of Blossoms"], "requires": { "W": ["Plain"] }, "why": "x" } ] })")),
        names), std::runtime_error);
    // A member that is also a requirement.
    CHECK_THROWS_AS(ValidateBucketPolicy(LoadBucketPolicy(WritePolicy("cond_selfreq", R"({ "conditional_merge": [
        { "cards": ["Wall of Omens", "Wall of Blossoms"], "requires": { "W": ["Wall of Omens"] }, "why": "x" } ] })")),
        names), std::runtime_error);
    // A card in two rules.
    CHECK_THROWS_AS(ValidateBucketPolicy(LoadBucketPolicy(WritePolicy("cond_two", R"({ "conditional_merge": [
        { "cards": ["Wall of Omens", "Wall of Blossoms"], "requires": { "W": ["Plains"] }, "why": "x" },
        { "cards": ["Wall of Omens", "Wall of Denial"], "requires": { "W": ["Plains"] }, "why": "y" } ] })")),
        names), std::runtime_error);

    // Bucket level: a member merged with another card is not its own bucket.
    const BucketPolicy merged_member = LoadBucketPolicy(WritePolicy("cond_merged", R"({ "conditional_merge": [
        { "cards": ["Temple Garden", "Plains"], "requires": { "G": ["Forest", "Boseiju, Who Endures"] },
          "why": "x" } ] })"));
    CHECK_NOTHROW(ValidateBucketPolicy(merged_member, names));
    CHECK_THROWS_AS(ResolveConditionalMerge(merged_member, kWallsBuckets), std::runtime_error);
    // Bucket level: a requirement naming half a physical bucket (Forest without Boseiju).
    const BucketPolicy half = LoadBucketPolicy(WritePolicy("cond_half", R"({ "conditional_merge": [
        { "cards": ["Wall of Omens", "Wall of Blossoms"], "requires": { "G": ["Forest"] }, "why": "x" } ] })"));
    CHECK_NOTHROW(ValidateBucketPolicy(half, names));
    CHECK_THROWS_AS(ResolveConditionalMerge(half, kWallsBuckets), std::runtime_error);
}

TEST_CASE("bucket policy: the shipped Walls ruling resolves and keeps tier 1 unchanged")
{
    const std::filesystem::path deck = "decks/Walls/Walls.cod";
    if (!std::filesystem::exists(deck)) { return; }   // running outside the repo root
    const BucketPolicy pol = LoadBucketPolicy(deck);
    REQUIRE(pol.merge.size() == 2);
    REQUIRE(pol.conditional_merge.size() == 1);
    CHECK(pol.conditional_merge[0].cards == std::vector<std::string>{"Wall of Omens", "Wall of Blossoms"});
    CHECK_FALSE(pol.conditional_merge[0].why.empty());
    CHECK_NOTHROW(ValidateBucketPolicy(pol, WallsNames()));
    const auto rules = ResolveConditionalMerge(pol, kWallsBuckets);
    REQUIRE(rules.size() == 1);
    REQUIRE(rules[0].reqs.size() == 2);
    CHECK(rules[0].reqs[0] == std::vector<int>{3, 4, 7, 8, 9});   // G
    CHECK(rules[0].reqs[1] == std::vector<int>{2, 3, 5, 6, 8, 9});   // W
}
