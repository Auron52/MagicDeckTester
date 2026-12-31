# Cipher handoff to its original deck agent — 2026-12-31

USER request: “For Cipher if you have work other than the viewer there I would recommend pushing a handoff for the original agent that worked on that deck and I'll let it know.”

This hands Cipher's existing deck-analysis follow-ups back to its original agent. Our current team has no unfinished non-viewer Cipher implementation or analysis run in flight. We retain the viewer work and the separate shared-source integration described below. Read `CLAUDE.md` and the repository instructions before resuming.

## Current deck and original ledger

- Start with `docs/design/analysis-Cipher.md`. Its original analysis and landing chronology is stale; do not treat its early 61-card numbers or “local commits only” status as current facts.
- Current list is **60 cards, no Venomthrope**. Deck SHA256 `f4c48b9c9177061760a3d9ea61c29a0fc628f87fa9c524f07a356107f6dbb930`; current baseline profile SHA256 `d5b4d575afd266f49aa9c00b9b6b6ff50bf81b204c69b0372d28378874ebaad6`. Profile-generation commit `c411a9dbfd` and list change `a0a9fabfc5` are in the current primary history.
- The ledger records the USER-approved cast order, per-turn second main and artifact-copy policy. Preserve those rulings; do not turn an unsuitable order off.
- The ledger records “No mulligan profile or value leaf (USER 2026-12-25).” Discard/bucket drafts are not approval to change those policies. Preserve the current rule and any later shared sequencing constraints unless the USER changes them.

## Non-viewer follow-ups for the original agent to reconcile

These are the original ledger's limitations, not newly reproduced failures or newly assigned speculative features:

1. **Fourth and later Stolen Identity combat-copy target.** The ledger says the fourth copy falls back to the first target because `kCombatDigMaxOrdinals` is 3. Current `src/core/SpellEffects.h` still declares 3; `src/ai/TurnSolver.cpp` caps the copy-target shape there; `FireCombatDamageCipher` in `src/core/EffectHandler.cpp` consumes the pin and clamps an absent rank to 0. Reconcile this with the repository's searched-decision requirements and the prior sweep's unexercised four-copy case. Any fix should include actual reachable-state coverage and the normal decision/quality verification.
2. **Two recorded rules/model limits.** The original ledger lists stale cipher links if a host leaves and is recast before another encode, and executor/rollout disagreement for a non-draw cipher card cast from the graveyard. It classifies both as unreachable with the shipped list. Recheck that reachability and disposition before treating either as a new deck blocker. Current `PruneCipherLinks` is still called while encoding. This handoff does not claim new reproductions.
3. **Close the original analysis/landing record.** The ledger's last original landing checkpoint was 2026-12-26, with EDF smoke/regression reconciliation and Windows/queue follow-up; an earlier checkpoint says the 60-card Cipher tiers and deck gate passed. Reconcile against actual later commits, accepted rows and CI before rerunning or reaccepting anything. Historical 61-card results are superseded. No new tier, cost, profile or cleanup-policy run was started by our viewer fixes.

Growth-Chamber-only keeps and expensive generic bottoming are documented existing policy behavior, not new authorization to create a keep table. Do not silently reopen the USER's no-profile/no-value-leaf ruling.

## Changes already completed here — preserve rather than redo

- `98bc291f16`: encoding host/decline display, persistent encoded names, visible Reservoir lifegain and explicit human Reservoir activation/target. Human mode no longer auto-fires; autonomous lethal firing retains its existing policy. Exact-50-life state-based loss is covered.
- `275f950069c9cff966b4ddf67dc3e8bdad0f4347`: saved `logs/play/rejections/Cipher_cod_s2_gi1_t5.json` was a Hands of Binding cast with no opposing creature. Fixed CheckLine's payable-but-illegal fallback; single illegal casts now report the missing target, while unverified compound paths stay unsupported. This did not change enumeration or cast order. Full details and actual verification are appended to `analysis-Cipher.md`.
- `a1a8ad2b7584809016405a9c8d378fdfa937ee90`: combat-copy Last Thoughts draws appear in History; encoded card art stacks on its creature like Aura attachments, retaining duplicates and hover previews. Engine change is observational: report actual draws to the viewer sink, without game-state/digest/RNG changes.
- Cipher references Seed 2 and Seed 3 were preserved/pushed in `03a4995f58`; Seed 1 was already preserved. All **three** replay exactly with the latest fix: Seed 1 wins T7, Seed 2 loses, Seed 3 wins T5. Seed 3's T4 post-main history records Hidden Strings exactly once.
- Latest focused checks: 17 Cipher unit cases/506 assertions, 4 human cases/294 assertions, real client attachment checks, all 49 decision surfaces, and line-builder checks passed. Exact receipts: `build/scratch/codex-cipher-history-20261231/REFERENCE-REPLAY.json`, `build/scratch/codex-root-reload-20261230-2015/VIEWER-CIPHER-HISTORY-20261231.json`; summarized in `docs/design/codex-active-state-20261230.md` under “Cipher draw history and encoded card images”. Local scratch evidence is not itself promised to be in Git.

Old ledger statements that human encode always happens, Reservoir always auto-fires in human play, or combat-copy draws never enter history are superseded. Preserve the user's references; never delete, move or repair them to fit new code.

## Coordination with the ongoing shared pipeline

`docs/design/codex-active-state-20261231.md` is the current entrypoint. `/root/reload_backup` is the sole active repository/build/runtime owner; `/root` is an independent reviewer and owns the existing primary viewer collector. A guarded Triple Triad baseline is live, with Planeswalkers and the remaining shared verification/landings still queued. Coordinate box use; do not launch a second large job.

The frozen `.claude/worktrees/prepared-tutor-storage-20261230-codex` remains at source `cf8d140d37625987f0d66c3a0689b580103c3cf5`. Our team will preserve the accepted whole baseline archive, adopt exactly three profiles, then integrate **only the exact four-file observational a1a8 patch** in a separate commit before actual combined-source checks and final five-profile PGO. That shared-pipeline integration remains our responsibility; it is not unfinished Cipher deck analysis handed to you. Do not edit that worktree or active runtime recipes, configs, profiles or builds. Develop proposed Cipher changes separately and coordinate integration with the owner so the frozen source/provenance is preserved.

The viewer stays in PRIMARY at http://localhost:8080, latest engine for fresh games, automatic benchmarking OFF. Preserve unfinished-game engine pins and references. Viewer follow-ups remain with this team; do not restart/reload the viewer as part of deck-analysis reconciliation.

Prepared from read-only ledger/current-source inspection at 2026-12-31T05:40:36.526270+00:00. No engine, profile generation, tier or new analysis was run for this handoff.
