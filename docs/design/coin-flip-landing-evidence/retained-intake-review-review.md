# Retained source-intake review

Completed 2026-12-11 by Codex, read-only through verification. Archival was separately authorized only in this scratch directory. Root remains the repository integrator and designated same-type backup. No engines, builds, caches, or repository files were modified; archival did not rerun the scanner.

## Completed result

All 69 table-bearing suite decks passed the finite coverage review: 15,608,883 physically possible seven-card bucket compositions and 217,391,742 valid bottom rows. Every current main-list card name is bucketed. All 148 retained suite deck/profile file hashes match current inputs. The source comparison 258a0d682 to 350a4e245 contains no deck-file changes.

The original streaming scanner completed with exit 0 in 348.99 seconds, one Python process PID 2588922, last observed HWM 91,372 kB. Its five reported failures were scanner schema assumptions, resolved by supplemental read-only checks: four old files put max_mull=6 after entries, while Dragonstorm uses max_mull=3 and eight rows. Dragonstorm's complete supplemental scan also verified both terminal keep flags are one in every composition, so autonomous mulligans stop by three. table-results.json records all results, exact compressed-file hashes, failures and resolutions.

scanner-original.sh preserves the exact 2,674-byte original shell/heredoc command, SHA-256 11b6233f2c26efc5bdc9c951243fb588c015524308490dde9a3873283ea6a019. Its original five schema reports are expected when reproducing it; they are preserved rather than silently rewriting historical evidence.

## Historical environment remains unproved

The de914 retained provenance and body/run scripts freeze declared flags, binaries, and inputs but do not independently capture ambient process environment. The live persistent Codex daemon PID 2315867 began 03:13:22 UTC and exposes no MTG variables; scanner child environments were also empty. This supports clean inheritance but does not prove the deleted retained process's historical environment. The six-variable capture at 17:04:58 belongs to actual f66 study process PID 2553863, not the de914 retained process.

Thus the finite table result is complete; a blanket runtime-equivalence/GT-admission claim is still conditional. Establish the old environment from original launch evidence or perform a fresh current 767-key run. Do not restamp old source or binary metadata.

## Minimum follow-up if environment and final-source proofs hold

Beyond the already queued 73 jobs:

| Deck | Additional suite keys |
|---|---:|
| CMC Burn | 7 searched |
| Kithkin | 5 searched |
| Midrange Burn | 9 searched |
| Red Elementals | 8 searched |
| Creature Giving | All 10 after DotH repair |

The first 29 are selected exactly from the retained smoke/regression manifests by the four listed deck paths and job.get("depth") != 0. Their eight d0 counterparts can carry via the no-trials path: LookaheadBottoming is false and keep/bottom selection is pure.

The 767 retained keys divide into 33 suite keys replaced by the queued pool (Coin 13, Extra Turns 9, Hinata 11), 39 additional current executions, and 695 conditioned carries (687 other-table keys plus eight no-table d0 keys). The queued 73 jobs also include quality comparisons; they are not 73 distinct replacement suite keys.

For every execution, require complete physical IDs, matching summaries and FNV digests; inspect each changed game and genuinely audit each searched slower before accepting GT. Old recoveries do not automatically cover changed trial-cache behavior.

## Carry proof conditions

- Exact deck, profile, table, value inputs and profile-resolution path; unchanged declared jobs and flags.
- No exhaustive/value-profile disable or override, no external chooser, and no forced-hand/mulligan variation beyond an explicitly separately proved path.
- KeepFloor performs no search. Treasure Hunt is the sole override and is pure card counting plus definition lookup, so a generic requirement for inherited Undecided would wrongly exclude it.
- Complete table bottoming returns before trial rollouts; the added post-bottom cache clear therefore sees empty caches. Work counters are preserved by clear(false). Scratch-keep must be off.
- New sparse_aspiration defaults true; no suite sidecar/profile overrides it. _pbc is absent from actual profile/value-source paths.
- Buyback-signature repair is input-inert outside Extra Turns (only Walk the Aeons carries the parameter). The added Skerry OR term is already true through the existing default-on terms; selective historical flag overrides must be excluded. Do not carry the old globally failed verifier verdict.
- Hinata provider changes are confined to Hinata; its changed-policy outputs are reexecuted by the queued current pool. Existing f66 joint0 proofs remain narrowly conditioned.
- Outcomes/digests/work streams may carry under proof. Wall/CPU timings retain their actual historical provenance; no current-source speed equivalence is claimed.

## Keep Mana

Keep Mana passed 188,636 compositions and 2,640,904 bottom rows. Exact table SHA-256: d65a6991a5ccfbc8d84fdeb6c30bf4587d9d6e96c6e661e60b42d642c464e36e. Its retained deck/profile/table/value hashes match current inputs. It has no KeepFloor override, no buyback card, no Ponder/Brainstorm pair, no sparse override, and no _pbc path.

Its outcome/unit streams qualify for the same conditioned carry. Existing approved adoption d270b4b34 and cost bc0a8d97e must land once. No artifact regeneration is required or authorized by this review. Historical cost remains historical.

## DotH repaired-source gate

Only Defense of the Heart has upkeep_sac_tutor_creatures in current cards.json, and only Creature Giving among the 74 suite card pools contains it. Rerun all 10 Creature Giving keys after the repaired source is frozen.

For other decks, reconstruct the entire six-file patch and prove empty queue/cursor, false source marker, value-gated keys and unchanged dominance decisions. The new GameState size 1880 to 1912 originally fed ApproxStateKb and could change BpPrefixCacheEntryCap even when DotH fields are empty. Root's proposed accounting correction subtracts the new empty queue/cursor bookkeeping and counts fixed/dynamic storage when queue capacity is nonzero. Fresh GameState construction in GoldFishRunner.cpp:1251 and BatchRunner.cpp:2598 supports zero capacity for never-DotH states; clearing an empty queue does not allocate.

The compiled size assertions and final accounting implementation still require root's current-source verification. Permanent's new marker is expected to fit the existing 344-byte size assertion. No DotH implementation correctness sign-off, final GT acceptance, or timing carry is supplied by this review.
