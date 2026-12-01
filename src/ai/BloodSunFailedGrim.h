#pragma once

#include "../core/EnvFlags.h"

// DEFAULT ON; =0 restores the old failed-Grim continuation for A/B and replay.
// Shared by execution and the mulligan journal fingerprint so a rare change
// missed by the 64-game digest battery cannot reuse an incompatible cache.
inline bool BloodSunNoFailedGrimBpOn()
{
    static const bool on = EnvOn("MTG_BLOODSUN_NO_FAILED_GRIM_BP", true);
    return on;
}
