# Apex gate exception: all published turn changes

The isolated `MTG_AUGMENT_WIDEN_SUSPEND_GATE=0` plus
`MTG_SEL_GATE_APEX_FLOAT_EXEMPT=1` arm is **rejected as a general A
mitigation**. It fixes the four-seed Dragonstorm tradeoff, but removes
20 published one-turn A gains elsewhere. In particular, 19 of Elves'
earlier wins become ties with the original. The fixed candidate remains
unchanged and adoption remains HOLD.

## Pinned replay

- Source: isolated private commit `79781f7d26e23225c845f3729208a4f258a41cf2`,
  source tree `a6f717760dfb929bacabc22ca161fe0b5f713f26`.
- PGO+LTO binary SHA-256:
  `4fdd0bfe982cbb52f87d8258184621e38f7a2b2a8f4632da40afadcc0e206295`.
  It was built with `./build.sh pgo`, trained on the 360-job regression batch.
- Input: every seed whose win turn differed between original and A in the
  six complete 69-deck held-out populations: 210 exact one-game jobs,
  420 games across the two arms. Each job retains the published deck,
  play profile, flags, game index, starting life and opponent setting.
- Both arms exited 0; neither emitted a forecast divergence. The default
  arm reproduces all 210 published A win turns, digests and units exactly.
  The archive verifier checks each stored `.wins` and `.units` file against
  the manifest and the published rows.

| Arm | Earlier than original | Later | Tied | Lost |
|---|---:|---:|---:|---:|
| A default | 170 | 38 | 0 | 2 |
| A, exact gate kept with Apex exception | 150 | 31 | 28 | 1 |

The candidate repairs eight deficits: Dragonstorm three (including its
loss at 1534904), EDF three, Goblins one and UnpredictableCyclone one.
It also removes 20 earlier A wins: Elves 19 and EDF one. Two further
games change digest without changing win turn. The eight-seed preliminary
screen, also archived here, retained its selected gains, illustrating why
the complete changed-row screen was needed.

The archived per-game `gate=asks/pay/...` counters show positive A pay
admissions in every one of the 20 lost-gain games. All four changed
Dragonstorm seeds have zero A pay admissions, in both arms. Five of the
eight repaired deficits also have zero; the other three have positive
admissions. This is a game-level association, not a sound selection-level
condition for enabling the exact gate. A narrower rule must still show
that it preserves A-paid selections and the Apex continuation line.

The two 210-game arms used 366.505 and 349.128 seconds of summed in-game
thread CPU, respectively. This selected-seed, serial comparison is not an
all-deck cost estimate and was not repeated for load isolation. Games that
were tied under the fixed candidate were not replayed, so no 69-deck net
quality claim can be made for this variant. Its loss of known useful lines
already fails the user's constraint.

Run `python3 verify-archive.py` here and `sha256sum -c SHA256SUMS` here to
recheck the archive. The runners are `../run-apex-gate-gainer-screen.py`
and `../run-apex-gate-all-changed.py`; their scratch outputs remain under
`build/scratch/mana-proto-a/s8/`.
