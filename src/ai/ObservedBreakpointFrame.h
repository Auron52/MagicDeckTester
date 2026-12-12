#pragma once
#include "TurnSolver.h"
#include "ManaPayment.h"
#include "PlanContext.h"
#include "../core/SpellEffects.h"

// An owned snapshot of the known payer frames at a DEFERRED decision point.
// This is transport, not a hash or a state/context normalization.
struct ObservedBreakpointFrame
{
    std::shared_ptr<const PlanTraits> traits;
    int tap_keep = g_tap_keep_last_card;
    ManaCost unpaid = g_line_unpaid_cost;
    ManaCost act_paid = g_act_line_paid, act_current = g_act_line_current;
    bool has_acts = g_line_hold_has_acts;
    int credit = g_line_reducer_credit, nc_mv = g_line_noncreature_mv;
    int bound = g_line_keep_bound, nc_left = g_line_noncreature_left;
    int haste_takers = g_line_haste_takers;
    bool unseen = g_line_opens_unseen, carried = g_line_unseen_carried;
    std::optional<LineSeq> sequence;
    ObservedBreakpointFrame()
    {
        if (const auto* value = CurrentPlanTraits()) { traits = std::make_shared<const PlanTraits>(*value); }
        if (g_line_seq != nullptr)
        {
            sequence = *g_line_seq;
            // Never call LineSeqSharedActs: it mutates the live payer scope.
            if (sequence->acts != nullptr)
            {
                sequence->shared = std::make_shared<const std::vector<Action>>(*sequence->acts);
                sequence->acts = sequence->shared.get();
            }
        }
    }
};
class ObservedBreakpointFrameScope
{
    ObservedBreakpointFrame previous;
    LineSeq* previous_sequence = g_line_seq;
    std::optional<LineSeq> sequence;
    std::shared_ptr<const PlanTraits> live_traits;
    PlanTraitsScope traits;
    TapKeepLastScope keep;
public:
    explicit ObservedBreakpointFrameScope(const ObservedBreakpointFrame& value)
        : sequence(value.sequence), live_traits(value.traits), traits(live_traits.get()), keep(value.tap_keep)
    {
        g_line_unpaid_cost = value.unpaid; g_line_hold_has_acts = value.has_acts;
        g_act_line_paid = value.act_paid; g_act_line_current = value.act_current;
        g_line_reducer_credit = value.credit; g_line_noncreature_mv = value.nc_mv;
        g_line_keep_bound = value.bound; g_line_noncreature_left = value.nc_left;
        g_line_haste_takers = value.haste_takers;
        g_line_opens_unseen = value.unseen; g_line_unseen_carried = value.carried;
        g_line_seq = sequence ? &*sequence : nullptr;
    }
    ~ObservedBreakpointFrameScope()
    {
        g_line_unpaid_cost = previous.unpaid; g_line_hold_has_acts = previous.has_acts;
        g_act_line_paid = previous.act_paid; g_act_line_current = previous.act_current;
        g_line_reducer_credit = previous.credit; g_line_noncreature_mv = previous.nc_mv;
        g_line_keep_bound = previous.bound; g_line_noncreature_left = previous.nc_left;
        g_line_haste_takers = previous.haste_takers;
        g_line_opens_unseen = previous.unseen; g_line_unseen_carried = previous.carried;
        g_line_seq = previous_sequence;
    }
    ObservedBreakpointFrameScope(const ObservedBreakpointFrameScope&) = delete;
    ObservedBreakpointFrameScope& operator=(const ObservedBreakpointFrameScope&) = delete;
};
