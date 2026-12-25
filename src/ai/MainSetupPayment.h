#pragma once

#include "ContPinScope.h"
#include "ManaPayment.h"
#include "PlanContext.h"

// A selected setup line pays HEAD without borrowing a future TAIL's holds.
// At the real boundary both hosts install this same TAIL context. This is a
// provider planning policy, not equivalence to the ordinary whole-line payer.
class MainSetupPaymentScope
{
    PlanPaymentPinScope payment;
    LineUnpaidCostScope unpaid; // clears the other line channels: install first
    LineReducerCreditScope reducer;
    LineOpensUnseenScope unseen;
    LineHasteTakersScope haste;
    LineNoncreatureLeftScope noncreature;
    LineSeqScope sequence;
    PlanTrailFlipsScope trail;
    PlanTraits traits;
    PlanTraitsScope traits_scope;
    TapKeepLastScope keep;
public:
    MainSetupPaymentScope(const GameState& state, const TurnSolver::Plan& semantic,
                          const std::vector<Action>& execution)
        : payment(semantic), unpaid(LineCastCostTotal(execution)),
          reducer(LineReducerCredit(state, execution),
                  (LineReducerCredit(state, execution) > 0 || LineKeepBound(state, execution))
                      ? LineNoncreatureMv(execution) : 0,
                  LineKeepBound(state, execution)),   // (+ B6c damage-timing decline)
          unseen(LineOpensUnseenCasts(state, execution)),
          haste(LineHasteTakerCount(execution)), noncreature(LineNoncreatureLeftCount(execution)),
          sequence(execution), trail(TurnSolver::PlanTrailFlipsFor(state, semantic.actions)),
          traits(PlanTraitsWanted() ? TurnSolver::ComputePlanTraits(state, semantic.actions) : PlanTraits{}),
          traits_scope(PlanTraitsWanted() ? &traits : nullptr),
          keep(PumpTargetHoldEnabled() ? traits.pump_target_card : 0)
    {}
    MainSetupPaymentScope(const MainSetupPaymentScope&) = delete;
    MainSetupPaymentScope& operator=(const MainSetupPaymentScope&) = delete;
};
