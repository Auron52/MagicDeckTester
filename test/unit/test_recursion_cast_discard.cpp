// Recursion I2 (2026-12-25): THE SHARED CAST-TIME DISCARD AXIS (core/CastDiscard.h) and its spells -- Cathartic
// Reunion (discard 2 as a cost), Firestorm (discard X, X damage to each of X targets), Conflagrate's flashback
// ({R}{R} + discard X, no X mana), Fateful Showdown (damage = hand, discard the hand, draw that many).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/SearchBudget.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/CastDiscard.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& CdDef(const std::string& name)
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
int g_cd = 500;
Card CdCard(const std::string& name)
{
    Card c = CdDef(name).card;
    c.m_number = g_cd++;
    return c;
}
void CdPut(GameState& s, const std::string& name)
{
    Permanent p;
    p.card = CdCard(name);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
GameState CdBoard(int mountains, const std::vector<std::string>& hand, const std::vector<std::string>& gy = {},
                  bool order_reader = false)
{
    CdDef("Mountain");
    g_cd = 500;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.game_seed = 5151;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < mountains; ++k) { CdPut(s, "Mountain"); }
    for (const std::string& n : hand) { s.players[0].hand.push_back(CdCard(n)); }
    for (const std::string& n : gy) { s.players[0].graveyard.push_back(CdCard(n)); }
    for (int k = 0; k < 15; ++k) { s.players[0].library.push_back(CdCard("Mountain")); }
    if (order_reader)
    {
        s.deck_gy_readers = GyR_GraveyardOrder | GyR_CreatureNames;
        s.deck_reads_gy_order = true;
    }
    return s;
}
void CdResolveStack(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
GameState CdExec(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, CdResolveStack);
    return exec;
}
std::vector<std::string> Names(const std::vector<Card>& v)
{
    std::vector<std::string> o;
    for (const Card& c : v) { o.push_back(c.m_name.str()); }
    return o;
}
std::vector<std::string> Sorted(std::vector<std::string> v) { std::sort(v.begin(), v.end()); return v; }
// The plans whose ONLY action is a cast of `name` (CastFromHand, or CastFromGraveyard when gy).
std::vector<TurnSolver::Plan> SoleCasts(const GameState& s, const std::string& name, bool gy = false)
{
    std::vector<TurnSolver::Plan> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 1 || !p.land_to_play.empty()) { continue; }
        const Action& a = p.actions[0];
        const Action::Kind k = gy ? Action::Kind::CastFromGraveyard : Action::Kind::CastFromHand;
        if (a.kind == k && a.card_name.str() == name) { out.push_back(p); }
    }
    return out;
}
} // namespace

TEST_CASE("CastDiscard: card data (Scryfall costs; the params the axis reads)")
{
    CHECK(CdDef("Cathartic Reunion").params.spell_discard_cost == 2);
    CHECK(CdDef("Cathartic Reunion").card.m_mana_cost.ManaValue() == 2);
    CHECK(CdDef("Firestorm").params.cast_discard_x);
    CHECK(CdDef("Firestorm").card.m_mana_cost.ManaValue() == 1);
    CHECK_FALSE(FixedTargetedBurn(CdDef("Firestorm")));
    CHECK(CdDef("Conflagrate").params.flashback_discard_x);
    CHECK(CdDef("Conflagrate").card.m_mana_cost.has_x);
    CHECK(CdDef("Fateful Showdown").params.damage_equals_hand_size);
    CHECK(CdDef("Fateful Showdown").params.discard_hand_draw_that_many);
    CHECK(castdiscard::Decode(castdiscard::Encode({ "A", "B" })) == std::vector<std::string>{ "A", "B" });
    CHECK(castdiscard::Decode(castdiscard::Encode({})).empty());
    CHECK(castdiscard::IsPackage(castdiscard::Encode({})));
}

TEST_CASE("CastDiscard: packages are name multisets; the ORDER is searched only where Krovikan can read it")
{
    // No order reader: {Mountain, Mountain}, {Mountain, Squee} -- two packages (copies fold, order unobservable).
    GameState s = CdBoard(3, { "Cathartic Reunion", "Mountain", "Mountain", "Squee, Goblin Nabob" });
    const int reunion = s.players[0].hand[0].m_number;
    CHECK(castdiscard::Packages(s, 0, reunion, 2).size() == 2u);
    // With the reader bit: {Krovikan, Squee} has two observable orders (Squee directly above Krovikan, or not);
    // {Mountain, Krovikan} has ONE -- Reunion (a separator) lands on top, so Krovikan is sealed either way
    // (gyorder::ObservableKey); {Mountain, Squee} holds no reader and is unobservable.
    GameState r = CdBoard(3, { "Cathartic Reunion", "Mountain", "Krovikan Horror", "Squee, Goblin Nabob" }, {}, true);
    const std::vector<std::string> pk = castdiscard::Packages(r, 0, r.players[0].hand[0].m_number, 2);
    std::set<std::vector<std::string>> seen;
    for (const std::string& p : pk) { seen.insert(castdiscard::Decode(p)); }
    CHECK(seen.size() == pk.size());   // no duplicates
    CHECK(seen.count({ "Krovikan Horror", "Squee, Goblin Nabob" }) == 1);
    CHECK(seen.count({ "Squee, Goblin Nabob", "Krovikan Horror" }) == 1);
    CHECK(seen.count({ "Mountain", "Krovikan Horror" }) + seen.count({ "Krovikan Horror", "Mountain" }) == 1);
    CHECK(pk.size() == 4u);
    // Without Reunion's separator on top (cast_number 0, e.g. a flashback cast), Krovikan on top of the batch stays
    // OPEN to a later creature: {Mountain, Krovikan} then has two observable orders.
    const std::vector<std::string> fb = castdiscard::Packages(r, 0, 0, 2);
    std::set<std::vector<std::string>> fseen;
    for (const std::string& p : fb) { fseen.insert(castdiscard::Decode(p)); }
    CHECK(fseen.count({ "Mountain", "Krovikan Horror" }) + fseen.count({ "Krovikan Horror", "Mountain" }) == 2);
}

TEST_CASE("Cathartic Reunion: every discard pair is a plan; rollout == executor; uncastable with one other card")
{
    GameState s = CdBoard(2, { "Cathartic Reunion", "Mountain", "Squee, Goblin Nabob", "Firestorm" });
    const std::vector<TurnSolver::Plan> plans = SoleCasts(s, "Cathartic Reunion");
    std::set<std::vector<std::string>> pkgs;
    for (const TurnSolver::Plan& p : plans)
    {
        const Action& a = p.actions[0];
        REQUIRE(castdiscard::IsPackage(a.pitch_name));
        const std::vector<std::string> pk = castdiscard::Decode(a.pitch_name.str());
        CHECK(pk.size() == 2u);
        pkgs.insert(Sorted(pk));
        INFO("package " << pk[0] << " + " << pk[1]);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = CdExec(s, p);
        // The discards are below Reunion (CR 608.2n), in the pinned order.
        const std::vector<std::string> gy = Names(roll.players[0].graveyard);
        REQUIRE(gy.size() == 3u);
        CHECK(gy[0] == pk[0]);
        CHECK(gy[1] == pk[1]);
        CHECK(gy[2] == "Cathartic Reunion");
        CHECK(Names(exec.players[0].graveyard) == gy);
        CHECK(roll.players[0].hand.size() == 4u);   // 4 - Reunion - 2 discards + 3 draws
        CHECK(Sorted(Names(roll.players[0].hand)) == Sorted(Names(exec.players[0].hand)));
    }
    CHECK(pkgs.size() == 3u);   // {M,S} {M,F} {S,F}
    // One other card: Reunion cannot be cast at all.
    GameState t = CdBoard(2, { "Cathartic Reunion", "Mountain" });
    CHECK(SoleCasts(t, "Cathartic Reunion").empty());
}

TEST_CASE("Firestorm: X = discards, exactly X targets, face-swap fold; rollout == executor")
{
    // No creatures: X = 1 -> {opponent}; X = 2 -> {opponent, you}. X <= min(other cards, targets) = 2.
    GameState s = CdBoard(1, { "Firestorm", "Mountain", "Mountain", "Mountain" });
    std::map<int, int> per_x;
    for (const TurnSolver::Plan& p : SoleCasts(s, "Firestorm"))
    {
        const Action& a = p.actions[0];
        ++per_x[a.chosen_x];
        std::vector<int> ts;
        REQUIRE(castdiscard::DecodeTargets(a.tutor_target.str(), ts));
        CHECK(static_cast<int>(ts.size()) == a.chosen_x);
        if (a.chosen_x >= 1) { CHECK(std::find(ts.begin(), ts.end(), 0) != ts.end()); }
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = CdExec(s, p);
        INFO("X=" << a.chosen_x);
        CHECK(roll.players[1].life == 20 - a.chosen_x);
        CHECK(exec.players[1].life == roll.players[1].life);
        CHECK(exec.players[0].life == roll.players[0].life);
        CHECK(roll.players[0].life == (a.chosen_x == 2 ? 18 : 20));
        CHECK(roll.players[0].hand.size() == static_cast<std::size_t>(3 - a.chosen_x));
        CHECK(Names(roll.players[0].graveyard).back() == "Firestorm");
    }
    CHECK(per_x[0] == 1);
    CHECK(per_x[1] == 1);
    CHECK(per_x[2] == 1);
    CHECK(per_x.count(3) == 0);
    // An own creature: X = 1 may target it alone (sets of our creatures only stay); X = 2 adds {face, Squee}.
    GameState c = CdBoard(1, { "Firestorm", "Mountain", "Mountain" });
    CdPut(c, "Squee, Goblin Nabob");
    int own_only = 0;
    for (const TurnSolver::Plan& p : SoleCasts(c, "Firestorm"))
    {
        std::vector<int> ts;
        castdiscard::DecodeTargets(p.actions[0].tutor_target.str(), ts);
        if (ts.size() == 1 && ts[0] > 0) { ++own_only; }
    }
    CHECK(own_only == 1);
    // Lethal collapse: the opponent at 2 -- X = 2 keeps ONE variant and X = 3 none.
    GameState l = CdBoard(1, { "Firestorm", "Mountain", "Mountain", "Mountain" });
    l.players[1].life = 2;
    std::map<int, int> lx;
    for (const TurnSolver::Plan& p : SoleCasts(l, "Firestorm")) { ++lx[p.actions[0].chosen_x]; }
    CHECK(lx[2] == 1);
    CHECK(lx.count(3) == 0);
}

TEST_CASE("Firestorm: a pending hand-creature target needs a same-plan cast of it, ordered first (I21 sweep)")
{
    // Squee in hand: a Firestorm set naming the Squee CARD is live only when the same plan casts Squee BEFORE it
    // (CR 601.2c). Before I21 the lone Firestorm kept such sets (a dead plan: the apply skipped the cast) and a plan
    // with both could order the Firestorm first.
    GameState s = CdBoard(4, { "Firestorm", "Squee, Goblin Nabob", "Mountain", "Mountain", "Mountain" });
    int squee_num = 0;
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == "Squee, Goblin Nabob") { squee_num = c.m_number; } }
    REQUIRE(squee_num > 0);
    auto names_pending = [&](const Action& a)
    {
        std::vector<int> ts;
        castdiscard::DecodeTargets(a.tutor_target.str(), ts);
        return std::find(ts.begin(), ts.end(), squee_num) != ts.end();
    };
    int lone_pending = 0, pair_pending = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int fs = -1, sq = -1;   // positions in the LISTED order
        for (std::size_t i = 0; i < p.actions.size(); ++i)
        {
            const Action& a = p.actions[i];
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() == "Firestorm") { fs = static_cast<int>(i); }
            if (a.card_name.str() == "Squee, Goblin Nabob") { sq = static_cast<int>(i); }
        }
        if (fs < 0 || !names_pending(p.actions[static_cast<std::size_t>(fs)])) { continue; }
        if (sq < 0) { ++lone_pending; continue; }
        ++pair_pending;
        // The listed order may name the Firestorm first: the apply orders the Squee before it (ManaPayment's
        // ApplyFirestormPendingTargetOrder), so the target is legal at the Firestorm's cast. (I22: the I21 version
        // checked the LISTED order and opponent life -- a set of our own creatures only leaves the opponent at 20 --
        // and never compiled, a doctest compound expression.)
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        const std::vector<std::string> rh = Names(roll.players[0].hand);
        CHECK(std::count(rh.begin(), rh.end(), std::string("Firestorm")) == 0);   // the Firestorm was cast (not skipped)
        CHECK(std::count(rh.begin(), rh.end(), std::string("Squee, Goblin Nabob")) == 0);
    }
    CHECK(lone_pending == 0);
    CHECK(pair_pending > 0);
}

TEST_CASE("Conflagrate flashback: {R}{R} + X discards, no X mana; exiled; same-main after a Firestorm discard")
{
    // Two Mountains (exactly {R}{R}), Conflagrate in the graveyard, three cards in hand: X = 0..3 all castable.
    GameState s = CdBoard(2, { "Mountain", "Mountain", "Mountain" }, { "Conflagrate" });
    std::map<int, int> per_x;
    for (const TurnSolver::Plan& p : SoleCasts(s, "Conflagrate", true))
    {
        const Action& a = p.actions[0];
        ++per_x[a.chosen_x];
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        INFO("X=" << a.chosen_x);
        CHECK(roll.players[1].life == 20 - a.chosen_x);
        CHECK(roll.players[0].hand.size() == static_cast<std::size_t>(3 - a.chosen_x));
        const std::vector<std::string> rg = Names(roll.players[0].graveyard);
        CHECK(std::count(rg.begin(), rg.end(), std::string("Conflagrate")) == 0);
        bool exiled = false;
        for (const Card& e : roll.exile) { if (e.m_name.str() == "Conflagrate") { exiled = true; } }
        CHECK(exiled);
    }
    CHECK(per_x[0] == 1);
    CHECK(per_x[1] == 1);
    CHECK(per_x[3] == 1);
    // Firestorm discarding Conflagrate, then its flashback, in ONE plan: {R} + {R}{R} = three Mountains.
    GameState f = CdBoard(3, { "Firestorm", "Conflagrate", "Mountain", "Mountain" });
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(f, true))
    {
        bool fs = false, fb = false;
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Firestorm"
                && castdiscard::PackageUses(a.pitch_name, InternedName("Conflagrate")) == 1) { fs = true; }
            if (a.kind == Action::Kind::CastFromGraveyard && a.card_name.str() == "Conflagrate") { fb = true; }
        }
        if (!fs || !fb) { continue; }
        GameState roll = f;
        TurnSolver::ApplyPlan(roll, p, true);
        bool exiled = false;
        for (const Card& e : roll.exile) { if (e.m_name.str() == "Conflagrate") { exiled = true; } }
        if (exiled) { found = true; break; }
    }
    CHECK(found);
}

TEST_CASE("Fateful Showdown: damage = the hand on resolution, then discard it and draw that many")
{
    GameState s = CdBoard(4, { "Fateful Showdown", "Mountain", "Squee, Goblin Nabob", "Firestorm" });
    bool face = false;
    for (const TurnSolver::Plan& p : SoleCasts(s, "Fateful Showdown"))
    {
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        if (roll.players[1].life != 17) { continue; }
        face = true;
        GameState exec = CdExec(s, p);
        CHECK(exec.players[1].life == 17);
        CHECK(roll.players[0].hand.size() == 3u);
        CHECK(exec.players[0].hand.size() == 3u);
        const std::vector<std::string> gy = Names(roll.players[0].graveyard);
        CHECK(gy.size() == 4u);   // three discards + Showdown on top
        CHECK(gy.back() == "Fateful Showdown");
    }
    CHECK(face);
}

TEST_CASE("Buried Alive: 0-3 library creatures by name, observable graveyard orders; rollout == executor")
{
    auto board = [](bool reader)
    {
        GameState s = CdBoard(0, { "Buried Alive", "Mountain" }, {}, reader);
        for (int k = 0; k < 3; ++k) { CdPut(s, "Blood Crypt"); }
        for (const char* n : { "Squee, Goblin Nabob", "Squee, Goblin Nabob", "Krovikan Horror", "Master of Death" })
        { s.players[0].library.insert(s.players[0].library.begin() + 3, CdCard(n)); }
        return s;
    };
    const CardDefinition& ba = CdDef("Buried Alive");
    CHECK(ba.params.search_creatures_to_graveyard == 3);
    // No order reader: name multisets of size 3 (3), 2 (4), 1 (3), 0 (1).
    GameState s = board(false);
    const int ba_num = s.players[0].hand[0].m_number;
    const std::vector<std::string> plain = castdiscard::EntombPackages(s, 0, ba, ba_num);
    CHECK(plain.size() == 11u);
    CHECK(castdiscard::Decode(plain.front()).size() == 3u);   // larger first (an order only)
    CHECK(castdiscard::Decode(plain.back()).empty());          // the fail-to-find stays
    // With the reader: Buried Alive (a separator) lands on top, so only the run from Krovikan up to it is observable.
    // {K,M,S} 5, {K,S,S} 3, {M,S,S} 1, {K,M} 2, {K,S} 2, {M,S} 1, {S,S} 1, singles 3, empty 1.
    GameState r = board(true);
    const std::vector<std::string> ord = castdiscard::EntombPackages(r, 0, ba, r.players[0].hand[0].m_number);
    CHECK(ord.size() == 19u);
    // Every pinned package resolves in the pinned order, Buried Alive on top; rollout == executor.
    int checked = 0;
    for (const TurnSolver::Plan& p : SoleCasts(r, "Buried Alive"))
    {
        const Action& a = p.actions[0];
        REQUIRE(castdiscard::IsPackage(a.tutor_target.str()));
        const std::vector<std::string> pk = castdiscard::Decode(a.tutor_target.str());
        GameState roll = r;
        TurnSolver::ApplyPlan(roll, p, true);
        std::vector<std::string> want = pk;
        want.push_back("Buried Alive");
        INFO("package size " << pk.size());
        CHECK(Names(roll.players[0].graveyard) == want);
        CHECK(roll.players[0].library.size() == r.players[0].library.size() - pk.size());
        GameState exec = CdExec(r, p);
        CHECK(Names(exec.players[0].graveyard) == want);
        std::vector<std::string> el, rl;
        for (const Card& c : exec.players[0].library) { el.push_back(c.m_name.str()); }
        for (const Card& c : roll.players[0].library) { rl.push_back(c.m_name.str()); }
        CHECK(Sorted(el) == Sorted(rl));
        ++checked;
    }
    CHECK(checked == 19);
}

// ---- Recursion I3 ------------------------------------------------------------------------------------------------

TEST_CASE("Cast-discard package axis: two discard casts in one plan vary JOINTLY, never sharing a card")
{
    // Reunion (discard 2) + Firestorm X=1 from {Mountain, Squee, Conflagrate}: every split of the three cards into a
    // pair for Reunion and a single for Firestorm is a plan (3 splits), and no plan discards one card twice.
    GameState s = CdBoard(6, { "Cathartic Reunion", "Firestorm", "Mountain", "Squee, Goblin Nabob", "Conflagrate" });
    std::set<std::pair<std::vector<std::string>, std::vector<std::string>>> splits;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 2 || !p.land_to_play.empty()) { continue; }
        const Action* re = nullptr;
        const Action* fs = nullptr;
        for (const Action& a : p.actions)
        {
            if (a.card_name.str() == "Cathartic Reunion") { re = &a; }
            if (a.card_name.str() == "Firestorm" && a.chosen_x == 1) { fs = &a; }
        }
        if (re == nullptr || fs == nullptr) { continue; }
        REQUIRE(castdiscard::IsPackage(re->pitch_name));
        REQUIRE(castdiscard::IsPackage(fs->pitch_name));
        const std::vector<std::string> a = Sorted(castdiscard::Decode(re->pitch_name.str()));
        const std::vector<std::string> b = castdiscard::Decode(fs->pitch_name.str());
        REQUIRE(a.size() == 2u);
        REQUIRE(b.size() == 1u);
        CHECK(std::find(a.begin(), a.end(), b[0]) == a.end());
        splits.insert({ a, b });
    }
    CHECK(splits.size() == 3u);
}

TEST_CASE("Collective Defiance: card data; one plan per (mode mask, creature); escalate {1} per extra mode")
{
    const CardDefinition& d = CdDef("Collective Defiance");
    CHECK(d.card.m_mana_cost.generic == 1);
    CHECK(d.card.m_mana_cost.red == 2);
    CHECK(d.card.m_mana_cost.ManaValue() == 3);
    REQUIRE(d.params.collective_defiance_modal);
    REQUIRE(d.params.escalate_cost.has_value());
    CHECK(d.params.escalate_cost->generic == 1);
    // Five Mountains pay every mask; one own creature (Squee) is the only creature target.
    GameState s = CdBoard(5, { "Collective Defiance", "Mountain", "Firestorm" });
    CdPut(s, "Squee, Goblin Nabob");
    std::set<std::pair<int, int>> masks;
    for (const TurnSolver::Plan& p : SoleCasts(s, "Collective Defiance"))
    {
        const Action& a = p.actions[0];
        masks.insert({ a.chosen_x, a.enchant_target });
        CHECK(a.chosen_x >= 1);
        CHECK(a.chosen_x <= 7);
        if ((a.chosen_x & 2) != 0) { CHECK(a.enchant_target == s.battlefield.back().card.m_number); }
        else                       { CHECK(a.enchant_target == 0); }
    }
    CHECK(masks.size() == 7u);   // 1, 2, 3, 4, 5, 6, 7 (one creature)
    // Three Mountains pay only one mode ({1}{R}{R}): masks 1, 2, 4.
    GameState t = CdBoard(3, { "Collective Defiance", "Mountain", "Firestorm" });
    CdPut(t, "Squee, Goblin Nabob");
    std::set<int> cheap;
    for (const TurnSolver::Plan& p : SoleCasts(t, "Collective Defiance")) { cheap.insert(p.actions[0].chosen_x); }
    CHECK(cheap == std::set<int>{ 1, 2, 4 });
    // An empty hand besides Defiance: the refresh is not offered (it would change nothing).
    GameState e = CdBoard(5, { "Collective Defiance" });
    for (const TurnSolver::Plan& p : SoleCasts(e, "Collective Defiance")) { CHECK((p.actions[0].chosen_x & 1) == 0); }
}

TEST_CASE("Collective Defiance: modes resolve in printed order; rollout == executor")
{
    GameState s = CdBoard(5, { "Collective Defiance", "Mountain", "Firestorm" });
    CdPut(s, "Squee, Goblin Nabob");
    int seen = 0;
    for (const TurnSolver::Plan& p : SoleCasts(s, "Collective Defiance"))
    {
        const int mask = p.actions[0].chosen_x;
        INFO("mask " << mask);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = CdExec(s, p);
        CHECK(roll.players[1].life == ((mask & 4) != 0 ? 17 : 20));
        CHECK(exec.players[1].life == roll.players[1].life);
        const std::vector<std::string> gy = Names(roll.players[0].graveyard);
        CHECK(Names(exec.players[0].graveyard) == gy);
        REQUIRE(!gy.empty());
        const bool squee_dead = std::find(gy.begin(), gy.end(), "Squee, Goblin Nabob") != gy.end();
        // On top of the refresh's discards (CR 608.2n); a creature it kills dies by SBA after it, on top (I4).
        CHECK(gy.back() == std::string(squee_dead ? "Squee, Goblin Nabob" : "Collective Defiance"));
        if (squee_dead) { CHECK(gy[gy.size() - 2] == "Collective Defiance"); }
        CHECK(squee_dead == ((mask & 2) != 0));                  // 4 damage kills the 1/1
        if ((mask & 1) != 0)
        {
            CHECK(roll.players[0].hand.size() == 2u);            // discarded two, drew two
            CHECK(gy.size() == (squee_dead ? 4u : 3u));
        }
        else { CHECK(roll.players[0].hand.size() == 2u); }        // untouched
        CHECK(Sorted(Names(roll.players[0].hand)) == Sorted(Names(exec.players[0].hand)));
        ++seen;
    }
    CHECK(seen == 7);
}

TEST_CASE("Cavalier of Flame: card data; the ETB discard set is a searched package (zero included); rollout == executor")
{
    const CardDefinition& d = CdDef("Cavalier of Flame");
    CHECK(d.card.m_mana_cost.ManaValue() == 5);
    CHECK(d.card.m_mana_cost.red == 3);
    CHECK(d.params.etb_discard_any_number);
    CHECK(d.params.etb_discard_any_draw_bonus == 0);
    CHECK(d.params.dies_trigger_damage_per_gy_land);
    CHECK(d.params.team_pump_grants_haste);
    GameState s = CdBoard(5, { "Cavalier of Flame", "Mountain", "Firestorm" });
    std::set<std::vector<std::string>> sets;
    for (const TurnSolver::Plan& p : SoleCasts(s, "Cavalier of Flame"))
    {
        const Action& a = p.actions[0];
        REQUIRE(castdiscard::IsPackage(a.tutor_target));
        const std::vector<std::string> pk = castdiscard::Decode(a.tutor_target.str());
        sets.insert(Sorted(pk));
        INFO("package size " << pk.size());
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = CdExec(s, p);
        CHECK(Sorted(Names(roll.players[0].graveyard)) == Sorted(pk));   // the creature is on the battlefield
        CHECK(Names(exec.players[0].graveyard) == Names(roll.players[0].graveyard));
        CHECK(roll.players[0].hand.size() == 2u);                          // discarded k, drew k
        CHECK(Sorted(Names(roll.players[0].hand)) == Sorted(Names(exec.players[0].hand)));
    }
    CHECK(sets.size() == 4u);   // {} {Mountain} {Firestorm} {Mountain, Firestorm}
}

TEST_CASE("Cavalier of Flame: dies -> X damage to the opponent, X = land cards in our graveyard")
{
    GameState s = CdBoard(0, {}, { "Mountain", "Mountain", "Firestorm", "Blood Crypt" });
    CdPut(s, "Cavalier of Flame");
    const std::size_t idx = s.battlefield.size() - 1;
    CounterPingKillAt(s, idx, "test");
    CHECK(s.players[1].life == 17);   // three lands (Firestorm is not one; Cavalier itself is a creature)
    CHECK(Names(s.players[0].graveyard).back() == "Cavalier of Flame");
}

TEST_CASE("Whole-hand discard ORDER (Fateful Showdown): searched where Krovikan can read it; rollout == executor")
{
    // Hand {Showdown, Krovikan Horror, Squee, Mountain} with an order reader: whether Squee lands directly above the
    // Horror is observable, so the discarded hand's order is a searched pin (tutor_target prefix before the burn pin).
    GameState s = CdBoard(4, { "Fateful Showdown", "Krovikan Horror", "Squee, Goblin Nabob", "Mountain" }, {}, true);
    std::set<std::string> orders;
    for (const TurnSolver::Plan& p : SoleCasts(s, "Fateful Showdown"))
    {
        const std::string pin = castdiscard::WholeHandOrderPin(p.actions[0].tutor_target.str());
        if (pin.empty()) { continue; }
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        if (roll.players[1].life != 17) { continue; }   // the face-target plans
        orders.insert(pin);
        GameState exec = CdExec(s, p);
        std::vector<std::string> gy = Names(roll.players[0].graveyard);
        REQUIRE(gy.size() == 4u);
        CHECK(gy.back() == "Fateful Showdown");
        gy.pop_back();
        CHECK(gy == castdiscard::Decode(pin));
        CHECK(Names(exec.players[0].graveyard) == Names(roll.players[0].graveyard));
    }
    CHECK(orders.size() >= 2u);
    // Without a reader the order is never pinned (the code order stays: byte-identical play).
    GameState n = CdBoard(4, { "Fateful Showdown", "Krovikan Horror", "Squee, Goblin Nabob", "Mountain" });
    for (const TurnSolver::Plan& p : SoleCasts(n, "Fateful Showdown"))
    { CHECK(castdiscard::WholeHandOrderPin(p.actions[0].tutor_target.str()).empty()); }
}

TEST_CASE("ArrangementStream: the lazy exact DFS emits the I3 reference list, same order (Recursion I4)")
{
    // Batches over the deck's order-relevant classes (readers, movable creatures, a flashback spell, separators), on
    // graveyards with an open reader on top, a sealed reader, a reader under a movable card, and no reader; with and
    // without a separator spell landing on top. The stream must equal ObservableArrangementsReference exactly
    // (content AND order: candidate order feeds search order), and pulling lazily must give the same prefix.
    const std::vector<std::string> pool = { "Krovikan Horror", "Squee, Goblin Nabob", "Master of Death", "Conflagrate",
                                            "Mountain", "Cathartic Reunion", "Cavalier of Flame", "Krovikan Horror",
                                            "Squee, Goblin Nabob", "Mountain" };
    const std::vector<std::vector<std::string>> gys = { {}, { "Krovikan Horror" }, { "Krovikan Horror", "Mountain" },
                                                        { "Krovikan Horror", "Squee, Goblin Nabob" },
                                                        { "Mountain", "Conflagrate" } };
    unsigned rng = 12345u;
    auto next = [&]() { rng = rng * 1103515245u + 12345u; return (rng >> 16) & 0x7FFF; };
    int compared = 0, multi = 0;
    for (int trial = 0; trial < 120; ++trial)
    {
        const std::size_t m = 2 + next() % 6;   // 2..7 cards
        std::vector<std::string> hand;
        for (std::size_t i = 0; i < m; ++i) { hand.push_back(pool[next() % pool.size()]); }
        const std::vector<std::string>& gy = gys[next() % gys.size()];
        hand.push_back("Cathartic Reunion");   // the spell candidate (last)
        GameState s = CdBoard(0, hand, gy, true);
        std::vector<Card> batch(s.players[0].hand.begin(), s.players[0].hand.end() - 1);
        const Card* spell = (next() & 1) != 0 ? &s.players[0].hand.back() : nullptr;
        const auto ref = castdiscard::ObservableArrangementsReference(s, 0, batch, spell);
        const auto got = castdiscard::ObservableArrangements(s, 0, batch, spell);
        CHECK(got == ref);
        castdiscard::ArrangementStream st = castdiscard::ObservableArrangementStream(s, 0, batch, spell);
        for (std::size_t i = 0; i < 3 && st.Has(i); ++i) { CHECK(st.Perm(i) == ref[i]); }
        CHECK(st.Has(ref.size() - 1));
        CHECK_FALSE(st.Has(ref.size()));
        ++compared;
        if (ref.size() > 1) { ++multi; }
    }
    CHECK(compared == 120);
    CHECK(multi > 20);   // the trials do exercise observable orders
}

TEST_CASE("Firestorm: our creatures it kills die together ON TOP of it, in a searched order; rollout == executor (I4)")
{
    // Krovikan Horror and Squee on our board, Firestorm X = 2 at both: the deaths are one state-based-action event
    // after Firestorm is in the graveyard (CR 704.3, 608.2n), so they land ABOVE it, and their order is observable
    // (Squee directly above the Horror returns it at the end step; the Horror on top stays open). Both orders are
    // enumerated; each resolves as pinned in both worlds.
    GameState s = CdBoard(1, { "Firestorm", "Mountain", "Mountain" }, {}, true);
    CdPut(s, "Krovikan Horror");
    CdPut(s, "Squee, Goblin Nabob");
    const int kh = s.battlefield[1].card.m_number;
    const int sq = s.battlefield[2].card.m_number;
    std::set<std::vector<int>> orders;
    for (const TurnSolver::Plan& p : SoleCasts(s, "Firestorm"))
    {
        const Action& a = p.actions[0];
        std::vector<int> ts;
        REQUIRE(castdiscard::DecodeTargets(a.tutor_target.str(), ts));
        if (a.chosen_x != 2 || std::find(ts.begin(), ts.end(), kh) == ts.end()
            || std::find(ts.begin(), ts.end(), sq) == ts.end()) { continue; }
        std::vector<int> own;
        for (int id : ts) { if (id > 0) { own.push_back(id); } }
        orders.insert(own);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = CdExec(s, p);
        const std::vector<std::string> g = Names(roll.players[0].graveyard);
        REQUIRE(g.size() == 5u);   // two Mountains (the discards), Firestorm, then the two deaths
        CHECK(g[2] == "Firestorm");
        CHECK(g[3] == std::string(own[0] == kh ? "Krovikan Horror" : "Squee, Goblin Nabob"));
        CHECK(g[4] == std::string(own[0] == kh ? "Squee, Goblin Nabob" : "Krovikan Horror"));
        CHECK(Names(exec.players[0].graveyard) == g);
        CHECK(roll.battlefield.size() == 1u);
    }
    CHECK(orders.size() == 2u);
    // Without the reader bit the order cannot matter: one variant per target set.
    GameState n = CdBoard(1, { "Firestorm", "Mountain", "Mountain" });
    CdPut(n, "Krovikan Horror");
    CdPut(n, "Squee, Goblin Nabob");
    int both = 0;
    for (const TurnSolver::Plan& p : SoleCasts(n, "Firestorm"))
    {
        std::vector<int> ts;
        castdiscard::DecodeTargets(p.actions[0].tutor_target.str(), ts);
        if (std::count_if(ts.begin(), ts.end(), [](int id) { return id > 0; }) == 2) { ++both; }
    }
    CHECK(both == 1);
}

TEST_CASE("Collective Defiance: a creature it kills lands ON TOP of the spell (CR 704.3, 608.2n; I4)")
{
    GameState s = CdBoard(4, { "Collective Defiance" }, {}, true);
    CdPut(s, "Krovikan Horror");
    const int kh = s.battlefield.back().card.m_number;
    bool seen = false;
    for (const TurnSolver::Plan& p : SoleCasts(s, "Collective Defiance"))
    {
        const Action& a = p.actions[0];
        if ((a.chosen_x & 2) == 0 || a.enchant_target != kh) { continue; }
        seen = true;
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = CdExec(s, p);
        const std::vector<std::string> g = Names(roll.players[0].graveyard);
        REQUIRE(g.size() >= 2u);
        CHECK(g[g.size() - 2] == "Collective Defiance");
        CHECK(g.back() == "Krovikan Horror");
        CHECK(Names(exec.players[0].graveyard) == g);
    }
    CHECK(seen);
}

TEST_CASE("Faithless Looting: lands ON TOP of its discards (CR 608.2n); the discard pair's order is searched (I4)")
{
    // Hand Looting, Squee, Krovikan Horror; Mountains below. Every Looting plan resolves with Looting on top of the
    // graveyard in both worlds, and the two observable orders of {Squee, Horror} under it are both reachable.
    GameState s = CdBoard(1, { "Faithless Looting", "Squee, Goblin Nabob", "Krovikan Horror" }, {}, true);
    std::set<std::vector<std::string>> pair_orders;
    int plans = 0;
    for (const TurnSolver::Plan& p : SoleCasts(s, "Faithless Looting"))
    {
        ++plans;
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = CdExec(s, p);
        const std::vector<std::string> g = Names(roll.players[0].graveyard);
        REQUIRE(g.size() == 3u);
        CHECK(g.back() == "Faithless Looting");
        CHECK(Names(exec.players[0].graveyard) == g);
        if (Sorted({ g[0], g[1] }) == Sorted({ "Squee, Goblin Nabob", "Krovikan Horror" })) { pair_orders.insert({ g[0], g[1] }); }
    }
    CHECK(plans > 0);
    CHECK(pair_orders.size() == 2u);
}

TEST_CASE("Record-playback probe cap (Recursion I8, MTG_PROBE_CD_CAP): an unbudgeted whole-hand order list stops at the cap and reports it")
{
    // seed 41041 (gi 41): the record-playback probe re-derived a continuation list on an isolated copy with no decision
    // budget, and the package axis walked every observable order of a 16-card whole-hand discard. Inside
    // TurnSolver::ProbeCdCapScope an unbudgeted axis admits at most the cap's variants and Hit() says so (the probe then
    // plays back the search's records); outside the scope, or under the cap, the list is unchanged.
    const std::vector<std::string> hand = { "Fateful Showdown", "Krovikan Horror", "Squee, Goblin Nabob", "Mountain",
                                            "Master of Death", "Cathartic Reunion" };
    auto orders = [&](const GameState& s)
    {
        std::vector<std::string> o;
        for (const TurnSolver::Plan& p : SoleCasts(s, "Fateful Showdown"))
        { o.push_back(castdiscard::WholeHandOrderPin(p.actions[0].tutor_target.str()) + "#" + p.actions[0].tutor_target.str()); }
        return o;
    };
    TurnSolver::ClearPerGameCaches();
    const std::vector<std::string> full = orders(CdBoard(4, hand, {}, true));
    REQUIRE(full.size() >= 4u);   // several observable orders, each its own variant
    {
        TurnSolver::ClearPerGameCaches();
        TurnSolver::ProbeCdCapScope cap(1);
        const std::vector<std::string> capped = orders(CdBoard(4, hand, {}, true));
        CHECK(cap.Hit());
        CHECK(capped.size() < full.size());
        // The in-place option 0 of every plan is still there: the cap only stops ADMITTING further variants.
        for (const std::string& o : capped) { CHECK(std::find(full.begin(), full.end(), o) != full.end()); }
    }
    {
        TurnSolver::ClearPerGameCaches();
        TurnSolver::ProbeCdCapScope cap(1000000);
        CHECK(orders(CdBoard(4, hand, {}, true)) == full);
        CHECK_FALSE(cap.Hit());
    }
    {
        // A BUDGETED derivation never reads the probe cap (the search keeps its own budget-staged wave).
        TurnSolver::ClearPerGameCaches();
        SearchBudget b(1000000000LL);
        SearchBudget* const prev = TurnSolver::SwapDecisionBudgetForTest(&b);
        TurnSolver::ProbeCdCapScope cap(1);
        (void)orders(CdBoard(4, hand, {}, true));
        CHECK_FALSE(cap.Hit());
        TurnSolver::SwapDecisionBudgetForTest(prev);
    }
    TurnSolver::ClearPerGameCaches();
}

namespace
{
int CdNumOnBf(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return p.card.m_number; } }
    return 0;
}
int CdTappedLands(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Mountain" && p.tapped) { ++n; } }
    return n;
}
void CdRemoveFromBf(GameState& s, int number)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        if (s.battlefield[i].card.m_number != number) { continue; }
        s.players[0].graveyard.push_back(s.battlefield[i].card);
        s.battlefield.erase(s.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
        return;
    }
}
}   // namespace

TEST_CASE("Firestorm: never two targets of one legendary name -- the legend rule leaves one (I22 sweep flag J)")
{
    // A battlefield Squee and a Squee in hand: casting the second puts one into the graveyard (CR 704.5j) before the
    // Firestorm is cast, so a set naming both cannot have X legal targets (it was skipped at apply).
    GameState s = CdBoard(4, { "Firestorm", "Squee, Goblin Nabob", "Mountain", "Mountain", "Mountain" });
    CdPut(s, "Squee, Goblin Nabob");
    std::vector<int> squees;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Squee, Goblin Nabob") { squees.push_back(p.card.m_number); } }
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == "Squee, Goblin Nabob") { squees.push_back(c.m_number); } }
    REQUIRE(squees.size() == 2);
    const CardDefinition& fs = CdDef("Firestorm");
    for (int x = 1; x <= 4; ++x)
    {
        for (const std::vector<int>& ts : castdiscard::FirestormTargetSets(s, 0, fs, x, true))
        {
            int n = 0;
            for (int id : ts) { n += std::count(squees.begin(), squees.end(), id) > 0; }
            CHECK(n <= 1);
        }
    }
    int one_squee = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Firestorm") { continue; }
            std::vector<int> ts;
            castdiscard::DecodeTargets(a.tutor_target.str(), ts);
            int n = 0;
            for (int id : ts) { n += std::count(squees.begin(), squees.end(), id) > 0; }
            CHECK(n <= 1);
            one_squee += n == 1;
        }
    }
    CHECK(one_squee > 0);
}

TEST_CASE("Krovikan Horror's ping: no activation (and nothing paid) once its source is gone (I22 sweep flag K)")
{
    GameState s = CdBoard(4, { "Firestorm", "Mountain", "Mountain", "Mountain", "Mountain" });
    CdPut(s, "Krovikan Horror");
    CdPut(s, "Squee, Goblin Nabob");
    const int horror = CdNumOnBf(s, "Krovikan Horror");
    REQUIRE(horror > 0);
    bool saw_ping = false, saw_burst = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* ping = nullptr;
        const Action* fs = nullptr;
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::SacCreatureOutlet && a.sac_source_id == horror) { ping = &a; }
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Firestorm") { fs = &a; }
        }
        if (ping == nullptr) { continue; }
        // the enumeration never pairs the ping with a Firestorm that kills its source (it runs in the trailing pass)
        if (fs != nullptr)
        {
            std::vector<int> ts;
            castdiscard::DecodeTargets(fs->tutor_target.str(), ts);
            const bool kills = std::find(ts.begin(), ts.end(), horror) != ts.end() && fs->chosen_x >= 2;   // a 2/2
            CHECK_FALSE(kills);
            continue;
        }
        // the apply: with the Horror gone the ping pays nothing and deals nothing
        if (ping->sac_count <= 1 && !saw_ping)
        {
            saw_ping = true;
            GameState roll = s;
            CdRemoveFromBf(roll, horror);
            TurnSolver::ApplyPlan(roll, p, true);
            CHECK(CdTappedLands(roll) == 0);
            CHECK(roll.players[1].life == 20);
        }
        // a burst of 2 with only ONE victim left (the Squee gone): one activation, paid {1} once (flag C)
        if (ping->sac_count == 2 && !saw_burst)
        {
            saw_burst = true;
            GameState full = s;
            TurnSolver::ApplyPlan(full, p, true);
            CHECK(CdTappedLands(full) == 2);
            CHECK(full.players[1].life == 18);
            GameState roll = s;
            CdRemoveFromBf(roll, CdNumOnBf(roll, "Squee, Goblin Nabob"));
            TurnSolver::ApplyPlan(roll, p, true);
            CHECK(CdTappedLands(roll) == 1);
            CHECK(roll.players[1].life == 19);
        }
    }
    CHECK(saw_ping);
    CHECK(saw_burst);
}

TEST_CASE("Firestorm X never exceeds the cards the same plan leaves in hand (I22 sweep flag B)")
{
    // Hand: Firestorm, Squee, two Mountains. Casting Squee too leaves at most TWO cards for the X discards.
    GameState s = CdBoard(4, { "Firestorm", "Squee, Goblin Nabob", "Mountain", "Mountain" });
    int with_squee = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* fs = nullptr;
        bool squee = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() == "Firestorm") { fs = &a; }
            if (a.card_name.str() == "Squee, Goblin Nabob") { squee = true; }
        }
        if (fs == nullptr || !squee) { continue; }
        ++with_squee;
        INFO("X=" << fs->chosen_x);
        CHECK(fs->chosen_x <= 2);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        const std::vector<std::string> rh = Names(roll.players[0].hand);
        CHECK(std::count(rh.begin(), rh.end(), std::string("Firestorm")) == 0);   // the Firestorm was cast, not skipped
    }
    CHECK(with_squee > 0);
}

TEST_CASE("A whole-hand discard (Fateful Showdown) is applied after the plan's other hand casts (I22 sweep flag L)")
{
    // "Fateful Showdown, Squee" listed in that order discarded the Squee before its cast (the cast skipped at apply).
    GameState s = CdBoard(7, { "Fateful Showdown", "Squee, Goblin Nabob", "Mountain", "Mountain" });
    int both = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool fs = false, sq = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            fs = fs || a.card_name.str() == "Fateful Showdown";
            sq = sq || a.card_name.str() == "Squee, Goblin Nabob";
        }
        if (!fs || !sq) { continue; }
        ++both;
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        CHECK(CdNumOnBf(roll, "Squee, Goblin Nabob") > 0);   // the Squee was cast, then the Showdown
        CHECK(roll.players[1].life < 20);
    }
    CHECK(both > 0);
}
