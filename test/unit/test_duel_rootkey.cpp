// THE ROOT KEY NAMES EVERY AXIS OF THE ROOT DECISION (src/ai/NcK.h KeyAxesOn, MTG_NCK_KEY_AXES default ON;
// logs/duel/duel-rootkey.md). The K-sample vote and the win-probability plateau group plans by nck::RootKey; a plan
// axis the key omitted made two different root decisions ONE candidate, scored per sample by whichever variant that
// sample's search preferred while the line played was one sample's variant. The census game (MBurn vs Cyclone seed 1,
// round 2, WP on): "Scalding Tarn, held" was scored at its no-dig twin's survival on all 8 samples and the dig base
// (Plan::dig_choice 2: the dig gate cycles Street Wraith twice) was played.
//
//   * The dig axis: the base (2) and its no-dig twin (0) get different keys; the base's key is the twin's + " dig";
//     the idle pass's twin stays "<pass>" (the "do nothing more" option), its base is "<pass> dig".
//   * The other root axes (kicker, alternative cost, mode, player target, ability mode, payment mode) split keys; an
//     ordinary plan's key is the old string (tokens only off their default); the re-solved continuation still does not.
//   * The root filter admits the twin alone for the twin's key.
//   * The plateau table: the played plan of a key is the sample-0 record that set its value (not the first record);
//     a twin folded on a sample (the base did not dig there) takes the base's value there.
#include <doctest/doctest.h>

#include "ai/NcK.h"

#include <string>
#include <vector>

namespace
{
TurnSolver::Plan TarnHeld(int dig)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = "Scalding Tarn";
    p.dig_choice = dig;
    p.dig_group = dig >= 0 ? 7 : 0;
    return p;
}
Action Cast(const char* name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    return a;
}
}   // namespace

TEST_CASE("duel root key: the searched dig splits the key; the base's key is its no-dig twin's + \" dig\"")
{
    REQUIRE(nck::KeyAxesOn());
    const std::string base = nck::RootKey(TarnHeld(2));
    const std::string twin = nck::RootKey(TarnHeld(0));
    CHECK(base != twin);
    CHECK(twin == "land=Scalding Tarn");                  // the old key: an ordinary plan is unchanged
    CHECK(base == "land=Scalding Tarn dig");
    CHECK(nck::NoDigTwinKey(base) == twin);
    CHECK(nck::NoDigTwinKey(twin).empty());
    CHECK(nck::RootKey(TarnHeld(-1)) == twin);            // no sibling at this root: no searched dig
    CHECK(nck::RootKey(TarnHeld(1)) == "land=Scalding Tarn digaff");
    CHECK(nck::NoDigTwinKey(nck::RootKey(TarnHeld(1))).empty());
    // The idle pass: its twin is THE "do nothing more" candidate, "<pass>"; the dig base is a different decision.
    TurnSolver::Plan pass0, pass2;
    pass0.dig_choice = 0;
    pass2.dig_choice = 2;
    CHECK(nck::RootKey(pass0) == "<pass>");
    CHECK(nck::RootKey(TurnSolver::Plan{}) == "<pass>");
    CHECK(nck::RootKey(pass2) == "<pass> dig");
    CHECK(nck::NoDigTwinKey(nck::RootKey(pass2)) == "<pass>");
    // The dig token is LAST, after the actions' and the plan's other tokens.
    TurnSolver::Plan cast2 = TarnHeld(2);
    cast2.actions.push_back(Cast("Ponder"));
    cast2.legend_keep_turn = 1;
    TurnSolver::Plan cast0 = cast2;
    cast0.dig_choice = 0;
    CHECK(nck::NoDigTwinKey(nck::RootKey(cast2)) == nck::RootKey(cast0));
}

TEST_CASE("duel root key: the root filter admits the no-dig twin alone for the twin's key")
{
    const TurnSolver::Plan base = TarnHeld(2), twin = TarnHeld(0);
    {
        nck::FilterScope f(true, { nck::RootKey(twin) });
        CHECK(nck::t_filter.Admit(twin));
        CHECK_FALSE(nck::t_filter.Admit(base));
    }
    {
        nck::FilterScope f(true, { nck::RootKey(base) });
        CHECK(nck::t_filter.Admit(base));
        CHECK_FALSE(nck::t_filter.Admit(twin));
    }
    {
        nck::FilterScope f(false, { nck::RootKey(base) });   // an exclusion round finds the twin
        CHECK(nck::t_filter.Admit(twin));
        CHECK_FALSE(nck::t_filter.Admit(base));
    }
}

TEST_CASE("duel root key: the other root axes split the key; a re-solved continuation still does not")
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.land_to_play = "Forest";
    p.actions.push_back(Cast("Vines of Vastwood"));
    const std::string plain = nck::RootKey(p);
    CHECK(plain == "land=Forest + 0:Vines of Vastwood");   // unchanged for an ordinary action
    auto with = [&](auto&& edit) { TurnSolver::Plan q = p; edit(q.actions[0], q); return nck::RootKey(q); };
    CHECK(with([](Action& a, TurnSolver::Plan&) { a.kicked = true; a.kick_count = 1; }) != plain);
    CHECK(with([](Action& a, TurnSolver::Plan&) { a.alt_cost = true; }) != plain);
    CHECK(with([](Action& a, TurnSolver::Plan&) { a.evoke = true; }) != plain);
    CHECK(with([](Action& a, TurnSolver::Plan&) { a.player_target = 1; }) != plain);
    CHECK(with([](Action& a, TurnSolver::Plan&) { a.ability_mode = Action::AbilityMode::TapTreasure; }) != plain);
    CHECK(with([](Action& a, TurnSolver::Plan&) { a.modal.mask = 1; a.modal.tgt[0] = 12; }) != plain);
    CHECK(with([](Action& a, TurnSolver::Plan&) { a.modal.mask = 1; a.modal.tgt[0] = 12; })
          != with([](Action& a, TurnSolver::Plan&) { a.modal.mask = 1; a.modal.tgt[0] = 13; }));
    CHECK(with([](Action& a, TurnSolver::Plan&) { a.devour_count = 0; }) != plain);
    CHECK(with([](Action&, TurnSolver::Plan& q) { q.tapmode_choice = 1; }) != plain);
    CHECK(with([](Action&, TurnSolver::Plan& q) { q.land_from_gy = true; }) != plain);
    // Not root decisions: post-reveal pins (the real game's blind chooser re-decides them), the continuation,
    // and derived fields.
    CHECK(with([](Action& a, TurnSolver::Plan&) { a.ponder_keep = 2; }) == plain);
    CHECK(with([](Action& a, TurnSolver::Plan&) { a.hand_index = 3; a.eval = 9; }) == plain);
    CHECK(with([](Action&, TurnSolver::Plan& q) { q.ponder_choice = 1; q.putback_choice = 2; q.bp_choice = 1;
                                                   q.value = 99; q.dig_group = 5; }) == plain);
}

TEST_CASE("duel root key: the plateau table plays the plan sample 0 scored and fills a folded no-dig twin")
{
    const int K = 3, mt = 15;
    nck::WpTable t;
    const TurnSolver::Plan base = TarnHeld(2), twin = TarnHeld(0);
    TurnSolver::Plan base_low = base;
    base_low.value = 1;   // a second sample-0 record under the base's key, recorded first and worse
    // Sample 0: the low-valued plan first, then the better one under the same key; the twin; the pass.
    CHECK(t.Add(0, K, nck::RootKey(base_low), base_low, 0.003, mt + 1, true) == 0);
    CHECK(t.Add(0, K, nck::RootKey(base), base, 0.004, mt + 1, true) == 0);
    CHECK(t.Add(0, K, nck::RootKey(twin), twin, 0.007, mt + 1, true) == 1);
    CHECK(t.Add(0, K, "<pass>", TurnSolver::Plan{}, 0.007, mt + 1, true) == 2);
    CHECK(t.kplan[0].value == base.value);   // the record that set the value, not the first one
    // Sample 1: the base did not dig, so its twin was folded (not recorded); sample 2: both recorded.
    t.Add(1, K, nck::RootKey(base), base, 0.007, mt + 1, true);
    t.Add(1, K, "<pass>", TurnSolver::Plan{}, 0.007, mt + 1, true);
    t.Add(2, K, nck::RootKey(base), base, 0.003, mt + 1, true);
    t.Add(2, K, nck::RootKey(twin), twin, 0.007, mt + 1, true);
    t.Add(2, K, "<pass>", TurnSolver::Plan{}, 0.007, mt + 1, true);
    CHECK(t.Add(1, K, "land=Mountain", TurnSolver::Plan{}, 0.05, mt + 1, true) == -1);   // not on sample 0: dropped
    CHECK(t.vals[1][1].v < 0.0);
    t.FillFoldedTwins(K);
    CHECK(t.vals[1][1].v == doctest::Approx(0.007));   // the folded twin takes the base's value there
    CHECK(t.vals[0][1].v == doctest::Approx(0.007));   // the base keeps its own
    std::vector<double> means;
    const int best = nck::WpPick(t.vals, mt, &means);
    CHECK(best == 1);                                   // the twin (held Tarn, no digs), not the dig base
    CHECK(t.kplan[static_cast<std::size_t>(best)].dig_choice == 0);
    CHECK(means[0] < means[1]);
    // The old route (axes off): the first record under a key stays the played plan.
    nck::WpTable o;
    o.Add(0, K, "k", base_low, 0.003, mt + 1, false);
    o.Add(0, K, "k", base, 0.004, mt + 1, false);
    CHECK(o.kplan[0].value == base_low.value);
}
