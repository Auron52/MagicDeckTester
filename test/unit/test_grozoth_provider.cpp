// Grozoth G3 (2026-12-25): GrozothProvider -- routing, the certificate, Grozoth's ETB pick, the fetch policy, and the
// sound folds (Tooth and Nail, the land-entry commutation class, equivalent fetches, a redundant second Azusa).
// docs/design/analysis-Grozoth.md, section G3.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/SpellEffects.h"
#include "core/HeuristicDefaults.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ProviderHeuristicRequired.h"
#include "ai/TurnSolver.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void LoadG3()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& D3(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int g_n3 = 7000;

Card Card3(const std::string& name)
{
    Card c = D3(name).card;
    c.m_number = ++g_n3;
    return c;
}

int Put3(GameState& s, const std::string& name, bool tapped = false, bool sick = false, int ctrl = 0)
{
    Permanent p;
    p.card              = Card3(name);
    p.controller_index  = ctrl;
    p.owner_index       = ctrl;
    p.tapped            = tapped;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

void Hand3(GameState& s, const std::string& name) { s.players[0].hand.push_back(Card3(name)); }

const GrozothProvider& Prov()
{
    static const GrozothProvider p;
    return p;
}

// A fresh state on the Grozoth provider; the library holds only Grozoth-list cards (the audited pool).
GameState Fresh3(const std::vector<std::string>& library = {})
{
    LoadG3();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.m_provider          = &Prov();
    for (const std::string& n : library) { s.players[0].library.push_back(Card3(n)); }
    for (int i = 0; i < 10; ++i) { s.players[0].library.push_back(Card3("Selesnya Sanctuary")); }
    for (int i = 0; i < 20; ++i) { s.players[1].library.push_back(Card3("Forest")); }
    return s;
}

// RAII heurarm override for one slot.
struct ArmScope
{
    heurarm::Arm saved;
    ArmScope(heurarm::Slot slot, bool on) : saved(heurarm::t_arm) { heurarm::t_arm[slot] = on ? 1 : 0; }
    ~ArmScope() { heurarm::t_arm = saved; }
};

}   // namespace

TEST_CASE("Grozoth G3: the deck routes to GrozothProvider (not AntiLifegain), and the route survives a swap")
{
    LoadG3();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Grozoth/Grozoth.cod"));
    REQUIRE(!deck.mainboard.empty());
    CHECK(std::string(DetectDecisionProvider(deck).Name()) == "Grozoth");
    // Without Grozoth itself, two of Myojin / Mana Reflection / Nullstone Gargoyle / Ancient Stirrings keep the route.
    Decklist nog = deck;
    nog.mainboard.erase(std::remove_if(nog.mainboard.begin(), nog.mainboard.end(),
                        [](const Card& c) { return c.m_name.str() == "Grozoth"; }), nog.mainboard.end());
    CHECK(std::string(DetectDecisionProvider(nog).Name()) == "Grozoth");
    // One stray Gargoyle in a list of Forests does not take it.
    Decklist t;
    for (int k = 0; k < 20; ++k) { t.mainboard.push_back(D3("Forest").card); }
    t.mainboard.push_back(D3("Nullstone Gargoyle").card);
    CHECK(std::string(DetectDecisionProvider(t).Name()) != "Grozoth");
    // Grozoth's etb_tutor_hand_count is implemented (the provider-required check passes).
    CHECK(RequiredHeuristicGaps(deck, Prov()).empty());
}

TEST_CASE("Grozoth G3: the certificate counts only non-summoning-sick power, over an audited pool")
{
    GameState s = Fresh3();
    Put3(s, "Apex Altisaur");                     // 10, can attack
    Put3(s, "Void Winnower", false, true);        // 11, entered this turn
    Put3(s, "Grozoth", true);                     // 9, tapped defender: still counted (over-estimate)
    s.players[1].life = 20;
    CHECK(Prov().ProvenWinlessThisTurn(s, 0));    // 10 + 9 = 19 < 20 (the sick Winnower cannot attack)
    s.players[1].life = 19;
    CHECK(!Prov().ProvenWinlessThisTurn(s, 0));   // 19 >= 19: no proof
    s.players[1].life = 20;
    Hand3(s, "Terastodon");                       // a hand body cannot attack this turn (no haste in the pool)
    CHECK(Prov().ProvenWinlessThisTurn(s, 0));
    // A card outside the audited list anywhere we can reach declines the proof.
    s.players[0].hand.push_back(Card3("Lightning Bolt"));
    CHECK(!Prov().ProvenWinlessThisTurn(s, 0));
    s.players[0].hand.pop_back();
    CHECK(Prov().ProvenWinlessThisTurn(s, 0));
    // Not the active player's turn: no proof. Poison: no proof.
    s.active_player_index = 1;
    CHECK(!Prov().ProvenWinlessThisTurn(s, 0));
    s.active_player_index = 0;
    s.players[1].poison_counters = 1;
    CHECK(!Prov().ProvenWinlessThisTurn(s, 0));
    s.players[1].poison_counters = 0;
    {
        ArmScope off(heurarm::GROZOTH_WINLESS_CERT, false);
        CHECK(!Prov().ProvenWinlessThisTurn(s, 0));
    }
}

TEST_CASE("Grozoth G3: Grozoth's ETB list is every mana-value-9 copy (USER Q3)")
{
    GameState s = Fresh3({ "Iona, Shield of Emeria", "Terastodon", "Void Winnower", "Grozoth", "Grozoth",
                           "Nullstone Gargoyle" });
    const std::vector<std::string> l = Prov().TutorHandPutList(s, 0, D3("Grozoth").params, 999);
    CHECK(l.size() == 5u);
    CHECK(std::count(l.begin(), l.end(), std::string("Grozoth")) == 2);
    CHECK(std::find(l.begin(), l.end(), std::string("Terastodon")) == l.end());
}

TEST_CASE("Grozoth G3: the fetch order is hand-aware and one target is searched (USER Q7)")
{
    GameState s = Fresh3({ "Forest", "Temple Garden", "Breeding Pool" });
    const CardParams& heath = D3("Windswept Heath").params;
    // Grozoth in hand, only a Forest out: U is short -> Breeding Pool.
    Put3(s, "Forest");
    Hand3(s, "Grozoth");
    std::vector<std::string> r = Prov().FetchCandidates(s, 0, heath);
    REQUIRE(r.size() == 3u);
    CHECK(r.front() == "Breeding Pool");
    CHECK(Prov().FetchSearchCandidates(s, 0, heath, r).size() == 1u);
    // Iona in hand (WWW) and U already covered by three sources: Temple Garden.
    s.players[0].hand.clear();
    Hand3(s, "Iona, Shield of Emeria");
    Put3(s, "Simic Growth Chamber");
    r = Prov().FetchCandidates(s, 0, heath);
    CHECK(r.front() == "Temple Garden");
    // No colour short, Fastbond out, no Amulet: the Forest.
    s.players[0].hand.clear();
    Hand3(s, "Tooth and Nail");
    Put3(s, "Fastbond");
    r = Prov().FetchCandidates(s, 0, heath);
    CHECK(r.front() == "Forest");
    // ...but under an Amulet the dual (it enters tapped and is untapped for free).
    Put3(s, "Amulet of Vigor");
    r = Prov().FetchCandidates(s, 0, heath);
    CHECK(r.front() == "Breeding Pool");
    // The base: Breeding Pool, Temple Garden, Forest.
    CHECK(r == std::vector<std::string>{ "Breeding Pool", "Temple Garden", "Forest" });
}

TEST_CASE("Grozoth G3: Tooth and Nail folds -- entwine with no put, a free slot over an uncontested body, Q5 bodies")
{
    GameState s = Fresh3({ "Apex Altisaur", "Void Winnower", "Nullstone Gargoyle", "Trinket Mage" });
    using V = std::vector<std::string>;
    // F1: entwined with nothing put is the search mode plus {2}.
    CHECK(!Prov().ToothAndNailCandidateOk(s, 0, 2, V{ "Void Winnower", "Apex Altisaur" }, V{}));
    CHECK(Prov().ToothAndNailCandidateOk(s, 0, 0, V{ "Void Winnower", "Apex Altisaur" }, V{}));
    // F4: entwined, both found; putting only one while the other (uncontested) is in hand is dominated.
    CHECK(!Prov().ToothAndNailCandidateOk(s, 0, 2, V{ "Void Winnower", "Apex Altisaur" }, V{ "Void Winnower" }));
    CHECK(Prov().ToothAndNailCandidateOk(s, 0, 2, V{ "Void Winnower", "Apex Altisaur" },
                                         V{ "Apex Altisaur", "Void Winnower" }));
    // A contested card (Nullstone Gargoyle) never forces a slot: put {Winnower} beside a found Gargoyle stays.
    CHECK(Prov().ToothAndNailCandidateOk(s, 0, 2, V{ "Void Winnower", "Nullstone Gargoyle" }, V{ "Void Winnower" }));
    // Put mode from hand: Azusa in hand while we control one -- the legend never forces a slot.
    Hand3(s, "Azusa, Lost but Seeking");
    Put3(s, "Azusa, Lost but Seeking");
    Hand3(s, "Void Winnower");
    CHECK(Prov().ToothAndNailCandidateOk(s, 0, 1, V{}, V{ "Void Winnower" }));
    // ...but an uncontested Trinket Mage in hand does.
    Hand3(s, "Trinket Mage");
    CHECK(!Prov().ToothAndNailCandidateOk(s, 0, 1, V{}, V{ "Void Winnower" }));
    {
        ArmScope off(heurarm::GROZOTH_TN_FOLD, false);
        CHECK(Prov().ToothAndNailCandidateOk(s, 0, 1, V{}, V{ "Void Winnower" }));
        CHECK(Prov().ToothAndNailCandidateOk(s, 0, 2, V{ "Void Winnower", "Apex Altisaur" }, V{}));
    }
    // Q5: a library pick of Apex Altisaur (10) while a Void Winnower (11, {9}) copy stays unpicked is dominated.
    CHECK(!Prov().ToothAndNailCandidateOk(s, 0, 0, V{ "Apex Altisaur", "Trinket Mage" }, V{}));
    CHECK(Prov().ToothAndNailCandidateOk(s, 0, 0, V{ "Trinket Mage", "Void Winnower" }, V{}));
    {
        ArmScope off(heurarm::POWER_ONLY_BODY_FOLD, false);
        CHECK(Prov().ToothAndNailCandidateOk(s, 0, 0, V{ "Apex Altisaur", "Trinket Mage" }, V{}));
    }
}

TEST_CASE("Grozoth G3: the Tooth and Nail menu shrinks under the folds and keeps both modes and entwine")
{
    GameState s = Fresh3({ "Apex Altisaur", "Void Winnower", "Nullstone Gargoyle", "Trinket Mage", "Iona, Shield of Emeria",
                           "Blazing Archon", "Terastodon", "Grozoth", "Myojin of Life's Web" });
    for (int i = 0; i < 9; ++i) { Put3(s, "Forest"); }
    Hand3(s, "Tooth and Nail");
    Hand3(s, "Azusa, Lost but Seeking");
    auto tn_count = [&](int* modes) {
        int n = 0;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Tooth and Nail") { continue; }
            ++n;
            if (a.chosen_x >= 0 && a.chosen_x <= 2) { modes[a.chosen_x] = 1; }
        }
        return n;
    };
    int on_modes[3] = {}, off_modes[3] = {};
    const int on = tn_count(on_modes);
    int off = 0;
    {
        ArmScope a(heurarm::GROZOTH_TN_FOLD, false);
        ArmScope b(heurarm::POWER_ONLY_BODY_FOLD, false);
        off = tn_count(off_modes);
    }
    INFO("on=" << on << " off=" << off);
    CHECK(on > 0);
    CHECK(on < off);
    CHECK(on_modes[0] == 1);
    CHECK(on_modes[1] == 1);
    CHECK(on_modes[2] == 1);
}

TEST_CASE("Grozoth G3: land-entry commutation class (F3)")
{
    GameState s = Fresh3();
    CHECK(Prov().LandEntryOrderClass(s, 0, D3("Forest")) == 0);
    CHECK(Prov().LandEntryOrderClass(s, 0, D3("Gemstone Mine")) == 0);
    CHECK(Prov().LandEntryOrderClass(s, 0, D3("Breeding Pool")) == -1);      // a live pay choice
    CHECK(Prov().LandEntryOrderClass(s, 0, D3("Simic Growth Chamber")) == -1);
    CHECK(Prov().LandEntryOrderClass(s, 0, D3("Windswept Heath")) == -1);
    Put3(s, "Amulet of Vigor");
    CHECK(Prov().LandEntryOrderClass(s, 0, D3("Breeding Pool")) == 0);       // one untapper: declined, untapped
    Put3(s, "Amulet of Vigor");
    CHECK(Prov().LandEntryOrderClass(s, 0, D3("Temple Garden")) == -1);      // two: a chosen colour floats
    CHECK(Prov().LandEntryOrderClass(s, 0, D3("Forest")) == 0);
    ArmScope off(heurarm::GROZOTH_LAND_ORDER, false);
    CHECK(Prov().LandEntryOrderClass(s, 0, D3("Forest")) == -1);
}

TEST_CASE("Grozoth G3: two equivalent fetches in hand are one land option (F6)")
{
    GameState s = Fresh3({ "Breeding Pool", "Temple Garden", "Forest" });
    Hand3(s, "Windswept Heath");
    Hand3(s, "Wooded Foothills");
    CHECK(Prov().LandPlayOffered(s, 0, D3("Windswept Heath")));
    CHECK(!Prov().LandPlayOffered(s, 0, D3("Wooded Foothills")));
    {
        ArmScope off(heurarm::GROZOTH_FETCH_FOLD, false);
        CHECK(Prov().LandPlayOffered(s, 0, D3("Wooded Foothills")));
    }
    // A Mountain in the library: Foothills finds it and Heath does not -> both offered.
    {
        GameState m = s;
        m.players[0].library.push_back(Card3("Mountain"));
        CHECK(Prov().LandPlayOffered(m, 0, D3("Wooded Foothills")));
    }
    // Foothills alone in hand is always offered.
    s.players[0].hand.erase(s.players[0].hand.begin());
    CHECK(Prov().LandPlayOffered(s, 0, D3("Wooded Foothills")));
}

TEST_CASE("Grozoth G3: a second Azusa is never cast -- neither in play nor as a second hand copy (F5)")
{
    GameState s = Fresh3();
    for (int i = 0; i < 4; ++i) { Put3(s, "Forest"); }
    Hand3(s, "Azusa, Lost but Seeking");
    Hand3(s, "Azusa, Lost but Seeking");
    CHECK(Prov().DuplicateLegendDominated(s, 0, D3("Azusa, Lost but Seeking")));
    auto azusa_casts = [&]() {
        std::vector<int> idx;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Azusa, Lost but Seeking")
            { if (std::find(idx.begin(), idx.end(), a.hand_index) == idx.end()) { idx.push_back(a.hand_index); } }
        }
        return idx;
    };
    CHECK(azusa_casts().size() == 1u);   // only the first hand copy
    {
        ArmScope off(heurarm::GROZOTH_REDUNDANT_LEGEND, false);
        CHECK(azusa_casts().size() == 2u);
    }
    Put3(s, "Azusa, Lost but Seeking");
    CHECK(azusa_casts().empty());        // a copy in play
    // An unaudited card in the pool declines the fold.
    s.players[0].hand.push_back(Card3("Lightning Bolt"));
    CHECK(!Prov().DuplicateLegendDominated(s, 0, D3("Azusa, Lost but Seeking")));
}

TEST_CASE("Grozoth G3: Terastodon's projected K counts a Grozoth as next-turn power (G2's defender fix), and the order")
{
    GameState s = Fresh3();
    for (int i = 0; i < 3; ++i) { Put3(s, "Forest", true); }
    Put3(s, "Sol Ring");
    Put3(s, "Grozoth");                       // a defender that can unlock itself: counted next turn (9)
    Put3(s, "Terastodon", false, true);       // the entering Elephant-maker (9)
    s.players[1].life = 18;
    CHECK(ProjectEtbDestroyK(s, 0, D3("Terastodon")) == 0);    // 9 + 9 = 18: no Elephants needed
    s.players[1].life = 21;
    CHECK(ProjectEtbDestroyK(s, 0, D3("Terastodon")) == 1);    // 18 + 3 = 21
    // The USER's order (default): Forest-type lands first, Sol Ring after every land.
    const Permanent& forest = s.battlefield[0];
    const Permanent& ring = s.battlefield[3];
    CHECK(Prov().EtbDestroyVictimClass(s, 0, forest) < Prov().EtbDestroyVictimClass(s, 0, ring));
    // The PROPOSAL arm (default OFF): a spent Exploration (no land in hand) goes before the Forest; Mana Reflection last.
    Put3(s, "Exploration");
    Put3(s, "Mana Reflection");
    const Permanent& expl = s.battlefield[s.battlefield.size() - 2];
    const Permanent& refl = s.battlefield.back();
    {
        ArmScope on(heurarm::GROZOTH_TERA_ORDER, true);
        CHECK(Prov().EtbDestroyVictimClass(s, 0, expl) < Prov().EtbDestroyVictimClass(s, 0, forest));
        CHECK(Prov().EtbDestroyVictimClass(s, 0, ring) < Prov().EtbDestroyVictimClass(s, 0, refl));
        CHECK(Prov().EtbDestroyVictimClass(s, 0, s.battlefield[4]) == -1);   // Grozoth: a creature
    }
}

// G4: THE KILL-ONLY TURN CERTIFICATE FOLD (DecisionProvider::KillOnlyCertFold; TurnSolver SimulateToEndImplBody). A
// rollout whose cutoff is its own start turn (the kill-only turn) returns the no-win at once when the certificate proves
// the turn winless -- the same answer as playing the turn out, which MTG_LEAF_KILL_ONLY_VERIFY's reference confirms.
TEST_CASE("Grozoth G4: a certified kill-only rollout turn returns its no-win without playing the turn")
{
    constexpr int kMax = 8;
    GameState s = Fresh3({ "Grozoth", "Iona, Shield of Emeria", "Void Winnower", "Apex Altisaur" });
    s.turn_number = 6;
    s.phase       = Phase::PreCombatMain;
    Put3(s, "Amulet of Vigor");
    Put3(s, "Sol Ring");
    Put3(s, "Selesnya Sanctuary");
    Put3(s, "Forest");
    Put3(s, "Breeding Pool");
    Hand3(s, "Tooth and Nail");
    Hand3(s, "Grozoth");
    Hand3(s, "Nullstone Gargoyle");
    Hand3(s, "Simic Growth Chamber");
    REQUIRE(Prov().ProvenWinlessThisTurn(s, 0));   // no creature in play: nothing can attack this turn

    const auto run = [&](TurnSolver::KillOnlyTally& t)
    {
        TurnSolver::ClearPerGameCaches();
        return TurnSolver::SimulateToEndForTest(s, 1, kMax, /*cutoff=*/6, /*second_main=*/true, &t);
    };
    TurnSolver::KillOnlyTally on, off;
    const int w_on = run(on);
    int w_off = 0;
    {
        ArmScope o(heurarm::GROZOTH_KO_CERT_FOLD, false);
        w_off = run(off);
    }
    CHECK(w_on == kMax + 1);
    CHECK(w_off == kMax + 1);
    CHECK(on.armed == 0);    // folded before the kill-only scope is armed: no solve, no candidate
    CHECK(off.armed == 1);   // =0 plays the turn: the kill-only solve runs and skips its non-killers
    CHECK(off.skipped > 0);
    {
        // The certificate switched off: no proof, so the turn is played (the fold has nothing to stand on).
        ArmScope c(heurarm::GROZOTH_WINLESS_CERT, false);
        TurnSolver::KillOnlyTally t;
        CHECK(run(t) == kMax + 1);
        CHECK(t.armed == 1);
    }
    {
        // The reference (MTG_LEAF_KILL_ONLY_VERIFY) uses fork at the arming site. Windows has no fork, so its
        // verification hook is intentionally inactive there; the fold on/off behavior above is still checked.
        TurnSolver::SetKillOnlyVerifyForTest(true);
        TurnSolver::KillOnlyTally t;
        const int w = run(t);
        TurnSolver::SetKillOnlyVerifyForTest(false);
        CHECK(w == kMax + 1);
#if !defined(_WIN32)
        CHECK(t.verified >= 1);
#endif
        CHECK(t.mismatches == 0);
    }
    {
        // A board the certificate cannot prove (10 power that can attack into 10 life): never folded, and the kill
        // the turn holds is found.
        GameState k = s;
        Put3(k, "Apex Altisaur");
        k.players[1].life = 10;
        REQUIRE(!Prov().ProvenWinlessThisTurn(k, 0));
        TurnSolver::ClearPerGameCaches();
        TurnSolver::KillOnlyTally t;
        CHECK(TurnSolver::SimulateToEndForTest(k, 1, kMax, 6, true, &t) == 6);
        CHECK(t.armed == 1);
    }
}

TEST_CASE("Grozoth G4: a certified turn whose best wins next turn walks no strictly-better-only wave")
{
    constexpr int kMax = 8;
    GameState s = Fresh3({ "Iona, Shield of Emeria", "Void Winnower", "Apex Altisaur", "Terastodon" });
    s.turn_number = 5;
    s.phase       = Phase::PreCombatMain;
    Put3(s, "Sol Ring");
    for (int i = 0; i < 6; ++i) { Put3(s, "Forest"); }
    Hand3(s, "Tooth and Nail");
    Hand3(s, "Grozoth");
    s.players[1].life = 9;
    REQUIRE(Prov().ProvenWinlessThisTurn(s, 0));   // no creature in play: nothing can attack this turn

    const auto run = [&](TurnSolver::KillOnlyTally& t)
    {
        TurnSolver::ClearPerGameCaches();
        return TurnSolver::SimulateToEndForTest(s, 2, kMax, /*cutoff=*/kMax + 1, /*second_main=*/true, &t,
                                                /*budget_units=*/1000000000000LL);
    };
    TurnSolver::KillOnlyTally on, off;
    const int w_on = run(on);
    int w_off = 0;
    {
        ArmScope o(heurarm::GROZOTH_WAVE_FLOOR_FOLD, false);
        w_off = run(off);
    }
    // T&N puts Grozoth this turn (it cannot attack: it entered this turn); it attacks for 9 next turn.
    CHECK(w_on == 6);
    CHECK(w_off == w_on);
    CHECK(on.floor_skips > 0);
    CHECK(off.floor_skips == 0);
    CHECK(on.units <= off.units);
    {
        // The certificate switched off: no proof, no skip, the same answer.
        ArmScope c(heurarm::GROZOTH_WINLESS_CERT, false);
        TurnSolver::KillOnlyTally t;
        CHECK(run(t) == w_on);
        CHECK(t.floor_skips == 0);
    }
}

TEST_CASE("Grozoth G4: the post-combat / horizon vouches -- an idle horizon main 1 returns the same answer")
{
    constexpr int kMax = 8;
    GameState s = Fresh3({ "Iona, Shield of Emeria", "Void Winnower", "Apex Altisaur", "Terastodon", "Blazing Archon" });
    s.turn_number = kMax;   // the horizon turn
    s.phase       = Phase::PreCombatMain;
    Put3(s, "Sol Ring");
    for (int i = 0; i < 7; ++i) { Put3(s, "Forest"); }
    Hand3(s, "Tooth and Nail");
    Hand3(s, "Grozoth");
    Hand3(s, "Myojin of Life's Web");
    Hand3(s, "Simic Growth Chamber");
    REQUIRE(Prov().PostCombatCannotKillHere(s));
    REQUIRE(Prov().HorizonM2GradeInertHere(s));
    REQUIRE(Prov().HorizonM1GradeInertHere(s));   // no creature can attack, so nothing in main 1 adds damage

    const auto run = [&](const GameState& g, TurnSolver::KillOnlyTally& t)
    {
        TurnSolver::ClearPerGameCaches();
        return TurnSolver::SimulateToEndForTest(g, 1, kMax, /*cutoff=*/kMax + 1, /*second_main=*/true, &t,
                                                /*budget_units=*/1000000000000LL);
    };
    TurnSolver::KillOnlyTally on, off;
    const int w_on = run(s, on);
    int w_off = 0;
    {
        ArmScope o(heurarm::GROZOTH_POSTCOMBAT_INERT, false);
        REQUIRE(!Prov().PostCombatCannotKillHere(s));
        REQUIRE(!Prov().HorizonM1GradeInertHere(s));
        w_off = run(s, off);
    }
    CHECK(w_on == kMax + 1);   // nothing can attack on the horizon turn: no win
    CHECK(w_off == w_on);
    CHECK(on.units < off.units);   // the horizon main 1 (T&N tuples x lands) is not enumerated

    // An attacker already in play (Apex Altisaur, 10 power, not summoning-sick) into 10 life: still inert (main 1 cannot
    // add to its damage), and the idle main 1 + combat finds the kill the full solve finds.
    GameState k = s;
    Put3(k, "Apex Altisaur");
    k.players[1].life = 10;
    REQUIRE(Prov().HorizonM1GradeInertHere(k));
    {
        TurnSolver::KillOnlyTally t1, t2;
        CHECK(run(k, t1) == kMax);
        ArmScope o(heurarm::GROZOTH_POSTCOMBAT_INERT, false);
        CHECK(run(k, t2) == kMax);
    }
    // A Grozoth that can attack: its "{4}: loses defender" adds damage in main 1, so the main-1 vouch is withdrawn
    // (the post-combat one stands).
    GameState g = s;
    Put3(g, "Grozoth");
    CHECK(Prov().PostCombatCannotKillHere(g));
    CHECK(!Prov().HorizonM1GradeInertHere(g));
    // A card outside the audited pool withdraws every vouch.
    GameState x = s;
    Hand3(x, "Lightning Bolt");
    CHECK(!Prov().PostCombatCannotKillHere(x));
    CHECK(!Prov().HorizonM1GradeInertHere(x));
}
