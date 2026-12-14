# Gods 1519162 breakpoint wave shapes, candidate off/on

Two original-arm one-game replays used the frozen bpc1 candidate binary at
the shipped 20 ms play budget. Both enabled `MTG_BP_WAVE_SHAPES=1` and the
print-only P16/P17/unit/forecast diagnostics; the only difference was
`MTG_BP_DEV_SEQ_ALL=0/1`. Both engines exited 0. The off run still wins T7
with digest `acc05fecc262009e` and 57,019 units; the on run still wins T8
with digest `52fbf903f45d52f8` and 79,930 units. Neither emits a forecast
divergence. `MTG_BP_WAVE_SHAPES` makes timing unsuitable for a CPU comparison.

The shape census counts breakpoint-wave applies across the **whole game**:
12,243 off and 19,663 on. Its turn/depth split includes T3 d3 6→12 applies,
T4 d2 381→602, T5 d1 3,961→6,153 and T7 d1 131→4,683. There are no T3 d4
applies in either run. These counters are by solver node, not by P16 hybrid
pass; the T3 H4 pass explores future turns. They show how the replay's shape
changes, but cannot assign its 5,452 added breakpoint-wave units to exact
compound slots or prove a safe prune. The turn-3 H4 charged-site attribution
remains the P17 ledger in the parent report.

`run.py` pins the binary/source and repeats the exact manifests. `off/` and
`on/` hold manifests, metadata, stdout/stderr and per-game win/unit receipts.
