#pragma once

// A native main-phase priority window opened by the REAL game's own apply (TurnSolver::ApplyPlanLive under
// AIEngine::TakeTurn's LiveResolveScope, at that apply's depth) with no search horizon live. The applier hands the
// actual node back to TakeTurn, which unwinds the old plan and searches the node afresh -- the deleted executor's
// resolve_now priority boundary (MainPreparationRestart{{}, true}). A search's apply keeps its in-search continuation
// (RunNativeMainContinuation under the host's MainContinuationScope).
struct LiveMainPriorityBoundary {};
