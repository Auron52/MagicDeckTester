// Keep Mana: the USER's search prunes (2026-12-04; KeepManaProvider, DecisionProviders.cpp "KeepManaProvider: the
// USER's search prunes").
//   (L) MTG_KEEPMANA_LAND_PRUNE: every land search keeps ONE pick -- Breeding Pool for a search that can find it
//       (Nature's Lore, Misty Rainforest), Forest for every other (Search for Tomorrow; Myriad Landscape at the full
//       count), the other land when the wanted one is gone.
//   (E) MTG_KEEPMANA_EYE_PRUNE: Eye of Ugin's tutor -> Emrakul; else Kozilek; else Ulamog; no fail-to-find.
//       One option always: the cast exception (Emrakul + Kozilek when only Kozilek was castable) was deleted (USER
//       2026-12-04: "Sure, dropping for just Emrakul and then testing to make sure we don't lose any lines seems good.").
//   (U) MTG_KEEPMANA_ULAMOG_FIXED_TARGET (2026-12-05): Ulamog's cast-trigger targets are ONE fixed pick, the first legal
//       targets of DecisionProvider::CastTriggerTargetFixedOrder (opponent first, then our useless permanents, lands
//       last-mana-first, the engine pieces last); no searched target fan; the board-click chooser keeps every target.
//   (D) MTG_DUP_LEGEND_INERT (2026-12-05, generic sound fold): no cast of a second Kruphix / Omnath / Ulamog while we
//       control one (or in the same turn); Emrakul (extra turn) and Kozilek (four cards) stay offered.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/LandSearch.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const char* const kPool    = "Breeding Pool";
const char* const kForest  = "Forest";
const char* const kEmrakul = "Emrakul, the Aeons Torn";
const char* const kKozilek = "Kozilek, Butcher of Truth";
const char* const kUlamog  = "Ulamog, the Ceaseless Hunger";
const char* const kEye     = "Eye of Ugin";

const CardDefinition& KmDef(const std::string& name)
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

Card KmCard(const std::string& name, int number)
{
    Card c = KmDef(name).card;
    c.m_number = number;
    return c;
}

void KmPut(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = KmCard(name, number);
    p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
}

const Decklist& KmDeck()
{
    static const Decklist d = [] {
        Decklist k;
        int n = 1;
        for (const char* nm : { "Kruphix, God of Horizons", "Omnath, Locus of Mana", "Wilderness Reclamation",
                                "Awakening", kEye, kEmrakul, kKozilek, kUlamog, "Nature's Lore",
                                "Search for Tomorrow", "Myriad Landscape", "Misty Rainforest", kPool, kForest })
        { k.mainboard.push_back(KmCard(nm, n++)); }
        return k;
    }();
    return d;
}

GameState KmBoard(const std::vector<std::string>& library)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.m_provider = &DetectDecisionProvider(KmDeck());
    GoldFishRunner::StampDeckTraits(s, KmDeck());
    int n = 500;
    for (const std::string& nm : library) { s.players[0].library.push_back(KmCard(nm, n++)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(KmCard(kForest, 100900 + k)); }
    return s;
}

struct ArmScope
{
    heurarm::Arm saved = heurarm::t_arm;
    ArmScope(heurarm::Slot slot, int v) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmScope() { heurarm::t_arm = saved; }
};

std::vector<std::vector<std::string>> Picks(const GameState& s, const char* card)
{ return LandSearchPicks(s, 0, LandSearchSpecOf(KmDef(card).params)); }

std::vector<std::string> EyeMenu(const GameState& s, const std::vector<std::string>& legal, bool* narrowed = nullptr)
{
    std::vector<std::string> names = legal;
    const bool n = ResolveProvider(s).TapTutorPutCandidates(s, KmDef(kEye), names);
    if (narrowed != nullptr) { *narrowed = n; }
    return names;
}
}   // namespace

TEST_CASE("Keep Mana prunes: routed to the deck's provider; two heurarm slots, default ON")
{
    GameState s = KmBoard({ kForest });
    CHECK(std::string(ResolveProvider(s).Name()) == "KeepMana");
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_LAND_PRUNE") == heurarm::KEEPMANA_LAND_PRUNE);
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_EYE_PRUNE") == heurarm::KEEPMANA_EYE_PRUNE);
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_EYE_CAST_EXCEPTION") == heurarm::COUNT);   // deleted, not a lever
    CHECK(keepmanaprune::LandOn());
    CHECK(keepmanaprune::EyeOn());
}

TEST_CASE("Keep Mana land prune: Nature's Lore gets Breeding Pool, else Forest; one pick")
{
    GameState s = KmBoard({ kForest, kForest, kPool, kPool });
    CHECK(Picks(s, "Nature's Lore") == std::vector<std::vector<std::string>>{ { kPool } });
    {
        ArmScope off(heurarm::KEEPMANA_LAND_PRUNE, 0);
        const auto all = Picks(s, "Nature's Lore");
        CHECK(all.size() == 2);   // the unrestricted search: both Forest cards
    }
    GameState t = KmBoard({ kForest, kForest });
    CHECK(Picks(t, "Nature's Lore") == std::vector<std::vector<std::string>>{ { kForest } });
}

TEST_CASE("Keep Mana land prune: Search for Tomorrow and Myriad Landscape get Forest, Myriad at the full count")
{
    GameState s = KmBoard({ kForest, kForest, kForest, kPool });
    CHECK(Picks(s, "Search for Tomorrow") == std::vector<std::vector<std::string>>{ { kForest } });
    CHECK(Picks(s, "Myriad Landscape") == std::vector<std::vector<std::string>>{ { kForest, kForest } });
    {
        ArmScope off(heurarm::KEEPMANA_LAND_PRUNE, 0);
        CHECK(Picks(s, "Myriad Landscape").size() == 3);   // two, one, or none
    }
    GameState one = KmBoard({ kForest, kPool });
    CHECK(Picks(one, "Myriad Landscape") == std::vector<std::vector<std::string>>{ { kForest } });
}

TEST_CASE("Keep Mana land prune: Misty Rainforest's crack on play takes Breeding Pool, else Forest")
{
    const CardDefinition& misty = KmDef("Misty Rainforest");
    GameState s = KmBoard({ kForest, kForest, kPool });
    std::vector<std::string> c = OnPlayFetchCandidates(s, 0, misty);
    REQUIRE(!c.empty());
    CHECK(c.front() == kPool);
    NarrowOnPlayFetch(s, 0, misty, c);
    CHECK(c == std::vector<std::string>{ kPool });
    GameState t = KmBoard({ kForest, kForest });
    std::vector<std::string> d = OnPlayFetchCandidates(t, 0, misty);
    NarrowOnPlayFetch(t, 0, misty, d);
    CHECK(d == std::vector<std::string>{ kForest });
    // The battlefield activation's list (a held Misty: the viewer's route) agrees.
    const auto picks = LandSearchPicks(s, 0, LandSearchSpecOf(misty.params));
    REQUIRE(!picks.empty());
    CHECK(picks.size() == 1);
    CHECK(picks.front() == std::vector<std::string>{ kPool });
}

TEST_CASE("Keep Mana Eye prune: Emrakul; else Kozilek; else Ulamog; the fail-to-find withheld")
{
    GameState s = KmBoard({ kForest });
    KmPut(s, kEye, 10);
    bool narrowed = false;
    CHECK(EyeMenu(s, { kUlamog, kEmrakul, kKozilek }, &narrowed) == std::vector<std::string>{ kEmrakul });
    CHECK(narrowed);
    CHECK(EyeMenu(s, { kUlamog, kKozilek }) == std::vector<std::string>{ kKozilek });
    CHECK(EyeMenu(s, { kUlamog }) == std::vector<std::string>{ kUlamog });
    ArmScope off(heurarm::KEEPMANA_EYE_PRUNE, 0);
    CHECK(EyeMenu(s, { kUlamog, kEmrakul, kKozilek }, &narrowed).size() == 3);
    CHECK_FALSE(narrowed);
}

TEST_CASE("Keep Mana Eye prune: Emrakul alone whatever the mana left after the {7} (no cast exception)")
{
    // 16 untapped Forests: 9 left after the {7}. Emrakul costs 13 with the Eye out, Kozilek / Ulamog 8 -- the deleted
    // exception kept Kozilek (else Ulamog) beside Emrakul here; the menu is now Emrakul alone.
    GameState s = KmBoard({ kForest });
    KmPut(s, kEye, 10);
    for (int k = 0; k < 16; ++k) { KmPut(s, kForest, 20 + k); }
    CHECK(EyeMenu(s, { kUlamog, kEmrakul, kKozilek }) == std::vector<std::string>{ kEmrakul });
    CHECK(EyeMenu(s, { kUlamog, kEmrakul }) == std::vector<std::string>{ kEmrakul });
    CHECK(EyeMenu(s, { kUlamog, kKozilek }) == std::vector<std::string>{ kKozilek });
    // 12 Forests: 5 left -> neither castable -> Emrakul alone.
    GameState t = KmBoard({ kForest });
    KmPut(t, kEye, 10);
    for (int k = 0; k < 12; ++k) { KmPut(t, kForest, 20 + k); }
    CHECK(EyeMenu(t, { kUlamog, kEmrakul, kKozilek }) == std::vector<std::string>{ kEmrakul });
}

// ---- (U) the Ulamog fixed target pick ---------------------------------------------------------------------------------
namespace
{
void KmPutAs(GameState& s, const std::string& name, int number, int controller, bool tapped = false)
{
    Permanent p;
    p.card = KmCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}
int ControllerOf(const GameState& s, int number)
{
    for (const Permanent& q : s.battlefield) { if (q.card.m_number == number) { return q.controller_index; } }
    return -1;
}
std::vector<int> ClassFronts(const GameState& s, bool destroy)
{
    std::vector<std::vector<int>> classes;
    CastTriggerTargetClasses(s, 0, destroy, classes);
    std::vector<int> out;
    for (const auto& c : classes) { out.push_back(s.battlefield[static_cast<std::size_t>(c.front())].card.m_number); }
    return out;
}
}   // namespace

TEST_CASE("Keep Mana Ulamog fixed pick: routed, default ON, a heurarm slot")
{
    GameState s = KmBoard({ kForest });
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_ULAMOG_FIXED_TARGET") == heurarm::KEEPMANA_ULAMOG_FIXED_TARGET);
    CHECK(keepmanaprune::UlamogFixedTargetOn());
    CHECK(ResolveProvider(s).CastTriggerTargetFixedPick());
    CHECK(CastTriggerTargetFixedPickLive(s, /*untap_pump=*/false));
    CHECK_FALSE(CastTriggerTargetFixedPickLive(s, /*untap_pump=*/true));   // Raggadragga keeps its own axis
    ArmScope off(heurarm::KEEPMANA_ULAMOG_FIXED_TARGET, 0);
    CHECK_FALSE(CastTriggerTargetFixedPickLive(s, false));
}

TEST_CASE("Keep Mana Ulamog fixed pick: two opponent permanents whatever the pin")
{
    GameState s = KmBoard({ kForest });
    KmPutAs(s, kForest, 9001, 1);
    KmPutAs(s, kForest, 9002, 1);
    KmPutAs(s, kPool, 9003, 1);
    KmPutAs(s, kForest, 10, 0);
    KmPutAs(s, kForest, 11, 0);
    KmPutAs(s, "Kruphix, God of Horizons", 12, 0);
    const std::vector<int> fixed = ChooseCastTriggerTargets(s, 0, 2, false, kUlamog);
    REQUIRE(fixed.size() == 2);
    for (int n : fixed) { CHECK(ControllerOf(s, n) == 1); }
    {
        ScriptedCastTriggerTarget pin(5, s.TurnSeq());   // a stray pin cannot reopen the choice
        CHECK(ChooseCastTriggerTargets(s, 0, 2, false, kUlamog) == fixed);
    }
    ArmScope off(heurarm::KEEPMANA_ULAMOG_FIXED_TARGET, 0);
    CHECK(ChooseCastTriggerTargets(s, 0, 2, false, kUlamog) == fixed);   // rank 0 of the searched fan
    ScriptedCastTriggerTarget pin(5, s.TurnSeq());
    int own = 0;
    for (int n : ChooseCastTriggerTargets(s, 0, 2, false, kUlamog)) { own += ControllerOf(s, n) == 0 ? 1 : 0; }
    CHECK(own >= 1);   // the searched fan reaches our own permanents
}

TEST_CASE("Keep Mana Ulamog fixed pick: the target axis has width 1")
{
    auto clones = [](const GameState& s, int& casts)
    {
        int n = 0;
        casts = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
        {
            bool c = false;
            for (const Action& a : p.actions) { if (a.card_name.str() == kUlamog) { c = true; } }
            if (!c) { continue; }
            ++casts;
            if (p.cast_trigger_target_choice >= 0) { ++n; }
        }
        return n;
    };
    GameState s = KmBoard({ kForest });
    for (int k = 0; k < 10; ++k) { KmPutAs(s, kForest, 20 + k, 0); }
    KmPutAs(s, kPool, 9001, 1);
    KmPutAs(s, kForest, 9002, 1);
    KmPutAs(s, "Awakening", 40, 0);
    s.players[0].lands_played_this_turn = 1;
    s.players[0].hand.push_back(KmCard(kUlamog, 60));
    int casts = 0;
    CHECK(clones(s, casts) == 0);
    CHECK(casts >= 1);
    ArmScope off(heurarm::KEEPMANA_ULAMOG_FIXED_TARGET, 0);
    CHECK(clones(s, casts) >= 2);   // the searched fan
}

TEST_CASE("Keep Mana Ulamog fixed pick: the forced own-side ranking (USER-approved draft)")
{
    GameState s = KmBoard({ kForest });
    KmPutAs(s, kForest, 9001, 1);                             // the opponent's only permanent
    KmPutAs(s, "Horizon Stone", 10, 0);
    KmPutAs(s, "Horizon Stone", 11, 0);
    KmPutAs(s, "Kruphix, God of Horizons", 12, 0);
    KmPutAs(s, "Omnath, Locus of Mana", 13, 0);
    KmPutAs(s, "Awakening", 14, 0);
    KmPutAs(s, "Wilderness Reclamation", 15, 0);
    KmPutAs(s, "Exploration", 16, 0);
    KmPutAs(s, kForest, 17, 0);
    KmPutAs(s, kForest, 18, 0, /*tapped=*/true);
    KmPutAs(s, kPool, 19, 0);
    KmPutAs(s, "Simic Growth Chamber", 20, 0);
    KmPutAs(s, kEye, 21, 0);
    KmPutAs(s, "Myriad Landscape", 22, 0);
    KmPutAs(s, kEmrakul, 23, 0);
    // Opponent; the Stones Kruphix covers (one class); Exploration with no land in hand; lands -- a tapped Forest, an
    // untapped Forest, Breeding Pool (two colours), Simic Growth Chamber (two mana), then Eye and Myriad (utility);
    // then, forced only: the kept bank (Kruphix), Omnath, the untappers, the Eldrazi.
    CHECK(ClassFronts(s, false) == std::vector<int>{ 9001, 10, 16, 18, 17, 19, 20, 21, 22, 12, 13, 14, 15, 23 });
    CHECK(ChooseCastTriggerTargets(s, 0, 2, false, kUlamog) == std::vector<int>{ 9001, 10 });
    // A destroy: our indestructible Kruphix is a legal no-op, right after the opponent.
    CHECK(ClassFronts(s, true)[1] == 12);
    // A land in hand: Exploration is no longer useless -- after the lands, before the bank.
    s.players[0].hand.push_back(KmCard(kForest, 70));
    const std::vector<int> f = ClassFronts(s, false);
    CHECK(f == std::vector<int>{ 9001, 10, 18, 17, 19, 20, 21, 22, 16, 12, 13, 14, 15, 23 });
    // No opponent permanent: both covered Stones.
    s.battlefield.erase(s.battlefield.begin());
    const std::vector<int> two = ChooseCastTriggerTargets(s, 0, 2, false, kUlamog);
    CHECK(two == std::vector<int>{ 10, 11 });
}

TEST_CASE("Keep Mana Ulamog fixed pick: the board-click chooser sees every legal target")
{
    GameState s = KmBoard({ kForest });
    KmPutAs(s, kForest, 9001, 1);
    KmPutAs(s, kForest, 9002, 1);
    KmPutAs(s, kForest, 10, 0);
    KmPutAs(s, "Kruphix, God of Horizons", 12, 0);
    std::size_t first_legal = 0;
    LoyaltyTargetChooser fn = [&](const GameState&, int, const std::string&, const std::string&,
                                  const std::vector<int>& legal, int) -> int
    {
        if (first_legal == 0) { first_legal = legal.size(); }
        return static_cast<int>(legal.size()) - 1;   // the last legal target: one of ours
    };
    LoyaltyTargetChooser* saved = g_play_loyalty_chooser;
    g_play_loyalty_chooser = &fn;
    CHECK_FALSE(CastTriggerTargetFixedPickLive(s, false));
    const std::vector<int> nums = ChooseCastTriggerTargets(s, 0, 2, false, kUlamog);
    g_play_loyalty_chooser = saved;
    CHECK(first_legal == s.battlefield.size());
    REQUIRE(nums.size() == 2);
    CHECK(ControllerOf(s, nums.front()) == 0);
}

// ---- (D) the redundant-legend fold ------------------------------------------------------------------------------------
namespace
{
struct SearchedScope
{
    bool saved = g_searched_play;
    explicit SearchedScope(bool on) { TurnSolver::SetSearchedPlay(on); }
    ~SearchedScope() { TurnSolver::SetSearchedPlay(saved); }
};
std::vector<std::string> CastNames(const GameState& s)
{
    std::vector<std::string> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::CastFromHand) { out.push_back(a.card_name.str()); } }
    return out;
}
std::vector<int> CastHandIndices(const GameState& s, const std::string& name)
{
    std::vector<int> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name
            && std::find(out.begin(), out.end(), a.hand_index) == out.end()) { out.push_back(a.hand_index); }
    }
    return out;
}
bool Has(const std::vector<std::string>& v, const std::string& n) { return std::find(v.begin(), v.end(), n) != v.end(); }
GameState RichBoard()
{
    GameState s = KmBoard({ kForest, kPool });
    for (int k = 0; k < 10; ++k) { KmPutAs(s, kForest, 20 + k, 0); }
    for (int k = 0; k < 10; ++k) { KmPutAs(s, kPool, 40 + k, 0); }
    s.players[0].lands_played_this_turn = 1;
    return s;
}
}   // namespace

TEST_CASE("Redundant-legend fold: the card bytes")
{
    CHECK(KmDef("Kruphix, God of Horizons").dup_legend_inert);
    CHECK(KmDef("Omnath, Locus of Mana").dup_legend_inert);
    CHECK(KmDef(kUlamog).dup_legend_inert);
    CHECK_FALSE(KmDef(kEmrakul).dup_legend_inert);              // the extra turn
    CHECK_FALSE(KmDef(kKozilek).dup_legend_inert);              // four cards
    CHECK_FALSE(KmDef("Ulamog, the Infinite Gyre").dup_legend_inert);   // its graveyard shuffle
    CHECK_FALSE(KmDef("Horizon Stone").dup_legend_inert);       // not legendary
    for (const char* nm : { "Horizon Stone", kEmrakul, "Awakening", kUlamog, kEye, kForest, "Wilderness Reclamation",
                            "Omnath, Locus of Mana", kKozilek, "Myriad Landscape", "Search for Tomorrow",
                            "Nature's Lore", kPool, "Misty Rainforest", "Simic Growth Chamber",
                            "Kruphix, God of Horizons", "Exploration", "Boseiju, Who Endures" })
    { CHECK_MESSAGE(KmDef(nm).watch_free, nm); }
    CHECK_FALSE(KmDef("Enchantress's Presence").watch_free);   // a cast watcher
    CHECK_FALSE(KmDef("Lathliss, Dragon Queen").watch_free);   // an entry watcher
    CHECK(heurarm::SlotOf("MTG_DUP_LEGEND_INERT") == heurarm::DUP_LEGEND_INERT);
    CHECK(DuplicateLegendInertOn());
}

TEST_CASE("Redundant-legend fold: no second Kruphix / Omnath / Ulamog; Emrakul and Kozilek still offered")
{
    SearchedScope searched(true);
    GameState s = RichBoard();
    int n = 100;
    for (const char* nm : { "Kruphix, God of Horizons", "Omnath, Locus of Mana", kUlamog, kEmrakul, kKozilek })
    {
        KmPutAs(s, nm, n++, 0);
        s.players[0].hand.push_back(KmCard(nm, n++));
    }
    const std::vector<std::string> on = CastNames(s);
    CHECK_FALSE(Has(on, "Kruphix, God of Horizons"));
    CHECK_FALSE(Has(on, "Omnath, Locus of Mana"));
    CHECK_FALSE(Has(on, kUlamog));
    CHECK(Has(on, kEmrakul));
    CHECK(Has(on, kKozilek));
    {
        ArmScope off(heurarm::DUP_LEGEND_INERT, 0);
        const std::vector<std::string> o = CastNames(s);
        CHECK(Has(o, "Kruphix, God of Horizons"));   // custom: outside the template prune
        CHECK(Has(o, "Omnath, Locus of Mana"));
        CHECK_FALSE(Has(o, kUlamog));                // the template prune already held a second Ulamog
        CHECK(Has(o, kEmrakul));
    }
    // FAIL CLOSED: one card in our pool that can watch a cast (anywhere -- here the library) declines the fold.
    s.players[0].library.push_back(KmCard("Enchantress's Presence", 900));
    CHECK(Has(CastNames(s), "Kruphix, God of Horizons"));
}

TEST_CASE("Redundant-legend fold: two copies in hand, none in play -- only the first is offered")
{
    SearchedScope searched(true);
    GameState s = RichBoard();
    s.players[0].hand.push_back(KmCard("Omnath, Locus of Mana", 100));
    s.players[0].hand.push_back(KmCard(kEmrakul, 101));
    s.players[0].hand.push_back(KmCard("Omnath, Locus of Mana", 102));
    s.players[0].hand.push_back(KmCard(kEmrakul, 103));
    CHECK(CastHandIndices(s, "Omnath, Locus of Mana") == std::vector<int>{ 0 });
    CHECK(CastHandIndices(s, kEmrakul).size() == 2);   // a second Emrakul is another extra turn
    ArmScope off(heurarm::DUP_LEGEND_INERT, 0);
    CHECK(CastHandIndices(s, "Omnath, Locus of Mana").size() == 2);
}
