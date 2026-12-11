# DotH delta: non-DotH carry review

**PASS for completed normal autonomous non-DotH outcome, digest and work-unit streams across this exact source delta.** This is a source-path proof, not a new runtime measurement or GT acceptance.

Baseline: commit 350a4e245, source 24a50160031bf80ac78a1d76aec496159cbafc8e. Reviewed checkout: coin-doth-final at fed9d3f40d025ca6c980bf8ef88d4401f6470326, source c9341c5972c6b74a4d669363dd4b2d8360b70bdf. Source/deck state was clean during the audit. All nine changed source files were reviewed; review.json pins their hashes, unchanged support files, source-diff hash, and all 74 suite card pools.

The old767 ambient-environment gap remains OPEN. This review proves only 24a50160 -> c9341c59. It neither establishes the deleted de914 process environment nor retroactively fills earlier intake conditions. Preserve actual measured source/binary provenance and require complete physical IDs, summaries and FNV/digest checks.

## Why the non-DotH paths remain equivalent

The new queue starts empty, its cursor starts zero, and the permanent source marker starts false. Both normal runners construct a fresh GameState per game through SetupGame; copies of a never-DotH state have an empty, unallocated queue. The new queue has no reserve site. Thus prior DotH games cannot donate capacity or marker state across pooled jobs.

All 74 current mainboard-plus-sideboard pools were inspected, covering 767 retained suite jobs. Defense of the Heart is the only database card with upkeep_sac_tutor_creatures, and Creature Giving is the only pool containing it. Ordinary copies/tokens remain within these pools; passive scheduled opponent spawns do not add DotH. No manifest has forced-card/custom-opponent overrides.

Five Colour is the important exception to a simple false-gate argument: Garth sets deck_has_sac_tutor true. However Garth's enumerator and executor both permit only Disenchant, Braingeyser, Terror, Shivan Dragon, Regrowth and Black Lotus. None creates DotH from outside the closed pool. Regrowth returns an existing owned card.

BeginUpkeepSacTutor returns immediately for false-gate decks after clearing an already empty queue and writing an already zero cursor. For Five Colour it scans, but CreatureCount reads only type bits/is_animated and the new Lookup(name) is an immutable interned-map lookup. It does not write Card::m_def, emit logs, charge work, or warm search caches. No source is found, all markers stay false, and no queue allocation occurs.

The empty PerformUpkeepSacTutor branch deliberately preserves the legacy late LookupCached scan of every active-controlled permanent, in the same board order and including def_absent objects and token/unknown misses. This is essential because the derived m_def pointer participates in Card's default equality and therefore complete-board memo equality. Both paths leave identical m_def values. The pin reset moves across only these derived-pointer fills; no state-dependent callback or chooser observes that ordering. The unchanged SearchPutTriggerScope queues no events in either no-source path.

Every new signature/key fragment is guarded by nonempty queue or true marker. Added dominance, folding, legend, landfall and twin restrictions therefore do not fire. Route signatures, board signatures, enumeration fingerprints, simulation/physical keys and diagnostic state strings retain their prior content. New fields compare equal at their defaults.

ApproxStateKb restores the old size base when queue capacity is zero: expected 1912 - sizeof(vector) - sizeof(cursor) = 1912 - 24 - 8 = 1880. It then adds the same old container capacities and unchanged 344-byte Permanent size. Consequently the prefix-cache KiB estimate and entry-cap rounding remain unchanged. Current compilation must verify the layout assertions; that build is root-owned. No other play-side sizeof(GameState) channel was found. The new SimulationKeyForTest accessor does not alter production paths.

The CMake delta adds test_doth_axis.cpp only to mtg-regression-test; it changes no engine target or engine compile flags.

## Scope and remaining gates

Allowed: carry actual completed baseline-source non-DotH outcome/digest/work streams at identical jobs, flags, card pools and sidecars to this exact final source, retaining their old execution metadata.

Excluded:

- Creature Giving and any other state/card pool that can produce DotH.
- DotH implementation correctness or adoption.
- Timing, speed, memory-footprint or completion equivalence under a physical RSS cap.
- ManaOracle checker diagnostic/cap/cost streams: BoardBytes still sees the larger GameState. Ordinary carry requires that checker off.
- Custom/external injected states, whole-suite detector sign-off and final GT acceptance.

No engine, build, test or long verification process was run for this review. Root's ten exact Hinata controls are separately queued and are not claimed complete. Source-path review is complete; current build/layout checks, those controls, physical-output checks and final admission remain root-owned.

Only this directory's review.md and review.json were written. Root remains the integrator and designated same-type backup.
