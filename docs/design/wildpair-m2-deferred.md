# Wild Pair: restricted main 2 -- deferred defect (2026-12-28)

The restricted post-combat main for Wild Pair (`MTG_WILDPAIR_M2`) ships **OFF** (USER 2026-12-27, after the 3-arm cost
A/B: 3 slower / 0 faster, 1.77x units; commit 5c3ba1392). The code stays as a lever.

Two scenarios were written for it during the CPU-free phase (B6b, c9c8fe6cc) and never run until the 2026-12-28
landing smoke, where both failed with the flag at its shipped default:

* `wildpair_griselbrand_m2_repeat_after_land_and_spell` now pins `"env": {"MTG_WILDPAIR_M2": "1"}` and PASSES (win T6).
* `wildpair_griselbrand_m2_frame_repeat_activation` (parked here: `wildpair-m2-deferred/`) FAILS even with the flag on:
  win T7, expected T6. The fixture resumes AT main 2 with Griselbrand tapped (15 life, three Swamps, drop open). The
  turn-6 kill needs two Griselbrand activations inside ONE restricted main: activate (draw Swamp + Horror #1), play the
  Swamp, cast Horror #1, activate again (draw Horror #2), cast Horror #2. The main-1 twin reaches the same kill, so
  the gap is specific to a search ROOTED in the restricted main: the second activation after the drawn land and spell
  is not reached there (the site-10 continuation from a main-2 root).

**To do when M2 is revisited:** root-cause the main-2-rooted continuation, fix it, and move the fixture back to
`test/scenarios/` with the same `env` pin. Repro:
`MTG_WILDPAIR_M2=1 ./build/Release/mtg --scenario docs/design/wildpair-m2-deferred/wildpair_griselbrand_m2_frame_repeat_activation.json`
