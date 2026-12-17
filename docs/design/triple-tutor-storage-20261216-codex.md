# Triple Triad: compact final tutor runs

Owner: Codex `/root`; authoritative objective/continuity ledger:
`../triple-triad-codex/docs/design/triple-orchard-codex-handoff.md` (sibling checkout).

## Current state — December17,03:13UTC

Source `aaba0cc64f97f0e4d9219aca2d1add76d391763d`, tests
`dd60d1a53190e90b1d28542fb484c6460d554c28` are implemented, reviewed and frozen.
Matching official PGO/LTO images and the three-file source patch are installed
in PRIMARY. The live viewer is preserved. The ledger checkout intentionally
retains its older source; no alignment/reapply/rebuild gate is required there.

Completed evidence:944fresh native cases /3,402,773assertions; bounded30games per
arm with exact outcomes/digests/work/cache charging; original native48 completed
under12GiB (11.49GiB peak); matching official PGO build completed; Windows CI for
exact5f91724b2 and integrated PRIMARY0f6bd455e both passed. Current isolated
Triple viewer opening passed in7seconds, and four correctly configured guarded
human-priority cases passed239assertions. Evidence is under
`/workspaces/MagicDeckTester/build/scratch/claude-orchard/current-recovery-20261216/`.

The subsequent actual standard1000 baseline FAILED at its12GiB whole-process
resource guard, December17 at02:22:43. Peak13,014,011,904bytes, at least96games
completed (slow logs throughgi95); exact failinggi is unknown. Driver626727 and
analyzer626800 are absent, frozen input hashes unchanged, no result/profile.
Independent failure review: `triple-standard-baseline-aaba0cc64f97/failure-reviewed.json`.
The bounded48 proof remains valid; it is not proof all1000games fit memory.
No complete baseline or whole-deck memory-safety claim. Do not install a partial
profile or blindly restart1000. No new source/allocator/search change is selected.

Triple remains playable through PRIMARY Options -> Allow decks awaiting a
profile; its normal picker entry still awaits a real profile. Coin Flip and
Orchard delivery are complete. The explicitly authorized Donate fallback now
has confirmedK18 and a canonical recommend scout running alone on all32cores.
Root remains sole active owner; acknowledged continuity standby is read-only.
Timers, exact process identities/commands, next stages and protected files are
maintained in the authoritative ledger. No viewer runs in this worktree.

## Implementation and bounded verification history

Earlier source21d native48 exceeded its12GiB guard. A fresh-child mmap trace
captured257 allocation stacks. Largest allocation:2,765,586,432bytes, Plan-vector
range insert in MainPreparationPlans emit_end. Reviewed evidence:
`lazy-native-48-large-mmap-stack-21d55dd8cf77/` under the evidence root above.

The implementation compacts already-enumerated, contiguous tutor-choice runs
AFTER all axes and soulbond twins. It retains the first clone as a real base
and stores the remaining exact clones as a lazy fan. Different fields or heap
prices end a run; existing lazy blocks and their real bases are retained. Copy
construction must preserve the prototype heap charge. Full-list entries/order
remain intact; no search candidates or mana choices are added. It runs where
main preparation collects many completed boards' lists.
`MTG_PB_LAZY_TUTOR_RUNS=0` retains the eager representation.

The focused oracle covers eager reconstruction, existing row-fan offsets/bases,
concatenation, full prices, ordering/base remaps, partial selections, hint rotation
and refusal to compact incompatible spare capacities. The5f91724b2 followup
replaces linear Locate/FullOf scans with binary indexing; its oracle uses1,024
families and compares every real/logical lookup against the old linear definition.
Candidate logic, ordering, plan accounting and mana allocation are unchanged.

Actual completed build/unit/pair/native/PGO evidence:
`plan-owned-build-aaba0cc64f97-tutor-runs2/`,
`tutor-development-runtime-pair-aaba0cc64f97/`,
`tutor-native-48-development-aaba0cc64f97/`.
Reuse those proofs; no additional large comparison or native15/48 rerun is needed.
