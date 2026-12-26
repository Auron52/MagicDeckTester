// Enchanted Evening duel hand evaluator (src/ai/duel/EeHandEval.h; docs/design/duel-keep-policy-proposal.md).
// USER 2026-12-26: "To start I would fix the discard heuristic for EE and have it take over from the default keep and
// bottoming." Pins: the opponent terms (general, from card data), the shed ladder on fixed hands, the set6 keep and
// bottom instances, an opponent-dependent shed and keep, the in-game board term, and the hooks on the duel class.
// Expected numbers come from scripts/duel_ee_handeval_offline.py (same rules; its Monte Carlo uses another RNG, so the
// mulligan tables are compared with a tolerance).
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
}  // namespace

TEST_CASE("ee handeval: opponent terms from the opponents' decklists (general, card data)")
{
    const eehand::OppTerms st = TermsVs(kStompy), me = TermsVs(kMerfolk), cy = TermsVs(kCyclone), mb = TermsVs(kMBurn);
    // Creature decks saturate the creature answers; Burn's few creatures and walkers do not.
    CHECK(st.oring == doctest::Approx(1.0)); CHECK(st.wave == doctest::Approx(1.0));
    CHECK(me.oring == doctest::Approx(1.0)); CHECK(me.wave == doctest::Approx(1.0));
    CHECK(mb.oring == doctest::Approx(0.575)); CHECK(mb.wave == doctest::Approx(0.35));
    // Force of Vigor / Calming Verse: Unpredictable Cyclone is Cyclone's lock piece (weight 4): 16/20.
    CHECK(cy.fov == doctest::Approx(0.8)); CHECK(cy.verse == doctest::Approx(0.8));
    CHECK(st.fov == doctest::Approx(0.1875)); CHECK(me.fov == doctest::Approx(0.225));
    CHECK(mb.fov == doctest::Approx(0.0)); CHECK(mb.verse == doctest::Approx(0.0));
    CHECK(cy.wave == doctest::Approx(0.7));
}

TEST_CASE("ee handeval: hand values match the offline mirror")
{
    const auto h1 = EhHand({ "Idyllic Tutor", "Opalescence", "Windswept Heath", "Plains", "Temple Garden", "Plains",
                             "Parallax Wave" });
    CHECK(eehand::HandValue(h1, {}, true, TermsVs(kStompy)) == doctest::Approx(6.75));
    CHECK(eehand::HandValue(h1, {}, true, TermsVs(kCyclone)) == doctest::Approx(6.675));
    CHECK(eehand::HandValue(h1, {}, true, TermsVs(kMBurn)) == doctest::Approx(6.5875));
}

TEST_CASE("ee handeval: mulligan tables agree with the offline mirror (Monte Carlo tolerance)")
{
    const std::vector<Card> deck = EeDeckCards();
    REQUIRE(deck.size() == 60);
    const eehand::MullTable& st = eehand::TableFor(deck, true, TermsVs(kStompy));
    CHECK(std::fabs(st.W[1] - 4.271) < 0.08);
    CHECK(std::fabs(st.W[2] - 3.063) < 0.08);
    CHECK(std::fabs(st.W[3] - 1.633) < 0.08);
    const eehand::MullTable& mb = eehand::TableFor(deck, false, TermsVs(kMBurn));
    CHECK(std::fabs(mb.W[1] - 4.193) < 0.08);
    // Deterministic and cached: the same inputs give the same object.
    CHECK(&eehand::TableFor(deck, true, TermsVs(kStompy)) == &st);
}

TEST_CASE("ee handeval: set6 EE-Merfolk instance -- the Opalescence + Wave + tutor 4-lander is a keep")
{
    // logs/duel/set6-review/EE-Merfolk.md games 1 and 3, seq 1: the profile's curve_check two_drop mulliganed it.
    const std::vector<Card> deck = EeDeckCards();
    const auto h = EhHand({ "Idyllic Tutor", "Opalescence", "Windswept Heath", "Plains", "Temple Garden", "Plains",
                            "Parallax Wave" });
    for (int o = 0; o < 4; ++o)
    {
        CHECK(eehand::Decide(deck, h, 0, true, TermsVs(o)) == KeepGuard::ForceKeep);
        CHECK(eehand::Decide(deck, h, 0, false, TermsVs(o)) == KeepGuard::ForceKeep);
    }
}

TEST_CASE("ee handeval: set6 EE-Merfolk instance -- the 6-card bottom is the third Opalescence, not a land")
{
    // The same review, seq 2: the clairvoyant bottom kept Opalescence x3 and two lands and bottomed the Forest.
    const auto h = EhHand({ "Opalescence", "Opalescence", "Opalescence", "Wild Growth", "Temple Garden",
                            "Sunpetal Grove", "Forest" });
    const std::vector<int> keep = eehand::BestKeep(h, 6, true, TermsVs(kMerfolk));
    const std::vector<std::string> kept = Names(h, keep);
    CHECK(std::count(kept.begin(), kept.end(), std::string("Opalescence")) == 2);
    CHECK(std::count(kept.begin(), kept.end(), std::string("Forest")) == 1);
}

TEST_CASE("ee handeval: the shed ladder on a fixed hand covers the hand once, excess first")
{
    // 6 lands + Opalescence + Wave: the 6th and 5th lands go first, the lock pair last.
    const auto h = EhHand({ "Forest", "Plains", "Temple Garden", "Windswept Heath", "Wooded Foothills", "Sunpetal Grove",
                            "Opalescence", "Parallax Wave" });
    const std::vector<int> order = eehand::ShedOrder(h, {}, true, TermsVs(kStompy));
    REQUIRE(order.size() == h.size());
    CHECK(std::set<int>(order.begin(), order.end()).size() == h.size());
    const std::vector<std::string> n = Names(h, order);
    CHECK(n[0] == "Sunpetal Grove");   // land #6 (worst land rank), utility 0.1
    CHECK(n[1] == "Plains");           // land #5
    // The pair survives every land beyond the third.
    const auto pos = [&](const char* name) { return std::find(n.begin(), n.end(), std::string(name)) - n.begin(); };
    CHECK(pos("Opalescence") > pos("Forest"));
    CHECK(pos("Parallax Wave") > pos("Forest"));
}

TEST_CASE("ee handeval: opponent-aware shed -- Calming Verse is kept against Cyclone, shed first against Burn")
{
    const auto h = EhHand({ "Calming Verse", "Exploration", "Forest", "Temple Garden", "Windswept Heath",
                            "Opalescence", "Utopia Sprawl" });
    const std::vector<std::string> vb = Names(h, eehand::ShedOrder(h, {}, true, TermsVs(kMBurn)));
    const std::vector<std::string> vc = Names(h, eehand::ShedOrder(h, {}, true, TermsVs(kCyclone)));
    CHECK(vb[0] == "Calming Verse");   // 0.15: no enchantment to hit
    CHECK(vc[0] == "Exploration");     // Verse 0.15 + 0.6 * 0.8 = 0.63 against four Cyclones
}

TEST_CASE("ee handeval: opponent-aware keep -- an answer-heavy hand keeps against Cyclone, mulligans against Burn")
{
    const std::vector<Card> deck = EeDeckCards();
    const auto h = EhHand({ "Calming Verse", "Enchantress's Presence", "Force of Vigor", "Force of Vigor", "Forest",
                            "Oblivion Ring", "Temple Garden" });
    CHECK(eehand::Decide(deck, h, 0, true, TermsVs(kCyclone)) == KeepGuard::ForceKeep);
    CHECK(eehand::Decide(deck, h, 0, true, TermsVs(kMBurn)) == KeepGuard::ForceMulligan);
}

TEST_CASE("ee handeval: forced keep at four cards")
{
    const std::vector<Card> deck = EeDeckCards();
    const auto h = EhHand({ "Forest", "Forest", "Forest", "Forest", "Forest", "Forest", "Plains" });
    CHECK(eehand::Decide(deck, h, 3, true, TermsVs(kStompy)) == KeepGuard::ForceKeep);
    CHECK(eehand::Decide(deck, h, 0, true, TermsVs(kStompy)) == KeepGuard::ForceMulligan);
}

TEST_CASE("ee handeval: in game an opposing target raises the answer's term to 1")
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

TEST_CASE("ee handeval: the duel class keeps / bottoms / sheds through the evaluator, and the arm restores the old")
{
    const DecisionProvider& prov = EeDuelVs(kMerfolk);
    REQUIRE(prov.IsDuelProvider());
    GameState s;
    s.active_player_index = 0;
    s.on_the_play = true;
    const std::vector<Card> deck = EeDeckCards();
    const auto h = EhHand({ "Idyllic Tutor", "Opalescence", "Windswept Heath", "Plains", "Temple Garden", "Plains",
                            "Parallax Wave" }, 900);
    // library = the deck minus one copy of each hand name
    std::vector<Card> lib = deck;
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

TEST_CASE("ee handeval: set6 EE-Stompy seq 3 -- with two fetches the Evening + Verse pair gets no bonus; Verse goes")
{
    // logs/duel/set6-review/EE-Stompy.md: the same 7 bottomed Enchanted Evening in one seat and Calming Verse in the
    // other. Calming Verse hits only Call of the Wild / World War Hulk here; 5 mana is far off with two lands.
    const auto h = EhHand({ "Windswept Heath", "Calming Verse", "Wooded Foothills", "Sterling Grove", "Enchanted Evening",
                            "Force of Vigor", "Parallax Wave" });
    for (bool play : { true, false })
    {
        const std::vector<int> keep = eehand::BestKeep(h, 6, play, TermsVs(kStompy));
        const std::vector<std::string> kept = Names(h, keep);
        CHECK(std::find(kept.begin(), kept.end(), std::string("Calming Verse")) == kept.end());
    }
}
