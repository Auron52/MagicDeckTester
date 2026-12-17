# Two-tranche depth-one wave scheduling probe

**2026-12-17.** Private source `af1898beaf7515aa8d21dbd4b5f8bf592bfd0058`
(`src` tree `c6dc048573bae8eb6d8483f431deae500b4950af`) adds a default-off
`MTG_MANA_WAVE_TAIL` comparison flag. It keeps the base-plan order, but scores
deferred breakpoint waves for the already-scanned prefix before the final
one, three or ten base plans. It is a coarse first comparison of the
incremental boundary hypothesis, not the final candidate stream.

The optimized Release binary's flag-off arm exactly matches all seven
previous Stage A `reserve0` win turns, play digests and units. With
`MTG_MANA_WAVE_TAIL=3` and reserve off:

| Control | Prior | Tail 3 | Units, prior → tail 3 |
|---|---:|---:|---:|
| Hydras 1541284 | T7 | **T6** | 77,389 → 76,366 |
| Storage Lands 1542271 | T6 | T6, same digest | 53,978 → 54,002 |
| Storage Lands 1542473 | T6 | T6, same digest | 32,090 → 32,090 |
| Blood Sun 1542373 | T7 | T7 | 75,426 → 77,620 |
| Goblins 1526322 | T4 | T4 | 109,782 → 109,782 |
| EDF 1542488 and Elves 1542919 | T3 each | T3, same digests | 1,171 → 1,171 |

Tail 10 also finds Hydras T6 and keeps both Storage T6 wins; tail 1 does
not repair Hydras. All **34 fresh A-earlier seeds** retain their win turns and
play digests in both tail-3 and tail-10 arms. Their pooled units rise from
283,254 to 285,448 (**+0.77%**) and 286,210 (**+1.04%**) respectively.
These selected rows cannot establish whole-deck quality or CPU cost.

The existing levers do not combine cleanly with this coarse split. Tail 3
plus reserve 10 moves both Storage seeds to T7 and leaves Blood Sun T7.
Tail 3 plus `MTG_BP_DEPTH=2` restores Goblins T3 but returns Hydras to T7.
Combining all three still loses both Storage seeds and Hydras. The root
issue remains the price and admission order of individual base and
continuation candidates; a fixed tranche, reserve, or global depth increase
does not satisfy the controls. No 69-deck screen is warranted for this
failed focused combination.

Run `python3 verify.py` and `sha256sum -c SHA256SUMS` here. The archive has
the exact runners, manifests, binary/source identity and raw `.wins` and
`.units` rows. The private code flag remains off by default; this probe
does not change a shipped decision, ground truth or reference.
