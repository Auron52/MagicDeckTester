// Discard Land Destruction (control decks, 2026-12-28), implementation agent c: LILIANA VESS.
//   +1 "Target player discards a card." -- target_player_discards_owner_choice: the TARGET is searched (the opponent;
//      ourselves only when the provider admits it), the TARGET chooses the card (oppdiscard::OwnerChoiceDiscard, the one
//      owner-choice body Syphon Mind shares): the passive goldfish opponent by its cleanup policy, our own card by the
//      searched discard pin.
//   -2 "Search your library for a card, then shuffle and put that card on top." -- tutor_any_card_to_top: one searched
//      variant per distinct library name; owner-known top, never public (tutor_top_hidden).
//   -8 "Put all creature cards from all graveyards onto the battlefield under your control." --
//      reanimate_all_creatures_all_graveyards: owners kept, the legend rule once after the whole event.
// Every case is prefixed "DLD-c " (-tc='DLD-c*').
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/EngineFlags.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDiscard.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "runner/GoldFishRunner.h"
#include "mtg_test_seam.h"
#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& VsDef(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card VsCard(const char* name, int number)
{
    Card c = VsDef(name).card;
    c.m_number = number;
    return c;
}
Permanent& VsPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = VsCard(name, number);
    p.controller_index = p.owner_index = controller;
    const CardDefinition& d = VsDef(name);
    if (d.params.loyalty_start > 0)
    {
        p.loyalty = d.params.loyalty_start;
        p.counters.Add(Counter{Counter::Type::Loyalty, p.loyalty});
    }
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
void VsSetLoyalty(Permanent& p, int n)
{
    p.loyalty = n;
    for (Counter& c : p.counters) { if (c.type == Counter::Type::Loyalty) { c.count = n; } }
}
GameState VsBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 4242;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(VsCard("Island", 40 + k)); }
    for (int k = 0; k < 10; ++k) { s.players[1].library.push_back(VsCard("Mountain", 100060 + k)); }
    return s;
}
const Permanent* VsFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
bool VsIn(const std::vector<Card>& zone, int number)
{
    for (const Card& c : zone) { if (c.m_number == number) { return true; } }
    return false;
}
std::vector<Action> VsLoyaltyActions(const GameState& s, int ability)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == ability) { out.push_back(a); } }
    return out;
}
TurnSolver::Plan VsPlan(const std::vector<Action>& acts) { TurnSolver::Plan p; p.actions = acts; return p; }
Action VsLoyalty(int number, int ability, int target = 0, const std::string& discard = {},
                 const std::string& tutor = {})
{
    Action a;
    a.kind            = Action::Kind::ActivateLoyalty;
    a.card_name       = "Liliana Vess";
    a.hand_index      = -1;
    a.cost            = ManaCost{};
    a.sac_source_id   = number;
    a.loyalty_ability = ability;
    a.enchant_target  = target;
    a.discard_name    = discard;
    a.tutor_target    = tutor;
    a.is_noncreature  = true;
    return a;
}
// A provider that admits the self target (a madness / discard-payoff list would).
class VsSelfDiscardProvider : public GenericProvider
{
public:
    bool OffersDiscardSelfTarget(const GameState&, const CardDefinition&) const override { return true; }
};
struct VsForceFreeTurns
{
    VsForceFreeTurns()  { freeturn::t_force = 1; freeturn::t_force_hurdles = 1; }
    ~VsForceFreeTurns() { freeturn::t_force = -1; freeturn::t_force_hurdles = -1; }
};
struct VsTrackPublic
{
    bool prev;
    VsTrackPublic() : prev(duelhook::t_track_public) { duelhook::t_track_public = true; }
    ~VsTrackPublic() { duelhook::t_track_public = prev; }
};
}   // namespace

TEST_CASE("DLD-c params: Liliana Vess carries loyalty 5 and the three effects in order; she is an opponent-discard card")
{
    const CardDefinition& d = VsDef("Liliana Vess");
    CHECK(d.params.loyalty_start == 5);
    REQUIRE(d.params.loyalty_abilities.size() == 3);
    CHECK(d.params.loyalty_abilities[0].delta == 1);
    CHECK(d.params.loyalty_abilities[0].effect == "target_player_discards_owner_choice");
    CHECK(d.params.loyalty_abilities[0].amount == 1);
    CHECK(d.params.loyalty_abilities[1].delta == -2);
    CHECK(d.params.loyalty_abilities[1].effect == "tutor_any_card_to_top");
    CHECK(d.params.loyalty_abilities[2].delta == -8);
    CHECK(d.params.loyalty_abilities[2].effect == "reanimate_all_creatures_all_graveyards");
    CHECK_FALSE(d.params.tutor_to_top);                      // the -2's spec is derived, never on the walker
    CHECK(d.card.HasSupertype(Supertype::Legendary));
    CHECK(oppdiscard::IsOpponentDiscardCard(d.params));      // the loyalty +1 reaches the lock-trait scans
    CHECK_FALSE(oppdiscard::IsTargetedDiscard(d.params));    // ...never the CastFromHand post-pass
    CHECK_FALSE(oppdiscard::IsOpponentDiscardCard(VsDef("Sorin the Mirthless").params));
    // Every effect has a printed label (an unmapped one falls back to its raw param name).
    for (const auto& ab : d.params.loyalty_abilities)
    { CHECK(LoyaltyAbilityText(ab).find(ab.effect) == std::string::npos); }
    CHECK(LoyaltyVariantSuffix("Liliana Vess", 1, 0, "Mind Twist") == " -- Mind Twist");
    CHECK(LoyaltyVariantSuffix("Liliana Vess", 0, kAbilitySelfTarget, "") == " -- you");
    CHECK(LoyaltyVariantSuffix("Liliana Vess", 0, 0, "").empty());
    const CardParams& spec = AnyCardToTopTutorSpec();
    CHECK(spec.tutor_to_top);
    CHECK(spec.tutor_top_hidden);
    CHECK(spec.tutor_types.empty());
    CHECK_FALSE(spec.tutor_optional);
}

TEST_CASE("DLD-c +1 vs the passive goldfish: the opponent sheds by its own cleanup policy; loyalty 6")
{
    const VsForceFreeTurns ft;
    GameState s = VsBoard();
    s.opponent_library_dealt = true;
    s.deck_has_free_turn     = true;   // the by-kind cleanup policy: the more common kind goes first
    VsPut(s, "Liliana Vess", 50);
    s.players[1].hand = { VsCard("Forest", 100001), VsCard("Lightning Bolt", 100002), VsCard("Shivan Dragon", 100003) };
    const int expect_at = opponentdeck::CleanupShedIndex(s, s.players[1].hand, 1, /*by_kind=*/true);
    REQUIRE(expect_at != 0);                                 // the policy is not "the first card"
    const int expect_num = s.players[1].hand[static_cast<std::size_t>(expect_at)].m_number;
    ApplyLoyaltyAbility(s, 0, 50, 0, 0);
    CHECK(s.players[1].hand.size() == 2);
    CHECK(VsIn(s.players[1].graveyard, expect_num));         // fails without the owner-choice body's cleanup branch
    CHECK_FALSE(VsIn(s.players[1].hand, expect_num));
    CHECK(VsFind(s, 50)->loyalty == 6);
    CHECK(s.players[0].hand.empty());
}

TEST_CASE("DLD-c +1 at an EMPTY opposing hand is still offered and still banks the loyalty")
{
    GameState s = VsBoard();
    VsPut(s, "Liliana Vess", 50);
    const std::vector<Action> plus = VsLoyaltyActions(s, 0);
    REQUIRE(plus.size() == 1);                               // fails if a spell's empty-hand no-op fold is copied here
    CHECK(plus[0].enchant_target == 0);
    ApplyLoyaltyAbility(s, 0, 50, 0, 0);
    CHECK(VsFind(s, 50)->loyalty == 6);
    CHECK(s.players[1].graveyard.empty());
}

TEST_CASE("DLD-c +1 target axis: the opponent alone by default (USER 2026-12-28 prune); self variants per hand name under =0")
{
    GameState s = VsBoard();
    VsPut(s, "Liliana Vess", 50);
    s.players[0].hand = { VsCard("Swamp", 30), VsCard("Lightning Bolt", 31), VsCard("Swamp", 32) };
    s.players[1].hand = { VsCard("Forest", 100001) };
    if (!EnvOn("MTG_VESS_SELF_PRUNE", true))
    {
        // MTG_VESS_SELF_PRUNE=0: the self target is OFFERED. By default (USER 2026-12-28, the DLD-2 prune ON) the
        // opponent alone (OffersDiscardSelfTarget defaults false without madness).
        int opp_n = 0;
        std::set<std::string> pins;
        for (const Action& a : VsLoyaltyActions(s, 0))
        {
            if (a.enchant_target == 0) { ++opp_n; CHECK(a.discard_name.str().empty()); }
            else { CHECK(a.enchant_target == kAbilitySelfTarget); pins.insert(a.discard_name.str()); }
        }
        CHECK(opp_n == 1);
        CHECK(pins == std::set<std::string>{ "Swamp", "Lightning Bolt" });
    }
    else
    {
        const std::vector<Action> plus = VsLoyaltyActions(s, 0);
        REQUIRE(plus.size() == 1);
        CHECK(plus[0].enchant_target == 0);
        CHECK(plus[0].discard_name.str().empty());
    }
    static const VsSelfDiscardProvider selfp;
    GameState p = s;
    p.m_provider = &selfp;
    int opp_t = 0;
    std::set<std::string> self_pins;
    for (const Action& a : VsLoyaltyActions(p, 0))
    {
        if (a.enchant_target == 0) { ++opp_t; CHECK(a.discard_name.str().empty()); }
        else
        {
            CHECK(a.enchant_target == kAbilitySelfTarget);
            self_pins.insert(a.discard_name.str());
        }
    }
    CHECK(opp_t == 1);
    CHECK(self_pins == std::set<std::string>{ "Swamp", "Lightning Bolt" });   // fails without the self axis x the pins
    // An empty hand of ours: one self variant with the empty pin (it discards nothing; the loyalty is banked).
    GameState e = p;
    e.players[0].hand.clear();
    int self_n = 0;
    for (const Action& a : VsLoyaltyActions(e, 0))
    { if (a.enchant_target == kAbilitySelfTarget) { ++self_n; CHECK(a.discard_name.str().empty()); } }
    CHECK(self_n == 1);
}

TEST_CASE("DLD-c +1 at ourselves: the pinned card goes, in the rollout and the executor alike; a stale pin still discards one")
{
    for (const char* pin : { "Swamp", "Lightning Bolt" })
    {
        GameState s = VsBoard();
        VsPut(s, "Liliana Vess", 50);
        s.players[0].hand = { VsCard("Swamp", 30), VsCard("Lightning Bolt", 31) };
        const int gone = std::string(pin) == "Swamp" ? 30 : 31;
        const int kept = gone == 30 ? 31 : 30;
        const TurnSolver::Plan pick = VsPlan({ VsLoyalty(50, 0, kAbilitySelfTarget, pin) });
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, pick, true);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, pick, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, [](GameState&) {});
        for (const GameState* g : { &ro, &ex })
        {
            CHECK_MESSAGE(VsIn(g->players[0].graveyard, gone), pin);   // fails without the pin install in that pass
            CHECK_MESSAGE(VsIn(g->players[0].hand, kept), pin);
            CHECK(VsFind(*g, 50)->loyalty == 6);
        }
    }
    {
        // The pin is CONSUMED by the resolution (a nested apply can never inherit it).
        GameState s = VsBoard();
        VsPut(s, "Liliana Vess", 50);
        s.players[0].hand = { VsCard("Swamp", 30), VsCard("Lightning Bolt", 31) };
        const std::string pin = "Lightning Bolt";
        const ActivationDiscardPinScope scope(&pin);
        ApplyLoyaltyAbility(s, 0, 50, 0, kAbilitySelfTarget);
        CHECK(g_activation_discard_pin == nullptr);
        CHECK(VsIn(s.players[0].graveyard, 31));
    }
    {
        // A stale pin (the card left the hand) falls back to the unpinned route: still exactly one card.
        GameState s = VsBoard();
        VsPut(s, "Liliana Vess", 50);
        s.players[0].hand = { VsCard("Swamp", 30), VsCard("Lightning Bolt", 31) };
        const std::string pin = "Shivan Dragon";
        const ActivationDiscardPinScope scope(&pin);
        ApplyLoyaltyAbility(s, 0, 50, 0, kAbilitySelfTarget);
        CHECK(s.players[0].hand.size() == 1);
        CHECK(s.players[0].graveyard.size() == 1);
    }
}

TEST_CASE("DLD-c the owner-choice body: our pin, the opponent model's card when no library was dealt, an empty hand")
{
    GameState s = VsBoard();
    s.players[0].hand = { VsCard("Swamp", 30), VsCard("Lightning Bolt", 31) };
    s.players[1].hand = { VsCard("Forest", 100001), VsCard("Shivan Dragon", 100002) };
    GameState a = s;
    CHECK(oppdiscard::OwnerChoiceDiscard(a, 0, 0, 1, "test", "Lightning Bolt") == 1);
    CHECK(VsIn(a.players[0].graveyard, 31));
    GameState b = s;   // opponent_library_dealt false: 8 Rack's owner model (int11 merge: ONE body) sheds one card of its choice
    CHECK(oppdiscard::OwnerChoiceDiscard(b, 0, 1, 1, "test") == 1);
    CHECK(b.players[1].hand.size() == 1);
    CHECK((VsIn(b.players[1].graveyard, 100001) || VsIn(b.players[1].graveyard, 100002)));
    GameState c = s;
    c.players[1].hand.clear();
    CHECK(oppdiscard::OwnerChoiceDiscard(c, 0, 1, 1, "test") == 0);
    CHECK(c.players[1].graveyard.empty());
    GameState d = s;   // n = 2 takes two
    CHECK(oppdiscard::OwnerChoiceDiscard(d, 0, 1, 2, "test") == 2);
    CHECK(d.players[1].hand.empty());
}

TEST_CASE("DLD-c -2 enumeration: one variant per distinct library name; none with an empty library")
{
    GameState s = VsBoard();
    VsPut(s, "Liliana Vess", 50);
    s.players[0].library = Library{};
    s.players[0].library.push_back(VsCard("Mind Twist", 40));
    s.players[0].library.push_back(VsCard("Mind Twist", 41));
    s.players[0].library.push_back(VsCard("Hymn to Tourach", 42));
    for (int k = 0; k < 5; ++k) { s.players[0].library.push_back(VsCard("Swamp", 43 + k)); }
    std::multiset<std::string> names;
    for (const Action& a : VsLoyaltyActions(s, 1)) { names.insert(a.tutor_target.str()); }
    CHECK(names == std::multiset<std::string>{ "Mind Twist", "Hymn to Tourach", "Swamp" });   // dedup, no empty pin
    GameState e = s;
    e.players[0].library = Library{};
    CHECK(VsLoyaltyActions(e, 1).empty());                   // a whiff only spends loyalty: dominated
}

TEST_CASE("DLD-c -2 resolution: shuffle, the named card on top, owner-known, NOT public; rollout == executor")
{
    GameState s = VsBoard();
    VsPut(s, "Liliana Vess", 50);
    s.players[0].library = Library{};
    s.players[0].library.push_back(VsCard("Mind Twist", 40));
    s.players[0].library.push_back(VsCard("Mind Twist", 41));
    s.players[0].library.push_back(VsCard("Hymn to Tourach", 42));
    for (int k = 0; k < 5; ++k) { s.players[0].library.push_back(VsCard("Swamp", 43 + k)); }
    {
        const VsTrackPublic nc;   // a non-clairvoyant duel side: a REVEALED card would be marked public
        GameState t = s;
        ApplyLoyaltyAbility(t, 0, 50, 1, 0, "Hymn to Tourach");
        REQUIRE(t.players[0].library.size() == 8);
        CHECK(t.players[0].library.front().m_number == 42);
        CHECK(t.players[0].library.KnownAt(0));
        CHECK_FALSE(static_cast<bool>(t.players[0].library.front().m_public_known));   // fails without tutor_top_hidden
        CHECK(t.top_stacked_card_number == 42);
        CHECK(VsFind(t, 50)->loyalty == 3);
    }
    {
        // A named card no longer in the library: a fail-to-find (the library is still searched and shuffled).
        GameState t = s;
        ApplyLoyaltyAbility(t, 0, 50, 1, 0, "Shivan Dragon");
        CHECK(t.players[0].library.size() == 8);
        CHECK(VsFind(t, 50)->loyalty == 3);
    }
    const TurnSolver::Plan pick = VsPlan({ VsLoyalty(50, 1, 0, {}, "Mind Twist") });
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, pick, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, pick, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, [](GameState&) {});
    for (const GameState* g : { &ro, &ex })
    {
        REQUIRE_FALSE(g->players[0].library.empty());
        CHECK(g->players[0].library.front().m_name.str() == "Mind Twist");
    }
    CHECK(ro.players[0].library.front().m_number == ex.players[0].library.front().m_number);
}

TEST_CASE("DLD-c -8: every creature card in both graveyards enters under our control, owners kept; Liliana dies")
{
    GameState s = VsBoard();
    VsSetLoyalty(VsPut(s, "Liliana Vess", 50), 8);
    s.players[0].graveyard = { VsCard("Llanowar Elves", 10), VsCard("Swamp", 11) };
    s.players[1].graveyard = { VsCard("Goblin Guide", 100030), VsCard("Lightning Bolt", 100032) };
    ApplyLoyaltyAbility(s, 0, 50, 2, 0);
    const Permanent* elves = VsFind(s, 10);
    const Permanent* guide = VsFind(s, 100030);
    REQUIRE(elves != nullptr);
    REQUIRE(guide != nullptr);                               // fails without ReanimateAllCreatureCards
    CHECK(elves->controller_index == 0);
    CHECK(elves->owner_index == 0);
    CHECK(guide->controller_index == 0);
    CHECK(guide->owner_index == 1);                          // CR 400.3: still the opponent's card
    CHECK(elves->entered_this_turn);
    CHECK(guide->entered_this_turn);
    CHECK(VsIn(s.players[0].graveyard, 11));                 // noncreature cards stay
    CHECK(VsIn(s.players[1].graveyard, 100032));
    CHECK_FALSE(VsIn(s.players[1].graveyard, 100030));
    CHECK(VsFind(s, 50) == nullptr);                         // loyalty 8 - 8 = 0: she dies after the ability resolves
    CHECK(VsIn(s.players[0].graveyard, 50));
}

TEST_CASE("DLD-c -8: two copies of a legend enter together and meet the legend rule once")
{
    GameState s = VsBoard();
    VsSetLoyalty(VsPut(s, "Liliana Vess", 50), 9);
    s.players[0].graveyard = { VsCard("Atsushi, the Blazing Sky", 12), VsCard("Atsushi, the Blazing Sky", 13) };
    ApplyLoyaltyAbility(s, 0, 50, 2, 0);
    int on_bf = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Atsushi, the Blazing Sky") { ++on_bf; } }
    CHECK(on_bf == 1);                                       // fails without the legend rule after the event
    int in_gy = 0;
    for (const Card& c : s.players[0].graveyard) { if (c.m_name.str() == "Atsushi, the Blazing Sky") { ++in_gy; } }
    CHECK(in_gy == 1);
    CHECK(VsFind(s, 50)->loyalty == 1);
}

TEST_CASE("DLD-c -8 fold: not offered while no creature card can reach a graveyard; offered once one can")
{
    GameState s = VsBoard();   // libraries of Islands / Mountains, empty hands and graveyards, no creatures
    VsSetLoyalty(VsPut(s, "Liliana Vess", 50), 8);
    CHECK(VsLoyaltyActions(s, 2).empty());                   // fails without the fold
    GameState g = s;
    g.players[1].graveyard.push_back(VsCard("Goblin Guide", 100030));
    const std::vector<Action> eight = VsLoyaltyActions(g, 2);
    REQUIRE(eight.size() == 1);
    CHECK(eight[0].eval >= 100);                             // priced on the graveyard's printed power (ordering only)
    GameState h = s;
    h.players[0].hand.push_back(VsCard("Llanowar Elves", 31));   // a same-plan cast + removal could feed it
    CHECK(VsLoyaltyActions(h, 2).size() == 1);
    GameState l = s;
    l.players[0].library.push_back(VsCard("Llanowar Elves", 60));   // a same-plan draw + discard could feed it
    CHECK(VsLoyaltyActions(l, 2).size() == 1);
    GameState b = s;
    VsPut(b, "Llanowar Elves", 61, 1);
    CHECK(VsLoyaltyActions(b, 2).size() == 1);
}

TEST_CASE("DLD-c deck traits: the lock trait, no land-strip certificate, the both-graveyards creature reader, the duel zone bit")
{
    Decklist d;
    for (int k = 0; k < 2; ++k) { d.mainboard.push_back(VsDef("Liliana Vess").card); }
    for (int k = 0; k < 20; ++k) { d.mainboard.push_back(VsDef("Swamp").card); }
    CHECK(GoldFishRunner::DeckMayLockOpponent(d));
    CHECK_FALSE(GoldFishRunner::DeckLockNeedsLandStrip(d));
    CHECK((GoldFishRunner::DeckGraveyardReaders(d) & GyR_BothCreatureNames) != 0u);
    // The -8 reads the opposing graveyard; under the duel hidden-hand route (MTG_DUEL_HIDDEN_HAND, default ON; merged at
    // int11) the +1's opposing discard reads the opposing hand too (oppdiscard::IsOpponentDiscardCard).
    const int vz = static_cast<int>(duel::ZoneReadsOf(VsDef("Liliana Vess")));
    CHECK((vz & static_cast<int>(duel::kZoneGraveyard)) != 0);
    CHECK(((vz & static_cast<int>(duel::kZoneHand)) != 0) == oppdiscard::DuelHiddenHandOn());
    Decklist plain;
    for (int k = 0; k < 2; ++k) { plain.mainboard.push_back(VsDef("Sorin the Mirthless").card); }
    for (int k = 0; k < 20; ++k) { plain.mainboard.push_back(VsDef("Swamp").card); }
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(plain));
    CHECK((GoldFishRunner::DeckGraveyardReaders(plain) & GyR_BothCreatureNames) == 0u);
}
