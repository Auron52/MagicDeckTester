# Planeswalkers final Codex-play preparation

ROOT owns this plan and its release. Status: **UNRUN; no final identities or resource allocation sealed**. This fills a missing final-profile external-play schedule while the unchanged S3 Triple Triad baseline runs. It grants no engine, build, profile, viewer or reference mutation. The active objective and runtime ownership remain in [the shared handoff](codex-active-state-20261229.md).

Use the authoritative `.claude/skills/claude-play.md` and analyze-deck stages 5d/5h. The same-type driver is Codex. Read each actual main-deck card's scoped `cards.json` definition before playing or judging it; neither this checklist nor card recall replaces that read.

## Candidate schedule

| Partition | Seeds, inclusive | Games | Starting life / opponent heads |
| --- | --- | --- | --- |
| `pw_final16_std_sSEED` | 10710001–10710008 | 8 | 20 / 1 |
| `pw_final16_2hg_sSEED` | 10710009–10710016 | 8 | 30 / 2 |

Each row uses a distinct seed, game index 0 and maximum 8 turns. There is no resampling of a hard seed. A bounded literal search of current `docs`, `scripts`, `test` and `build/scratch/codex-*` preparation found no use of these seeds on 2026-12-30. **Before release, check the complete intended regression/quality/play inventories and seal the literal sixteen rows**; the bounded search is not a complete collision proof.

Use one fresh Codex player per game. Each owner needs the repository-required concrete goal, tracked handoff, verified ownership timer and acknowledged same-Codex backup; add completion and separate two-hour monitoring for long commands. With ROOT and its standby occupying two of four slots, at most two fresh players run concurrently. No inherited development CPU/RAM allocation is assumed valid. Do not start these players before final artifacts and resource admission are ready.

ROOT supplies sixteen matching autonomous rows in **one parent-owned batch**, with games 1, identical seed/index/format, explicit depth 5, budget 20 and maximum turns 8. Preserve per-game logs and full batch output; children do not launch private comparators. If coordinated with the other decks' external-play comparators, keep the Planeswalkers partition and its exact sixteen matches identifiable. This preparation changes neither the amended quality/cost pool nor Triple Triad's separate historical crash-repair obligation.

## Release and reproducibility

Release only after accepted current-source baseline adoption, byte-exact archive, ordinary final-profile PGO and ROOT review. Seal absolute binary/deck/cards/profile/sidecar/dependency paths and hashes, clean source and PGO stamp/training evidence, recipes/environment, literal inventory and resource allocation. Recheck before each frame and after each process. Missing profile, stale PGO or changed identities cannot fall back to Release or profile-absent play. Reject an incompatible `value_play` depth/budget lock rather than silently override the intended depth-5/budget-20 comparator. Preserve the user’s PRIMARY viewer and its active game.

Match mulligans to the autonomous comparator using only its opening hand and complete mulligan sequence, including physical bottomed-card identities/order. Keep its main-phase choices and result hidden until the player seals the terminal game, full replay and archive. Explicitly retain any forced-mulligan reconstruction in replay.

External play uses the sealed binary, explicit deck/cards/profile, `--claude-play`, the row's seed, `--game-index 0`, `--max-turns 8`, `--depth 0 --budget-ms 0`, `--reveal 6`, complete accumulated `--choices` and a unique log directory. Set both format axes explicitly through `MTG_START_LIFE` and `MTG_OPPONENT_HEADS`: 20/1 or 30/2. Seal the literal viewer prompt flags (`--firebreathe-prompt`, `--jitte-prompt` and `--storage-hold-prompt` where applicable); add `--magus-upkeep-prompt` only if the current card/catalog contract requires it. Pin these settings and all side channels identically in replay; no legacy compatibility flags on fresh games. Reveal 6 is partial foresight and must be disclosed.

Select actual emitted index fields, never array positions. Check proposed actions against the real state; enumerated proposals do not certify affordability. Interpret pass/decline for the current decision type. Archive every frame's exact arguments/environment/pins, PID/start, actual exit, resource evidence, raw output, decision/state, choices and side channels. Exit 70 is another decision; exit 0 must contain the terminal result. Record selector drops, impossible execution, protocol/resource/identity failures separately and report them to ROOT. A failed or unfinished game does not count and does not authorize an undisclosed retry.

Replay every terminal game with its full choices and all side channels under identical artifacts/settings. Require terminal result and complete decision-trace equality, explaining any nonsemantic log differences. Seal inventory/hashes and the structured verdict before unblinding the baseline. Compare win round, extra turns and sequence; every legality/state/protocol flag needs evidence-backed resolution. Earlier wins are investigation candidates, not an adopted improvement.

## Dynamic viewer coverage

Run the mechanical viewer auditor first under final identities and fresh resource admission. Current saved `viewer-static-current-source/Planeswalkers.txt` is `--no-sweep` evidence only. There is **no final dynamic UNVERIFIED list yet**. Preserve historical failures; HARD_MISS, SELF_GUARD and DRIVER_FAILURE block acceptance. Build the actual targeted followup list from the final audit, and resolve UNVERIFIED/NOT_FORCED cases with bounded targeted reproduction or an exact manual line. Targeted cases do not inflate the sixteen fresh games.

The following is a scheduling checklist derived from the frozen W4 main deck, its ledger and the current auditor catalog. Recompute it against the final integrated card definitions and registry before release. Record full legal options and offered → selected → resolved transitions, including physical IDs where exposed; merely observing a decision type somewhere is insufficient.

| Choice | Main-deck coverage to obtain |
| --- | --- |
| Bounce land | Selesnya Sanctuary's return choice |
| Dig / selection / decline | Oath of Nissa; Karn +4; Kaya +1; Jace 0; Narset −2, including printed optional declines where applicable |
| Scry | Jace +2 |
| Discard and sacrifice | Liliana +1 and −2, including the applicable own-player choices |
| Targets | Nicol Bolas, Planeswalker; Oko; Ajani; Chandra; Ral; Sorin; Vraska; Karn; Kaya; Jace; Teferi, for each applicable modeled ability and complete legal set |
| Legend keep | Duplicate Oko, Oath of Nissa, Oath of Liliana, Ajani, Ral and Teferi |
| Plan variants | Every applicable loyalty mode, Sorin −X, Liliana's piles, Teferi's “return nothing” and relevant target-player variants |

The actual main deck contains **Nicol Bolas, Planeswalker**, not Dragon-God. Borrowed-lender Dragon-God abilities are broader engine tests and do not become this deck's required coverage. Sideboard-only Ugin adds no main-deck requirement without an established sideboard-play route. Keep the deck boundary explicit when reading the broader implementation ledger.

Acceptance requires sixteen completed fresh games with exact replays/archives, all matching autonomous results, resolved final dynamic viewer coverage and zero unresolved legality/state/protocol flags. Root-cause confirmed engine/card defects through analyze-deck convergence before claiming acceptance. Until then, this plan is preparation only.
