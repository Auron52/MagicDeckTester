# Bounded wave reserve: ten witnesses pass, one zero-budget loss remains

2026-12-16. Private source `1fcf549f5` (tree
`f8203baa8804986aed57c2f0bae607beb7b9733d`) adds a bound to the
A-only, default-off 10% reserve: it can cut the base queue only when the
number of unscanned base choices is no greater than the known breakpoint
slot count. The optimized Release binary SHA-256 is
`c44da8f01b77cf6e556e05e19771237fedf30189b873282f9f3f96482c933a55`.
A suite-trained PGO+LTO binary was built from the same source tree (SHA-256
`32f6916f252b1c48a8ff0bf90587a59ee3714cdde796543295a613f0670c7d35`),
but **no full population was run** on this failed source.

Ten one-game Release controls use the published fresh block's exact job
settings and candidate flags. Hydras 1541284 improves from A T7 to its
original T6/digest. Hydras 1541164, two Landfall losses, one Cyclone loss,
three Hinata losses and two Blood Sun losses created by the fixed reserve
return to their original win turns and digests. These selected passes do
not close the deck deficits.

The additional Blood Sun 1541895 control fails on **the same binary**:
reserve `0` is the published T4/digest `9c30b170b1df16c8`, while bounded
reserve `10` is T5/digest `7f0c201d0f880f69`. Neither control prints a
forecast divergence. The print-only trace shows two reserve cuts, both
after the remaining budget reached zero: T1 scanned 27/31 bases with four
known slots; T4 scanned 153/169 with 16 known slots. The numerical bound
therefore cannot preserve all useful base lines. This source is rejected
without a full 69-deck run. A follow-up private source adds the necessary
`Remaining() > 0` condition and must pass focused and broad screens on its
own; this report makes no claim for it.

`runs.tar.gz` retains all three exact manifests, raw per-game rows,
stdout/stderr and the zero-budget trace. Run `python3 verify.py` and
`sha256sum -c SHA256SUMS` in this directory.
