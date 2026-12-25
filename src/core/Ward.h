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
//   * SpellEffects.h FadeExilePermanent  -- Parallax Wave's "exile target creature" (Via::Ability);
//   * SpellEffects.h ResolveFixedBurnPin -- every pinned fixed burn at a permanent (executor EffectHandler, rollout
//     apply_one, the duel's responder burn and Chain Lightning copies) (Via::SpellAnyTarget; Blaze / Needle Drop Via::Spell);
//   * SpellEffects.h ResolveEtbExileNonlandUntilLeaves -- Oblivion Ring's enters trigger (Via::EnterTrigger);
//   * SpellEffects.h ResolveDestroyUpToArtEnch -- Force of Vigor (Summon: Leviathan is an enchantment creature) (Via::Spell).
// A targeting effect not on this list does not ask for ward yet (a stated GAP, listed in the W3-TRIG review report:
// Shriekmaw / Acidic Slime / Skyclave's opposing-ETB pin, Path / Swords, bounce, Magnetic Theft, ...): it acts as if the
// cost were paid for free, which is exactly what every route did before E28.
//
// TIMING APPROXIMATION (stated). In the rules the ward trigger resolves right after the cast, BEFORE the opponent's later
// responses to the spell; the engine settles it at the spell's resolution, after the duel window. So a spell the opponent
// counters in its window never pays its ward here (in the rules the payment was already made). In the controller's
// favour, and only when the opponent both holds a counter and faces a ward target.
//
// WHO PAYS, AND FROM WHICH STATE. The targeting effect's CONTROLLER pays.
//   * The controller is the state's ACTIVE player (its own turn, its own real state, a search or rollout copy of it):
//     the mana comes from its own untapped sources (the public resolution-time payment TapForCostDirect -- the Mihail /
//     Arcanum Wings / damage-reflection shape; which sources is the standing mana-payment exemption), the life from its
//     own life total.
//   * The controller is the OTHER player of this state (a duel responder's option resolving on the active side's state):
//     its mana and life are in ITS OWN state, which this state does not hold (its lands here are projections). So the
//     responder's option must have paid the tax in its own state as part of its cost (`pay` closure) and wrap its resolve
//     in WithPrepaid below. No option builder does that yet (the named GAP "responder ward payment"): a responder effect
//     at a ward target is COUNTERED, never a free hit (CR 702.21a: it could not pay here), so such an option is dominated
//     by the responder's pass and the search never takes it.
//
// PAY OR DECLINE: WHERE "PAY WHENEVER ABLE" IS A SOUND FOLD, AND WHERE IT IS SEARCHED (no greedy in the search window).
// Declining counters the spell or ability. Paying always is sound exactly where every declining line is matched or beaten
// by a sibling the search ALREADY holds with the same information; it is NOT a claim that paying beats declining (it often
// does not: the ward {N} may be the mana a second spell needed, the life may matter). That trade is covered by the
// sibling, not by the fold: the search weighs "pay and lose the second spell" against the sibling that skips the targeting
// effect and casts the second spell. Per `Via` (the review's reasoning, W3-TRIG review report):
//   * Ability (Parallax Wave): an activation is not a cast (no prowess, storm, magecraft or "whenever you cast" sees it).
//     Activate-and-decline spends the cost (a fade counter) for nothing; the sibling "do not activate" keeps it. (Spending
//     a counter only to hasten the Wave's own sacrifice is matched by exiling one of our own creatures, which also flickers
//     it.) FOLD.
//   * SpellAnyTarget (fixed burn that may target a player: Targeting::Any / Player): cast-and-decline keeps everything the
//     CAST gave (the engine fires cast triggers, prowess, storm, spells_cast_this_turn and the graveyard at cast time,
//     before this settlement) and does nothing else. The sibling "the same cast at the opposing player's face" (always in
//     FixedBurnCandidates) gives the same cast and deals its damage too. FOLD -- this is why the cast-matters exception
//     (prowess, magecraft, Archmage copies, spells-cast counts, Eidolon) does not need a separate predicate for burn: the
//     face pin carries the cast's value for every side.
//   * Spell (Force of Vigor; Searing Blaze's creature half; Needle Drop when the face is not a legal target): no face pin.
//     Cast-and-decline differs from "not cast" by the cast's value (cast triggers, spells-cast counts incl. nightbound's
//     day/night, the card in the graveyard), and from "the same cast at another target" only when such a target exists.
//     The engine holds no play-legal cast-matters predicate (CardDefinition::census's CastWatch / CastSelf bits are
//     oracle-derived and LOGGING-ONLY by contract), so soundness cannot be proven per side here: pay-whenever-able is the
//     STATED APPROXIMATION, counted in t_approx, and the searched decline variant for these spells is the named GAP
//     "ward decline axis (spells)" (integrator item; the only warded artifact/enchantment target in any list is Summon:
//     Leviathan, so FoV is its whole reach today).
//   * EnterTrigger (Oblivion Ring): the trigger is mandatory once the permanent entered, and the permanent STAYS either way
//     (an enchantment for Enchantress's Presence / devotion, a 4/4 under Opalescence), so "cast and decline" is not
//     dominated by "not cast". SEARCHED: TurnSolver's Oblivion Ring post-pass adds, per opposing ward target, a cast variant
//     pinned "OR<n>D" (SpellEffects.h ExileUntilLeavesPinDecliningWard), and its resolution passes `decline`. The base and
//     the plain "OR<n>" variants pay whenever able; beyond the horizon the base is the permitted greedy.
// Paying life that would leave the payer at 0 or less is never taken (CR 119.4 allows it; losing the game is dominated by
// every sibling). Several ward targets of one spell: the controller pays all of them or none (paying some and then being
// countered by the last is dominated by paying none).
//
// GOLDFISH / CONTROL IDENTITY. Ward only reacts to an OPPOSING controller. The passive goldfish opponent never targets,
// and no goldfish deck's effect targets an opponent's ward permanent (the passive opponent has none), so every goldfish
// and control game is unchanged. A duel with no ward permanent in either list is unchanged byte for byte (Settle returns
// at the keyword test; the Oblivion Ring decline variant is emitted only for an opposing ward target).
#include "GameState.h"
#include "ManaPool.h"
#include "../cards/CardDatabase.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

// The public payments (ai/TurnSolver.h / ai/ManaPayment.h; ManaPayment.h includes TurnSolver.h and SpellEffects.h
// includes this header, so neither can be included here). Both declarations MUST match exactly, with no default
// arguments here: SpellEffects.h already declares AvailableManaPool without one, and ManaPayment.h adds it.
bool TapForCostDirect(GameState& state, const ManaCost& cost_in, bool for_creature);
ManaPool AvailableManaPool(const GameState& state, const Permanent* skip);

namespace ward
{
// What kind of effect targets the ward permanent (the soundness argument of the header comment is per kind).
enum class Via : std::uint8_t
{
    Ability,          // an activated ability (Parallax Wave)                                   -- fold
    SpellAnyTarget,   // a spell whose candidate targets always hold the opposing player (burn)  -- fold
    Spell,            // any other spell (Force of Vigor, Blaze's creature half)                 -- stated approximation
    EnterTrigger,     // a permanent's enters trigger (Oblivion Ring)                            -- searched (`decline`)
};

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
// this, so the resolution on the active side's state finds them prepaid. (No provider builds such an option yet -- the
// named GAP "responder ward payment". The helper is the one shape every builder should use, so the driver needs no
// change.)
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

// Firing counts (logging / units only): ward taxes paid, effects countered by ward (unable or declining), effects
// countered by a SEARCHED decline, and payments taken under the Via::Spell stated approximation.
inline thread_local long long t_paid = 0;
inline thread_local long long t_countered = 0;
inline thread_local long long t_declined = 0;
inline thread_local long long t_approx = 0;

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

// THE SETTLEMENT, at the resolution of a targeting effect of kind `via` controlled by `controller` whose targets are
// `targets` (card numbers): the ward triggers of every opposing ward target resolve first. Returns true iff the effect
// resolves (no ward owed, everything prepaid, or the controller paid it all now); false = the effect is COUNTERED by ward
// (it does nothing to any target; its costs stay paid). `decline` = the search's decline branch (Via::EnterTrigger's
// "OR<n>D" variant): the controller does not pay. Otherwise it pays whenever able (header comment: a fold for Ability /
// SpellAnyTarget, the stated approximation for Spell, the pay branch for EnterTrigger). A failed mana payment (the
// optimistic pool said yes, the payer could not) leaves `s` exactly as it was and counters the effect.
inline bool SettleAll(GameState& s, int controller, const std::vector<int>& targets, Via via, bool decline = false)
{
    const Cost owed = Owed(s, controller, targets);
    if (!owed.any || (owed.mana <= 0 && owed.life <= 0)) { return true; }
    if (decline) { ++t_declined; ++t_countered; return false; }
    if (!CanPay(s, controller, owed)) { ++t_countered; return false; }
    if (owed.mana > 0)
    {
        ManaCost m;
        m.generic = owed.mana;
        GameState before = s;
        if (!TapForCostDirect(s, m, /*for_creature=*/false))
        {
            s = std::move(before);
            ++t_countered;
            return false;
        }
    }
    if (owed.life > 0) { s.players[static_cast<std::size_t>(controller)].life -= owed.life; }
    ++t_paid;
    if (via == Via::Spell) { ++t_approx; }
    return true;
}
inline bool Settle(GameState& s, int controller, int target_number, Via via, bool decline = false)
{
    return SettleAll(s, controller, std::vector<int>{ target_number }, via, decline);
}
}  // namespace ward
