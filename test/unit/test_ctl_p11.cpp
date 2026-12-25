// Control-deck package P11 (the cast lock, core/CastLock.h) + E18 (Ranger-Captain's lock through the same predicate)
// + E19 (a kicked cast books the printed mana value). Each test drives the SHARED helpers both worlds call:
// CollectActions (TurnSolver::CollectActionsForTest), FreeCastHasLegalTargets / CastOffSuspend (SpellEffects.h),
// DeclareAttackerIndices (Combat.cpp), EffectHandler::Resolve vs TurnSolver::ApplyPlan, the duel menus (opresp::Menu,
// duelresp::DropLockedCasts) and the state keys (dominance::Build, TurnSolver::MidTurnStateKeyOf).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/CastLock.h"
#include "core/DuelResponseHooks.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& PDef(const std::string& name)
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

// A zone card is a NAME-ONLY placeholder in real play (DeckLoader::MakePlaceholder).
Card PZone(const std::string& name, int number)
{
    PDef(name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

int PAdd(GameState& s, const std::string& name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card = PDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState PState()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(PZone("Forest", 200 + k)); }
    return s;
}

int CountCasts(const std::vector<Action>& acts, const std::string& name)
{
    int n = 0;
    for (const Action& a : acts)
    { if (a.kind == Action::Kind::CastFromHand && a.card_name == name) { ++n; } }
    return n;
}

// The land drop is not a CollectActions action (Action::Kind::PlayLand is only a breakpoint record): the plan
// enumeration's land axis carries it as Plan::land_to_play. So "the land drop stays" is read off the plan menu.
bool HasLandPlan(const GameState& s)
{
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
    return std::any_of(plans.begin(), plans.end(), [](const TurnSolver::Plan& p) { return !p.land_to_play.empty(); });
}

void PResolveStack(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

// A duel responder state / active state pair (the WP10c shape): each side's own state has itself as player 0.
GameState PDuelFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

// A permanent of ours (the responder: player 0 of `own`) and its projection in X's state (controller 1).
void POurs(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = PDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    { if (pp.perm.card.m_number == duel::kProjBase + number) { X.battlefield.push_back(pp.perm); } }
}

std::vector<duelresp::Option> PMenuAt(const GameState& X, const GameState& own, duelhook::Window w)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    c.site = &site;
    std::vector<duelresp::Option> out;
    opresp::Menu(c, out);
    return out;
}

int CountLabelPrefix(const std::vector<duelresp::Option>& m, const std::string& prefix)
{
    int n = 0;
    for (const duelresp::Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { ++n; } }
    return n;
}
}  // namespace

// ---- card data ------------------------------------------------------------------------------------------------------

TEST_CASE("P11 Orim's Chant: card data -- {W} instant, player target, kicker {W} face at MV 1 carrying the no-attack rider")
{
    const CardDefinition& base = PDef("Orim's Chant");
    const CardDefinition& kick = PDef("Orim's Chant (Kicked)");
    CHECK(base.card.IsInstant());
    CHECK(base.params.target_player_cant_cast_spells_this_turn);
    CHECK(base.params.kicked_base_name.empty());
    CHECK(kick.params.kicked_base_name == "Orim's Chant");
    CHECK(kick.params.target_player_cant_cast_spells_this_turn);
    CHECK(kick.params.kicked_creatures_cant_attack_this_turn);
    CHECK(kick.card.m_mana_cost.white == 2);
    CHECK(PrintedSpellManaValue(base) == 1);
    CHECK(PrintedSpellManaValue(kick) == 1);   // paid {W}{W}, printed MV 1 (CR 202.3e)
    const CardDefinition& oriss = PDef("Oriss, Samite Guardian");
    CHECK(oriss.card.IsCreature());
    CHECK(oriss.params.grandeur_cant_cast_and_attack);
}

// ---- the predicate --------------------------------------------------------------------------------------------------

TEST_CASE("P11 CastLocked: per-player bits, the kicked rider sets every no-attack bit, Oriss's shape sets the target's")
{
    GameState s = PState();
    const CardDefinition& bolt = PDef("Lightning Bolt");
    CHECK_FALSE(AnyCastLock(s));
    CHECK_FALSE(CastLocked(s, 0, bolt));
    CHECK_FALSE(CastLocked(s, 1, bolt));
    ApplyCastLock(s, 1, false, false);
    CHECK(AnyCastLock(s));
    CHECK(CastLocked(s, 1, bolt));
    CHECK_FALSE(CastLocked(s, 0, bolt));
    CHECK(s.cant_attack_mask == 0);
    ApplyCastLock(s, 1, false, true);    // Oriss: the target's own creatures
    CHECK(CantAttackThisTurn(s, 1));
    CHECK_FALSE(CantAttackThisTurn(s, 0));
    ApplyCastLock(s, 1, true, false);    // kicked Chant: every creature
    CHECK(CantAttackThisTurn(s, 0));
    CHECK(CantAttackThisTurn(s, 1));
    // The Card form resolves the definition only when a lock is live.
    CHECK(CastLocked(s, 1, PZone("Lightning Bolt", 5)));
    CHECK_FALSE(CastLocked(s, 0, PZone("Lightning Bolt", 5)));
}

TEST_CASE("P11 ResolveTargetPlayerCastLock: the player rider picks the target; only the kicked face adds the rider")
{
    {
        GameState s = PState();
        ResolveTargetPlayerCastLock(s, 0, 1, PDef("Orim's Chant"));
        CHECK(s.all_cast_lock_mask == 0x2);
        CHECK(s.cant_attack_mask == 0);
    }
    {
        GameState s = PState();
        ResolveTargetPlayerCastLock(s, 0, 0, PDef("Orim's Chant"));
        CHECK(s.all_cast_lock_mask == 0x1);
    }
    {
        GameState s = PState();
        ResolveTargetPlayerCastLock(s, 0, 1, PDef("Orim's Chant (Kicked)"));
        CHECK(s.all_cast_lock_mask == 0x2);
        CHECK(s.cant_attack_mask == 0x3);
    }
    {   // a card without the param: nothing
        GameState s = PState();
        ResolveTargetPlayerCastLock(s, 0, 1, PDef("Lightning Bolt"));
        CHECK(s.all_cast_lock_mask == 0);
    }
}

// ---- the enumeration ------------------------------------------------------------------------------------------------

TEST_CASE("P11 CollectActions: a cast-locked player is offered no cast; the land drop stays")
{
    GameState s = PState();
    PAdd(s, "Forest", 50);
    PAdd(s, "Forest", 51);
    s.players[0].hand.push_back(PZone("Llanowar Elves", 60));
    s.players[0].hand.push_back(PZone("Saproling Migration", 61));
    s.players[0].hand.push_back(PZone("Forest", 62));
    const std::vector<Action> open = TurnSolver::CollectActionsForTest(s, true);
    REQUIRE(CountCasts(open, "Llanowar Elves") >= 1);
    REQUIRE(CountCasts(open, "Saproling Migration") >= 1);
    REQUIRE(HasLandPlan(s));
    ApplyCastLock(s, 0, false, false);
    const std::vector<Action> locked = TurnSolver::CollectActionsForTest(s, true);
    CHECK(CountCasts(locked, "Llanowar Elves") == 0);
    CHECK(CountCasts(locked, "Saproling Migration") == 0);
    CHECK(HasLandPlan(s));
    // The OPPONENT's lock does not touch our casts.
    GameState t = PState();
    PAdd(t, "Forest", 50);
    t.players[0].hand.push_back(PZone("Llanowar Elves", 60));
    ApplyCastLock(t, 1, false, false);
    CHECK(CountCasts(TurnSolver::CollectActionsForTest(t, true), "Llanowar Elves") >= 1);
}

TEST_CASE("P11 Orim's Chant: both targets are searched -- the opponent as the base cast, ourselves ordered after it")
{
    GameState s = PState();
    PAdd(s, "Plains", 50);
    PAdd(s, "Plains", 51);
    s.players[0].hand.push_back(PZone("Orim's Chant", 60));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    int opp_plain = 0, self_plain = 0, opp_kick = 0, self_kick = 0;
    std::size_t last_opp = 0, first_self = acts.size();
    for (std::size_t i = 0; i < acts.size(); ++i)
    {
        const Action& a = acts[i];
        if (a.kind != Action::Kind::CastFromHand || a.card_name != "Orim's Chant") { continue; }
        if (a.player_target == 1) { (a.kicked ? opp_kick : opp_plain)++; last_opp = i; }
        else { (a.kicked ? self_kick : self_plain)++; first_self = std::min(first_self, i); CHECK(a.eval <= 0); }
    }
    CHECK(opp_plain == 1);
    CHECK(self_plain == 1);
    CHECK(opp_kick == 1);    // {W}{W}: two Plains
    CHECK(self_kick == 1);
    CHECK(last_opp < first_self);
}

// ---- free casts, suspend --------------------------------------------------------------------------------------------

TEST_CASE("P11 FreeCastHasLegalTargets: a locked player's free cast is refused (every walk of both worlds reads it)")
{
    GameState s = PState();
    const CardDefinition& elves = PDef("Llanowar Elves");
    const CardDefinition& migr = PDef("Saproling Migration");
    REQUIRE(FreeCastHasLegalTargets(s, 0, elves));
    REQUIRE(FreeCastHasLegalTargets(s, 0, migr));
    ApplyCastLock(s, 1, false, false);   // the opponent's lock: ours unaffected
    CHECK(FreeCastHasLegalTargets(s, 0, elves));
    ApplyCastLock(s, 0, false, false);
    CHECK_FALSE(FreeCastHasLegalTargets(s, 0, elves));
    CHECK_FALSE(FreeCastHasLegalTargets(s, 0, migr));
}

TEST_CASE("P11 CastOffSuspend: the last-counter cast of a locked player strands the card in exile, uncast")
{
    GameState s = PState();
    ApplyCastLock(s, 0, false, false);
    CastOffSuspend(s, 0, PZone("Rift Bolt", 70));
    CHECK(s.players[1].life == 20);
    CHECK(s.stack.empty());
    CHECK(s.players[0].graveyard.empty());
    REQUIRE(s.players[0].suspended_cards.size() == 1u);
    CHECK(s.players[0].suspended_cards[0].card.m_number == 70);
    CHECK(s.players[0].suspended_cards[0].arrive_turn == -1);
}

// ---- attacks --------------------------------------------------------------------------------------------------------

TEST_CASE("P11 no-attack rider: the shared declaration declares nothing; the untap step clears both masks")
{
    GameState s = PState();
    PAdd(s, "Cragplate Baloth", 40);
    s.phase = Phase::Combat;
    REQUIRE_FALSE(DeclareAttackerIndices(s).empty());
    GameState locked = s;
    ApplyCastLock(locked, 1, true, false);   // kicked Chant on the opponent: every creature
    CHECK(DeclareAttackerIndices(locked).empty());
    GameState oriss = s;
    ApplyCastLock(oriss, 1, false, true);    // Oriss on the opponent: only ITS creatures
    CHECK_FALSE(DeclareAttackerIndices(oriss).empty());

    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    GameEngine ge(eng);
    GameState u = locked;
    MtgTestSeam::GeUntapStep(ge, u);
    CHECK(u.all_cast_lock_mask == 0);
    CHECK(u.cant_attack_mask == 0);
}

// ---- executor vs rollout --------------------------------------------------------------------------------------------

TEST_CASE("P11 Orim's Chant: executor resolution and the rollout's apply lock the same player, the kicked face both")
{
    for (int kicked = 0; kicked < 2; ++kicked)
    {
        CAPTURE(kicked);
        const CardDefinition& def = PDef(kicked ? "Orim's Chant (Kicked)" : "Orim's Chant");
        // Executor resolution (EffectHandler, the stack entry's player rider).
        GameState ex = PState();
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = def.card;
        e.source.m_number = 60;
        e.controller_index = 0;
        e.player_target = 1;
        EffectHandler::Resolve(ex, e, def);
        CHECK(ex.all_cast_lock_mask == 0x2);
        CHECK(ex.cant_attack_mask == (kicked ? 0x3 : 0));
        // Rollout: the searched variant applied by ApplyPlan.
        GameState s = PState();
        PAdd(s, "Plains", 50);
        PAdd(s, "Plains", 51);
        s.players[0].hand.push_back(PZone("Orim's Chant", 60));
        bool seen = false;
        for (const TurnSolver::Plan& plan : TurnSolver::EnumerateMainPlans(s, true))
        {
            const Action* cast = nullptr;
            for (const Action& a : plan.actions)
            { if (a.kind == Action::Kind::CastFromHand && a.card_name == "Orim's Chant") { cast = &a; } }
            if (cast == nullptr || cast->kicked != (kicked != 0) || cast->player_target != 1) { continue; }
            seen = true;
            GameState t = s;
            TurnSolver::ApplyPlan(t, plan, true);
            CHECK(t.all_cast_lock_mask == 0x2);
            CHECK(t.cant_attack_mask == (kicked ? 0x3 : 0));
            // The executor realising the SAME plan.
            AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
            MtgTestSeam::CommitPhasePlan(eng, plan, true);
            GameState x = s;
            eng.TakeTurn(x, true, PResolveStack);
            CHECK(x.all_cast_lock_mask == t.all_cast_lock_mask);
            CHECK(x.cant_attack_mask == t.cant_attack_mask);
            break;
        }
        CHECK(seen);
    }
}

TEST_CASE("P11 executor: a locked player's hand cast is refused at the execution site")
{
    GameState s = PState();
    PAdd(s, "Forest", 50);
    s.players[0].hand.push_back(PZone("Llanowar Elves", 60));
    ApplyCastLock(s, 0, false, false);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    ManaPool avail = AvailableManaPool(s, nullptr);
    MtgTestSeam::CastSpellFromHand(eng, s, s.players[0].hand.back(), avail, 0);
    CHECK(s.stack.empty());
    CHECK(s.players[0].hand.size() == 1u);
    CHECK(s.spells_cast_this_turn == 0);
}

// ---- state keys -----------------------------------------------------------------------------------------------------

TEST_CASE("P11 keys: the cast-lock masks and the Ranger lock enter the breakpoint key and the dominance snapshot")
{
    GameState s = PState();
    PAdd(s, "Forest", 50);
    const std::uint64_t k0 = TurnSolver::MidTurnStateKeyOf(s);
    GameState a = s; ApplyCastLock(a, 1, false, false);
    GameState b = s; ApplyCastLock(b, 1, true, false);
    GameState r = s; r.noncreature_cast_lock = true;   // E18
    CHECK(TurnSolver::MidTurnStateKeyOf(a) != k0);
    CHECK(TurnSolver::MidTurnStateKeyOf(b) != TurnSolver::MidTurnStateKeyOf(a));
    CHECK(TurnSolver::MidTurnStateKeyOf(r) != k0);
    auto snap = [](GameState g) { g.step = Step::Untap; return dominance::Build(g, DefaultProvider()); };
    const dominance::DomSnap d0 = snap(s), d1 = snap(a), d2 = snap(r);
    if (d0.comparable && d1.comparable) { CHECK(d0.exact != d1.exact); }
    if (d0.comparable && d2.comparable) { CHECK(d0.exact != d2.exact); }
}

// ---- duel -----------------------------------------------------------------------------------------------------------

TEST_CASE("P11 DropLockedCasts: a locked side's spell options go, its abilities stay; an unlocked side keeps all")
{
    const CardDefinition& bolt = PDef("Lightning Bolt");
    auto menu = [&bolt] {
        std::vector<duelresp::Option> m(3);
        m[0].label = "spell"; m[0].spell_def = &bolt;
        m[1].label = "flash";  m[1].cast_def = &bolt;
        m[2].label = "ability";
        return m;
    };
    GameState X = PState();
    std::vector<duelresp::Option> m = menu();
    duelresp::DropLockedCasts(X, 1, m);
    CHECK(m.size() == 3u);
    ApplyCastLock(X, 1, false, false);
    duelresp::DropLockedCasts(X, 0, m);   // the other side: untouched
    CHECK(m.size() == 3u);
    duelresp::DropLockedCasts(X, 1, m);
    REQUIRE(m.size() == 1u);
    CHECK(m[0].label == "ability");
}

TEST_CASE("P11 duel Orim's Chant: kicked and unkicked before combat, unkicked only after attackers; resolve locks X")
{
    using duelhook::Window;
    GameState own = PDuelFresh(), X = PDuelFresh();
    POurs(own, X, "Plains", 20);
    POurs(own, X, "Plains", 21);
    own.players[0].hand.push_back(PDef("Orim's Chant").card);
    own.players[0].hand.back().m_number = 12;
    CHECK((opresp::Windows(own) & duelhook::WindowBit(Window::BeginCombat)) != 0u);
    std::vector<duelresp::Option> m = PMenuAt(X, own, Window::BeginCombat);
    CHECK(CountLabelPrefix(m, "Orim's Chant -> ") == 1);
    CHECK(CountLabelPrefix(m, "Orim's Chant (kicked) -> ") == 1);
    m = PMenuAt(X, own, Window::AfterAttackers);
    CHECK(CountLabelPrefix(m, "Orim's Chant -> ") == 1);
    CHECK(CountLabelPrefix(m, "Orim's Chant (kicked) -> ") == 0);
    // Taking the kicked option before combat: X can cast nothing and declares no attacker this turn.
    m = PMenuAt(X, own, Window::BeginCombat);
    const duelresp::Option* kick = nullptr;
    for (const duelresp::Option& o : m) { if (o.label.rfind("Orim's Chant (kicked)", 0) == 0) { kick = &o; } }
    REQUIRE(kick != nullptr);
    CHECK(kick->spell_def != nullptr);   // a spell: X may answer it
    GameState x2 = X, own2 = own;
    if (kick->pay_active) { kick->pay_active(x2); }
    if (kick->resolve) { kick->resolve(x2); }
    if (kick->pay) { kick->pay(own2); }
    CHECK(AllSpellsCastLocked(x2, 0));
    CHECK(CantAttackThisTurn(x2, 0));
    CHECK(own2.players[0].hand.empty());
    CHECK(own2.players[0].graveyard.size() == 1u);
    CHECK(own2.players[0].graveyard[0].m_name.str() == "Orim's Chant");   // the printed card, never the face
    // Already locked with the rider spent: no further Chant option.
    CHECK(CountLabelPrefix(PMenuAt(x2, own2, Window::BeginCombat), "Orim's Chant") == 0);
}

// ---- E18 ------------------------------------------------------------------------------------------------------------

TEST_CASE("P11 E18: Ranger-Captain's lock refuses a noncreature free cast and cast, allows a creature")
{
    GameState s = PState();
    s.noncreature_cast_lock = true;   // set in the active side's state by the responder's sacrifice
    CHECK(AnyCastLock(s));
    CHECK(CastLocked(s, 0, PDef("Saproling Migration")));
    CHECK_FALSE(CastLocked(s, 0, PDef("Llanowar Elves")));
    CHECK_FALSE(CastLocked(s, 1, PDef("Saproling Migration")));   // only the active player is locked
    CHECK_FALSE(FreeCastHasLegalTargets(s, 0, PDef("Saproling Migration")));   // the bypass E18 closes
    CHECK(FreeCastHasLegalTargets(s, 0, PDef("Llanowar Elves")));
    PAdd(s, "Forest", 50);
    PAdd(s, "Forest", 51);
    s.players[0].hand.push_back(PZone("Llanowar Elves", 60));
    s.players[0].hand.push_back(PZone("Saproling Migration", 61));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    CHECK(CountCasts(acts, "Llanowar Elves") >= 1);
    CHECK(CountCasts(acts, "Saproling Migration") == 0);
}

TEST_CASE("P11 E18: the duel answer menus drop a Ranger-locked active side's noncreature spells")
{
    GameState X = PState();
    X.noncreature_cast_lock = true;
    std::vector<duelresp::Option> m(2);
    m[0].label = "counter"; m[0].spell_def = &PDef("Lightning Bolt");
    m[1].label = "flash creature"; m[1].cast_def = &PDef("Llanowar Elves");
    duelresp::DropLockedCasts(X, 0, m);
    REQUIRE(m.size() == 1u);
    CHECK(m[0].label == "flash creature");
}

// ---- E19 ------------------------------------------------------------------------------------------------------------

TEST_CASE("P11 E19: a kicked cast books the printed mana value in the executor, as the rollout does")
{
    GameState s = PState();
    for (int k = 0; k < 6; ++k) { PAdd(s, "Forest", 50 + k); }
    s.players[0].hand.push_back(PZone("Saproling Migration", 60));
    REQUIRE(PrintedSpellManaValue(PDef("Saproling Migration (Kicked)")) == 2);
    bool seen = false;
    for (const TurnSolver::Plan& plan : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* cast = nullptr;
        for (const Action& a : plan.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name == "Saproling Migration") { cast = &a; } }
        if (cast == nullptr || !cast->kicked || plan.actions.size() != 1u) { continue; }
        seen = true;
        GameState t = s;
        TurnSolver::ApplyPlan(t, plan, true);
        CHECK(t.mv_cast_this_turn == 2);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, plan, true);
        GameState x = s;
        eng.TakeTurn(x, true, PResolveStack);
        CHECK(x.mv_cast_this_turn == 2);   // was 6 (the kicked face's summed cost) before E19
        break;
    }
    CHECK(seen);
}
