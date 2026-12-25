// Unit tests for the WILD PAIR onboarding, integrator batch B4 (2026-12-25) -- the choices.
//
//  1. ASHEN RIDER: "When this creature enters or dies, exile target permanent." (etb_exile_target_permanent +
//     dies_exile_target_permanent): recorded on the pending enter queue (kPendingEtbExile / kPendingDiesExile) and
//     resolved by DrainPendingEtbBounces -> FireExileTargetPermanentTrigger. MANDATORY over every permanent this
//     source may target (itself included on entry); shroud (Sterling Grove), protection from black (Hunted Horror's
//     Centaurs) and a Serra's Emissary card type stop it; WHICH class rides the champion pin stream, one ordinal per
//     trigger instance, on every entry route (a Wild Pair put included) and on death (a Dreadnought sacrifice).
//  2. SERRA'S EMISSARY: "As this creature enters, choose a card type. You and creatures you control have protection
//     from the chosen card type." (etb_choose_card_type_protection, Permanent::chosen_card_type_p1): Land prevents
//     Ancient Tomb's damage (EffectiveTapSelfDamage) but not a life payment; Creature makes our creatures illegal
//     targets for Rhonas's pump and the Rider's exile (the dying Rider too, by last-known information); the engine
//     menu folds unobserved types into one representative; WildPairProvider drops it under Land.
//  3. THE CENSUS (MTG_WILDPAIR_AXIS_STATS kinds 4-7) and the deck stamps.
//
// Written under the CPU-free phase rule (no build, no run): syntax-checked only.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/LandAbilityLoss.h"
#include "core/SpellEffects.h"
#include "core/TypeProtection.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace
{

void LoadWp4()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Dw4(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

const char* const kWildPair = "Wild Pair";
const char* const kDread    = "Phyrexian Dreadnought";
const char* const kHorror   = "Hunted Horror";
const char* const kRhonas   = "Rhonas the Indomitable";
const char* const kRider    = "Ashen Rider";
const char* const kEmissary = "Serra's Emissary";
const char* const kTomb     = "Ancient Tomb";
const char* const kGrove    = "Sterling Grove";

constexpr int kLand     = static_cast<int>(CardType::Land);
constexpr int kCreature = static_cast<int>(CardType::Creature);
constexpr int kInstant  = static_cast<int>(CardType::Instant);

GameState FreshWp4()
{
    g_pending_etb_bounces.clear();
    GameState s;
    s.active_player_index         = 0;
    s.turn_number                 = 5;
    s.game_seed                   = 1225;
    s.players[0].life             = 20;
    s.players[1].life             = 20;
    s.deck_gy_readers             = 0;
    s.deck_has_endstep_reanimate  = false;
    s.deck_has_upkeep_reanimate   = false;
    s.deck_has_wild_pair          = true;
    s.deck_has_sac_power_etb      = true;
    s.deck_has_enter_dies_choice  = true;
    s.deck_has_type_protection    = true;
    s.deck_has_enchantment_shroud = true;
    return s;
}

int PutW4(GameState& s, const std::string& name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card              = Dw4(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

int PutEmissary(GameState& s, int number, int type, int controller = 0)
{
    const int i = PutW4(s, kEmissary, number, controller);
    s.battlefield[static_cast<std::size_t>(i)].SetChosenCardType(type);
    return i;
}

void LibW4(GameState& s, const std::string& name, int number)
{
    Card c = Dw4(name).card;
    c.m_number = number;
    s.players[0].library.push_back(c);
}

int BfIndex(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
bool OnBoard(const GameState& s, int number) { return BfIndex(s, number) >= 0; }

struct ChampionPins4
{
    std::vector<int> pins;
    explicit ChampionPins4(std::vector<int> p) : pins(std::move(p))
    { g_prophets_champion_pins = &pins; g_prophets_champion_cursor = 0; }
    ~ChampionPins4() { g_prophets_champion_pins = nullptr; g_prophets_champion_cursor = 0; }
};

// Enter a Rider at `number` (it records its exile) and drain it under `pins`.
void EnterRiderAndDrain(GameState& s, int number, std::vector<int> pins)
{
    const int r = PutW4(s, kRider, number, 0, /*sick=*/true);
    ChampionPins4 cp(std::move(pins));
    FireOwnEtbTriggers(s, 0, r, std::string(), -1);
    DrainPendingEtbBounces(s);
}

}   // namespace

// ---- 1. ASHEN RIDER ---------------------------------------------------------------------------------------------

TEST_CASE("Ashen Rider: the enter trigger is recorded once and exiles the provider's front -- the opponent's permanent")
{
    LoadWp4();
    CHECK(Dw4(kRider).params.etb_exile_target_permanent == 1);
    CHECK(Dw4(kRider).params.dies_exile_target_permanent == 1);
    GameState s = FreshWp4();
    PutW4(s, "Forest", 201, /*controller=*/1);
    const int r = PutW4(s, kRider, 4, 0, true);
    FireOwnEtbTriggers(s, 0, r, std::string(), -1);
    REQUIRE(g_pending_etb_bounces.size() == 1);
    CHECK(g_pending_etb_bounces[0].kind == kPendingEtbExile);
    DrainPendingEtbBounces(s);            // unpinned = option 0, the opponent's permanents first
    CHECK(g_pending_etb_bounces.empty());
    CHECK_FALSE(OnBoard(s, 201));
    CHECK(OnBoard(s, 4));
}

TEST_CASE("Ashen Rider: a rank pin picks the class; no 'another' -- rank 1 exiles the Rider itself; -2 is option 0")
{
    LoadWp4();
    {
        GameState s = FreshWp4();
        PutW4(s, "Forest", 201, 1);
        EnterRiderAndDrain(s, 4, { 1 });
        CHECK(OnBoard(s, 201));
        CHECK_FALSE(OnBoard(s, 4));       // exiled itself
    }
    {
        GameState s = FreshWp4();
        PutW4(s, "Forest", 201, 1);
        EnterRiderAndDrain(s, 4, { -2 });
        CHECK_FALSE(OnBoard(s, 201));
        CHECK(OnBoard(s, 4));
    }
}

TEST_CASE("Ashen Rider: Hunted Horror's pro-black Centaurs are never legal targets")
{
    LoadWp4();
    GameState s = FreshWp4();
    const int h = PutW4(s, kHorror, 2);
    FireOwnEtbTriggers(s, 0, h, std::string(), -1);
    g_pending_etb_bounces.clear();
    const Card& rider = Dw4(kRider).card;
    int centaurs = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (!p.is_token) { continue; }
        ++centaurs;
        CHECK_FALSE(CastTriggerPermanentTargetLegal(s, 0, p, &rider));
        CHECK(CastTriggerPermanentTargetLegal(s, 0, p));   // a sourceless trigger (Ulamog's cast) still may
    }
    REQUIRE(centaurs == 2);
    for (int rank = 0; rank < 3; ++rank)
    {
        GameState t = s;
        EnterRiderAndDrain(t, 4, { rank });
        int left = 0;
        for (const Permanent& p : t.battlefield) { if (p.is_token) { ++left; } }
        CHECK(left == 2);                 // the Rider took the Horror or itself, never a Centaur
    }
}

TEST_CASE("Ashen Rider: a Wild Pair under Sterling Grove is shrouded; the Grove itself is not")
{
    LoadWp4();
    REQUIRE(Dw4(kGrove).params.grants_other_enchantments_shroud);
    GameState s = FreshWp4();
    const int wp = PutW4(s, kWildPair, 1);
    const int gr = PutW4(s, kGrove, 2);
    const Card& rider = Dw4(kRider).card;
    CHECK_FALSE(CastTriggerPermanentTargetLegal(s, 0, s.battlefield[static_cast<std::size_t>(wp)], &rider));
    CHECK(CastTriggerPermanentTargetLegal(s, 0, s.battlefield[static_cast<std::size_t>(gr)], &rider));
    for (int rank = 0; rank < 3; ++rank)
    {
        GameState t = s;
        EnterRiderAndDrain(t, 4, { rank });
        CHECK(OnBoard(t, 1));             // Wild Pair survives every pick
    }
}

TEST_CASE("Ashen Rider: sacrificed to a Phyrexian Dreadnought, its dies trigger exiles (the next champion ordinal)")
{
    LoadWp4();
    GameState s = FreshWp4();
    PutW4(s, kHorror, 2);
    PutW4(s, kRider, 4);
    PutW4(s, "Forest", 201, 1);
    PutW4(s, kDread, 10, 0, true);
    // Find the menu rank of {Horror, Rider} (7 + 5 = 12).
    const std::vector<SacPowerVictim> v = SacPowerVictimsOnBoard(s, 0, 10);
    const std::vector<std::vector<int>> menu = SacPowerMenu(v, 12);
    int want = -1;
    for (std::size_t k = 0; k < menu.size() && want < 0; ++k)
    {
        std::vector<std::string> names;
        for (int p : menu[k])
        { names.push_back(s.battlefield[static_cast<std::size_t>(v[static_cast<std::size_t>(p)].bf)].card.m_name.str()); }
        std::sort(names.begin(), names.end());
        std::vector<std::string> hr = { kHorror, kRider };
        std::sort(hr.begin(), hr.end());
        if (names == hr) { want = static_cast<int>(k); }
    }
    REQUIRE(want >= 0);
    {
        ChampionPins4 pins({ want, 0 });   // the sacrifice set, then the dying Rider's target
        ResolveSacUnlessTotalPowerEtb(s, 0, 10, 12);
        DrainPendingEtbBounces(s);
        CHECK(g_prophets_champion_cursor == 2);
    }
    CHECK(OnBoard(s, 10));                // the Dreadnought stays
    CHECK_FALSE(OnBoard(s, 4));
    CHECK_FALSE(OnBoard(s, 2));
    CHECK_FALSE(OnBoard(s, 201));         // the dies trigger exiled the opponent's Forest
    CHECK(g_pending_etb_bounces.empty());
}

TEST_CASE("Ashen Rider: two Riders' triggers are two instances, each taking its own champion ordinal")
{
    LoadWp4();
    GameState s = FreshWp4();
    PutW4(s, "Forest", 201, 1);
    PutW4(s, "Peat Bog", 202, 1);
    const int a = PutW4(s, kRider, 4, 0, true);
    const int b = PutW4(s, kRider, 5, 0, true);
    ChampionPins4 pins({ 0, 0 });
    FireOwnEtbTriggers(s, 0, a, std::string(), -1);
    FireOwnEtbTriggers(s, 0, b, std::string(), -1);
    REQUIRE(g_pending_etb_bounces.size() == 2);   // distinct sources: no dedup
    DrainPendingEtbBounces(s);
    CHECK(g_prophets_champion_cursor == 2);
    CHECK_FALSE(OnBoard(s, 201));
    CHECK_FALSE(OnBoard(s, 202));
    CHECK(OnBoard(s, 4));
    CHECK(OnBoard(s, 5));
}

TEST_CASE("Ashen Rider: no legal target removes the trigger (nothing happens, the ordinal is still consumed)")
{
    LoadWp4();
    GameState s = FreshWp4();
    PutEmissary(s, 3, kCreature);         // our creatures (the Rider itself included) are protected from it
    {
        const int r = PutW4(s, kRider, 4, 0, true);
        ChampionPins4 pins({ 0 });
        FireOwnEtbTriggers(s, 0, r, std::string(), -1);
        DrainPendingEtbBounces(s);
    }
    CHECK(OnBoard(s, 3));
    CHECK(OnBoard(s, 4));
}

// ---- 2. SERRA'S EMISSARY ----------------------------------------------------------------------------------------

TEST_CASE("Serra's Emissary: chosen_card_type round-trips and starts unchosen")
{
    Permanent p;
    CHECK(p.ChosenCardType() == -1);
    for (int t = 0; t < kCardTypeCount; ++t)
    {
        p.SetChosenCardType(t);
        CHECK(p.ChosenCardType() == t);
    }
    CHECK(CardTypeFromName("land") == kLand);
    CHECK(CardTypeFromName("Tribal") == static_cast<int>(CardType::Kindred));
    CHECK(CardTypeFromName("Elf") == -1);
}

TEST_CASE("Serra's Emissary on Land: Ancient Tomb deals no damage to us; a life payment is not damage")
{
    LoadWp4();
    const CardDefinition& tomb = Dw4(kTomb);
    REQUIRE(tomb.params.tap_self_damage == 2);
    GameState s = FreshWp4();
    PutW4(s, kTomb, 1);
    CHECK(EffectiveTapSelfDamage(s, tomb) == 2);
    const int e = PutEmissary(s, 3, kLand);
    CHECK(EffectiveTapSelfDamage(s, tomb) == 0);
    CardDefinition pay = tomb;
    pay.params.tap_is_life_payment = true;
    CHECK(EffectiveTapSelfDamage(s, pay) == 2);
    s.battlefield[static_cast<std::size_t>(e)].SetChosenCardType(kCreature);
    CHECK(EffectiveTapSelfDamage(s, tomb) == 2);
    s.battlefield[static_cast<std::size_t>(e)].SetChosenCardType(kLand);
    s.battlefield[static_cast<std::size_t>(e)].controller_index = 1;   // the opponent's Emissary protects the opponent
    CHECK(EffectiveTapSelfDamage(s, tomb) == 2);
}

TEST_CASE("Serra's Emissary on Creature: Rhonas cannot pump our creatures, the Rider cannot target them")
{
    LoadWp4();
    GameState s = FreshWp4();
    const int rh = PutW4(s, kRhonas, 1);
    const int h  = PutW4(s, kHorror, 2);
    const int f  = PutW4(s, "Forest", 5);
    const int of = PutW4(s, "Forest", 201, 1);
    const int e  = PutEmissary(s, 3, kLand);
    const CardDefinition& rhonas = Dw4(kRhonas);
    const Card& rider = Dw4(kRider).card;
    const Permanent& horror = s.battlefield[static_cast<std::size_t>(h)];
    CHECK(TapTargetPumpTargetLegalFor(s, horror, 0, rhonas, s.battlefield[static_cast<std::size_t>(rh)].card.m_number));
    CHECK(CastTriggerPermanentTargetLegal(s, 0, horror, &rider));
    s.battlefield[static_cast<std::size_t>(e)].SetChosenCardType(kCreature);
    CHECK_FALSE(TapTargetPumpTargetLegalFor(s, horror, 0, rhonas, s.battlefield[static_cast<std::size_t>(rh)].card.m_number));
    CHECK_FALSE(CastTriggerPermanentTargetLegal(s, 0, horror, &rider));
    CHECK(CastTriggerPermanentTargetLegal(s, 0, s.battlefield[static_cast<std::size_t>(f)], &rider));    // a land
    CHECK(CastTriggerPermanentTargetLegal(s, 0, s.battlefield[static_cast<std::size_t>(of)], &rider));   // theirs
    CHECK(CastTriggerPermanentTargetLegal(s, 0, horror));   // a sourceless trigger is unaffected
}

TEST_CASE("Serra's Emissary on Creature: the DYING Rider's trigger cannot take our creatures either (LKI)")
{
    LoadWp4();
    for (int rank = 0; rank < 4; ++rank)
    {
        GameState s = FreshWp4();
        PutW4(s, kHorror, 2);
        PutEmissary(s, 3, kCreature);
        PutW4(s, "Forest", 201, 1);
        const int r = PutW4(s, kRider, 4);
        ChampionPins4 pins({ rank });
        SacrificeCreaturesTogether(s, 0, { r }, "test");
        REQUIRE_FALSE(OnBoard(s, 4));
        DrainPendingEtbBounces(s);
        CHECK(OnBoard(s, 2));
        CHECK(OnBoard(s, 3));
        CHECK_FALSE(OnBoard(s, 201));     // the only legal target, whatever the ordinal
    }
}

TEST_CASE("Serra's Emissary menu: observed types, then one folded representative; WildPairProvider drops it under Land")
{
    LoadWp4();
    {
        GameState s = FreshWp4();
        PutW4(s, kEmissary, 3);           // an Emissary observes nothing
        int inert = -2;
        const std::vector<int> m = TypeProtectionEngineMenu(s, 0, &inert);
        CHECK(m == std::vector<int>{ kLand });
        CHECK(inert == kLand);
    }
    GameState s = FreshWp4();
    LibW4(s, kTomb, 101);                 // Land observed (damage)
    {
        int inert = -2;
        CHECK(TypeProtectionEngineMenu(s, 0, &inert) == std::vector<int>{ kLand, kCreature });
        CHECK(inert == kCreature);        // here Creature is unobserved: it IS the representative
    }
    LibW4(s, kRhonas, 102);               // Creature observed (a targeted pump)
    int inert = -2;
    std::vector<int> m = TypeProtectionEngineMenu(s, 0, &inert);
    CHECK(m == std::vector<int>{ kLand, kCreature, kInstant });
    CHECK(inert == kInstant);
    CHECK(CardTypeProtectionMenu(s, 0) == m);   // the default provider keeps the engine menu

    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    const DecisionProvider& wp = SelectDecisionProvider(DeckLoader::LoadFromFile(root / "Wild Pair" / "Wild Pair.cod"));
    REQUIRE(std::string(wp.Name()) == "WildPair");
    std::vector<int> ordered = m;
    wp.CardTypeProtectionOrder(s, 0, inert, ordered);
    CHECK(ordered == std::vector<int>{ kLand, kCreature });   // Land first, the inert option dropped, Creature kept
    s.m_provider = &wp;
    CHECK(CardTypeProtectionMenu(s, 0) == ordered);
}

TEST_CASE("Serra's Emissary: the type rides the champion stream; unpinned takes the front")
{
    LoadWp4();
    for (int pin : { -1, 0, 1, 5 })
    {
        GameState s = FreshWp4();
        PutW4(s, kTomb, 1);               // menu = { Land, Creature (the representative) }
        const int e = PutW4(s, kEmissary, 3, 0, true);
        if (pin == -1) { FireOwnEtbTriggers(s, 0, e, std::string(), -1); }
        else
        {
            ChampionPins4 cp({ pin });
            FireOwnEtbTriggers(s, 0, e, std::string(), -1);
        }
        const int got = s.battlefield[static_cast<std::size_t>(e)].ChosenCardType();
        CHECK(got == (pin >= 1 ? kCreature : kLand));   // 5 clamps to the last option
    }
}

TEST_CASE("Wild Pair puts carry both choices: a put Rider exiles and a put Emissary chooses, on the champion stream")
{
    LoadWp4();
    {
        GameState s = FreshWp4();
        PutW4(s, kWildPair, 1);
        PutW4(s, kRhonas, 10, 0, true);   // 5/5 = 10: the entrant
        PutW4(s, "Forest", 201, 1);
        LibW4(s, kRider, 101);            // 5/5 = 10
        {
            // B6a: the fetch takes ordinal 0 (rank 0 = the Rider), the put Rider's exile ordinal 1 (rank 0 = the front).
            ChampionPins4 cp({ 0, 0 });
            ResolveWildPairTriggers(s, 0, 10, /*cast_from_hand=*/true);
            DrainPendingEtbBounces(s);
            CHECK(g_prophets_champion_cursor == 2);
        }
        CHECK(OnBoard(s, 101));
        CHECK_FALSE(OnBoard(s, 201));
    }
    {
        GameState s = FreshWp4();
        PutW4(s, kWildPair, 1);
        PutW4(s, kTomb, 2);
        PutW4(s, kHorror, 10, 0, true);   // 7/7 = 14: the entrant
        LibW4(s, kEmissary, 101);         // 7/7 = 14
        {
            ChampionPins4 cp({ 0, 1 });   // B6a: fetch (ordinal 0, the Emissary), then its card type (ordinal 1)
            ResolveWildPairTriggers(s, 0, 10, true);
            CHECK(g_prophets_champion_cursor == 2);
        }
        const int e = BfIndex(s, 101);
        REQUIRE(e >= 0);
        CHECK(s.battlefield[static_cast<std::size_t>(e)].ChosenCardType() == kCreature);
    }
}

// ---- 3. CENSUS AND STAMPS ---------------------------------------------------------------------------------------

TEST_CASE("census: an exhausted champion list in a searched frame counts as kind 4 (Rider) / 6 (Emissary); pinned does not")
{
    LoadWp4();
    // 2d review BUG 3 (B6a): wildpaircensus::Note counts a REAL resolution apart (g_real_resolution defaults to true and
    // only RevealLogPause clears it), so this test must clear it for its scope, as a search frame does -- restored after.
    struct RealResolutionOff
    {
        bool saved = g_real_resolution;
        RealResolutionOff() { g_real_resolution = false; }
        ~RealResolutionOff() { g_real_resolution = saved; }
    } real_off;
    greedywindow::Frame in_window(2);
    TurnSolver::ArmWildPairCensusForTest();
    const long long rider0 = TurnSolver::WildPairSearchedFrameExhaustedForTest(2);
    const long long emis0  = TurnSolver::WildPairSearchedFrameExhaustedForTest(3);
    {
        GameState s = FreshWp4();
        PutW4(s, "Forest", 201, 1);
        EnterRiderAndDrain(s, 4, { 0 });  // pinned
        GameState t = FreshWp4();
        PutW4(t, kTomb, 1);
        const int e = PutW4(t, kEmissary, 3, 0, true);
        ChampionPins4 cp({ 1 });
        FireOwnEtbTriggers(t, 0, e, std::string(), -1);
    }
    CHECK(TurnSolver::WildPairSearchedFrameExhaustedForTest(2) == rider0);
    CHECK(TurnSolver::WildPairSearchedFrameExhaustedForTest(3) == emis0);
    {
        GameState s = FreshWp4();
        PutW4(s, "Forest", 201, 1);
        EnterRiderAndDrain(s, 4, std::vector<int>{});   // an installed, EXHAUSTED list
        GameState t = FreshWp4();
        PutW4(t, kTomb, 1);
        const int e = PutW4(t, kEmissary, 3, 0, true);
        ChampionPins4 cp(std::vector<int>{});
        FireOwnEtbTriggers(t, 0, e, std::string(), -1);
    }
    CHECK(TurnSolver::WildPairSearchedFrameExhaustedForTest(2) == rider0 + 1);
    CHECK(TurnSolver::WildPairSearchedFrameExhaustedForTest(3) == emis0 + 1);
    g_wildpair_unpinned_hook = nullptr;
}

TEST_CASE("the Wild Pair list stamps deck_has_enter_dies_choice and deck_has_type_protection; another deck clears both")
{
    LoadWp4();
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    {
        const Decklist deck = DeckLoader::LoadFromFile(root / "Wild Pair" / "Wild Pair.cod");
        GameState s;
        GoldFishRunner::StampDeckTraits(s, deck);
        CHECK(static_cast<bool>(s.deck_has_enter_dies_choice));
        CHECK(static_cast<bool>(s.deck_has_type_protection));
    }
    {
        const Decklist deck = DeckLoader::LoadFromFile(root / "Storage Lands" / "Storage Lands.cod");
        GameState s;
        GoldFishRunner::StampDeckTraits(s, deck);
        CHECK_FALSE(static_cast<bool>(s.deck_has_enter_dies_choice));
        CHECK_FALSE(static_cast<bool>(s.deck_has_type_protection));
    }
}
