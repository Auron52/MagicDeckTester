#pragma once

// CAST-ORDER PIN. A provider's cast-order JUDGE applies a line in ONE forced order on a copy of the board to count what
// that order drops (the Elves ladder's engine trial, ElvesOrderShortfall in DecisionProviders.cpp). While such a trial
// is in flight, an apply-side reorder must not substitute a different order: the judge would then score an order it
// was not asked about, and pick the USER's ideal order because SOME other order pays. Traced 2026-12-23 on the
// same-plan haste prototype (MTG_SAME_PLAN_HASTE_APPLY_ORDER): with Crossroads live the trial of "Marwyn first" was
// realised as a paying reorder, so the ladder took "ideal" instead of "marwyn-later" (test_elves.cpp, "Marwyn goes
// after the 1-drop she needs"). Outside a trial nothing changes: the judged order pays and is kept, and the apply's
// reorder remains the fallback when no rung of the deck's order pays.
namespace castorderpin {

inline thread_local int t_depth = 0;

inline bool Pinned() { return t_depth > 0; }

struct Scope
{
    Scope() { ++t_depth; }
    ~Scope() { --t_depth; }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};

}   // namespace castorderpin
