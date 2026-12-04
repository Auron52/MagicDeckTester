// Keep Mana provider play changes (2026-12-04; KeepManaProvider, DecisionProviders.cpp):
//   (D) MTG_KEEPMANA_DISCARD_BUCKETS (DEFAULT ON): the USER's discard KEEP buckets -- Mana, a threat or threat
//       searcher, untappers, one mana keeper; quotas net of the board; the overflow is shed first.
//   (M) MTG_KEEPMANA_M2_DEFER / MTG_KEEPMANA_M2_DEFER_OMNATH (DEFAULT OFF): Eldrazi casts and Eye of Ugin activations
//       move from main 1 to a restricted post-combat main (every turn / only while an Omnath of ours can attack).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
constexpr const char* kEye     = "Eye of Ugin";
constexpr const char* kEmrakul = "Emrakul, the Aeons Torn";
constexpr const char* kKozilek = "Kozilek, Butcher of Truth";
constexpr const char* kUlamog  = "Ulamog, the Ceaseless Hunger";
constexpr const char* kKruphix = "Kruphix, God of Horizons";
constexpr const char* kOmnath  = "Omnath, Locus of Mana";
constexpr const char* kPool    = "Breeding Pool";
constexpr const char* kForest  = "Forest";

const CardDefinition& PDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    (void)loaded;
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card PCard(const std::string& name, int number)
{
    Card c = PDef(name).card;
    c.m_number = number;
    return c;
}
Permanent& PPut(GameState& s, const std::string& name, int number, bool sick = false)
{
    Permanent p;
    p.card = PCard(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
const Decklist& PDeck()
{
    static const Decklist d = [] {
        (void)PDef(kEye);
        return DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Keep Mana/Keep Mana.cod"));
    }();
    return d;
}
GameState PBase(int turn, Phase phase = Phase::PreCombatMain)
{
    GameState s;
    GoldFishRunner::StampDeckTraits(s, PDeck());
    s.m_provider = &SelectDecisionProvider(PDeck());
    s.active_player_index = 0;
    s.turn_number = turn;
    s.on_the_play = true;
    s.phase = phase;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < 20; ++i) { s.players[0].library.push_back(PCard(kForest, 900 + i)); }
    for (int i = 0; i < 20; ++i) { s.players[1].library.push_back(PCard(kForest, 100900 + i)); }
    return s;
}
struct Arm
{
    heurarm::Arm saved = heurarm::t_arm;
    Arm& set(heurarm::Slot slot, int v) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); return *this; }
    ~Arm() { heurarm::t_arm = saved; }
};
std::vector<std::string> ShedNames(const GameState& s)
{
    std::vector<std::string> out;
    for (int i : ResolveProvider(s).CleanupDiscardCandidates(s, s.m_required_pieces))
    { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    return out;
}
void Hand(GameState& s, const std::vector<std::string>& names)
{
    int n = 600;
    for (const std::string& nm : names) { s.players[0].hand.push_back(PCard(nm, n++)); }
}
bool Offers(const std::vector<Action>& acts, const char* name, Action::Kind kind)
{
    return std::any_of(acts.begin(), acts.end(),
                       [&](const Action& a) { return a.kind == kind && a.card_name.str() == name; });
}
bool OffersCast(const std::vector<Action>& acts, const char* name) { return Offers(acts, name, Action::Kind::CastFromHand); }
bool OffersEye(const std::vector<Action>& acts)
{
    return std::any_of(acts.begin(), acts.end(), [](const Action& a)
    { return a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapTutorPut; });
}
}   // namespace

TEST_CASE("Keep Mana provider: three heurarm slots; buckets DEFAULT ON, the main-2 deferral DEFAULT OFF")
{
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_DISCARD_BUCKETS") == heurarm::KEEPMANA_DISCARD_BUCKETS);
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_M2_DEFER") == heurarm::KEEPMANA_M2_DEFER);
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_M2_DEFER_OMNATH") == heurarm::KEEPMANA_M2_DEFER_OMNATH);
    CHECK(keepmanaprune::DiscardBucketsOn());
    CHECK_FALSE(keepmanaprune::M2DeferOn());
    GameState s = PBase(5);
    CHECK(std::string(ResolveProvider(s).Name()) == "KeepMana");
    CHECK_FALSE(ResolveProvider(s).MayOpenRestrictedSecondMain());
    CHECK_FALSE(ResolveProvider(s).RestrictsCollectedActions());
}

TEST_CASE("Keep Mana buckets: a second Emrakul and the lands beyond two drops go first; generic sheds Emrakul")
{
    GameState s = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(s, kForest, 20 + i); }
    Hand(s, { kEmrakul, kForest, kForest, "Awakening", kEmrakul, kForest, kOmnath, kForest, "Search for Tomorrow" });
    const std::vector<std::string> shed = ShedNames(s);
    REQUIRE(shed.size() == 9);
    CHECK(shed[0] == kEmrakul);                       // the extra Emrakul copy
    CHECK(shed[1] == kForest);                        // lands 3 and 4 (quota 2 + 0 Explorations)
    CHECK(shed[2] == kForest);
    CHECK(shed[3] == "Search for Tomorrow");          // quota ramp (lands < 7)
    CHECK(shed[4] == kForest);                        // the second kept land
    CHECK(shed[5] == kOmnath);                        // the keeper (none in play)
    CHECK(shed[6] == kEmrakul);                       // the threat
    CHECK(shed[7] == kForest);                        // the first land
    CHECK(shed[8] == "Awakening");                    // untappers last
    // Exploration in play raises the land quota to 3.
    {
        GameState t = s;
        PPut(t, "Exploration", 30);
        const std::vector<std::string> sx = ShedNames(t);
        CHECK(sx[1] == kForest);
        CHECK(sx[2] == "Search for Tomorrow");
    }
    // =0: the generic highest-MV rule (Emrakul, MV 15, first -- the first copy).
    Arm arm;
    arm.set(heurarm::KEEPMANA_DISCARD_BUCKETS, 0);
    CHECK(ShedNames(s).front() == kEmrakul);
    CHECK(ResolveProvider(s).CleanupDiscardCandidates(s, s.m_required_pieces).front() == 0);
}

TEST_CASE("Keep Mana buckets: dead legends first; keepers net of the board; one threat, Emrakul > Kozilek > Ulamog")
{
    GameState s = PBase(5);
    PPut(s, kEye, 19);
    PPut(s, kOmnath, 18);                             // a keeper in play: the keeper quota is 0
    for (int i = 0; i < 3; ++i) { PPut(s, kForest, 20 + i); }
    Hand(s, { kUlamog, "Horizon Stone", kEye, kKozilek, kOmnath, kForest, "Wilderness Reclamation", kForest });
    const std::vector<std::string> shed = ShedNames(s);
    REQUIRE(shed.size() == 8);
    CHECK(shed[0] == kEye);                           // dead: an Eye of ours is in play
    CHECK(shed[1] == kOmnath);                        // dead: an Omnath of ours is in play
    CHECK(shed[2] == "Horizon Stone");                // an extra keeper (one is in play)
    CHECK(shed[3] == kUlamog);                        // the unkept threat (Kozilek is the kept one)
    CHECK(shed[4] == kForest);                        // quota lands: the second, then
    CHECK(shed[5] == kKozilek);                       // the threat
    CHECK(shed[6] == kForest);                        // the first land
    CHECK(shed[7] == "Wilderness Reclamation");
    // With an Emrakul in hand it is the kept threat and Kozilek sheds after Ulamog.
    GameState t = s;
    t.players[0].hand.push_back(PCard(kEmrakul, 700));
    const std::vector<std::string> st = ShedNames(t);
    const auto pos = [&](const char* nm) { return std::find(st.begin(), st.end(), nm) - st.begin(); };
    CHECK(pos(kUlamog) < pos(kKozilek));
    CHECK(pos(kKozilek) < pos(kEmrakul));
}

TEST_CASE("Keep Mana buckets: a blue source is kept while Kruphix is in hand and none is ours; ramp is overflow at 7 lands")
{
    GameState s = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(s, kForest, 20 + i); }
    Hand(s, { kForest, kForest, kPool, kKruphix, kEmrakul, "Awakening", "Awakening", "Nature's Lore" });
    std::vector<std::string> shed = ShedNames(s);
    CHECK(shed[0] == kForest);                        // the Pool and one Forest are the two kept lands
    CHECK(std::find(shed.begin(), shed.end(), kPool) > std::find(shed.begin(), shed.end(), "Nature's Lore"));
    // Without Kruphix in hand the Pool is just a land (ranked below a basic Forest).
    GameState t = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(t, kForest, 20 + i); }
    Hand(t, { kForest, kForest, kPool, kEmrakul, "Awakening", "Awakening", "Nature's Lore", "Horizon Stone" });
    CHECK(ShedNames(t).front() == kPool);
    // Seven lands in play: every ramp spell is overflow (it goes before the quota lands and the keeper).
    GameState u = PBase(7);
    for (int i = 0; i < 7; ++i) { PPut(u, kForest, 20 + i); }
    Hand(u, { kForest, "Nature's Lore", "Search for Tomorrow", kEmrakul, "Awakening", kOmnath, kForest, kForest, kForest });
    const std::vector<std::string> su = ShedNames(u);
    CHECK(su[0] == kForest);                          // the land beyond the two drops
    CHECK(su[1] == kForest);
    CHECK((su[2] == "Nature's Lore" || su[2] == "Search for Tomorrow"));
    CHECK((su[3] == "Nature's Lore" || su[3] == "Search for Tomorrow"));
}

TEST_CASE("Keep Mana main-2 deferral A: main 1 offers no Eldrazi cast and no Eye tutor; main 2 opens when payable")
{
    GameState s = PBase(5);
    PPut(s, kEye, 19);
    for (int i = 0; i < 10; ++i) { PPut(s, kForest, 20 + i); }
    s.players[0].library.insert(s.players[0].library.begin(), PCard(kEmrakul, 899));
    Hand(s, { kKozilek, kKruphix, kPool });
    s.players[0].lands_played_this_turn = 0;
    {   // OFF (default): main 1 offers both.
        const std::vector<Action> m1 = TurnSolver::CollectActionsForTest(s, true);
        CHECK(OffersCast(m1, kKozilek));
        CHECK(OffersEye(m1));
        GameState p = s;
        p.phase = Phase::PostCombatMain;
        CHECK_FALSE(ResolveProvider(p).RestrictedSecondMainLive(p));
    }
    Arm arm;
    arm.set(heurarm::KEEPMANA_M2_DEFER, 1);
    CHECK(ResolveProvider(s).RestrictsCollectedActions());
    CHECK(ResolveProvider(s).MayOpenRestrictedSecondMain());
    const std::vector<Action> m1 = TurnSolver::CollectActionsForTest(s, true);
    CHECK_FALSE(OffersCast(m1, kKozilek));
    CHECK_FALSE(OffersEye(m1));
    // The post-combat state: Kozilek ({8} with the Eye) and the Eye's {7} are payable -> the phase opens.
    GameState p = s;
    p.phase = Phase::PostCombatMain;
    CHECK(ProviderSecondMainLive(p));
    const std::vector<Action> m2 = TurnSolver::CollectActionsForTest(p, false);
    CHECK(OffersCast(m2, kKozilek));
    CHECK(OffersEye(m2));
    CHECK_FALSE(OffersCast(m2, kKruphix));            // a main-1 card: not offered before a Kozilek has drawn
    // Seven untapped lands: the Eye's {7} still opens it; six: nothing payable ({8} Kozilek, {7} Eye) -> closed.
    for (int i = 0; i < 3; ++i) { p.battlefield[static_cast<std::size_t>(1 + i)].tapped = true; }
    CHECK(ProviderSecondMainLive(p));
    p.battlefield[4].tapped = true;
    CHECK_FALSE(ProviderSecondMainLive(p));
    // ...unless the retained pool covers it (Kruphix / Omnath bank).
    p.floating_mana.colorless = 2;
    CHECK(ProviderSecondMainLive(p));
}

TEST_CASE("Keep Mana main-2 deferral: behind a main-2 Kozilek the drawn cards (and everything) are castable")
{
    Arm arm;
    arm.set(heurarm::KEEPMANA_M2_DEFER, 1);
    GameState s = PBase(5, Phase::PostCombatMain);
    PPut(s, kPool, 19);
    for (int i = 0; i < 14; ++i) { PPut(s, kForest, 20 + i); }
    {
        const Card top[] = { PCard(kKruphix, 890), PCard(kForest, 891), PCard(kForest, 892), PCard(kForest, 893) };
        for (int i = 3; i >= 0; --i) { s.players[0].library.insert(s.players[0].library.begin(), top[i]); }
    }
    s.players[0].lands_played_this_turn = 0;
    Hand(s, { kKozilek, "Search for Tomorrow" });
    REQUIRE(ProviderSecondMainLive(s));
    std::vector<Action> m2 = TurnSolver::CollectActionsForTest(s, false);
    CHECK(OffersCast(m2, kKozilek));
    CHECK_FALSE(OffersCast(m2, "Search for Tomorrow"));
    // Cast Kozilek post-combat: four cards drawn, Kozilek entered this turn -> the menu opens fully.
    TurnSolver::Plan plan;
    plan.land_decided = true;
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = kKozilek;
    a.def = &PDef(kKozilek);
    a.cost = EffectiveSpellCost(PDef(kKozilek), s, 1);
    a.hand_index = 0;
    plan.actions.push_back(a);
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/false);
    REQUIRE(s.players[0].cards_drawn_this_turn == 4);
    const Action probe = [] { Action x; x.kind = Action::Kind::CastFromHand; x.card_name = kKruphix; x.def = &PDef(kKruphix); return x; }();
    CHECK(ResolveProvider(s).RestrictedSecondMainAdmits(s, probe));
    m2 = TurnSolver::CollectActionsForTest(s, false);
    CHECK(OffersCast(m2, kKruphix));                  // {3}{G}{U}: the Pool's {U} + four Forests
    // Search for Tomorrow (in hand since main 1) is admitted behind Kozilek too: ApplyPlan's draw continuation already
    // resolved it (cast, plus a drawn Forest played with the open drop), so it is either cast or still on the menu.
    const auto& hand = s.players[0].hand;
    const bool search_in_hand = std::any_of(hand.begin(), hand.end(),
                                            [](const Card& c) { return c.m_name.str() == "Search for Tomorrow"; });
    CHECK((!search_in_hand || OffersCast(m2, "Search for Tomorrow")));
    CHECK(s.players[0].lands_played_this_turn == 1);  // the drawn Forest went down in the restricted main
}

TEST_CASE("Keep Mana main-2 deferral B: only while an Omnath of ours can attack this turn (summoning sickness only)")
{
    Arm arm;
    arm.set(heurarm::KEEPMANA_M2_DEFER_OMNATH, 1);
    GameState s = PBase(5);
    for (int i = 0; i < 10; ++i) { PPut(s, kForest, 20 + i); }
    Hand(s, { kKozilek });
    CHECK(keepmanaprune::M2DeferOn());
    CHECK_FALSE(keepmanaprune::M2DeferTurn(s));       // no Omnath: main 1 keeps the cast
    CHECK(OffersCast(TurnSolver::CollectActionsForTest(s, true), kKozilek));
    {
        GameState t = s;
        PPut(t, kOmnath, 18, /*sick=*/true);           // cast this turn: cannot attack
        CHECK_FALSE(keepmanaprune::M2DeferTurn(t));
        CHECK(OffersCast(TurnSolver::CollectActionsForTest(t, true), kKozilek));
    }
    PPut(s, kOmnath, 18);
    CHECK(keepmanaprune::M2DeferTurn(s));
    CHECK_FALSE(OffersCast(TurnSolver::CollectActionsForTest(s, true), kKozilek));
    // After combat Omnath is TAPPED (it attacked): still the same deferral turn, so the phase opens.
    GameState p = s;
    p.phase = Phase::PostCombatMain;
    p.battlefield.back().tapped = true;
    CHECK(keepmanaprune::M2DeferTurn(p));
    CHECK(ProviderSecondMainLive(p));
}

TEST_CASE("Keep Mana main-2 deferral A: the Emrakul loop still wins in round 5, both worlds (Eye tutor after combat)")
{
    Arm arm;
    arm.set(heurarm::KEEPMANA_M2_DEFER, 1);
    struct GameStart
    {
        bool saved;
        GameStart() : saved(g_searched_play) { TurnSolver::ClearPerGameCaches(); TurnSolver::SetSearchedPlay(true); }
        ~GameStart() { TurnSolver::ClearPerGameCaches(); TurnSolver::SetSearchedPlay(saved); }
    } game;
    GameState s = PBase(5);
    s.players[0].library = Library{};
    s.players[1].life = 45;
    PPut(s, kEmrakul, 10);
    PPut(s, kEye, 11);
    PPut(s, "Awakening", 12);
    PPut(s, kKruphix, 13);
    for (int i = 0; i < 10; ++i) { PPut(s, kForest, 20 + i); }
    s.floating_mana.colorless = 10;
    s.players[0].library.push_back(PCard(kEmrakul, 40));
    for (int i = 0; i < 20; ++i) { s.players[0].library.push_back(PCard(kForest, 400 + i)); }
    GameState e = s;
    AIEngine eng(MulliganProfile::DefaultProfile(), /*depth=*/1, /*budget_ms=*/0);
    GameEngine ge(eng);
    CHECK(ge.PlayOutFrom(e, /*max_turns=*/8, GameEngine::ResumeAt::Main1) == 5);
    CHECK(e.extra_turns_taken >= 2);
    TurnSolver::ClearPerGameCaches();
    CHECK(TurnSolver::SimulateToEndForTest(s, 1, 8, 9, false) == 5);
}
