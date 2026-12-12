# Validated source components, report §§91–92

Current receipt: `validated590.json`. The final combined source is
`c7d647c2e`, src `73a7c1822fe67320d053ff2d886ca48af1bd9c1a`.
Cache correction `bb2f19781` and optional cycling priority `c7d647c2e` are
separate commits. The priority defaults off; there is no adoption.

Final589 passes all 4,846 unit cases, the 464-game cycling screen and the
188-game default-off control with zero board/enabler cache mismatches.
Every control outcome/fingerprint is unchanged; one A work count decreases
by 102 units. See the receipt for exact binary and source-file hashes.

The folder also retains failures. Gate571 exposed 505 live cache mismatches;
fuel-only cache581 left equipment mismatches; verify586 left four charge
mismatches. Unconditional tail577 fails the historical 11504307 T7 backup
combat win even at d8/b0. The corrected funded condition preserves it.
Red578, red584 and red587 show the pre-fix dependency failures.

`fluct573-scope.json` is a prepared larger measurement, NOT a result. All
other local runs here use Release for development verification. They are
not balanced CPU comparisons. The source-matched PGO build and larger fresh
sample follow separately.

Raw full output remains in
`/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/`.
Selected full game traces and all final control/screen outcome/unit files
are preserved here. The frozen executable paths are in the receipts; no
binary is committed. Runners deliberately refuse to overwrite their frozen
outputs: use a fresh scratch prefix when reproducing a measurement.
