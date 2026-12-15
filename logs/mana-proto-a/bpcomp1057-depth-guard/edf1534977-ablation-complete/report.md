# EDF 1534977: augmentation and breakpoint ablation

The fixed candidate A arm wins turn 4 at depth 8/unlimited;
the original arm wins turn 3. All runs below exited 0 with no
forecast divergence. The same seed and pinned job template were used.

| Arm | Win turn | Digest | Units |
|---|---:|---|---:|
| Candidate A | 4 | 8a3ac248fdf21b83 | 4751 |
| Candidate original | 3 | 69b7d8d4406565e5 | 2232 |
| A with augmentation off | 3 | 69b7d8d4406565e5 | 2232 |
| Frozen i137 A | 4 | 8a3ac248fdf21b83 | 4751 |

The six other one-at-a-time A supporting-flag ablations all
retain the A turn-4 digest. Turning either or both composite
breakpoint flags off also retains the exact A turn-4 digest and
units. The frozen pre-composite binary reproduces it. Therefore
this failure predates the composite breakpoint change and is
tied to the augmentation switch in this exact seed.

Turn-2 FSW traces show that A enumerates a Wastes → Cloud → Emiel
plan, but it realizes Hub → Cloud and delays Emiel. This
enumeration alone does not identify why the turn-3 win was
missed or how to fix it without losing useful lines.
