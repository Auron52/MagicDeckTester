# Donate frozen-source readiness — 2026-12-14

Donate has no newly identified correctness blocker to the authorized fallback artifact workflow on frozen source tree `c9aec00fb0c0af967049a904d9ab6256edc08f6b`, after CMC Burn. Retain its shipped policies. The final documented admission is **2.33× Hinata**, superseding the earlier 1.57× result. This targeted review reuses completed evidence; it does not claim fresh runtime checks, new timing, or exhaustive equivalence of every engine state.

## Inputs and source applicability

The original completed verification is recorded in `ad0e318b28c1ec370aa921d771eb34a288c5d0a8`; the later final isolation and matching suite acceptance is `1261c7c08777ea809b525790ce962fbee7a34786` (source tree `ddbd8b0975404df0a0ccc3b96339f7b54979b6c1`). Use 1261 as the source comparison baseline, rather than treating its earlier findings as current unresolved failures. The current reviewed source-c9 checkout base is `3150d191708301bed16c09f4d2af2ea1a1eaf482`.

Direct comparisons from 1261 to c9 establish:

- All 22 Donate card definitions, including parameters and the approved Dig bracket notes, are identical.
- The decklist and baseline profile are identical. Their SHA256s are respectively `4f0015e563a3dabd5691a03f2452c3b40d9616be7af6322a533ef533818ec9c0` and `918e1627a34b169f19fb912229611088d78193c12a06f7c3b2d570e9fbc52c72`.
- The complete `DonateProvider` declaration is identical (6,947 bytes), as is the entire implementation tail beginning at `DonateProvider::RestrictDonateTargets`, including Donate bucket helpers (55,385 bytes).
- The ten `references/Donate/*.json` blobs match `origin/phase-1-2-deck-analyzer`. Originals were not touched. The registered deck directory has only `Donate.cod` and `Donate.profile.json`, with no keep/raw/value/journal artifacts.

There are nevertheless real generic changes across 33 source files. Targeted review covered routing/new provider hooks, phase handling, draw/game termination, continuation/cache isolation and human cantrip advice:

- New Coin, Buyback and Modern Auras routing signatures do not replace Donate's existing Persecutor or Donate-plus-Illusions signature. Its autonomous policy implementation is unchanged.
- The new horizon main-1/main-2 folds require provider opt-ins that Donate does not override. The new root put-back rank-wave levers default off. Existing Donate Brainstorm/Dig restrictions, phase/order settings and upkeep policy remain those already measured for landing.
- The generic runner's Persecutor second-main and Donate trait setup are retained. New runner changes since 1261 concern Coin commentary and Anvil cost-reducer detection; Donate has no Anvil.
- Shared payment, observer/continuation and failed-draw handling changes prevent a blanket source-equivalence claim. Current-source smoke and targeted scenarios below cover the actual tested inputs; they do not prove every possible state.
- Search-backed Ponder/Preordain/Brainstorm recommendations are human-viewer defaults behind `--search-defaults`. They value answers on eight paired blind executor samples and change the static recommendation only with paired t >= 2. They do not replace autonomous Donate policy. The ledger records unchanged full smoke, 50 paired reference replays across five decks, Donate 10/10 with the flag enabled, and `test/search_default_check.py` PASS. The later Coin manual count/counter controls are separate.

The open viewer tie-fallback preference (generic default versus Donate keep buckets) is a user-facing recommendation choice. It is not read by artifact generation and does not block it. No default was changed by this review.

## Completed correctness evidence and limits

The [Donate analysis ledger](analysis-Donate.md) records full 22-card coverage/cost/field and provider-policy checks, d3/d5 mismatch sweeps (two seeds ×60 games at each depth), a 40-game viewer decision surface sweep, and 15 Codex-play games. The sweep's upkeep allocation bug and human Donate-target default were repaired before the recorded final verification. The invariant driver's missing recognition of the already-wired `echo` prompt was also repaired; its focused eight-game rerun completed 376 decisions with integrity, determinism and progress checks holding. Four repeated-menu advisories were handled by the existing pass rule. Historical full unit verification passed 4,781 cases; the 10,806-game overnight entry set was inspected and accepted.

Later 1261 isolation fixed collateral lookup/budget-observer effects. It retained all Donate win turns while accepting five same-turn smoke line changes and 16 same-turn regression changes, with legal alternate cantrip/land/fetch/Dig paths recorded in the ledger. Its **final pooled six-worker regression cost** was Donate 13,388.692 versus Hinata 5,748.407 core-ms/game, **2.33×**, below the pinned 3× limit. The earlier 12,617.783 /8,058.760 =1.57× measurement appears near the ledger's top but is superseded by this later isolation result. Neither is a fresh c9 timing claim or an overnight generation projection.

The source-c9 landing receipt `/workspaces/MagicDeckTester/build/scratch/coin-viewer-controls-20261214/landing2/validation.json` records the official Release build and **303/303 smoke configurations PASS**, completed 13:40:48 UTC. The engine SHA256 is `a939463ee45ac9c74e3431cea1e74813b6a5192989a97bb03dd8c439d9ba0a33`; analyzer SHA256 is `89a4d0b7758a98f50225b85719fee517882e4b9cc6063481d79cb4bcabe8c0cc`. Its actual `full_smoke.log` passes all 13 Donate scenarios (delve/look-take, Illusions upkeep/combo, Persecutor lock/breakers, Puca exchange and deferred-land main2 fixture) and these four cells against **current accepted GT**:

| Cell | Games | Mean win turn | Play digest |
| --- | ---: | ---: | --- |
| solo d0, base1001 | 1,000 | 8.0710 | 47316bc8958f4c65 |
| solo d3, base1001 | 10 | 5.2000 | 230049776ea90da8 |
| solo d5, base1001 | 40 | 5.4000 | e3f12e8e4bb9a47c |
| 2HG d5, base1001 | 20 | 7.0500 | a8522ba0412837d5 |

Thus 1,070 actual current-source games cover d0/d3/d5 and both formats. All 24 committed Donate `.wins` files compared between 1261 and the current accepted tree preserve all **13,017 win turns**: smoke 1,070, regression 1,141, overnight 10,806. Only six d0 play digests changed: smoke gi123/699 and regression base2002 gi5/444/798/999. They were accepted in the later pooled Coin/shared-payer landing `a92f296d177a40b65298fb63f1ad8f027c370b4a`; searched Donate fingerprints remain unchanged since 1261. This report does not assign a more specific per-game mechanism than that recorded acceptance.

The current d0 smoke digest is intentionally `47316bc8958f4c65`, replacing 1261's `9e3f1685b5790c15`; do not describe current smoke as matching the older digest. Historical overnight/verifier/unit evidence is not a fresh c9 rerun. Static runtime/network SKIPs are not converted to passes, and the Coin-only strict reference replays are not counted as fresh Donate evidence.

## Historical diagnostics that do not justify a new blocker

The full cast/ability ordering and main-2-only restrictions remain off after measured quality losses, as permitted for landing. The documented main2 T5→T8 case recovered T5 at b200 and was diagnosed as shallow/budget-limited search, not an absent legal line. The later requested order review remains follow-up work; do not silently enable either restriction for generation.

For the no-win leaf tie-break, the 81-block sample had opposing half results and prompted the prescribed larger fresh sample. The disjoint 162-block, 1,620-pair PGO check favored the shipped default by three net turns and reported KEEP THE DEFAULT (ON). A separate unlimited-budget replay of seed13,700,001/gi1 produced no terminal result before being stopped; the bounded replay also yielded no result. Its structural recovery is **inconclusive**. It is neither a recovered line nor a proved deleted win, and does not establish a new confirmed engine defect. Preserve that limitation without discarding the completed paired PLAY evidence or inventing a new mandatory diagnosis before the authorized fallback.

The user's accepted passive-opponent nonpayment of donated Illusions upkeep and Dig goldfish simplifications remain recorded assumptions. No new card deferral or rules waiver is introduced.

## Exact remaining standard stages

After CMC's current priority workflow, root may proceed without another permission question. Keep one committed, clean source-c9 generation checkout and native `decks/Donate` paths; source/card/list inputs must stay frozen during generation. Finish the queued matching official PGO+LTO build, verify its actual source stamp and binaries, and give each timing/generation stage the box alone under the shared big-run lock. Use completion waiters, utilization checks and the separate required status timer.

1. `python3 scripts/mullgen_finalize.py 'decks/Donate/Donate.cod' --write` measures/writes the one-time generation depth/budget and K. The existing baseline profile has no `mull_gen_depth`, `mull_gen_budget_ms` or `expected_buckets`; do not regenerate its baseline merely to repeat analysis.
2. Run the matching PGO analyzer's separate `--gen-mulligan recommend` scout with the attached profile at those measured settings. Inspect its overnight projection and slow cells; preserve its reusable cache/journal. The 2.33× admission ratio is not a duration estimate. `mullgen.sh run` screens missing settings but does **not** automatically run this scout.
3. `bash scripts/mullgen.sh run 'decks/Donate' fast` generates and performs its existing keep/bottoming A/B, regression and artifact adoption gates. Preserve evidence/journals if a gate fails; actual measured gates decide adoption. A value leaf is a later serial stage after mulligan adoption.

No extra full baseline analysis, repeated Codex-play sweep, fresh full verifier or ad hoc tier is added without an actual new defect. Fresh PGO completion, settings/K, scout/projection, generation and artifact adoption remain **UN-RUN by this review**. Suite membership and historical final admission are existing evidence, not checks rerun here.

## Continuity handoff

Owner: Codex `/root/cmc_frozen_readiness`; separate scoped goal is report review/commit/push/delivery. Worktree `/workspaces/MagicDeckTester/.claude/worktrees/cmc-frozen-readiness-codex`, branch `wip/cmc-frozen-readiness-codex`, starting clean HEAD `d0c7bfe4ea3380b7f4e8da052a7454c575935b4e`. Only this new report belongs to this task. Prior CMC report and every PRIMARY/Coin/Triple/combined/Orchard file/process remain with their owners. No engine/build/settings/scout/generation was launched; no card, profile, reference or GT file was changed.

New scoped goal and initial tracked handoff `f65b9b9ac` were created/pushed before substantive review. Existing same-type `/root/continuity_backup` acknowledged coverage. Timer PID164364/session82489 reported READY at15:45:33 UTC, with 29-minute checks; observer cell32/session94355 reported READY and remained active. No long process was launched, so no separate two-hour run timer was needed. Closed-conversation autonomous wakeup is unavailable; the scoped turn stays active through completion. Stop only this task's timer/observer after delivery and complete only its goal; root's broader goal remains active.

Current stage: COMPLETE. Final report commit `ed8160409` was pushed and delivered to root. Own timer stop requested at 2026-12-14T15:48:56.568208+00:00. Root's next Donate action remains the serial matching-PGO → alone-box settings/K → separate recommend scout → canonical fast generation sequence after CMC. No new source fix or repeated correctness ritual was identified as necessary first.
