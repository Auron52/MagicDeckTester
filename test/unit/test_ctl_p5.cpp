// P5 (control decks, = R7 + C7): GRAVEYARD CASTS. The one graveyard-cast route (SpellEffects.h "P5 GRAVEYARD-CAST
// ROUTE": reserved sources for a printed flashback with riders, Snapcaster Mage's grant and an aftermath half), the
// variant fan that closes P4's no-greedy gap (EmitGyCastVariants: no default mode on any graveyard cast), Torrential
// Gearhulk's searched free recast (both worlds, ResolveGyRecastPick), delve (Treasure Cruise; shared with Dig Through
// Time), and Commit // Memory (fixed-depth tuck, the aftermath half, the wheel).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/ModalSpell.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void P5Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& P5Def(const std::string& name)
{
    P5Load();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card P5Card(const std::string& name, int number)
{
    Card c = P5Def(name).card;
    c.m_number = number;
    return c;
}

void P5Put(GameState& s, const std::string& name, int number, int ctrl = 0)
{
    Permanent p;
    p.card = P5Card(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    s.battlefield.push_back(p);
}

GameState P5Goldfish(int islands)
{
    P5Load();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (int k = 0; k < 12; ++k) { s.players[0].library.push_back(P5Card("Island", 900 + k)); }
    for (int k = 0; k < islands; ++k) { P5Put(s, "Island", 10 + k, 0); }
    s.players[0].lands_played_this_turn = 1;
    return s;
}

int P5CountName(const std::vector<Card>& zone, const std::string& name)
{
    return static_cast<int>(std::count_if(zone.begin(), zone.end(), [&](const Card& c) { return c.m_name.str() == name; }));
}

bool P5Holds(const std::vector<Card>& zone, int number)
{
    return std::any_of(zone.begin(), zone.end(), [&](const Card& c) { return c.m_number == number; });
}

// Resolve the whole stack through the executor's resolver (triggers included).
void P5ResolveAll(GameState& s)
{
    int guard = 0;
    while (!s.stack.empty() && ++guard < 64)
    {
        const StackEntry e = s.stack.back();
        s.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(s, e, *d); }
    }
    REQUIRE(s.stack.empty());
}

Card* P5ZoneCard(std::vector<Card>& zone, int number)
{
    for (Card& c : zone) { if (c.m_number == number) { return &c; } }
    return nullptr;
}
}   // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Data
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P5 params: the graveyard-cast cards load with their params; the aftermath link is two-way")
{
    CHECK(P5Def("Snapcaster Mage").params.etb_grant_flashback_instant_sorcery);
    CHECK(P5Def("Snapcaster Mage").card.HasKeyword(Keyword::Flash));
    CHECK(P5Def("Torrential Gearhulk").params.etb_cast_instant_from_graveyard_free);
    CHECK(P5Def("Treasure Cruise").params.delve);
    CHECK(P5Def("Treasure Cruise").params.draw == 3);
    const CardDefinition& cm = P5Def("Commit // Memory");
    CHECK(cm.params.aftermath_face_name == "Memory");
    CHECK(cm.params.tuck_fixed_depth == 1);
    CHECK(cm.params.split_combined_mana_value == 10);
    CHECK(ZoneManaValue(cm) == 10);
    CHECK(cm.card.m_mana_cost.ManaValue() == 4);   // on the stack: Commit
    const CardDefinition& mem = P5Def("Memory");
    CHECK(mem.params.aftermath_parent_name == "Commit // Memory");
    CHECK(mem.params.wheel_each_player_draw == 7);
    CHECK(mem.card.IsSorcery());
    REQUIRE(AftermathFaceOf(cm) != nullptr);
    CHECK(AftermathFaceOf(cm)->card.m_name.str() == "Memory");
    CHECK(&GyCastFaceOf(kGyAftermathSourceId, cm) == AftermathFaceOf(cm));
    CHECK(&GyCastFaceOf(kGyFlashbackGrantSourceId, cm) == &cm);
    // The cast face maps back to the PHYSICAL card, keeping its number (exiled as the card, not the face).
    const Card phys = UnkickedSpellCard(mem, P5Card("Memory", 77));
    CHECK(phys.m_name.str() == "Commit // Memory");
    CHECK(phys.m_number == 77);
}

// ---------------------------------------------------------------------------------------------------------------------
// Snapcaster's grants
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P5 grants: per graveyard COPY, stale slots reused, six live grants at most, cleared at end of turn")
{
    GameState s = P5Goldfish(0);
    for (int k = 0; k < 7; ++k) { s.players[0].graveyard.push_back(P5Card("Nourish", 100 + k)); }
    CHECK(AddFlashbackGrant(s, 0, 100));
    CHECK(HasFlashbackGrant(s, 0, 100));
    CHECK_FALSE(HasFlashbackGrant(s, 0, 101));   // the OTHER copy has no flashback
    CHECK_FALSE(HasFlashbackGrant(s, 1, 100));   // per controller
    for (int k = 1; k < 6; ++k) { CHECK(AddFlashbackGrant(s, 0, 100 + k)); }
    CHECK_FALSE(AddFlashbackGrant(s, 0, 106));   // six live grants
    // A granted card that left the graveyard is a new object (CR 400.7): its slot is stale and reusable.
    s.players[0].graveyard.erase(s.players[0].graveyard.begin());
    CHECK(AddFlashbackGrant(s, 0, 106));
    EraseFlashbackGrant(s, 0, 106);
    CHECK_FALSE(HasFlashbackGrant(s, 0, 106));
    ClearFlashbackGrants(s);
    for (int k = 0; k < 7; ++k) { CHECK_FALSE(HasFlashbackGrant(s, 0, 100 + k)); }
}

TEST_CASE("P5 Snapcaster: the pinned name grants an UNGRANTED copy; unpinned takes the latest arrival; no target, nothing")
{
    GameState s = P5Goldfish(0);
    s.players[0].graveyard.push_back(P5Card("Nourish", 200));
    s.players[0].graveyard.push_back(P5Card("Island", 201));
    s.players[0].graveyard.push_back(P5Card("Nourish", 202));
    s.players[0].graveyard.push_back(P5Card("Cryptic Command", 203));
    ResolveEtbGrantFlashback(s, 0, "Nourish", "Snapcaster Mage");
    CHECK(HasFlashbackGrant(s, 0, 202));
    ResolveEtbGrantFlashback(s, 0, "Nourish", "Snapcaster Mage");   // a second Snapcaster: the other copy
    CHECK(HasFlashbackGrant(s, 0, 200));
    ResolveEtbGrantFlashback(s, 0, std::string(), "Snapcaster Mage");
    CHECK(HasFlashbackGrant(s, 0, 203));
    CHECK_FALSE(HasFlashbackGrant(s, 0, 201));   // a land is not a legal target

    GameState e = P5Goldfish(0);
    e.players[0].graveyard.push_back(P5Card("Island", 210));
    ResolveEtbGrantFlashback(e, 0, std::string(), "Snapcaster Mage");
    for (int g : e.flashback_grants) { CHECK(g == 0); }   // CR 603.3d
}

// ---------------------------------------------------------------------------------------------------------------------
// The P4 gap: no default mode on any graveyard cast
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P5 no default mode on any graveyard cast: a granted Cryptic Command fans every plan; Gearhulk pins every "
          "(instant x plan) plus the decline; Snapcaster pins every instant/sorcery name")
{
    const CardDefinition& cc = P5Def("Cryptic Command");
    GameState s = P5Goldfish(6);
    P5Put(s, "Llanowar Elves", 60, 1);
    s.players[0].graveyard.push_back(P5Card("Cryptic Command", 300));
    s.players[0].graveyard.push_back(P5Card("Nourish", 301));
    REQUIRE(AddFlashbackGrant(s, 0, 300));
    s.players[0].hand.push_back(P5Card("Torrential Gearhulk", 40));
    s.players[0].hand.push_back(P5Card("Snapcaster Mage", 41));
    std::vector<ModalPlan> plans;
    ModalCtx mc;
    EnumerateModalPlans(s, cc, mc, plans);
    REQUIRE_FALSE(plans.empty());

    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true);
    std::vector<ModalPlan> gy_plans;
    int gh_decline = 0, gh_base = 0, gh_nourish = 0;
    std::vector<ModalPlan> gh_cryptic;
    std::vector<std::string> sn_pins;
    for (const Action& a : acts)
    {
        if (a.kind == Action::Kind::CastFromGraveyard && a.card_name.str() == "Cryptic Command")
        {
            CHECK_FALSE(a.modal.Empty());                          // THE validation item
            CHECK(a.gy_cast_source_id == kGyFlashbackGrantSourceId);
            CHECK(a.gy_card_number == 300);
            gy_plans.push_back(a.modal);
        }
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Torrential Gearhulk")
        {
            const std::string pin = a.tutor_target.str();
            if (pin.empty()) { ++gh_base; continue; }
            std::string name;
            ModalPlan mp;
            REQUIRE(DecodeGyRecastPin(pin, name, mp));
            if (name.empty()) { ++gh_decline; }
            else if (name == "Nourish") { CHECK(mp.Empty()); ++gh_nourish; }
            else if (name == "Cryptic Command") { CHECK_FALSE(mp.Empty()); gh_cryptic.push_back(mp); }
        }
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Snapcaster Mage")
        { sn_pins.push_back(a.tutor_target.str()); }
    }
    CHECK(gy_plans.size() == plans.size());
    for (std::size_t i = 0; i < gy_plans.size(); ++i)
    { for (std::size_t j = i + 1; j < gy_plans.size(); ++j) { CHECK_FALSE(gy_plans[i] == gy_plans[j]); } }
    CHECK(gh_base == 1);
    CHECK(gh_decline == 1);
    CHECK(gh_nourish == 1);
    CHECK(gh_cryptic.size() == plans.size());
    std::sort(sn_pins.begin(), sn_pins.end());
    CHECK(sn_pins == std::vector<std::string>{ "", "Cryptic Command", "Nourish" });
}

TEST_CASE("P5 pin: the Gearhulk recast pin round-trips every ModalPlan field; ResolveGyRecastPick reads it live")
{
    ModalPlan mp;
    mp.mask = 0x05;
    mp.tgt = { 60, 0, 7, 0, 0, 1 };
    std::string name;
    ModalPlan back;
    REQUIRE(DecodeGyRecastPin(EncodeGyRecastPin("Cryptic Command", mp), name, back));
    CHECK(name == "Cryptic Command");
    CHECK(back == mp);
    REQUIRE(DecodeGyRecastPin(EncodeGyRecastPin(std::string(), ModalPlan{}), name, back));
    CHECK(name.empty());
    CHECK(back.Empty());
    CHECK_FALSE(DecodeGyRecastPin("Nourish", name, back));

    GameState s = P5Goldfish(0);
    s.players[0].graveyard.push_back(P5Card("Nourish", 400));
    s.players[0].graveyard.push_back(P5Card("Treasure Cruise", 401));   // a sorcery: never a candidate
    s.players[0].graveyard.push_back(P5Card("Nourish", 402));
    GyRecastPick decline = ResolveGyRecastPick(s, 0, EncodeGyRecastPin(std::string(), ModalPlan{}));
    CHECK(decline.pinned);
    CHECK(decline.gy_index < 0);
    GyRecastPick named = ResolveGyRecastPick(s, 0, EncodeGyRecastPin("Nourish", ModalPlan{}));
    CHECK(named.gy_index == 2);   // the most recent copy (identical copies are one target)
    GyRecastPick gone = ResolveGyRecastPick(s, 0, EncodeGyRecastPin("Dark Ritual", ModalPlan{}));
    CHECK(gone.pinned);
    CHECK(gone.gy_index < 0);     // CR 608.2b: the target left
    GyRecastPick base = ResolveGyRecastPick(s, 0, std::string());
    CHECK_FALSE(base.pinned);
    CHECK(base.gy_index == 2);
}

// ---------------------------------------------------------------------------------------------------------------------
// Lockstep: executor == rollout
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P5 grant cast: the executor and the rollout cast the granted copy, spend the grant, and EXILE it")
{
    auto board = []
    {
        GameState s = P5Goldfish(0);
        P5Put(s, "Forest", 10, 0);   // Nourish's flashback cost is its mana cost, {G}{G}
        P5Put(s, "Forest", 11, 0);
        s.players[0].graveyard.push_back(P5Card("Nourish", 500));
        s.players[0].graveyard.push_back(P5Card("Nourish", 501));
        REQUIRE(AddFlashbackGrant(s, 0, 501));
        return s;
    };
    GameState ex = board();
    {
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        ManaPool avail = AvailableManaPool(ex);
        CastRiders r;
        r.gy_cast_source_id = kGyFlashbackGrantSourceId;
        r.gy_card_number    = 501;
        Card* gc = P5ZoneCard(ex.players[0].graveyard, 501);
        REQUIRE(gc != nullptr);
        MtgTestSeam::CastWithRidersForTest(eng, ex, *gc, avail, r);
        REQUIRE(ex.stack.size() == 1);
        CHECK(ex.stack.back().cast_with_flashback);
        P5ResolveAll(ex);
    }
    GameState ro = board();
    {
        Action a;
        a.kind              = Action::Kind::CastFromGraveyard;
        a.card_name         = P5Def("Nourish").card.m_name;
        a.hand_index        = -1;
        a.cost              = P5Def("Nourish").card.m_mana_cost;
        a.gy_cast_source_id = static_cast<std::int16_t>(kGyFlashbackGrantSourceId);
        a.gy_card_number    = 501;
        TurnSolver::Plan p;
        p.actions.push_back(a);
        TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
    }
    for (GameState* g : { &ex, &ro })
    {
        CHECK(g->players[0].life == 26);
        CHECK(P5Holds(g->exile, 501));                    // flashback: exiled on leaving the stack
        CHECK(P5Holds(g->players[0].graveyard, 500));     // the ungranted copy stays
        CHECK_FALSE(P5Holds(g->players[0].graveyard, 501));
        CHECK_FALSE(HasFlashbackGrant(*g, 0, 501));
    }
}

TEST_CASE("P5 Gearhulk: the pinned recast is a real free cast, exiled instead of the graveyard, in both worlds; the "
          "decline leaves the instant in the graveyard")
{
    for (const bool decline : { false, true })
    {
        CAPTURE(decline);
        const std::string pin = decline ? EncodeGyRecastPin(std::string(), ModalPlan{})
                                        : EncodeGyRecastPin("Nourish", ModalPlan{});
        auto board = []
        {
            GameState s = P5Goldfish(6);
            s.players[0].graveyard.push_back(P5Card("Nourish", 600));
            s.players[0].hand.push_back(P5Card("Torrential Gearhulk", 40));
            return s;
        };
        GameState ex = board();
        {
            AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
            ManaPool avail = AvailableManaPool(ex);
            MtgTestSeam::CastWithRidersForTest(eng, ex, ex.players[0].hand.front(), avail, CastRiders{}, pin);
            P5ResolveAll(ex);
        }
        GameState ro = board();
        {
            Action a;
            a.kind         = Action::Kind::CastFromHand;
            a.card_name    = P5Def("Torrential Gearhulk").card.m_name;
            a.hand_index   = 0;
            a.cost         = P5Def("Torrential Gearhulk").card.m_mana_cost;
            a.tutor_target = pin;
            TurnSolver::Plan p;
            p.actions.push_back(a);
            TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
        }
        for (GameState* g : { &ex, &ro })
        {
            CHECK(g->players[0].life == (decline ? 20 : 26));
            CHECK(P5Holds(g->exile, 600) == !decline);
            CHECK(P5Holds(g->players[0].graveyard, 600) == decline);
            CHECK(g->spells_cast_this_turn == (decline ? 1 : 2));   // the recast is a cast
        }
        CHECK(ex.battlefield.size() == ro.battlefield.size());
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Delve
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P5 delve helpers: name classes ranked lands first; picks are the distinct multisets; generic-only bound")
{
    GameState s = P5Goldfish(0);
    s.players[0].graveyard.push_back(P5Card("Nourish", 700));
    s.players[0].graveyard.push_back(P5Card("Island", 701));
    s.players[0].graveyard.push_back(P5Card("Island", 702));
    const std::vector<DelveClass> cls = DelveClasses(s, 0);
    REQUIRE(cls.size() == 2);
    CHECK(cls[0].name == "Island");
    CHECK(cls[0].count == 2);
    CHECK(cls[1].name == "Nourish");
    std::vector<std::vector<int>> picks;
    CHECK(DelvePicks(cls, 1, picks));
    CHECK(picks.size() == 2);
    CHECK(picks[0] == std::vector<int>{ 1, 0 });   // pick 0 exiles the land
    CHECK(DelvePicks(cls, 2, picks));
    CHECK(picks.size() == 2);                      // {I,I}, {I,N}
    CHECK(DelvePicks(cls, 3, picks));
    CHECK(picks.size() == 1);
    CHECK(DelvePicks(cls, 4, picks));
    CHECK(picks.empty());
    ManaCost tc = P5Def("Treasure Cruise").card.m_mana_cost;
    CHECK(DelveMaxFor(tc, cls) == 3);              // bounded by the graveyard
    CHECK(DelveReducedCost(tc, 3).generic == 4);
    CHECK(DelveReducedCost(tc, 3).blue == 1);      // the {U} is never delved
    CHECK(DelveClasses(s, 0, /*exclude_number=*/700).size() == 1);
}

TEST_CASE("P5 delve: CollectActions offers every count x pick with its reduced bill; executor == rollout on the exile")
{
    GameState s = P5Goldfish(8);
    s.players[0].graveyard.push_back(P5Card("Nourish", 700));
    s.players[0].graveyard.push_back(P5Card("Island", 701));
    s.players[0].graveyard.push_back(P5Card("Island", 702));
    s.players[0].hand.push_back(P5Card("Treasure Cruise", 40));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true);
    int base = 0, delved = 0;
    for (const Action& a : acts)
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Treasure Cruise") { continue; }
        if (a.delve_count < 0) { ++base; CHECK(a.cost.generic == 7); continue; }
        ++delved;
        CHECK(a.delve_pick >= 0);
        CHECK(a.cost.generic == 7 - a.delve_count);
    }
    CHECK(base == 1);
    CHECK(delved == 5);   // k=1: 2 picks, k=2: 2, k=3: 1

    auto board = []
    {
        GameState b = P5Goldfish(5);
        b.players[0].graveyard.push_back(P5Card("Nourish", 700));
        b.players[0].graveyard.push_back(P5Card("Island", 701));
        b.players[0].graveyard.push_back(P5Card("Island", 702));
        b.players[0].hand.push_back(P5Card("Treasure Cruise", 40));
        return b;
    };
    GameState ex = board();
    {
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        ManaPool avail = AvailableManaPool(ex);
        CastRiders r;
        r.delve_count = 3;
        r.delve_pick  = 0;
        MtgTestSeam::CastWithRidersForTest(eng, ex, ex.players[0].hand.front(), avail, r);
        P5ResolveAll(ex);
    }
    GameState ro = board();
    {
        Action a;
        a.kind        = Action::Kind::CastFromHand;
        a.card_name   = P5Def("Treasure Cruise").card.m_name;
        a.hand_index  = 0;
        a.cost        = DelveReducedCost(P5Def("Treasure Cruise").card.m_mana_cost, 3);
        a.delve_count = 3;
        a.delve_pick  = 0;
        TurnSolver::Plan p;
        p.actions.push_back(a);
        TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
    }
    for (GameState* g : { &ex, &ro })
    {
        CHECK(P5Holds(g->exile, 700));
        CHECK(P5Holds(g->exile, 701));
        CHECK(P5Holds(g->exile, 702));
        CHECK(P5Holds(g->players[0].graveyard, 40));   // the Cruise itself, after resolving
        CHECK(g->players[0].hand.size() == 3);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Commit // Memory
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P5 aftermath: Memory is offered from the graveyard only (its own cost and timing); the PHYSICAL card is "
          "exiled and both zones are wheeled")
{
    GameState s = P5Goldfish(6);
    s.players[0].graveyard.push_back(P5Card("Commit // Memory", 800));
    s.players[0].graveyard.push_back(P5Card("Nourish", 801));
    s.players[0].hand.push_back(P5Card("Island", 802));
    bool offered = false;
    for (const GyCastOption& o : GyCastOptionsNow(s, 0))
    {
        if (o.source_id != kGyAftermathSourceId) { continue; }
        offered = true;
        CHECK(o.card->m_number == 800);
        CHECK(o.def->card.m_name.str() == "Memory");
    }
    CHECK(offered);
    int gy_actions = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    {
        if (a.kind == Action::Kind::CastFromGraveyard && a.gy_cast_source_id == kGyAftermathSourceId) { ++gy_actions; }
    }
    CHECK(gy_actions == 1);

    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    ManaPool avail = AvailableManaPool(s);
    CastRiders r;
    r.gy_cast_source_id = kGyAftermathSourceId;
    r.gy_card_number    = 800;
    Card* gc = P5ZoneCard(s.players[0].graveyard, 800);
    REQUIRE(gc != nullptr);
    const std::size_t lib_before = s.players[0].library.size();
    MtgTestSeam::CastWithRidersForTest(eng, s, *gc, avail, r);
    REQUIRE(s.stack.size() == 1);
    P5ResolveAll(s);
    CHECK(P5Holds(s.exile, 800));
    CHECK(P5CountName(s.exile, "Commit // Memory") == 1);
    CHECK(P5CountName(s.exile, "Memory") == 0);
    CHECK(s.players[0].graveyard.empty());               // shuffled in (Memory itself went to exile)
    CHECK(s.players[0].hand.size() == 7);
    CHECK(s.players[0].library.size() == lib_before + 2 - 7);   // + Nourish + the hand Island, - seven
}

TEST_CASE("P5 Commit: a FIXED-depth tuck (second from the top) that may target our own permanent")
{
    GameState s = P5Goldfish(4);
    P5Put(s, "Sol Ring", 70, 0);
    s.players[0].hand.push_back(P5Card("Commit // Memory", 41));
    bool own_target = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Commit // Memory" && a.enchant_target == 70)
        { own_target = true; CHECK(a.chosen_x == 0); }
    }
    CHECK(own_target);

    Action a;
    a.kind           = Action::Kind::CastFromHand;
    a.card_name      = P5Def("Commit // Memory").card.m_name;
    a.hand_index     = 0;
    a.cost           = P5Def("Commit // Memory").card.m_mana_cost;
    a.enchant_target = 70;
    TurnSolver::Plan p;
    p.actions.push_back(a);
    TurnSolver::ApplyPlan(s, p, /*is_pre_combat=*/true);
    REQUIRE(s.players[0].library.size() >= 2);
    CHECK(s.players[0].library[1].m_number == 70);
    CHECK(s.players[0].library[1].m_name.str() == "Sol Ring");
    CHECK(P5Holds(s.players[0].graveyard, 41));   // Commit resolved to the graveyard: Memory is now castable
}

TEST_CASE("P5 wheel: each player with a library shuffles hand + graveyard in; the other player draws here")
{
    GameState s = P5Goldfish(0);
    s.players[0].hand.push_back(P5Card("Nourish", 900));
    s.players[0].graveyard.push_back(P5Card("Nourish", 901));
    s.players[1].graveyard.push_back(P5Card("Nourish", 902));
    const std::size_t lib0 = s.players[0].library.size();
    PerformWheelEachPlayer(s, 0, 7, "Memory");
    CHECK(s.players[0].hand.empty());                     // our seven are the spell's own draw
    CHECK(s.players[0].graveyard.empty());
    CHECK(s.players[0].library.size() == lib0 + 2);
    CHECK(s.players[1].graveyard.size() == 1);            // no dealt opponent library: inert placeholders
}
