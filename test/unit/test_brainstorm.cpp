// Brainstorm (NivMizzetCombo onboarding, 2026-10-17):
//   "Draw three cards, then put two cards from your hand on top of your library in any order."
//
// draw_spell draw 3 + put_back_from_hand 2, resolved by the shared ResolvePutBackFromHand inside the
// spell's resolution in both worlds. The put-back is SEARCHED (Plan::putback_choice, an ordinal into
// PutBackCandidates: every distinct ordered selection of hand classes, provider-ordered, identity-folded
// only). These pin:
//   1. the resolution: three drawn, two put back with element 0 on TOP, Brainstorm to the graveyard;
//   2. executor / rollout LOCKSTEP for every fanned variant (same hand, same library);
//   3. the enumeration: the variants reach EVERY distinct ordered pair of hand classes exactly once
//      (identical copies folded -- two Islands are one class), nothing else, nothing missing;
//   4. the fan width is an upper bound when the plan draws first (a Preordain ahead of it);
//   5. human play: the dig chooser is asked top-first, and -1 takes the default.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HandEntry.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/HeuristicArm.h"
#include "ai/SearchBudget.h"
#include "mtg_test_seam.h"

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr const char* kBs = "Brainstorm";

void EnsureCardsBs()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefBs(const std::string& name)
{
    EnsureCardsBs();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardBs(const std::string& name, int number)
{
    Card c = DefBs(name).card;
    c.m_number = number;
    return c;
}

void PutBs(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = DefBs(name).card;
    p.card.m_number    = number;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
}

// One untapped Island (exactly Brainstorm's {U}), the land drop already used, so nothing drawn can be
// played or cast afterwards -- the hand/library after the apply is the put-back's alone.
GameState BoardBs(const std::vector<std::string>& hand_rest, const std::vector<std::string>& library)
{
    EnsureCardsBs();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.game_seed           = 5151;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    PutBs(s, "Island", 1);
    s.players[0].hand.push_back(CardBs(kBs, 20));
    int h = 21;
    for (const std::string& n : hand_rest) { s.players[0].hand.push_back(CardBs(n, h++)); }
    int l = 100;
    for (const std::string& n : library) { s.players[0].library.push_back(CardBs(n, l++)); }
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(CardBs("Ponder", 200 + k)); }
    return s;
}

void ResolveStackBs(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

GameState RunExecutorBs(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, ResolveStackBs);
    return exec;
}

bool IsSoleBs(const TurnSolver::Plan& p)
{
    return p.actions.size() == 1 && p.actions[0].kind == Action::Kind::CastFromHand
        && p.actions[0].card_name == kBs && p.land_to_play.empty();
}

std::vector<std::string> HandNames(const GameState& s)
{
    std::vector<std::string> v;
    for (const Card& c : s.players[0].hand) { v.push_back(c.m_name.str()); }
    std::sort(v.begin(), v.end());
    return v;
}
std::vector<int> HandNums(const GameState& s)
{
    std::vector<int> v;
    for (const Card& c : s.players[0].hand) { v.push_back(c.m_number); }
    std::sort(v.begin(), v.end());
    return v;
}
std::vector<int> LibNums(const GameState& s)
{
    std::vector<int> v;
    for (std::size_t i = 0; i < s.players[0].library.size(); ++i) { v.push_back(s.players[0].library[i].m_number); }
    return v;
}
// The put-back's observable outcome, by CLASS (name): (top, second) + the hand multiset.
std::string OutcomeBs(const GameState& s)
{
    std::string o = s.players[0].library[0].m_name.str() + " / " + s.players[0].library[1].m_name.str() + " | ";
    for (const std::string& n : HandNames(s)) { o += n + ","; }
    return o;
}
bool InGyBs(const GameState& s, const std::string& name)
{
    for (const Card& c : s.players[0].graveyard) { if (c.m_name.str() == name) { return true; } }
    return false;
}

}   // namespace

TEST_CASE("Brainstorm: the card data -- {U} instant, draw 3, put back 2")
{
    const CardDefinition& d = DefBs(kBs);
    CHECK(d.card.HasType(CardType::Instant));
    CHECK(d.card.m_mana_cost.ManaValue() == 1);
    CHECK(d.card.m_mana_cost.blue == 1);
    CHECK(d.tmpl == CardTemplate::DrawSpell);
    CHECK(d.params.draw == 3);
    CHECK(d.params.put_back_from_hand == 2);
}

TEST_CASE("Brainstorm: resolution draws three, then puts two back with element 0 on top (shared resolver)")
{
    GameState s = BoardBs({ "Lightning Bolt", "Goblin Guide" }, { "Birds of Paradise", "Sol Ring", "Llanowar Elves" });
    // Resolve through the EXECUTOR's stack path with a pinned candidate.
    const CardDefinition& d = DefBs(kBs);
    s.players[0].hand.erase(s.players[0].hand.begin());   // Brainstorm is on the stack now
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = CardBs(kBs, 20);
    e.controller_index = 0;
    GameState pinned = s;
    {
        // What candidate 3 is at resolution: compute on a copy that has drawn the three.
        GameState probe = s;
        DrawIntoHand(probe, 0, 3, HandEntryReason::Draw);
        const std::vector<std::vector<int>> cands = PutBackCandidates(probe, 0, 2);
        REQUIRE(cands.size() == 20u);   // 5 distinct cards -> 5 * 4 ordered pairs
        const int top_num = probe.players[0].hand[static_cast<std::size_t>(cands[3][0])].m_number;
        const int sec_num = probe.players[0].hand[static_cast<std::size_t>(cands[3][1])].m_number;
        ScriptedPutBack pin(3);
        EffectHandler::Resolve(pinned, e, d);
        CHECK(g_scripted_putback_choice == -1);              // consumed
        CHECK(pinned.players[0].library[0].m_number == top_num);
        CHECK(pinned.players[0].library[1].m_number == sec_num);
    }
    CHECK(pinned.players[0].hand.size() == 3u);              // 2 + 3 - 2
    CHECK(pinned.players[0].cards_drawn_this_turn == 3);
    CHECK(pinned.players[0].library.size() == s.players[0].library.size() - 1);   // net: -3 +2
    CHECK(InGyBs(pinned, kBs));
    // Unpinned = candidate 0, the provider's default.
    GameState def = s;
    EffectHandler::Resolve(def, e, d);
    GameState probe = s;
    DrawIntoHand(probe, 0, 3, HandEntryReason::Draw);
    const std::vector<std::vector<int>> cands = PutBackCandidates(probe, 0, 2);
    CHECK(def.players[0].library[0].m_number == probe.players[0].hand[static_cast<std::size_t>(cands[0][0])].m_number);
    CHECK(def.players[0].library[1].m_number == probe.players[0].hand[static_cast<std::size_t>(cands[0][1])].m_number);
}

TEST_CASE("Brainstorm: every distinct ordered pair of hand classes is reached exactly once, executor == rollout")
{
    // Hand after the draw: Island x2, Lightning Bolt x2, Birds, Sol Ring -> 4 classes, two of them
    // doubled: 4*3 ordered pairs of distinct classes + 2 same-class pairs = 14 distinct put-backs.
    GameState s = BoardBs({ "Island", "Island", "Lightning Bolt" }, { "Lightning Bolt", "Birds of Paradise", "Sol Ring" });
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::vector<const TurnSolver::Plan*> bs;
    for (const TurnSolver::Plan& p : plans) { if (IsSoleBs(p)) { bs.push_back(&p); } }
    REQUIRE_FALSE(bs.empty());
    std::set<int> choices;
    for (const TurnSolver::Plan* p : bs) { choices.insert(p->putback_choice); }
    CHECK(choices.count(-1) == 1);                            // the base plan (candidate 0)
    // The fan is an upper bound: at least the 13 non-default candidates, ranks 1..W-1 each once.
    CHECK(choices.size() == bs.size());
    CHECK(bs.size() >= 14u);
    std::map<std::string, int> outcomes;
    for (const TurnSolver::Plan* p : bs)
    {
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, *p, true);
        GameState exec = RunExecutorBs(s, *p);
        INFO("putback_choice=" << p->putback_choice);
        CHECK(HandNums(roll) == HandNums(exec));
        CHECK(LibNums(roll) == LibNums(exec));
        CHECK(roll.players[0].hand.size() == 4u);             // 4 + 3 - 1 (Brainstorm) - 2
        CHECK(InGyBs(roll, kBs));
        ++outcomes[OutcomeBs(roll)];
    }
    CHECK(outcomes.size() == 14u);                            // every distinct put-back, no more
    // Clamped (too-wide) ranks repeat the LAST candidate; nothing else repeats.
    int repeated = 0;
    for (const auto& [o, n] : outcomes) { if (n > 1) { ++repeated; } }
    CHECK(repeated <= 1);
    // And the same multiset counter the fan uses agrees with the resolution's list.
    GameState probe = s;
    probe.players[0].hand.erase(probe.players[0].hand.begin());
    DrawIntoHand(probe, 0, 3, HandEntryReason::Draw);
    CHECK(PutBackCandidates(probe, 0, 2).size() == 14u);
    CHECK(PutBackCandidateCount(probe, probe.players[0].hand, 2) == 14);
}

TEST_CASE("Brainstorm: a cantrip earlier in the same plan still leaves every candidate reachable")
{
    // Preordain (scry 2, draw 1) ahead of Brainstorm draws/looks first; the fan must still cover the
    // resolution's candidates. Two Islands: one for each {U}.
    GameState s = BoardBs({ "Preordain", "Goblin Guide" },
                          { "Lightning Bolt", "Birds of Paradise", "Sol Ring", "Llanowar Elves", "Izzet Signet" });
    PutBs(s, "Island", 2);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    int max_choice = -1;
    const TurnSolver::Plan* base = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        if (!p.land_to_play.empty() || p.actions.size() != 2) { continue; }
        bool has_bs = false, has_pre = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            has_bs  |= a.card_name == kBs;
            has_pre |= a.card_name == "Preordain";
        }
        if (!has_bs || !has_pre || p.scry_choice >= 0 || p.ponder_choice >= 0) { continue; }
        if (p.putback_choice < 0 && base == nullptr) { base = &p; }
        max_choice = std::max(max_choice, p.putback_choice);
    }
    REQUIRE(base != nullptr);
    // What the resolution actually offers on this plan: apply the base and count at the put-back.
    // Re-derive by hand: Preordain draws one card, Brainstorm three -> hand at the put-back has
    // Goblin Guide + 4 drawn cards (whatever Preordain's scry left on top): at most 5 distinct -> 20.
    CHECK(max_choice + 1 >= 20);
}

TEST_CASE("Brainstorm: human play asks the dig chooser top-first; -1 takes the default")
{
    GameState s = BoardBs({ "Lightning Bolt", "Goblin Guide" }, { "Birds of Paradise", "Sol Ring", "Llanowar Elves" });
    s.players[0].hand.erase(s.players[0].hand.begin());
    DrawIntoHand(s, 0, 3, HandEntryReason::Draw);
    // Hand now: Bolt#21, Guide#22, Birds#100, Sol Ring#101, Llanowar#102.
    std::vector<std::string> asked;
    int call = 0;
    DigChooser chooser = [&](const GameState&, int, const std::string& source, const std::vector<Card>& examined,
                             const std::vector<int>& legal, int heuristic) -> int
    {
        asked.push_back(source);
        CHECK(legal.size() == examined.size());
        CHECK(heuristic >= 0);
        if (call++ == 0)
        {
            for (std::size_t i = 0; i < examined.size(); ++i) { if (examined[i].m_number == 101) { return static_cast<int>(i); } }
            return -1;
        }
        // Sol Ring is already chosen, so it is not offered again.
        for (const Card& c : examined) { CHECK(c.m_number != 101); }
        for (std::size_t i = 0; i < examined.size(); ++i) { if (examined[i].m_number == 22) { return static_cast<int>(i); } }
        return -1;
    };
    g_play_dig_chooser = &chooser;
    ResolvePutBackFromHand(s, 0, 2, kBs);
    g_play_dig_chooser = nullptr;
    REQUIRE(asked.size() == 2u);
    CHECK(asked[0] == "Brainstorm (put back: top)");
    CHECK(asked[1] == "Brainstorm (put back: second)");
    CHECK(s.players[0].library[0].m_number == 101);   // Sol Ring on top
    CHECK(s.players[0].library[1].m_number == 22);    // Goblin Guide beneath it
    CHECK(s.players[0].hand.size() == 3u);

    // -1 on both asks = the default candidate.
    GameState t = BoardBs({ "Lightning Bolt", "Goblin Guide" }, { "Birds of Paradise", "Sol Ring", "Llanowar Elves" });
    t.players[0].hand.erase(t.players[0].hand.begin());
    DrawIntoHand(t, 0, 3, HandEntryReason::Draw);
    GameState u = t;
    DigChooser decline = [](const GameState&, int, const std::string&, const std::vector<Card>&,
                            const std::vector<int>&, int) -> int { return -1; };
    g_play_dig_chooser = &decline;
    ResolvePutBackFromHand(t, 0, 2, kBs);
    g_play_dig_chooser = nullptr;
    ResolvePutBackFromHand(u, 0, 2, kBs);   // no chooser: the default
    CHECK(LibNums(t) == LibNums(u));
    CHECK(HandNums(t) == HandNums(u));
}

TEST_CASE("Brainstorm: fewer than two eligible hand cards puts back what there is")
{
    GameState s = BoardBs({}, {});
    s.players[0].hand.erase(s.players[0].hand.begin());
    s.players[0].library = Library{};
    s.players[0].library.push_back(CardBs("Sol Ring", 100));
    DrawIntoHand(s, 0, 3, HandEntryReason::Draw);    // only one card to draw
    REQUIRE(s.players[0].hand.size() == 1u);
    CHECK(PutBackCandidates(s, 0, 2).size() == 1u);
    ResolvePutBackFromHand(s, 0, 2, kBs);
    CHECK(s.players[0].hand.empty());
    REQUIRE(s.players[0].library.size() == 1u);
    CHECK(s.players[0].library[0].m_number == 100);
}

// THE FAST PATH IS THE REFERENCE, rank for rank. ResolvePutBackFromHand and the fan's width read the
// put-back list through PutBackPickAt / PutBackClassCounter, which never build it. This pins them to
// the materialised PutBackCandidates over random hands -- duplicates, staged/impulse cards (ineligible),
// a live m1_hand snapshot splitting a class, n = 1 and 2 -- and fails if a single rank, member or count
// differs (e.g. a closed-form order that merged or swapped two candidates).
TEST_CASE("Brainstorm: PutBackPickAt == PutBackCandidates rank for rank (random hands)")
{
    EnsureCardsBs();
    const std::vector<std::string> pool = {
        "Island", "Island", "Island", "Lightning Bolt", "Lightning Bolt", "Birds of Paradise", "Sol Ring",
        "Llanowar Elves", "Izzet Signet", "Ponder", "Ponder", "Preordain", "Goblin Guide", "Brainstorm" };
    std::uint64_t rng = 0x5eed1234abcdull;
    auto next = [&rng](int mod) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return static_cast<int>(rng % static_cast<std::uint64_t>(mod)); };
    int checked = 0;
    for (int trial = 0; trial < 400; ++trial)
    {
        GameState s = BoardBs({}, {});
        s.players[0].hand.clear();
        const int hn = next(12);   // 0..11 cards
        for (int i = 0; i < hn; ++i)
        {
            Card c = CardBs(pool[static_cast<std::size_t>(next(static_cast<int>(pool.size())))], 300 + i);
            const int odd = next(10);
            if (odd == 0) { c.m_is_staged = true; }
            else if (odd == 1) { c.m_impulse_no_land = true; }
            s.players[0].hand.push_back(c);
        }
        if (next(3) == 0)   // a live m1_hand snapshot naming some of the hand by number
        {
            s.m1_hand_turn = s.turn_number;
            s.m1_hand_n = 0;
            for (int i = 0; i < hn && s.m1_hand_n < 4; ++i) { if (next(2) == 0) { s.m1_hand[s.m1_hand_n++] = 300 + i; } }
        }
        for (int n = 1; n <= 2; ++n)
        {
            const std::vector<std::vector<int>> ref = PutBackCandidates(s, 0, n);
            const PutBackPick first = PutBackPickAt(s, 0, n, 0);
            INFO("trial=" << trial << " n=" << n << " hand=" << hn);
            REQUIRE(first.count == static_cast<int>(ref.size()));
            CHECK(PutBackCandidateCount(s, s.players[0].hand, n) == static_cast<int>(ref.size()));
            if (ref.empty()) { CHECK(first.take == 0); continue; }
            for (int k = 0; k < static_cast<int>(ref.size()) + 3; ++k)   // past the end: clamps like the resolver
            {
                const PutBackPick p = PutBackPickAt(s, 0, n, k);
                const std::vector<int>& want = ref[static_cast<std::size_t>(std::min(k, static_cast<int>(ref.size()) - 1))];
                REQUIRE(p.take == static_cast<int>(want.size()));
                for (int j = 0; j < p.take; ++j) { CHECK(p.idx[j] == want[static_cast<std::size_t>(j)]); }
                ++checked;
            }
            // ...and the resolver itself, pinned at a few ranks, moves exactly the reference's cards.
            {
                for (int k : { 0, static_cast<int>(ref.size()) / 2, static_cast<int>(ref.size()) - 1 })
                {
                    GameState t = s;
                    const std::vector<int>& want = ref[static_cast<std::size_t>(k)];
                    // By CLASS: the resolver puts back the LAST copy of each named class (see the next case).
                    std::vector<std::uint64_t> keys;
                    for (int hi : want) { keys.push_back(PutBackClassKey(t, t.players[0].hand[static_cast<std::size_t>(hi)])); }
                    { ScriptedPutBack pin(k); ResolvePutBackFromHand(t, 0, n, kBs); }
                    CHECK(g_putback_resolved_w == static_cast<int>(ref.size()));
                    CHECK(g_putback_resolved_i == k);
                    for (std::size_t j = 0; j < keys.size(); ++j) { CHECK(PutBackClassKey(t, t.players[0].library[j]) == keys[j]); }
                    // ...and no copy left in hand comes AFTER a put-back copy of its class (last copies go).
                    for (std::size_t j = 0; j < keys.size(); ++j)
                    {
                        bool later_left = false;
                        const int num = t.players[0].library[j].m_number;
                        int pos = -1;
                        for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i) { if (s.players[0].hand[static_cast<std::size_t>(i)].m_number == num) { pos = i; } }
                        for (const Card& c : t.players[0].hand)
                        {
                            if (!PutBackEligible(c) || PutBackClassKey(t, c) != keys[j]) { continue; }
                            int cpos = -1;
                            for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i) { if (s.players[0].hand[static_cast<std::size_t>(i)].m_number == c.m_number) { cpos = i; } }
                            if (cpos > pos) { later_left = true; }
                        }
                        CHECK_FALSE(later_left);
                    }
                    CHECK(t.players[0].hand.size() == s.players[0].hand.size() - want.size());
                }
            }
        }
    }
    CHECK(checked > 2000);
}

TEST_CASE("Brainstorm: default put-back keeps planned copies and leaves searched pins alone")
{
    GameState pre = BoardBs({"Ponder", "Seething Song", "Island", "Keldon Halberdier"}, {"Island"});
    TurnSolver::Plan default_plan;
    Action brainstorm;
    brainstorm.kind = Action::Kind::CastFromHand;
    brainstorm.card_name = "Brainstorm";
    brainstorm.hand_index = 0;
    default_plan.actions.push_back(brainstorm);
    Action ponder;
    ponder.kind = Action::Kind::CastFromHand;
    ponder.card_name = "Ponder";
    ponder.hand_index = 1;
    default_plan.actions.push_back(ponder);
    if (PlanPutBackKeepOn())
    {
        static WorldfireProvider provider;
        pre.m_provider = &provider;
        CHECK(TurnSolver::PutBackKeepNumbers(pre, default_plan) == std::vector<int>{20, 21});
        default_plan.putback_group = 7;
        CHECK(TurnSolver::PutBackKeepNumbers(pre, default_plan).empty());
        default_plan.putback_group = 0;
        default_plan.putback_choice = 1;
        CHECK(TurnSolver::PutBackKeepNumbers(pre, default_plan).empty());
        pre.m_provider = nullptr;
    }
    GameState s = pre;
    s.players[0].hand.erase(s.players[0].hand.begin());
    const auto candidates = PutBackCandidates(s, 0, 2);
    REQUIRE(candidates.size() > 2u);
    const int keep = s.players[0].hand[static_cast<std::size_t>(candidates[0][0])].m_number;
    const std::vector<int> outer{keep};
    PlanPutBackKeepScope scope(outer);
    CHECK(g_plan_putback_keep == &outer);
    {
        const std::vector<int> inner{9999};
        PlanPutBackKeepScope nested(inner);
        CHECK(g_plan_putback_keep == &inner);
    }
    CHECK(g_plan_putback_keep == &outer);
    if (!PlanPutBackKeepOn()) { return; }

    std::vector<std::pair<int, int>> expected;
    for (const auto& c : candidates)
    { expected.emplace_back(s.players[0].hand[static_cast<std::size_t>(c[0])].m_number,
                            s.players[0].hand[static_cast<std::size_t>(c[1])].m_number); }
    for (int k = 0; k < static_cast<int>(candidates.size()); ++k)
    {
        GameState t = s;
        { ScriptedPutBack pin(k == 0 ? -1 : k); ResolvePutBackFromHand(t, 0, 2, kBs); }
        const auto pair = std::make_pair(t.players[0].library[0].m_number, t.players[0].library[1].m_number);
        if (k == 0) { CHECK(pair.first != keep); CHECK(pair.second != keep); }
        else { CHECK(pair == expected[static_cast<std::size_t>(k)]); }
    }

    GameState dup = BoardBs({"Ponder", "Ponder", "Island", "Seething Song"}, {"Island"});
    dup.players[0].hand.erase(dup.players[0].hand.begin());
    const std::vector<int> first_copy{dup.players[0].hand[0].m_number};
    PlanPutBackKeepScope dup_scope(first_copy);
    bool checked_last_copy = false;
    const PutBackPick width = PutBackPickAt(dup, 0, 2, 0);
    for (int k = 0; k < width.count; ++k)
    {
        const PutBackPick p = PutBackPickAt(dup, 0, 2, k);
        const int a = dup.players[0].hand[static_cast<std::size_t>(p.idx[0])].m_number;
        const int b = dup.players[0].hand[static_cast<std::size_t>(p.idx[1])].m_number;
        if ((a == first_copy[0] && b != dup.players[0].hand[1].m_number)
            || (b == first_copy[0] && a != dup.players[0].hand[1].m_number))
        { CHECK_FALSE(PutBackTouchesPlanKeep(dup, 0, p)); checked_last_copy = true; break; }
    }
    CHECK(checked_last_copy);
}

// THE TWO BUDGET LEVERS ARE INERT AT AN UNLIMITED BUDGET. MTG_PUTBACK_PRICE (extra units per put-back
// variant applied) and MTG_LA_NESTED_BAIL (a nested solve stops at a tripped overrun ceiling) only
// re-price a FINITE budget: with no budget, or an Unlimited() one, neither is read, so the chosen plan
// and the units spent are identical with the levers on or off. At a finite budget the price IS charged.
TEST_CASE("Brainstorm: the put-back price and the nested overrun bail are inert at an unlimited budget")
{
    const GameState s = BoardBs({ "Island", "Lightning Bolt", "Goblin Guide" },
                                { "Birds of Paradise", "Sol Ring", "Llanowar Elves" });
    // A plan's OUTCOME, not its bytes: Plan::putback_group is a per-enumeration sibling id (a running
    // thread-local counter), so two enumerations of one board never agree on it.
    auto outcome = [&](const TurnSolver::Plan& p)
    {
        GameState r = s;
        TurnSolver::ApplyPlan(r, p, true);
        std::string o = "pb=" + std::to_string(p.putback_choice) + " hand=";
        for (int n : HandNums(r)) { o += std::to_string(n) + ","; }
        o += " lib=";
        for (int n : LibNums(r)) { o += std::to_string(n) + ","; }
        return o + " bf=" + std::to_string(r.battlefield.size());
    };
    auto solve = [&](int price, int bail, SearchBudget* b, long long* charged) -> std::string
    {
        const heurarm::Arm saved = heurarm::t_arm;
        heurarm::t_arm[heurarm::PUTBACK_PRICE]  = static_cast<std::int8_t>(price);
        heurarm::t_arm[heurarm::LA_NESTED_BAIL] = static_cast<std::int8_t>(bail);
        const long long c0 = TurnSolver::PutBackPriceCharged();
        TurnSolver::ClearPerGameCaches();   // each solve a fresh game: E3's rollout map would serve the next arm
        const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, true, 2, 8, b, b != nullptr, false, nullptr);
        if (charged != nullptr) { *charged = TurnSolver::PutBackPriceCharged() - c0; }
        heurarm::t_arm = saved;
        return outcome(p);
    };
    long long ch = -1;
    const std::string off = solve(0, 0, nullptr, nullptr);
    CHECK(solve(1, 1, nullptr, &ch) == off);
    CHECK(ch == 0);
    SearchBudget u_on(0), u_off(0);   // 0 = UNLIMITED
    const std::string p_on = solve(1, 1, &u_on, &ch);
    CHECK(ch == 0);
    const std::string p_off = solve(0, 0, &u_off, nullptr);
    CHECK(p_on == p_off);
    CHECK(u_on.Used() == u_off.Used());
    // A finite budget: the variants the root applies are billed the price.
    SearchBudget fin(SearchBudget::FromVirtualMs(1000));
    solve(1, 0, &fin, &ch);
    CHECK(ch > 0);
}

TEST_CASE("Brainstorm: a put-back returns the LAST copy of a class, and an Aura whose host went back is not cast")
{
    // "Brainstorm, cast Tandem Lookout, Curiosity onto that Lookout": Curiosity names the FIRST
    // Lookout copy by number (every cast-by-name takes the first copy). Putting that copy back made
    // the cast take the other one and the target vanish -- the silent [enchant-retarget] fallback
    // (~15k on 20 NivMizzetCombo games). Every variant that puts a Lookout back must now realise the
    // plan as priced, in both worlds.
    // Nothing drawn is castable afterwards (a drawn cantrip would be cast and spend the Lookout's mana).
    GameState s = BoardBs({ "Tandem Lookout", "Tandem Lookout", "Curiosity" }, { "Island", "Niv-Mizzet, Parun", "Island" });
    for (int k = 2; k <= 5; ++k) { PutBs(s, "Island", k); }   // U + 2U + U
    const int first_lookout = 21;
    REQUIRE(s.players[0].hand[1].m_name == "Tandem Lookout");
    REQUIRE(s.players[0].hand[1].m_number == first_lookout);
    // Unsearched plan order (Brainstorm first) is the shape under test; searched play hoists the
    // Lookout and Curiosity over the cantrip (MayPrecedeCantrip's VALUE clause), where no put-back can
    // touch the cast host -- both must realise every plan as priced.
    const bool saved_searched = g_searched_play;
    for (const bool searched : { false, true })
    {
    TurnSolver::SetSearchedPlay(searched);
    INFO("searched=" << searched);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    int checked = 0, lookout_back = 0, both_back = 0;
    for (const TurnSolver::Plan& p : plans)
    {
        bool bs = false, lookout = false, onto_first = false;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            bs |= a.card_name == kBs;
            lookout |= a.card_name == "Tandem Lookout";
            onto_first |= a.card_name == "Curiosity" && a.enchant_target == first_lookout;
        }
        if (!bs || !lookout || !onto_first || !p.land_to_play.empty()) { continue; }
        const long long r0 = g_enchant_retargets.load();
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = RunExecutorBs(s, p);
        INFO("putback_choice=" << p.putback_choice);
        CHECK(HandNums(roll) == HandNums(exec));
        CHECK(LibNums(roll) == LibNums(exec));
        CHECK(g_enchant_retargets.load() == r0);   // never cast onto a fallback host
        int back = 0;
        for (const Card& c : roll.players[0].library) { if (c.m_name == "Tandem Lookout") { ++back; } }
        bool host_on = false, curiosity_in_hand = false;
        for (const Permanent& q : roll.battlefield) { if (q.card.m_number == first_lookout) { host_on = true; } }
        for (const Card& c : roll.players[0].hand) { if (c.m_name == "Curiosity") { curiosity_in_hand = true; } }
        if (back >= 2)
        {
            // Both copies back: no Lookout to cast, so Curiosity has no legal host and is NOT cast
            // (CR 601.2c, AuraSpellCastLegal) -- it stays in hand, its {U} untapped.
            CHECK_FALSE(host_on);
            CHECK(curiosity_in_hand);
            ++both_back;
            continue;
        }
        CHECK(host_on);
        CHECK_FALSE(curiosity_in_hand);
        lookout_back += back;
        ++checked;
    }
    REQUIRE(checked > 0);
    if (!searched)
    {
        CHECK(lookout_back > 0);   // the variants that put ONE Lookout back were among them
        CHECK(both_back > 0);      // ...and the one that puts both back
    }
    }
    TurnSolver::SetSearchedPlay(saved_searched);
}

TEST_CASE("AuraSpellCastLegal: an Aura spell needs its searched host to be a legal target at cast time (CR 601.2c)")
{
    GameState s = BoardBs({ "Tandem Lookout", "Curiosity" }, {});
    const CardDefinition& cur = DefBs("Curiosity");
    const CardDefinition& isl = DefBs("Island");
    // Unset host: legal only when SOME legal host exists (CR 601.2c). The resolution's ranking
    // then picks among them; with the Lookout still in hand there is none.
    CHECK_FALSE(AuraSpellCastLegal(s, 0, cur, 0));
    CHECK_FALSE(AuraSpellCastLegal(s, 0, cur, 21));   // the Lookout is still in hand (never cast / bounced)
    CHECK(AuraSpellCastLegal(s, 0, isl, 21));     // not an Aura: nothing to check
    PutBs(s, "Tandem Lookout", 30);
    CHECK(AuraSpellCastLegal(s, 0, cur, 0));      // unset host with a legal host on the battlefield
    CHECK(AuraSpellCastLegal(s, 0, cur, 30));     // on the battlefield, ours, targetable
    s.battlefield.back().controller_index = 1;
    CHECK_FALSE(AuraSpellCastLegal(s, 0, cur, 30));   // not ours: the plan never names one
}

// THE KNOWN TOP (Library::KnownTopRun / ShuffleUnseen; NivMizzetCombo gi887, 2026-11-03). A Brainstorm put-back
// is public to its player, so the non-clairvoyant reshuffle (MTG_NC_SEARCH, the honest teacher) must keep it
// on top: gi887's T4 Signet + Generator Servant line kills on T5 only because Curiosity was Brainstormed back.
TEST_CASE("Brainstorm: the put-back is the KNOWN TOP; ShuffleUnseen keeps it, a real Shuffle forgets it")
{
    GameState s = BoardBs({ "Lightning Bolt", "Goblin Guide" }, { "Birds of Paradise", "Sol Ring", "Llanowar Elves" });
    CHECK(s.players[0].library.KnownTopRun() == 0);
    const CardDefinition& d = DefBs(kBs);
    s.players[0].hand.erase(s.players[0].hand.begin());
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = CardBs(kBs, 20);
    e.controller_index = 0;
    EffectHandler::Resolve(s, e, d);
    Library& lib = s.players[0].library;
    REQUIRE(lib.KnownTopRun() == 2);
    const int top0 = lib.RawAt(0).m_number, top1 = lib.RawAt(1).m_number;
    const std::size_t n = lib.size();
    // Every sampled future keeps both known cards in place and permutes only the rest.
    std::set<int> third_cards;
    for (uint64_t seed = 1; seed <= 40; ++seed)
    {
        Library l2 = lib;
        CHECK(l2.KnownTopRun() == 2);                    // the copy carries the knowledge
        l2.ShuffleUnseen(seed);
        CHECK(l2.size() == n);
        CHECK(l2.RawAt(0).m_number == top0);
        CHECK(l2.RawAt(1).m_number == top1);
        CHECK(l2.KnownTopRun() == 2);
        third_cards.insert(l2.RawAt(2).m_number);
    }
    CHECK(third_cards.size() > 1u);                      // the unseen rest IS reshuffled
    // A draw consumes the known prefix one card at a time.
    Library l3 = lib;
    (void)l3.DrawTop();
    CHECK(l3.KnownTopRun() == 1);
    (void)l3.DrawTop();
    CHECK(l3.KnownTopRun() == 0);
    // A real shuffle forgets it; with nothing known ShuffleUnseen IS Shuffle.
    Library l4 = lib;
    l4.Shuffle(77);
    CHECK(l4.KnownTopRun() == 0);
    Library l6 = l4;                                     // nothing known
    l4.Shuffle(91);
    l6.ShuffleUnseen(91);
    for (std::size_t i = 0; i < n; ++i) { CHECK(l4.RawAt(i).m_number == l6.RawAt(i).m_number); }
}

TEST_CASE("ShuffleUnseen keeps a known card below an unknown top and a known bottom")
{
    std::vector<Card> cards;
    for (int i = 0; i < 7; ++i) { cards.push_back(CardBs("Ponder", 300 + i)); }
    Library lib;
    lib.assign(cards.begin(), cards.end());
    lib.insert(lib.begin() + 2, CardBs("Island", 400));
    lib.push_back(CardBs("Mountain", 401));
    lib.NoteBottomed();
    REQUIRE(lib.KnownTopRun() == 0);
    REQUIRE(lib.KnownAt(2));
    const int known_middle = lib.RawAt(2).m_number;
    const int known_bottom = lib.RawAt(lib.size() - 1).m_number;
    std::set<int> sampled_top;
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        Library sample = lib;
        sample.ShuffleUnseen(seed);
        CHECK(sample.RawAt(2).m_number == known_middle);
        CHECK(sample.RawAt(sample.size() - 1).m_number == known_bottom);
        sampled_top.insert(sample.RawAt(0).m_number);
    }
    CHECK(sampled_top.size() > 1);
}

// A CONTINUOUSLY REVEALED TOP (Courser of Kruphix, LibraryTopVisible; queue 5c, 2026-11-11). The player sees it
// although he never placed it, so the sampled unseen future (ShuffleUnseenFuture: the NC search, honest labels)
// keeps it on top; without the revealer the top is sampled like any other unknown card.
TEST_CASE("ShuffleUnseenFuture keeps a Courser-revealed top, samples it without Courser")
{
    GameState s = BoardBs({}, {});
    std::vector<Card> cards;
    for (int i = 0; i < 8; ++i) { cards.push_back(CardBs(i % 2 ? "Ponder" : "Island", 500 + i)); }
    s.players[0].library.assign(cards.begin(), cards.end());
    REQUIRE(s.players[0].library.KnownTopRun() == 0);
    const int top = s.players[0].library.RawAt(0).m_number;
    std::set<int> blind_top, seen_top;
    GameState with = s;
    PutBs(with, "Courser of Kruphix", 2);
    REQUIRE(LibraryTopVisible(with));
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        GameState a = s;
        ShuffleUnseenFuture(a, seed);
        blind_top.insert(a.players[0].library.RawAt(0).m_number);
        GameState b = with;
        ShuffleUnseenFuture(b, seed);
        seen_top.insert(b.players[0].library.RawAt(0).m_number);
        CHECK(b.players[0].library.size() == 8u);
    }
    CHECK(blind_top.size() > 1u);
    REQUIRE(seen_top.size() == 1u);
    CHECK(*seen_top.begin() == top);
    CHECK(s.players[0].library.KnownTopRun() == 0);      // the real state's mask is untouched
    CHECK(with.players[0].library.KnownTopRun() == 0);
}
