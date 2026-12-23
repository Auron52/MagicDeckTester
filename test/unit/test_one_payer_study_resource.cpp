// The first isolated A-core port: a real engine certificate, an impossible line,
// and supply created during a line. No prototype play or augment integration.
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "ai/ManaPayment.h"
#include "ai/manasolve/Certificate.h"
#include "ai/manasolve/LineQuery.h"
#include "ai/manasolve/ResourceSolver.h"
#include "ai/manasolve/Study.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
void EnsureCards()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState Board(const std::vector<std::string>& field, const std::vector<std::string>& hand)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::PreCombatMain;
    int num = 1;
    for (const std::string& name : field)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        REQUIRE(def != nullptr);
        Permanent p;
        p.card = def->card;
        p.card.m_number = num++;
        p.controller_index = 0;
        p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    int hand_num = 100;
    for (const std::string& name : hand)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(name);
        REQUIRE(def != nullptr);
        Card card = def->card;
        card.m_number = hand_num++;
        s.players[0].hand.push_back(card);
    }
    return s;
}

Action Cast(const GameState& s, const char* name)
{
    const CardDefinition* def = CardDatabase::Instance().Lookup(name);
    REQUIRE(def != nullptr);
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = def->card.m_name;
    a.def = def;
    a.cost = def->card.m_mana_cost;
    a.is_noncreature = !def->card.IsCreature();
    a.card_mv = a.cost.ManaValue();
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    { if (s.players[0].hand[static_cast<std::size_t>(i)].m_name.str() == name) { a.hand_index = i; break; } }
    return a;
}

manasolve::Verdict Run(const GameState& state, const std::vector<Action>& actions,
                      std::vector<manasolve::ReserveDemand> holds = {}, GameState* after = nullptr,
                      std::vector<std::pair<int, int>> source_prices = {}, bool clear_memo = true)
{
    TurnSolver::Plan plan;
    plan.actions = actions;
    plan.searched_order = true;
    manasolve::LineQuery q = manasolve::LineQueryFromPlan(state, plan, true);
    q.order = manasolve::OrderPolicy::Fixed;
    q.reserve.demands = std::move(holds);
    q.source_prices = std::move(source_prices);
    if (clear_memo) { manasolve::ResourceMemoClear(); }
    auto solver = manasolve::MakeResourceSolver();
    const manasolve::Verdict result = manasolve::SolveChecked(*solver, q);
    if (result.kind == manasolve::Verdict::Payable)
    {
        const manasolve::CertCheck check = manasolve::CheckCertificate(q, result.cert, after);
        CHECK_MESSAGE(check.ok(), "certificate replay failed: ", check.why);
    }
    return result;
}

int Open(const GameState& s, const char* name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { n += p.card.m_name.str() == name && !p.tapped; }
    return n;
}
}

TEST_CASE("one-payer study: isolated resource core pays a legal line and refuses an impossible one")
{
    EnsureCards();
    const GameState state = Board({"Forest", "Forest", "Island"}, {"Muscle Sliver", "Lord of Atlantis"});
    CHECK(Run(state, {Cast(state, "Muscle Sliver")}).kind == manasolve::Verdict::Payable);
    const auto refused = Run(state, {Cast(state, "Muscle Sliver"), Cast(state, "Lord of Atlantis")});
    CHECK(refused.kind == manasolve::Verdict::Unpayable);
    CHECK(refused.fail_step == 1);
    CHECK(Run(state, {}).kind == manasolve::Verdict::Payable);
}

TEST_CASE("one-payer study: isolated resource core spends a spell-created Treasure")
{
    EnsureCards();
    const GameState state = Board({"Forest", "Ignoble Hierarch"}, {"Gold Rush", "Elvish Mystic"});
    CHECK(Run(state, {Cast(state, "Gold Rush"), Cast(state, "Elvish Mystic")}).kind
          == manasolve::Verdict::Payable);
}

TEST_CASE("one-payer study: later bill after a battlefield tutor needs the fetched source model")
{
    EnsureCards();
    GameState state = Board({"Forest", "Forest", "Concordant Crossroads"},
                            {"Green Sun's Zenith", "Elvish Mystic"});
    const CardDefinition* elf = CardDatabase::Instance().Lookup("Arbor Elf");
    REQUIRE(elf != nullptr);
    Card fetched = elf->card;
    fetched.m_number = 200;
    state.players[0].library.push_back(fetched);
    Action zenith = Cast(state, "Green Sun's Zenith");
    zenith.chosen_x = 1;
    zenith.cost.generic = 1;
    zenith.tutor_target = "Arbor Elf";
    const auto line = Run(state, {zenith, Cast(state, "Elvish Mystic")});
    CHECK(line.kind == manasolve::Verdict::Unmodeled);
    CHECK(line.unmodeled_reason.find("battlefield tutor") != std::string::npos);
}

TEST_CASE("one-payer study: segment stops at a battlefield tutor without an unseen-line flag")
{
    EnsureCards();
    GameState state = Board({"Forest", "Forest", "Forest"},
                            {"Green Sun's Zenith", "Elvish Mystic"});
    const CardDefinition* elf = CardDatabase::Instance().Lookup("Arbor Elf");
    REQUIRE(elf != nullptr);
    Card fetched = elf->card;
    fetched.m_number = 200;
    state.players[0].library.push_back(fetched);
    Action zenith = Cast(state, "Green Sun's Zenith");
    zenith.chosen_x = 1;
    zenith.cost.generic = 1;
    zenith.tutor_target = "Arbor Elf";
    postapply::PayRec payment;
    payment.pre = state;
    payment.post = state; // an unchanged marker makes a legal option observable
    payment.cost = zenith.cost;
    payment.line_actions = {zenith, Cast(state, "Elvish Mystic")};
    payment.has_spell = true;
    payment.spell = state.players[0].hand.front();
    CHECK_FALSE(manasolve::study::ObservePricedSequence(payment, 0, 0, 0, 0,
                                                        "test", "sequence", 0).has_value());
    CHECK(manasolve::study::ObservePricedSegment(payment, 0, 0, 0, 0,
                                                 "test", "segment", 0).has_value());
}

TEST_CASE("one-payer study: prepayment flex choice is independent of the native post board")
{
    EnsureCards();
    GameState state = Board({"Stomping Ground", "Mountain"},
                            {"Sol Ring", "Elvish Mystic"});
    const CardDefinition* bolt = CardDatabase::Instance().Lookup("Lightning Bolt");
    REQUIRE(bolt != nullptr);
    Card draw = bolt->card;
    draw.m_number = 200;
    state.players[0].library.push_back(draw);
    postapply::PayRec payment;
    payment.pre = state;
    payment.post = state;
    payment.post.battlefield[0].tapped = true; // a different native payment
    payment.cost = Cast(state, "Sol Ring").cost;
    payment.line_actions = {Cast(state, "Sol Ring")};
    payment.has_spell = true;
    payment.spell = state.players[0].hand.front();
    const auto before = manasolve::study::ChoosePricedFlexBeforePayment(payment);
    const auto after = manasolve::study::ObservePricedFlex(payment, 0, 0, 0, 0,
                                                          "test", "priced", 0);
    REQUIRE(before.has_value());
    REQUIRE(after.has_value());
    GameState from_before = state, from_after = state;
    REQUIRE(manaoracle::ReplayPaymentOption(from_before, *before, payment.cost, false));
    REQUIRE(manaoracle::ReplayPaymentOption(from_after, *after, payment.cost, false));
    CHECK(from_before == from_after);
}

TEST_CASE("one-payer study: priced source remains open after a legal payment")
{
    EnsureCards();
    const GameState s = Board({"Forest", "Island"}, {"Sol Ring"});
    GameState keep_forest, keep_island;
    REQUIRE(Run(s, {Cast(s, "Sol Ring")}, {}, &keep_forest, {{1, 100}}).kind
            == manasolve::Verdict::Payable);
    REQUIRE(Run(s, {Cast(s, "Sol Ring")}, {}, &keep_island, {{2, 100}}, false).kind
            == manasolve::Verdict::Payable);
    CHECK(Open(keep_forest, "Forest") == 1);
    CHECK(Open(keep_forest, "Island") == 0);
    CHECK(Open(keep_island, "Island") == 1);
    CHECK(Open(keep_island, "Forest") == 0);
}

TEST_CASE("one-payer study: visible green demand preserves a dual land over Mountain")
{
    EnsureCards();
    GameState s = Board({"Stomping Ground", "Mountain"}, {"Elvish Mystic"});
    const CardDefinition* bolt = CardDatabase::Instance().Lookup("Lightning Bolt");
    REQUIRE(bolt != nullptr);
    Card draw = bolt->card;
    draw.m_number = 200;
    s.players[0].library.push_back(draw);
    postapply::PayRec payment;
    payment.pre = s;
    payment.post = s; // the returned option is compared with this untouched marker
    payment.cost.generic = 1;
    const auto priced = manasolve::study::ObservePricedBill(payment, 0, 0, 0, 0, "test", "priced", 0);
    REQUIRE(priced.has_value());
    GameState after = s;
    REQUIRE(manaoracle::ReplayPaymentOption(after, *priced, payment.cost, false));
    CHECK(Open(after, "Stomping Ground") == 1);
    CHECK(Open(after, "Mountain") == 0);
}

TEST_CASE("one-payer study: priced current bill preserves the recorded line's green pip")
{
    EnsureCards();
    const GameState s = Board({"Forest", "Mountain"}, {});
    postapply::PayRec payment;
    payment.pre = s;
    payment.post = s; // an unchanged marker makes a legal payment return as an option
    payment.cost.generic = 1;
    payment.line_owed.generic = 1;
    payment.line_owed.green = 1;
    const auto line = manasolve::study::ObservePricedLine(payment, 0, 0, 0, 0,
                                                         "test", "hard-line", 0);
    REQUIRE(line.has_value());
    GameState after = s;
    REQUIRE(manaoracle::ReplayPaymentOption(after, *line, payment.cost, false));
    CHECK(Open(after, "Forest") == 1);
    CHECK(Open(after, "Mountain") == 0);
    ManaCost green;
    green.green = 1;
    CHECK(TapForCostDirect(after, green, false));
}

TEST_CASE("one-payer study: ordered current ritual funds a later cast")
{
    EnsureCards();
    const GameState s = Board({"Mountain", "Mountain", "Mountain"},
                              {"Seething Song", "Lightning Bolt"});
    postapply::PayRec payment;
    payment.pre = s;
    payment.post = s;
    payment.cost = Cast(s, "Seething Song").cost;
    payment.line_owed = payment.cost;
    payment.line_owed.red += 1;
    payment.has_spell = true;
    payment.spell = s.players[0].hand[0];
    payment.line_actions = {Cast(s, "Seething Song"), Cast(s, "Lightning Bolt")};
    CHECK_FALSE(manasolve::study::ObservePricedLine(payment, 0, 0, 0, 0,
                                                      "test", "aggregate-ritual", 0).has_value());
    const auto sequence = manasolve::study::ObservePricedSequence(payment, 0, 0, 0, 0,
                                                                  "test", "sequence-ritual", 0);
    REQUIRE(sequence.has_value());
    GameState after = s;
    CHECK(manaoracle::ReplayPaymentOption(after, *sequence, payment.cost, false));
}

TEST_CASE("one-payer study: reserved Aura host reopens after the current bill")
{
    EnsureCards();
    GameState s = Board({"Forest", "Forest", "Forest", "Forest"},
                        {"Overgrowth", "Elvish Mystic"});
    s.deck_has_land_aura = true;
    s.battlefield[0].tapped = true; // the cast site temporarily hides its host
    postapply::PayRec payment;
    payment.pre = s;
    payment.post = s;
    payment.cost = Cast(s, "Overgrowth").cost;
    payment.line_owed = payment.cost;
    payment.line_owed.green += 1;
    payment.has_spell = true;
    payment.spell = s.players[0].hand[0];
    Action aura = Cast(s, "Overgrowth");
    aura.enchant_target = 1;
    payment.line_actions = {aura, Cast(s, "Elvish Mystic")};
    CHECK_FALSE(manasolve::study::ObservePricedSequence(payment, 0, 0, 0, 0,
                                                         "test", "host-hidden", 0).has_value());
    payment.reserved_host = 1;
    const auto sequence = manasolve::study::ObservePricedSequence(payment, 0, 0, 0, 0,
                                                                  "test", "host-reopens", 0);
    REQUIRE(sequence.has_value());
    GameState after = s;
    REQUIRE(manaoracle::ReplayPaymentOption(after, *sequence, payment.cost, false));
    CHECK(after.battlefield[0].tapped); // the cast site releases it after this bill
}

TEST_CASE("one-payer study: deferred Aura host cannot fund the first bill")
{
    EnsureCards();
    GameState model = Board({"Forest", "Forest", "Forest", "Forest"},
                            {"Overgrowth", "Elvish Mystic"});
    model.deck_has_land_aura = true;
    Action aura = Cast(model, "Overgrowth");
    aura.enchant_target = 1;
    TurnSolver::Plan plan;
    plan.actions = {aura, Cast(model, "Elvish Mystic")};
    plan.searched_order = true;
    manasolve::LineQuery q = manasolve::LineQueryFromPlan(model, plan, true);
    q.plan.reset(); // a mid-cast model board cannot replay the complete engine line
    q.order = manasolve::OrderPolicy::Fixed;
    q.source_ready_after_first = 1;
    q.source_prices = {{2, 100}, {3, 100}, {4, 100}}; // make the deferred host the cheapest source
    manasolve::ResourceMemoClear();
    auto solver = manasolve::MakeResourceSolver();
    const auto verdict = manasolve::SolveChecked(*solver, q);
    REQUIRE(verdict.kind == manasolve::Verdict::Payable);
    const auto script = verdict.cert.script.empty()
        ? manasolve::ScriptFromSteps(q, verdict.cert) : verdict.cert.script;
    REQUIRE_FALSE(script.empty());
    for (const TurnSolver::PreTap& tap : script[0].taps) { CHECK(tap.num != 1); }
    GameState prepayment = model;
    prepayment.battlefield[0].tapped = true;
    CHECK(manaoracle::ReplayPaymentOption(prepayment, script[0], aura.cost, false));
}

TEST_CASE("one-payer study: a same-window Counterspell hold keeps both Islands open")
{
    EnsureCards();
    const GameState s = Board({"Island", "Mountain", "Forest", "Island"}, {"Muscle Sliver", "Counterspell"});
    manasolve::ReserveDemand hold;
    hold.cost.blue = 2;
    hold.why = "Counterspell response";
    GameState after;
    const auto v = Run(s, {Cast(s, "Muscle Sliver")}, {hold}, &after);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    CHECK(Open(after, "Island") == 2);
    CHECK(Open(after, "Mountain") == 0);
    CHECK(Open(after, "Forest") == 0);

    hold.cost.blue = 0;
    hold.cost.red = 1;
    hold.why = "Lightning Bolt response";
    GameState bolt_after;
    REQUIRE(Run(s, {Cast(s, "Muscle Sliver")}, {hold}, &bolt_after).kind
            == manasolve::Verdict::Payable);
    CHECK(Open(bolt_after, "Mountain") == 1);
    CHECK(Open(bolt_after, "Island") == 1);

    // A response after the phase or turn boundary cannot use floating mana from
    // this payment. The current resource model must classify that separate
    // window as unknown until it can certify the pool reset.
    hold.cost.red = 0;
    hold.cost.blue = 2;
    hold.why = "Counterspell after pool reset";
    hold.after_pool_reset = true;
    CHECK(Run(s, {Cast(s, "Muscle Sliver")}, {hold}).kind == manasolve::Verdict::Unmodeled);
}

TEST_CASE("one-payer study: a later response cannot spend old float or a summoning-sick dork")
{
    EnsureCards();
    const GameState ring = Board({"Forest", "Sol Ring"}, {"Muscle Sliver"});
    GameState ring_after;
    REQUIRE(Run(ring, {Cast(ring, "Muscle Sliver")}, {}, &ring_after).kind
            == manasolve::Verdict::Payable);
    ManaCost one;
    one.generic = 1;
    CHECK(ring_after.floating_mana.colorless == 1);
    GameState same_window = ring_after;
    CHECK(TapForCostDirect(same_window, one, false));
    GameState later_window = ring_after;
    later_window.floating_mana = ManaPool{};
    CHECK_FALSE(TapForCostDirect(later_window, one, false));
    manasolve::ReserveDemand hold;
    hold.cost = one;
    hold.after_pool_reset = true;
    CHECK(Run(ring, {Cast(ring, "Muscle Sliver")}, {hold}).kind
          == manasolve::Verdict::Unmodeled);

    const GameState dork = Board({"Forest"}, {"Elvish Mystic"});
    GameState dork_after;
    REQUIRE(Run(dork, {Cast(dork, "Elvish Mystic")}, {}, &dork_after).kind
            == manasolve::Verdict::Payable);
    ManaCost green;
    green.green = 1;
    CHECK_FALSE(TapForCostDirect(dork_after, green, false));
    hold.cost = green;
    CHECK(Run(dork, {Cast(dork, "Elvish Mystic")}, {hold}).kind
          == manasolve::Verdict::Unmodeled);
}

TEST_CASE("one-payer study: Arbor Elf and an enchanted Forest fund a seven-mana bill")
{
    EnsureCards();
    GameState s = Board({"Forest", "Arbor Elf", "Forest", "Overgrowth", "Forest"}, {});
    s.deck_has_land_aura = true;
    s.battlefield[3].aura_attached_to = s.battlefield[2].card.m_number;
    CHECK(HumanPreTapOfferFor(s, s.battlefield[1]).route == HumanPreTapOffer::Route::None);

    ManaCost bill;
    bill.generic = 5;
    bill.green = 2;
    manasolve::LineQuery q;
    q.board = &s;
    q.controller = s.active_player_index;
    q.phase = s.phase;
    q.pre_combat = true;
    q.order = manasolve::OrderPolicy::Fixed;
    manasolve::Step step;
    step.kind = manasolve::StepKind::Cast;
    step.action.kind = Action::Kind::CastFromHand;
    step.action.is_noncreature = false;
    step.pins.cost = bill;
    q.steps.push_back(step);

    manasolve::ResourceMemoClear();
    auto solver = manasolve::MakeResourceSolver();
    const manasolve::Verdict v = manasolve::SolveChecked(*solver, q);
    REQUIRE(v.kind == manasolve::Verdict::Payable);
    const auto script = v.cert.script.empty() ? manasolve::ScriptFromSteps(q, v.cert) : v.cert.script;
    REQUIRE(script.size() == 1);
    GameState copy = s;
    CHECK(manaoracle::ReplayPaymentOption(copy, script[0], bill, true));
}

TEST_CASE("one-payer study: an uncompiled Wirewood Lodge burst cannot claim unpayable")
{
    EnsureCards();
    GameState s = Board({"Wirewood Lodge", "Priest of Titania", "Llanowar Elves",
                         "Allosaurus Shepherd", "Allosaurus Shepherd",
                         "Allosaurus Shepherd", "Allosaurus Shepherd"}, {});
    s.battlefield[1].tapped = true;
    ManaCost bill;
    bill.generic = 4;
    bill.green = 2;
    manasolve::LineQuery q;
    q.board = &s;
    q.controller = s.active_player_index;
    q.phase = s.phase;
    q.pre_combat = true;
    q.order = manasolve::OrderPolicy::Fixed;
    manasolve::Step step;
    step.kind = manasolve::StepKind::Cast;
    step.action.kind = Action::Kind::CastFromHand;
    step.action.is_noncreature = false;
    step.pins.cost = bill;
    q.steps.push_back(step);

    manasolve::ResourceMemoClear();
    auto solver = manasolve::MakeResourceSolver();
    const manasolve::Verdict v = manasolve::SolveChecked(*solver, q);
    CHECK(v.kind == manasolve::Verdict::Unmodeled);
    CHECK(v.unmodeled_reason.find("untap-creature burst") != std::string::npos);
}

TEST_CASE("one-payer study: a same-main hold chooses sources for Counterspell or Bolt intent")
{
    EnsureCards();
    const GameState s = Board({"Island", "Island", "Mountain", "Forest"}, {"Muscle Sliver"});
    ManaCost counter; counter.blue = 2;
    GameState after_counter;
    const auto blue = Run(s, {Cast(s, "Muscle Sliver")},
                          {{counter, false, "Counterspell intent"}}, &after_counter);
    REQUIRE(blue.kind == manasolve::Verdict::Payable);
    CHECK(Open(after_counter, "Island") == 2);
    CHECK(Open(after_counter, "Mountain") == 0);

    ManaCost bolt; bolt.red = 1;
    GameState after_bolt;
    const auto red = Run(s, {Cast(s, "Muscle Sliver")},
                         {{bolt, false, "Bolt intent"}}, &after_bolt);
    REQUIRE(red.kind == manasolve::Verdict::Payable);
    CHECK(Open(after_bolt, "Mountain") == 1);
    CHECK(Open(after_bolt, "Island") == 1);
}

TEST_CASE("one-payer study: a summoning-sick dork cannot supply a later hold")
{
    EnsureCards();
    GameState s = Board({"Forest", "Forest", "Elvish Mystic"}, {"Muscle Sliver"});
    ManaCost green; green.green = 1;
    CHECK(Run(s, {Cast(s, "Muscle Sliver")}, {{green, false, "later green"}}).kind
          == manasolve::Verdict::Payable);
    s.battlefield[2].entered_this_turn = true;
    CHECK(Run(s, {Cast(s, "Muscle Sliver")}, {{green, false, "later green"}}).kind
          == manasolve::Verdict::Unpayable);
}

TEST_CASE("one-payer study: Sol Ring float cannot certify a hold after the pool resets")
{
    EnsureCards();
    const GameState s = Board({"Forest", "Sol Ring"}, {"Muscle Sliver"});
    ManaCost one; one.generic = 1;
    // Sol Ring's second unit can cover a same-main reserve, but that floating
    // unit vanishes at a later response window. The current solver declines
    // that later-window question rather than certifying the wrong payment.
    CHECK(Run(s, {Cast(s, "Muscle Sliver")}, {{one, false, "same main"}}).kind
          == manasolve::Verdict::Payable);
    CHECK(Run(s, {Cast(s, "Muscle Sliver")}, {{one, false, "later window", true}}).kind
          == manasolve::Verdict::Unmodeled);
}
