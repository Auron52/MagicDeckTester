#pragma once
// W3-OFF: which write-ahead branches have LANDED (OffTurnResponses.inc compiles each family once its branch is in).
// The integrator sets a macro to 1 in the same commit that lands its branch, and deletes this header (making the code
// unconditional) once all are 1. Not levers: there is no runtime switch, and a family whose branch is in is always on.
// W3 PRE-MERGE (2026-12-25): every branch below is in wip/ctl-premerge, so all nine are 1. PREMERGE-W3: delete this header
// (and the #if wrappers in OffTurnResponses.inc / test_w3_off.cpp) once the first compile and the W3-OFF units pass with all
// nine on; until then a family that fails can be set to 0 here while it is fixed.
#ifndef MTG_W3OFF_HAVE_W1    // wip/ctl-w1 (W1-1): Boomerang (bounce_target_permanent), Karakas (tap_bounce_legendary_creature)
#define MTG_W3OFF_HAVE_W1 1
#endif
#ifndef MTG_W3OFF_HAVE_W1_2  // wip/ctl-w1-2: tap pingers (tap_ping_damage / tap_ping_any_target)
#define MTG_W3OFF_HAVE_W1_2 1
#endif
#ifndef MTG_W3OFF_HAVE_W1_3  // wip/ctl-w1-3: Go for the Throat / Rend Flesh (MillRemovalTargetLegal), Consuming Corruption
#define MTG_W3OFF_HAVE_W1_3 1
#endif
#ifndef MTG_W3OFF_HAVE_W1_4  // wip/ctl-w1-4: Ratchet Bomb, Tormod's Crypt
#define MTG_W3OFF_HAVE_W1_4 1
#endif
#ifndef MTG_W3OFF_HAVE_P1A   // wip/ctl-p1a: DestroyTargetSpec route (Abrupt Decay, Smash, Ancient Grudge)
#define MTG_W3OFF_HAVE_P1A 1
#endif
#ifndef MTG_W3OFF_HAVE_P1B   // wip/ctl-p1b: Gorilla Shaman (needs P1A)
#define MTG_W3OFF_HAVE_P1B 1
#endif
#ifndef MTG_W3OFF_HAVE_P15   // wip/ctl-p15: Liquimetal Torque (TapGrantArtifactTargetLegal / ResolveTapGrantArtifact)
#define MTG_W3OFF_HAVE_P15 1
#endif
#ifndef MTG_W3OFF_HAVE_P18   // wip/ctl-p18: Jaya Ballard, Task Mage (tap_discard_abilities)
#define MTG_W3OFF_HAVE_P18 1
#endif
#ifndef MTG_W3OFF_HAVE_P19   // wip/ctl-p19: Psychic Puppetry (tap_or_untap_target_permanent)
#define MTG_W3OFF_HAVE_P19 1
#endif

