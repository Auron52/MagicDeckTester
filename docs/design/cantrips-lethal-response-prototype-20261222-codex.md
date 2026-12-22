# Cantrips top-object lethal response prototype

Status: bounded functional checks passed; DEFAULT OFF, unadopted. One development
game showed **zero work saving**. No aggregate, PGO, wall-time or 1v1 claim.

The provider may omit optional spell/activation responses only when resolving
the already-paid top stack object itself immediately wins against the passive
goldfish. Mandatory choices, pass and resolution remain. The certificate uses
an ordinary own face Bolt (three damage), or an own Guttersnipe/Fiery Inscription
cast trigger (two per source), and current opponent life. It never adds lower
stack damage or assumes a later payment/draw. Native board whitelist and
foreign-state refusals constrain the experiment; active opponents require a
separate review and gating.

Actual native Bolt receipts matter: ordinary Cantrips casts can have an empty
`tutor_target` and exactly one concrete opponent-player target. Canonical face
pins are also accepted. Self/permanent/multiple/malformed targets decline.
A lower lethal Bolt does not justify suppressing a needed response to the
Brainstorm above it: that Brainstorm can lose on draw before Bolt resolves.

Source `c5a0a92e00a863909d57033fd1cadb9545b3fde1`, qualified test tree
`010c9c95d18439a640c2e626760e3657a20d011c`, commit `b5c87056d`.
Patch applies after the four qualified a162 provider repairs (base commit
`967af1350167bb7f6ff3df8c55136b4ec496aca2`); it is a review artifact, not an
instruction to adopt or to copy scratch CMake/component archives.

Patch SHA256: `88e3cfe15bd17b6ee0c88a67a9adb7fdbe33e419a6ae4164406e620195fed630`.

Fresh official normal full-core/focused build passed. Qualification:

| Check | Cases | Assertions | Result |
|---|---:|---:|---|
| paid-lethal | 3 | 2034 | PASS |
| full-baseline | 86 | 109836 | PASS |
| full-default | 86 | 109728 | Original Ring fixture: four failures retained |
| human | 3 | 40 | PASS |
| unpruned | 3 | 40 | PASS |

Human/unpruned runs validate restoration; their smaller assertion count reflects
the intentional autonomous-only case bypass. The old Ring setup is not a
certified reachable goldfish loss: it places Guttersnipe at two one-mana lands
without a paid prefix. Its historical failures remain in the immutable receipts.
A test-only native sixty-card paid-history replacement is being qualified
separately; the goldfish mana floor is unchanged.

The development batch used seed7006/gi5, depth5/budget20, max8, ignoreprofile,
existing four prunes ON, one worker, shared Release engine/assets, and varied
only this new lever. Both arms reproduced the a162 reorder control exactly:
T5, digest `9fcae128b500cfb5`, 324355 units, identical semantic trace.
Each arm had38 uncontended decision-census rows, 306338 counted decision units,
196 second-main units and252517 dead-cross units. This sample gives no saving
evidence for the new fold; it is not a benchmark result justifying adoption.
No nonconv/fd-diverge labels appeared. Batch-level digest includes job identity;
comparison uses physical-game wins digest and semantic trace.

Receipts: `OUTR/verification-lethal-response-v5.json` and
`build/runs/cantrips-lethal-response-dev-20261222-codex/comparison.json`.
Earlier compile/test failures are retained independently (v1/v2 compile, v3
receipt assumption, v4 priority close expectation). They are not relabeled PASS.
