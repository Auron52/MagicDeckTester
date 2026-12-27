// Enchanted Evening duel BUCKET hand policy (src/ai/duel/EeHandEval.h, BucketKeep.h; docs/design/duel-keep-policy-proposal.md).
// USER 2026-12-26: "To start I would fix the discard heuristic for EE and have it take over from the default keep and
// bottoming" / "Determine what to keep based on how well our buckets are filled" (the keep is a STOPGAP). Pins: the
// opponent terms (general, from card data), the bucket curves on fixed hands (net of board, LOCKED regime), the fill, the
// mulligan tables against the offline mirror, the set6 keep and bottom instances, opponent-dependent shed and keep, the
// in-game board term, and the hooks on the duel class. Expected numbers come from scripts/duel_ee_handeval_offline.py
// (same rules; its Monte Carlo uses another RNG, so the mulligan tables are compared with a tolerance).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/EeHandEval.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/HeuristicArm.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <numeric>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& EhDef(const std::string& name)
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

std::vector<Card> EhHand(const std::vector<std::string>& names, int base = 1)
{
    std::vector<Card> out;
    for (const std::string& n : names) { Card c = EhDef(n).card; c.m_number = base++; out.push_back(c); }
    return out;
}

const Decklist& EhDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    EhDef("Forest");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}

const char* const kEE = "decks/Enchanted Evening/Enchanted Evening.cod";
const char* const kOpp[4] = { "decks/Stompy Surprise/Stompy Surprise.cod", "decks/Merfolk/Merfolk.cod",
                              "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod",
                              "decks/Midrange Burn/Midrange Burn.cod" };
enum { kStompy = 0, kMerfolk = 1, kCyclone = 2, kMBurn = 3 };

// EE's duel provider against opponent `o`, with that opponent's real profile (its duel class names its lock pieces).
const DecisionProvider& EeDuelVs(int o, duelprov::OpponentProfile* prof = nullptr)
{
    const Decklist& ee = EhDeck(kEE);
    const Decklist& opp = EhDeck(kOpp[o]);
    return duelprov::SelectDuelProvider(DetectDecisionProvider(ee), opp, DetectDecisionProvider(opp), prof);
}

eehand::OppTerms TermsVs(int o)
{
    duelprov::OpponentProfile p;
    EeDuelVs(o, &p);
    return eehand::TermsFor(p);
}

std::vector<Card> EeDeckCards()
{
    std::vector<Card> d;
    int num = 500;
    for (const Card& c : EhDeck(kEE).mainboard) { Card x = EhDef(c.m_name.str()).card; x.m_number = num++; d.push_back(x); }
    return d;
}

std::vector<std::string> Names(const std::vector<Card>& h, const std::vector<int>& idx)
{
    std::vector<std::string> out;
    for (int i : idx) { out.push_back(h[static_cast<std::size_t>(i)].m_name.str()); }
    return out;
}

double Sum(const std::vector<double>& v) { return std::accumulate(v.begin(), v.end(), 0.0); }

const std::vector<std::string> kMerfolkKeep = { "Idyllic Tutor", "Opalescence", "Windswept Heath", "Plains", "Temple Garden",
                                                "Plains", "Parallax Wave" };
const std::vector<std::string> kStompySeq3 = { "Windswept Heath", "Calming Verse", "Wooded Foothills", "Sterling Grove",
                                               "Enchanted Evening", "Force of Vigor", "Parallax Wave" };
}  // namespace

TEST_CASE("ee buckets: opponent terms from the opponents' decklists (general, card data)")
{
    const eehand::OppTerms st = TermsVs(kStompy), me = TermsVs(kMerfolk), cy = TermsVs(kCyclone), mb = TermsVs(kMBurn);
    CHECK(st.oring == doctest::Approx(1.0)); CHECK(st.wave == doctest::Approx(1.0));
    CHECK(me.oring == doctest::Approx(1.0)); CHECK(me.wave == doctest::Approx(1.0));
    CHECK(mb.oring == doctest::Approx(0.575)); CHECK(mb.wave == doctest::Approx(0.35));
    // Unpredictable Cyclone is Cyclone's lock piece (weight 4): 16/20.
    CHECK(cy.fov == doctest::Approx(0.8)); CHECK(cy.verse == doctest::Approx(0.8));
    CHECK(st.fov == doctest::Approx(0.1875)); CHECK(me.fov == doctest::Approx(0.225));
    CHECK(mb.fov == doctest::Approx(0.0)); CHECK(mb.verse == doctest::Approx(0.0));
    CHECK(cy.wave == doctest::Approx(0.7));
    // Interaction value: removal scales strongly (clamp 0.1..2 around T = 0.5); counters / discard barely move.
    CHECK(eehand::InteractionValue(eehand::InteractionClass::Removal, 1.0) == doctest::Approx(0.8));
    CHECK(eehand::InteractionValue(eehand::InteractionClass::Removal, 0.0) == doctest::Approx(0.04));
    CHECK(eehand::InteractionValue(eehand::InteractionClass::Counter, 0.0) == doctest::Approx(0.32));
    CHECK(eehand::InteractionClassOf(EhDef("Oblivion Ring").params) == eehand::InteractionClass::Removal);
    CHECK(eehand::InteractionClassOf(EhDef("Force of Vigor").params) == eehand::InteractionClass::TypeHate);
}

TEST_CASE("ee buckets: the curves on fixed hands (static values match the offline mirror)")
{
    // Lock pieces fill their slots at 1.0; the tutor stands in for the missing Evening (0.75); lands down the mana curve.
    const auto h1 = EhHand(kMerfolkKeep);
    const std::vector<double> v1 = eehand::StaticValues(h1, {}, TermsVs(kStompy));
    const std::vector<double> e1 = { 0.75, 1.0, 1.0, 0.85, 1.0, 0.5, 1.0 };
    REQUIRE(v1.size() == e1.size());
    for (std::size_t i = 0; i < e1.size(); ++i) { CHECK(v1[i] == doctest::Approx(e1[i])); }
    // Duplicates drop steeply: Opalescence 1.0 / 0.3 / 0.05.
    const auto h2 = EhHand({ "Opalescence", "Opalescence", "Opalescence", "Wild Growth", "Temple Garden", "Sunpetal Grove",
                             "Forest" });
    const std::vector<double> v2 = eehand::StaticValues(h2, {}, TermsVs(kMerfolk));
    CHECK(v2[0] == doctest::Approx(1.0)); CHECK(v2[1] == doctest::Approx(0.3)); CHECK(v2[2] == doctest::Approx(0.05));
    // Interaction, opponent-scaled: O-Ring first (removal 0.8 vs Stompy), FoV 2nd (0.15 x 0.6), Verse a 2nd type-hate.
    const auto h5 = EhHand({ "Calming Verse", "Enchantress's Presence", "Force of Vigor", "Force of Vigor", "Forest",
                             "Oblivion Ring", "Temple Garden" });
    CHECK(Sum(eehand::StaticValues(h5, {}, TermsVs(kStompy))) == doctest::Approx(3.4575));
    CHECK(Sum(eehand::StaticValues(h5, {}, TermsVs(kCyclone))) == doctest::Approx(4.004));
    CHECK(Sum(eehand::StaticValues(h5, {}, TermsVs(kMBurn))) == doctest::Approx(3.004));
}

TEST_CASE("ee buckets: quotas are net of board -- lands in play take the first mana slots")
{
    const auto board = EhHand({ "Forest", "Windswept Heath", "Plains" }, 100);
    const auto h = EhHand({ "Forest", "Plains", "Temple Garden", "Opalescence" });
    const std::vector<double> v = eehand::StaticValues(h, board, TermsVs(kStompy));
    CHECK(v[0] == doctest::Approx(0.3));   // mana #5
    CHECK(v[1] == doctest::Approx(0.1));   // beyond the quota
    CHECK(v[2] == doctest::Approx(0.5));   // mana #4 (the dual first)
    CHECK(v[3] == doctest::Approx(1.0));
}

TEST_CASE("ee buckets: LOCKED regime -- lands shed first, one Force of Vigor kept last")
{
    const auto board = EhHand({ "Enchanted Evening", "Opalescence" }, 100);
    const auto h = EhHand({ "Forest", "Oblivion Ring", "Wild Growth", "Force of Vigor", "Enchantress's Presence" });
    const std::vector<std::string> n = Names(h, eehand::ShedOrder(h, board, TermsVs(kStompy)));
    REQUIRE(n.size() == 5);
    CHECK(n[0] == "Forest");
    CHECK(n[1] == "Oblivion Ring");
    CHECK(n[4] == "Force of Vigor");
}

TEST_CASE("ee buckets: fill on a fixed hand -- a spell counts only when castable on the turn")
{
    // Two fetches, nothing castable but the pitched Force of Vigor on turn 1, Sterling Grove from turn 2.
    const auto h = EhHand(kStompySeq3);
    const auto f1 = eehand::Fill(h, 1, TermsVs(kStompy));
    const auto f4 = eehand::Fill(h, 4, TermsVs(kStompy));
    CHECK(f1.first == doctest::Approx(2.15)); CHECK(f1.second == 3);
    CHECK(f4.first == doctest::Approx(2.9)); CHECK(f4.second == 4);
    const auto g = eehand::Fill(EhHand(kMerfolkKeep), 4, TermsVs(kStompy));
    CHECK(g.first == doctest::Approx(6.1)); CHECK(g.second == 7);
}

TEST_CASE("ee buckets: mulligan tables agree with the offline mirror (Monte Carlo tolerance)")
{
    const std::vector<Card> deck = EeDeckCards();
    REQUIRE(deck.size() == 60);
    const eehand::TableView st = eehand::TableFor(deck, true, TermsVs(kStompy));
    CHECK(std::fabs(st.r - 0.719) < 0.02);
    CHECK(std::fabs(st.W[1] - 9.882) < 0.15);
    CHECK(std::fabs(st.W[2] - 8.816) < 0.15);
    CHECK(std::fabs(st.W[3] - 7.338) < 0.15);
    const eehand::TableView sd = eehand::TableFor(deck, false, TermsVs(kStompy));
    CHECK(std::fabs(sd.W[1] - 10.727) < 0.15);
    // Deterministic and cached.
    CHECK(eehand::TableFor(deck, true, TermsVs(kStompy)).W[1] == st.W[1]);
}

TEST_CASE("ee buckets: set6 EE-Merfolk instance -- the Opalescence + Wave + tutor 4-lander is a keep")
{
    // logs/duel/set6-review/EE-Merfolk.md games 1 and 3, seq 1: the profile's curve_check two_drop mulliganed it.
    const std::vector<Card> deck = EeDeckCards();
    const auto h = EhHand(kMerfolkKeep);
    for (int o = 0; o < 4; ++o)
    {
        CHECK(eehand::Decide(deck, h, 0, true, TermsVs(o)) == KeepGuard::ForceKeep);
        CHECK(eehand::Decide(deck, h, 0, false, TermsVs(o)) == KeepGuard::ForceKeep);
    }
}

TEST_CASE("ee buckets: set6 EE-Merfolk instance -- the 6-card bottom is the third Opalescence, not a land")
{
    const auto h = EhHand({ "Opalescence", "Opalescence", "Opalescence", "Wild Growth", "Temple Garden",
                            "Sunpetal Grove", "Forest" });
    const std::vector<std::string> kept = Names(h, eehand::BottomKeep(h, 1, TermsVs(kMerfolk)));
    CHECK(std::count(kept.begin(), kept.end(), std::string("Opalescence")) == 2);
    CHECK(std::count(kept.begin(), kept.end(), std::string("Forest")) == 1);
}

TEST_CASE("ee buckets: set6 EE-Stompy seq 3 (CEN__EE__Stompy__00) -- Calming Verse is bottomed, not Enchanted Evening")
{
    // logs/duel/set6-review/EE-Stompy.md: the same 7 bottomed Enchanted Evening in one seat and Calming Verse in the
    // other. Calming Verse hits only Call of the Wild / World War Hulk here; Evening fills its lock slot.
    const auto h = EhHand(kStompySeq3);
    const std::vector<std::string> kept = Names(h, eehand::BottomKeep(h, 1, TermsVs(kStompy)));
    CHECK(std::find(kept.begin(), kept.end(), std::string("Calming Verse")) == kept.end());
    CHECK(std::find(kept.begin(), kept.end(), std::string("Enchanted Evening")) != kept.end());
}

TEST_CASE("ee buckets: opponent-aware shed -- Calming Verse is kept over Exploration against Cyclone only")
{
    const auto h = EhHand({ "Calming Verse", "Exploration", "Forest", "Temple Garden", "Windswept Heath",
                            "Opalescence", "Utopia Sprawl" });
    CHECK(Names(h, eehand::ShedOrder(h, {}, TermsVs(kMBurn)))[0] == "Calming Verse");    // no enchantment to hit
    CHECK(Names(h, eehand::ShedOrder(h, {}, TermsVs(kStompy)))[0] == "Calming Verse");   // four enchantments
    CHECK(Names(h, eehand::ShedOrder(h, {}, TermsVs(kCyclone)))[0] == "Exploration");    // four Cyclones: 0.64 > 0.4
}

TEST_CASE("ee buckets: set6 EE-Stompy seq 3 -- the 2-fetch six goes to five in both seats (stopgap keep)")
{
    // Offline mirror margins value - W2: -0.57 on the play, -0.31 on the draw (no land beyond the two fetches; only the
    // pitched Force of Vigor and Sterling Grove are castable before a third land).
    const std::vector<Card> deck = EeDeckCards();
    const auto h = EhHand(kStompySeq3);
    CHECK(eehand::Decide(deck, h, 1, true, TermsVs(kStompy)) == KeepGuard::ForceMulligan);
    CHECK(eehand::Decide(deck, h, 1, false, TermsVs(kStompy)) == KeepGuard::ForceMulligan);
}

TEST_CASE("ee buckets: opponent-dependent keep -- a two-Force-of-Vigor hand keeps vs Cyclone, mulligans vs Burn")
{
    // Mirror margins on the play: +1.20 vs Cyclone (Force of Vigor hits its artifacts), -1.19 vs Midrange Burn (nothing).
    const std::vector<Card> deck = EeDeckCards();
    const auto h = EhHand({ "Force of Vigor", "Forest", "Windswept Heath", "Opalescence", "Calming Verse",
                            "Utopia Sprawl", "Force of Vigor" });
    CHECK(eehand::Decide(deck, h, 0, true, TermsVs(kCyclone)) == KeepGuard::ForceKeep);
    CHECK(eehand::Decide(deck, h, 0, true, TermsVs(kMBurn)) == KeepGuard::ForceMulligan);
}

TEST_CASE("ee buckets: forced keep at four cards; seven lands mulligan")
{
    const std::vector<Card> deck = EeDeckCards();
    const auto h = EhHand({ "Forest", "Forest", "Forest", "Forest", "Forest", "Forest", "Plains" });
    CHECK(eehand::Decide(deck, h, 3, true, TermsVs(kStompy)) == KeepGuard::ForceKeep);
    CHECK(eehand::Decide(deck, h, 0, true, TermsVs(kStompy)) == KeepGuard::ForceMulligan);
}

TEST_CASE("ee buckets: in game an opposing target raises the answer's term to 1")
{
    duelprov::OpponentProfile p;
    EeDuelVs(kMBurn, &p);
    GameState s;
    s.active_player_index = 0;
    CHECK(eehand::TermsNow(p, s, 0).fov == doctest::Approx(0.0));
    Permanent q;
    q.card = EhDef("Aether Vial").card;
    q.controller_index = 1;
    s.battlefield.push_back(q);
    CHECK(eehand::TermsNow(p, s, 0).fov == doctest::Approx(1.0));
    CHECK(eehand::TermsNow(p, s, 0).wave == doctest::Approx(eehand::TermsFor(p).wave));
}

TEST_CASE("ee buckets: the duel class keeps / bottoms / sheds through the policy, and the arm restores the old")
{
    const DecisionProvider& prov = EeDuelVs(kMerfolk);
    REQUIRE(prov.IsDuelProvider());
    GameState s;
    s.active_player_index = 0;
    s.on_the_play = true;
    const std::vector<Card> deck = EeDeckCards();
    const auto h = EhHand(kMerfolkKeep, 900);
    std::vector<Card> lib = deck;   // the deck minus one copy of each hand name
    for (const Card& c : h)
    {
        auto it = std::find_if(lib.begin(), lib.end(), [&](const Card& x) { return x.m_name == c.m_name; });
        REQUIRE(it != lib.end());
        lib.erase(it);
    }
    for (const Card& c : lib) { s.players[0].library.push_back(c); }
    CHECK(prov.KeepFloorState(s, h, 0, true) == KeepGuard::ForceKeep);
    CHECK(prov.DuelMulliganKey().find("|eeh=") != std::string::npos);

    const auto h2 = EhHand({ "Opalescence", "Opalescence", "Opalescence", "Wild Growth", "Temple Garden",
                             "Sunpetal Grove", "Forest" }, 950);
    s.players[0].hand = h2;
    std::vector<int> bottom;
    REQUIRE(prov.BottomByProvider(s, 1, bottom));
    REQUIRE(bottom.size() == 1);
    CHECK(h2[static_cast<std::size_t>(bottom[0])].m_name == "Opalescence");
    const std::vector<int> shed = prov.CleanupDiscardShedOrder(s, nullptr);
    REQUIRE(!shed.empty());
    CHECK(h2[static_cast<std::size_t>(shed[0])].m_name == "Opalescence");

    // MTG_DUEL_EE_HANDEVAL=0 (the A/B control arm): no provider bottom, the goldfish keep floor.
    heurarm::Arm arm = heurarm::Unset();
    arm[heurarm::DUEL_EE_HANDEVAL] = 0;
    const heurarm::Arm saved = heurarm::t_arm;
    heurarm::t_arm = arm;
    std::vector<int> b2;
    CHECK_FALSE(prov.BottomByProvider(s, 1, b2));
    CHECK(prov.KeepFloorState(s, h, 0, true) == KeepGuard::Undecided);
    heurarm::t_arm = saved;
}
