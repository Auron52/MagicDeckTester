// Bring to Light (Last Stand group C, 2026-12-24): "Converge -- Search your library for a creature, instant, or
// sorcery card with mana value less than or equal to the number of colors of mana spent to cast this spell, exile that
// card, then shuffle. You may cast that card without paying its mana cost." Covers the converge mask bills, the pin
// codec, the cast fan (F1 fold, the free spell's pins), both resolution worlds (the rollout's apply_one and the
// executor's EffectHandler), converge 0 on a free cast, the MV filter, a declined card staying exiled, Last Stand
// without a creature not being cast, Bring to Light from Bring to Light, and the LastStandProvider target policy.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void EnsureCardsBtl()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefBtl(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardBtl(const std::string& name, int number)
{
    Card c = DefBtl(name).card;
    c.m_number = number;
    return c;
}

void PutBtl(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card              = CardBtl(name, number);
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}

// Five basics (one per colour) untapped, Bring to Light in hand, a library holding the deck's candidates.
GameState BaseBtl(const DecisionProvider* prov = nullptr)
{
    static const VialProvider vp;
    EnsureCardsBtl();
    GameState s;
    s.m_provider          = prov != nullptr ? prov : &vp;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    PutBtl(s, "Plains", 11, 0);
    PutBtl(s, "Island", 12, 0);
    PutBtl(s, "Swamp", 13, 0);
    PutBtl(s, "Mountain", 14, 0);
    PutBtl(s, "Forest", 15, 0);
    s.players[0].hand.push_back(CardBtl("Bring to Light", 31));
    s.players[0].library.push_back(CardBtl("Last Stand", 101));
    s.players[0].library.push_back(CardBtl("Dryad of the Ilysian Grove", 102));
    s.players[0].library.push_back(CardBtl("Farseek", 103));
    s.players[0].library.push_back(CardBtl("Dryad Arbor", 104));
    s.players[0].library.push_back(CardBtl("Bring to Light", 105));
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(CardBtl("Forest", 900 + k)); }
    return s;
}

template <class Zone>
bool InZone(const Zone& z, const std::string& n)
{
    for (const Card& c : z) { if (c.m_name.str() == n) { return true; } }
    return false;
}

bool OnBattlefield(const GameState& s, const std::string& n)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [&](const Permanent& p) { return p.card.m_name.str() == n; });
}

std::vector<Action> BtlCasts(const GameState& s)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Bring to Light") { out.push_back(a); } }
    return out;
}

const Action* FindPin(const std::vector<Action>& v, const std::string& pin, int mask = -1)
{
    for (const Action& a : v)
    { if (a.tutor_target.str() == pin && (mask < 0 || a.chosen_x == mask)) { return &a; } }
    return nullptr;
}

GameState ApplyOne(const GameState& s, const Action& a)
{
    TurnSolver::Plan p;
    p.actions.push_back(a);
    GameState after = s;
    TurnSolver::ApplyPlan(after, p, /*is_pre_combat=*/true);
    return after;
}

constexpr int kW = 1, kU = 2, kB = 4, kR = 8;

}  // namespace

TEST_CASE("Bring to Light: converge mask bills (specialise the generic, colours = converge)")
{
    EnsureCardsBtl();
    const CardDefinition& btl = DefBtl("Bring to Light");
    const ManaCost printed = btl.card.m_mana_cost;   // {3}{G}{U}
    CHECK(ConvergeOfBill(printed) == 2);
    CHECK(MaxConvergeOfBill(printed) == 5);
    ManaCost five = printed;
    ApplyConvergeMask(five, btl.params, kW | kB | kR);
    CHECK(five.generic == 0);
    CHECK(five.white == 1);
    CHECK(five.black == 1);
    CHECK(five.red == 1);
    CHECK(five.ManaValue() == printed.ManaValue());   // ruling: you cannot pay more to spend more colours
    CHECK(ConvergeOfBill(five) == 5);
    ManaCost same = printed;
    ApplyConvergeMask(same, btl.params, kU);          // blue is already a pip of the bill: no change
    CHECK(same == printed);
    ManaCost other = printed;
    ApplyConvergeMask(other, DefBtl("Farseek").params, kW);   // not a converge card: no change
    CHECK(other == printed);
    CHECK(ConvergeMasksOfSize(printed, 0) == std::vector<int>{ 0 });
    CHECK(ConvergeMasksOfSize(printed, 1) == std::vector<int>{ kW, kB, kR });
    CHECK(ConvergeMasksOfSize(printed, 3) == std::vector<int>{ kW | kB | kR });
    CHECK(ConvergeMasksOfSize(printed, 4).empty());   // only three colours are absent
    CHECK(ConvergeMaskLabel(kW | kB | kR) == "WBR");
}

TEST_CASE("Bring to Light: the pin codec")
{
    ConvergeTutorPin p = DecodeConvergeTutorPin("");
    CHECK_FALSE(p.pinned);
    p = DecodeConvergeTutorPin(kTutorDeclineTarget);
    CHECK(p.fail);
    p = DecodeConvergeTutorPin("Last Stand");
    CHECK(p.found == "Last Stand");
    CHECK_FALSE(p.decline);
    CHECK(p.inner.empty());
    p = DecodeConvergeTutorPin(EncodeConvergeTutorPin("Global Ruin", true, ""));
    CHECK(p.found == "Global Ruin");
    CHECK(p.decline);
    p = DecodeConvergeTutorPin(EncodeConvergeTutorPin("Grim Tutor", false, "Last Stand"));
    CHECK(p.found == "Grim Tutor");
    CHECK(p.inner == "Last Stand");
}

TEST_CASE("Bring to Light: the cast fan offers each target at its minimal colour spend (F1)")
{
    GameState s = BaseBtl();
    PutBtl(s, "Llanowar Elves", 41, 1);   // an opponent creature: Last Stand's target
    const std::vector<Action> casts = BtlCasts(s);
    REQUIRE_FALSE(casts.empty());
    // Last Stand (MV 5): converge 5 only, the one mask {W,B,R}; its creature target pinned by card number (the
    // opponent's Elves: one variant per creature identity class on either side, review 2026-12-24).
    const Action* ls = FindPin(casts, "Last Stand");
    REQUIRE(ls != nullptr);
    CHECK(ls->chosen_x == (kW | kB | kR));
    CHECK(ls->enchant_target == 41);
    CHECK(ls->cost.generic == 0);
    CHECK(ConvergeOfBill(ls->cost) == 5);
    // Dryad of the Ilysian Grove (MV 3): each one-colour mask, nothing wider.
    for (int m : { kW, kB, kR }) { CHECK(FindPin(casts, "Dryad of the Ilysian Grove", m) != nullptr); }
    CHECK(FindPin(casts, "Dryad of the Ilysian Grove", 0) == nullptr);
    CHECK(FindPin(casts, "Dryad of the Ilysian Grove", kW | kB) == nullptr);
    // Farseek (MV 2) and fail to find: the plain bill.
    CHECK(FindPin(casts, "Farseek", 0) != nullptr);
    CHECK(FindPin(casts, "Farseek", kW) == nullptr);
    CHECK(FindPin(casts, kTutorDeclineTarget, 0) != nullptr);
    // The generic provider folds no take: the decline is a searched variant too.
    CHECK(FindPin(casts, "Dryad of the Ilysian Grove|-", kW) != nullptr);
    // Every variant carries the bill its mask names.
    for (const Action& a : casts)
    {
        ManaCost want = DefBtl("Bring to Light").card.m_mana_cost;
        ApplyConvergeMask(want, DefBtl("Bring to Light").params, a.chosen_x);
        CHECK(a.cost == want);
    }
}

TEST_CASE("Bring to Light (rollout): converge 5 finds Last Stand and casts it free")
{
    GameState s = BaseBtl();
    PutBtl(s, "Llanowar Elves", 41, 1);
    const std::vector<Action> casts = BtlCasts(s);
    const Action* ls = FindPin(casts, "Last Stand");
    REQUIRE(ls != nullptr);
    const GameState after = ApplyOne(s, *ls);
    CHECK_FALSE(InZone(after.players[0].library, "Last Stand"));
    CHECK_FALSE(InZone(after.exile, "Last Stand"));
    CHECK(InZone(after.players[0].graveyard, "Last Stand"));    // cast and resolved
    CHECK(after.players[1].life == 18);                          // one Swamp: the opponent loses 2
    CHECK(InZone(after.players[0].graveyard, "Bring to Light"));
    // All five lands tapped: the converge-5 bill.
    int tapped = 0;
    for (const Permanent& p : after.battlefield) { if (p.controller_index == 0 && p.card.IsLand() && p.tapped) { ++tapped; } }
    CHECK(tapped == 5);
}

TEST_CASE("Bring to Light (rollout): the MV filter and a declined card")
{
    GameState s = BaseBtl();
    const std::vector<Action> casts = BtlCasts(s);
    // A converge-3 cast: Dryad of the Ilysian Grove found and cast.
    const Action* dryad = FindPin(casts, "Dryad of the Ilysian Grove", kB);
    REQUIRE(dryad != nullptr);
    const GameState cast = ApplyOne(s, *dryad);
    CHECK(OnBattlefield(cast, "Dryad of the Ilysian Grove"));
    // The same find declined: it stays exiled (ruling 2015-08-25).
    const Action* decl = FindPin(casts, "Dryad of the Ilysian Grove|-", kB);
    REQUIRE(decl != nullptr);
    const GameState declined = ApplyOne(s, *decl);
    CHECK_FALSE(OnBattlefield(declined, "Dryad of the Ilysian Grove"));
    CHECK(InZone(declined.exile, "Dryad of the Ilysian Grove"));
    // A pin above the cast's converge (Last Stand on the plain bill, converge 2) finds nothing; Last Stand stays put.
    Action over = *dryad;
    over.chosen_x = 0;
    over.cost = DefBtl("Bring to Light").card.m_mana_cost;
    over.tutor_target = "Last Stand";
    const GameState whiff = ApplyOne(s, over);
    CHECK(InZone(whiff.players[0].library, "Last Stand"));
    CHECK_FALSE(InZone(whiff.exile, "Last Stand"));
}

TEST_CASE("Bring to Light: Last Stand with no creature on the battlefield is not cast and stays exiled")
{
    GameState s = BaseBtl();
    CHECK_FALSE(FreeCastHasLegalTargets(s, 0, DefBtl("Last Stand")));
    const std::vector<Action> casts = BtlCasts(s);
    const Action* ls = FindPin(casts, "Last Stand");
    REQUIRE(ls != nullptr);
    const GameState after = ApplyOne(s, *ls);
    CHECK(InZone(after.exile, "Last Stand"));
    CHECK(after.players[1].life == 20);
    PutBtl(s, "Llanowar Elves", 41, 0);   // our own creature is a legal target too (either side)
    CHECK(FreeCastHasLegalTargets(s, 0, DefBtl("Last Stand")));
}

TEST_CASE("Bring to Light from Bring to Light: converge 0, so only Dryad Arbor matches (and it cannot be cast)")
{
    GameState s = BaseBtl();
    // The search itself at converge 0 (a free cast): the provider's front is the only MV-0 match.
    {
        GameState t = s;
        Card out;
        REQUIRE(PerformTutorExileForFreeCast(t, 0, DefBtl("Bring to Light"), 0, std::string{}, false, out));
        CHECK(out.m_name.str() == "Dryad Arbor");
        GameState u = s;
        CHECK_FALSE(PerformTutorExileForFreeCast(u, 0, DefBtl("Bring to Light"), 0, "Farseek", false, out));
        CHECK(InZone(u.players[0].library, "Farseek"));
    }
    const std::vector<Action> casts = BtlCasts(s);
    // The nested Bring to Light's own pick is a searched inner pin (Dryad Arbor, or fail to find).
    const Action* nested = FindPin(casts, EncodeConvergeTutorPin("Bring to Light", false, "Dryad Arbor"));
    REQUIRE(nested != nullptr);
    CHECK(nested->chosen_x == (kW | kB | kR));
    CHECK(FindPin(casts, EncodeConvergeTutorPin("Bring to Light", false, kTutorDeclineTarget)) != nullptr);
    const GameState after = ApplyOne(s, *nested);
    CHECK(InZone(after.exile, "Dryad Arbor"));                 // found, cannot be cast: exiled
    CHECK_FALSE(OnBattlefield(after, "Dryad Arbor"));
    CHECK(InZone(after.players[0].library, "Last Stand"));     // converge 0 never reaches it
    // A free Bring to Light pinned at Last Stand (converge 0): a fail to find.
    Action deep = *nested;
    deep.tutor_target = EncodeConvergeTutorPin("Bring to Light", false, "Last Stand");
    const GameState none = ApplyOne(s, deep);
    CHECK(InZone(none.players[0].library, "Last Stand"));
}

TEST_CASE("Bring to Light (executor): the resolution reads StackEntry::converge, -1 (a free cast) as 0")
{
    GameState s = BaseBtl();
    const CardDefinition& btl = DefBtl("Bring to Light");
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = CardBtl("Bring to Light", 31);
    e.controller_index = 0;
    e.tutor_target     = "Dryad of the Ilysian Grove";
    {
        GameState t = s;
        StackEntry paid = e;
        paid.converge = 3;
        EffectHandler::Resolve(t, paid, btl);
        CHECK(OnBattlefield(t, "Dryad of the Ilysian Grove"));
    }
    {
        GameState t = s;
        StackEntry free_cast = e;   // converge -1: cast without paying -> converge 0
        EffectHandler::Resolve(t, free_cast, btl);
        CHECK_FALSE(OnBattlefield(t, "Dryad of the Ilysian Grove"));
        CHECK(InZone(t.players[0].library, "Dryad of the Ilysian Grove"));
    }
    {
        GameState t = s;
        StackEntry decl = e;
        decl.converge = 3;
        decl.tutor_target = "Dryad of the Ilysian Grove|-";
        EffectHandler::Resolve(t, decl, btl);
        CHECK_FALSE(OnBattlefield(t, "Dryad of the Ilysian Grove"));
        CHECK(InZone(t.exile, "Dryad of the Ilysian Grove"));
    }
}

TEST_CASE("Bring to Light: the LastStandProvider target policy (USER 2026-12-24)")
{
    static const LastStandProvider lsp;
    CardParams pp = DefBtl("Bring to Light").params;
    pp.tutor_max_mv = 5;
    auto has = [](const std::vector<std::string>& v, const std::string& n)
    { return std::find(v.begin(), v.end(), n) != v.end(); };
    // Case 3 (no creature: Last Stand not castable): no Bring to Light, no Dryad Arbor; Last Stand first.
    {
        GameState s = BaseBtl(&lsp);
        const std::vector<std::string> c = lsp.TutorCandidates(s, 0, pp);
        REQUIRE_FALSE(c.empty());
        CHECK(c.front() == "Last Stand");
        CHECK_FALSE(has(c, "Bring to Light"));
        CHECK_FALSE(has(c, "Dryad Arbor"));
        CHECK(has(c, "Dryad of the Ilysian Grove"));
        CHECK(has(c, "Farseek"));
    }
    // Case 2 (castable, no land-type grantor): Last Stand and the creature only.
    {
        GameState s = BaseBtl(&lsp);
        PutBtl(s, "Llanowar Elves", 41, 1);
        const std::vector<std::string> c = lsp.TutorCandidates(s, 0, pp);
        CHECK(c.front() == "Last Stand");
        CHECK(has(c, "Dryad of the Ilysian Grove"));
        CHECK_FALSE(has(c, "Farseek"));
        CHECK_FALSE(has(c, "Bring to Light"));
    }
    // Case 2 with a grantor (Urborg): the creature is beaten too.
    {
        GameState s = BaseBtl(&lsp);
        PutBtl(s, "Llanowar Elves", 41, 1);
        PutBtl(s, "Urborg, Tomb of Yawgmoth", 16, 0);
        const std::vector<std::string> c = lsp.TutorCandidates(s, 0, pp);
        CHECK(c == std::vector<std::string>{ "Last Stand" });
    }
    // Case 1 (Last Stand kills: 2 life, one Swamp): Last Stand alone.
    {
        GameState s = BaseBtl(&lsp);
        PutBtl(s, "Llanowar Elves", 41, 1);
        s.players[1].life = 2;
        const std::vector<std::string> c = lsp.TutorCandidates(s, 0, pp);
        CHECK(c == std::vector<std::string>{ "Last Stand" });
    }
    // Not a converge search: Generic's list (Dryad Arbor and Bring to Light included).
    {
        GameState s = BaseBtl(&lsp);
        CardParams gp = pp;
        gp.tutor_max_mv_is_converge = false;
        const std::vector<std::string> c = lsp.TutorCandidates(s, 0, gp);
        CHECK(has(c, "Bring to Light"));
        CHECK(has(c, "Dryad Arbor"));
    }
    // Take-dominance, folded only where taking cannot hurt (review 2026-12-24): Last Stand needs an opponent creature
    // to target and a library deep enough for its Island draws; Mind Sludge, creatures and grantors always; Global
    // Ruin, Grim Tutor and the land searches never.
    {
        GameState s = BaseBtl(&lsp);
        CHECK_FALSE(lsp.FreeCastTakeDominated(s, 0, DefBtl("Last Stand")));   // no opponent creature
        PutBtl(s, "Llanowar Elves", 41, 1);
        CHECK(lsp.FreeCastTakeDominated(s, 0, DefBtl("Last Stand")));         // 13 cards >= 5 lands + 8
        PutBtl(s, "Forest", 16, 0);
        CHECK_FALSE(lsp.FreeCastTakeDominated(s, 0, DefBtl("Last Stand")));   // 13 < 6 + 8: the draws could deck us
        CHECK(lsp.FreeCastTakeDominated(s, 0, DefBtl("Mind Sludge")));
        CHECK(lsp.FreeCastTakeDominated(s, 0, DefBtl("Dryad of the Ilysian Grove")));
        CHECK_FALSE(lsp.FreeCastTakeDominated(s, 0, DefBtl("Global Ruin")));
        CHECK_FALSE(lsp.FreeCastTakeDominated(s, 0, DefBtl("Farseek")));
    }
}

// USER Q9 (2026-12-24): "Last Stand castable effectively" = the five colours payable AND (a legal creature target now OR,
// verbatim, "if we can play a creature or fetch Dryad Arbor in the line while still paying the necessary costs."). The
// line test is conservative: each route must be payable ON TOP of the five colours and really offered by the engine,
// otherwise the policy stays in case 3 (the superset list). Case 2 keeps the creatures while no target exists yet.
TEST_CASE("Bring to Light: 'castable effectively' counts a creature line (USER Q9)")
{
    EnsureCardsBtl();
    static const LastStandProvider lsp;
    CardParams pp = DefBtl("Bring to Light").params;
    pp.tutor_max_mv = 5;
    auto has = [](const std::vector<std::string>& v, const std::string& n)
    { return std::find(v.begin(), v.end(), n) != v.end(); };
    // case 2 = Farseek pruned (it survives only case 3); Last Stand first either way.
    auto case2 = [&](const GameState& s)
    {
        const std::vector<std::string> c = lsp.TutorCandidates(s, 0, pp);
        REQUIRE_FALSE(c.empty());
        CHECK(c.front() == "Last Stand");
        return !has(c, "Farseek");
    };
    auto add_forests = [](GameState& s, int n) { for (int k = 0; k < n; ++k) { PutBtl(s, "Forest", 60 + k, 0); } };

    // A hand creature (Dryad of the Ilysian Grove, {2}{G}): only five lands -> Bring to Light leaves nothing -> case 3.
    {
        GameState s = BaseBtl(&lsp);
        s.players[0].hand.push_back(CardBtl("Dryad of the Ilysian Grove", 32));
        CHECK_FALSE(case2(s));
        add_forests(s, 3);   // 8 lands: {W}{U}{B}{R}{G} + {2}{G}
        CHECK(case2(s));
        // The creature stays (no target yet), and a kill cannot collapse to Last Stand alone without a target now.
        s.players[1].life = 1;
        const std::vector<std::string> c = lsp.TutorCandidates(s, 0, pp);
        CHECK(has(c, "Dryad of the Ilysian Grove"));
        CHECK(c.size() > 1);
    }
    // One short of the creature's cost: not castable.
    {
        GameState s = BaseBtl(&lsp);
        s.players[0].hand.push_back(CardBtl("Dryad of the Ilysian Grove", 32));
        add_forests(s, 2);
        CHECK_FALSE(case2(s));
    }
    // Dryad Arbor in hand: costs no mana, needs the land drop.
    {
        GameState s = BaseBtl(&lsp);
        s.players[0].hand.push_back(CardBtl("Dryad Arbor", 33));
        CHECK_FALSE(case2(s));                       // BaseBtl has used the drop
        s.players[0].lands_played_this_turn = 0;
        CHECK(case2(s));
    }
    // Nature's Lore ({1}{G}) fetching the library's Dryad Arbor: payable only with two more lands.
    {
        GameState s = BaseBtl(&lsp);
        s.players[0].hand.push_back(CardBtl("Nature's Lore", 34));
        const auto early = LandSearchPicks(s, 0, LandSearchSpecOf(DefBtl("Nature's Lore").params));
        REQUIRE_FALSE(early.empty());
        CHECK(early.front() != std::vector<std::string>{ "Dryad Arbor" }); // ramp first before Lore + BTL is payable
        CHECK_FALSE(case2(s));
        add_forests(s, 2);
        const auto picks = LandSearchPicks(s, 0, LandSearchSpecOf(DefBtl("Nature's Lore").params));
        REQUIRE_FALSE(picks.empty());
        CHECK(picks.front() == std::vector<std::string>{ "Dryad Arbor" });
        CHECK(case2(s));
        // No Dryad Arbor left in the library: the search cannot make a creature.
        auto& lib = s.players[0].library;
        for (auto it = lib.begin(); it != lib.end(); ++it)
        { if (it->m_name == "Dryad Arbor") { lib.erase(it); break; } }
        CHECK_FALSE(case2(s));
    }
    // Search for Tomorrow finds only a BASIC land: never Dryad Arbor.
    {
        GameState s = BaseBtl(&lsp);
        s.players[0].hand.push_back(CardBtl("Search for Tomorrow", 35));
        add_forests(s, 3);
        CHECK_FALSE(case2(s));
    }
    // A fetchland in hand whose land-drop fan offers Dryad Arbor (Windswept Heath: Forest or Plains), drop open.
    {
        GameState s = BaseBtl(&lsp);
        s.players[0].hand.push_back(CardBtl("Windswept Heath", 36));
        CHECK_FALSE(case2(s));                       // drop used
        s.players[0].lands_played_this_turn = 0;
        CHECK(case2(s));
        GameState d = s;                             // Polluted Delta (Island or Swamp) cannot find it
        d.players[0].hand.back() = CardBtl("Polluted Delta", 36);
        CHECK_FALSE(case2(d));
    }
    // A held fetchland on the battlefield: untapped yes, tapped no.
    {
        GameState s = BaseBtl(&lsp);
        PutBtl(s, "Windswept Heath", 37, 0);
        CHECK(case2(s));
        s.battlefield.back().tapped = true;
        CHECK_FALSE(case2(s));
    }
    // Five colours not payable (Plains tapped): never castable, whatever the line.
    {
        GameState s = BaseBtl(&lsp);
        s.players[0].hand.push_back(CardBtl("Dryad Arbor", 33));
        s.players[0].lands_played_this_turn = 0;
        s.battlefield[0].tapped = true;
        CHECK_FALSE(case2(s));
    }
}
