// Control-deck package P8 (docs/design/control-decks-integration-plan.md section 5): opponent-choice packages --
// Intuition, Gifts Ungiven, Fact or Fiction (core/OpponentChoice.h, the generalised core/RevelationPackages.h).
// What is pinned: the params; the resolution of each card under the USER-question default W0 (the opponent takes the
// option worst for us by the evaluator); the one-function swap points (the evaluator pointer, the R8 real-pick hook);
// the cast-time emission of OUR choice (packages in waves, Fact or Fiction's two pile pins); executor == rollout on
// the same pin; completeness (a package only a later wave admits is found by the search).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentChoice.h"
#include "core/RevelationPackages.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
void EnsureCardsP8()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& DefP8(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card CardP8(const std::string& name, int number)
{
    Card c = DefP8(name).card;
    c.m_number = number;
    return c;
}
void PutP8(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = CardP8(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
GameState BaseP8()
{
    EnsureCardsP8();
    GameState s;                       // m_provider null: the generic provider (base OppChoice* hooks)
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.deck_has_landfall   = false;
    s.deck_has_revolt     = false;
    return s;
}
void LibP8(GameState& s, const std::vector<std::string>& names, int base = 100)
{
    for (std::size_t k = 0; k < names.size(); ++k)
    { s.players[0].library.push_back(CardP8(names[k], base + static_cast<int>(k))); }
}
int CountP8(const std::vector<Card>& zone, const std::string& name)
{
    int n = 0;
    for (const Card& c : zone) { if (c.m_name.str() == name) { ++n; } }
    return n;
}
std::vector<std::string> NamesP8(const std::vector<Card>& zone, const std::string& skip = std::string())
{
    std::vector<std::string> out;
    for (const Card& c : zone) { if (c.m_name.str() != skip) { out.push_back(c.m_name.str()); } }
    std::sort(out.begin(), out.end());
    return out;
}
StackEntry EntryP8(const std::string& card, const std::string& pin)
{
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = CardP8(card, 900);
    e.controller_index = 0;
    e.tutor_target     = pin;
    return e;
}
// GameEngine::ResolveStack's shape (top first): the executor world's resolver.
void ResolveAllP8(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
std::vector<std::string> BfNamesP8(const GameState& s)
{
    std::vector<std::string> out;
    for (const Permanent& p : s.battlefield) { out.push_back(p.card.m_name.str() + (p.tapped ? "(T)" : "")); }
    std::sort(out.begin(), out.end());
    return out;
}
// The base evaluator's hand value with fewer than five lands: nonland 4, land 2.
int HandValueP8(const std::vector<Card>& hand)
{
    int v = 0;
    for (const Card& c : hand) { v += DefP8(c.m_name.str()).card.IsLand() ? 2 : 4; }
    return v;
}
}   // namespace

TEST_CASE("P8 params: Intuition, Gifts Ungiven and Fact or Fiction load their opponent-choice params")
{
    EnsureCardsP8();
    const CardParams& in = DefP8("Intuition").params;
    CHECK(in.tutor_package_count == 3);
    CHECK(in.tutor_package_exact);
    CHECK_FALSE(in.tutor_package_distinct_names);
    CHECK(in.opp_choice_count == 1);
    CHECK_FALSE(in.opp_choice_to_graveyard);
    CHECK_FALSE(in.tutor_to_hand);   // never the single-target tutor path
    CHECK_FALSE(IsLibraryTutor(in));
    const CardParams& gu = DefP8("Gifts Ungiven").params;
    CHECK(gu.tutor_package_count == 4);
    CHECK(gu.tutor_package_distinct_names);
    CHECK_FALSE(gu.tutor_package_exact);
    CHECK(gu.opp_choice_count == 2);
    CHECK(gu.opp_choice_to_graveyard);
    const CardParams& ff = DefP8("Fact or Fiction").params;
    CHECK(ff.opp_separates_piles == 5);
    CHECK(ff.draw == 0);
    CHECK(DefP8("Fact or Fiction").tmpl == CardTemplate::None);   // "custom": not the draw path
    CHECK(oppchoice::IsOppChoiceSpell(in));
    CHECK(oppchoice::IsOppChoiceSpell(gu));
    CHECK(oppchoice::IsOppChoiceSpell(ff));
    CHECK_FALSE(oppchoice::IsOppChoiceSpell(DefP8("Diabolic Revelation").params));
}

TEST_CASE("P8 Intuition: the opponent (W0) gives us the card worth least; the other two go to the graveyard; one shuffle")
{
    GameState s = BaseP8();
    LibP8(s, { "Island", "Lightning Bolt", "Island", "Forest", "Lightning Bolt" });
    const std::uint64_t sc0 = s.search_count;
    EffectHandler::Resolve(s, EntryP8("Intuition",
                                      revpkg::EncodePackage(0, { "Island", "Island", "Lightning Bolt" })),
                           DefP8("Intuition"));
    CHECK(NamesP8(s.players[0].hand) == std::vector<std::string>{ "Island" });   // land 2 < Bolt 4
    CHECK(CountP8(s.players[0].graveyard, "Island") == 1);
    CHECK(CountP8(s.players[0].graveyard, "Lightning Bolt") == 1);
    CHECK(CountP8(s.players[0].graveyard, "Intuition") == 1);                      // the spell itself
    CHECK(s.players[0].library.size() == 2);
    CHECK(s.search_count == sc0 + 1);
    CHECK(s.players[0].cards_drawn_this_turn == 0);                                // not a draw

    // Three of one name: the pick is moot -- one copy to hand, two to the graveyard.
    GameState t = BaseP8();
    LibP8(t, { "Lightning Bolt", "Lightning Bolt", "Lightning Bolt", "Island" });
    oppchoice::ResolveOppChoiceSpell(t, 0, DefP8("Intuition"),
                                     revpkg::EncodePackage(0, { "Lightning Bolt", "Lightning Bolt", "Lightning Bolt" }));
    CHECK(CountP8(t.players[0].hand, "Lightning Bolt") == 1);
    CHECK(CountP8(t.players[0].graveyard, "Lightning Bolt") == 2);
    CHECK(t.players[0].library.size() == 1);
}

TEST_CASE("P8 Intuition: a short library reveals what is there; an empty one still shuffles; a stale package is completed")
{
    GameState s = BaseP8();
    LibP8(s, { "Lightning Bolt", "Island" });
    oppchoice::ResolveOppChoiceSpell(s, 0, DefP8("Intuition"),
                                     revpkg::EncodePackage(0, { "Island", "Lightning Bolt" }));
    CHECK(NamesP8(s.players[0].hand) == std::vector<std::string>{ "Island" });
    CHECK(NamesP8(s.players[0].graveyard) == std::vector<std::string>{ "Lightning Bolt" });
    CHECK(s.players[0].library.empty());

    GameState e = BaseP8();
    const std::uint64_t sc0 = e.search_count;
    oppchoice::ResolveOppChoiceSpell(e, 0, DefP8("Intuition"), revpkg::EncodePackage(0, {}));
    CHECK(e.players[0].hand.empty());
    CHECK(e.search_count == sc0 + 1);

    // A package naming a card that has since left: "three cards" must still find three (CR 701.19b).
    GameState t = BaseP8();
    LibP8(t, { "Island", "Forest", "Mountain", "Swamp" });
    oppchoice::ResolveOppChoiceSpell(t, 0, DefP8("Intuition"),
                                     revpkg::EncodePackage(0, { "Lightning Bolt", "Lightning Bolt", "Island" }));
    CHECK(t.players[0].hand.size() + t.players[0].graveyard.size() == 3);
    CHECK(t.players[0].library.size() == 1);
}

TEST_CASE("P8 Gifts Ungiven: the opponent (W0) bins the two cards worth most; two or fewer revealed all go to the graveyard")
{
    GameState s = BaseP8();
    LibP8(s, { "Island", "Lightning Bolt", "Forest", "Chain Lightning", "Mountain" });
    oppchoice::ResolveOppChoiceSpell(s, 0, DefP8("Gifts Ungiven"),
        revpkg::EncodePackage(0, { "Chain Lightning", "Forest", "Island", "Lightning Bolt" }));
    CHECK(NamesP8(s.players[0].hand) == std::vector<std::string>{ "Forest", "Island" });
    CHECK(NamesP8(s.players[0].graveyard) == std::vector<std::string>{ "Chain Lightning", "Lightning Bolt" });
    CHECK(s.players[0].library.size() == 1);

    GameState t = BaseP8();
    LibP8(t, { "Island", "Lightning Bolt", "Forest" });
    oppchoice::ResolveOppChoiceSpell(t, 0, DefP8("Gifts Ungiven"),
                                     revpkg::EncodePackage(0, { "Island", "Lightning Bolt" }));
    CHECK(t.players[0].hand.empty());
    CHECK(NamesP8(t.players[0].graveyard) == std::vector<std::string>{ "Island", "Lightning Bolt" });

    // Different names: a duplicated name in a (human) package is dropped, never revealed twice.
    GameState u = BaseP8();
    LibP8(u, { "Island", "Island", "Lightning Bolt" });
    oppchoice::ResolveOppChoiceSpell(u, 0, DefP8("Gifts Ungiven"),
                                     revpkg::EncodePackage(0, { "Island", "Island", "Lightning Bolt" }));
    CHECK(u.players[0].graveyard.size() == 2);   // two revealed (Island, Bolt): both to the graveyard
    CHECK(u.players[0].library.size() == 1);
}

TEST_CASE("P8 Fact or Fiction: W0 min-max split; our pile pin picks pile 0 / pile 1; not a draw; a short library")
{
    auto run = [](int pin) -> GameState
    {
        GameState s = BaseP8();
        LibP8(s, { "Lightning Bolt", "Island", "Chain Lightning", "Forest", "Mountain", "Swamp" });
        EffectHandler::Resolve(s, EntryP8("Fact or Fiction", oppchoice::EncodePilePin(pin)), DefP8("Fact or Fiction"));
        return s;
    };
    const GameState a = run(0), b = run(1);
    // Values 4, 2, 4, 2, 2 (total 14, all even): the best split for the opponent leaves max 8.
    CHECK(HandValueP8(a.players[0].hand) == 8);
    CHECK(HandValueP8(b.players[0].hand) == 6);
    CHECK(a.players[0].hand.size() + a.players[0].graveyard.size() == 6);   // 5 revealed + the spell
    CHECK(a.players[0].library.size() == 1);
    CHECK(a.players[0].cards_drawn_this_turn == 0);
    CHECK_FALSE(a.player_lost_on_draw);
    // The two pins are complementary.
    std::vector<std::string> both = NamesP8(a.players[0].hand);
    for (const std::string& n : NamesP8(b.players[0].hand)) { both.push_back(n); }
    std::sort(both.begin(), both.end());
    CHECK(both == std::vector<std::string>{ "Chain Lightning", "Forest", "Island", "Lightning Bolt", "Mountain" });

    GameState c = BaseP8();
    LibP8(c, { "Lightning Bolt", "Island", "Forest" });
    EffectHandler::Resolve(c, EntryP8("Fact or Fiction", oppchoice::EncodePilePin(0)), DefP8("Fact or Fiction"));
    CHECK(c.players[0].library.empty());
    CHECK_FALSE(c.player_lost_on_draw);
    CHECK(c.players[0].hand.size() + c.players[0].graveyard.size() == 4);
}

TEST_CASE("P8 the opponent policy is ONE function: the evaluator pointer and the R8 real-pick hook swap it")
{
    GameState s = BaseP8();
    std::vector<Card> rev = { CardP8("Island", 1), CardP8("Lightning Bolt", 2), CardP8("Forest", 3) };
    oppchoice::Query q;
    q.state    = &s;
    q.caster   = 0;
    q.revealed = &rev;
    q.options  = oppchoice::ChooseKOptions(3, 1, /*chosen_to_graveyard=*/false);
    REQUIRE(q.options.size() == 3);
    CHECK(oppchoice::OpponentChooses(q) == 0);   // Island (2) ties Forest (2): the lowest option
    // An evaluator that loves lands: the opponent now gives the Bolt.
    oppchoice::g_outcome_value_fn = [](const GameState&, int, const std::vector<Card>& r, std::uint32_t m) -> long long
    {
        long long v = 0;
        for (std::size_t i = 0; i < r.size(); ++i)
        { if ((m >> i) & 1u) { v += DefP8(r[i].m_name.str()).card.IsLand() ? 10 : 1; } }
        return v;
    };
    CHECK(oppchoice::OpponentChooses(q) == 1);
    oppchoice::g_outcome_value_fn = nullptr;
    // The real-pick hook answers for the REAL state only; a copy keeps the prediction.
    oppchoice::t_real_pick       = [](void*, const oppchoice::Query&) -> int { return 2; };
    oppchoice::t_real_pick_state = &s;
    CHECK(oppchoice::OpponentChooses(q) == 2);
    GameState copy = s;
    q.state = &copy;
    CHECK(oppchoice::OpponentChooses(q) == 0);
    oppchoice::t_real_pick       = nullptr;
    oppchoice::t_real_pick_state = nullptr;
    // Fact or Fiction's separator options: 2^(n-1) unordered splits, the top card always in pile A.
    CHECK(oppchoice::SeparationOptions(5).size() == 16);
    CHECK(oppchoice::SeparationOptions(1).size() == 1);
}

TEST_CASE("P8 emission: packages ride tutor_target in waves; Fact or Fiction fans both piles")
{
    GameState s = BaseP8();
    for (int k = 0; k < 4; ++k) { PutP8(s, "Island", 10 + k); }
    s.players[0].hand.push_back(CardP8("Intuition", 1));
    s.players[0].hand.push_back(CardP8("Gifts Ungiven", 2));
    s.players[0].hand.push_back(CardP8("Fact or Fiction", 3));
    LibP8(s, { "Forest", "Island", "Lightning Bolt", "Chain Lightning", "Mountain", "Swamp" });
    std::set<std::string> in_enc, gu_enc, ff_enc;
    std::vector<int> gu_per_size(6, 0);
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    {
        const std::string nm = a.card_name.str(), enc = a.tutor_target.str();
        if (nm == "Intuition")
        {
            REQUIRE(revpkg::IsPackage(enc));
            CHECK(revpkg::PackageWave(enc) == 0);
            CHECK(revpkg::DecodePackage(enc).size() == 3);
            CHECK(in_enc.insert(enc).second);
        }
        else if (nm == "Gifts Ungiven")
        {
            REQUIRE(revpkg::IsPackage(enc));
            CHECK(revpkg::PackageWave(enc) == 0);
            const std::vector<std::string> names = revpkg::DecodePackage(enc);
            CHECK(std::set<std::string>(names.begin(), names.end()).size() == names.size());   // different names
            CHECK(gu_enc.insert(enc).second);
            ++gu_per_size[names.size()];
        }
        else if (nm == "Fact or Fiction")
        {
            CHECK(oppchoice::IsPilePin(enc));
            ff_enc.insert(enc);
        }
    }
    CHECK(in_enc.size() == static_cast<std::size_t>(revpkg::kWave0PerX));
    CHECK(gu_per_size[0] == 0);   // the empty package is wave 1
    for (int sz = 1; sz <= 4; ++sz) { CHECK(gu_per_size[static_cast<std::size_t>(sz)] == revpkg::kWave0PerX); }
    CHECK(ff_enc == std::set<std::string>{ oppchoice::EncodePilePin(0), oppchoice::EncodePilePin(1) });
    // The walk itself is complete: every size-3 multiset over the caps, exactly once.
    const std::vector<int> caps = { 1, 2, 1 };
    long long n = 0;
    revpkg::ForEachPackage(caps, 3, 3, 1LL << 40, [&](int, long long, const std::vector<int>&) { ++n; });
    CHECK(n == revpkg::CountMultisets(caps, 3));
}

TEST_CASE("P8 lockstep: the rollout's plan apply and the executor's resolution agree on every pin")
{
    GameState s = BaseP8();
    for (int k = 0; k < 4; ++k) { PutP8(s, "Island", 10 + k); }
    s.players[0].hand.push_back(CardP8("Intuition", 1));
    s.players[0].hand.push_back(CardP8("Fact or Fiction", 2));
    LibP8(s, { "Forest", "Island", "Lightning Bolt", "Chain Lightning", "Mountain", "Swamp", "Lightning Bolt" });
    int checked = 0;
    for (TurnSolver::Plan p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        const Action* cast = nullptr;
        int casts = 0;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            ++casts;
            cast = &a;
        }
        if (casts != 1 || cast == nullptr) { continue; }
        const std::string card = cast->card_name.str(), pin = cast->tutor_target.str();
        if (card != "Intuition" && card != "Fact or Fiction") { continue; }
        // The rollout applies the plan and RECORDS its breakpoint continuations: the found cards enter the hand
        // mid-main, so the hand-entry breakpoint (site 10) re-solves the rest of the main (a found land is the
        // turn's drop, a found Chain Lightning is cast off it). The executor is handed that recorded plan -- the
        // committed-line contract -- and runs the REAL turn (cast, stack, EffectHandler resolution, its own
        // end-of-main re-solve). Both worlds must land on the same board.
        GameState roll = s;
        TurnSolver::ApplyPlanWithRecordsForTest(roll, p, /*is_pre_combat=*/true);
        GameState exec = s;
        {
            AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
            MtgTestSeam::CommitPhasePlan(eng, p, /*is_pre_combat=*/true);
            eng.TakeTurn(exec, true, ResolveAllP8);
        }
        auto join = [](const std::vector<std::string>& v)
        {
            std::string out;
            for (const std::string& x : v) { out += (out.empty() ? "" : ", ") + x; }
            return "[" + out + "]";
        };
        std::string plan_kinds, bp_names;
        for (const Action& a : p.actions) { plan_kinds += std::to_string(static_cast<int>(a.kind)) + " "; }
        for (const Action& a : p.breakpoint_actions) { bp_names += a.card_name.str() + " "; }
        INFO("card=", card, " pin=", pin, " plan action kinds=", plan_kinds, " recorded continuation=", bp_names);
        INFO("roll hand=", join(NamesP8(roll.players[0].hand)), " exec hand=", join(NamesP8(exec.players[0].hand)));
        INFO("roll gy=", join(NamesP8(roll.players[0].graveyard)), " exec gy=", join(NamesP8(exec.players[0].graveyard)));
        INFO("roll bf=", join(BfNamesP8(roll)), " exec bf=", join(BfNamesP8(exec)));
        CHECK(NamesP8(roll.players[0].hand) == NamesP8(exec.players[0].hand));
        CHECK(NamesP8(roll.players[0].graveyard) == NamesP8(exec.players[0].graveyard));
        CHECK(roll.players[0].library.size() == exec.players[0].library.size());
        CHECK(BfNamesP8(roll) == BfNamesP8(exec));
        // The resolution itself took the cast card off the hand and put it (an instant) into the graveyard.
        CHECK(CountP8(exec.players[0].hand, card) == 0);
        CHECK(CountP8(exec.players[0].graveyard, card) == 1);
        ++checked;
    }
    CHECK(checked >= 2 + revpkg::kWave0PerX - 1);   // both piles and (nearly) every wave-0 package, alone
}

TEST_CASE("P8 completeness: a package only wave 1 admits is found by the search (the shared Revelation wave phase)")
{
    // Opponent at 3; four lands (Intuition + Bolt). Every non-Bolt name sorts before "Lightning Bolt", so under W0's
    // all-equal nonland values the opponent's tie gives the alphabetically first card: only {Bolt, Bolt, Bolt} hands
    // us the Bolt. Its rank-lex ordinal is 7 (the three big creatures rank first): wave 1.
    GameState s = BaseP8();
    s.players[1].life = 3;
    PutP8(s, "Island", 10);   // one Island + three Mountains: every payment of {2}{U} leaves a Mountain for the Bolt
    for (int k = 0; k < 3; ++k) { PutP8(s, "Mountain", 20 + k); }
    s.players[0].hand.push_back(CardP8("Intuition", 1));
    LibP8(s, { "Emrakul, the Aeons Torn", "Craterhoof Behemoth", "Inferno Titan",
               "Lightning Bolt", "Lightning Bolt", "Lightning Bolt" });
    bool bolt_in_wave0 = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.card_name.str() != "Intuition") { continue; }
        const std::vector<std::string> nm = revpkg::DecodePackage(a.tutor_target.str());
        bolt_in_wave0 |= (nm == std::vector<std::string>{ "Lightning Bolt", "Lightning Bolt", "Lightning Bolt" });
    }
    CHECK_FALSE(bolt_in_wave0);
    TurnSolver::ResetRevelationWaveCountersForTest();
    const TurnSolver::SearchLine line = TurnSolver::FullSearchLine(s, 1, 8, /*second_main=*/false, nullptr, nullptr);
    CHECK(line.win_turn == s.turn_number);
    CHECK(TurnSolver::RevelationWavePackagesForTest() > 0);
}
