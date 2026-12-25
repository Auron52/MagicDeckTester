// Unit cover for the defects found by the USER-order audit (docs/design/dragonstorm-user-cast-order.md,
// "Found, not fixed" -> fixed in the 2026-10-10 follow-up round). One TEST_CASE group per lever.
#include "ai/LinePayProbe.h"   // linepay::LiveForce: the retired rung, pinned with the line payer off
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void EnsureCardsFu()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefFu(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

void PutFu(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = DefFu(name).card;
    p.card.m_number    = number;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
}

Card CardFu(const std::string& name, int number)
{
    Card c     = DefFu(name).card;
    c.m_number = number;
    return c;
}

const DragonstormProvider& DsProvFu()
{
    static const DragonstormProvider p;
    return p;
}

// One lever forced for this thread, restored on scope exit.
struct ArmFu
{
    heurarm::Slot slot;
    ArmFu(heurarm::Slot s, bool on) : slot(s) { heurarm::t_arm[s] = on ? 1 : 0; }
    ~ArmFu() { heurarm::t_arm[slot] = -1; }
};

GameState BoardFu(const std::vector<std::string>& lands, const std::vector<std::string>& hand, int turn = 5)
{
    EnsureCardsFu();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.m_provider = &DsProvFu();
    int num = 300;
    for (const std::string& l : lands) { PutFu(s, l, num++); }
    num = 10;
    for (const std::string& n : hand) { s.players[0].hand.push_back(CardFu(n, num++)); }
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(CardFu("Mountain", 900 + k)); }
    return s;
}

bool CastsBoth(const TurnSolver::Plan& p, const std::string& a, const std::string& b)
{
    bool ha = false, hb = false;
    for (const Action& x : p.actions)
    {
        if (x.kind != Action::Kind::CastFromHand) { continue; }
        if (x.card_name.str() == a) { ha = true; }
        if (x.card_name.str() == b) { hb = true; }
    }
    return ha && hb;
}

}   // namespace

TEST_CASE("Ritual float colour: Irencrag's seven red cannot pay Karrthus's {B}{G} (MTG_RITUAL_FLOAT_COLOR_EXACT)")
{
    // Four Mountains + one City of Brass: Irencrag Feat (4) leaves one land and floats seven RED. Karrthus
    // {4}{B}{R}{G} needs a black AND a green pip; only the City makes either -> no order pays it. The wild
    // credit admitted the pair.
    const GameState s = BoardFu({ "Mountain", "Mountain", "Mountain", "Mountain", "City of Brass" },
                                { "Irencrag Feat", "Karrthus, Tyrant of Jund" });
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::RITUAL_FLOAT_COLOR_EXACT, on);
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
        bool any = false;
        for (const TurnSolver::Plan& p : plans) { if (CastsBoth(p, "Irencrag Feat", "Karrthus, Tyrant of Jund")) { any = true; } }
        CHECK(any == !on);
    }
    // With a SECOND City of Brass the same pair IS payable, lever on (the Mountains pay Irencrag, the float
    // pays Karrthus's red and generic, the two Cities its {B}{G}).
    const GameState s2 = BoardFu({ "Mountain", "Mountain", "Mountain", "Mountain", "City of Brass", "City of Brass" },
                                 { "Irencrag Feat", "Karrthus, Tyrant of Jund" });
    ArmFu arm(heurarm::RITUAL_FLOAT_COLOR_EXACT, true);
    bool any2 = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s2, true))
    { if (CastsBoth(p, "Irencrag Feat", "Karrthus, Tyrant of Jund")) { any2 = true; } }
    CHECK(any2);
}

namespace
{
Action CastFu(const GameState& s, const std::string& name, int splice = 0)
{
    const CardDefinition& d = DefFu(name);
    Action a;
    a.kind         = Action::Kind::CastFromHand;
    a.card_name    = name;
    a.def          = &d;
    a.splice_count = splice;
    a.cost         = EffectiveSpellCost(d, s, splice + 1);
    a.card_mv      = d.card.m_mana_cost.ManaValue();
    if (IsManaRitual(d)) { a.ritual_float = RitualFloatAmount(s, d, 0, splice + 1); }
    a.max_casts_after = d.params.max_casts_after;
    return a;
}

std::vector<std::string> CastNamesFu(const std::vector<Action>& acts)
{
    std::vector<std::string> v;
    for (const Action& a : acts) { if (a.kind == Action::Kind::CastFromHand) { v.push_back(a.card_name.str()); } }
    return v;
}
}   // namespace

TEST_CASE("Breakpoint leftovers: the interrupted list's casts join the continuation in the USER order (MTG_DRAGONSTORM_BP_LEFTOVERS)")
{
    EnsureCardsFu();
    ArmFu user(heurarm::DRAGONSTORM_USER_ORDER, true);
    ArmFu lo(heurarm::DRAGONSTORM_BP_LEFTOVERS, true);
    CHECK(DsProvFu().MergesBreakpointLeftovers(DefFu("Apex of Power")));
    CHECK_FALSE(DsProvFu().MergesBreakpointLeftovers(DefFu("Seething Song")));
    {
        // After Apex: 14 mana. The continuation casts Rite of Flame then Dragonstorm (9); the pre-Apex plan
        // still holds Scourge of Valkas (5). Together: Rite, Scourge, Dragonstorm -- the Dragon BEFORE the
        // storm (it pings for every storm Dragon and adds one to the count), and everything pays.
        const GameState s = BoardFu(std::vector<std::string>(14, "Mountain"),
                                    { "Rite of Flame", "Dragonstorm", "Scourge of Valkas" }, 6);
        std::vector<Action> cont = { CastFu(s, "Rite of Flame"), CastFu(s, "Dragonstorm") };
        bool searched = false;
        CHECK(MergeBreakpointLeftovers(s, cont, searched, { CastFu(s, "Scourge of Valkas") }));
        CHECK(searched);
        CHECK(CastNamesFu(cont) == std::vector<std::string>{ "Rite of Flame", "Scourge of Valkas", "Dragonstorm" });
    }
    {
        // Only 9 mana: the Scourge in front would leave Dragonstorm unpaid -> the leftover is CARRIED behind
        // the continuation's own casts (a later Apex in it would take it up again; with none it is cast
        // after, as before -- the nearest order that pays).
        const GameState s = BoardFu(std::vector<std::string>(9, "Mountain"),
                                    { "Dragonstorm", "Scourge of Valkas" }, 6);
        std::vector<Action> cont = { CastFu(s, "Dragonstorm") };
        bool searched = false;
        CHECK(MergeBreakpointLeftovers(s, cont, searched, { CastFu(s, "Scourge of Valkas") }));
        CHECK(searched);
        CHECK(CastNamesFu(cont) == std::vector<std::string>{ "Dragonstorm", "Scourge of Valkas" });
    }
    {
        // A leftover the continuation already casts is not added twice; none -> false (nothing to stop).
        const GameState s = BoardFu(std::vector<std::string>(14, "Mountain"), { "Dragonstorm", "Scourge of Valkas" }, 6);
        std::vector<Action> cont = { CastFu(s, "Scourge of Valkas"), CastFu(s, "Dragonstorm") };
        bool searched = false;
        CHECK(MergeBreakpointLeftovers(s, cont, searched, { CastFu(s, "Scourge of Valkas") }));
        CHECK(CastNamesFu(cont) == std::vector<std::string>{ "Scourge of Valkas", "Dragonstorm" });
        CHECK_FALSE(MergeBreakpointLeftovers(s, cont, searched, {}));
    }
    {
        // Irencrag left over from the pre-Apex plan, Utvara Hellkite the continuation: Irencrag goes in
        // front of the lone Dragon closer instead of after it (s1191413 T3: Irencrag cast LAST, wasted).
        const GameState s = BoardFu(std::vector<std::string>(13, "Mountain"),
                                    { "Utvara Hellkite", "Irencrag Feat" }, 3);
        std::vector<Action> cont = { CastFu(s, "Utvara Hellkite") };
        bool searched = false;
        CHECK(MergeBreakpointLeftovers(s, cont, searched, { CastFu(s, "Irencrag Feat") }));
        CHECK(CastNamesFu(cont) == std::vector<std::string>{ "Irencrag Feat", "Utvara Hellkite" });
    }
    ArmFu off(heurarm::DRAGONSTORM_BP_LEFTOVERS, false);
    CHECK_FALSE(DsProvFu().MergesBreakpointLeftovers(DefFu("Apex of Power")));
}

TEST_CASE("Exact walk: a creature-only source's mana is {C} for a noncreature cast (MTG_EXACT_WALK_CCO)")
{
    // Unclaimed Territory makes coloured mana for creature spells only -- {C} otherwise. Rite of Flame's
    // {R} off a lone Territory is not payable; Scourge of Valkas's {R}{R}{R} off five Territories is.
    const GameState s1 = BoardFu({ "Unclaimed Territory" }, { "Rite of Flame" });
    const std::vector<Action> rite = { CastFu(s1, "Rite of Flame") };
    const GameState s5 = BoardFu(std::vector<std::string>(5, "Unclaimed Territory"), { "Scourge of Valkas" });
    const std::vector<Action> scourge = { CastFu(s5, "Scourge of Valkas") };
    {
        ArmFu arm(heurarm::EXACT_WALK_CCO, true);
        CHECK(ExactOrderFirstUnpayable(s1, rite, { 0 }) == 0);
        CHECK(ExactOrderFirstUnpayable(s5, scourge, { 0 }) == -1);
    }
    {
        ArmFu arm(heurarm::EXACT_WALK_CCO, false);
        CHECK(ExactOrderFirstUnpayable(s1, rite, { 0 }) == -1);   // the historical wild booking
    }
}

TEST_CASE("Rituals-for-payoff guard: an Apex line keeps its rituals, a restrictor still has to earn its place (MTG_RITUAL_GUARD_APEX)")
{
    // Eight Mountains, hand Rite of Flame, Seething Song, Apex of Power (+ Irencrag Feat): Rite + Seething +
    // Apex costs 14 against 8 + 7 floated -- one to spare, so the guard called Rite "surplus" and rejected
    // the chain, and the accel-prefix collapse never offers the Rite-less {Seething, Apex}: no Apex line was
    // left at all (s7600011 T6). Apex's value is its exile, paid by the mana after it, so the rituals stay.
    // Irencrag is a cast restrictor and still has to be needed: {.., Irencrag, Apex} stays refused.
    const GameState s = BoardFu(std::vector<std::string>(8, "Mountain"),
                                { "Rite of Flame", "Seething Song", "Apex of Power", "Irencrag Feat" }, 6);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::RITUAL_GUARD_APEX, on);
        const TurnSolver::Plan plan = TurnSolver::Solve(s, /*is_pre_combat=*/true,
            TurnSolver::GreedyPermit(TurnSolver::GreedySite::HorizonLeaf, 0));
        bool apex = false, iren = false;
        for (const Action& a : plan.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() == "Apex of Power") { apex = true; }
            if (a.card_name.str() == "Irencrag Feat") { iren = true; }
        }
        CHECK(apex == on);
        CHECK_FALSE(iren);
    }
}

namespace
{
const GenericProvider& GenProvFu()
{
    static const GenericProvider p;
    return p;
}

std::vector<std::string> OrderNamesFu(const std::vector<Action>& acts, const std::vector<int>& order)
{
    std::vector<std::string> v;
    for (int i : order) { v.push_back(acts[static_cast<std::size_t>(i)].card_name.str()); }
    return v;
}
}   // namespace

TEST_CASE("Dragonstorm: Ruby-first ritual line fails while a ritual-funded Ruby order pays")
{
    GameState s = BoardFu({ "Sandstone Needle", "Unclaimed Territory" },
                          { "Ruby Medallion", "Rite of Flame", "Pyretic Ritual",
                            "Seething Song", "Dragonlord Kolaghan" }, 3);
    const std::vector<Action> acts = { CastFu(s, "Ruby Medallion"), CastFu(s, "Rite of Flame"),
                                       CastFu(s, "Pyretic Ritual"), CastFu(s, "Seething Song"),
                                       CastFu(s, "Dragonlord Kolaghan") };
    const std::vector<int> ruby_first = { 0, 1, 2, 3, 4 };
    const std::vector<int> funded = { 2, 1, 0, 3, 4 };
    CHECK_FALSE(TurnSolver::OrderPrepaysWholeTurn(s, acts, ruby_first));
    CHECK_FALSE(TurnSolver::OrderPaysSequentially(s, acts, ruby_first));
    CHECK(TurnSolver::OrderPaysSequentially(s, acts, funded));
    std::vector<int> arranged = ruby_first;
    DsProvFu().ArrangeCastOrder(s, acts, arranged);
    CHECK(TurnSolver::OrderPaysSequentially(s, acts, arranged));
}

TEST_CASE("Dragonstorm: hand Apex mana admits a second visible Apex in one line")
{
    GameState s = BoardFu({ "Dwarven Hold" },
                          { "Apex of Power", "Pyretic Ritual", "Apex of Power",
                            "Rite of Flame", "Seething Song", "Seething Song" }, 4);
    s.battlefield[0].storage_counters = 2;
    PutFu(s, "Lotus Bloom", 320);
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int apex = 0, rite = 0, pyretic = 0, song = 0;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            apex += a.card_name.str() == "Apex of Power";
            rite += a.card_name.str() == "Rite of Flame";
            pyretic += a.card_name.str() == "Pyretic Ritual";
            song += a.card_name.str() == "Seething Song";
        }
        if (apex == 2 && rite == 1 && pyretic == 1 && song == 2) { found = true; break; }
    }
    CHECK(found);
}

TEST_CASE("Payable order, every deck: the exact walk keeps a cast cap and a later cast's colour (MTG_PAYABLE_ORDER_EXACT)")
{
    // (a) hinata d0 gi1427's shape, on a provider that does NOT opt into ExactOrderWalk. Four Mountains,
    // given "Lathliss, Irencrag Feat, Pyretic Ritual" (Lathliss unpayable first). The plain walk ignores
    // Irencrag's "only one more spell" and takes the nearest order it can pay, "Irencrag, Pyretic,
    // Lathliss" -- whose Lathliss is the SECOND spell after Irencrag. The exact walk takes "Pyretic,
    // Irencrag, Lathliss": 4 -> 5 -> 8 red, Lathliss the one permitted cast.
    GameState s = BoardFu(std::vector<std::string>(4, "Mountain"),
                          { "Lathliss, Dragon Queen", "Irencrag Feat", "Pyretic Ritual" });
    s.m_provider = &GenProvFu();
    const std::vector<Action> acts = { CastFu(s, "Lathliss, Dragon Queen"), CastFu(s, "Irencrag Feat"),
                                       CastFu(s, "Pyretic Ritual") };
    // (b) gi1680's shape: Island + City of Brass, "Sol Ring, Gamble". It pays as given (the Island pays
    // Sol Ring's {1}, the City Gamble's {R}); the plain walk spent the City's wild unit on the {1}, read
    // the order as unpayable and swapped Gamble in front of the Sol Ring.
    GameState s2 = BoardFu({ "Island", "City of Brass" }, { "Sol Ring", "Gamble" });
    s2.m_provider = &GenProvFu();
    Action ring = CastFu(s2, "Sol Ring");
    ring.rock_mana.colorless = 2;   // the same-turn rock credit the enumeration stamps
    const std::vector<Action> acts2 = { ring, CastFu(s2, "Gamble") };
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::PAYABLE_ORDER_EXACT, on);
        std::vector<int> order = { 0, 1, 2 };
        ApplyPayableCastOrder(s, acts, order);
        if (on)
        { CHECK(OrderNamesFu(acts, order) == std::vector<std::string>{ "Pyretic Ritual", "Irencrag Feat", "Lathliss, Dragon Queen" }); }
        else
        { CHECK(OrderNamesFu(acts, order) == std::vector<std::string>{ "Irencrag Feat", "Pyretic Ritual", "Lathliss, Dragon Queen" }); }
        std::vector<int> order2 = { 0, 1 };
        ApplyPayableCastOrder(s2, acts2, order2);
        if (on) { CHECK(OrderNamesFu(acts2, order2) == std::vector<std::string>{ "Sol Ring", "Gamble" }); }
        else    { CHECK(OrderNamesFu(acts2, order2) == std::vector<std::string>{ "Gamble", "Sol Ring" }); }
    }
}

TEST_CASE("Payable order: a live Hinata discount keeps the order as given (MTG_PAYABLE_ORDER_DYNAMIC_DECLINE)")
{
    // Hinata, Dawn-Crowned in play, Island + Mountain, two opponent permanents: Magma Opus ({6}{U}{R}, up to
    // six targets among permanents and players) is stamped at {U}{R}. Given "Magma Opus, Rite of Flame" the
    // Rite's {R} is unpaid; "Rite, Opus" would pay. That walk prices the Opus at a board the line changes,
    // so -- as LadderProjectable already does -- the order is kept. Lever off: walked and permuted.
    GameState s = BoardFu({ "Island", "Mountain" }, { "Magma Opus", "Rite of Flame" });
    s.m_provider = &GenProvFu();
    PutFu(s, "Hinata, Dawn-Crowned", 400);
    for (int k = 0; k < 2; ++k)
    {
        Permanent p;
        p.card             = DefFu("Mountain").card;
        p.card.m_number    = 500 + k;
        p.controller_index = 1;
        p.owner_index      = 1;
        s.battlefield.push_back(p);
    }
    const std::vector<Action> acts = { CastFu(s, "Magma Opus"), CastFu(s, "Rite of Flame") };
    REQUIRE(HinataGenericDiscount(DefFu("Magma Opus"), s, 0) == 6);
    REQUIRE(acts[0].cost.ManaValue() == 2);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::PAYABLE_ORDER_DYNAMIC_DECLINE, on);
        std::vector<int> order = { 0, 1 };
        ApplyPayableCastOrder(s, acts, order);
        if (on) { CHECK(OrderNamesFu(acts, order) == std::vector<std::string>{ "Magma Opus", "Rite of Flame" }); }
        else    { CHECK(OrderNamesFu(acts, order) == std::vector<std::string>{ "Rite of Flame", "Magma Opus" }); }
    }
}

TEST_CASE("Irencrag needs a closer after it: subset and post-Apex leftovers (MTG_DRAGONSTORM_IRENCRAG_CLOSER)")
{
    ArmFu user(heurarm::DRAGONSTORM_USER_ORDER, true);
    ArmFu lo(heurarm::DRAGONSTORM_BP_LEFTOVERS, true);
    const GameState s = BoardFu(std::vector<std::string>(8, "Mountain"),
                                { "Seething Song", "Apex of Power", "Irencrag Feat", "Scourge of Valkas" }, 6);
    const std::vector<Action> cands = { CastFu(s, "Seething Song"), CastFu(s, "Apex of Power"),
                                        CastFu(s, "Irencrag Feat"), CastFu(s, "Scourge of Valkas") };
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::DRAGONSTORM_IRENCRAG_CLOSER, on);
        // SUBSET. {Seething, Irencrag}: nothing can spend Irencrag's seven red -> refused. With an Apex the
        // exile may bring the closer (s8500074 T6 found two Scourges there) -> admitted; with a Dragon, admitted.
        CHECK(DsProvFu().OrderedSubsetRealisable(s, cands, { 0, 2 }) == !on);
        CHECK(DsProvFu().OrderedSubsetRealisable(s, cands, { 0, 1, 2 }));
        CHECK(DsProvFu().OrderedSubsetRealisable(s, cands, { 0, 1, 2, 3 }));
        CHECK(DsProvFu().OrderedSubsetRealisable(s, cands, { 0, 1 }));   // no restrictor: untouched
        // POST-APEX MERGE. An empty continuation + the leftover Irencrag: not cast (s7000035 T5) ...
        {
            std::vector<Action> cont;
            bool searched = false;
            CHECK(MergeBreakpointLeftovers(s, cont, searched, { CastFu(s, "Irencrag Feat") }));
            CHECK(CastNamesFu(cont) == (on ? std::vector<std::string>{}
                                           : std::vector<std::string>{ "Irencrag Feat" }));
        }
        // ... but a continuation Dragon is its closer, and a continuation Apex may bring one: kept.
        {
            std::vector<Action> cont = { CastFu(s, "Scourge of Valkas") };
            bool searched = false;
            CHECK(MergeBreakpointLeftovers(s, cont, searched, { CastFu(s, "Irencrag Feat") }));
            CHECK(CastNamesFu(cont) == std::vector<std::string>{ "Irencrag Feat", "Scourge of Valkas" });
        }
        {
            std::vector<Action> cont = { CastFu(s, "Apex of Power") };
            bool searched = false;
            CHECK(MergeBreakpointLeftovers(s, cont, searched, { CastFu(s, "Irencrag Feat") }));
            CHECK(CastNamesFu(cont) == std::vector<std::string>{ "Apex of Power", "Irencrag Feat" });
        }
    }
}

namespace
{
// Scourge of Valkas (4/4, "{R}: +1/+0") attacking with two Mountains up and one BANKED land: a Sandstone
// Needle with two depletion counters or a Mercadian Bazaar with three storage counters.
GameState PumpBoardFu(const std::string& banked, int opp_life)
{
    GameState s = BoardFu({ "Mountain", "Mountain", banked }, {}, 6);
    Permanent& b = s.battlefield.back();
    if (banked == "Sandstone Needle") { PutDepletionCounters(s, b, 2); }
    else                              { b.storage_counters = 3; }
    PutFu(s, "Scourge of Valkas", 400);
    s.players[1].life = opp_life;
    return s;
}

const Permanent& PermFu(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return p; } }
    FAIL("not on the battlefield: " << name);
    return s.battlefield.front();
}

Permanent& PermFuMut(GameState& s, const std::string& name)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return p; } }
    FAIL("not on the battlefield: " << name);
    return s.battlefield.front();
}

int DepletionFu(const Permanent& p)
{
    int n = 0;
    for (const Counter& c : p.counters) { if (c.type == Counter::Type::Depletion) { n += c.count; } }
    return n;
}
}   // namespace

TEST_CASE("Combat pump keeps a depletion / storage land's mana unless the pump is lethal (MTG_FB_HOLD_BANKED)")
{
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::FB_HOLD_BANKED, on);
        {
            // Not lethal (20 life): the Mountains pump twice (4 + 2); the Needle's two counters stay unless off.
            GameState s = PumpBoardFu("Sandstone Needle", 20);
            RolloutSimulateCombat(s);
            CHECK(s.players[1].life == (on ? 14 : 12));
            CHECK(DepletionFu(PermFu(s, "Sandstone Needle")) == (on ? 2 : 1));
        }
        {
            // Lethal only WITH the Needle (8 life = 4 + 2 Mountains + 2 Needle): it is spent on both arms.
            GameState s = PumpBoardFu("Sandstone Needle", 8);
            RolloutSimulateCombat(s);
            CHECK(s.players[1].life <= 0);
        }
        {
            // The Bazaar's three banked counters, the same rule.
            GameState s = PumpBoardFu("Mercadian Bazaar", 20);
            RolloutSimulateCombat(s);
            CHECK(s.players[1].life == (on ? 14 : 11));
            CHECK(PermFu(s, "Mercadian Bazaar").storage_counters == (on ? 3 : 0));
        }
    }
}

TEST_CASE("Payoff prune: a ritual that funds Ruby Medallion is not burnt for nothing (MTG_PAYOFF_PRUNE_REDUCER_SINK)")
{
    // dragonstorm ab5 d3 gi 289's T1: one Mountain, Dragonstorm in hand. Rite of Flame -> Ruby Medallion (and
    // the storm on T3) was deleted by the payoff prune -- a ritual with no Dragon / Dragonstorm / Apex.
    const GameState s = BoardFu({ "Mountain" },
                                { "Rite of Flame", "Ruby Medallion", "Dragonstorm", "Pyretic Ritual", "Seething Song" }, 1);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::PAYOFF_PRUNE_REDUCER_SINK, on);
        bool rite_medallion = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
        {
            int casts = 0;
            for (const Action& x : p.actions) { if (x.kind == Action::Kind::CastFromHand) { ++casts; } }
            if (casts == 2 && CastsBoth(p, "Rite of Flame", "Ruby Medallion")) { rite_medallion = true; }
        }
        CHECK(rite_medallion == on);
    }
}

TEST_CASE("Combat pump spends the banked mana when only that buys a next-turn kill (MTG_FB_HOLD_BANKED_NEXT_TURN)")
{
    // Full pump now 8 (Scourge 4 + two Mountains + the Needle's {R}{R}), held pump 6. Next turn the
    // projection draws (the library is Mountains) and makes the land drop: a third Mountain, so 9 with the Needle.
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::FB_HOLD_BANKED_NEXT_TURN, on);
        {
            // 16 life: spent now -> 8, and next turn's 9 kills; held -> 10, and next turn's 9 does not
            // (dragonstorm ab5 d3 gi 60's race). The Needle is spent only with the lever.
            GameState s = PumpBoardFu("Sandstone Needle", 16);
            RolloutSimulateCombat(s);
            CHECK(s.players[1].life == (on ? 8 : 10));
            CHECK(DepletionFu(PermFu(s, "Sandstone Needle")) == (on ? 1 : 2));
        }
        {
            // 14 life: next turn kills from either world (6 or 8 left, 9 damage) -> the bank is kept on both arms.
            GameState s = PumpBoardFu("Sandstone Needle", 14);
            RolloutSimulateCombat(s);
            CHECK(s.players[1].life == 8);
            CHECK(DepletionFu(PermFu(s, "Sandstone Needle")) == 2);
        }
        {
            // 20 life: no next-turn kill in either world -> held on both arms (the MTG_FB_HOLD_BANKED case).
            GameState s = PumpBoardFu("Sandstone Needle", 20);
            RolloutSimulateCombat(s);
            CHECK(s.players[1].life == 14);
        }
        {
            // The Needle's LAST counter, 16 life: spending it sacrifices the Needle, so next turn swings for
            // 7 into 8 -- no kill; held, next turn's 9 does not kill 10 either -> held on both arms. (Without
            // the depletion sweep in the projection the sacked Needle paid again next turn and read lethal.)
            GameState s = PumpBoardFu("Sandstone Needle", 16);
            for (Permanent& p : s.battlefield)
            { for (Counter& c : p.counters) { if (c.type == Counter::Type::Depletion) { c.count = 1; } } }
            RolloutSimulateCombat(s);
            CHECK(s.players[1].life == 10);
            CHECK(DepletionFu(PermFu(s, "Sandstone Needle")) == 1);
        }
    }
}

TEST_CASE("Searched banked hold: the pin takes the other side of the verdict (MTG_FB_HOLD_SEARCHED)")
{
    // dragonstorm overnight d3 s7007 gi466 T5: the verdict held both Needles (a non-lethal pump, no
    // next-turn kill in the projection), and the T6 kill (Scourge #2's ETB pings) needed them spent.
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::FB_HOLD_SEARCHED, on);
        {
            // 20 life, the verdict holds (MTG_FB_HOLD_BANKED's case): the pinned other side spends the
            // Needle (4 + 2 Mountains + {R}{R}) -- with the lever only. The pin is consumed either way.
            GameState s = PumpBoardFu("Sandstone Needle", 20);
            s.scripted_fb_hold = 1;
            RolloutSimulateCombat(s);
            CHECK(s.players[1].life == (on ? 12 : 14));
            CHECK(DepletionFu(PermFu(s, "Sandstone Needle")) == (on ? 1 : 2));
            CHECK(s.scripted_fb_hold == -1);
        }
        {
            // Rank 0 is the verdict itself.
            GameState s = PumpBoardFu("Sandstone Needle", 20);
            s.scripted_fb_hold = 0;
            RolloutSimulateCombat(s);
            CHECK(s.players[1].life == 14);
        }
        {
            // 16 life, the verdict SPENDS (only spending kills next turn, MTG_FB_HOLD_BANKED_NEXT_TURN): the
            // other side would hold -- but it can at best tie the next-turn kill, so the flip is DOMINATED
            // and reads as the verdict (MTG_FB_HOLD_FLIP_DOMINANCE); without the dominance it holds.
            for (const bool dom : { true, false })
            {
                CAPTURE(dom);
                ArmFu adom(heurarm::FB_HOLD_FLIP_DOMINANCE, dom);
                GameState s = PumpBoardFu("Sandstone Needle", 16);
                s.scripted_fb_hold = 1;
                RolloutSimulateCombat(s);
                CHECK(s.players[1].life == ((on && !dom) ? 10 : 8));
                CHECK(s.scripted_fb_hold == -1);
            }
        }
        {
            // 14 life, the verdict HOLDS because both worlds kill next turn: the flip (spend) only ties, so it
            // is dominated as well; without the dominance it spends.
            for (const bool dom : { true, false })
            {
                CAPTURE(dom);
                ArmFu adom(heurarm::FB_HOLD_FLIP_DOMINANCE, dom);
                GameState s = PumpBoardFu("Sandstone Needle", 14);
                s.scripted_fb_hold = 1;
                RolloutSimulateCombat(s);
                CHECK(s.players[1].life == ((on && !dom) ? 6 : 8));
            }
        }
        {
            // Uncontested -- lethal with the Needle (8 life): holding is dominated, the pin is ignored.
            GameState s = PumpBoardFu("Sandstone Needle", 8);
            s.scripted_fb_hold = 1;
            RolloutSimulateCombat(s);
            CHECK(s.players[1].life <= 0);
        }
        {
            // The axis: a pre-combat list on the pump board carries the other-side variant, with the lever only.
            GameState s = PumpBoardFu("Sandstone Needle", 20);
            s.players[0].hand.push_back(CardFu("Lotus Bloom", 50));   // a non-empty list: suspend / pass
            int variants = 0;
            for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
            { if (p.fb_hold_choice == 1) { ++variants; } }
            CHECK((variants > 0) == on);
            // MTG_FB_HOLD_PLAN_REACH: no variant for a plan that brings no attacker AND pump reaching it. A
            // summoning-sick Scourge cast this turn (no haste source) beside an attacking non-pump creature
            // pumps nothing, so neither the pass nor the Scourge plan carries one.
            {
                GameState t = BoardFu({ "Mountain", "Mountain", "Mountain", "Mountain", "Sandstone Needle" }, {}, 6);
                PutDepletionCounters(t, t.battlefield.back(), 2);
                PutFu(t, "Utvara Hellkite", 401);
                t.players[0].hand.push_back(CardFu("Scourge of Valkas", 51));
                int tv = 0;
                for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(t, /*is_pre_combat=*/true))
                { if (p.fb_hold_choice >= 0) { ++tv; } }
                CHECK(tv == 0);
                // ...while Lathliss's team pump reaches the attacking Utvara -- but only on a plan that casts
                // her: the Lotus Bloom suspend alone brings no pump, so it carries no variant.
                t.players[0].hand.push_back(CardFu("Lathliss, Dragon Queen", 52));
                t.players[0].hand.push_back(CardFu("Lotus Bloom", 53));
                int with_lathliss = 0, without = 0;
                for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(t, /*is_pre_combat=*/true))
                {
                    if (p.fb_hold_choice < 0) { continue; }
                    bool casts_l = false;
                    for (const Action& x : p.actions) { if (x.card_name.str() == "Lathliss, Dragon Queen") { casts_l = true; } }
                    ++(casts_l ? with_lathliss : without);
                }
                CHECK((with_lathliss > 0) == on);
                CHECK(without == 0);
            }
            // ...and never on a post-combat list (its pin could not be read).
            int m2 = 0;
            for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/false))
            { if (p.fb_hold_choice >= 0) { ++m2; } }
            CHECK(m2 == 0);
        }
    }
}

TEST_CASE("Payoff prune: the reducer sink admits a ritual only when the Medallion needs it (MTG_PAYOFF_REDUCER_SINK_NEEDED)")
{
    // dragonstorm overnight d3 s7007 gi466 T2: Territory + Mountain pay Ruby Medallion by themselves, so
    // {Rite, Medallion, Desperate, Seething} burnt three rituals for nothing and the search tied it with the
    // Medallion-only line. Two Mountains here; the one-Mountain "Rite -> Medallion" stays (the test above).
    const GameState s = BoardFu({ "Mountain", "Mountain" },
                                { "Rite of Flame", "Ruby Medallion", "Desperate Ritual", "Seething Song" }, 2);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::PAYOFF_REDUCER_SINK_NEEDED, on);
        bool rite_medallion = false, medallion_alone = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
        {
            int casts = 0;
            for (const Action& x : p.actions) { if (x.kind == Action::Kind::CastFromHand) { ++casts; } }
            if (CastsBoth(p, "Rite of Flame", "Ruby Medallion")) { rite_medallion = true; }
            if (casts == 1 && CastsBoth(p, "Ruby Medallion", "Ruby Medallion")) { medallion_alone = true; }
        }
        CHECK(rite_medallion == !on);
        CHECK(medallion_alone);
    }
    // The same game's land-less twin: the lone Unclaimed Territory ({C} for a noncreature spell) cannot pay
    // Rite of Flame's {R}, nor Medallion's {2}, so every Rite + Medallion subset is a PHANTOM the flat sum
    // admitted (it sorted first among the tied T2 plans and the executor cast nothing).
    const GameState t = BoardFu({ "Unclaimed Territory" },
                                { "Rite of Flame", "Ruby Medallion", "Desperate Ritual", "Seething Song" }, 2);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::PAYOFF_REDUCER_SINK_NEEDED, on);
        bool rite_medallion = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(t, /*is_pre_combat=*/true))
        { if (CastsBoth(p, "Rite of Flame", "Ruby Medallion")) { rite_medallion = true; } }
        CHECK(rite_medallion == !on);
    }
    // Minimal funding, the same game's T1 on one Mountain: Rite of Flame funds the Medallion and stays;
    // {Rite, Desperate, Medallion} floats Desperate's {R} for nothing beside it and goes.
    const GameState u = BoardFu({ "Mountain" },
                                { "Rite of Flame", "Ruby Medallion", "Desperate Ritual", "Seething Song" }, 1);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::PAYOFF_REDUCER_SINK_NEEDED, on);
        bool rite_medallion = false, with_desperate = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(u, /*is_pre_combat=*/true))
        {
            if (!CastsBoth(p, "Rite of Flame", "Ruby Medallion")) { continue; }
            int casts = 0;
            for (const Action& x : p.actions) { if (x.kind == Action::Kind::CastFromHand) { ++casts; } }
            if (casts == 2) { rite_medallion = true; }
            if (CastsBoth(p, "Desperate Ritual", "Ruby Medallion")) { with_desperate = true; }
        }
        CHECK(rite_medallion);
        CHECK(with_desperate == !on);
    }
    // ...but not beside a BANKED land: dragonstorm smoke d3 s1001 gi67 T3, Mountain + Mercadian Bazaar. Rite
    // of Flame pays the Medallion off the Mountain so the Bazaar banks a counter for the T5 Dragonstorm;
    // the ritual-free sibling may tap the Bazaar, so it does not dominate and {Rite, Medallion} stays.
    GameState v = BoardFu({ "Mountain", "Mercadian Bazaar" },
                          { "Rite of Flame", "Ruby Medallion", "Desperate Ritual", "Dragonstorm" }, 3);
    v.battlefield.back().storage_counters = 1;
    {
        ArmFu arm(heurarm::PAYOFF_REDUCER_SINK_NEEDED, true);
        bool rite_medallion = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(v, /*is_pre_combat=*/true))
        {
            int casts = 0;
            for (const Action& x : p.actions) { if (x.kind == Action::Kind::CastFromHand) { ++casts; } }
            if (casts == 2 && CastsBoth(p, "Rite of Flame", "Ruby Medallion")) { rite_medallion = true; }
        }
        CHECK(rite_medallion);
    }
}

namespace
{
// Bind the applying line's unpaid total for one test payment (the plan-apply paths bind it in play).
struct LineCostFu
{
    ManaCost prev;
    explicit LineCostFu(const ManaCost& c) : prev(g_line_unpaid_cost) { g_line_unpaid_cost = c; }
    ~LineCostFu() { g_line_unpaid_cost = prev; }
};
}   // namespace

TEST_CASE("Dragonstorm: visible Karrthus needs Bloom black with one wild Territory before an Apex breakpoint")
{
    GameState s = BoardFu({ "Mountain", "Mountain", "Mountain", "Unclaimed Territory", "Lotus Bloom" },
                          { "Karrthus, Tyrant of Jund" }, 6);
    ManaCost song;
    song.generic = 2;
    song.red = 1;
    ManaCost prefix = song;   // another Song and Apex are named; Karrthus is visible but beyond Apex
    prefix.generic += 2;
    prefix.red += 1;
    {
        LineCostFu line(prefix);
        LineOpensUnseenScope unseen(true);
        REQUIRE(TapForCostDirect(s, song, false));
    }
    CHECK(std::none_of(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& p)
    { return p.card.m_name == "Lotus Bloom"; }));
    CHECK(s.floating_mana.black >= 1);
    CHECK(std::any_of(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& p)
    { return p.card.m_name == "Unclaimed Territory" && !p.tapped; }));
    CHECK(std::count_if(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& p)
    { return p.card.m_name == "Mountain" && !p.tapped; }) >= 2);
}

TEST_CASE("Dragonstorm: Song spends Bloom red to save two Territories for visible Karrthus")
{
    // s30074224 T5: ordinary Song payment taps both Territories for its generic
    // bill, leaving no black or green for Karrthus after Song adds five red.
    GameState s = BoardFu({ "Mountain", "Unclaimed Territory", "Unclaimed Territory", "Lotus Bloom" },
                          { "Seething Song", "Karrthus, Tyrant of Jund" }, 5);
    ManaCost song;
    song.generic = 2;
    song.red = 1;
    const ManaCost karrthus = DefFu("Karrthus, Tyrant of Jund").card.m_mana_cost;
    ManaCost line = song;
    line.generic += karrthus.generic;
    line.black += karrthus.black;
    line.red += karrthus.red;
    line.green += karrthus.green;
    {
        LineCostFu lc(line);
        REQUIRE(TapForCostDirect(s, song, /*for_creature=*/false));
    }
    CHECK(std::none_of(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& p)
    { return p.card.m_name == "Lotus Bloom"; }));
    CHECK(std::count_if(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& p)
    { return p.card.m_name == "Unclaimed Territory" && !p.tapped; }) == 2);
    s.floating_mana.red += 5;  // Song resolves.
    CHECK(TapForCostDirect(s, karrthus, /*for_creature=*/true));
}

TEST_CASE("Dragonstorm: two visible closers do not select an unseen Apex continuation's Bloom colour")
{
    GameState s = BoardFu({ "Mountain", "Mountain", "Mountain", "Lotus Bloom" },
                          { "Karrthus, Tyrant of Jund", "Dragonlord Kolaghan" }, 6);
    ManaCost song;
    song.generic = 2;
    song.red = 1;
    ManaCost prefix = song;
    prefix.generic += 2;
    prefix.red += 1;
    {
        LineCostFu line(prefix);
        LineOpensUnseenScope unseen(true);
        REQUIRE(TapForCostDirect(s, song, false));
    }
    CHECK(std::any_of(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& p)
    { return p.card.m_name == "Lotus Bloom"; }));
}

TEST_CASE("Dragonstorm: a red-only creature beside Karrthus does not hide Karrthus's Bloom colour (MTG_ONDEMAND_VISIBLE_CONTRIB)")
{
    // Mana-clean s30073082 T5: seven {R} float off Pyretic Ritual + Seething Song, Ruby Medallion out, and Apex of
    // Power's {6}{R}{R}{R} to pay with Karrthus AND Scourge of Valkas in hand. The ordinary payment taps the
    // Territory for {C} plus the Mountain; Apex's continuation then has Bloom for one of Karrthus's {B}{G} and
    // nothing for the other. Scourge's pips are all {R}, a colour Apex itself makes, so Karrthus is the one
    // visible creature that adds a pip: crack Bloom for {B}, keep the Territory's creature {G}. Both the
    // Apex-last line (nothing owed after it) and the line that still casts Scourge after Apex.
    ManaCost apex;
    apex.generic = 6;
    apex.red = 3;
    ManaCost scourge;
    scourge.generic = 1;
    scourge.red = 3;
    for (const bool with_scourge : { false, true })
    {
        for (const bool on : { true })
        {
            CAPTURE(with_scourge);
            ArmFu arm(heurarm::ONDEMAND_VISIBLE_CONTRIB, on);
            GameState s = BoardFu({ "Mercadian Bazaar", "Ruby Medallion", "Lotus Bloom", "Unclaimed Territory" },
                                  { "Karrthus, Tyrant of Jund", "Scourge of Valkas" }, 5);
            PermFuMut(s, "Mercadian Bazaar").storage_counters = 1;
            s.floating_mana.red = 7;
            ManaCost line = apex;
            if (with_scourge) { line.generic += scourge.generic; line.red += scourge.red; }
            {
                LineCostFu lc(line);
                LineOpensUnseenScope unseen(true);
                REQUIRE(TapForCostDirect(s, apex, /*for_creature=*/false));
            }
            const bool bloom_left = std::any_of(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& p)
            { return p.card.m_name == "Lotus Bloom"; });
            // The lever-off arm is not asserted: on this direct-payment board the old code reaches the same crack
            // by another route, while inside the plan apply (the exact seed) it taps the Territory. The
            // exact-seed replay is the lever's evidence (APPLY-DROP 10 -> 0; lever off 10).
            if (on)
            {
                CHECK_FALSE(bloom_left);
                CHECK_FALSE(PermFu(s, "Unclaimed Territory").tapped);
                CHECK(s.floating_mana.black >= 1);
            }
        }
    }
}

TEST_CASE("Leftover swap: Seething Song keeps the floating {B} Karrthus owes, not the Needle's spare {R} (MTG_LEFTOVER_LINE_SWAP)")
{
    // The rung's own behaviour, as it runs with the line payer off and under the NC guard: outside NC the line payer
    // owns the line and the rung is retired (linepay::RungsRetired, logs/line-payer/standdown-report.md).
    linepay::LiveForce rung_pin(0);
    // Mana-clean s30072155 T5, {Ruby Medallion, Seething Song, Karrthus}: Ruby's {2} cracked Lotus Bloom for {B} and
    // floated one {B}. Song's {1}{R} (Ruby out) drains that {B} into its {1} and taps Sandstone Needle for {R}{R},
    // floating the second {R}; Karrthus ({3}{B}{R}{G} after Ruby) then has Unclaimed Territory for one of {B}{G}.
    // The same tap pays both of Song's pips, so the {B} can stay floating: the swap makes that re-attribution.
    ManaCost song;
    song.generic = 1;
    song.red = 1;
    ManaCost karrthus;
    karrthus.generic = 3;
    karrthus.black = 1;
    karrthus.red = 1;
    karrthus.green = 1;
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::LEFTOVER_LINE_SWAP, on);
        // The seed's second Needle stays untapped: the strand test reads the board, not Song's coming {R}s.
        GameState s = BoardFu({ "Sandstone Needle", "Unclaimed Territory", "Sandstone Needle" },
                              { "Karrthus, Tyrant of Jund" }, 5);
        for (Permanent& p : s.battlefield)
        { if (p.card.m_name.str() == "Sandstone Needle") { PutDepletionCounters(s, p, 2); } }
        s.floating_mana.black = 1;
        ManaCost line = song;
        line.generic += karrthus.generic;
        line.black += karrthus.black;
        line.red += karrthus.red;
        line.green += karrthus.green;
        {
            LineCostFu lc(line);
            REQUIRE(TapForCostDirect(s, song, /*for_creature=*/false));
        }
        CHECK(std::count_if(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& p)
        { return p.card.m_name == "Sandstone Needle" && p.tapped; }) == 1);
        CHECK(s.floating_mana.black == (on ? 1 : 0));
        CHECK(s.floating_mana.red == (on ? 0 : 1));
        s.floating_mana.red += 5;   // Song resolves.
        {
            LineCostFu lc(karrthus);
            CHECK(TapForCostDirect(s, karrthus, /*for_creature=*/true) == on);
        }
    }
}

TEST_CASE("Leftover swap: Karrthus leaves the ritual's {R}{R} for Scourge, not two Blooms' spare {B}{G} (MTG_LEFTOVER_LINE_SWAP)")
{
    // The rung's own behaviour, as it runs with the line payer off and under the NC guard: outside NC the line payer
    // owns the line and the rung is retired (linepay::RungsRetired, logs/line-payer/standdown-report.md).
    linepay::LiveForce rung_pin(0);
    // Mana-clean s30074081 T4, {Desperate Ritual, Karrthus, Scourge of Valkas}, Ruby Medallion out: Desperate floats
    // {R}{R}{R}; Karrthus's {3}{B}{R}{G} drains that red into its generic and cracks both Lotus Blooms, so the leftover
    // is Bloom {B}/{G} and Scourge's {1}{R}{R}{R} has one Mountain for three red pips. Two produced colours stand in
    // for the drained red together.
    ManaCost karrthus;
    karrthus.generic = 3;
    karrthus.black = 1;
    karrthus.red = 1;
    karrthus.green = 1;
    ManaCost scourge;
    scourge.generic = 1;
    scourge.red = 3;
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::LEFTOVER_LINE_SWAP, on);
        GameState s = BoardFu({ "Mountain", "Mountain", "Ruby Medallion", "Lotus Bloom", "Lotus Bloom" },
                              { "Scourge of Valkas" }, 4);
        s.battlefield.front().tapped = true;   // the Mountain that paid Desperate Ritual
        s.floating_mana.red = 3;
        ManaCost line = karrthus;
        line.generic += scourge.generic;
        line.red += scourge.red;
        {
            LineCostFu lc(line);
            REQUIRE(TapForCostDirect(s, karrthus, /*for_creature=*/true));
        }
        CHECK((s.floating_mana.red >= 2) == on);
        {
            LineCostFu lc(scourge);
            CHECK(TapForCostDirect(s, scourge, /*for_creature=*/true) == on);
        }
    }
}

TEST_CASE("Opener line keeps a floating colour the named line owes and no untapped source makes (MTG_UNSEEN_KEEP_SCARCE)")
{
    // The rung's own behaviour, as it runs with the line payer off and under the NC guard: outside NC the line payer
    // owns the line and the rung is retired (linepay::RungsRetired, logs/line-payer/standdown-report.md).
    linepay::LiveForce rung_pin(0);
    // Dragonstorm gate s30083167 T7: Desperate Ritual's Bloom crack left {B}{B}{R}{R}{R} floating; the line still casts
    // Apex of Power (an opener) and then Dragonlord Kolaghan {4}{B}{R}. Seething Song's {2}{R} drained the black first
    // (the historical WUBRG order an opener line keeps) with red sources untapped, and Kolaghan lost its {B}.
    ManaCost song;
    song.generic = 2;
    song.red = 1;
    ManaCost line = song;
    line.generic += 4 + 7;   // Kolaghan's {4}, Apex's {7}
    line.black += 1;         // Kolaghan
    line.red += 1 + 3;       // Kolaghan, Apex
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::UNSEEN_KEEP_SCARCE, on);
        GameState s = BoardFu({ "Mountain", "Mountain" }, { "Dragonlord Kolaghan", "Apex of Power" }, 7);
        s.floating_mana.black = 2;
        s.floating_mana.red = 3;
        {
            LineCostFu lc(line);
            LineOpensUnseenScope unseen(true);
            REQUIRE(TapForCostDirect(s, song, /*for_creature=*/false));
        }
        CHECK((s.floating_mana.black >= 1) == on);
    }
}

TEST_CASE("Line float: a spare source pays the generic before floating colour the line still owes (MTG_LINE_FLOAT_TAP_FIRST)")
{
    // s7100081 T2's shape: an Unclaimed Territory up, {R}{R} floating off Rite of Flame, and Ruby Medallion's {2}
    // to pay with Pyretic Ritual ({1}{R}) still to come in the line. The Territory makes only {C} for the
    // Medallion -- spare -- so it pays one generic and one {R} stays floating for Pyretic.
    const GameState s0 = BoardFu({ "Unclaimed Territory" }, {}, 5);
    ManaCost med;
    med.generic = 2;
    ManaCost owes_red = med;     // + Pyretic {1}{R}
    owes_red.generic += 1;
    owes_red.red = 1;
    ManaCost owes_black = med;   // + Kolaghan's {B} (and generic): the Territory may be its only {B}
    owes_black.generic += 5;
    owes_black.black = 1;
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::LINE_FLOAT_TAP_FIRST, on);
        {
            GameState s = s0;
            s.floating_mana.red = 2;
            LineCostFu line(owes_red);
            REQUIRE(TapForCostDirect(s, med, /*for_creature=*/false));
            CHECK(s.floating_mana.red == (on ? 1 : 0));
            CHECK(PermFu(s, "Unclaimed Territory").tapped == on);
        }
        {
            // The guard: the line owes {B} that neither the float nor another source makes -> the float pays.
            GameState s = s0;
            s.floating_mana.red = 2;
            LineCostFu line(owes_black);
            REQUIRE(TapForCostDirect(s, med, /*for_creature=*/false));
            CHECK(s.floating_mana.red == 0);
            CHECK_FALSE(PermFu(s, "Unclaimed Territory").tapped);
        }
        {
            // No live line: the plain drain on both arms.
            GameState s = s0;
            s.floating_mana.red = 2;
            REQUIRE(TapForCostDirect(s, med, /*for_creature=*/false));
            CHECK(s.floating_mana.red == 0);
        }
        {
            // The named case under the unseen guard: a line that names every cast it makes (no breakpoint
            // opener) is untouched by MTG_LINE_FLOAT_UNSEEN_GUARD -- the Territory still pays the generic.
            ArmFu guard(heurarm::LINE_FLOAT_UNSEEN_GUARD, true);
            GameState s = s0;
            s.floating_mana.red = 2;
            LineCostFu line(owes_red);
            LineOpensUnseenScope lou(false);
            REQUIRE(TapForCostDirect(s, med, /*for_creature=*/false));
            CHECK(s.floating_mana.red == (on ? 1 : 0));
            CHECK(PermFu(s, "Unclaimed Territory").tapped == on);
        }
    }
}

TEST_CASE("Line float: ordinary lands stay untapped when they can replace the colour held in reserve")
{
    // Hydras seed 1403 T4: four Forests under Vernal Bloom prepaid eight green.
    // Three Visits used two. The line hold still names another Hydra after this
    // one, but the remaining green plus the newly fetched Forest covers its
    // green pips without moving the Forest's mana into the pool early.
    GameState s = BoardFu({ "Forest", "Vernal Bloom" }, {}, 4);
    s.floating_mana.green = 6;
    ManaCost hydra;
    hydra.generic = 3;
    hydra.green = 2;
    ManaCost line = hydra;
    line.generic += hydra.generic;
    line.green += hydra.green;
    {
        ArmFu arm(heurarm::LINE_FLOAT_TAP_FIRST, true);
        LineCostFu hold(line);
        REQUIRE(TapForCostDirect(s, hydra, /*for_creature=*/true));
    }
    CHECK_FALSE(s.battlefield[0].tapped);
    CHECK(s.floating_mana.green == 1);

    GameState two = BoardFu({ "Mountain", "Mountain" }, {}, 4);
    two.floating_mana.red = 2;
    ManaCost generic;
    generic.generic = 2;
    ManaCost red_line = generic;
    red_line.red = 2;
    {
        ArmFu arm(heurarm::LINE_FLOAT_TAP_FIRST, true);
        LineCostFu hold(red_line);
        REQUIRE(TapForCostDirect(two, generic, /*for_creature=*/false));
    }
    CHECK_FALSE(two.battlefield[0].tapped);
    CHECK_FALSE(two.battlefield[1].tapped);
    CHECK(two.floating_mana.red == 0);

    // A live banked source makes the ordinary-land capacity check incomplete:
    // this payment must leave the existing line-float hold in charge of which
    // source to preserve for the red spell after the generic bill.
    GameState banked = BoardFu({ "Mountain", "Mountain", "Sandstone Needle" }, {}, 4);
    PutDepletionCounters(banked, banked.battlefield.back(), 2);
    banked.floating_mana.red = 2;
    {
        ArmFu arm(heurarm::LINE_FLOAT_TAP_FIRST, true);
        LineCostFu hold(red_line);
        REQUIRE(TapForCostDirect(banked, generic, /*for_creature=*/false));
    }
    CHECK_FALSE(PermFu(banked, "Sandstone Needle").tapped);
    CHECK(banked.floating_mana.red == 2);

    GameState bloom = BoardFu({ "Forest", "Vernal Bloom" }, {}, 5);
    bloom.deck_has_land_tap_bonus = true;
    bloom.floating_mana.green = 5;
    {
        ArmFu arm(heurarm::LINE_FLOAT_TAP_FIRST, true);
        LineCostFu hold(line);
        REQUIRE(TapForCostDirect(bloom, hydra, /*for_creature=*/true));
    }
    CHECK_FALSE(bloom.battlefield[0].tapped);
    CHECK(bloom.floating_mana.green == 0);

    GameState dual = BoardFu({ "Breeding Pool", "Forest" }, {}, 5);
    dual.floating_mana.green = 3;
    ManaCost search;
    search.generic = 2;
    search.green = 1;
    ManaCost green_line = search;
    green_line.generic += search.generic;
    green_line.green += 2;
    {
        ArmFu arm(heurarm::LINE_FLOAT_TAP_FIRST, true);
        LineCostFu hold(green_line);
        REQUIRE(TapForCostDirect(dual, search, /*for_creature=*/false));
    }
    CHECK_FALSE(dual.battlefield[0].tapped);
    CHECK_FALSE(dual.battlefield[1].tapped);
    CHECK(dual.floating_mana.green == 0);
}

TEST_CASE("Line float: a source that makes an owed colour is spare once the float covers the line (MTG_LINE_FLOAT_COVERED)")
{
    // NivMizzetCombo seed 1180522 gi521 T2 (with MTG_PAY_REFINE): Ponder paid off Saprazzan Skerry floats {U},
    // Cascade Bluffs is up, and Sol Ring's {1} is next with Tandem Lookout ({2}{U}) still to come in the line.
    // Bluffs makes {U} by filtering a {U}/{R}, so the colour test kept it off the spare list and the float paid
    // the {1} -- Lookout's {U} then had nothing. The float alone covers the line's {U}: Bluffs' {C} pays the
    // generic and the {U} stays. The line casts Ponder's follow-ups (an opener) in play, so the unseen guard is
    // on in both settings: it guards creature-only-colour lands, not Bluffs.
    const GameState s0 = BoardFu({ "Cascade Bluffs" }, {}, 2);
    ManaCost ring;
    ring.generic = 1;
    ManaCost line_cost = ring;   // + Tandem Lookout {2}{U}
    line_cost.generic += 2;
    line_cost.blue = 1;
    ManaCost owes_two = line_cost;   // + a second {U} later: the float no longer covers the line
    owes_two.blue += 1;
    for (const bool on : { true, false })
    {
        for (const bool unseen : { false, true })
        {
            CAPTURE(on);
            CAPTURE(unseen);
            ArmFu tf(heurarm::LINE_FLOAT_TAP_FIRST, true);
            ArmFu guard(heurarm::LINE_FLOAT_UNSEEN_GUARD, true);
            ArmFu cov(heurarm::LINE_FLOAT_COVERED, on);
            LineOpensUnseenScope lou(unseen);
            {
                GameState s = s0;
                s.floating_mana.blue = 1;
                LineCostFu line(line_cost);
                REQUIRE(TapForCostDirect(s, ring, /*for_creature=*/false));
                CHECK(s.floating_mana.blue == (on ? 1 : 0));
                CHECK(PermFu(s, "Cascade Bluffs").tapped == on);
            }
            {
                // Not covered: the line owes {U}{U} and one floats, so the colour test stands on both arms.
                GameState s = s0;
                s.floating_mana.blue = 1;
                LineCostFu line(owes_two);
                REQUIRE(TapForCostDirect(s, ring, /*for_creature=*/false));
                CHECK(s.floating_mana.blue == 0);
                CHECK_FALSE(PermFu(s, "Cascade Bluffs").tapped);
            }
        }
    }
}

TEST_CASE("Line float: a line that will reveal cards it cannot name keeps the creature-only-colour land (MTG_LINE_FLOAT_UNSEEN_GUARD)")
{
    // dragonstorm s4050 g46 / s5254 g249 T4's shape: Unclaimed Territory + Mountain up, Lotus Bloom's {R}{R}{R}
    // floating, the first Seething Song's {1}{R} (Ruby Medallion out) to pay, and the line "Seething Song,
    // Seething Song, Apex of Power" owing only red after it. Apex then exiles Dragonlord Kolaghan, whose {B}
    // only the Territory makes -- but no pip the line NAMES is black, so without the guard the Territory
    // reads spare and pays the generic, and the T4 kill is gone (the payment is not searched).
    const GameState s0 = BoardFu({ "Unclaimed Territory", "Mountain" }, {}, 4);
    ManaCost seething;
    seething.generic = 1;
    seething.red     = 1;
    ManaCost line;               // Seething Song x2 + Apex of Power, each one less under the Medallion
    line.generic = 8;
    line.red     = 5;
    ArmFu rung(heurarm::LINE_FLOAT_TAP_FIRST, true);
    for (const bool guard : { true, false })
    {
        CAPTURE(guard);
        ArmFu arm(heurarm::LINE_FLOAT_UNSEEN_GUARD, guard);
        {
            // A line with no breakpoint opener: the rung pays the generic with the Territory on both arms.
            GameState s = s0;
            s.floating_mana.red = 3;
            LineCostFu lc(line);
            REQUIRE(TapForCostDirect(s, seething, /*for_creature=*/false));
            CHECK(PermFu(s, "Unclaimed Territory").tapped);
            CHECK(s.floating_mana.red == 2);
        }
        {
            // The line casts Apex of Power: with the guard the Territory stays up and the float pays (the rituals
            // refill the red, so nothing the line names is lost); without it, the rung as before.
            GameState s = s0;
            s.floating_mana.red = 3;
            LineCostFu lc(line);
            LineOpensUnseenScope lou(true);
            REQUIRE(TapForCostDirect(s, seething, /*for_creature=*/false));
            CHECK(PermFu(s, "Unclaimed Territory").tapped == !guard);
            CHECK(s.floating_mana.red == (guard ? 1 : 2));
            CHECK_FALSE(PermFu(s, "Mountain").tapped);
        }
    }
}

TEST_CASE("Line float unseen guard yields when the named line is short without the rung (MTG_LINE_FLOAT_UNSEEN_GUARD)")
{
    // dragonstorm s1112019 gi19 T3: the rung's own named shape (Mountain tapped for Rite of Flame, {R}{R}
    // floating, Ruby Medallion's {2}, Unclaimed Territory the only untapped land) with Apex of Power in the
    // line. Held, the float pays both pips and Desperate Ritual's {R} has nothing left to pay it; the rung
    // must fire whatever the line might reveal later.
    ManaCost med;
    med.generic = 2;
    ManaCost owes;               // + Desperate Ritual {R} (under the Medallion) and the rest of the line
    owes.generic = 8;
    owes.red     = 5;
    ArmFu rung(heurarm::LINE_FLOAT_TAP_FIRST, true);
    for (const bool guard : { true, false })
    {
        CAPTURE(guard);
        ArmFu arm(heurarm::LINE_FLOAT_UNSEEN_GUARD, guard);
        {
            // No red provider left after the plain payment: the rung fires on both arms.
            GameState s = BoardFu({ "Unclaimed Territory" }, {}, 3);
            s.floating_mana.red = 2;
            LineCostFu lc(owes);
            LineOpensUnseenScope lou(true);
            REQUIRE(TapForCostDirect(s, med, /*for_creature=*/false));
            CHECK(PermFu(s, "Unclaimed Territory").tapped);
            CHECK(s.floating_mana.red == 1);
        }
        {
            // An untapped Mountain still makes the owed {R}: not short, so the guard holds the Territory.
            GameState s = BoardFu({ "Unclaimed Territory", "Mountain" }, {}, 3);
            s.floating_mana.red = 2;
            LineCostFu lc(owes);
            LineOpensUnseenScope lou(true);
            REQUIRE(TapForCostDirect(s, med, /*for_creature=*/false));
            CHECK(PermFu(s, "Unclaimed Territory").tapped == !guard);
            CHECK(s.floating_mana.red == (guard ? 0 : 1));
            CHECK_FALSE(PermFu(s, "Mountain").tapped);
        }
    }
}

TEST_CASE("Line float unseen guard: the line's breakpoint opener is the one ParamKeyedDrawClass names (MTG_LINE_FLOAT_UNSEEN_GUARD)")
{
    const GameState s = BoardFu({ "Mountain" }, { "Seething Song", "Apex of Power", "Rite of Flame" }, 4);
    const std::vector<Action> with_apex = { CastFu(s, "Seething Song"), CastFu(s, "Apex of Power") };
    const std::vector<Action> rituals   = { CastFu(s, "Rite of Flame"), CastFu(s, "Seething Song") };
    for (const bool rung_on : { true, false })
    {
        for (const bool guard : { true, false })
        {
            CAPTURE(rung_on);
            CAPTURE(guard);
            ArmFu rung(heurarm::LINE_FLOAT_TAP_FIRST, rung_on);
            ArmFu arm(heurarm::LINE_FLOAT_UNSEEN_GUARD, guard);
            // Only the live guard scans (=0, or the rung off, binds false: byte-identical to before).
            CHECK(LineOpensUnseenCasts(s, with_apex) == (rung_on && guard));
            CHECK_FALSE(LineOpensUnseenCasts(s, rituals));
        }
    }
    CHECK(CastOpensUnseen(s, CastFu(s, "Apex of Power")));
    CHECK_FALSE(CastOpensUnseen(s, CastFu(s, "Seething Song")));
}

namespace
{
// dragonstorm s3104 gi101 T2: Sandstone Needle (two depletion counters; {T}: {R}{R}) + Unclaimed Territory
// ({C} for a noncreature spell), hand Ruby Medallion, Rite of Flame, Seething Song x2, Dragonstorm.
GameState NeedleTerritoryFu()
{
    GameState s = BoardFu({ "Sandstone Needle", "Unclaimed Territory" },
                          { "Seething Song", "Seething Song", "Rite of Flame", "Dragonstorm", "Ruby Medallion" }, 2);
    for (Permanent& p : s.battlefield)
    { if (p.card.m_name.str() == "Sandstone Needle") { PutDepletionCounters(s, p, 2); } }
    return s;
}

// The USER order's line on that board, as the plan stamps it (Medallion not yet on the battlefield).
std::vector<Action> NeedleLineFu(const GameState& s)
{
    return { CastFu(s, "Ruby Medallion"), CastFu(s, "Rite of Flame"), CastFu(s, "Seething Song"),
             CastFu(s, "Seething Song"), CastFu(s, "Dragonstorm") };
}
}   // namespace

TEST_CASE("Line-spare generic: a colour-short line pays a generic pip with the spare {C} first (MTG_LINE_SPARE_GENERIC_FIRST)")
{
    // The rung's own behaviour, as it runs with the line payer off and under the NC guard: outside NC the line payer
    // owns the line and the rung is retired (linepay::RungsRetired, logs/line-payer/gaps-report.md).
    linepay::LiveForce rung_pin(0);
    const GameState s0 = NeedleTerritoryFu();
    const std::vector<Action> line = NeedleLineFu(s0);
    ManaCost total;
    for (const Action& a : line) { AddManaCost(total, a.cost); }
    ManaCost med;
    med.generic = 2;
    ManaCost rite;
    rite.red = 1;
    // The exact walk (lever-independent) reads the USER order as payable: the {C} and one {R} on the
    // Medallion, the other {R} floating for Rite. The payer must realise the same payment.
    CHECK(ExactOrderFirstUnpayable(s0, line, { 0, 1, 2, 3, 4 }) == -1);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::LINE_SPARE_GENERIC_FIRST, on);
        {
            GameState s = s0;
            LineCostFu lc(total);
            REQUIRE(TapForCostDirect(s, med, /*for_creature=*/false));
            CHECK(PermFu(s, "Sandstone Needle").tapped);
            CHECK(PermFu(s, "Unclaimed Territory").tapped == on);
            CHECK(s.floating_mana.red == (on ? 1 : 0));
            // ...so Rite of Flame's {R} is payable next (off: only the Territory's {C} is left).
            CHECK(TapForCostDirect(s, rite, /*for_creature=*/false) == on);
        }
        {
            // No live line: this lever stands down. With MTG_CCO_HAND_DEMAND off it is the historical tap (the
            // Needle pays both pips, the Territory stays up, and the castable Rite of Flame in hand is left with
            // only the Territory's noncreature {C}, which cannot pay its {R}). MTG_CCO_HAND_DEMAND (items C+I,
            // default ON) reads that same hand demand without a line: a wide colored_creature_only land takes the
            // generic while a castable noncreature hand card has a coloured pip, so the Territory's {C} pays and the
            // Needle's second {R} floats for Rite -- the same payment the line-spare rule makes above.
            for (const bool hd : { false, true })
            {
                CAPTURE(hd);
                ArmFu hand(heurarm::CCO_HAND_DEMAND, hd);
                GameState s = s0;
                REQUIRE(TapForCostDirect(s, med, /*for_creature=*/false));
                CHECK(PermFu(s, "Unclaimed Territory").tapped == hd);
                CHECK(s.floating_mana.red == (hd ? 1 : 0));
                CHECK(TapForCostDirect(s, rite, /*for_creature=*/false) == hd);
            }
        }
    }
    {
        // NOT SHORT: with two Mountains as well the board alone makes every {R} the rest of a Medallion ->
        // Rite line owes, so the rule stands down and both arms tap exactly alike.
        GameState sa = NeedleTerritoryFu();
        PutFu(sa, "Mountain", 350);
        PutFu(sa, "Mountain", 351);
        ManaCost owes = med;
        owes.red = 1;
        std::vector<bool> tapped_on, tapped_off;
        for (const bool on : { true, false })
        {
            ArmFu arm(heurarm::LINE_SPARE_GENERIC_FIRST, on);
            GameState s = sa;
            LineCostFu lc(owes);
            REQUIRE(TapForCostDirect(s, med, /*for_creature=*/false));
            for (const Permanent& p : s.battlefield) { (on ? tapped_on : tapped_off).push_back(p.tapped); }
        }
        CHECK(tapped_on == tapped_off);
    }
}

TEST_CASE("Line-spare generic, depletion tier: {Treasure Hunt x2} off Saprazzan Skerry + Sandstone Needle pays both (MTG_LINE_SPARE_DEPLETION)")
{
    // The rung's own behaviour, as it runs with the line payer off and under the NC guard: outside NC the line payer
    // owns the line and the rung is retired (linepay::RungsRetired, logs/line-payer/gaps-report.md).
    linepay::LiveForce rung_pin(0);
    // mana-clean item 6, treasure_hunt s30060139 T3: Hunt 1's {U} taps the Skerry ({U}{U}); its {1} must tap the
    // Needle ({R}{R}) rather than eat the second {U}, or Hunt 2's {U} is unpayable. The Needle is a depletion land,
    // which the plain spare set excludes; the depletion tier admits it only on a SHORT line.
    GameState s0 = BoardFu({ "Saprazzan Skerry", "Sandstone Needle" }, { "Treasure Hunt", "Treasure Hunt" }, 3);
    for (Permanent& p : s0.battlefield) { PutDepletionCounters(s0, p, 2); }
    ManaCost hunt;
    hunt.generic = 1;
    hunt.blue = 1;
    ManaCost total = hunt;
    AddManaCost(total, hunt);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::LINE_SPARE_DEPLETION, on);
        GameState s = s0;
        LineCostFu lc(total);
        REQUIRE(TapForCostDirect(s, hunt, /*for_creature=*/false));
        CHECK(PermFu(s, "Saprazzan Skerry").tapped);
        CHECK(PermFu(s, "Sandstone Needle").tapped == on);
        CHECK(s.floating_mana.blue == (on ? 1 : 0));
        CHECK(TapForCostDirect(s, hunt, /*for_creature=*/false) == on);
    }
    {
        // No live line: the historical tap on both arms (the Skerry pays both pips, the Needle stays up).
        ArmFu arm(heurarm::LINE_SPARE_DEPLETION, true);
        GameState s = s0;
        REQUIRE(TapForCostDirect(s, hunt, /*for_creature=*/false));
        CHECK_FALSE(PermFu(s, "Sandstone Needle").tapped);
    }
}

TEST_CASE("Line-spare generic, filter feed: {Land's Edge + Treasure Hunt} off Skerry + two Cascade Bluffs + Reliquary Tower pays both (MTG_LINE_SPARE_FILTER_FEED)")
{
    // The rung's own behaviour, as it runs with the line payer off and under the NC guard: outside NC the line payer
    // owns the line and the rung is retired (linepay::RungsRetired, logs/line-payer/gaps-report.md).
    linepay::LiveForce rung_pin(0);
    // mana-clean item 6, treasure_hunt s30070121 T4: Land's Edge's {R}{R} taps the Skerry ({U}{U}) and feeds one {U}
    // to a Bluffs; its {1} must tap the Tower ({C}) rather than eat the second {U}, which is the other Bluffs' only
    // feed and Hunt's {U}. The plain over-count credits the unfed Bluffs with two {U}, so the line read as not short.
    GameState s0 = BoardFu({ "Saprazzan Skerry", "Cascade Bluffs", "Cascade Bluffs", "Reliquary Tower" },
                           { "Land's Edge", "Treasure Hunt" }, 4);
    for (Permanent& p : s0.battlefield) { if (&p == &PermFu(s0, "Saprazzan Skerry")) { PutDepletionCounters(s0, p, 1); } }
    ManaCost edge;
    edge.generic = 1;
    edge.red = 2;
    ManaCost hunt;
    hunt.generic = 1;
    hunt.blue = 1;
    ManaCost total = edge;
    AddManaCost(total, hunt);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::LINE_SPARE_FILTER_FEED, on);
        GameState s = s0;
        LineCostFu lc(total);
        REQUIRE(TapForCostDirect(s, edge, /*for_creature=*/false));
        CHECK(PermFu(s, "Reliquary Tower").tapped == on);
        CHECK(s.floating_mana.blue == (on ? 1 : 0));
        CHECK(TapForCostDirect(s, hunt, /*for_creature=*/false) == on);
    }
    {
        // No live line: the historical tap on both arms (the Tower stays up).
        ArmFu arm(heurarm::LINE_SPARE_FILTER_FEED, true);
        GameState s = s0;
        REQUIRE(TapForCostDirect(s, edge, /*for_creature=*/false));
        CHECK_FALSE(PermFu(s, "Reliquary Tower").tapped);
    }
}

// THE LINE PAYER, the line-spare rung retired (linepay::RungsRetired): the depletion-tier and filter-feed boards above,
// applied as plans. The rung's per-payment hold is gone; the line backtracker re-chooses the first cast's payment when
// the second drops (the Needle / the Tower pays the generic, the second {U} survives).
TEST_CASE("Line payer: {Treasure Hunt x2} and {Land's Edge, Treasure Hunt} pay both with the line-spare rung retired")
{
    linepay::LiveForce lp(1);
    {
        GameState s = BoardFu({ "Saprazzan Skerry", "Sandstone Needle" }, { "Treasure Hunt", "Treasure Hunt" }, 3);
        for (Permanent& p : s.battlefield) { PutDepletionCounters(s, p, 2); }
        TurnSolver::Plan plan;
        plan.actions = { CastFu(s, "Treasure Hunt"), CastFu(s, "Treasure Hunt") };
        plan.searched_order = true;
        plan.land_decided = true;
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        CHECK(s.spells_cast_this_turn == 2);
    }
    {
        GameState s = BoardFu({ "Saprazzan Skerry", "Cascade Bluffs", "Cascade Bluffs", "Reliquary Tower" },
                              { "Land's Edge", "Treasure Hunt" }, 4);
        for (Permanent& p : s.battlefield) { if (&p == &PermFu(s, "Saprazzan Skerry")) { PutDepletionCounters(s, p, 1); } }
        TurnSolver::Plan plan;
        plan.actions = { CastFu(s, "Land's Edge"), CastFu(s, "Treasure Hunt") };
        plan.searched_order = true;
        plan.land_decided = true;
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        CHECK(s.spells_cast_this_turn == 2);
    }
}

TEST_CASE("Line-spare generic, apply level: the T2 line on Needle + Territory casts Dragonstorm (MTG_LINE_SPARE_GENERIC_FIRST)")
{
    // The rollout apply (ApplyPlanDirect) pays through the same shared payer as the executor: the whole
    // ordered line "Medallion, Rite, Seething, Seething, Dragonstorm" resolves (s3104 gi101's T2 kill).
    // The ritual-plus-reducer payable-order walk also finds this paying line with the generic lever off.
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::LINE_SPARE_GENERIC_FIRST, on);
        ArmFu user(heurarm::DRAGONSTORM_USER_ORDER, true);
        GameState s = NeedleTerritoryFu();
        TurnSolver::Plan plan;
        plan.actions = NeedleLineFu(s);
        plan.land_decided = true;
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        int in_hand_storm = 0, in_hand_rite = 0;
        for (const Card& c : s.players[0].hand)
        {
            if (c.m_name.str() == "Dragonstorm")   { ++in_hand_storm; }
            if (c.m_name.str() == "Rite of Flame") { ++in_hand_rite; }
        }
        CHECK(in_hand_storm == 0);
        CHECK(in_hand_rite == 0);
    }
}

TEST_CASE("Dragon order: the searched orderings try every order of the hard-cast Dragons (MTG_DRAGONSTORM_DRAGON_ORDER)")
{
    // s3050 gi47 T5 after Apex: Desperate x2, Utvara Hellkite, Lathliss, Irencrag Feat in exile (plan) order. The
    // canonical order keeps Utvara before Lathliss and puts Irencrag before the LAST Dragon: "Utvara, Irencrag,
    // Lathliss" -- Lathliss enters last, Utvara's entry makes no 5/5. "Lathliss, Irencrag, Utvara" is the
    // other order the USER's rules allow (they never rank one Dragon against another).
    ArmFu user(heurarm::DRAGONSTORM_USER_ORDER, true);
    const GameState s = BoardFu(std::vector<std::string>(10, "Mountain"),
                                { "Desperate Ritual", "Desperate Ritual", "Utvara Hellkite", "Lathliss, Dragon Queen",
                                  "Irencrag Feat" }, 5);
    const std::vector<Action> acts = { CastFu(s, "Desperate Ritual"), CastFu(s, "Desperate Ritual"),
                                       CastFu(s, "Utvara Hellkite"), CastFu(s, "Lathliss, Dragon Queen"),
                                       CastFu(s, "Irencrag Feat") };
    const std::vector<std::string> canon = { "Desperate Ritual", "Desperate Ritual", "Utvara Hellkite", "Irencrag Feat",
                                             "Lathliss, Dragon Queen" };
    const std::vector<std::string> lath_first = { "Desperate Ritual", "Desperate Ritual", "Lathliss, Dragon Queen",
                                                  "Irencrag Feat", "Utvara Hellkite" };
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::DRAGONSTORM_DRAGON_ORDER, on);
        std::vector<std::vector<int>> out;
        REQUIRE(DsProvFu().CastOrderingCandidates(s, acts, acts, out));
        REQUIRE_FALSE(out.empty());
        CHECK(OrderNamesFu(acts, out[0]) == canon);   // the canonical order stays first (wins every tie)
        bool has = false;
        for (const std::vector<int>& o : out) { if (OrderNamesFu(acts, o) == lath_first) { has = true; } }
        CHECK(has == on);
        CHECK(out.size() == (on ? 2u : 1u));
        // Every candidate pays (the exact walk): 10 + 2 = 12 -> a Dragon (6 or 8) -> Irencrag (+7) -> the other.
        for (const std::vector<int>& o : out) { CHECK(ExactOrderFirstUnpayable(s, acts, o) == -1); }
    }
    {
        // Without Irencrag, two Dragons: both orders offered; one Dragon: nothing added.
        ArmFu arm(heurarm::DRAGONSTORM_DRAGON_ORDER, true);
        const GameState s2 = BoardFu(std::vector<std::string>(14, "Mountain"),
                                     { "Utvara Hellkite", "Lathliss, Dragon Queen" }, 5);
        const std::vector<Action> two = { CastFu(s2, "Utvara Hellkite"), CastFu(s2, "Lathliss, Dragon Queen") };
        std::vector<std::vector<int>> out;
        REQUIRE(DsProvFu().CastOrderingCandidates(s2, two, two, out));
        CHECK(out.size() == 2u);
        const std::vector<Action> one = { CastFu(s2, "Utvara Hellkite") };
        std::vector<std::vector<int>> out1;
        REQUIRE(DsProvFu().CastOrderingCandidates(s2, one, one, out1));
        CHECK(out1.size() == 1u);
    }
}

TEST_CASE("Dragon order, apply level: Lathliss before the other Dragon makes the 5/5 (MTG_DRAGONSTORM_DRAGON_ORDER)")
{
    // The searched order is realised as given (Plan::searched_order): "Lathliss, Irencrag, Utvara" on 12 red --
    // Utvara enters after Lathliss and her trigger makes a 5/5 Dragon token; the canonical order makes none.
    ArmFu user(heurarm::DRAGONSTORM_USER_ORDER, true);
    for (const bool lath_first : { true, false })
    {
        CAPTURE(lath_first);
        GameState s = BoardFu(std::vector<std::string>(12, "Mountain"),
                              { "Utvara Hellkite", "Lathliss, Dragon Queen", "Irencrag Feat" }, 5);
        TurnSolver::Plan plan;
        if (lath_first)
        { plan.actions = { CastFu(s, "Lathliss, Dragon Queen"), CastFu(s, "Irencrag Feat"), CastFu(s, "Utvara Hellkite") }; }
        else
        { plan.actions = { CastFu(s, "Utvara Hellkite"), CastFu(s, "Irencrag Feat"), CastFu(s, "Lathliss, Dragon Queen") }; }
        plan.searched_order = true;
        plan.land_decided = true;
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        int creatures = 0, tokens = 0;
        for (const Permanent& p : s.battlefield)
        {
            if (!p.card.IsCreature()) { continue; }
            ++creatures;
            if (p.card.m_name.str() != "Utvara Hellkite" && p.card.m_name.str() != "Lathliss, Dragon Queen") { ++tokens; }
        }
        CHECK(creatures == (lath_first ? 3 : 2));
        CHECK(tokens == (lath_first ? 1 : 0));
    }
}

namespace
{
bool PlanHasSpliceFu(const TurnSolver::Plan& p)
{
    for (const Action& a : p.actions)
    { if (a.kind == Action::Kind::CastFromHand && a.splice_count > 0) { return true; } }
    return false;
}
}   // namespace

TEST_CASE("d0 runner: a spliced subset no legal order pays in full is refused (MTG_DRAGONSTORM_D0_SPLICE_REFUSE)")
{
    // Regression d0 s2857 gi855 T2, on two Mountains: {Seething Song, Desperate+splice, Desperate+splice,
    // Desperate, Dragonstorm} with three Desperates in hand. The order-free totals admit it -- the only order
    // that funds Seething casts a plain Desperate FIRST and then splices a copy that has left the hand. The
    // legal arrangement (the two spliced casts before the plain one) fails at its first cast, Seething, and
    // the payable fallback finds nothing legal either. The old test refuses only a failure AT a spliced cast,
    // so the d0 runner committed the set and cast one plain Desperate for nothing.
    ArmFu user(heurarm::DRAGONSTORM_USER_ORDER, true);
    const GameState s = BoardFu({ "Mountain", "Mountain" },
        { "Seething Song", "Desperate Ritual", "Desperate Ritual", "Desperate Ritual", "Dragonstorm" }, 2);
    const std::vector<Action> cands = { CastFu(s, "Seething Song"), CastFu(s, "Desperate Ritual", 1),
                                        CastFu(s, "Desperate Ritual", 1), CastFu(s, "Desperate Ritual"),
                                        CastFu(s, "Dragonstorm") };
    const std::vector<int> all = { 0, 1, 2, 3, 4 };
    // A spliced set that DOES pay in a legal order (four Mountains, two copies: spliced first 4 -> 6 red,
    // then the plain copy 2 -> +3) and a non-spliced set that does not pay at all (Seething on two lands).
    const GameState s4 = BoardFu({ "Mountain", "Mountain", "Mountain", "Mountain" },
                                 { "Desperate Ritual", "Desperate Ritual", "Dragonstorm" }, 4);
    const std::vector<Action> legal = { CastFu(s4, "Desperate Ritual", 1), CastFu(s4, "Desperate Ritual") };
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::DRAGONSTORM_D0_SPLICE_REFUSE, on);
        // Outside the depth-0 runner (the search's rollouts and searched frames): the old test, either arm.
        REQUIRE_FALSE(TurnSolver::InD0Runner());
        CHECK(DsProvFu().OrderedSubsetRealisable(s, cands, all));
        TurnSolver::GreedyPermit d0(TurnSolver::GreedySite::D0Runner, 0);
        REQUIRE(TurnSolver::InD0Runner());
        CHECK(DsProvFu().OrderedSubsetRealisable(s, cands, all) == !on);
        CHECK(DsProvFu().OrderedSubsetRealisable(s4, legal, { 0, 1 }));       // a legal order pays: kept
        CHECK(DsProvFu().OrderedSubsetRealisable(s, cands, { 0, 4 }));        // no splice: untouched
    }
    {
        // A USER-order provider hook: with the USER order off the whole test is off.
        ArmFu off(heurarm::DRAGONSTORM_USER_ORDER, false);
        ArmFu arm(heurarm::DRAGONSTORM_D0_SPLICE_REFUSE, true);
        TurnSolver::GreedyPermit d0(TurnSolver::GreedySite::D0Runner, 0);
        CHECK(DsProvFu().OrderedSubsetRealisable(s, cands, all));
    }
}

TEST_CASE("d0 runner: the gi855 hand on two lands does not commit the unpayable splice plan (MTG_DRAGONSTORM_D0_SPLICE_REFUSE)")
{
    // The same board through the d0 runner's own pick (TurnSolver::Solve under a D0Runner permit). With the
    // lever off it commits a spliced plan whose legal order cannot pay (the executor then casts the plain
    // Desperate alone); with it on, any spliced plan it still picks is paid in full by its realised order.
    ArmFu user(heurarm::DRAGONSTORM_USER_ORDER, true);
    GameState s = BoardFu({ "Mountain", "Mountain" },
        { "Seething Song", "Desperate Ritual", "Desperate Ritual", "Desperate Ritual", "Dragonstorm" }, 2);
    for (int k = 0; k < 4; ++k) { s.players[0].library[static_cast<std::size_t>(k)] = CardFu("Scourge of Valkas", 950 + k); }
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::DRAGONSTORM_D0_SPLICE_REFUSE, on);
        const TurnSolver::Plan plan = TurnSolver::Solve(s, /*is_pre_combat=*/true,
            TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
        std::vector<int> ord;
        for (int i = 0; i < static_cast<int>(plan.actions.size()); ++i)
        { if (plan.actions[i].kind == Action::Kind::CastFromHand) { ord.push_back(i); } }
        std::stable_sort(ord.begin(), ord.end(),
                         [&](int x, int y) { return CastOrderLess(s, plan.actions[x], plan.actions[y]); });
        ApplyDeckCastArrangement(s, plan.actions, ord);
        ApplyPayableCastOrder(s, plan.actions, ord);
        const bool pays = ExactOrderFirstUnpayable(s, plan.actions, ord) < 0;
        if (on) { CHECK((!PlanHasSpliceFu(plan) || pays)); }
        else    { CHECK(PlanHasSpliceFu(plan)); CHECK_FALSE(pays); }   // the old commit: the waste
    }
}

TEST_CASE("Pay-sac line reserve: Staunch Crewmate's {U} takes Fiery Islet, the Treasure stays for Dire Fleet Captain's {B} (MTG_PAY_SAC_LINE_RESERVE)")
{
    // mana-clean item 6, Pirates s30054695 T4: Mountain x2 + Fiery Islet + a Treasure, line {Staunch Crewmate {1}{U},
    // Dire Fleet Captain {B}{R}}. The pain band ranked the Islet's {U} behind the Treasure, so the Crewmate spent the
    // only {B} source and the Captain was unpayable. With the reserve the Treasure taps after every other land.
    GameState s0 = BoardFu({ "Mountain", "Fiery Islet", "Mountain", "Treasure Token" },
                           { "Staunch Crewmate", "Dire Fleet Captain" }, 4);
    ManaCost crew;
    crew.generic = 1;
    crew.blue = 1;
    ManaCost cap;
    cap.black = 1;
    cap.red = 1;
    ManaCost total = crew;
    AddManaCost(total, cap);
    for (const bool on : { true, false })
    {
        CAPTURE(on);
        ArmFu arm(heurarm::PAY_SAC_LINE_RESERVE, on);
        GameState s = s0;
        LineCostFu lc(total);
        REQUIRE(TapForCostDirect(s, crew, /*for_creature=*/true));
        int treasures = 0;
        for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Treasure Token") { ++treasures; } }
        CHECK(treasures == (on ? 1 : 0));
        CHECK(TapForCostDirect(s, cap, /*for_creature=*/true) == on);
    }
}

TEST_CASE("Line float, storage tier: Apex's generic spends a Mercadian Bazaar's counters to keep Kolaghan's {B} (MTG_LINE_SPARE_STORAGE)")
{
    // Dragonstorm s30086338 gi86338 T6 (USER 2026-11-18: "For Dragonstorm it should spend the counters if they are
    // required for the line."). Line {Pyretic, Pyretic, Desperate, Apex of Power, Dragonlord Kolaghan}: at Apex the
    // reserve holds Lotus Bloom's {B} and seven {R}; Mercadian Bazaar x2 (4 and 3 counters) and Sandstone Needle are
    // up. The plain drain pays Apex's {7} with the {B} too and taps the Needle for the rest -> no black for Kolaghan.
    GameState s0 = BoardFu({ "Mercadian Bazaar", "Mercadian Bazaar", "Sandstone Needle" }, {}, 6);
    s0.battlefield[0].storage_counters = 4;
    s0.battlefield[1].storage_counters = 3;
    PutDepletionCounters(s0, s0.battlefield[2], 2);
    s0.floating_mana.black = 1;
    s0.floating_mana.red   = 7;
    ManaCost apex;
    apex.generic = 7;
    apex.red = 3;
    ManaCost kol;
    kol.generic = 4;
    kol.black = 1;
    kol.red = 1;
    ManaCost line = apex;
    AddManaCost(line, kol);
    for (const bool unseen : { true, false })
    {
        for (const bool on : { true, false })
        {
            CAPTURE(unseen);
            CAPTURE(on);
            ArmFu arm(heurarm::LINE_SPARE_STORAGE, on);
            ArmFu rung(heurarm::LINE_FLOAT_TAP_FIRST, true);
            GameState s = s0;
            const bool prev_unseen = g_line_opens_unseen;
            g_line_opens_unseen = unseen;
            {
                LineCostFu lc(line);
                REQUIRE(TapForCostDirect(s, apex, /*for_creature=*/false));
            }
            g_line_opens_unseen = prev_unseen;
            CHECK(s.floating_mana.black == (on ? 1 : 0));
            // ON: the Needle stays up and the Bazaars pay the held pips. How many pips the {B} needs held is the
            // payer's own drain: a line that opens a breakpoint (Apex) drains generic in WUBRG order, so the {B} goes
            // first and all seven are held (both Bazaars, 4 + 3); a named-only line drains the red surplus first, so
            // three are held and the smallest Bazaar that covers them (3 counters) pays alone.
            CHECK(s.battlefield[0].tapped == (on && unseen));
            CHECK(s.battlefield[1].tapped == on);
            CHECK(s.battlefield[2].tapped == !on);
            // Apex's ten red, then Kolaghan: payable only with the {B} kept.
            s.floating_mana.red += 10;
            CHECK(TapForCostDirect(s, kol, /*for_creature=*/true) == on);
        }
    }
    {
        // NOT REQUIRED (the line owes no black): the Bazaars keep their counters on both arms, taps identical.
        ManaCost pyre;
        pyre.generic = 1;
        pyre.red = 1;
        ManaCost line_r = apex;
        AddManaCost(line_r, pyre);
        std::vector<bool> t_on, t_off;
        for (const bool on : { true, false })
        {
            ArmFu arm(heurarm::LINE_SPARE_STORAGE, on);
            GameState s = s0;
            LineCostFu lc(line_r);
            REQUIRE(TapForCostDirect(s, apex, /*for_creature=*/false));
            CHECK_FALSE(s.battlefield[0].tapped);
            CHECK_FALSE(s.battlefield[1].tapped);
            for (const Permanent& p : s.battlefield) { (on ? t_on : t_off).push_back(p.tapped); }
        }
        CHECK(t_on == t_off);
    }
    {
        // NOT REQUIRED (another untapped source makes black: a Swamp): the counters stay banked, taps identical.
        GameState sb = s0;
        PutFu(sb, "Swamp", 399);
        std::vector<bool> t_on, t_off;
        for (const bool on : { true, false })
        {
            ArmFu arm(heurarm::LINE_SPARE_STORAGE, on);
            GameState s = sb;
            LineCostFu lc(line);
            REQUIRE(TapForCostDirect(s, apex, /*for_creature=*/false));
            CHECK_FALSE(s.battlefield[0].tapped);
            CHECK_FALSE(s.battlefield[1].tapped);
            for (const Permanent& p : s.battlefield) { (on ? t_on : t_off).push_back(p.tapped); }
        }
        CHECK(t_on == t_off);
    }
}

TEST_CASE("Exec-feas total ceiling: Apex's ten-mana float is supply -- {Ruby Medallion x2, Apex} pays Apex-first (MTG_EF_TOTAL_CEIL)")
{
    // Dragonstorm smoke d5 s1001 gi126 (a T6 search node; MTG_EF_TOTAL_CEIL_VERIFY MISMATCH). Board: Mercadian Bazaar
    // with four storage counters ({R}x4), Sandstone Needle ({R}{R}), Mountain ({R}), Lotus Bloom (three of one colour,
    // on demand): ten mana. `combined` prices the subset at 2 + 2 + {5}{R}{R}{R} = 12 (both Medallions credited to
    // Apex), so a ceiling of ten refused it -- but Apex cast FIRST costs exactly the ten and floats ten red, and the
    // two Medallions are paid out of the float. Legal (CR 601.2: Apex's "add ten mana" resolves before the next cast
    // is begun), so the line must be enumerated.
    GameState s = BoardFu({ "Mercadian Bazaar", "Sandstone Needle", "Mountain" },
                          { "Ruby Medallion", "Ruby Medallion", "Apex of Power" }, 6);
    s.battlefield[0].storage_counters = 4;
    PutFu(s, "Lotus Bloom", 320);
    REQUIRE(AvailableManaPool(s).Total() == 10);
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int ruby = 0, apex = 0;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            ruby += a.card_name.str() == "Ruby Medallion";
            apex += a.card_name.str() == "Apex of Power";
        }
        if (ruby == 2 && apex == 1) { found = true; break; }
    }
    CHECK(found);
}

TEST_CASE("Exec-feas pips ceiling (ef-scalar): the first Apex's float is supply -- {Ruby Medallion, Apex x2} pays Apex-first")
{
    // The ef-total defect (above), one check earlier: ef-scalar refuses a subset whose coloured pips exceed the flat
    // supply, and it never counted the float a member's resolution adds. Board: five Mountains and five Ruby Medallions
    // (pool 5). Subset pips: two Apex of Power, {R}{R}{R} each = 6 > 5, so ef-scalar refused it -- but the first Apex
    // costs {2}{R}{R}{R} = the five Mountains and floats ten red, and the hand Medallion ({2}) and the second Apex
    // (now {1}{R}{R}{R}) are paid out of the ten. Legal (CR 601.2), and the odometer admits it (the two-copy
    // ApexPairGateCredit), so the line must be enumerated. EfScalarMemberSupply. (A single Apex with a non-Apex member
    // paid from its float never reaches this check: the selection gates credit only the pair.)
    GameState s = BoardFu({ "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" },
                          { "Ruby Medallion", "Apex of Power", "Apex of Power" }, 6);
    for (int k = 0; k < 5; ++k) { PutFu(s, "Ruby Medallion", 330 + k); }
    REQUIRE(AvailableManaPool(s).Total() == 5);
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int ruby = 0, apex = 0;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            ruby += a.card_name.str() == "Ruby Medallion";
            apex += a.card_name.str() == "Apex of Power";
        }
        if (ruby == 1 && apex == 2) { found = true; break; }
    }
    CHECK(found);
}

TEST_CASE("Exec-feas Aura ceiling (ef-aura-scalar): the first Apex's float is supply -- {Wild Growth, Apex x2}")
{
    // ef-aura-scalar prices an Aura-only-interaction subset at pool + the Aura's bonus; it never counted the float a
    // member's resolution adds. Board: Forest + ten Mountains (pool 11). {Wild Growth, Apex, Apex} costs 21 against
    // 11 + 1, so it was refused -- but Wild Growth ({G}, the Forest) enchants a Mountain, the ten Mountains (one now
    // {R}{G}) pay the first Apex, and its ten red pay the second Apex cast from hand (the ApexVisibleLineMana pair).
    GameState s = BoardFu({ "Forest", "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Mountain",
                            "Mountain", "Mountain", "Mountain", "Mountain" },
                          { "Wild Growth", "Apex of Power", "Apex of Power" }, 6);
    s.deck_has_land_aura = true;
    REQUIRE(AvailableManaPool(s).Total() == 11);
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int growth = 0, apex = 0;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            growth += a.card_name.str() == "Wild Growth";
            apex += a.card_name.str() == "Apex of Power";
        }
        if (growth == 1 && apex == 2) { found = true; break; }
    }
    CHECK(found);
}

TEST_CASE("Exec-feas admission (ef-no-interact): a hand-cast Apex's float is an interaction -- the bare {Apex x2} pair")
{
    // The two-Apex pair the odometer admits for its float (ApexPairGateCredit) was refused by the rescue's admission
    // test: Apex is no ritual, rock, reducer, untapper or Aura, so the subset read as non-interacting and was never
    // walked. Ten Mountains pay the first Apex; its ten red pay the second (cast from hand, CR 601.2).
    GameState s = BoardFu({ "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Mountain",
                            "Mountain", "Mountain", "Mountain" },
                          { "Apex of Power", "Apex of Power" }, 6);
    REQUIRE(AvailableManaPool(s).Total() == 10);
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int apex = 0;
        for (const Action& a : p.actions) { apex += a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Apex of Power"; }
        if (apex == 2) { found = true; break; }
    }
    CHECK(found);
}

TEST_CASE("Sequential payment walk: a fresh Worn Powerstone joins TAPPED (enters_tapped, CR 614.1c)")
{
    // The enumeration's sequential walk (SeqWalkFixedOrder, reached through OrderPaysSequentially) joined a cast mana
    // rock to its scratch board untapped, ignoring "This artifact enters tapped", so a Worn Powerstone cast this turn
    // paid {C}{C} for a later member: the walk over-admitted subsets the real apply cannot pay (found by
    // MTG_EF_SCALAR_VERIFY: every ef-aura-scalar "mismatch" on smoke was this). Four Mountains: Powerstone {3} leaves one,
    // and Ruby Medallion {2} could only be paid by the fresh Powerstone -- refused.
    const GameState s = BoardFu({ "Mountain", "Mountain", "Mountain", "Mountain" },
                                { "Worn Powerstone", "Ruby Medallion" });
    const std::vector<Action> acts = { CastFu(s, "Worn Powerstone"), CastFu(s, "Ruby Medallion") };
    CHECK_FALSE(TurnSolver::OrderPaysSequentially(s, acts, { 0, 1 }));
    CHECK_FALSE(TurnSolver::OrderPaysSequentially(s, acts, { 1, 0 }));
    bool both = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    { if (CastsBoth(p, "Worn Powerstone", "Ruby Medallion")) { both = true; } }
    CHECK_FALSE(both);

    // Control: a Powerstone ALREADY on the battlefield untapped is a source like any other -- the same subset pays,
    // the old Powerstone's {C}{C} covering the Medallion after three Mountains pay the new one.
    GameState c = s;
    PutFu(c, "Worn Powerstone", 340);
    CHECK(TurnSolver::OrderPaysSequentially(c, acts, { 0, 1 }));
    bool both_c = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(c, true))
    { if (CastsBoth(p, "Worn Powerstone", "Ruby Medallion")) { both_c = true; } }
    CHECK(both_c);
}
