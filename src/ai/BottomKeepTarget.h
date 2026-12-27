#pragma once
// The London-bottoming keep target, visible to a deck provider's cleanup-discard policy while
// AIEngine::BottomCards asks it for a bucket bottom (MTG_BOTTOM_VIA_DISCARD). A bucket shed is asked one
// card at a time, so without it the policy only sees "keep one fewer"; with it, it can rank for the hand
// it will actually keep (the Cantrips 3-card keep rule, MTG_CANTRIPS_BUCKET_BC). -1 everywhere else:
// cleanup, Brainstorm and look effects never see a target.
inline thread_local int g_bottom_keep_target = -1;
struct ScopedBottomKeepTarget
{
    int saved;
    explicit ScopedBottomKeepTarget(int target) : saved(g_bottom_keep_target) { g_bottom_keep_target = target; }
    ~ScopedBottomKeepTarget() { g_bottom_keep_target = saved; }
    ScopedBottomKeepTarget(const ScopedBottomKeepTarget&) = delete;
    ScopedBottomKeepTarget& operator=(const ScopedBottomKeepTarget&) = delete;
};
