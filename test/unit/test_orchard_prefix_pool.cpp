#include <doctest/doctest.h>
#include "ai/TurnSolver.h"

namespace
{
using Prefix = TurnSolver::OrchardCollectionPrefix;
using Pool = TurnSolver::OrchardCollectionPrefixPool;
std::shared_ptr<Prefix> PrefixValue()
{
    auto p = std::make_shared<Prefix>();
    Action tap;
    tap.kind = Action::Kind::BankManaTap;
    tap.card_name = "Forbidden Orchard";
    tap.sac_source_id = 11;
    tap.chosen_float_color = "U";
    tap.sac_victim_id = 2;
    p->taps.push_back(tap);
    p->hand_numbers = {17, 18};
    p->next_token_number = 200;
    return p;
}
}

TEST_CASE("Orchard prefix pool: identical bound results share immutable storage")
{
    Pool pool;
    auto first = pool.Intern(PrefixValue());
    for (int i = 0; i < 1000; ++i)
    {
        auto candidate = PrefixValue();
        REQUIRE(*candidate == *first);
        CHECK(pool.Intern(candidate).get() == first.get());
    }
    CHECK_FALSE(pool.Intern(nullptr));
}

TEST_CASE("Orchard prefix pool: physical state and payer choices stay distinct")
{
    Pool pool;
    auto first = pool.Intern(PrefixValue());
    SUBCASE("payer colour")
    { auto p = PrefixValue(); p->taps[0].chosen_float_color = "G"; CHECK(pool.Intern(p).get() != first.get()); }
    SUBCASE("source identity")
    { auto p = PrefixValue(); ++p->taps[0].sac_source_id; CHECK(pool.Intern(p).get() != first.get()); }
    SUBCASE("token identity")
    { auto p = PrefixValue(); ++p->next_token_number; CHECK(pool.Intern(p).get() != first.get()); }
    SUBCASE("hand order")
    { auto p = PrefixValue(); std::swap(p->hand_numbers[0], p->hand_numbers[1]); CHECK(pool.Intern(p).get() != first.get()); }
    SUBCASE("action field outside the bucketing hash")
    { auto p = PrefixValue(); p->taps[0].trick_hand_target = "different"; CHECK(pool.Intern(p).get() != first.get()); }
}

TEST_CASE("Orchard prefix pool: equal content with different capacities stays distinct")
{
    Pool pool;
    auto p = PrefixValue();
    SUBCASE("tap vector") { p->taps.reserve(10); }
    SUBCASE("hand vector") { p->hand_numbers.reserve(10); }
    SUBCASE("action string") { p->taps[0].trick_hand_target.reserve(100); }
    SUBCASE("nested action vector") { p->taps[0].breakpoint_casts.reserve(10); }
    SUBCASE("recursive action string")
    { Action inner; p->taps[0].breakpoint_casts.push_back(inner); p->taps[0].breakpoint_casts[0].trick_hand_target.reserve(100); }
    auto different = std::make_shared<Prefix>(*p);
    REQUIRE(*different == *p);
    // Copy construction drops the excess vector/string capacity from this fixture.
    auto first = pool.Intern(p);
    CHECK(pool.Intern(different).get() != first.get());
}

TEST_CASE("Orchard prefix pool: replay payload identity preserves recursive storage")
{
    Pool pool;
    auto p = PrefixValue();
    p->taps[0].ritual_taps = LiteralManaTapPins({{11, Color::Blue}});
    auto first = pool.Intern(p);
    auto same = std::make_shared<Prefix>(*p);
    CHECK(pool.Intern(same).get() == first.get());
    auto independent = std::make_shared<Prefix>(*p);
    independent->taps[0].ritual_taps = LiteralManaTapPins({{11, Color::Blue}});
    REQUIRE(*independent == *p);
    CHECK(pool.Intern(independent).get() != first.get());
}

TEST_CASE("Orchard prefix pool: local pool expires while immutable plans remain valid")
{
    std::shared_ptr<const Prefix> held;
    std::weak_ptr<const Prefix> weak;
    {
        Pool pool;
        held = pool.Intern(PrefixValue());
        weak = held;
    }
    REQUIRE_FALSE(weak.expired());
    // Postcombat rebinding copies provenance before changing it.
    auto rebound = std::make_shared<Prefix>(*held);
    rebound->taps.clear();
    rebound->hand_numbers.clear();
    CHECK(held->taps.size() == 1);
    CHECK(held->hand_numbers == (std::vector<int>{17, 18}));
    held.reset();
    CHECK(weak.expired());
}
