// Grozoth G2 (2026-12-25): the deck's new cards. Research drafts: logs/grozoth/drafts/{A,B,C}-*.md.
//
//  Grozoth           ETB multi-tutor (any number, mana value EXACTLY 9, any type) + "{4}: loses defender"
//  Myojin            divinity counter only when CAST from hand; indestructible while it has one; the put ability
//                    (the contested Nullstone Gargoyle is a searched in/out bit)
//  Ancient Stirrings look 5, take up to one COLORLESS card ("you may": the empty pick)
//  Trinket Mage      ETB tutor for an artifact of mana value <= 1
//  Azusa             two extra land drops
//  Nullstone Gargoyle counters OUR first noncreature spell of each turn
//  Mana Reflection   every {T} mana ability makes twice the mana, in the same type(s)
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/SpellEffects.h"
#include "core/EffectHandler.h"
#include "core/HeuristicDefaults.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/ManaPayment.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void LoadG2()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& D2(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int g_n2 = 5000;

int Put2(GameState& s, const std::string& name, bool tapped = false, bool sick = false)
{
    Permanent p;
    p.card              = D2(name).card;
    p.card.m_number     = ++g_n2;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.tapped            = tapped;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

Card Card2(const std::string& name)
{
    Card c = D2(name).card;
    c.m_number = ++g_n2;
    return c;
}

void Hand2(GameState& s, const std::string& name) { s.players[0].hand.push_back(Card2(name)); }

GameState Fresh2(const std::vector<std::string>& library = {})
{
    LoadG2();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    for (const std::string& n : library) { s.players[0].library.push_back(Card2(n)); }
    for (int i = 0; i < 20; ++i)
    {
        Card c = D2("Leatherback Baloth").card;
        c.m_number = 9000 + i;
        s.players[0].library.push_back(c);
        Card o = c;
        o.m_number = 9500 + i;
        s.players[1].library.push_back(o);
    }
    return s;
}

int HandCount(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

const Permanent* Find2(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return &p; } }
    return nullptr;
}

int Divinity(const Permanent& p)
{
    for (const Counter& c : p.counters) { if (c.type == Counter::Type::Divinity) { return c.count; } }
    return 0;
}

void ResolveAll2(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

GameState SearchedMain2(const GameState& s, int depth)
{
    TurnSolver::ClearPerGameCaches();
    AIEngine eng(MulliganProfile::DefaultProfile(), depth, 0);
    GameState t = s;
    eng.TakeTurn(t, true, ResolveAll2);
    return t;
}

}   // namespace

TEST_CASE("Grozoth: the ETB takes every mana-value-9 card of any type, and nothing else")
{
    GameState s = Fresh2({ "Iona, Shield of Emeria", "Terastodon", "Void Winnower", "Forest", "Grozoth",
                           "Nullstone Gargoyle", "Tooth and Nail" });
    const std::size_t lib_before = s.players[0].library.size();
    const int g = Put2(s, "Grozoth", false, true);
    FireOwnEtbTriggers(s, 0, g, std::string(), kEtbKxHeuristic);
    CHECK(HandCount(s, "Iona, Shield of Emeria") == 1);
    CHECK(HandCount(s, "Void Winnower") == 1);
    CHECK(HandCount(s, "Grozoth") == 1);
    CHECK(HandCount(s, "Nullstone Gargoyle") == 1);
    CHECK(HandCount(s, "Terastodon") == 0);   // mana value 8
    CHECK(HandCount(s, "Tooth and Nail") == 0);
    CHECK(HandCount(s, "Forest") == 0);
    CHECK(s.players[0].library.size() == lib_before - 4);
}

TEST_CASE("Grozoth: {4} removes defender until cleanup; offered only on a useful copy")
{
    GameState s = Fresh2();
    const int g = Put2(s, "Grozoth");
    const int sick = Put2(s, "Grozoth", false, true);
    const Permanent& gp = s.battlefield[static_cast<std::size_t>(g)];
    CHECK(gp.HasKeyword(Keyword::Defender));
    CHECK_FALSE(CanAttackFull(gp, s.battlefield, 0));
    CHECK(SelfLoseDefenderUseful(s, gp, 0));
    CHECK_FALSE(SelfLoseDefenderUseful(s, s.battlefield[static_cast<std::size_t>(sick)], 0));   // summoning-sick
    CHECK(PermAbilitySourceLive(s, 0, gp.card.m_number, PermAbilityMode::SelfLoseDefender, nullptr));
    CHECK_FALSE(PermAbilitySourceLive(s, 0, s.battlefield[static_cast<std::size_t>(sick)].card.m_number,
                                      PermAbilityMode::SelfLoseDefender, nullptr));
    ApplyPermAbility(s, 0, gp.card.m_number, PermAbilityMode::SelfLoseDefender);
    const Permanent& after = s.battlefield[static_cast<std::size_t>(g)];
    CHECK(after.temp_lost_defender);
    CHECK_FALSE(after.HasKeyword(Keyword::Defender));
    CHECK(CanAttackFull(after, s.battlefield, 0));
    // A second activation is never offered (it changes nothing).
    CHECK_FALSE(PermAbilitySourceLive(s, 0, after.card.m_number, PermAbilityMode::SelfLoseDefender, nullptr));
}

TEST_CASE("Grozoth: the searched main unlocks an untapped Grozoth when {4} is spare")
{
    GameState s = Fresh2();
    Put2(s, "Grozoth");
    for (int i = 0; i < 4; ++i) { Put2(s, "Forest"); }
    s.players[1].life = 9;
    const GameState t = SearchedMain2(s, 2);
    const Permanent* g = Find2(t, "Grozoth");
    REQUIRE(g != nullptr);
    CHECK(g->temp_lost_defender);
}

TEST_CASE("Myojin: a divinity counter only when cast from hand; indestructible while it has one")
{
    GameState s = Fresh2();
    StackEntry cast;
    cast.type             = StackEntry::EntryType::Spell;
    cast.source           = Card2("Myojin of Life's Web");
    cast.controller_index = 0;
    cast.cast_from_hand   = true;
    EffectHandler::Resolve(s, cast, D2("Myojin of Life's Web"));
    const Permanent* m = Find2(s, "Myojin of Life's Web");
    REQUIRE(m != nullptr);
    CHECK(Divinity(*m) == 1);
    CHECK(m->HasKeyword(Keyword::Indestructible));

    GameState t = Fresh2();
    StackEntry put = cast;
    put.source = Card2("Myojin of Life's Web");
    put.cast_from_hand = false;   // e.g. cast off the top / from exile: no counter
    EffectHandler::Resolve(t, put, D2("Myojin of Life's Web"));
    const Permanent* m2 = Find2(t, "Myojin of Life's Web");
    REQUIRE(m2 != nullptr);
    CHECK(Divinity(*m2) == 0);
    CHECK_FALSE(m2->HasKeyword(Keyword::Indestructible));
}

TEST_CASE("Myojin: the put spends the counter; Nullstone Gargoyle is a searched in/out bit")
{
    for (int pin : { -1, 0, 1 })
    {
        GameState s = Fresh2();
        const int m = Put2(s, "Myojin of Life's Web", false, true);
        s.battlefield[static_cast<std::size_t>(m)].counters.Add(Counter::Type::Divinity, 1);
        Hand2(s, "Iona, Shield of Emeria");
        Hand2(s, "Nullstone Gargoyle");
        Hand2(s, "Tooth and Nail");
        Hand2(s, "Myojin of Life's Web");   // a second copy of a legend we control: never put
        const int src = s.battlefield[static_cast<std::size_t>(m)].card.m_number;
        CHECK(PermAbilitySourceLive(s, 0, src, PermAbilityMode::RemoveDivinityPutCreatures, nullptr));
        std::vector<std::string> contested;
        DivinityPutCandidates(s, 0, &contested);
        REQUIRE(contested.size() == 1);
        CHECK(contested[0] == "Nullstone Gargoyle");
        {
            const DivinityPutPinScope pin_scope(pin);
            ApplyPermAbility(s, 0, src, PermAbilityMode::RemoveDivinityPutCreatures);
        }
        CHECK(Find2(s, "Iona, Shield of Emeria") != nullptr);
        CHECK((Find2(s, "Nullstone Gargoyle") != nullptr) == (pin == 1));
        CHECK(HandCount(s, "Tooth and Nail") == 1);
        CHECK(HandCount(s, "Myojin of Life's Web") == 1);
        CHECK(Divinity(*Find2(s, "Myojin of Life's Web")) == 0);
        // The counter is spent: no second activation.
        CHECK_FALSE(PermAbilitySourceLive(s, 0, src, PermAbilityMode::RemoveDivinityPutCreatures, nullptr));
    }
}

TEST_CASE("Ancient Stirrings: only colourless cards are offered; nothing colourless -> the empty pick")
{
    GameState s = Fresh2();
    const CardDefinition& st = D2("Ancient Stirrings");
    std::vector<Card> looked = { Card2("Grozoth"), Card2("Forest"), Card2("Iona, Shield of Emeria"),
                                 Card2("Amulet of Vigor"), Card2("Tooth and Nail") };
    const auto cands = LookTakeCandidates(s, looked, 1, &st.params);
    REQUIRE(cands.size() == 2);
    std::vector<std::string> names;
    for (const auto& c : cands) { REQUIRE(c.size() == 1); names.push_back(looked[static_cast<std::size_t>(c[0])].m_name.str()); }
    std::sort(names.begin(), names.end());
    CHECK(names == std::vector<std::string>{ "Amulet of Vigor", "Forest" });

    std::vector<Card> coloured = { Card2("Grozoth"), Card2("Iona, Shield of Emeria"), Card2("Tooth and Nail"),
                                   Card2("Terastodon"), Card2("Trinket Mage") };
    const auto none = LookTakeCandidates(s, coloured, 1, &st.params);
    REQUIRE(none.size() == 1);
    CHECK(none[0].empty());

    // The sizer agrees with the candidate list (the fan's width).
    GameState t = Fresh2({ "Grozoth", "Forest", "Iona, Shield of Emeria", "Amulet of Vigor", "Tooth and Nail" });
    CHECK(LookTakeCandidateCount(t, 0, st.params) == 2);
    GameState u = Fresh2({ "Grozoth", "Iona, Shield of Emeria", "Tooth and Nail", "Terastodon", "Trinket Mage" });
    CHECK(LookTakeCandidateCount(u, 0, st.params) == 1);

    // Resolution: the default takes the top-ranked colourless card; the rest go to the bottom in look order.
    const std::size_t lib = t.players[0].library.size();
    ResolveLookTakeN(t, 0, st);
    CHECK(t.players[0].hand.size() == 1);
    CHECK(t.players[0].hand[0].m_name.str() != "Grozoth");
    CHECK(t.players[0].library.size() == lib - 1);
    ResolveLookTakeN(u, 0, st);
    CHECK(u.players[0].hand.empty());
}

TEST_CASE("Trinket Mage: the ETB finds an artifact of mana value 1 or less")
{
    GameState s = Fresh2({ "Nullstone Gargoyle", "Forest", "Sol Ring" });
    const int m = Put2(s, "Trinket Mage", false, true);
    FireOwnEtbTriggers(s, 0, m, std::string(), kEtbKxHeuristic);
    CHECK(HandCount(s, "Sol Ring") == 1);
    CHECK(HandCount(s, "Nullstone Gargoyle") == 0);
    CHECK(D2("Trinket Mage").params.tutor_optional);
}

TEST_CASE("Azusa: two extra land drops")
{
    GameState s = Fresh2();
    CHECK(StaticExtraLandDrops(s, 0) == 0);
    Put2(s, "Azusa, Lost but Seeking");
    CHECK(StaticExtraLandDrops(s, 0) == 2);
}

TEST_CASE("Nullstone Gargoyle: our first noncreature spell each turn is countered, creatures are not counted")
{
    GameState s = Fresh2();
    s.deck_has_first_noncreature_counter = true;
    CHECK_FALSE(FirstNoncreatureCounterApplies(s, D2("Sol Ring")));   // no Gargoyle out
    Put2(s, "Nullstone Gargoyle");
    CHECK(FirstNoncreatureCounterApplies(s, D2("Sol Ring")));
    CHECK_FALSE(NoteNoncreatureCast(s, D2("Trinket Mage")));          // a creature spell: not counted
    CHECK(s.noncreature_spells_cast_this_turn == 0);
    CHECK(NoteNoncreatureCast(s, D2("Sol Ring")));                     // the first: countered
    CHECK_FALSE(NoteNoncreatureCast(s, D2("Amulet of Vigor")));        // the second: resolves
    // A noncreature spell cast BEFORE the Gargoyle arrived protects the next one (ruling 2005-10-01).
    GameState t = Fresh2();
    t.deck_has_first_noncreature_counter = true;
    CHECK_FALSE(NoteNoncreatureCast(t, D2("Exploration")));
    Put2(t, "Nullstone Gargoyle");
    CHECK_FALSE(NoteNoncreatureCast(t, D2("Sol Ring")));
}

TEST_CASE("Nullstone Gargoyle: the searched turn loses exactly one of two noncreature casts")
{
    GameState s = Fresh2();
    s.deck_has_first_noncreature_counter = true;
    Put2(s, "Nullstone Gargoyle");
    for (int i = 0; i < 2; ++i) { Put2(s, "Forest"); }
    Hand2(s, "Sol Ring");
    Hand2(s, "Amulet of Vigor");
    const GameState t = SearchedMain2(s, 2);
    const bool ring = Find2(t, "Sol Ring") != nullptr;
    const bool amulet = Find2(t, "Amulet of Vigor") != nullptr;
    int gy = 0;
    for (const Card& c : t.players[0].graveyard)
    { if (c.m_name.str() == "Sol Ring" || c.m_name.str() == "Amulet of Vigor") { ++gy; } }
    // Both cast (2 mana), one countered: exactly one on the battlefield and one in the graveyard. (Sol Ring first
    // would let its mana cast a third spell; the point here is the counter, not the order.)
    CHECK(static_cast<int>(ring) + static_cast<int>(amulet) == 1);
    CHECK(gy == 1);
    CHECK(t.noncreature_spells_cast_this_turn == 2);
}

TEST_CASE("Nullstone Gargoyle: the first-noncreature axis finds the bait line in either hand order")
{
    // A live Gargoyle (attacking for 4), two Forests, opponent at 12. Hand: Ancient Stirrings, Sol Ring, Questing
    // Beast (4/4 haste, {2}{G}{G}). The T5 kill needs Sol Ring on the battlefield by T5 (2 Forests + {C}{C} cast the
    // Beast: 4 + 4 + the T4 swing). Whatever is cast first on T4 is countered, so the only T5 line is the bait:
    // Stirrings first (countered), then Sol Ring. It must be found whichever spell the hand lists first.
    for (int order = 0; order < 2; ++order)
    {
        GameState s = Fresh2();
        s.deck_has_first_noncreature_counter = true;
        s.players[1].life = 12;
        Put2(s, "Nullstone Gargoyle");
        for (int i = 0; i < 2; ++i) { Put2(s, "Forest"); }
        if (order == 0) { Hand2(s, "Ancient Stirrings"); Hand2(s, "Sol Ring"); }
        else            { Hand2(s, "Sol Ring"); Hand2(s, "Ancient Stirrings"); }
        Hand2(s, "Questing Beast");
        const GameState t = SearchedMain2(s, 3);
        CAPTURE(order);
        CHECK(Find2(t, "Sol Ring") != nullptr);
        CHECK(HandCount(t, "Ancient Stirrings") == 0);
    }
}

namespace
{
ManaCost Mc(int generic, int g = 0, int u = 0, int r = 0)
{
    ManaCost c;
    c.generic = generic; c.green = g; c.blue = u; c.red = r;
    return c;
}
// Both payers on a copy: the executor (AIEngine::TapForCost via the seam) and the rollout (TapForCostDirect).
bool PaysBoth(const GameState& board, const ManaCost& cost, GameState* exec_out = nullptr)
{
    GameState e = board;
    AIEngine eng;
    ManaPool avail = AvailableManaPool(e);
    const bool ok_e = MtgTestSeam::TapForCost(eng, e, cost, avail, /*for_creature=*/false);
    GameState r = board;
    const bool ok_r = TapForCostDirect(r, cost, /*for_creature=*/false);
    CHECK(ok_e == ok_r);
    if (exec_out != nullptr) { *exec_out = e; }
    return ok_e && ok_r;
}
GameState ReflectionBoard(int copies)
{
    GameState s = Fresh2();
    s.deck_has_tap_doubler = true;
    for (int i = 0; i < copies; ++i) { Put2(s, "Mana Reflection"); }
    return s;
}
}   // namespace

TEST_CASE("Mana Reflection: two Forests pay {4}, three do not pay {7}; two copies quadruple")
{
    GameState s = ReflectionBoard(1);
    Put2(s, "Forest"); Put2(s, "Forest");
    CHECK(TapManaMultiplier(s, 0) == 2);
    CHECK(AvailableManaPool(s).Total() == 4);
    CHECK(PaysBoth(s, Mc(4)));
    CHECK_FALSE(PaysBoth(s, Mc(5)));
    GameState two = ReflectionBoard(2);
    Put2(two, "Forest");
    CHECK(TapManaMultiplier(two, 0) == 4);
    CHECK(PaysBoth(two, Mc(4)));
    CHECK_FALSE(PaysBoth(two, Mc(5)));
    // Without the deck stamp nothing doubles (every other deck).
    GameState off = s;
    off.deck_has_tap_doubler = false;
    CHECK(AvailableManaPool(off).Total() == 2);
    CHECK_FALSE(PaysBoth(off, Mc(3)));
}

TEST_CASE("Mana Reflection: Sol Ring makes four colourless")
{
    GameState s = ReflectionBoard(1);
    Put2(s, "Sol Ring");
    CHECK(PaysBoth(s, Mc(4)));
    CHECK_FALSE(PaysBoth(s, Mc(5)));
}

TEST_CASE("Mana Reflection: a dual makes GG or UU from one tap, never GU")
{
    GameState s = ReflectionBoard(1);
    Put2(s, "Breeding Pool");
    CHECK(PaysBoth(s, Mc(0, 2)));
    CHECK(PaysBoth(s, Mc(0, 0, 2)));
    CHECK_FALSE(PaysBoth(s, Mc(0, 1, 1)));
    Put2(s, "Breeding Pool");
    CHECK(PaysBoth(s, Mc(0, 1, 1)));
}

TEST_CASE("Mana Reflection: Gemstone Mine makes two of one colour and loses one counter")
{
    GameState s = ReflectionBoard(1);
    const int mi = Put2(s, "Gemstone Mine");
    s.battlefield[static_cast<std::size_t>(mi)].charge_counters = 2;
    GameState after;
    CHECK(PaysBoth(s, Mc(0, 0, 0, 2), &after));
    const Permanent* m = Find2(after, "Gemstone Mine");
    REQUIRE(m != nullptr);
    CHECK(m->charge_counters == 1);
    CHECK_FALSE(PaysBoth(s, Mc(0, 1, 0, 1)));
}

TEST_CASE("Mana Reflection: a committed Karoo float makes each colour twice")
{
    GameState s = ReflectionBoard(1);
    const int k = Put2(s, "Simic Growth Chamber");
    Permanent& kp = s.battlefield[static_cast<std::size_t>(k)];
    kp.tapped = true;
    FloatSourceTapCommitted(s, 0, D2("Simic Growth Chamber"), &kp);
    CHECK(s.floating_mana.green == 2);
    CHECK(s.floating_mana.blue == 2);
    CHECK(s.floating_mana.Total() == 4);
}
