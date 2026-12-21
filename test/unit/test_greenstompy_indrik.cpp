// Unit tests for Indrik Stomphowler (Green Stompy onboarding, 2026-12-20): "When this creature enters, destroy target
// artifact or enchantment." -- and Rancor's "When this Aura is put into a graveyard from the battlefield, return it to
// its owner's hand." (CardParams::to_graveyard_from_battlefield_return_to_hand), which Indrik made reachable.
//
//  1. Card data (Indrik; Rancor's new param).
//  2. Legality: artifacts / enchantments on either side; never a land, a plain creature or Indrik itself; shroud.
//  3. No legal target: the trigger is removed, nothing changes.
//  4. The target is a SEARCHED axis: one DA<n> cast variant per target class, each realised in BOTH worlds.
//  5. One legal target: no variant; the base takes it.
//  6. Hand pin: "cast Greaves, then Indrik destroys it" is findable (and sequenced after the named card).
//  7. A pin whose permanent is gone falls back to the provider's pick.
//  8. Rancor returns to hand: through Indrik, and through the CR 704.5m orphan sweep; another Aura does not.
//  9. Exploration takes its unused drop with it; a destroyed Greaves takes haste and shroud; indestructible stays.
// 10. GreenStompyProvider's target order (USER ruling 2026-12-20; order only) and the human `target` board-click.
// 11. The idle pass survives with Indrik castable.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace
{
const char* const kIndrik = "Indrik Stomphowler";

const CardDefinition& IDef(const std::string& name)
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
Card ICard(const std::string& name, int number)
{
    Card c = IDef(name).card;
    c.m_number = number;
    c.RehashName();
    return c;
}
int IPut(GameState& s, const std::string& name, int number, int controller = 0, int attached_to = 0,
         int equipped_to = 0, bool sick = false)
{
    Permanent p;
    p.card = ICard(name, number);
    p.controller_index = p.owner_index = controller;
    p.aura_attached_to = attached_to;
    p.equipped_to      = equipped_to;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState IBase()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(ICard("Forest", 900 + k)); }
    return s;
}
const Permanent* INum(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
bool IInZone(const std::vector<Card>& zone, int num)
{
    return std::any_of(zone.begin(), zone.end(), [num](const Card& c) { return c.m_number == num; });
}
void IResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
// The rollout (TurnSolver::ApplyPlan) and the executor (AIEngine::TakeTurn on the committed plan) both realise `plan`.
void ICheckWorlds(const GameState& s, const TurnSolver::Plan& plan,
                  const std::function<void(const GameState&)>& check)
{
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, IResolveAll);
    for (const GameState* g : { static_cast<const GameState*>(&roll), static_cast<const GameState*>(&exec) })
    {
        INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        check(*g);
    }
}
// A plan whose only non-land actions are casts of exactly `names` (any order); `pin` must match Indrik's tutor_target.
const TurnSolver::Plan* IFindPlan(const std::vector<TurnSolver::Plan>& plans, const std::vector<std::string>& names,
                                  const std::string& pin)
{
    for (const TurnSolver::Plan& p : plans)
    {
        std::vector<std::string> cast;
        bool other = false, pin_ok = false;
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::PlayLand) { continue; }
            if (a.kind != Action::Kind::CastFromHand) { other = true; break; }
            cast.push_back(a.card_name.str());
            if (a.card_name.str() == kIndrik) { pin_ok = a.tutor_target.str() == pin; }
        }
        if (other || !pin_ok) { continue; }
        std::vector<std::string> want = names;
        std::sort(cast.begin(), cast.end());
        std::sort(want.begin(), want.end());
        if (cast == want) { return &p; }
    }
    return nullptr;
}
// Our Tusker (#10) wearing Rancor (#20); Wild Growth (#21) on Forest #30; Exploration (#22); an unattached Lightning
// Greaves (#23); Forests #30..#33 (5 mana with Wild Growth: exactly Indrik's {4}{G}, so nothing is recast).
GameState IFourTargets()
{
    GameState s = IBase();
    IPut(s, "Kalonian Tusker", 10);
    IPut(s, "Rancor", 20, 0, /*attached_to=*/10);
    for (int k = 0; k < 4; ++k) { IPut(s, "Forest", 30 + k); }
    IPut(s, "Wild Growth", 21, 0, /*attached_to=*/30);
    IPut(s, "Exploration", 22);
    IPut(s, "Lightning Greaves", 23);
    s.players[0].hand.push_back(ICard(kIndrik, 60));
    return s;
}
}   // namespace

TEST_CASE("Indrik Stomphowler: card data; Rancor's graveyard return param")
{
    const CardDefinition& d = IDef(kIndrik);
    CHECK(d.card.m_mana_cost.ToString() == "{4}{G}");
    CHECK(d.card.m_mana_cost.ManaValue() == 5);
    CHECK(d.card.IsCreature());
    CHECK(CardHasSubtype(d.card, "Beast"));
    CHECK(d.card.m_power.value_or(-1) == 4);
    CHECK(d.card.m_toughness.value_or(-1) == 4);
    CHECK(d.params.etb_destroy_artifact_enchantment);
    CHECK_FALSE(d.params.etb_destroy_artifact_enchantment_optional);
    CHECK_FALSE(d.params.etb_destroy_artifact_enchantment_land);
    CHECK(IDef("Rancor").params.to_graveyard_from_battlefield_return_to_hand);
    CHECK_FALSE(IDef("Wild Growth").params.to_graveyard_from_battlefield_return_to_hand);
    CHECK(EtbDestroyArtEnchPinTarget(EtbDestroyArtEnchPin(23)) == 23);
    CHECK(EtbDestroyArtEnchPinTarget("OR23") == 0);
    CHECK(EtbDestroyArtEnchPinTarget("DA") == 0);
}

TEST_CASE("Indrik Stomphowler: legal targets are artifacts and enchantments on either side, never lands or creatures")
{
    GameState s = IBase();
    IPut(s, "Forest", 30);
    IPut(s, "Kalonian Tusker", 10);
    IPut(s, kIndrik, 11);
    IPut(s, "Rancor", 20, 0, 10);
    IPut(s, "Lightning Greaves", 23, /*controller=*/1);   // an opponent's artifact
    const std::vector<int> legal = EtbDestroyArtEnchLegal(s, 0);
    std::vector<int> nums;
    for (int bi : legal) { nums.push_back(s.battlefield[static_cast<std::size_t>(bi)].card.m_number); }
    std::sort(nums.begin(), nums.end());
    CHECK(nums == std::vector<int>{ 20, 23 });
}

TEST_CASE("Indrik Stomphowler: with no artifact or enchantment the trigger is removed and nothing changes")
{
    GameState s = IBase();
    IPut(s, "Forest", 30);
    IPut(s, "Kalonian Tusker", 10);
    IPut(s, kIndrik, 11);
    const std::size_t before = s.battlefield.size();
    ResolveEtbDestroyArtEnchMandatory(s, 0, kIndrik, "");
    CHECK(s.battlefield.size() == before);
    CHECK(s.players[0].graveyard.empty());
}

TEST_CASE("Indrik Stomphowler: the target is a SEARCHED axis -- one pinned cast per target, realised in both worlds")
{
    const GreenStompyProvider prov;
    GameState s = IFourTargets();
    s.m_provider = &prov;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    for (int target : { 20, 21, 22, 23 })
    {
        INFO("pinned target #" << target);
        const TurnSolver::Plan* p = IFindPlan(plans, { kIndrik }, EtbDestroyArtEnchPin(target));
        REQUIRE(p != nullptr);
        ICheckWorlds(s, *p, [target](const GameState& g) {
            REQUIRE(INum(g, 60) != nullptr);                        // Indrik entered
            for (int other : { 21, 22, 23 })
            { if (other != target) { CHECK(INum(g, other) != nullptr); } }
            CHECK(INum(g, target) == nullptr);
            if (target == 20)
            {
                // Rancor returns to its owner's hand (not the graveyard); the Tusker loses its +2.
                CHECK(IInZone(g.players[0].hand, 20));
                CHECK_FALSE(IInZone(g.players[0].graveyard, 20));
            }
            else
            {
                CHECK(IInZone(g.players[0].graveyard, target));
                CHECK(INum(g, 20) != nullptr);
                CHECK(INum(g, 20)->aura_attached_to == 10);
            }
            CHECK(INum(g, 30) != nullptr);                          // Wild Growth's host is never a target
        });
    }
}

TEST_CASE("Indrik Stomphowler: one legal target gives no variant and the base destroys it")
{
    GameState s = IBase();
    for (int k = 0; k < 5; ++k) { IPut(s, "Forest", 30 + k); }
    IPut(s, "Lightning Greaves", 23);
    s.players[0].hand.push_back(ICard(kIndrik, 60));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    CHECK(IFindPlan(plans, { kIndrik }, EtbDestroyArtEnchPin(23)) == nullptr);
    const TurnSolver::Plan* base = IFindPlan(plans, { kIndrik }, "");
    REQUIRE(base != nullptr);
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *base, true);
    CHECK(INum(roll, 23) == nullptr);
    CHECK(IInZone(roll.players[0].graveyard, 23));
}

TEST_CASE("Indrik Stomphowler: a hand pin makes 'cast Greaves, then Indrik destroys it' findable")
{
    const GreenStompyProvider prov;
    GameState s = IBase();
    IPut(s, "Kalonian Tusker", 10);
    IPut(s, "Rancor", 20, 0, 10);
    for (int k = 0; k < 7; ++k) { IPut(s, "Forest", 30 + k); }   // Greaves {2} + Indrik {4}{G}
    s.players[0].hand.push_back(ICard(kIndrik, 60));
    s.players[0].hand.push_back(ICard("Lightning Greaves", 61));
    s.m_provider = &prov;
    // The pinned Indrik is sequenced right after the named hand card; unpinned / board pins keep the card's rank.
    Action ind;
    ind.kind = Action::Kind::CastFromHand;
    ind.card_name = kIndrik;
    ind.def = &IDef(kIndrik);
    const int r = prov.CastOrderRank(s, IDef(kIndrik));
    ind.tutor_target = EtbDestroyArtEnchPin(61);
    CHECK(prov.CastOrderActionRank(s, ind, r) == std::max(r, prov.CastOrderRank(s, IDef("Lightning Greaves")) + 1));
    ind.tutor_target = EtbDestroyArtEnchPin(20);
    CHECK(prov.CastOrderActionRank(s, ind, r) == r);
    ind.tutor_target = std::string();
    CHECK(prov.CastOrderActionRank(s, ind, r) == r);

    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* p = IFindPlan(plans, { "Lightning Greaves", kIndrik }, EtbDestroyArtEnchPin(61));
    REQUIRE(p != nullptr);
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *p, true);
    CHECK(INum(roll, 61) == nullptr);
    CHECK(IInZone(roll.players[0].graveyard, 61));
    REQUIRE(INum(roll, 20) != nullptr);                // Rancor (the base's pick) survives
    CHECK(INum(roll, 20)->aura_attached_to == 10);
}

TEST_CASE("Indrik Stomphowler: a pin whose permanent is gone falls back to the provider's pick")
{
    GameState s = IBase();
    IPut(s, "Lightning Greaves", 23);
    IPut(s, kIndrik, 60);
    ResolveEtbDestroyArtEnchMandatory(s, 0, kIndrik, EtbDestroyArtEnchPin(999));
    CHECK(INum(s, 23) == nullptr);
    CHECK(INum(s, 60) != nullptr);
}

TEST_CASE("Rancor returns to hand when its host leaves (CR 704.5m sweep); another Aura goes to the graveyard")
{
    GameState s = IBase();
    IPut(s, "Kalonian Tusker", 10);
    IPut(s, "Rancor", 20, 0, 10);
    IPut(s, "Daybreak Coronet", 21, 0, 10);
    s.battlefield.erase(s.battlefield.begin());          // the host leaves (exiled / bounced / legend-ruled)
    CHECK(SweepOrphanedAuras(s) == 2);
    CHECK(INum(s, 20) == nullptr);
    CHECK(INum(s, 21) == nullptr);
    CHECK(IInZone(s.players[0].hand, 20));
    CHECK_FALSE(IInZone(s.players[0].graveyard, 20));
    CHECK(IInZone(s.players[0].graveyard, 21));
    CHECK_FALSE(IInZone(s.players[0].hand, 21));
}

TEST_CASE("Indrik Stomphowler: Exploration takes its unused drop, Greaves takes haste and shroud, indestructible stays")
{
    {
        GameState s = IBase();
        s.deck_has_static_land_drops = true;
        s.players[0].bonus_land_drops_this_turn = 1;   // Exploration's static drop, as the turn start grants it
        IPut(s, "Exploration", 22);
        ResolveEtbDestroyArtEnchMandatory(s, 0, kIndrik, EtbDestroyArtEnchPin(22));
        CHECK(INum(s, 22) == nullptr);
        CHECK(s.players[0].bonus_land_drops_this_turn == 0);
        CHECK(s.players[0].LandDropsAvailable() == 1);
    }
    {
        GameState s = IBase();
        IPut(s, "Kalonian Tusker", 10, 0, 0, 0, /*sick=*/true);
        IPut(s, "Lightning Greaves", 23, 0, 0, /*equipped_to=*/10);
        REQUIRE(CanAttackFull(*INum(s, 10), s.battlefield, 0));
        REQUIRE(CreatureHasShroud(*INum(s, 10), s));
        ResolveEtbDestroyArtEnchMandatory(s, 0, kIndrik, EtbDestroyArtEnchPin(23));
        CHECK(INum(s, 23) == nullptr);
        CHECK_FALSE(CanAttackFull(*INum(s, 10), s.battlefield, 0));
        CHECK_FALSE(CreatureHasShroud(*INum(s, 10), s));
    }
    {
        GameState s = IBase();
        const int gi = IPut(s, "Lightning Greaves", 23);
        s.battlefield[static_cast<std::size_t>(gi)].temp_indestructible = true;
        ResolveEtbDestroyArtEnchMandatory(s, 0, kIndrik, "");
        CHECK(INum(s, 23) != nullptr);                  // targeted, not destroyed
        CHECK(s.players[0].graveyard.empty());
    }
}

namespace
{
// The provider's order over the full legal set, as card numbers; checks it never adds or drops a target.
std::vector<int> IOrder(const GreenStompyProvider& prov, const GameState& s)
{
    const std::vector<int> legal = EtbDestroyArtEnchLegal(s, 0);
    std::vector<int> order = legal;
    prov.CastTriggerTargetOrder(s, 0, /*destroy=*/true, order);
    std::vector<int> sorted_in = legal, sorted_out = order;
    std::sort(sorted_in.begin(), sorted_in.end());
    std::sort(sorted_out.begin(), sorted_out.end());
    CHECK(sorted_in == sorted_out);                      // ORDER ONLY: every target stays a searched variant
    std::vector<int> nums;
    for (int bi : order) { nums.push_back(s.battlefield[static_cast<std::size_t>(bi)].card.m_number); }
    return nums;
}
void ITapHost(GameState& s, int num)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == num) { p.tapped = true; } }
}
}   // namespace

// USER ruling 2026-12-20: "I would always drop Exploration first since we already have 5 mana and the curve tops out
// at 6 and ideally we would also calculate the cost of hitting the greaves. It is quite likely that the land aura
// should go first if we are near winning or have significant excess mana."
TEST_CASE("GreenStompyProvider: Indrik's order -- Exploration first; excess mana puts the land Aura next")
{
    const GreenStompyProvider prov;
    GameState s = IFourTargets();   // next turn's mana 5 (4 Forests + Wild Growth); nothing but Indrik in hand
    s.m_provider = &prov;
    // Empty hand: losing Wild Growth's mana costs nothing castable -> the land Aura right after Exploration; then
    // Rancor; then the Greaves (no creature in hand wants haste: cost 0).
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 21, 20, 23 });
    const std::vector<int> legal = EtbDestroyArtEnchLegal(s, 0);
    const int k = prov.EtbDestroyArtEnchTargetPick(s, 0, legal);   // the unpinned pick follows rank 0
    REQUIRE(k >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(legal[static_cast<std::size_t>(k)])].card.m_number == 22);
    ITapHost(s, 30);
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 21, 20, 23 });
}

TEST_CASE("GreenStompyProvider: Indrik's order -- no excess, not near winning: Rancor, then the cheaper of Greaves / Aura")
{
    const GreenStompyProvider prov;
    GameState s = IFourTargets();
    s.players[0].hand.push_back(ICard("Gigantosaurus", 70));   // MV 5, 10/10: castable next turn only with Wild Growth
    s.m_provider = &prov;
    // Wild Growth's cost: top castable MV 5 -> 0 without it, x 10 power = 50. Greaves' cost: the 10 haste damage.
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 20, 23, 21 });
    // A second haste Equipment: losing one Greaves loses no haste (cost 0); both still precede the Aura.
    IPut(s, "Lightning Greaves", 24);
    const std::vector<int> two = IOrder(prov, s);
    REQUIRE(two.size() == 5u);
    CHECK(two[0] == 22);
    CHECK(two[1] == 20);
    CHECK(((two[2] == 23 && two[3] == 24) || (two[2] == 24 && two[3] == 23)));
    CHECK(two[4] == 21);
}

TEST_CASE("GreenStompyProvider: Indrik's order -- near winning puts the land Aura right after Exploration")
{
    const GreenStompyProvider prov;
    GameState s = IFourTargets();
    s.players[0].hand.push_back(ICard("Gigantosaurus", 70));
    s.m_provider = &prov;
    // Next attack: Tusker 3 + Rancor 2, plus the Indrik being cast (4) = 9.
    s.players[1].life = 9;
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 21, 20, 23 });
    s.players[1].life = 10;
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 20, 23, 21 });
    // The resolution state ranks alike: Indrik on the battlefield (entered this turn) instead of in hand.
    s.players[0].hand.erase(s.players[0].hand.begin());           // Indrik #60 was pushed first
    IPut(s, kIndrik, 60, 0, 0, 0, /*sick=*/true);
    s.players[1].life = 9;
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 21, 20, 23 });
    s.players[1].life = 10;
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 20, 23, 21 });
}

TEST_CASE("GreenStompyProvider: Indrik's order -- near winning counts the Aura's pip on a Primalcrux")
{
    const GreenStompyProvider prov;
    GameState s = IBase();
    IPut(s, "Primalcrux", 11);                                     // chroma: 6 + Wild Growth 1 + Exploration 1 = 8
    for (int k = 0; k < 4; ++k) { IPut(s, "Forest", 30 + k); }
    IPut(s, "Wild Growth", 21, 0, /*attached_to=*/30);
    IPut(s, "Exploration", 22);
    IPut(s, "Lightning Greaves", 23);
    s.players[0].hand.push_back(ICard(kIndrik, 60));
    s.players[0].hand.push_back(ICard("Gigantosaurus", 70));     // no excess mana
    s.m_provider = &prov;
    // Next attack 8 + Indrik 4 = 12; without Wild Growth the Primalcrux is 7/7 -> 11.
    s.players[1].life = 11;
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 21, 23 });
    s.players[1].life = 12;
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 23, 21 });
}

TEST_CASE("GreenStompyProvider: Indrik's order -- a tie between Greaves and a land Aura goes to a tapped host")
{
    const GreenStompyProvider prov;
    GameState s = IBase();
    IPut(s, "Kalonian Tusker", 10);
    IPut(s, "Rancor", 20, 0, /*attached_to=*/10);
    for (int k = 0; k < 3; ++k) { IPut(s, "Forest", 30 + k); }
    IPut(s, "Wild Growth", 21, 0, /*attached_to=*/30);              // next turn's mana: 4
    IPut(s, "Exploration", 22);
    IPut(s, "Lightning Greaves", 23);
    IPut(s, kIndrik, 60, 0, 0, 0, /*sick=*/true);                    // the resolution state
    s.players[0].hand.push_back(ICard("Thrun, the Last Troll", 70));  // MV 4, 4 power
    s.players[0].hand.push_back(ICard("Kalonian Tusker", 71));        // MV 2, 3 power
    s.players[0].hand.push_back(ICard("Kitchen Finks", 72));          // MV 3, 3 power
    s.m_provider = &prov;
    // Wild Growth: top castable MV 4 (Thrun) -> 3 (Finks), (4 - 3) x 4 = 4. Greaves: the best haste cast within 4 mana
    // is Thrun alone, 4. Tied: the Greaves before an Aura on an untapped host...
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 20, 23, 21 });
    // ...and an Aura on a tapped host (its mana is already spent this turn) before the Greaves.
    ITapHost(s, 30);
    CHECK(IOrder(prov, s) == std::vector<int>{ 22, 20, 21, 23 });
}

TEST_CASE("Indrik Stomphowler: human play board-clicks the full legal set; a forced single target is not prompted")
{
    int calls = 0;
    std::size_t seen = 0;
    LoyaltyTargetChooser fn = [&](const GameState& g, int, const std::string& src, const std::string&,
                                  const std::vector<int>& legal, int) -> int
    {
        ++calls;
        seen = legal.size();
        CHECK(src == kIndrik);
        for (int j = 0; j < static_cast<int>(legal.size()); ++j)   // the human picks the Exploration
        {
            if (g.battlefield[static_cast<std::size_t>(legal[static_cast<std::size_t>(j)])].card.m_number == 22)
            { return j; }
        }
        return 0;
    };
    LoyaltyTargetChooser* saved = g_play_loyalty_chooser;
    g_play_loyalty_chooser = &fn;
    {
        GameState s = IBase();
        IPut(s, "Lightning Greaves", 23);
        IPut(s, "Exploration", 22);
        ResolveEtbDestroyArtEnchMandatory(s, 0, kIndrik, "");
        CHECK(calls == 1);
        CHECK(seen == 2u);
        CHECK(INum(s, 22) == nullptr);
        CHECK(INum(s, 23) != nullptr);
    }
    {
        GameState s = IBase();
        IPut(s, "Lightning Greaves", 23);
        ResolveEtbDestroyArtEnchMandatory(s, 0, kIndrik, "");
        CHECK(calls == 1);                               // not prompted
        CHECK(INum(s, 23) == nullptr);
    }
    g_play_loyalty_chooser = saved;
}

TEST_CASE("Indrik Stomphowler: with Indrik castable the search still offers doing nothing")
{
    const GreenStompyProvider prov;
    GameState s = IFourTargets();
    s.m_provider = &prov;
    CHECK_FALSE(TurnSolver::EnumerateMainPlans(s, true).empty());
    // The pass is appended by the hosts, never by the enumerator (IdlePassWithAxes: element 0 is the pass).
    const std::vector<TurnSolver::Plan> idle = TurnSolver::IdlePassWithAxes(s);
    REQUIRE_FALSE(idle.empty());
    CHECK(idle[0].actions.empty());
}

// GreenStompyProvider::EtbChoiceCandidates: Utopia Sprawl's colour is folded to GREEN (a sound dominance fold: every
// coloured pip the list can pay is {G} or a green hybrid, and Mosswort Bridge's play cost is {G}). The proof is
// re-checked over every zone: a card with a pip green cannot pay (Swords to Plowshares' {W}) restores the full fan.
TEST_CASE("GreenStompyProvider: Utopia Sprawl folds to green while every pip in the list is green-payable")
{
    const GreenStompyProvider prov;
    const CardDefinition& sprawl = IDef("Utopia Sprawl");
    const int green = static_cast<int>(Color::Green) + 1;
    GameState s = IBase();
    s.players[0].library.push_back(ICard("Kitchen Finks", 301));        // {1}{G/W}{G/W}: hybrid, green pays it
    s.players[0].hand.push_back(ICard("Mosswort Bridge", 302));         // hideaway play cost {G}
    s.players[0].hand.push_back(ICard("Slippery Bogle", 303));          // {G/U}: green pays it
    const std::vector<int> all = prov.DeckProvider::EtbChoiceCandidates(s, 0, sprawl);
    REQUIRE(all.size() == 5);
    CHECK(prov.EtbChoiceCandidates(s, 0, sprawl) == std::vector<int>{ green });

    // Wild Growth chooses no colour: untouched.
    CHECK(prov.EtbChoiceCandidates(s, 0, IDef("Wild Growth"))
          == prov.DeckProvider::EtbChoiceCandidates(s, 0, IDef("Wild Growth")));

    // A {W} card anywhere (library / graveyard / battlefield) breaks the proof: the full fan comes back.
    GameState lib = s;
    lib.players[0].library.push_back(ICard("Swords to Plowshares", 304));
    CHECK(prov.EtbChoiceCandidates(lib, 0, sprawl) == all);
    GameState yard = s;
    yard.players[0].graveyard.push_back(ICard("Swords to Plowshares", 305));
    CHECK(prov.EtbChoiceCandidates(yard, 0, sprawl) == all);
    GameState bf = s;
    IPut(bf, "Venerable Knight", 306);
    CHECK(prov.EtbChoiceCandidates(bf, 0, sprawl) == all);
    // The OPPONENT's white card does not: only our own costs are paid with our Sprawl.
    GameState opp = s;
    IPut(opp, "Venerable Knight", 307, /*controller=*/1);
    CHECK(prov.EtbChoiceCandidates(opp, 0, sprawl) == std::vector<int>{ green });
}
