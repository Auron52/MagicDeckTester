#pragma once
// W3-TRIG E28: WARD (CR 702.21a). "Whenever this permanent becomes the target of a spell or ability an opponent controls,
// counter it unless that player pays [cost]." docs/design/control-decks-integration-plan.md section 4 (E28) / section 6.
//
// WHERE IT IS SETTLED. The ward trigger goes on the stack above the targeting spell or ability and resolves FIRST, so its
// payment (or the counter) happens before the effect does anything. The engine resolves its targeting effects inline, so
// this header is called at the RESOLUTION of each targeting effect that can reach an opposing permanent, just before the
// effect acts on its target: the same sites, and the same timing argument, as Phantasmal Image's "becomes the target"
// sacrifice (SpellEffects.h SacrificeTargetedImageCopy). Every site is a SHARED resolver (the executor, the rollout and the
// duel's response closures run one body), so executor == rollout by construction:
//   * SpellEffects.h FadeExilePermanent  -- Parallax Wave's "exile target creature" (an activated ability);
//   * SpellEffects.h ResolveFixedBurnPin -- every pinned fixed burn at a permanent (executor EffectHandler, rollout
//     apply_one, the duel's responder burn and Chain Lightning copies);
//   * SpellEffects.h the Oblivion-Ring-style enters exile (EtbExileNonland's resolution);
//   * SpellEffects.h ResolveDestroyUpToArtEnch -- Force of Vigor (Summon: Leviathan is an enchantment creature).
// A targeting effect not on this list does not ask for ward yet (a stated GAP, listed in the W3-TRIG report): it acts as
// if the cost were paid for free, which is exactly what every route did before E28.
//
// WHO PAYS, AND FROM WHICH STATE. The targeting effect's CONTROLLER pays.
//   * The controller is the state's ACTIVE player (its own turn, its own real state, a search or rollout copy of it):
//     the mana comes from its own untapped sources (the shared payment, TapForCostSharedOnce: which sources is the
//     standing mana-payment exemption), the life from its own life total.
//   * The controller is the OTHER player of this state (a duel responder's option resolving on the active side's state):
//     its mana and life are in ITS OWN state, which this state does not hold (its lands here are projections). So the
//     responder's option must have paid the tax in its own state as part of its cost (`pay` closure) and name the
//     target in the PREPAID set below while it resolves (duelresp::Option::ward_prepaid; the driver installs the scope).
//     A responder effect that did not prepay is COUNTERED: never a free hit (CR 702.21a: it could not pay here).
//
// THE PAYMENT IS A SOUND FOLD, NOT A PICK (no greedy in the search window). Declining to pay counters the spell or
// ability: its card and costs are spent for nothing. Every line that declines is therefore dominated by the line that
// never cast it -- which the search already holds -- EXCEPT where casting it was itself worth something (a cast trigger:
// prowess, storm count, an Archmage copy, a "spells cast this turn" count). So the controller pays whenever it can,
// and declines only when it cannot (or when paying life would leave it at 0 or less: CR 119.4 lets it pay, but losing
// the game is dominated by keeping the life and losing the spell). The cast-trigger exception is the stated
// approximation (W3-TRIG report, USER question Q-TRIG-1). Several ward targets of one spell: the controller pays all of
// them or none (paying some and then being countered by the last is dominated by paying none).
//
// GOLDFISH / CONTROL IDENTITY. Ward only reacts to an OPPOSING controller. The passive goldfish opponent never targets,
// and no goldfish deck's effect targets an opponent's ward permanent (the passive opponent has none), so every goldfish
// and control game is unchanged. A duel with no ward permanent in either list is unchanged byte for byte (Settle returns
// at the keyword test).
#include "GameState.h"
#include "ManaPool.h"
#include "../cards/CardDatabase.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

// The shared payment (ai/ManaPayment.h; that header includes SpellEffects.h, which includes this one, so it cannot be
// included here). Both declarations MUST match ManaPayment.h exactly (no default arguments here: SpellEffects.h already
// declares AvailableManaPool without one, and ManaPayment.h adds it).
bool TapForCostSharedOnce(GameState& state, const ManaCost& cost_in, bool for_creature,
                          std::uint64_t reserved_mask, ManaPool* available,
                          bool honor_legacy_cco);
ManaPool AvailableManaPool(const GameState& state, const Permanent* skip);

namespace ward
{
struct Cost
{
    int mana = 0;      // generic
    int life = 0;
    bool any = false;  // the permanent has ward at all (a Keyword::Ward card with no cost param: ward {0}, inert)
};

// The ward cost of `q` as it stands (Raubahn's "life equal to its power" reads the power now, when the trigger resolves).
inline Cost CostOf(const Permanent& q)
{
    Cost c;
    const CardDefinition* d = q.def_absent ? nullptr : CardDatabase::Instance().LookupCached(q.card);
    const bool kw = q.HasKeyword(Keyword::Ward) || q.card.HasKeyword(Keyword::Ward);
    if (d == nullptr) { c.any = kw; return c; }
    c.mana = d->params.ward_mana;
    c.life = d->params.ward_life + (d->params.ward_life_power ? std::max(0, q.EffectivePower()) : 0);
    c.any = kw || c.mana > 0 || c.life > 0 || d->params.ward_life_power;
    return c;
}

// Does targeting `q` by an effect `controller` controls trigger ward with something to pay?
inline bool Triggers(const Permanent& q, int controller)
{
    if (q.controller_index == controller) { return false; }   // "an opponent controls"
    const Cost c = CostOf(q);
    return c.any && (c.mana > 0 || c.life > 0);
}

// THE PREPAID SET: card numbers whose ward the resolving effect's controller already paid in its own state (a duel
// responder's option; see the header comment). Null everywhere else. PrepaidScope installs it for one resolution.
inline thread_local const std::vector<int>* t_prepaid = nullptr;
struct PrepaidScope
{
    const std::vector<int>* prev;
    explicit PrepaidScope(const std::vector<int>* nums) : prev(t_prepaid) { t_prepaid = nums; }
    ~PrepaidScope() { t_prepaid = prev; }
    PrepaidScope(const PrepaidScope&) = delete;
    PrepaidScope& operator=(const PrepaidScope&) = delete;
};
// A duel responder's option that paid the ward of `nums` in its own state (its `pay` closure) wraps its `resolve` with
// this, so the resolution on the active side's state finds them prepaid. (No provider builds such an option yet: a
// responder's warded target is countered -- the named GAP "responder ward payment" in the W3-TRIG report. The helper is
// the one shape every builder should use, so the driver needs no change.)
inline std::function<void(GameState&)> WithPrepaid(std::vector<int> nums, std::function<void(GameState&)> f)
{
    return [nums = std::move(nums), f = std::move(f)](GameState& g)
    {
        const PrepaidScope scope(&nums);
        if (f) { f(g); }
    };
}
inline bool Prepaid(int number)
{
    return t_prepaid != nullptr && std::find(t_prepaid->begin(), t_prepaid->end(), number) != t_prepaid->end();
}

// Firing counts (logging / units only): ward taxes paid and effects countered by ward.
inline thread_local long long t_paid = 0;
inline thread_local long long t_countered = 0;

// The total ward owed by `controller` for targeting every permanent numbered in `targets` (absent ones skipped: a target
// that left is not ward's business, CR 608.2b), the prepaid ones excluded.
inline Cost Owed(const GameState& s, int controller, const std::vector<int>& targets)
{
    Cost total;
    for (int num : targets)
    {
        if (Prepaid(num)) { continue; }
        for (const Permanent& q : s.battlefield)
        {
            if (q.card.m_number != num) { continue; }
            if (!Triggers(q, controller)) { break; }
            const Cost c = CostOf(q);
            total.mana += c.mana;
            total.life += c.life;
            total.any = true;
            break;
        }
    }
    return total;
}

// Can `controller` pay `c` in `s` now? Only the active player's resources are in this state (header comment).
inline bool CanPay(const GameState& s, int controller, const Cost& c)
{
    if (!c.any) { return true; }
    if (controller != s.active_player_index) { return false; }
    if (c.life > 0 && s.players[static_cast<std::size_t>(controller)].life <= c.life) { return false; }
    if (c.mana > 0)
    {
        ManaCost m;
        m.generic = c.mana;
        if (!AvailableManaPool(s, nullptr).CanPay(m)) { return false; }
    }
    return true;
}

// THE SETTLEMENT, at the resolution of a targeting effect controlled by `controller` whose targets are `targets` (card
// numbers): the ward triggers of every opposing ward target resolve first. Returns true iff the effect resolves (no ward
// owed, everything prepaid, or the controller paid it all now); false = the effect is COUNTERED by ward (it does nothing
// to any target; its costs stay paid). The payment is the sound fold of the header comment.
inline bool SettleAll(GameState& s, int controller, const std::vector<int>& targets)
{
    const Cost owed = Owed(s, controller, targets);
    if (!owed.any || (owed.mana <= 0 && owed.life <= 0)) { return true; }
    if (!CanPay(s, controller, owed)) { ++t_countered; return false; }
    if (owed.mana > 0)
    {
        ManaCost m;
        m.generic = owed.mana;
        ManaPool pool = AvailableManaPool(s, nullptr);
        if (!TapForCostSharedOnce(s, m, /*for_creature=*/false, 0, &pool, /*honor_legacy_cco=*/false))
        { ++t_countered; return false; }
    }
    if (owed.life > 0) { s.players[static_cast<std::size_t>(controller)].life -= owed.life; }
    ++t_paid;
    return true;
}
inline bool Settle(GameState& s, int controller, int target_number)
{
    return SettleAll(s, controller, std::vector<int>{ target_number });
}
}  // namespace ward
