# Plan signature verification repair

The 2026-12-11 Coin landing gate found 2,687,058 disagreements in 574,624,743 comparisons between the fast production signature and its legacy verifier. The fast builder has keyed Walk the Aeons buyback sacrifice sets since shared commit a78921c85; the legacy builder omitted that key. Normal casts also receive the fast bare `#BB` marker. The existing marker-set checker missed the omission because Browbeat already uses the same marker.

A retained-source PGO replay of Extra Turns, seed1001, physical game0, one shipped-depth game reproduced 324 disagreements in731 comparisons (WIN4,130units). Evidence is in PRIMARY `build/scratch/codex-coin/plan-sig-buyback-witness-de91498a`; input hashes verify before/after.

The repair mirrors the existing fast buyback key in the legacy builder, and mirrors the fast Skerry flag condition. The latter affects selective flag settings; other enabled OR terms made it inert in the default run, so it is not the default mismatch explanation. Production fast signatures are unchanged. Verified Extra Turns outcomes and costs need fresh review; previous whole-suite signature success must not be claimed. Other decks need explicit card-parameter/flag inertness proof.

The checker now bounds the actual fast function and compares CardParams reads and flag readers in addition to markers, action kinds and action fields. Before the C++ repair, it failed on exactly buyback_sacrifice_islands and WfPonderBeforeBrainstormSkerryOrderOn. Afterward it passes. Actual rebuilt runtime verification is still pending; static agreement is not runtime proof.
