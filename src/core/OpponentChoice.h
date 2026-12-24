#pragma once
// ---- OPPONENT-CHOICE PACKAGES (control-deck package P8) -------------------------------------------------------------
// One module for the three cards whose resolution hands a choice to the OPPONENT:
//   * Intuition      "Search your library for three cards and reveal them. Target opponent chooses one. Put that card
//                     into your hand and the rest into your graveyard. Then shuffle."
//   * Gifts Ungiven  "Search your library for up to four cards with different names and reveal them. Target opponent
//                     chooses two of those cards. Put the chosen cards into your graveyard and the rest into your hand.
//                     Then shuffle."
//   * Fact or Fiction "Reveal the top five cards of your library. An opponent separates those cards into two piles.
//                     Put one pile into your hand and the other into your graveyard."
//
// WHO DECIDES WHAT.
//   * OUR choices are SEARCHED, as cast-time variants that ride Action::tutor_target (lockstep by construction: the
//     executor's StackEntry and the rollout's apply_one read the same string): the package (revpkg::EncodePackage,
//     emitted in budget waves by TurnSolver CollectActions -- every package findable at an unlimited budget) and Fact
//     or Fiction's pile (EncodePilePin(0 / 1), both fanned; neither pile is dominated: Gearhulk / Snapcaster / a
//     reanimation spell value the graveyard pile).
//   * The OPPONENT's choice is NOT ours, so it is neither a search branch nor a greedy pick of ours: it is an
//     ENVIRONMENT model (the Vexing Devil / Browbeat precedent), decided by ONE function, OpponentChooses. Its
//     policy is a USER-OWNED question (docs/design/control-decks-integration-plan.md section 8, Q12 + the Intuition
//     draft). DEFAULT TAKEN UNTIL THE USER ANSWERS -- W0, ADVERSARIAL: the opponent picks the option worst for us by
//     the evaluator, i.e. min over its options of max over what WE can still do with that option (Fact or Fiction: we
//     then take either pile; Intuition / Gifts: nothing left for us). Ties go to the lowest option index, in an order
//     that is a function of the state alone, so executor, rollout and every copy agree.
//   * THE EVALUATOR (OutcomeValue): the search's leaf cannot be called from a resolution without re-entering the
//     search from inside apply_one (and a budget-dependent or depth-dependent opponent would break executor/rollout
//     lockstep), so the default is a STATIC, public-information evaluator: the summed per-card value of where each
//     revealed card ends (DecisionProvider::OppChoiceCardValue: hand vs graveyard; deck-overridable). Swapping in
//     another evaluator is one pointer (g_outcome_value_fn); swapping the whole policy is one function
//     (OpponentChooses). Never budget-gated: the opponent model must not change with our budget.
//   * THE REAL DUEL OPPONENT (R8, W3) decides on the REAL resolution only, through t_real_pick (null until R8 installs
//     it, the t_real_stut_node shape: consulted only when the state IS t_real_pick_state). Every copy -- our search,
//     the duel window scorers, the rollouts -- uses the prediction policy. A human opponent's prompt is R8 / R9.
//
// Library -> graveyard moves are simultaneous (GyShuffleBatch) and fire the graveyard-entry hooks; hand entries are
// HandEntryReason::Reveal (public-known under duelhook::t_track_public; not a draw: no draw trigger, no deck-out loss).
#include "SpellEffects.h"
#include "HandEntry.h"
#include "RevelationPackages.h"
#include "../ai/DecisionProviders.h"
#include <cstdint>
#include <string>
#include <vector>

namespace oppchoice
{
// ---- the query ------------------------------------------------------------------------------------------------------
// One opponent decision. `options[o]` = what the opponent's option o leaves the caster: each entry a bitmask over
// `revealed` of the cards that go to the caster's HAND (the rest go to the graveyard). Intuition / Gifts: one entry
// per option; Fact or Fiction: two (the caster takes either pile).
struct Query
{
    const GameState*                        state    = nullptr;
    int                                     caster   = 0;
    const CardDefinition*                   source   = nullptr;
    const std::vector<Card>*                revealed = nullptr;
    std::vector<std::vector<std::uint32_t>> options;
    const char*                             site     = "";
};

// ---- the evaluator --------------------------------------------------------------------------------------------------
// THE STATIC EVALUATOR: the caster's summed per-card value of one result (DecisionProvider::OppChoiceCardValue).
inline long long StaticOutcomeValue(const GameState& s, int caster, const std::vector<Card>& revealed,
                                    std::uint32_t to_hand)
{
    const DecisionProvider& prov = ResolveProvider(s);
    long long v = 0;
    for (std::size_t i = 0; i < revealed.size(); ++i)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(revealed[i]);
        if (d == nullptr) { continue; }
        v += prov.OppChoiceCardValue(s, caster, *d, ((to_hand >> i) & 1u) != 0);
    }
    return v;
}
// The evaluator swap point (null = StaticOutcomeValue). Process-wide and set once, never per search scope: the value
// must be the same in the executor and in every rollout.
using OutcomeValueFn = long long (*)(const GameState&, int caster, const std::vector<Card>& revealed,
                                     std::uint32_t to_hand);
inline OutcomeValueFn g_outcome_value_fn = nullptr;
inline long long OutcomeValue(const GameState& s, int caster, const std::vector<Card>& revealed, std::uint32_t to_hand)
{
    return g_outcome_value_fn != nullptr ? g_outcome_value_fn(s, caster, revealed, to_hand)
                                         : StaticOutcomeValue(s, caster, revealed, to_hand);
}

// ---- the real duel opponent's hook (R8) -----------------------------------------------------------------------------
using RealPickFn = int (*)(void* owner, const Query& q);
inline thread_local RealPickFn       t_real_pick       = nullptr;
inline thread_local void*            t_real_pick_owner = nullptr;
inline thread_local const GameState* t_real_pick_state = nullptr;

// ---- THE POLICY -----------------------------------------------------------------------------------------------------
// W0 (adversarial): min over the opponent's options of max over the caster's results, by OutcomeValue; ties -> the
// lowest option index. A pure function of (state, revealed, options).
inline int AdversarialPick(const Query& q)
{
    int best = -1;
    long long best_v = 0;
    for (std::size_t o = 0; o < q.options.size(); ++o)
    {
        long long v = 0;
        bool any = false;
        for (std::uint32_t m : q.options[o])
        {
            const long long r = OutcomeValue(*q.state, q.caster, *q.revealed, m);
            if (!any || r > v) { v = r; any = true; }
        }
        if (!any) { continue; }
        if (best < 0 || v < best_v) { best = static_cast<int>(o); best_v = v; }
    }
    return best < 0 ? 0 : best;
}
// THE ONE FUNCTION that decides the opponent's choice (USER-owned policy; default W0). The real duel opponent
// (t_real_pick, R8) answers on the real resolution only; everything else is the prediction.
inline int OpponentChooses(const Query& q)
{
    const int n = static_cast<int>(q.options.size());
    if (n <= 1) { return 0; }
    if (t_real_pick != nullptr && q.state == t_real_pick_state)
    {
        const int r = t_real_pick(t_real_pick_owner, q);
        if (r >= 0 && r < n) { return r; }
    }
    return AdversarialPick(q);
}

// ---- shared moves ---------------------------------------------------------------------------------------------------
inline std::uint32_t FullMask(std::size_t n) { return n >= 32 ? 0xFFFFFFFFu : ((1u << n) - 1u); }
// Put `revealed` where `to_hand` says: the hand cards first (HandEntryReason::Reveal), then the rest into the
// graveyard as ONE simultaneous event (GyShuffleBatch; Progenitus' replacement; the graveyard-entry hooks).
inline void PlaceRevealed(GameState& state, int controller, std::vector<Card>& revealed, std::uint32_t to_hand)
{
    for (std::size_t i = 0; i < revealed.size(); ++i)
    {
        if (((to_hand >> i) & 1u) == 0) { continue; }
        EnterHand(state, controller, Card(revealed[i]), HandEntryReason::Reveal);
    }
    GyShuffleBatch batch(state);
    for (std::size_t i = 0; i < revealed.size(); ++i)
    {
        if (((to_hand >> i) & 1u) != 0) { continue; }
        if (MaybeReplaceGraveyardWithLibraryShuffle(state, controller, revealed[i])) { continue; }
        state.players[static_cast<std::size_t>(controller)].graveyard.push_back(revealed[i]);
        FireGraveyardEntryTriggers(state, controller, revealed[i]);
    }
}
inline void EmitPlaced(const GameState& state, const std::string& source, const std::vector<Card>& revealed,
                       std::uint32_t to_hand)
{
    if (RevealVisible() && !revealed.empty())
    {
        std::vector<int> nums, kept;
        std::vector<std::string> names, disp;
        for (std::size_t i = 0; i < revealed.size(); ++i)
        {
            nums.push_back(revealed[i].m_number);
            names.push_back(revealed[i].m_name.str());
            const bool h = ((to_hand >> i) & 1u) != 0;
            if (h) { kept.push_back(revealed[i].m_number); }
            disp.push_back(h ? "to hand" : "to graveyard");
        }
        EmitReveal(state.turn_number, source, nums, names, kept, {}, disp);
    }
    if (g_play_event_sink && !g_tap_speculating)
    {
        std::string h, g;
        for (std::size_t i = 0; i < revealed.size(); ++i)
        {
            std::string& dst = ((to_hand >> i) & 1u) != 0 ? h : g;
            if (!dst.empty()) { dst += ", "; }
            dst += revealed[i].m_name.str();
        }
        EmitPlayEvent(state.turn_number, "tutor",
                      "\xF0\x9F\x94\x8D " + source + ": to hand [" + h + "], to graveyard [" + g + "]");
    }
}

// ---- INTUITION / GIFTS UNGIVEN --------------------------------------------------------------------------------------
// The opponent's options for an n-card reveal with k chosen: every k-subset of indices in lexicographic order (an
// order that is a function of the reveal order alone). Each option's single caster result is the to-hand mask.
inline std::vector<std::vector<std::uint32_t>> ChooseKOptions(std::size_t n, int k, bool chosen_to_graveyard)
{
    std::vector<std::vector<std::uint32_t>> out;
    const std::uint32_t full = FullMask(n);
    std::vector<int> idx(static_cast<std::size_t>(k));
    for (int j = 0; j < k; ++j) { idx[static_cast<std::size_t>(j)] = j; }
    while (true)
    {
        std::uint32_t chosen = 0;
        for (int j : idx) { chosen |= (1u << j); }
        out.push_back({ chosen_to_graveyard ? (full & ~chosen) : chosen });
        int j = k - 1;
        while (j >= 0 && idx[static_cast<std::size_t>(j)] == static_cast<int>(n) - k + j) { --j; }
        if (j < 0) { break; }
        ++idx[static_cast<std::size_t>(j)];
        for (int t = j + 1; t < k; ++t) { idx[static_cast<std::size_t>(t)] = idx[static_cast<std::size_t>(t - 1)] + 1; }
    }
    return out;
}
// Resolution, BOTH worlds (EffectHandler's custom-spell branch, TurnSolver apply_one). `encoded` = the cast's package
// (revpkg::EncodePackage; empty for a human cast). Each name takes one library copy in package order; a name no longer
// in the library is skipped (a plan built before the card left: "take what is there"), and an EXACT package (Intuition)
// short of min(count, library) is completed from the library in name order (CR 701.19b: "three cards" has no quality,
// so it must find three; reachable only when a second Intuition in one plan saw a stale library). HUMAN PLAY: the
// generic multi-pick (`dragon`, g_play_dragon_chooser) over every library copy, the package preselected.
inline void ResolvePackageWithOpponentChoice(GameState& state, int controller, const CardDefinition& def,
                                             const std::string& encoded)
{
    Player& ap = state.players[static_cast<std::size_t>(controller)];
    const revpkg::PackageSpec sp = revpkg::PackageSpecOf(def.params);
    std::vector<std::string> names = revpkg::DecodePackage(encoded);
    if (g_play_dragon_chooser != nullptr && sp.max_size > 0 && !ap.library.empty())
    {
        std::vector<Card> cands(ap.library.begin(), ap.library.end());
        std::stable_sort(cands.begin(), cands.end(),
                         [](const Card& a, const Card& b) { return a.m_name.str() < b.m_name.str(); });
        std::vector<int> heur;
        std::vector<bool> used(cands.size(), false);
        for (const std::string& nm : names)
        {
            for (std::size_t i = 0; i < cands.size(); ++i)
            { if (!used[i] && cands[i].m_name.str() == nm) { used[i] = true; heur.push_back(static_cast<int>(i)); break; } }
        }
        const std::string what = def.card.m_name.str()
            + (sp.exact ? ": exactly " + std::to_string(sp.max_size) + " cards to REVEAL"
                        : ": up to " + std::to_string(sp.max_size) + " cards"
                          + (sp.distinct ? std::string(" with different names") : std::string()) + " to REVEAL");
        const std::vector<int> picked = (*g_play_dragon_chooser)(state, controller, what, cands, sp.max_size, heur);
        names.clear();
        for (int i : picked)
        { if (i >= 0 && i < static_cast<int>(cands.size())) { names.push_back(cands[static_cast<std::size_t>(i)].m_name.str()); } }
    }
    if (sp.distinct)
    {
        std::vector<std::string> uniq;
        for (const std::string& nm : names)
        { if (std::find(uniq.begin(), uniq.end(), nm) == uniq.end()) { uniq.push_back(nm); } }
        names.swap(uniq);
    }
    if (static_cast<int>(names.size()) > sp.max_size) { names.resize(static_cast<std::size_t>(std::max(0, sp.max_size))); }
    const int must = sp.exact ? std::min(sp.max_size, static_cast<int>(ap.library.size())) : 0;
    std::vector<Card> revealed;
    for (const std::string& nm : names)
    {
        for (std::size_t i = 0; i < ap.library.size(); ++i)
        {
            if (ap.library[i].m_name.str() != nm) { continue; }
            revealed.push_back(ap.library[i]);
            ap.library.erase(ap.library.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    }
    if (static_cast<int>(revealed.size()) < must)
    {
        std::vector<std::size_t> order(ap.library.size());
        for (std::size_t i = 0; i < order.size(); ++i) { order[i] = i; }
        std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b)
        {
            const Card& ca = ap.library[a];
            const Card& cb = ap.library[b];
            if (ca.m_name.str() != cb.m_name.str()) { return ca.m_name.str() < cb.m_name.str(); }
            return ca.m_number < cb.m_number;
        });
        std::vector<std::size_t> take(order.begin(),
                                      order.begin() + static_cast<std::ptrdiff_t>(must - static_cast<int>(revealed.size())));
        std::sort(take.begin(), take.end(), std::greater<std::size_t>());   // erase from the back: indices stay valid
        std::vector<Card> extra;
        for (std::size_t i : take)
        {
            extra.push_back(ap.library[i]);
            ap.library.erase(ap.library.begin() + static_cast<std::ptrdiff_t>(i));
        }
        std::sort(extra.begin(), extra.end(), [](const Card& a, const Card& b)
        { return a.m_name.str() != b.m_name.str() ? a.m_name.str() < b.m_name.str() : a.m_number < b.m_number; });
        revealed.insert(revealed.end(), extra.begin(), extra.end());
    }
    const std::size_t n = revealed.size();
    const int k = std::max(0, def.params.opp_choice_count);
    std::uint32_t to_hand = 0;
    if (n > 0)
    {
        if (static_cast<int>(n) <= k)
        {
            // "Chooses two of those cards" with two or fewer revealed: all of them are chosen (no choice).
            to_hand = def.params.opp_choice_to_graveyard ? 0u : FullMask(n);
        }
        else
        {
            Query q;
            q.state    = &state;
            q.caster   = controller;
            q.source   = &def;
            q.revealed = &revealed;
            q.options  = ChooseKOptions(n, k, def.params.opp_choice_to_graveyard);
            q.site     = "opp_choice_package";
            const int o = OpponentChooses(q);
            to_hand = q.options[static_cast<std::size_t>(o)].front();
        }
    }
    PlaceRevealed(state, controller, revealed, to_hand);
    EmitPlaced(state, def.card.m_name.str() + " (opponent chose)", revealed, to_hand);
    ShuffleAfterSearch(state, controller);
}

// ---- FACT OR FICTION ------------------------------------------------------------------------------------------------
// Our pile pin on Action::tutor_target: "FOF_PILE_0" / "FOF_PILE_1" (pile 0 = the pile the evaluator values higher in
// hand; ties -> the pile holding the top card). Empty / anything else = pile 0 (a human cast, re-asked at resolution).
inline std::string EncodePilePin(int k) { return k == 1 ? "FOF_PILE_1" : "FOF_PILE_0"; }
inline int DecodePilePin(const std::string& s) { return s == "FOF_PILE_1" ? 1 : 0; }
inline bool IsPilePin(const std::string& s) { return s == "FOF_PILE_0" || s == "FOF_PILE_1"; }
// The separator's options for n revealed cards: pile A = the set bits of an ODD mask (the top card is always in pile
// A, so each unordered split appears once: 2^(n-1) splits, 5-0 .. 3-2; piles may be empty, Scryfall 2022-12-08). Each
// option's caster results: take A, or take B.
inline std::vector<std::vector<std::uint32_t>> SeparationOptions(std::size_t n)
{
    std::vector<std::vector<std::uint32_t>> out;
    const std::uint32_t full = FullMask(n);
    for (std::uint32_t m = 1; m <= full; m += 2) { out.push_back({ m, full & ~m }); if (m == full) { break; } }
    return out;
}
// Resolution, BOTH worlds. `pin` = the cast's pile pin. BLIND (non-clairvoyant) play re-decides the pile after the
// reveal (AskBlindOutcome; null otherwise). HUMAN PLAY: the dig chooser (role "fof_pile") over the revealed cards --
// the pile holding the clicked card is taken; -1 keeps the pinned pile.
inline void ResolveOpponentSeparatedPiles(GameState& state, int controller, const CardDefinition& def,
                                          const std::string& pin)
{
    Player& ap = state.players[static_cast<std::size_t>(controller)];
    const int n_want = std::min(def.params.opp_separates_piles, 31);
    std::vector<Card> revealed;
    for (int i = 0; i < n_want && !ap.library.empty(); ++i) { revealed.push_back(ap.library.DrawTop()); }
    const std::size_t n = revealed.size();
    if (n == 0) { return; }
    Query q;
    q.state    = &state;
    q.caster   = controller;
    q.source   = &def;
    q.revealed = &revealed;
    q.options  = SeparationOptions(n);
    q.site     = "opp_separates_piles";
    const int o = OpponentChooses(q);
    const std::uint32_t a = q.options[static_cast<std::size_t>(o)][0];
    const std::uint32_t b = q.options[static_cast<std::size_t>(o)][1];
    const long long va = OutcomeValue(state, controller, revealed, a);
    const long long vb = OutcomeValue(state, controller, revealed, b);
    const std::uint32_t pile[2] = { vb > va ? b : a, vb > va ? a : b };   // canonical: higher first, ties -> A (top card)
    int k = DecodePilePin(pin);
    {
        const int r = AskBlindOutcome(state, 2,
            [&](int i, GameState& c)
            {
                std::vector<Card> rv = revealed;
                PlaceRevealed(c, controller, rv, pile[i == 1 ? 1 : 0]);
            },
            nullptr, "fof_pile");
        if (r >= 0) { k = r; }
    }
    if (g_play_dig_chooser != nullptr)
    {
        std::vector<int> legal;
        for (std::size_t i = 0; i < n; ++i) { legal.push_back(static_cast<int>(i)); }
        int heur = 0;
        for (std::size_t i = 0; i < n; ++i) { if ((pile[k] >> i) & 1u) { heur = static_cast<int>(i); break; } }
        std::string desc[2];
        for (int p = 0; p < 2; ++p)
        {
            for (std::size_t i = 0; i < n; ++i)
            {
                if (((pile[p] >> i) & 1u) == 0) { continue; }
                if (!desc[p].empty()) { desc[p] += ", "; }
                desc[p] += revealed[i].m_name.str();
            }
            if (desc[p].empty()) { desc[p] = "(empty)"; }
        }
        const DigRoleScope role("fof_pile");
        const int got = (*g_play_dig_chooser)(state, controller,
            def.card.m_name.str() + ": click a card to take ITS pile (pile A: " + desc[0] + " | pile B: " + desc[1]
                + ")", revealed, legal, heur);
        if (got >= 0 && got < static_cast<int>(n)) { k = ((pile[1] >> got) & 1u) != 0 ? 1 : 0; }
    }
    PlaceRevealed(state, controller, revealed, pile[k]);
    EmitPlaced(state, def.card.m_name.str() + " (opponent separated; pile " + std::string(k == 0 ? "A" : "B") + ")",
               revealed, pile[k]);
}

// ---- the resolution dispatcher (both worlds call exactly this) -------------------------------------------------------
inline bool IsOppChoiceSpell(const CardParams& p) { return p.tutor_package_count > 0 || p.opp_separates_piles > 0; }
inline void ResolveOppChoiceSpell(GameState& state, int controller, const CardDefinition& def, const std::string& pin)
{
    if (def.params.tutor_package_count > 0) { ResolvePackageWithOpponentChoice(state, controller, def, pin); }
    else if (def.params.opp_separates_piles > 0) { ResolveOpponentSeparatedPiles(state, controller, def, pin); }
}
}   // namespace oppchoice
