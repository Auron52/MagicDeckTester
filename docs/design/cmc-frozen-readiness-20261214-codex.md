# CMC Burn frozen-source readiness — 2026-12-14

CMC Burn has no newly identified correctness blocker to proceeding with the authorized mulligan workflow on source tree `c9aec00fb0c0af967049a904d9ab6256edc08f6b`. Its historical analysis remains useful evidence, supplemented by the already-completed current-source smoke. This is a targeted source/evidence review, not a claim that every intervening engine change is byte-identical or that new runtime checks were performed.

The next work is matching PGO completion, then an otherwise idle box for the measured generation setting/K stage, the separate `recommend` scout/projection at that setting, and finally canonical generation with its adoption gates. Do not repeat the baseline analysis or the full correctness workflow solely because the source hash advanced.

## Frozen inputs and review scope

The original landing is `f55db197d283f14414f54375e8dfd43466aa7fab` (source tree `91b7f7e219bb19bd20fd747ed576771981382708`). The reviewed current source is `c9aec00fb0c0af967049a904d9ab6256edc08f6b`, carried by Coin branch base `3150d191708301bed16c09f4d2af2ea1a1eaf482`. Documentation and protocol-checker changes after that engine freeze do not alter this source tree.

Direct object/file comparisons establish:

- All 24 CMC Burn card definitions, including their parameters, are identical to f55.
- The decklist and baseline profile are identical to f55. The profile retains the measured `curve_check: none`, `min_playable: 1` policy.
- The complete `CmcBurnProvider` class is identical. It still searches fixed-burn targets, prunes inert zero-target Kaboom!, and explicitly declines an unproved round-aware no-win certificate.
- All ten `references/CMC_Burn/*.json` blobs in this checkout match `origin/phase-1-2-deck-analyzer`; their originals remain untouched. The registered deck directory currently contains only its decklist and baseline profile, with no keep/raw/value/journal artifacts.

Input SHA256s: decklist `0a2bc7805ba91186dc7d98f65fde88b888155c569d68b53f7f0ee5114343c165`; profile `9da22950d036112273b2b430062dd2458254f00ca1a83968e7e4368bc5c70e72`; current complete cards JSON `3f4052bb8d0354098b833cc1e23d4694405b4b47179dd99d6889992a02034748`.

The intervening source difference is substantial (44 files), so the unchanged provider alone is insufficient. Targeted review covered provider routing/new hooks, convoke, draw/game termination, mulligan/cache isolation, generation equivalence discovery, and relevant new mechanics:

- New Creatureless Burn, Donate, Coin Flip, Buyback and Modern Auras routing signatures are absent from the CMC list. CMC retains its original routing signature.
- New provider opt-ins for Orchard responses, selected-prefix restrictions, buyback pruning and horizon grade-inert folds are not enabled by CmcBurnProvider. Generic delve ordering and Donate's inert-card equivalence exclusion do not apply to this pool.
- Autochthon Wurm's existing convoke path remains applicable: the new live-dork inclusion is human Sprout Swarm specific; the added Sprout arrival count is zero in this list.
- Shared payment/cache/observer and failed-draw termination changes are real generic changes. The latter prevents continuing after a failed draw; it is not a new CMC-specific simplification. They are covered on the smoke inputs by the current-source evidence below. This review does not claim exhaustive state coverage.
- The final viewer changes alter Coin-specific manual count/target menus and counter display. Their browser/Coin-reference proofs do not count as fresh CMC runtime verification.

## Evidence that already exists

The authoritative [CMC analysis ledger](analysis-CMC%20Burn.md) records full card coverage/cost/field audits, repaired Calibrated Blast flashback targeting, zero flags in the repeated 120-game depth-5 fidelity and 120-game depth-3 nonconvergence arms, eight guided invariant games, and 15 Codex-play games with zero unresolved legality/state flags. It also records accepted smoke/regression/overnight tiers and same-run admission cost **0.80× Hinata**. These are historical completed checks, not new-source reruns or fresh timing claims.

The source-c9 landing receipt at `/workspaces/MagicDeckTester/build/scratch/coin-viewer-controls-20261214/landing2/validation.json` records an official current Release build and all **303 smoke configurations passing**, completed 13:40:48 UTC. Engine SHA256 is `a939463ee45ac9c74e3431cea1e74813b6a5192989a97bb03dd8c439d9ba0a33`; analyzer SHA256 is `89a4d0b7758a98f50225b85719fee517882e4b9cc6063481d79cb4bcabe8c0cc`. Its `full_smoke.log` explicitly passes these CMC cells against the **current accepted GT**:

| Cell | Games | Mean win turn | Play digest |
| --- | ---: | ---: | --- |
| solo d0, base 1001 | 1,000 | 5.7850 | e188409ebb2b94d3 |
| solo d3, base 1001 | 50 | 4.5200 | 6c6f06f6fd77c43f |
| solo d5, base 1001 | 100 | 4.4500 | 3b1bbc2e68e7b596 |
| 2HG d5, base 1001 | 25 | 4.6400 | c17bd34e567c6b2e |

These are 1,175 actual current-source games across d0/d3/d5 and both formats. No CMC slowdown or new expected result is hidden by the aggregate: the full smoke reports byte-identity with current accepted GT, not an acceptance of newly changed outcomes.

Comparison of all 25 committed CMC `.wins` files between f55 and the current accepted tree retains all **13,800 per-game win turns** (smoke 1,175; regression 1,425; overnight 11,200). Three play digests changed without changing their win turns:

- Smoke d5 base1001 gi91 stays T5. Commit `bbf3c52d454f31fa4020f5332ed4fe763cfdd560` explicitly attributes the changed first land choice to the post-mulligan search-cache clear; disabling that clear recovered the original digest. See [the Storage landing attribution](storage-lands-valueleaf-handoff.md).
- Regression d5 base2002 gi83 stays T6 and base3003 gi42 stays T5. Their digest changes were accepted in `a92f296d177a40b65298fb63f1ad8f027c370b4a`, the pooled Coin landing smoke/regression acceptance. This review does not invent a more specific per-game mechanism than that recorded acceptance.

Thus the current d5 smoke fingerprint is intentionally different from f55's `c3da6f44c03b0005`; the current smoke correctly matches `3b1bbc2e68e7b596`. The historical overnight files are retained evidence, **not** a fresh c9 overnight run. Existing Coin scenario/browser/ten-reference proofs are also separate from CMC evidence. No current-source full C++ unit-suite result is asserted by this report.

The historical leaf tie-break check changed zero of 1,200 paired games. That is a no-effect observation at that sample, not proof that the lever binds or a new measured opt-out case. The documented seed92006 Codex T7 versus searched T9 Kaboom!/Shadow line is a legal search-quality improvement candidate: both target choices are exposed and state transitions were correct. Neither finding is a newly demonstrated correctness failure that requires blocking this existing deck's artifact workflow.

## Remaining launch sequence

Root retains ownership and the user's authorization; no further user approval is needed. Use the selected committed, clean source-c9 generation checkout, preserve its native `decks/CMC Burn` layout, and keep source/card/list inputs frozen throughout. The queued official named Coin/CMC/Donate PGO must actually complete with a matching `build/PGO/SRC_TREE`; no stale stamp copying or Release fallback for these long stages.

Once Orchard and other engine/build work have released the box, run these serially under the shared big-run lock, with completion waiters, utilization checks and the required separate status timer:

1. Measure and write the generation setting and K using `python3 scripts/mullgen_finalize.py 'decks/CMC Burn/CMC Burn.cod' --write`. The baseline has no recorded `mull_gen_depth`, `mull_gen_budget_ms` or `expected_buckets`. This is the existing one-time settings stage, not baseline profile reanalysis.
2. Run the analyzer's `--gen-mulligan recommend` scout at those measured settings, using the matching PGO analyzer and attached profile. Inspect its overnight projection and slow cells. This scout is a **separate step**: `mullgen.sh run` screens missing settings but does not automatically run `recommend`. Do not infer fit from the historical 0.80× admission cost. Preserve the scout's reusable journal/cache.
3. Run `bash scripts/mullgen.sh run 'decks/CMC Burn' fast`. The driver reuses an already-recorded setting, checks suite membership, generates, and performs the required keep/bottoming A/B, regression and artifact validation/adoption gates. Let those actual results determine adoption; preserve journals and reports on failure.

The current `scripts/mullgen.sh` SHA256 is `ec6f1973355e2ee319a43f716ee92292ae61251857b7e5e4a7042dabef5520a7`. The suite membership and historical cost gates are already documented PASS; this audit did not rerun them. No separate repeated full verifier, Codex-play sweep, reference replay or overnight tier is added as a precondition without an actual intervening defect. Generation settings/K, scout/projection, fresh PGO, artifact generation and adoption remain **UN-RUN by this audit**. Value-leaf generation follows successful mulligan adoption as a later serial stage.

## Continuity handoff

Owner: Codex `/root/cmc_frozen_readiness`; scoped goal is report review/commit/push/delivery only. Worktree `/workspaces/MagicDeckTester/.claude/worktrees/cmc-frozen-readiness-codex`, branch `wip/cmc-frozen-readiness-codex`. Only this new report is owned here. Root and other agents retain all Coin/Triple/combined/PRIMARY/Orchard files and process ownership. No engine/build/settings/scout/generation was launched and no reference or GT file was changed.

Shared same-type `/root/continuity_backup` acknowledged coverage before substantive review. Own 29-minute timer PID159622/session66962 reported READY at 15:29:28 UTC; observer cell12/session64669 was verified active. No long process was launched. Closed-conversation autonomous wakeup is unavailable; this scoped turn stays active through commit/push and delivery. Initial tracked handoff commit `d61b73c33` was pushed before review. After delivery, stop this task's timer/observer and mark only this scoped goal complete; root's broader objective remains active.

Current stage: COMPLETE. Final review report commit `ebec01f47` was pushed and delivered to root. Own timer stop was requested at 2026-12-14T15:34:54.461153+00:00. Exact next root action: finish queued matching PGO, then the serial alone-box settings/K → recommend scout → canonical fast generation sequence above. No additional source fix or correctness rerun was identified as necessary before that sequence.
