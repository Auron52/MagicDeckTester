// Last Stand's Glittering Wish sideboard (group E, 2026-12-24): Treasured Find, Qasali Pridemage, Abrupt Decay,
// Maelstrom Pulse, Decimate, Merciless Eviction -- the card data, the wish reach, the widened destroy legality, Pulse's
// same-name payload, Decimate's target options / pin / resolution, Merciless Eviction's mode exile, the same-main
// regrowth fillers and their cast ordering, Qasali's opposing-target payload test, and the deck traits a wish-reachable
// sideboard now moves (graveyard readers, free-turn lock).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace
{

void EnsureCardsLss()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefLss(const std::string& name)
{
    EnsureCardsLss();   // a case may be the first to run in its shard (scripts/unit_par.sh)
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardLss(const std::string& name, int number)
{
    Card c = DefLss(name).card;
    c.m_number = number;
    return c;
}

void PutLss(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card              = CardLss(name, number);
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}

GameState BaseLss()
{
    static const VialProvider vp;
    EnsureCardsLss();
    GameState s;
    s.m_provider          = &vp;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(CardLss("Forest", 900 + k)); }
    return s;
}

int CountNamed(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { ++n; } }
    return n;
}

int IndexOfNum(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

const char* const kSideE[] = { "Treasured Find", "Qasali Pridemage", "Abrupt Decay", "Maelstrom Pulse", "Decimate",
                               "Merciless Eviction" };

}  // namespace

TEST_CASE("Last Stand sideboard: card data and Glittering Wish reach")
{
    EnsureCardsLss();
    const CardParams& gw = DefLss("Glittering Wish").params;
    for (const char* n : kSideE)
    {
        const CardDefinition& d = DefLss(n);
        CHECK_MESSAGE(d.card.IsMulticolored(), n);
        CHECK_MESSAGE(TutorNumericFilterOk(d.card, gw), n);   // Glittering Wish's multicolored filter
    }
    CHECK(DefLss("Treasured Find").params.tutor_from_graveyard);
    CHECK(DefLss("Treasured Find").params.exiles_self_on_resolve);
    CHECK(DefLss("Qasali Pridemage").params.sac_outlet_destroy_artifact_enchantment);
    CHECK(DefLss("Qasali Pridemage").params.sac_outlet_self_only);
    CHECK(DefLss("Abrupt Decay").params.destroy_target_nonland_permanent);
    CHECK(DefLss("Maelstrom Pulse").params.destroy_same_name_too);
    CHECK(DefLss("Decimate").params.destroy_target_artifact_creature_enchantment_land);
    CHECK(DefLss("Merciless Eviction").params.modal_exile_all_card_type);
}

TEST_CASE("Abrupt Decay / Maelstrom Pulse: nonland targets, MV cap, same-name payload")
{
    GameState s = BaseLss();
    PutLss(s, "Sol Ring", 501, 1);
    PutLss(s, "Mountain", 502, 1);
    PutLss(s, "Prismatic Omen", 503, 1);
    const CardDefinition& decay = DefLss("Abrupt Decay");
    const CardDefinition& pulse = DefLss("Maelstrom Pulse");
    CHECK(MillRemovalTargetLegal(s, 0, decay, s.battlefield[0]));    // noncreature artifact
    CHECK_FALSE(MillRemovalTargetLegal(s, 0, decay, s.battlefield[1]));   // a land
    CHECK(MillRemovalTargetLegal(s, 0, pulse, s.battlefield[2]));    // enchantment

    // Pulse: every permanent named like the target goes with it, on both sides.
    PutLss(s, "Sol Ring", 504, 1);
    PutLss(s, "Sol Ring", 11, 0);
    REQUIRE(CountNamed(s, "Sol Ring") == 3);
    ResolveCreatureRemovalAt(s, IndexOfNum(s, 501), pulse, 0, 501);
    CHECK(CountNamed(s, "Sol Ring") == 0);
    CHECK(CountNamed(s, "Prismatic Omen") == 1);
    CHECK(CountNamed(s, "Mountain") == 1);
}

TEST_CASE("Decimate: castable only with every slot, pin round trip, resolution")
{
    GameState s = BaseLss();
    PutLss(s, "Sol Ring", 501, 1);
    PutLss(s, "Llanowar Elves", 502, 1);
    PutLss(s, "Prismatic Omen", 503, 1);
    CHECK_FALSE(DecimateCastable(s, 0));   // no land anywhere
    PutLss(s, "Mountain", 504, 1);
    REQUIRE(DecimateCastable(s, 0));
    const std::vector<std::array<int, 4>> opts = DecimateOptions(s, 0);
    REQUIRE(opts.size() == 1);
    const std::array<int, 4> want{ 501, 502, 503, 504 };
    CHECK(opts[0] == std::array<int, 4>{ 0, 1, 2, 3 });   // battlefield INDICES (the post-pass pins m_numbers)
    const std::string pin = DecimatePin(want);
    CHECK(pin == "DC501,502,503,504");
    std::array<int, 4> back{};
    REQUIRE(DecimatePinTargets(pin, back));
    CHECK(back == want);
    CHECK_FALSE(DecimatePinTargets("DC1,2,3", back));
    CHECK_FALSE(DecimatePinTargets("ME1", back));
    CHECK(DecimatePinLegal(s, 0, pin));
    CHECK_FALSE(DecimatePinLegal(s, 0, "DC501,501,503,504"));   // an artifact is not a creature

    // An own land joins the land slot's classes: two options now.
    PutLss(s, "Forest", 12, 0);
    CHECK(DecimateOptions(s, 0).size() == 2);

    ResolveDecimate(s, 0, DefLss("Decimate"), pin);
    CHECK(IndexOfNum(s, 501) < 0);
    CHECK(IndexOfNum(s, 502) < 0);
    CHECK(IndexOfNum(s, 503) < 0);
    CHECK(IndexOfNum(s, 504) < 0);
    CHECK(IndexOfNum(s, 12) >= 0);
}

TEST_CASE("Merciless Eviction: pin parse, opponent test, exile all of a type")
{
    CHECK(MercilessEvictionPinMode("ME1") == 1);
    CHECK(MercilessEvictionPinMode("ME4") == 4);
    CHECK(MercilessEvictionPinMode("ME5") == 0);
    CHECK(MercilessEvictionPinMode("DC1,2,3,4") == 0);
    CHECK(MercilessEvictionPinMode(MercilessEvictionPin(3)) == 3);

    GameState s = BaseLss();
    PutLss(s, "Sol Ring", 501, 1);
    PutLss(s, "Sol Ring", 11, 0);
    PutLss(s, "Prismatic Omen", 12, 0);
    CHECK(MercilessEvictionModeHitsOpponent(s, 1, 0));
    CHECK_FALSE(MercilessEvictionModeHitsOpponent(s, 3, 0));   // only our own enchantment
    CHECK_FALSE(MercilessEvictionModeHitsOpponent(s, 2, 0));

    ResolveExileAllOfType(s, 1);
    CHECK(CountNamed(s, "Sol Ring") == 0);
    CHECK(CountNamed(s, "Prismatic Omen") == 1);
    const auto& ex = s.exile;
    CHECK(std::any_of(ex.begin(), ex.end(), [](const Card& c) { return c.m_number == 11; }));
    CHECK(s.players[0].graveyard.empty());   // exile, not dies
}

TEST_CASE("Merciless Eviction: a mode that exiles nothing leaves the battlefield untouched (review 2026-12-24)")
{
    GameState s = BaseLss();
    PutLss(s, "Sol Ring", 11, 0);
    PutLss(s, "Prismatic Omen", 12, 0);
    const std::size_t before = s.battlefield.size();
    ResolveExileAllOfType(s, 4);   // planeswalkers: none
    CHECK(s.battlefield.size() == before);
    CHECK(CountNamed(s, "Sol Ring") == 1);
    CHECK(CountNamed(s, "Prismatic Omen") == 1);
    CHECK(s.exile.empty());
}

TEST_CASE("Treasured Find: same-main fillers and the cast ordering")
{
    GameState s = BaseLss();
    const CardParams& tf = DefLss("Treasured Find").params;
    s.players[0].hand.push_back(CardLss("Treasured Find", 1));
    CHECK_FALSE(HasGraveyardTutorTarget(s, 0, tf));
    CHECK_FALSE(RegrowthTargetFillableThisMain(s, 0, tf, 0));
    s.players[0].hand.push_back(CardLss("Glittering Wish", 2));   // exiles itself: never a filler
    CHECK_FALSE(RegrowthTargetFillableThisMain(s, 0, tf, 0));
    s.players[0].hand.push_back(CardLss("Polluted Delta", 3));    // played and cracked
    CHECK(RegrowthTargetFillableThisMain(s, 0, tf, 0));
    s.players[0].hand.pop_back();
    s.players[0].hand.push_back(CardLss("Nature's Lore", 4));     // a sorcery
    CHECK(RegrowthTargetFillableThisMain(s, 0, tf, 0));
    CHECK_FALSE(RegrowthTargetFillableThisMain(s, 0, DefLss("Nature's Lore").params, 1));   // not a regrowth

    // "Treasured Find, Nature's Lore" in plan order with an empty graveyard: the regrowth trails its filler.
    std::vector<Action> acts(2);
    acts[0].kind = Action::Kind::CastFromHand;
    acts[0].card_name = DefLss("Treasured Find").card.m_name;
    acts[0].def = &DefLss("Treasured Find");
    acts[1].kind = Action::Kind::CastFromHand;
    acts[1].card_name = DefLss("Nature's Lore").card.m_name;
    acts[1].def = &DefLss("Nature's Lore");
    std::vector<int> order{ 0, 1 };
    ApplyGraveyardCastDependencyOrder(s, acts, order);
    CHECK(order == std::vector<int>{ 1, 0 });
    // A target already in the graveyard: plan order stands.
    s.players[0].graveyard.push_back(CardLss("Nature's Lore", 5));
    std::vector<int> order2{ 0, 1 };
    ApplyGraveyardCastDependencyOrder(s, acts, order2);
    CHECK(order2 == std::vector<int>{ 0, 1 });
    CHECK(HasGraveyardTutorTarget(s, 0, tf));
}

// Last Stand claude-play sweep (2026-12-26, seeds 52000 / 52015): a Saproling Last Stand made and then killed left its
// Card in the graveyard vector (the engine's unguarded death sites), and Treasured Find -- "return target CARD from your
// graveyard" -- had no token filter, so the token made it castable and was a returnable candidate. And Card::IsTokenCard
// read every Legacy number >= 1000 as a token, which takes in the WISH POOL (200000+): a Glittering-Wished Last Stand in
// the graveyard was no card to a graveyard reader. Both fixed at the readers / the predicate.
TEST_CASE("Treasured Find: a dead token is never a target; a wished sideboard card is a card")
{
    CHECK_FALSE(Card::IsTokenNumber(1));
    CHECK_FALSE(Card::IsTokenNumber(999));
    CHECK(Card::IsTokenNumber(1000));            // GameState::next_token_number's base
    CHECK(Card::IsTokenNumber(99999));
    CHECK_FALSE(Card::IsTokenNumber(100000));    // the opponent's deck
    CHECK_FALSE(Card::IsTokenNumber(110000));    // its 2HG head
    CHECK_FALSE(Card::IsTokenNumber(200000));    // the wish pool (DealWishPool)
    CHECK_FALSE(Card::IsTokenNumber(300000));    // the selected companion
    CHECK(Card::IsTokenNumber(500000));          // the passive opponent's spawns are tokens

    static const LastStandProvider lsp;
    GameState s = BaseLss();
    s.m_provider = &lsp;
    s.turn_number = 5;
    s.players[0].lands_played_this_turn = 1;
    PutLss(s, "Forest", 21, 0);
    PutLss(s, "Swamp", 22, 0);
    s.players[0].hand.push_back(CardLss("Treasured Find", 31));
    const CardParams& tf = DefLss("Treasured Find").params;

    Card sap;                                    // a dead Saproling token's Card, as a death site leaves it
    sap.m_name = "1/1 Saproling Token";
    sap.RehashName();
    sap.AddType(CardType::Creature);
    sap.m_number = 1000;
    REQUIRE(sap.IsTokenCard());
    s.players[0].graveyard.push_back(sap);

    CHECK_FALSE(GraveyardTutorTargetInGraveyardOk(sap, tf));
    CHECK_FALSE(HasGraveyardTutorTarget(s, 0, tf));
    CHECK(ResolveProvider(s).TutorCandidates(s, 0, tf).empty());
    CHECK(DelveEligible(s, 0) == 0);
    auto casts_tf = [](const std::vector<TurnSolver::Plan>& plans)
    {
        for (const TurnSolver::Plan& p : plans)
            for (const Action& a : p.actions)
                if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Treasured Find") { return &p; }
        return static_cast<const TurnSolver::Plan*>(nullptr);
    };
    CHECK(casts_tf(TurnSolver::EnumerateMainPlans(s, true)) == nullptr);   // no legal target (CR 601.2c)

    // A WISHED Last Stand (wish-pool number) beside the token: the one legal target, and the one candidate.
    const Card wished = CardLss("Last Stand", 200000);
    REQUIRE_FALSE(wished.IsTokenCard());
    s.players[0].graveyard.push_back(wished);
    CHECK(HasGraveyardTutorTarget(s, 0, tf));
    CHECK(ResolveProvider(s).TutorCandidates(s, 0, tf) == std::vector<std::string>{ "Last Stand" });
    CHECK(DelveEligible(s, 0) == 1);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* p = casts_tf(plans);
    REQUIRE(p != nullptr);
    GameState after = s;
    TurnSolver::ApplyPlan(after, *p, /*is_pre_combat=*/true);
    const auto in = [](const std::vector<Card>& z, const std::string& n)
    { return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_name.str() == n; }); };
    CHECK(in(after.players[0].hand, "Last Stand"));
    CHECK_FALSE(in(after.players[0].hand, "1/1 Saproling Token"));
}

// Last Stand claude-play sweep (2026-12-26, seed 52006 gi6): a mana-costed suspend that cannot be paid leaves the card in
// hand, and ApplySuspend now SAYS so (false) -- the apply sites label it as a drop on the human menu's proof, so
// "cast: Search for Tomorrow (suspend)" off a board with no green source reads known_drops instead of not_verified.
TEST_CASE("ApplySuspend reports a stranded mana-costed suspend")
{
    GameState s = BaseLss();
    PutLss(s, "Godless Shrine", 21, 0);          // W or B: no {G}
    s.players[0].hand.push_back(CardLss("Search for Tomorrow", 31));
    CHECK_FALSE(ApplySuspend(s, 0, "Search for Tomorrow"));
    CHECK(s.players[0].hand.size() == 1);
    CHECK(s.players[0].suspended_cards.empty());
    PutLss(s, "Forest", 22, 0);
    CHECK(ApplySuspend(s, 0, "Search for Tomorrow"));
    CHECK(s.players[0].hand.empty());
    CHECK(s.players[0].suspended_cards.size() == 1);
}

TEST_CASE("Qasali Pridemage: the self-sac payload counts only with an opposing target")
{
    GameState s = BaseLss();
    const CardParams& q = DefLss("Qasali Pridemage").params;
    PutLss(s, "Qasali Pridemage", 10, 0);
    PutLss(s, "Sol Ring", 11, 0);
    CHECK_FALSE(SelfSacDestroyPayloadHitsOpponent(s, 0, q));
    PutLss(s, "Prismatic Omen", 501, 1);
    CHECK(SelfSacDestroyPayloadHitsOpponent(s, 0, q));
}

TEST_CASE("Wish-reachable sideboard: graveyard readers and the free-turn lock trait")
{
    EnsureCardsLss();
    Decklist wish;
    wish.mainboard.push_back(CardLss("Glittering Wish", 1));
    wish.sideboard.push_back(CardLss("Treasured Find", 2));
    CHECK((GoldFishRunner::DeckGraveyardReaders(wish) & GyR_AllNames) != 0);

    Decklist wishless;
    wishless.mainboard.push_back(CardLss("Forest", 1));
    wishless.sideboard.push_back(CardLss("Treasured Find", 2));
    CHECK((GoldFishRunner::DeckGraveyardReaders(wishless) & GyR_AllNames) == 0);

    for (const char* n : { "Qasali Pridemage", "Decimate", "Merciless Eviction" })
    {
        Decklist d;
        d.mainboard.push_back(CardLss("Glittering Wish", 1));
        d.sideboard.push_back(CardLss(n, 2));
        CHECK_MESSAGE(GoldFishRunner::DeckMayLockOpponent(d), n);
        Decklist u;
        u.mainboard.push_back(CardLss("Forest", 1));
        u.sideboard.push_back(CardLss(n, 2));
        CHECK_FALSE_MESSAGE(GoldFishRunner::DeckMayLockOpponent(u), n);
    }
    // Qasali's attack-then-sacrifice second main, reached through the wish.
    Decklist m2;
    m2.mainboard.push_back(CardLss("Glittering Wish", 1));
    m2.sideboard.push_back(CardLss("Qasali Pridemage", 2));
    CHECK(GoldFishRunner::DeckUsesSecondMain(m2));
}

TEST_CASE("Treasured Find: the same-main line 'Nature's Lore, then Treasured Find on it' is enumerated and applies")
{
    GameState s = BaseLss();
    s.turn_number = 5;
    s.players[0].lands_played_this_turn = 1;
    PutLss(s, "Forest", 21, 0);
    PutLss(s, "Forest", 22, 0);
    PutLss(s, "Forest", 23, 0);
    PutLss(s, "Swamp", 24, 0);
    s.players[0].hand.push_back(CardLss("Treasured Find", 31));
    s.players[0].hand.push_back(CardLss("Nature's Lore", 32));
    auto casts = [](const TurnSolver::Plan& p, const std::string& n)
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == n) { return true; } }
        return false;
    };
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* both = nullptr;
    bool alone = false;
    for (const TurnSolver::Plan& p : plans)
    {
        const bool tf = casts(p, "Treasured Find"), nl = casts(p, "Nature's Lore");
        if (tf && nl && both == nullptr) { both = &p; }
        if (tf && !nl) { alone = true; }
    }
    CHECK_FALSE(alone);   // an unfed regrowth is an identity twin of the empty plan (SubsetHasUnfedRegrowth)
    REQUIRE(both != nullptr);
    GameState after = s;
    TurnSolver::ApplyPlan(after, *both, /*is_pre_combat=*/true);
    const auto in = [](const std::vector<Card>& z, const std::string& n)
    { return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_name.str() == n; }); };
    CHECK(in(after.players[0].hand, "Nature's Lore"));        // returned by Treasured Find
    CHECK_FALSE(in(after.players[0].graveyard, "Treasured Find"));
    CHECK(in(after.exile, "Treasured Find"));                  // "Exile Treasured Find"
}

// USER Q8 (2026-12-24): "I wouldn't make a complex prune for Decimate, but I would consider pruning searching it in
// goldfishing. Same with other removal or sweepers in the sideboard ... I think I would probably rather just prune them."
// MTG_LS_PRUNE_SIDE_REMOVAL (default ON): autonomous play never wishes for / casts the four removal spells nor activates
// Qasali Pridemage's sacrifice-destroy; Qasali stays a wish target. The heurarm slot's =0 arm restores every option.
TEST_CASE("Last Stand: the sideboard removal prune (MTG_LS_PRUNE_SIDE_REMOVAL, USER Q8)")
{
    static const LastStandProvider lsp;
    GameState s = BaseLss();
    s.m_provider = &lsp;
    for (int k = 0; k < 6; ++k) { s.players[0].sideboard.push_back(CardLss(kSideE[k], 600 + k)); }
    s.players[0].sideboard.push_back(CardLss("Last Stand", 610));
    const CardParams& gw = DefLss("Glittering Wish").params;
    auto has = [](const std::vector<std::string>& v, const char* n)
    { return std::find(v.begin(), v.end(), std::string(n)) != v.end(); };
    auto cast = [](const char* n, Action::Kind k)
    {
        Action a;
        a.kind      = k;
        a.card_name = n;
        a.def       = CardDatabase::Instance().Lookup(n);
        return a;
    };
    heurarm::Clear();
    {
        const std::vector<std::string> c = lsp.TutorCandidates(s, 0, gw);
        CHECK(has(c, "Last Stand"));
        CHECK(has(c, "Qasali Pridemage"));     // a creature: a Last Stand target, stays wishable
        CHECK(has(c, "Treasured Find"));
        CHECK_FALSE(has(c, "Abrupt Decay"));
        CHECK_FALSE(has(c, "Maelstrom Pulse"));
        CHECK_FALSE(has(c, "Decimate"));
        CHECK_FALSE(has(c, "Merciless Eviction"));
        CHECK(lsp.RestrictsCollectedActions());
        for (const char* n : { "Abrupt Decay", "Maelstrom Pulse", "Decimate", "Merciless Eviction" })
        {
            CHECK_FALSE_MESSAGE(lsp.CollectedActionAllowed(s, cast(n, Action::Kind::CastFromHand), false), n);
            CHECK_FALSE_MESSAGE(lsp.CollectedActionAllowed(s, cast(n, Action::Kind::CastFromGraveyard), false), n);
        }
        CHECK(lsp.CollectedActionAllowed(s, cast("Qasali Pridemage", Action::Kind::CastFromHand), false));
        CHECK(lsp.CollectedActionAllowed(s, cast("Last Stand", Action::Kind::CastFromHand), false));
        CHECK_FALSE(lsp.CollectedActionAllowed(s, cast("Qasali Pridemage", Action::Kind::SacCreatureOutlet), false));
    }
    // The CollectActions tail drops the cast: Abrupt Decay in hand, an opposing creature, {B}{G} available.
    {
        GameState t = s;
        PutLss(t, "Swamp", 21, 0);
        PutLss(t, "Forest", 22, 0);
        PutLss(t, "Llanowar Elves", 501, 1);
        t.players[0].hand.push_back(CardLss("Abrupt Decay", 31));
        auto decay_casts = [](const GameState& g)
        {
            int n = 0;
            for (const Action& a : TurnSolver::CollectActionsForTest(g, true))
            { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Abrupt Decay") { ++n; } }
            return n;
        };
        CHECK(decay_casts(t) == 0);
        heurarm::t_arm[heurarm::LS_PRUNE_SIDE_REMOVAL] = 0;
        CHECK(decay_casts(t) > 0);
        heurarm::Clear();
    }
    // The =0 arm: every option again.
    heurarm::t_arm[heurarm::LS_PRUNE_SIDE_REMOVAL] = 0;
    {
        const std::vector<std::string> c = lsp.TutorCandidates(s, 0, gw);
        for (const char* n : kSideE) { CHECK_MESSAGE(has(c, n), n); }
        CHECK_FALSE(lsp.RestrictsCollectedActions());
        CHECK(lsp.CollectedActionAllowed(s, cast("Decimate", Action::Kind::CastFromHand), false));
        CHECK(lsp.CollectedActionAllowed(s, cast("Qasali Pridemage", Action::Kind::SacCreatureOutlet), false));
    }
    heurarm::Clear();
}

// ---- THE DISCARD KEEP-BUCKETS (MTG_LS_DISCARD_KEEP, USER-approved 2026-12-24) ---------------------------------------
// LastStandProvider::DiscardSetPick returns the DISCARD set (hand indices); the keep is everything else. Human play and
// MTG_UNPRUNED are process-static: the normal unit run asserts the autonomous rule, and the human case asserts the
// bypass when the binary is run under MTG_HUMAN_PLAY=1.
namespace
{
std::vector<std::string> KeptNames(const GameState& s, const std::vector<int>& discard)
{
    std::vector<std::string> out;
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    {
        if (std::find(discard.begin(), discard.end(), i) == discard.end())
        { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    }
    std::sort(out.begin(), out.end());
    return out;
}
std::vector<std::string> Sorted(std::vector<std::string> v) { std::sort(v.begin(), v.end()); return v; }
bool KeepBypassed() { return HumanPlayActive() || DecisionUnpruned(); }
}

TEST_CASE("Last Stand keep-buckets: a Last Stand that makes a Saproling keeps no Dryad Arbor / fetch card for K3")
{
    static const LastStandProvider lsp;
    heurarm::Clear();
    GameState s = BaseLss();
    s.m_provider = &lsp;
    s.players[0].lands_played_this_turn = 1;           // next turn's drop only: K4(a)'s quota is one land
    PutLss(s, "Indatha Triome", 1, 0);                  // Plains Swamp Forest
    PutLss(s, "Ketria Triome", 2, 0);                   // Forest Island Mountain
    PutLss(s, "Ketria Triome", 3, 0);                   // -> 2 Islands (draw 2), 3 Forests (3 Saprolings), 2 Mountains
    PutLss(s, "Llanowar Elves", 501, 1);                // the target: 2 damage, lethal (dies after the discard)
    s.players[0].library = Library();
    s.players[0].library.push_back(CardLss("Blood Crypt", 700));   // top: drawn first
    s.players[0].library.push_back(CardLss("Last Stand", 701));
    s.players[0].library.push_back(CardLss("Dryad Arbor", 702));   // still fetchable: the Heath is a real fetcher
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(CardLss("Forest", 710 + k)); }
    s.players[0].hand.push_back(CardLss("Dryad Arbor", 30));
    s.players[0].hand.push_back(CardLss("Windswept Heath", 31));
    s.players[0].hand.push_back(CardLss("Last Stand", 32));
    const CardDefinition& ls = DefLss("Last Stand");
    ResolvePerLandTypeSpell(s, 0, ls, 501);
    int saps = 0;
    for (const Permanent& q : s.battlefield) { if (q.is_token && q.card.IsCreature()) { ++saps; } }
    CHECK(saps == 3);
    CHECK(CountNamed(s, "Llanowar Elves") == 0);
    std::vector<std::string> hand;
    for (const Card& c : s.players[0].hand) { hand.push_back(c.m_name.str()); }
    if (!KeepBypassed())
    {
        // K1 Last Stand, K3 EMPTY (the Saprolings), K4(a) Blood Crypt (adds a Swamp), K5 the drawn Last Stand.
        CHECK(Sorted(hand) == Sorted({ "Blood Crypt", "Last Stand", "Last Stand" }));
        int gy_arbor = 0, gy_heath = 0;
        for (const Card& c : s.players[0].graveyard)
        {
            gy_arbor += c.m_name.str() == "Dryad Arbor" ? 1 : 0;
            gy_heath += c.m_name.str() == "Windswept Heath" ? 1 : 0;
        }
        CHECK(gy_arbor == 1);
        CHECK(gy_heath == 1);
        // The same hand on a board with NO creature (no Saproling, no target): K3 keeps the Dryad Arbor, which is
        // also next turn's land drop (K4(a)'s quota is met), so K5 takes the second Last Stand.
        GameState t = BaseLss();
        t.m_provider = &lsp;
        t.players[0].lands_played_this_turn = 1;
        PutLss(t, "Indatha Triome", 1, 0);
        PutLss(t, "Ketria Triome", 2, 0);
        t.players[0].library.push_back(CardLss("Dryad Arbor", 702));
        for (const char* n : { "Dryad Arbor", "Windswept Heath", "Last Stand", "Blood Crypt", "Last Stand" })
        { t.players[0].hand.push_back(CardLss(n, 800 + static_cast<int>(t.players[0].hand.size()))); }
        const std::vector<int> d = lsp.DiscardSetPick(t, 0, 2, ls);
        CHECK(d.size() == 2);
        CHECK(KeptNames(t, d) == Sorted({ "Dryad Arbor", "Last Stand", "Last Stand" }));
    }
    heurarm::Clear();
}

TEST_CASE("Last Stand keep-buckets: K4(a) with five colours vs K4(b) with colours missing")
{
    static const LastStandProvider lsp;
    heurarm::Clear();
    if (KeepBypassed()) { return; }
    const CardDefinition& ls = DefLss("Last Stand");
    auto hand_of = [](GameState& g)
    {
        int k = 0;
        for (const char* n : { "Last Stand", "Forest", "Godless Shrine", "Plains", "Farseek" })
        { g.players[0].hand.push_back(CardLss(n, 300 + k++)); }
    };
    // (a) Indatha + Ketria = all five colours: keep ONE land (next turn's drop; the drop this turn is spent), the
    // Swamp-adding Godless Shrine; the spare slot goes to K6 ramp.
    {
        GameState s = BaseLss();
        s.m_provider = &lsp;
        s.players[0].lands_played_this_turn = 1;
        PutLss(s, "Indatha Triome", 1, 0);
        PutLss(s, "Ketria Triome", 2, 0);
        hand_of(s);
        const std::vector<int> d = lsp.DiscardSetPick(s, 0, 2, ls);
        CHECK(KeptNames(s, d) == Sorted({ "Last Stand", "Godless Shrine", "Farseek" }));
    }
    // (b) Ketria + Forest = G U R, missing W and B: the Shrine (covers both), then lands toward 5 mana ahead of ramp.
    {
        GameState s = BaseLss();
        s.m_provider = &lsp;
        s.players[0].lands_played_this_turn = 1;
        PutLss(s, "Ketria Triome", 2, 0);
        PutLss(s, "Forest", 3, 0);
        hand_of(s);
        const std::vector<int> d = lsp.DiscardSetPick(s, 0, 2, ls);
        CHECK(KeptNames(s, d) == Sorted({ "Last Stand", "Godless Shrine", "Forest" }));
    }
    // (a) again, with the land drop still open this turn: two lands.
    {
        GameState s = BaseLss();
        s.m_provider = &lsp;
        s.players[0].lands_played_this_turn = 0;
        PutLss(s, "Indatha Triome", 1, 0);
        PutLss(s, "Ketria Triome", 2, 0);
        hand_of(s);
        const std::vector<int> d = lsp.DiscardSetPick(s, 0, 2, ls);
        CHECK(KeptNames(s, d) == Sorted({ "Last Stand", "Godless Shrine", "Forest" }));
    }
}

TEST_CASE("Last Stand keep-buckets: K2 is empty while we control Prismatic Omen")
{
    static const LastStandProvider lsp;
    heurarm::Clear();
    if (KeepBypassed()) { return; }
    const CardDefinition& ls = DefLss("Last Stand");
    auto make = [&](bool omen_out)
    {
        GameState s = BaseLss();
        s.m_provider = &lsp;
        s.deck_has_land_type_grant = true;
        s.players[0].lands_played_this_turn = 1;
        PutLss(s, "Forest", 1, 0);
        PutLss(s, "Forest", 2, 0);
        if (omen_out) { PutLss(s, "Prismatic Omen", 10, 0); }
        PutLss(s, "Llanowar Elves", 501, 1);            // an opposing creature: K3 stays out of the way
        int k = 0;
        for (const char* n : { "Mountain", "Prismatic Omen", "Last Stand", "Plains" })
        { s.players[0].hand.push_back(CardLss(n, 300 + k++)); }
        return s;
    };
    {
        GameState s = make(true);
        const std::vector<int> d = lsp.DiscardSetPick(s, 0, 2, ls);
        CHECK(KeptNames(s, d) == Sorted({ "Last Stand", "Mountain" }));   // K1 + K4(a); no second Omen
    }
    {
        GameState s = make(false);
        const std::vector<int> d = lsp.DiscardSetPick(s, 0, 2, ls);
        CHECK(KeptNames(s, d) == Sorted({ "Last Stand", "Prismatic Omen" }));   // K1 + K2
    }
}

TEST_CASE("Last Stand keep-buckets: K1 finder order Bring to Light > Glittering Wish > Grim Tutor")
{
    static const LastStandProvider lsp;
    heurarm::Clear();
    if (KeepBypassed()) { return; }
    const CardDefinition& ls = DefLss("Last Stand");
    auto make = [&](std::vector<const char*> hand, bool lib_ls, bool side_ls)
    {
        GameState s = BaseLss();
        s.m_provider = &lsp;
        PutLss(s, "Llanowar Elves", 501, 1);
        if (lib_ls) { s.players[0].library.push_back(CardLss("Last Stand", 700)); }
        if (side_ls) { s.players[0].sideboard.push_back(CardLss("Last Stand", 710)); }
        int k = 0;
        for (const char* n : hand) { s.players[0].hand.push_back(CardLss(n, 300 + k++)); }
        return s;
    };
    {
        GameState s = make({ "Grim Tutor", "Glittering Wish", "Bring to Light", "Forest" }, true, true);
        CHECK(KeptNames(s, lsp.DiscardSetPick(s, 0, 3, ls)) == Sorted({ "Bring to Light" }));
    }
    {
        GameState s = make({ "Grim Tutor", "Glittering Wish", "Forest" }, true, true);
        CHECK(KeptNames(s, lsp.DiscardSetPick(s, 0, 2, ls)) == Sorted({ "Glittering Wish" }));
    }
    {
        GameState s = make({ "Grim Tutor", "Glittering Wish", "Forest" }, true, false);   // the Wish finds no Last Stand
        CHECK(KeptNames(s, lsp.DiscardSetPick(s, 0, 2, ls)) == Sorted({ "Grim Tutor" }));
    }
    {
        GameState s = make({ "Grim Tutor", "Bring to Light", "Glittering Wish", "Forest" }, false, true);
        CHECK(KeptNames(s, lsp.DiscardSetPick(s, 0, 3, ls)) == Sorted({ "Glittering Wish" }));   // nothing in library
    }
}

TEST_CASE("Last Stand keep-buckets: K5 keeps a second Last Stand over an extra land")
{
    static const LastStandProvider lsp;
    heurarm::Clear();
    if (KeepBypassed()) { return; }
    GameState s = BaseLss();
    s.m_provider = &lsp;
    s.players[0].lands_played_this_turn = 1;
    PutLss(s, "Indatha Triome", 1, 0);
    PutLss(s, "Ketria Triome", 2, 0);
    PutLss(s, "Llanowar Elves", 501, 1);
    int k = 0;
    for (const char* n : { "Mountain", "Last Stand", "Swamp", "Last Stand" }) { s.players[0].hand.push_back(CardLss(n, 300 + k++)); }
    const std::vector<int> d = lsp.DiscardSetPick(s, 0, 1, DefLss("Last Stand"));
    CHECK(KeptNames(s, d) == Sorted({ "Last Stand", "Last Stand", "Swamp" }));
}

TEST_CASE("Last Stand keep-buckets: one set autonomously; every set for the human, under MTG_UNPRUNED, and at =0")
{
    static const LastStandProvider lsp;
    heurarm::Clear();
    GameState s = BaseLss();
    s.m_provider = &lsp;
    PutLss(s, "Indatha Triome", 1, 0);
    PutLss(s, "Ketria Triome", 2, 0);
    PutLss(s, "Llanowar Elves", 501, 1);
    int k = 0;
    for (const char* n : { "Mountain", "Last Stand", "Swamp", "Farseek", "Plains" }) { s.players[0].hand.push_back(CardLss(n, 300 + k++)); }
    const CardDefinition& ls = DefLss("Last Stand");
    const std::size_t all = DiscardSetCandidates(s, 0, 2).size();   // no host: the generic route, every set
    CHECK(all > 1);
    if (KeepBypassed())
    {
        CHECK(lsp.DiscardSetPick(s, 0, 2, ls).empty());
        CHECK_FALSE(lsp.PutBackSingleCandidate(s));
        CHECK(DiscardSetCandidates(s, 0, 2, &ls).size() == all);
    }
    else
    {
        CHECK(lsp.PutBackSingleCandidate(s));
        const auto one = DiscardSetCandidates(s, 0, 2, &ls);
        REQUIRE(one.size() == 1);
        CHECK(one[0].size() == 2);
        // Another host (Faithless Looting, a self-targeted Mind Sludge) is never collapsed.
        CHECK(DiscardSetCandidates(s, 0, 2, &DefLss("Mind Sludge")).size() == all);
    }
    // MTG_LS_DISCARD_KEEP=0 (the heurarm arm): the previous behaviour -- every set, the fan searched.
    heurarm::t_arm[heurarm::LS_DISCARD_KEEP] = 0;
    CHECK(lsp.DiscardSetPick(s, 0, 2, ls).empty());
    CHECK_FALSE(lsp.PutBackSingleCandidate(s));
    CHECK(DiscardSetCandidates(s, 0, 2, &ls).size() == all);
    heurarm::Clear();
}

TEST_CASE("Last Stand: the winless certificate and the lock-reach proof (slow games, 2026-12-24)")
{
    static const LastStandProvider lsp;
    heurarm::Clear();
    auto base = []
    {
        GameState s = BaseLss();
        s.m_provider = &lsp;
        s.opponent_plays_lands = true;
        for (int k = 0; k < 3; ++k) { PutLss(s, "Forest", 100 + k, 0); }       // 3 untapped lands, 1 drop: M = 4
        PutLss(s, "Mountain", 300, 1);                                          // head 1's basic
        s.players[1].hand.push_back(CardLss("Lightning Bolt", 310));
        for (int k = 0; k < 5; ++k) { s.players[1].library.push_back(CardLss("Lightning Bolt", 320 + k)); }
        return s;
    };

    SUBCASE("winless: no Last Stand is castable with M < 5 and no creature")
    {
        GameState s = base();
        CHECK(lsp.ProvenWinlessThisTurn(s, 0));
        CHECK_FALSE(lsp.ProvenWinlessThisTurn(s, 1));                           // only the active player 0
        s.players[1].library = Library{};
        CHECK_FALSE(lsp.ProvenWinlessThisTurn(s, 0));                           // decking is not ours to prove
    }
    SUBCASE("winless: the drain bound -- 5 lands + 1 drop, M = 6: one Last Stand drains at most 2 x 7 = 14")
    {
        GameState s = base();
        PutLss(s, "Forest", 103, 0);
        PutLss(s, "Forest", 104, 0);
        s.players[1].life = 15;
        CHECK(lsp.ProvenWinlessThisTurn(s, 0));
        s.players[1].life = 14;
        CHECK_FALSE(lsp.ProvenWinlessThisTurn(s, 0));
    }
    SUBCASE("winless: a card outside the reviewed 75 voids the claim")
    {
        GameState s = base();
        s.players[0].hand.push_back(CardLss("Lightning Bolt", 400));
        CHECK_FALSE(lsp.ProvenWinlessThisTurn(s, 0));
    }
    SUBCASE("lock reach: a basic of head 1 and a nonland on top of its library -> no free turn can follow")
    {
        GameState s = base();
        CHECK(lsp.OpponentLockUnreachableThisTurn(s));
        heurarm::t_arm[heurarm::LS_LOCK_REACH] = 0;                             // =0: stand down, as before
        CHECK_FALSE(lsp.OpponentLockUnreachableThisTurn(s));
        heurarm::Clear();
    }
    SUBCASE("lock reach: an artifact (a Decimate target) or no opposing land declines")
    {
        GameState s = base();
        PutLss(s, "Sol Ring", 301, 1);
        CHECK_FALSE(lsp.OpponentLockUnreachableThisTurn(s));
        GameState t = base();
        t.battlefield.erase(t.battlefield.begin() + IndexOfNum(t, 300));
        CHECK_FALSE(lsp.OpponentLockUnreachableThisTurn(t));
    }
    SUBCASE("lock reach: Mind Sludge reachable with M >= 5 counts every discard against the hand")
    {
        GameState s = base();
        PutLss(s, "Forest", 103, 0);
        PutLss(s, "Forest", 104, 0);
        s.players[1].library.front() = CardLss("Mountain", 330);              // the coming draw is a land
        CHECK(lsp.OpponentLockUnreachableThisTurn(s));                          // the Bolt in hand survives: no Sludge
        s.players[0].library.push_back(CardLss("Mind Sludge", 500));
        CHECK_FALSE(lsp.OpponentLockUnreachableThisTurn(s));                    // up to 1 x (5 + 1 + 6) discards
        GameState t = base();                                                   // M = 4: Sludge cannot resolve
        t.players[0].library.push_back(CardLss("Mind Sludge", 500));
        t.players[1].library.front() = CardLss("Mountain", 330);
        CHECK(lsp.OpponentLockUnreachableThisTurn(t));
    }
    SUBCASE("lock reach: an untyped land survives everything but Global Ruin; a sure land in hand refills the board")
    {
        GameState s = base();
        s.battlefield[static_cast<std::size_t>(IndexOfNum(s, 300))].card = CardLss("Brushland", 300);
        s.players[1].library.front() = CardLss("Mountain", 330);              // the nonland must come from its hand
        CHECK(lsp.OpponentLockUnreachableThisTurn(s));                          // M = 4: no Global Ruin can resolve
        PutLss(s, "Forest", 103, 0);
        PutLss(s, "Forest", 104, 0);                                            // M = 6
        CHECK(lsp.OpponentLockUnreachableThisTurn(s));                          // ... and none is reachable
        s.players[0].library.push_back(CardLss("Global Ruin", 501));
        CHECK_FALSE(lsp.OpponentLockUnreachableThisTurn(s));                    // Ruin strips the Brushland
        s.players[1].hand.push_back(CardLss("Mountain", 311));
        CHECK(lsp.OpponentLockUnreachableThisTurn(s));                          // its drop refills the empty board
        s.players[0].library.push_back(CardLss("Mind Sludge", 502));
        CHECK_FALSE(lsp.OpponentLockUnreachableThisTurn(s));                    // case B: the discards empty its hand
    }
}
