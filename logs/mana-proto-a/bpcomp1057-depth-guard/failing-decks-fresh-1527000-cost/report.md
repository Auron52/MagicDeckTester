# Cost of A on fresh Dragonstorm and Goblins

Derived from the complete 5,000-paired-seed-per-deck candidate archive.
Its nine-file SHA receipt, all 10,000 paired game rows and archived
per-job CPU totals were verified. Both decks use shipped play settings.

| Deck | A/original CPU | A/original units | Unit changes | Digest changes | Turn changes |
|---|---:|---:|---:|---:|---:|
| Dragonstorm | 1.17783 | 1.02903 | 294 | 144 | 0 |
| Goblins | 1.18400 | 1.00605 | 578 | 1 | 0 |

The CPU increase is larger than the deterministic-unit increase
on this focused sample. Units are the search budget currency, not a
complete instruction count, so this comparison does not isolate one
code site or estimate the composite change's incremental cost.
The unchanged win turns do not show that A has no useful lines
outside these sampled seeds. No shared default changed.
