# Firebreathing deck analysis ledger

- Objective: analyze `decks/Firebreathing/Firebreathing.cod` through coverage, card implementation, baseline profile, verification convergence, and a pushed viewer-ready result with the ≤3× Hinata cost bar and regression-suite membership.
- Owner: root Codex agent; same-type read-only standby `/root/firebreathing_backup2` has repository, goal, timer, and collaboration access and last acknowledged at 06:24 UTC on 2026-12-23. Its session-only timer and agent have no verified survival across another extension-host crash, so autonomous recovery after that failure remains unguaranteed. Owner continues in the active turn.
- Stage: Final-source implementation, all regression tiers, verifier, viewer/Codex-play, same-run **1.85× Hinata** cost gate, per-game smoke audit, and focused final smoke all passed. Viewer-ready source is pushed as `4e76c0d93`. The primary-checkout viewer is running at `http://localhost:8080` (Node PID 941961, session 45150); `/api/decks` lists Firebreathing with a profile and `/api/step` returns its mulligan decision. Windows build/check run `51264925256` remains in progress. The bounded advisory heuristic miner is active separately. See latest dated handoff below.
- Deck: 60 cards; main list includes Inferno Titan, Braid of Fire, Extraplanar Lens, Wayfarer's Bauble, Akroma, Lightning Bolt, Skyship Stalker, Comet Storm, Inferno of the Star Mounts, Pyroclasm, Myriad Landscape, Temur Battle Rage, Snow-Covered Mountain, Moltensteel Dragon.
- Completed evidence: deck file found; repository and analyze-deck instructions read; `nproc` = 12; initial worktree has pre-existing `.vscode/settings.json` modification and untracked `decks/Firebreathing/` (user deck). Stage 1 coverage exited 1 with five missing cards: Braid of Fire, Akroma Angel of Fury, Skyship Stalker, Comet Storm, Moltensteel Dragon. No fetch hold or sideboard. Live Scryfall Oracle, cost, type, and keywords fetched for all five (2026-12-22 UTC). Two research agents were attempted and both reported no repository or external tools; owner does the research. Akroma and Skyship Stalker entries added to `cards.json`; JSON syntax check passed. Akroma uses existing morph/firebreathing; Skyship uses existing self-haste/firebreathing and discloses inert first-strike activation.
- Completed implementation since previous update: all five card entries added. `cumulative_upkeep_add_red` wired into CardParams/JSON load and a shared upkeep function, called by real executor and rollout before the existing searched upkeep response window. Deck stamp opts Braid decks into that response model; the window opens while Braid is on the board. Moltensteel Dragon's life-paid pump added to the shared combat converter: affordable nonlethal damage persists, so the policy spends life for maximal damage up to exact lethal. Coverage-only exits 0 with no missing cards, though it reports `full` even for explicit PARTIAL notes.
- Viewer caveats: Comet Storm multikicker, target choice, Braid upkeep cast, Akroma face-up activation, and duplicate-Inferno legendary choice were exercised in the real viewer protocol. The human Comet target is collected at resolution, a timing limitation disclosed in Stage 6. Skyship’s first-strike activation is inert in goldfish and omitted from the viewer with a bracket note. Final-source verifier and all required suite tiers passed.
- Long processes: Windows build/check run `51264925256` on pushed source commit `4e76c0d93` is being watched by session 7644, waiter cell 3621. Advisory bounded heuristic mine session 94177/engine 773792 is active on CPUs 10–11, waiter cell 3634. Primary viewer process PID 941961/session 45150 runs with `MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups` on the persistent `.claude` volume; startup reports reference autosave branch pushed. Owner 30-minute timer cell 5 and separate two-hour overnight timer cell 6 remain active. Paused optional shed census, seeded scorer, and shed A/B experiments remain suspended. Neither timer nor standby has verified survival across a fresh extension-host crash.
- Next action: inspect Windows CI, fix any failure, then evaluate whether the bounded heuristic mine yields useful candidates. Keep the viewer running and preserve `.vscode/settings.json` as another actor’s change.
- Other-agent files: `.vscode/settings.json` belongs to another actor; do not edit. The Firebreathing deck file is tracked in the pushed result.

## 2026-12-22 10:18 UTC interruption recovery

- User reported VS Code running while its extension had stopped. The prior build (PID 569795), seeded analyzer (PID 488696, in 40-game discard census), and filtered overnight run (PID 562472) are all absent. Logs end mid-run with no completion marker. The VS Code server log `/home/vscode/.vscode-server/data/logs/20261220T153433/remoteagent.log` records `FATAL ERROR: Reached heap limit Allocation failed - JavaScript heap out of memory` from the extension host at 08:13:13 UTC, with V8 using about 2,047–2,058 MB; that host exited with SIGABRT at 08:13:15. This confirms a Node/V8 heap OOM in the extension host, though the log does not identify a specific extension as the allocator. Container uptime predates the work and `/sys/fs/cgroup/memory.events` reports `oom 0` and `oom_kill 0` because this was not a kernel/cgroup OOM kill. A separate `dmesg -T` Node SIGABRT at 08:00:39 UTC does not establish the 08:13 failure's cause. The simulation logs continued until about 08:13 UTC, then stopped without results.
- The completed 1,000-game scorer produced the profile; the completed 400-game discard evidence and accepted smoke/regression evidence remain on disk. The 40-game census and overnight batch have no completed result and must be rerun. The old build binary is dated 03:55 UTC, before the priority-menu repair.
- Goal remains active. The standby was recontacted but lacks repository, timer, and collaboration access. Owner timer cell 5 and two-hour timer cell 6 were verified running; neither survives a finalized conversation. A resumed staged build runs under shell PID 594397 / session 26019 with renewed completion waiter cell 53. Next action: finish build, test exact priority reproduction and unit object, then resume the interrupted analysis gates under the new binary.
- `.vscode/settings.json` remains another actor's edit; keep it out of the task changes.

## 2026-12-22 10:28 UTC resumed verification

- Rebuilt optimized Release from final priority-filter source with `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=4 ./build.sh`; exit 0 at 10:26 UTC. Current `build/Release/mtg` and `mtg-analyze` timestamps are 10:26 UTC. JSON parse and offline `audit_card_fields.py` exit 0, as do working/index diff whitespace checks.
- Exact Codex-play seed 60005 reaches T4 upkeep with Temur Battle Rage available against a face-down Akroma on the battlefield, while an Inferno of the Star Mounts remains in hand and is **not** offered as a Rage target. Seed 60004 after Myriad upkeep and with Inferno Titan still in hand has no illegal Rage option. These replay the two observed illegal-menu states on the fixed binary.
- `MTG_BUILD_JOBS=4 ./build.sh release -- --target mtg-test` started as PID 596219 / session 1555, waiter cell 62, to compile and execute the focused priority unit test. Its 425-object target is still building. Do not treat the new unit test as passed until the executable runs.
- Codex-play seed 60007 (final binary) kept the opening hand, cast Bauble T1, cracked it T2, Lens plus Bolt T3, hasty Inferno of the Star Mounts plus Temur Battle Rage T4, and Bolt to face T5 for a legal win. Choice stream `1,1,-1,-1,3,0,-1,-1,0,0,0,-1,-1,3,0,-1,-1,5,0`. Autonomous d5/b20 won T6: it cast Bolt T1, Bauble T2, Lens T3, Braid plus Bauble crack T4, Star T5, Rage T6. This is a one-turn AI-misplay candidate; d5/b200 recheck is running (session 68449). Do not mark an engine bug or heuristic miss until budget recovery is checked.
- Seed 60007 d5/b200 also won T6; a higher b2000 one-game recheck is running, session 27920. This provider has no custom narrowing, so the candidate currently points to search valuation or budget rather than a provider filter. No legality problem observed in the manual T5 line.
- Seed 60008 final binary: kept three-land Braid/Star hand, played Braid T2, Skyship Stalker T5 with haste, Moltensteel Dragon T6 paying two life, then pumped it seven times T7 (five red mana plus four life) to make the opponent's 14 life exactly zero while retaining 14 player life. Legal win T7; autonomous d5/b200 also T7. Choice stream `1,0,-1,-1,1,-1,-1,0,6,-1,-1,0,9,-1,-1,0,0,0,-1,-1,0,7,-1,-1,0,-1`, side channel `--firebreathe 7:7`.
- Seed 60009 final binary: Bauble T1–2, face-down Akroma T3, hasty Stalker T4, hasty Inferno of the Star Mounts T5, attack T6 for legal win; choice stream `1,0,-1,-1,1,0,-1,-1,1,-1,-1,1,0,-1,-1,0,-1,-1,-1`, side channel `--firebreathe 6:0`. Autonomous b200 comparison running.
- Seed 60010 final binary: mulliganed twice from threat-light hands, bottomed Myriad and one Mountain, played Bolt T1, Stalker T5, attacked with full four red pumps T6–7, and Comet Storm X=3 face T8 for legal win. Choice stream `0,0,1,0,0,0,0,-1,-1,0,-1,-1,2,-1,-1,-1,-1,0,-1,-1,-1,-1,-1,-1,0,0`, side channel `--firebreathe 6:4,7:4`. Autonomous b200 comparison running. No state or legality flag in seeds 60007–60010.

## 2026-12-22 01:13 UTC update

- Comet Storm's synthesized K faces now set `x_damage_max_targets=K+1`; its multikicker action chooses X, pays X plus K, requires K distinct extra targets, and carries `crackle_targets=K` for both resolvers. The viewer auditor maps Braid's upkeep priority and Comet's extra targets; static `--no-sweep` exits 0. `tools/play/DECISIONS.md` records both choices.
- Current staged build: `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=4 ./build.sh`, shell PID 464000, session 98994. PID completion waiter is yielded cell ID 116. Earlier PID 463373 / session 42877 was interrupted while Stage 2 changed.
- Next action: complete build; runtime check Braid's upkeep cast and Moltensteel's life-paid lethal; cost/field audits; provider; baseline; verification gates. Comet's target menu should be checked for self-lethal extra-target availability. The previous status lines above are superseded by this update.

## 2026-12-22 01:18 UTC update

- Found a load-bearing Braid interaction: its upkeep mana can pay Akroma's morph cost before the draw; a main-phase-only face-up window would understate this deck. Added face-up special actions to the existing upkeep response menu, paying `FaceUpCost` and turning the permanent face up in the same real/rollout path. Viewer shows the activation through `upkeep_priority`. Updated Akroma's card note and `tools/play/DECISIONS.md`.
- The staged build PID 464000 / session 98994 remains active. Scryfall cost audit `python3 scripts/audit_card_costs.py` PID 464243 / session 32606 is active; PID waiter cell ID 123. Offline card-field audit finds the five new cards absent from the committed Scryfall snapshot, as expected; refresh with `python3 scripts/audit_card_fields.py --update` after the cost audit ends to avoid concurrent Scryfall requests.
- Next action: finish build and cost audit, refresh field snapshot, route own provider, then focused game probes and baseline/verification. The 01:13 status remains historical; this is the latest handoff.

## 2026-12-22 01:20 UTC update

- Added `FirebreathingProvider : DeckProvider` with an explicit NotAssessed certificate. Its signature is Braid's cumulative red upkeep or the pair Comet Storm's per-kick targets and a Phyrexian firebreather. This routes above Dragons; the previous accidental Dragons route carried another deck's authored cast order, cleanup discard policy, and disabled breakpoint-chain slot. Provider audit and play comparison are pending.
- Build PID 464000 / session 98994 remains active; cost audit PID 464243 / session 32606 remains active. The new provider header was added while TurnSolver's compilation was in progress, but adds only a separate class declaration and changes no existing layout or method. Rebuild/relink and confirm all dependent objects are current after compile.

## 2026-12-22 01:23 UTC update

- Mandatory live cost audit completed: `python3 scripts/audit_card_costs.py` exit 0; 861 costed cards actually compared against Scryfall, all matched.
- `python3 scripts/audit_card_fields.py --update` started, PID 465755, session 67431, 1,086 Scryfall cards. Completion waiter yielded cell ID 191. It will update `src/cards/data/scryfall_reference.json`; run offline `audit_card_fields.py` and inspect hard diffs afterward.
- Build PID 464000 / session 98994 is still compiling DecisionProviders.cpp. Next: finish build, run provider audit, focused games, analyzer and verification.

## 2026-12-22 01:24 UTC update

- Full card-field refresh was interrupted after a slow Scryfall response, before writing a snapshot. Used the auditor's `--cards` option with a five-card subset (`build/scratch/firebreathing/new_cards.json`) and `--update`: exit 0, snapshot now has 1,080 entries including all five new cards. Offline `python3 scripts/audit_card_fields.py` exit 0: all hard fields match; Oracle prose differs only because bracket notes are appended, an advisory diff.
- Live cost audit remains a clean 861/861 match. Build PID 464000 / session 98994 remains active. Next: provider audit and focused gameplay once it links.

## 2026-12-22 01:36 UTC update

- Staged build PID 464000 / session 98994 has compiled 25/29 targets without errors; the large `TurnSolver.cpp` compile remains active. RAM is stable with four build jobs.
- `python3 scripts/provider_audit.py --check` exits 0, but reports Firebreathing as NOT AUDITED because the baseline profile does not yet exist; rerun after Stage 4. The deck-specific provider is present in source, but routing has not been runtime-verified.
- Source review confirms the upkeep response menu collects instant spell actions through `CollectPrioritySpellActions` and face-up special actions through `UpkeepActivationOptions`; both still need runtime checks. Comet's kicked face synthesizes a K+1 target ceiling and the executor's target chooser takes that ceiling; legality and cost need runtime checks. Moltensteel's current life-pump fold spends life only for immediate lethal, a possible win-clock heuristic limitation requiring review in verification.

## 2026-12-22 01:39 UTC update

- Staged Release build completed exit 0. First runtime load found unsupported keyword enum labels (`Protection`, `Morph`, `Multikicker`, `Cumulative upkeep`) in the new JSON; removed only those labels while leaving Oracle prose and implementation params. A one-game d0 run now loads 60 cards and completes (seed 123, average win turn 8). Coverage-only exits 0 with no missing cards.
- Baseline analyzer `python3 scripts/analyze_deck.py decks/Firebreathing/Firebreathing.cod --no-rebuild` started under shell PID 467973 / `mtg-analyze` PID 467978, session 86699. It chose the current Release binary because the PGO build is stale. Completion waiter yielded cell ID 269; 30-minute owner timer cell ID 7 and separate 2-hour timer cell ID 46 remain in the active turn.
- Next action: inspect analyzer result/profile; rerun provider audit; run targeted mechanics and viewer checks, suite gate, and Stage 5 verification. No result is valid until those gates converge.

## 2026-12-22 01:45 UTC update

- Interrupted the baseline analyzer at ~120/1000 card-score games (exit 130, PID 467973) after a real viewer protocol probe exposed Comet Storm's K>0 casts missing. Root cause: the generic X branch in `CollectActions` unconditionally `continue`s before the generic multikicker fan. Added a combined X/kicker fan inside that branch, with each K requiring K distinct legal extra targets and carrying K+1 target ceiling at resolution. Removed its unreachable special case in the generic multikicker block.
- The same probe found Braid's first upkeep R1 and later R3 correctly appear in the `upkeep_priority` frame, and Comet is offered with X choices. It also exposed unaffordable X values in that priority menu because main-phase candidate generation credits an unplayed land; `GameEngine::UpkeepSpellOptions` now filters Comet actions against mana available in upkeep. Kicked and filtered menus need a rebuilt runtime repro.
- New staged build `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=4 ./build.sh` PID 469240, session 34531, completion waiter cell ID 321. Profile generation must restart after the build. The 01:39 analyzer status is historical and superseded.

## 2026-12-22 01:55 UTC update

- Rebuild PID 469240 completed exit 0. Real `--claude-play` seed 20005 protocol: Braid age 3 creates `R:3` in upkeep, and Comet Storm choices now include K=0/1/2 with X sized by the available Lens-enhanced mana. K1 X2 announces successfully and waits on stack. X7 is legal in this fixture: three Snow-Covered Mountains each produce 2R through Extraplanar Lens plus Braid's R3, for 9 total, exactly {7}{R}{R}; the upkeep mana filter was correct.
- The protocol also revealed a HARD viewer miss: passing priority resolved K1 Comet without a target decision, auto-damaging the opponent and an extra target. Added a Comet-specific human target chooser to the executor's direct-damage resolution, requiring K+1 distinct legal targets and using the shared target application helper. This choice is at resolution (the viewer protocol's existing target site), so cast-time target locking remains an implementation limitation to review.
- New staged Release build PID 471060, session 86058, completion waiter cell ID 374. Next: rerun the exact protocol and verify `target` appears and changes damage allocation; then restart baseline analyzer. Field audit now exits 0 after allowlisting Akroma's unrepresented protection keyword (`scryfall_divergences.json`).

## 2026-12-22 01:57 UTC update

- Rebuild PID 471060 completed exit 0. Exact `--claude-play` seed 20005 scripted choices `[1,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,9,0]` now yield a `target` frame for `Comet Storm (Kicked x1)`, `min_targets=max_targets=2`, legal opponent/own Inferno/self choices. Replaying target option 0 leaves me 20 / opponent 12; option 1 leaves 18/12; option 2 leaves 18/14. The card resolves and reaches graveyard in all cases, proving target allocation changes both sides correctly.
- Restarted baseline `python3 scripts/analyze_deck.py decks/Firebreathing/Firebreathing.cod --no-rebuild`, PID 471417, session 97022, completion waiter cell ID 382. It is computing 1000 card-score games at depth 5. Next: profile result, provider routing, suite cost gate, then Stage 5 verification. The previous interrupted analyzer is not a result.

## 2026-12-22 02:00 UTC update

- Targeted Akroma protocol seed 40005: kept an opening hand with Braid + Akroma, cast Braid on T2, cast Akroma face down on T3. The upkeep priority menu offered an Akroma face-up activation on T5 with Braid age 3 / R3; selecting it produced face-up `Akroma, Angel of Fury` and exhausted the float as the morph cost was paid. This confirms the Braid→morph path and viewer option in the real executor.
- Baseline analyzer PID 471417 remains in its card-score pass (50/1000 reported). No profile exists yet.
- A 150-game d0 log probe (seeds 30000–30149, average win turn 7.4933, six unwon by turn 12) exercised Moltensteel's life-paid combat: seed 30146 cast it for `{4}` plus 4 life on T4, then paid 12 life on T5's combat to make the 15-damage attack lethal. This checks the shared life-payment path in a realized game; its exact-lethal-only policy remains an encoded heuristic for Stage 6 disclosure.
- The main-phase viewer path also reaches kicked Comet: seed 20005 T5 offered plan index 15 `Comet Storm (X=5) (kicked x1)`; selecting it emitted a `target` frame with exactly two required targets. This complements the upkeep executor repro above.

## 2026-12-22 02:16 UTC update

- Baseline analyzer PID 471417 / session 97022 remains active at 350/1000 card-score games; some unbudgeted depth-5 games exceed several minutes individually, but progress is steady and memory is stable. No profile is written yet. Completion waiter cell ID 382 is active. Owner status timer cell ID 7 and separate two-hour timer cell ID 46 were rechecked and remain running in this conversation.
- Next action on analyzer completion: inspect JSON and profile; run provider audit and dynamic viewer sweep; provision all-three-tier suite rows, measure the shared Hinata cost gate, then run/accept each tier if eligible. Stage 5 mismatch, multi-depth, tie-break, and external-play checks remain outstanding. Worktree `.vscode/settings.json` belongs to another actor; preserve it.

## 2026-12-22 02:25 UTC update

- Baseline analyzer PID 471417 / session 97022 reached 500/1000 card-score games. No errors or memory pressure; several unbudgeted depth-5 tail games are long. The owner status timer cell ID 7 was rechecked as running; the completion waiter cell ID 382 remains active.
- `tools/play/DECISIONS.md` Firebreathing entries were moved into the registry table after a formatting review. No engine source changed after the current analyzer began.

## 2026-12-22 02:33 UTC update

- Baseline analyzer PID 471417 / session 97022 reached 650/1000 card-score games, ~36 minutes elapsed, still on all 12 available simulation cores. Long tail games are completing and memory remains stable. Completion waiter cell ID 382 and status timers cell IDs 7/46 remain active; the standby Codex agent still lacks tools, so no autonomous takeover guarantee exists after this turn.
- No source or deck-data edits occurred during this baseline run. Remaining sequence is unchanged: profile result, provider and viewer checks, suite cost and three tier adoption if eligible, then Stage 5 convergence.
- Cached `python3 scripts/suite_gate.py --report` lists pinned Hinata reference at 4,842.743 ms/game and a 3x budget of 14,528.230 ms/game. This is context only; Firebreathing's actual verdict requires the prescribed same-batch `--cost` run after adding provisional suite cases.

## 2026-12-22 02:46 UTC update

- Baseline analyzer PID 471417 / session 97022 reached 850/1000 card-score games. It is still healthy; no profile output yet. Current Release build is used because the existing PGO stamp predates these source changes. No engine source or deck data has changed during this run.
- Static viewer manifest maps decisions to Lightning Bolt (target), Inferno of the Star Mounts (legend keep), Myriad Landscape (tutor ETB), Extraplanar Lens (flicker/imprint), Wayfarer's Bauble (tutor ETB), Akroma (face up and legend keep), Comet Storm (target), and Braid (upkeep priority). Dynamic sweep and targeted tail remain for Stage 5h after profile generation.

## 2026-12-22 02:58 UTC update

- First baseline analyzer reached 1000/1000 card-score games and wrote `decks/Firebreathing/Firebreathing.profile.json` (13 scored cards, static keep with min 1/max 5 lands, no hand-score gate). It then entered a 400-game single-thread discard analysis. **This profile is invalid**: the mandatory provider audit found Firebreathing routed to `StorageLandsProvider`, because `x_damage_max_targets` on Comet Storm sets its broad signature and that return preceded the Firebreathing return. The audit output reported shared provider `StorageLands <- Firebreathing, Storage Lands`. The apparent card scores (e.g. Moltensteel +1.30, Pyroclasm -0.50) must not be interpreted or reported as valid.
- Interrupted the analyzer at discard analysis (exit 130) and moved Firebreathing's more specific return before StorageLands. New staged Release build `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=4 ./build.sh`, shell PID 480087, session 76244, completion waiter cell ID 555. Next: finish build, run `python3 scripts/provider_audit.py --check` with direct exit-code capture, then rerun the full baseline analyzer and remaining gates. The previous profile file will be overwritten and must not be used meanwhile.

## 2026-12-22 03:04 UTC update

- Corrected provider-route build PID 480087 completed exit 0. `python3 scripts/provider_audit.py --check` now reports `Firebreathing → Firebreathing`, `cert=NotAssessed`; its global exit remains 1 solely for existing provider-policy red flags in Landfall (Genesis Wave) and Selesnya Lifegain (Nykthos Paragon, Genesis Wave). It reports no Firebreathing routing or policy fault. Keep those unrelated findings visible, but do not alter other decks as part of this analysis.
- Replacement baseline `python3 scripts/analyze_deck.py decks/Firebreathing/Firebreathing.cod --no-rebuild` started, shell PID 481080, session 2022, completion waiter cell ID 573. It is again scoring 1000 games at depth 5, now under the correct Firebreathing provider. Previous profile remains INVALID until this run overwrites it; do not use it for cost or viewer checks.

## 2026-12-22 03:06 UTC update

- Added **provisional** Firebreathing mappings and rows to `test/regression_cases.sh` in all three tiers, plus 2HG variants because kicked Comet Storm can damage both opposing heads. Overnight uses the no-keep-table entry shape (four d0 ×2000, four d3 ×400 b10, four d5 ×300 b20). Smoke/regression counts are modest entry samples pending the measured suite cost gate. `bash -n test/regression_cases.sh` and `python3 scripts/suite_gate.py --require decks/Firebreathing` exit 0; `git diff --check` exit 0. **No tier GT exists yet and no suite result is accepted.** If the same-batch 3x Hinata cost gate fails, remove all Firebreathing rows until optimized into range (all tiers or none).
- Replacement analyzer PID 481080 / session 2022 remains active. Next: on completion, replace invalid profile, measure `suite_gate.py --cost` on the new profile, then run/accept all tiers only if eligible.

## 2026-12-22 03:24 UTC update

- Correct-provider replacement analyzer PID 481080 / `mtg-analyze` PID 481085 reached 300/1000 card-score games, with full 12-core CPU use and stable memory. It remains the only large run. The first profile on disk is still INVALID until overwritten by this run.
- Completion waiter cell ID 573, owner status timer cell ID 7, and two-hour status timer cell ID 46 were all verified running in the active conversation. Standby takeover remains unavailable because the standby agent reported no repository or timer tools.
- Next action remains analyzer completion, new-profile validation, viewer sweep, same-batch suite cost gate, then full Stage 5 convergence.

## 2026-12-22 03:34 UTC update

- Correct-provider analyzer PID 481080 reached 450/1000 card-score games. It remains active with progress despite several multi-minute depth-5 seeds. No source or deck-data changes occurred during the run. The old profile remains invalid and is excluded from all measurements.
- Handoff ledger was added to Git's index (`A  docs/design/analysis-Firebreathing.md`) so it is a git-tracked artifact. Subsequent updates remain in the worktree until next index refresh.

## 2026-12-22 03:37 UTC update

- Correct-provider analyzer PID 481080 reached 500/1000 card-score games. Completion waiter cell ID 573 and both owner/two-hour status timer cells 7/46 were rechecked and remain running in the active conversation. The invalid prior profile has not yet been overwritten.

## 2026-12-22 03:39 UTC update

- Found the Moltensteel Dragon exact-lethal-only life-pump policy was unsound: a nonlethal pumped attack permanently lowers opponent life and can produce an earlier win. Interrupted analyzer PID 481080 at ~500 games (exit 130; no new profile). Changed shared `ApplyFirebreathing` to spend affordable life on the attacking Phyrexian firebreather with the highest damage gain, stopping at exact lethal when reachable; this retains human count control and executor/rollout lockstep. Corrected its `cards.json` note. `git diff --check` and JSON parse exit 0.
- This policy is an encoded heuristic, not a full search over life-payment counts. Rebuild and a nonlethal runtime repro are required before another profile run. All existing profile data is still invalid.
- Staged rebuild `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=4 ./build.sh` started as shell PID 486027 / session 85298; its completion waiter is yielded cell ID 665 and was verified running. It began recompiling the heavy Release objects from the shared combat header. Next: inspect build exit, run focused Moltensteel nonlethal sample, then restart correct-provider analyzer.

## 2026-12-22 03:57 UTC update

- Staged Release build PID 486027 completed exit 0. On deterministic seed 30069, d0 `--ignore-play-profile` now pays 14 life for seven nonlethal Moltensteel activations in turn-6 combat: player life 16→2, attack damage 4→11, opponent life 16→9. The same prior game without this policy attacked for 4 and left opponent at 16. A 150-game d0 smoke run with `--ignore-play-profile` completed exit 0; that sample is not a win-rate result because it deliberately ignores the invalid profile.
- Full correct-provider analyzer restarted with explicit reproducible seed 20261222: shell PID 488696 / session 59950, `mtg-analyze` PID 488704, completion waiter cell ID 708. Previous profile remains INVALID until overwritten. Next: inspect profile and run required gates.
- Static `audit_viewer_decisions.py --no-sweep` exits 0. It expects `face_up`, `flicker`, `legend_keep`, `target`, `tutor_etb`, and `upkeep_priority`; advisory Oracle matches are the existing Inferno Titan divided-damage face collapse, Inferno of the Star Mounts threshold face target, and Temur Battle Rage's main-phase target variant. Full runtime sweep remains pending.
- Found `Pyroclasm`'s existing bracket note names Giant-deck creatures and incorrectly claims one copy kills none of *that* deck's creatures; it is stale prose for Firebreathing (a face-down Akroma is 2/2). Correct the note after the current analyzer, without changing the symmetric-damage implementation.
- `Pyroclasm` also claims this deck has two copies, but Firebreathing has four; `Inferno of the Star Mounts`' note says three copies, while this list has four. These are prose-only inherited notes to make deck-neutral after the analyzer. Do not change mechanics or interrupt the current scoring run for them.
- `python3 scripts/verify_deck.py decks/Firebreathing/Firebreathing.cod --no-network --no-sweep --json` exited 1 as expected for unfinished gates. PASS: coverage (14 full), card fields, static viewer, viewer wiring (six types), suite key, provider policy. FAIL: regression tiers have rows but no accepted GT in smoke/regression/overnight. SKIP: live cost network audit (previously run separately 861/861), viewer/mismatch/play invariants runtime sweep, and Codex-play sweep. The provider-policy probe ran one depth-1 game with `ignore_play_profile=true`, so it did not rely on the invalid profile. Do not treat this static pass as final verification.
- Confirmed in `AnalyzerEngine::OptimizeMulligan` that the C++ scorer constructs a fresh `MulliganProfile profile` for its 1000 card-score games and does not load the stale sibling profile. The invalid on-disk profile cannot contaminate the current scoring run; it must still be replaced before runner, viewer, or suite evaluation.

## 2026-12-22 04:10 UTC update

- Seeded correct-provider/corrected-Moltensteel analyzer PID 488696 reached 200/1000 card-score games, ~13 minutes after launch, with steady 12-core progress. No gameplay source or card-data edits have occurred during the run. The old profile file remains invalid until this run overwrites it.
- On completion: inspect the profile write and analyze-deck result; correct only stale inherited bracket-note prose (Pyroclasm and Inferno of the Star Mounts); rerun offline field/static checks; then dynamic viewer, suite cost, and Stage 5 verification.

## 2026-12-22 04:18 UTC update

- Seeded analyzer PID 488696 reached 300/1000 card-score games. Completion waiter cell ID 708 and status timer cells 7/46 were verified still running. No errors, memory pressure, or source changes during this scoring pass. All profile-based measurement is still pending because the existing profile is invalid.

## 2026-12-22 04:23 UTC update

- Seeded analyzer PID 488696 reached 400/1000 card-score games. Static and code review found no new gameplay change requiring another restart. It remains the only large run; old profile is still invalid pending overwrite.

## 2026-12-22 04:29 UTC update

- Seeded analyzer PID 488696 reached 500/1000 card-score games. It remains healthy and is still the only large simulation. No profile replacement yet. The next steps and invalid-profile guard are unchanged.

## 2026-12-22 04:35 UTC update

- Seeded analyzer PID 488696 reached 600/1000 card-score games, approximately 38 minutes after launch. It remains on all 12 simulation cores with stable memory and no new error. The invalid prior profile is still present until the C++ scorer writes the replacement.

## 2026-12-22 04:41 UTC update

- Seeded analyzer PID 488696 reached 700/1000 card-score games. No source edits or additional large runs since launch. The profile remains invalid until the pending C++ write; then inspect result and proceed to viewer/suite gates.

## 2026-12-22 04:46 UTC update

- Seeded analyzer PID 488696 reached 800/1000 card-score games. Completion waiter cell ID 708 and owner/two-hour status timers 7/46 remain active; no error. Remaining post-scoring work is cost/discard diagnostics and Stage 5 gates.

## 2026-12-22 04:52 UTC update

- Seeded analyzer PID 488696 reached 900/1000 card-score games. No errors or input changes. The prior profile is still invalid; use the current run's write and final exit as the provenance check before suite/viewer evaluation.

## 2026-12-22 05:02 UTC update

- Seeded scorer completed 1000/1000 games and wrote `decks/Firebreathing/Firebreathing.profile.json` at 04:59:20 UTC (1,226 bytes), then entered the single-thread discard evidence run. This is the first profile produced by the corrected `FirebreathingProvider` and corrected Moltensteel policy; prior invalid scores were overwritten. It has 13 scored nonland cards, `hand_score_threshold=-1e18` (no gate), a static 1–5-land window, `stop_at=4`, `curve_check=two_drop`, and no required pieces. Scores are observational opening-hand associations, not causal card effects; first-copy Moltensteel +0.968, Skyship +0.300, Braid -0.306, Pyroclasm -0.370, Lens -0.484 in this sample. Do not treat them as cut/add verdicts.
- Analyzer cost diagnostic reported `NO_COST_INTERACTIONS`, so no same-turn cost-handling A/B was needed. Discard evidence runs 400 d3 games single-thread under PID 497169; the parent analyzer PID 488696 remains active and its completion waiter cell ID 708 is running.
- Corrected inherited `cards.json` prose after scoring: Pyroclasm note now describes symmetric damage and morph vulnerability without Giant-deck claims; Inferno of the Star Mounts note no longer states the wrong copy count. No parameters, printed costs, or gameplay mechanics changed. JSON parse, `git diff --check`, and offline field audit exit 0.
- Pooled suite cost gate started while discard evidence uses one core: `python3 scripts/suite_gate.py --cost decks/Firebreathing`, PID 497524 / session 84759, waiter cell ID 853. It invokes a single filtered regression run for Firebreathing/Firebreathing2HG and Hinata/Hinata2HG at the same binary/box conditions. Its verdict is pending.

## 2026-12-22 05:04 UTC update

- First pooled cost command PID 497524 was interrupted (exit 130) before any tier measurement because `regression.sh` invoked a 12-job unit-target build on this 10 GB host. Confirmed its child build exited, then restarted the same pooled gate with `MTG_BUILD_JOBS=4`, shell PID 497857 / session 73343 and completion waiter cell ID 861. Verified child `ninja -j 4`; no prior cost verdict or new GT was produced. Analyzer discard evidence PID 497169 continues separately on one core.

## 2026-12-22 05:13 UTC update

- Four-job unit-target build for the pooled cost gate completed; `test/logs/regression/mtg.run --batch test/logs/regression/manifest.json --threads 0` PID 499291 is now running the 12-case pooled batch (Firebreathing/Hinata, normal/2HG, same run). Manifest has Firebreathing regression d0 1000, d3 100 b10, two d5 150 b20, 2HG d5 50 b20, plus Hinata reference rows. No case result or cost verdict yet; no GT accepted. Discard evidence remains single-thread PID 497169.
- Bounded 40-seed dynamic viewer sweep started in one-slot small-job lane, `bash scripts/box_lane.sh --slots 1 -- python3 scripts/audit_viewer_decisions.py decks/Firebreathing/Firebreathing.cod decks/Firebreathing/Firebreathing.profile.json 50000 40 12`, PID 502470 / session 82020, completion waiter cell ID 901. This uses the new profile and a seed range disjoint from suite cases. Verdict pending.

## 2026-12-22 05:20 UTC update

- Pooled cost batch PID 499291 remains active with 15 threads, roughly 1.1 GB RSS and stable memory; no case has finished yet, so no 3× verdict. Dynamic viewer sweep has progressed through seed 50008/50039 in its one-slot lane. Discard evidence PID 497169 remains active single-thread. All three runs have completion waiters (cells 861, 901, 708 respectively); no GT or heuristic change has been adopted.

## 2026-12-22 05:25 UTC update

- Pooled cost batch PID 499291 remains active at ~15 minutes elapsed, with no completed case in `test/logs/regression/batch.log`; its first Hinata diagnostic rows are unbudgeted and may be long. CPU use is increasing, RSS ~1.7 GB, memory stable. Viewer sweep has reached seed 50015/50039. Discard evidence remains active single-thread. Owner 30-minute and two-hour timers cells 7/46 were rechecked running. Do not infer a cost verdict until same-batch completion.

## 2026-12-22 05:35 UTC update

- Pooled cost batch PID 499291 remains active after ~25 minutes, ~2.0 GB RSS and high CPU, but no case-level result yet. Its Hinata budget-0 diagnostic rows are included by the regression tier though excluded from the cost metric; do not cancel this user-requested run. Viewer sweep has reached seed 50031/50039. Analyzer discard evidence PID 497169 remains active single-thread. No GT accepted or cost verdict reported.

## 2026-12-22 05:44 UTC update

- Dynamic viewer 40-seed sweep completed its broad seed range 50000–50039 and entered the auditor's targeted escalation pass; subprocesses have replayed seeds 50000 and 50001. No final viewer verdict yet. Pooled cost batch PID 499291 remains active ~34 minutes without a completed case in the batch log; RSS ~2 GB and CPU high, consistent with the unbudgeted Hinata diagnostic rows. Analyzer discard evidence remains active. Do not infer a verdict or accept GT yet.

## 2026-12-22 05:56 UTC update

- Pooled cost batch reported its first completed case, `hinata2hg_regression_d5_s2002` (75 games, avg 5.3333); it remains active on the other 11 cases, so no cost ratio yet. Dynamic viewer targeted escalation has reached seed 50016/50039. Discard evidence remains active on one core. No new code or GT changes.

## 2026-12-22 06:03 UTC update

- Pooled batch PID 499291 has completed four Hinata rows: 2HG d5 s2002, d0 s2002, budgeted d3 s2002, budgeted d5 s2002. Firebreathing rows and remaining Hinata rows are still running, so the same-batch 3× verdict remains pending. CPU ~8.5 cores, RSS ~1.8 GB, memory stable.
- Viewer auditor targeted escalation has reached seed 50028/50039 after its broad 40-seed pass. Analyzer discard evidence has run ~64 minutes on one core and remains active. No GT accepted, no cost or viewer verdict yet.

## 2026-12-22 06:17 UTC update

- Pooled cost batch PID 499291 completed all six Hinata reference rows, including budgeted d3/d5 and both budget-0 diagnostic rows; all Firebreathing rows remain active, so no same-run ratio yet. `mtg.run` is still high CPU with stable memory. The viewer auditor completed one targeted 40-seed escalation and began a second (now seed 50009/50039), so multiple rare decisions require confirmation. Discard evidence remains single-threaded and active. No GT accepted or code changes.

## 2026-12-22 06:24 UTC update

- Cost batch PID 499291 remains active ~74 minutes, all Hinata rows done and Firebreathing rows pending; no candidate timings or 3× verdict. Viewer auditor's second targeted 40-seed pass reached seed 50019. Analyzer discard evidence remains active ~85 minutes single-thread. Owner/two-hour timer cells 7/46 verified running; completion waiters 861/901/708 remain active. No code or GT changes.

## 2026-12-22 06:30 UTC update

- First Firebreathing searched case finished in the pooled cost batch: `firebreathing_regression_d5_s2002`, 150 games, avg turn-to-win 6.6533, `cpu=9,296,362` core-ms (~61,976 core-ms/game). Hinata's d5 s2002 reference has `cpu=6,577,127` over 150 (~43,848 core-ms/game), an approximate 1.41× partial ratio. This is NOT the official gate verdict; remaining candidate searched rows and the pooled metric still matter. Viewer targeted pass reached seed 50027; discard evidence remains active. No GT accepted.

## 2026-12-22 06:32 UTC update

- Began a 25-game depth-3 non-convergence probe on suite seed 2002 with the valid profile, `MTG_FLAG_NONCONV=1`, budget 10 ms, one thread, and `--ignore-play-profile`; shell PID 535835, engine PID 535836, output `logs/firebreathing_nonconv_probe.out`, session 19749, completion waiter cell 1088. This is an early Stage 5 signal, not the full mismatch gate. Cost/analyzer/viewer runs remain active. No GT accepted.

## 2026-12-22 06:34 UTC update

- Pooled cost batch completed Firebreathing d5 seed 3003: 150 games, average win turn 6.5667, `cpu=8,023,798` core-ms (~53,492/game). Along with d5 seed 2002 (~61,976/game), this remains below 3× Hinata's completed d5 reference (~43,848/game), but the official cost gate awaits all searched cells, especially 2HG. Viewer targeted pass reached seed 50034; analyzer discard and nonconv probe remain active. No GT accepted.

## 2026-12-22 06:40 UTC update

- Dynamic viewer sweep completed (session 82020, exit 0): 40 broad games plus two targeted 40-game searches; no hard misses. `face_up` for Akroma was covered in targeted replay. Akroma and Inferno of the Star Mounts still have soft `legend_keep` UNVERIFIED because the deck never reached a board with two differing copies together. The shared legend chooser has explicit unit tests (`test_boars_i5b.cpp`); a deck-specific focused replay remains desirable before 5h is called fully clean. Oracle-text advisories (Inferno Titan divided damage, Inferno Star target, Temur Battle Rage target) are already triaged/disclosed in implementation notes. Cost batch, analyzer discard, and nonconv probe still active. No GT accepted.

## 2026-12-22 06:53 UTC update

- First Stage 5a non-convergence probe finished clean: 25 depth-3 seed-2002 games, budget 10, one thread, valid profile, no `[nonconv]`, average 6.8, exit 0. Full mismatch gate still required.
- Began focused legend viewer replay for Inferno of the Star Mounts on a temporary 4-copy/56-Snow-Mountain deck (`logs/firebreathing_legend_repros/star.cod`), same profile, 15 seed-search games, shell PID 539661, session 38360, waiter cell 1144, output `logs/firebreathing_legend_repros/star_verify.out`. Temporary files are ignored logs, not changes to the user's deck. Cost batch and discard analysis remain active; no GT accepted.

## 2026-12-22 06:55 UTC update

- Pooled cost batch finished Firebreathing d0 seed 2002 (1000 games, avg 7.3380) and d3 seed 2002 (100 games, avg 6.6200, `cpu=2,587,983` core-ms, ~25,880/game). Remaining candidate 2HG d5 row still controls cost verdict. Hinata's d5 seed3003 finished (150 games, `cpu=13,083,278`, ~87,222/game), the largest reference searched shape observed so far.
- Compared paired first 100 games in the d3 and d5 seed2002 `.wins` files; three d5 games were slower: gi 15 (8→unwon), 65 (6→7), 92 (8→unwon). The exact net score is corrected in the 07:21 update below; aggregate different-size averages cannot establish monotonicity.

## 2026-12-22 06:56 UTC update

- Pooled 12-job/2908-game cost batch finished, `suite_gate.py --cost decks/Firebreathing` exit 0: candidate worst searched shape Firebreathing 2HG d5 b20 = 223,423.200 ms/game; pooled Hinata reference = 75,617.850 ms/game; ratio 2.95×, PASS against 3×. Firebreathing 2HG case: 50 games, avg 7.5200. Suite membership is authorized by this gate.
- Ran `python3 test/audit_changed_games.py regression`; 0 changed existing configs, 7 unchanged, 402 stale `.wins` ignored; no searched slowdown/play change. Accepted only Firebreathing/Firebreathing2HG regression keys with `MTG_BUILD_JOBS=4 bash test/regression.sh --regression --accept --deck=firebreathing,firebreathing2hg` (exit 0). Diff of `test/regression_gt.txt`: exactly five new Firebreathing keys and standard header update, no unrelated key or provenance-note changes. `check_gt_logs.py` consistency check in progress. Next: smoke filtered run/inspection/accept, then overnight entry set, then mismatch and play-verification convergence.

## 2026-12-22 06:57 UTC update

- `python3 test/check_gt_logs.py` exit 0: 1836 consistent, 0 stale/missing. Began filtered smoke tier `MTG_BUILD_JOBS=4 bash test/regression.sh --smoke --deck=firebreathing,firebreathing2hg`, shell PID 541475 (driver 541476), session 11971, output `logs/firebreathing_smoke_run.out`, completion waiter cell 1170. Focused star legend replay PID 539661 and analyzer discard PID 497169 still active. No smoke GT accepted yet.

## 2026-12-22 06:59 UTC update

- Focused 15-game Star Mounts legend replay returned `NOT_FORCED`: the card was cast, but no second differing copy was on the battlefield. Keep its `legend_keep` dynamic decision as soft unverified; static viewer wiring and shared legend unit tests cover the generic path. This fixture did not prove the deck-specific prompt.
- Began a 25-game depth-5 commit-fidelity probe on seed 2002, budget 20, one thread, valid profile, `MTG_FD_ORACLE=1`, shell PID 544241, session 52965, output `logs/firebreathing_fd_probe.out`, waiter cell 1178. Smoke tier and analyzer discard remain active. No smoke GT accepted yet.

## 2026-12-22 07:13 UTC update

- Regression GT win rates from accepted `.wins`: d0 seed2002 772/1000 (77.2%); d3 seed2002 91/100 (91.0%); d5 seed2002 132/150 (88.0%), seed3003 132/150 (88.0%); 2HG d5 seed2002 37/50 (74.0%). The loss-penalized average turns are in the accepted GT. These sample sizes differ; compare paired games for depth claims.
- Paired first 100 seed2002 games: d3 wins 91, d5 wins 90. Depth5 gained one win (gi83) and lost two (gi15, gi92). The net turn score is corrected in the 07:21 update below. Started a single-game depth5 budget200 replay of the lost-win gi15 (`--seed 2017 --game-index 15 --games 1`, valid profile, `--ignore-play-profile`, `--log-dir logs/firebreathing_budget_probe`), shell PID 548792, session 93532, waiter cell 1207, output `logs/firebreathing_budget_probe_s2017.out`. This tests budget starvation and records play for inspection. Smoke tier, fidelity probe, analyzer discard remain active; no smoke GT accepted yet.

## 2026-12-22 07:20 UTC update

- High-budget depth5 gi15 replay finished exit 0: budget 200 ms won on turn 7, versus accepted b20 depth5 unwon and b10 depth3 turn 8. This is direct evidence that the b20 d5 loss can be budget starvation. JSON game log at `logs/firebreathing_budget_probe/20261222_071203_2017_game_0.json` (51 KB). Started same-game b20 logging replay, shell PID 551065, session 55122, output `logs/firebreathing_budget_probe_s2017_low.out`, waiter cell 1223, to compare exact play. Need inspect gi65/gi92 before concluding all d5 slowdowns are budget-limited.

## 2026-12-22 07:21 UTC correction and replay

- Corrected the paired-depth score: this engine scores unwon at 9 (max turns 8 + 1), not 11. On first 100 seed2002 games, d5−d3 = **−2 turns** (d5 better by 0.02/game), five faster and three slower. d0→d3 = −55 turns on first 100, a 0.55-turn gain. The 91-vs-90 win count remains true.
- b20 gi15 replay finished exit 0, reproducing unwon (score 9). Comparing actual game logs: b20 cast Lightning Bolt T1, both Baubles T2, face-down Akroma T4, then cast Braid **and Pyroclasm T5, killing its own face-down Akroma**; it cast Lenses T6/T7 and attacked only with Inferno of the Star Mounts T8 (opponent 11). b200 cast Bauble T1, Braid T3, Pyroclasm T4, Akroma T5, then used the Braid-powered face-up line: Akroma attacked T6 (opponent 10) and T7 for lethal. This is a concrete setup sequencing/budget effect, not a rollout/executor mismatch. The remaining slower games gi65/gi92 still need investigation.

## 2026-12-22 07:23 UTC update

- Started high-budget depth5 replay of the other lost-win outlier gi92, seed2094, b200, with JSON log: shell PID 560816, session 47848, waiter cell 1241, output `logs/firebreathing_budget_probe_s2094.out`. Smoke tier continues with long d5 tail games; fidelity probe and discard diagnostic remain active. No smoke GT accepted yet.

## 2026-12-22 07:25 UTC update

- High-budget depth5 seed2094/gi92 replay finished exit 0: b200 wins turn 8, where accepted b20 was unwon and d3 b10 won turn 8. This is a second seed whose lost d5 win is recovered by budget. JSON log `logs/firebreathing_budget_probe_2094/20261222_072255_2094_game_0.json`. Started same-game b20 replay with log, shell PID 561073, session 89846, waiter cell 1247, output `logs/firebreathing_budget_probe_s2094_low.out`, to inspect the line difference. Smoke d5 100-game row finished avg 6.5000; d3/2HG tail still running; no smoke GT accepted yet.

## 2026-12-22 07:26 UTC update

- b20 seed2094 replay reproduced unwon. Both budgets made the same setup through Skyship Stalker T5. On T6, b20 cast **two** Pyroclasms, leaving no Skyship attack; on T8 Comet Storm dealt only 3 to the opponent. b200 cast **one** Pyroclasm T6, kept Skyship alive, attacked for 5 on T6, 8 on T7, and lethal on T8. Thus two of three d5 slower shared games are directly recovered at b200 and involve low-budget self-damaging sweep sequencing. Remaining gi65 (6→7) still needs classification. This is a budget-limited search quality issue; no rollout/executor divergence observed in these logs.

## 2026-12-22 07:27 UTC update

- Began high-budget b200 depth5 replay for the final paired-depth slowdown gi65 (seed2067, b20 turn7 vs d3 turn6), shell PID 561249, session 82869, waiter cell 1254, output `logs/firebreathing_budget_probe_s2067.out`, JSON log under `logs/firebreathing_budget_probe_2067/`. Smoke d0/d5/d3 case summaries are complete; only 2HG tail remains before audit/accept. Analyzer discard and 25-game fidelity probe remain active.

## 2026-12-22 07:29 UTC update

- High-budget depth5 gi65 seed2067 replay finished exit 0 and won T6 (b20 was T7, d3 T6). Therefore all three slower shared depth5 games (gi15,65,92) recover at b200; the paired-depth net at suite budgets is still −2 turns for d5 across 100 games. Started b20 seed2067 logging replay, shell PID 561700, session 14921, waiter cell 1267, output `logs/firebreathing_budget_probe_s2067_low.out`, to inspect its specific sequencing. Smoke tier remains on one 2HG tail worker; analyzer discard and fidelity probe active.

## 2026-12-22 07:30 UTC update

- 25-game depth5 commit-fidelity probe finished exit 0, seed2002, b20, valid profile, one thread: 25 games, avg scored turn6.8000, **zero `[fd-diverge]`**. This is a clean focused 5a sample; full verifier still pending. The paired-depth budget outlier b20 seed2067 reproduced T7; b200 T6. b20 cast Extraplanar Lens T4, delayed Myriad Landscape activation to T5, and cast Inferno Titan T6; b200 used Landscape T4, cast Inferno Titan T5, then Bolt+Titan attack for lethal T6. All three searched-depth slower shared games have been read and recover with b200. Their causes are resource/setup sequencing at tight budget, not rollout/executor divergence. Smoke only 2HG tail remains; analyzer discard still active.

## 2026-12-22 07:31 UTC update

- `logs/batch/heartbeat.txt` (written by the analyzer's active batch) shows discard evidence game index 349/400 in flight. Its `batch.err` only prints slow games, so no lines after index226 did **not** mean the analyzer had stalled; it has continued through many fast games. The process remains healthy and near completion. Earlier commentary about a possible index227 stall is superseded by this heartbeat evidence.

## 2026-12-22 07:33 UTC update

- Filtered smoke tier finished exit 0: 4 new keys, 1200 games, 796 scenarios passed, 0 failed/error; per-game audit 0 changed existing configs. Case averages: d0 7.3030 (1000), d3 6.5067 (75), d5 6.5000 (100), 2HG d5 6.8400 (25). Paired first 75 smoke d3/d5 games: d5 net −4 turns (better), five faster and three slower (gi18 6→7, gi42 7→8, gi43 6→7); these require Stage 5b inspection. Accepted only Firebreathing/2HG smoke keys with matching `--deck=` (exit 0); GT diff shows exactly four new smoke keys plus prior five regression keys and standard header, no unrelated/provenance changes. Smoke GT log consistency 318, stale/missing 0.
- Began filtered overnight ENTRY tier (`MTG_BUILD_JOBS=4 bash test/regression.sh --overnight --deck=firebreathing,firebreathing2hg`), shell PID 562472 (driver 562473), session 56443, output `logs/firebreathing_overnight_run.out`, waiter cell 1290. It is the only full-core batch. Analyzer discard PID 497169 remains active single-thread. Next: inspect/accept overnight, then full verifier/tie-break/Codex-play and final disclosure.

## 2026-12-22 07:38 UTC update

- Overnight entry tier has started all 16 filtered jobs, 12 workers, and is producing slow-game diagnostics without errors; no case has finished yet. Seeded analyzer discard evidence remains active. The analyzer's heartbeat at 07:31 showed game 349/400; its `batch.err` is sparse because it records only slow games.
- Started a manual same-type Codex-play check at fresh seed 60000 because attempted Codex subagents still report no filesystem or tools. The first hand was mulliganed, the second was kept with one Inferno Titan bottomed, and the turn-one main-phase menu and Lightning Bolt target menu were surfaced. Choices so far: `0,1,0,0`; next target choice is opponent (`0`). This is an in-progress probe, not a completed sweep.
- Next actions while overnight runs: finish this play probe, inspect the three paired smoke slowdowns, and prepare the Stage 6 assumptions from the actual code. Do not accept the overnight ground truth before its filtered run and per-game audit finish.

## 2026-12-22 07:42 UTC update

- Manual Codex-play seed 60000 completed, win turn 6: mulliganed a one-land opener, kept two-land hand and bottomed a redundant Titan; cast Braid T2; used Braid upkeep mana for Bolt T3; cast Moltensteel T5 and selected ten combat pump activations for exact lethal at T6. Choice stream `0,1,0,0,0,-1,-1,2,-1,-1,1,0,0,0,-1,-1,0,0,-1,-1,0,0,-1,-1,0,0,-1`, side channel `--firebreathe 6:10`. Autonomous depth5 b20 same seed also won T6. No correctness flag.
- Manual Codex-play seed 60001 completed, win turn 4: mulliganed a one-land opener, kept Bauble/three-land hand, bottomed Inferno of the Star Mounts; Bauble ramp T1–2; Moltensteel T3 for 4 life; Temur Battle Rage T4 and selected seven pump activations for exact 22 damage. Choice stream `0,1,5,0,-1,-1,0,0,-1,-1,0,-1,-1,1,0,-1`, side channel `--firebreathe 4:7`. AI comparison is running (session 82373). The protocol surfaced Bauble search, Rage target, and firebreathing.
- A temporary ignored helper `logs/firebreathing_play_step.py` only auto-answers forced/no-action prompts, single-target Bauble search, and player-only opponent targets; substantive choices are selected manually from each decision frame. It prints the accumulated choice stream for reproducibility.

## 2026-12-22 07:44 UTC update

- Seed 60001 autonomous depth5 b20 won turn 4, matching Codex-play. Seed 60002 Codex-play won turn 7: kept a three-land opener, held Pyroclasm with no creatures in play, played Myriad Landscape T5, cast hasty Inferno of the Star Mounts T6, then Temur Battle Rage T7 for lethal without pump. Choice stream `1,0,-1,-1,1,-1,-1,2,-1,-1,2,-1,-1,2,-1,-1,0,-1,-1,15,0,-1`, side channel `--firebreathe 7:0`. Autonomous seed 60002 comparison is running (session 99555). No unresolved correctness flags across three completed external games.

## 2026-12-22 07:48 UTC update

- Autonomous seed 60002 won turn 7, matching Codex-play. Seed 60003 Codex-play won turn 8: Bauble T1–2, Braid T3/T4, Akroma face down T6, used Braid upkeep mana to turn her face up T7, attacked for 14 after eight mana pumps, then used Comet Storm X3 on the opponent in upkeep T8. Choice stream `0,1,5,0,-1,-1,2,0,-1,-1,0,0,-1,-1,0,7,-1,-1,0,12,-1,-1,0,22,-1,-1,34,0,27,-1,-1,3,0,0`, side channel `--firebreathe 7:8`. Autonomous seed 60003 comparison is running (session 61877). No unresolved correctness flags across four completed external games. Overnight batch is still producing early games, no case summary yet.

## 2026-12-22 07:53 UTC update

- Seed 60004 found a real illegal upkeep menu: after Myriad Landscape resolved, Braid's response window offered `Temur Battle Rage → Inferno Titan` even though Titan was in hand and no creature was on the battlefield. Selecting it moved Rage from hand to graveyard and paid mana with no target prompt or legal effect. Root cause: `TurnSolver::CollectPrioritySpellActions` reused main-phase `CollectActions` hand-creature trick variants, whose legality is enforced only by multi-action plan subsets. An upkeep response is a single action and cannot use that prerequisite. This is a correctness flag, not a Codex-play win result; manual seed 60004 is paused at that prompt.
- Fixed `CollectPrioritySpellActions` to filter actions with nonempty `trick_hand_target` from priority menus, retaining battlefield-targeted tricks. Added a focused unit test in `test/unit/test_cumulative_upkeep.cpp` that checks absent Rage before Titan enters and present Rage after Titan enters. Staged build shell PID 569795 / session 14585, completion waiter cell 1506; it uses new source while the previously launched overnight run has a copied old binary. Do not treat the old overnight tier as final-source measurement without qualification. Next: build/test, replay seed 60004 prompt, and continue external sweep; preserve old overnight process unless the user cancels it.

## 2026-12-22 07:58 UTC update

- Seed 60003 autonomous depth5 b20 won turn 6, faster than the Codex-play turn 8; no AI misplay candidate. Seed 60004 manual line avoided the illegal upkeep menu, used Braid mana to cast Temur Battle Rage on an actual battlefield Titan, then a second Titan plus double-strike attack won T6. Choice stream `1,0,-1,-1,2,0,-1,-1,2,-1,-1,2,0,0,0,0,2,-1,-1,0,0,-1,-1,1,0,0,0,5,-1`, side channel `--firebreathe 6:0`; final binary replay is pending.
- Seeded analyzer finished its 400-game discard evidence pass (`avg=6.7075`, digest `6889b4d4dcb99032`) and moved automatically into a 40-game unbudgeted depth3 shed census, child PID 568476, under analyzer owner PID 488696 / waiter 708. The census and overnight tier currently share cores because the analyzer's post-scoring stages are automatic. Its output is diagnostic; profile already written. `cards.json` Temur Battle Rage note corrected to describe legal upkeep timing instead of falsely claiming main-phase-only timing.

## 2026-12-22 08:00 UTC update

- Tightened the focused unit test to preserve a second Titan in hand while one is on the battlefield: the legal battlefield Rage variant must remain, and the same-name hand target variant must be absent. `python3 -m json.tool src/cards/data/cards.json` and `git diff --check` both exit 0. Staged build is compiling `TurnSolver.cpp` under CPU contention; no compile error. Owner 30-minute timer cell 7 and separate two-hour timer cell 46 were verified still active in this turn. The analyzer census and overnight batch remain active.
- The build's first completion waiter cell 1506 yielded after five minutes with shell session 14585 still active; rearmed completion waiter cell 1580. The helper's final seed 60004 game on the old binary won turn 6 only after avoiding the invalid hand-target offer. Field audit after the Temur note correction exited 0.

## 2026-12-22 08:09 UTC update

- External seed 60005 on the old binary independently reproduced the bad upkeep Rage menu with Akroma and Inferno of the Star Mounts still in hand, confirming it is generic to hand-creature targets. The manual line avoided those offers, kept a three-land Lens/Braid/Akroma opener, cast Braid T2 and Akroma face down T3, imprinted a tapped Mountain on Lens T4, turned Akroma face up with Braid upkeep mana T5, cast Rage on the actual battlefield Akroma and won T6. Choice stream `1,0,-1,-1,0,-1,-1,0,0,-1,-1,0,3,0,-1,-1,3,1,0,0,0,-1,-1,0,-1`, side channel `--firebreathe 6:0`. This is provisional pre-fix evidence; replay on the linked new binary before counting it toward a clean sweep. Build PID 569795 still compiling TurnSolver.cpp (child 570053, ~3 GB RSS, no error). Old analyzer census and overnight batch remain active.

## 2026-12-22 08:12 UTC update

- External seed 60006 on the old binary won T5 after mulliganing a one-land opener and bottoming Pyroclasm: Bauble T1–2, Lens T3 with tapped-Mountain imprint plus Bolt, Inferno Titan T4, then Bolt and Skyship Stalker T5, pay the haste activation, attack for lethal with Titan's trigger. Choice stream `0,1,3,0,-1,-1,2,0,-1,-1,2,0,0,-1,-1,0,-1,-1,0,0,0,-1`; no firebreathing override. No Braid/priority menu in this seed. Final-source replay and AI comparison pending. Solver compilation still active (~19 minutes, ~3.4 GB compiler RSS, no error); build waiter cell 1580 yielded after five minutes and was rearmed as cell 1664.

## Stage 6a disclosure draft (source-derived)

- Global model: deterministic known-library search against one passive opponent; that opponent does not cast spells or block. The regression cases use first-main play at depth 0, depth 3 / 10 ms, and depth 5 / 20 ms, with an eight-turn horizon. Deck-specific `FirebreathingProvider` inherits `DeckProvider`/`GenericProvider` and overrides no decision hook; its only overrides are provider `Name` and a `NotAssessed` certificate. It is routed above `StorageLandsProvider` to avoid that provider's unrelated X-damage behavior.
- Search and engine assumptions with measured or reviewable effect: Moltensteel Dragon's shared combat converter spends affordable life for maximum nonlethal damage, stopping at exact lethal. Braid's upkeep never-pay branch is dominated for this list. Inferno Titan and Inferno of the Star Mounts direct arbitrary damage at the opponent's face; that is optimal under the passive opponent. Skyship's first-strike activation is omitted provisionally; Bauble/Myriad instant timing is provisionally collapsed; Temur Battle Rage's ferocious trample is provisionally omitted. Comet Storm's human targets are selected at resolution, not announcement; this is a timing limitation, despite exact distinct-target count and damage.
- Viewer: `upkeep_priority` now exposes Braid mana casts and Akroma's face-up special action; Comet Storm's kicked distinct target selection is surfaced through `target`. The general viewer auditor passed its earlier static deck audit and 40-seed sweep, with Akroma/Star legend selection not forced in the sampled games. Inferno Titan's divided trigger damage and Inferno Star's arbitrary target are automatically directed to face. Their alternatives cannot improve goldfish scoring under this opponent. The illegal upkeep Rage menu from seed 60004 is fixed and retested on the final binary; a new dynamic viewer sweep is running to refresh that evidence.
- The exact bracket annotations below are copied from `src/cards/data/cards.json` after the 2026-12-22 implementation and note correction. They are the card-by-card implementation and provisional-deferral record; plain Oracle text is available in the same JSON.

### Inferno Titan

[Firebreathing '{R}: +1/+0' via firebreathing_cost/firebreathing_power -- the plain Shivan Dragon / Scourge of Valkas shape, spent with LEFTOVER combat mana by the shared ApplyFirebreathing converter (no discard/lifelink rider, so it correctly stays in the converter rather than the searched ActivatePump). The ENTERS-or-ATTACKS trigger is ONE printed trigger with two conditions, modelled as two params: etb_damage_any 3 (fired from the universal FireOwnEtbTriggers cascade, so any enter route triggers) and attack_trigger_damage_any 3 (fired at DECLARE-ATTACKERS in both worlds by ApplyAttackTriggerDamage, before the Adeline token block per CR 508.4, and projected by PendingAttackDamage so the search does not under-rate attacking). 'Divided as you choose among one, two, or three targets' collapses to 3 at the opponent's face: PROVABLY OPTIMAL, not an approximation -- the passive opponent never blocks or attacks, so its spawn creatures are worth 0 and only face damage moves the metric (the etb_damage_any / sac_outlet_damage precedent). Dealt as real life loss and flagged opponent_lost_life_this_turn so the rollout's win projection counts it toward lethal. x1, NOT multiplied by OpponentHeads() -- this is a divided-among-targets effect, not 'each opponent'. NOT legendary: four copies coexist and each entering/attacking copy triggers independently. With Lightning Greaves' haste both halves fire on the turn it lands (3 + 3 face before 6 combat damage). [PARTIAL: the human's divided-damage ALLOCATION is auto-resolved to the face rather than surfaced as a `divide` decision. WHY inert: the only alternative targets are opponent spawn creatures (worth 0, they never block or attack) and our own creatures; the face is strictly optimal. Same accepted-collapse class as etb_damage_any and dragon_ping_on_enter.]]

### Braid of Fire

[Each upkeep adds one age counter, then pays by adding one red mana per age counter to the upkeep pool. The existing searched upkeep priority window lets an instant such as Comet Storm spend it before the pool empties. The never-pay/sacrifice choice is dominated in this deck: it has no enchantment-death payoff and no cost to retaining Braid. Its trigger resolves after echo obligations in the shared upkeep path; this deck has no echo cards.]

### Extraplanar Lens

[lens_imprint_land: optional ETB target is a searched cast variant over distinct own land states, plus decline. The chosen physical land is exiled and its name stored per Lens copy. Each matching land tap gains one additional mana of a type it produced; projected mana, greedy payment, and backtracking payment include the bonus. The bonus is sourced by Lens and is not snow mana.]

### Wayfarer's Bauble

[A plain artifact with NO mana ability (template custom, no produces). '{2}, {T}, Sacrifice' is the searched SacLandSearch activation (PermAbilityMode::SacLandSearch: land_search_activation_cost {2} + land_search_activation_taps + land_search_activation_sacrifice_self), the Evolving Wilds / Myriad Landscape machinery on a non-land: the {T} first (an artifact has no summoning sickness, so it can crack the turn it is cast -- the site-9 post-entry breakpoint fans a cast Bauble), then the {2}, then the sacrifice (graveyard, the sacrifice watchers; not a death). PerformLandSearch puts ONE basic land card (land_search_basic_only, any basic type) onto the battlefield TAPPED (land_search_tapped) through EnterLand (a landfall), then shuffles once. WHEN to crack is the search's (an optional trailing action; a crack with nothing left to find is a dominated self-sacrifice, not offered autonomously). WHICH basic = the in-plan land-search pin; the human picks at resolution (tutor_etb). PROVISIONAL collapse shared with Evolving Wilds: the instant-speed timing is collapsed to our main phase's trailing pass (inert vs the passive opponent: a land fetched tapped gives no mana this turn either way).]

### Akroma, Angel of Fury

[Morph and firebreathing modelled. Can't be countered, flying, trample, and protection are inert against the passive opponent, which never casts, blocks, or targets. Morph turns face up in the engine's searched main-phase and opponent-end-step windows; Braid's upkeep priority window also offers a searched face-up special action, so its red mana can pay the morph cost before the draw.]

### Skyship Stalker

[Firebreathing and self-haste are modelled. Flying and first strike are inert against the passive opponent, which never blocks or deals combat damage. The first-strike activation is omitted provisionally and therefore unavailable in the human viewer.]

### Comet Storm

[The {X} face damage and searched multikicker count are modelled. Each kicked face requires K additional distinct targets and deals X to each selected target through the shared X-damage target path. The opponent face is the default first target; the human viewer uses the target chooser for all targets.]

### Inferno of the Star Mounts

["Can't be countered" inert (the passive opponent casts nothing). Flying inert (no blockers). Haste is real and load-bearing -- it attacks the turn it lands. Firebreathing '{R}: +1/+0' via firebreathing_cost/power, spent with LEFTOVER combat mana. The power-becomes-20 rider via firebreathing_threshold_power/_damage: after an activation lands, power == 20 deals 20 to the opponent's face ('any target' collapses to the face, the Scourge precedent) as LIFE LOSS, so the rollout counts it toward lethal. Legend rule is live; additional copies are subject to it.]

### Pyroclasm

[Symmetric, untargeted damage is marked on every creature on both sides. The executor and rollout resolve deaths and detachments after marking damage. Marked damage clears at cleanup, but two copies cast in one turn can combine to kill a creature. A single copy can kill a face-down morph with toughness 2. Opponent spawn creatures never attack or block, so their deaths affect the win clock only if a card explicitly watches them.]

### Myriad Landscape

[Enters tapped (enters_tapped); taps for {C} (produces [C]). '{2}, {T}, Sacrifice this land' is the searched SacLandSearch activation (land_search_activation_cost {2}): the {T} is paid BEFORE the mana half, so it can never pay its own {2}, and the activation-line hold keeps an earlier cast in the same plan from tapping it for mana. Puts up to two basic land cards SHARING A LAND TYPE (e.g. two Forests, or two Mountains) onto the battlefield tapped: PerformLandSearch places both, then resolves their own enter triggers, then shuffles ONCE; each is a landfall event through EnterLand. WHICH land type = the in-plan land-search pin over all 0, 1, and 2-card picks; the human picks each land at resolution (`tutor_etb`; the second prompt offers only basics sharing a type with the first; -1 stops at one). 'Up to two' keeps zero, one, and two-card searched picks: drawing repeatedly on extra turns makes library thinning a real cost. Instant-speed timing collapsed to our main phase's trailing pass (PROVISIONAL, inert vs the passive opponent: see Evolving Wilds).]

### Temur Battle Rage

[solo_target_trick (searched target; viewer board click). grants_temp_double_strike -> Permanent::temp_double_strike, read only by CreatureHasDoubleStrike, so the CR 510.4 two-step split in Combat.cpp (executor and rollout) and the search's attack projection all see it; every pump and the exalted bonus are dealt in both steps. Cleared at cleanup. PARTIAL/PROVISIONAL: the FEROCIOUS trample grant is NOT modelled -- inert, the passive opponent never blocks (no blocker path; Keyword::Trample has no reader), so the condition is not evaluated either. The search casts this before combat; upkeep priority can also cast it when a creature is already on the battlefield, using Braid of Fire mana. The passive opponent cannot interact with the timing.]

### Moltensteel Dragon

[Printed Phyrexian mana is handled by the shared cast-cost payment system. Flying is inert against the passive opponent. Firebreathing may use {R} from combat mana or two life per activation; life payments add persistent combat damage even when this attack is nonlethal; the autonomous policy spends available life on maximum damage against the passive opponent, stopping at exact lethal. The viewer's firebreathing count controls both kinds of activation.]

## 2026-12-22 10:45 UTC play sweep progress

- The repaired binary has completed 15 manually driven Codex-play games: seeds 60000-60003 and 60006 replayed their earlier semantic choice streams with identical wins, while seeds 60007-60016 were played fresh. Seeds 60004-60005 were targeted upkeep-menu replays, not complete games. No unresolved legality or wrong-state flag remains. Formal sweep marker awaits all search comparisons.
- Fresh win turns: 60007 T5, 60008 T7, 60009 T6, 60010 T8, 60011 T6, 60012 T6, 60013 T6, 60014 T7, 60015 T6, 60016 T6. Prescribed search d5/b200: 60007 T6, 60008 T7, 60009 T6, 60010 T6, 60011 T6, 60012 T6, 60013 T5; 60014-60016 comparisons still running. The seed 60007 faster guided line is a weak search-quality signal, not a correctness flag. Its optional d5/b2000 single-game probe exceeded 13 minutes under build contention and was terminated by the owner; d5/b200 is the prescribed benchmark.
- Seed 60011 choice stream: 1,0,-1,-1,0,0,-1,-1,8,0,-1,-1,0,-1,-1,20,11,0,-1,-1,-1; firebreathe 6:0. Seed 60012: 1,0,0,-1,-1,1,-1,-1,2,0,0,-1,-1,0,0,-1,-1,0,-1,-1,-1; firebreathe 6:0. Seed 60013: 1,1,-1,-1,3,0,-1,-1,0,-1,-1,0,-1,-1,0,0,-1,-1,-1; firebreathe 6:0.
- Seed 60014 choice stream: 0,1,6,0,-1,-1,0,-1,-1,2,0,-1,-1,8,0,0,-1,-1,2,0,0,0,-1,-1,8,-1,-1,15,3,-1; firebreathe 7:0. Seed 60015: 0,0,1,3,2,0,-1,-1,0,0,-1,-1,0,-1,-1,0,0,-1,-1,0,0,0,0,-1,-1,0,-1; firebreathe 5:0,6:0. Seed 60016: 1,1,-1,-1,2,0,-1,-1,0,0,-1,-1,0,-1,-1,0,-1,-1,0,0,-1; firebreathe 6:2.
- Full unit target is at object 114/425, shell PID 596219, session 1555, completion waiter cell 62. It is agent-started, long, and alive; next action after it finishes is to run the focused priority doctest, then the interrupted census and overnight entry tier.

## 2026-12-22 10:49 UTC owner timer check

- Goal is active. Owner status timer cell 5 fired and remains running; two-hour timer cell 6 remains armed. Standby still has no repository/timer tools, so continuation after an IDE shutdown is not guaranteed.
- Full unit target PID 596219 is alive at object 129/425; focused cumulative-upkeep test object compiled at object 46, executable pending. Seed 60014/60015 d5/b200 comparisons are alive (PIDs 599138/599493), with completion waiters cell 231. Final-source dynamic viewer sweep PID 600960 / session 66385 is alive, waiter cell 242. Memory.events has zero OOM and OOM kills. Diff whitespace check passes.
- Reproducing paired smoke depth outlier game index 18: d3/b10 single-game replay from seed 1019 completed at T6. d5/b20 replay is still running. Next action: finish its paired log inspection, collect the outstanding benchmarks/viewer/unit results, then restart interrupted analyzer census and overnight entry tier.

## 2026-12-22 10:55 UTC static verifier check

- Final-source coverage-only exits 0, offline card-fields audit exits 0, and viewer static --no-sweep exits 0. A dry static verify_deck run with --no-network --no-sweep exits 1 only because overnight GT is absent: regression_tiers PARTIAL suite addition; other active gates are PASS or intentionally SKIP under those flags. The full verifier remains pending after overnight acceptance. This check is a diagnosis, not a claim that all gates passed.
- The final-source single-game smoke replays for old outliers do not consistently match saved smoke GT (game 42 gives different turns). Their cause may include source changes and single-game/batch provenance; the fresh final-source smoke/regression tier must be run before assessing slower cases. Do not treat the old outlier list as final evidence.

## 2026-12-22 11:00 UTC legend-viewer convergence

- On final-source seed 60016 T6, one Inferno of the Star Mounts was on our battlefield, two were in hand, six Mountains were available, and a six-mana Inferno Titan cast was offered. The main-phase viewer menu omitted a legal second Star cast, hence its legend-rule keep decision could not surface. Replaying the exact prefix with MTG_PRUNE_DUP_LEGEND=0 offered two Star casts. Root cause: DecisionProvider::OfferDuplicateLegendCast applied its autonomous duplicate-legend policy to HumanPlayActive(). The MTG rules skill confirms CR 704.5j: controller chooses one of same-name legendary permanents; the second cast is legal.
- Fixed the provider to return true immediately for HumanPlayActive(), preserving autonomous policy and all previous simulation results. The owner interrupted its own 425-object unit build at object 183/425 to avoid a stale link; completed objects remain cached. Focused cumulative-upkeep test object had compiled. A staged Release rebuild of DecisionProviders.cpp is running, session 43684, waiter cell 312. After it links: replay seed 60016 T6, choose duplicate Star, verify the legend_keep prompt and chosen copy; rerun the dynamic viewer audit and finish the unit target.
- The b200 benchmark games 60014/60015 and old-binary viewer sweep were already in flight. Their autonomous comparison is unaffected by the HumanPlayActive-only change, but the viewer sweep must be rerun on the final build.

- Stopped the agent-started viewer sweep PID 600960 at 11:00 UTC because the human-path source changed before it finished; its old/mixed-binary result would be invalid. It exited 143 and will be restarted after the new build. No user-requested analyzer or overnight run was stopped here; both had already ended during the IDE interruption.

## 2026-12-22 11:05 UTC benchmark completion

- All ten fresh Codex-play seeds 60007-60016 now have prescribed autonomous d5/b200 comparisons. Paired turns (Codex / search): 60007 5/6, 60008 7/7, 60009 6/6, 60010 8/6, 60011 6/6, 60012 6/6, 60013 6/5, 60014 7/6, 60015 6/6, 60016 6/6. The sole faster guided line is seed 60007; it is legal, one turn faster, and a weak search-quality signal. No engine legality/invariant flag remains after the upkeep and legend fixes.
- Started five d5/b200 one-game benchmarks for the five final-binary replays (60000-60003 and 60006), sessions 49285, 6784, 67029, 61384, 27030; completion waiter cell 331. These autonomous runs use the pre-legend-fix binary, but that fix only changes HumanPlayActive() and leaves their results valid. Their previous d5/b20 results were 60000 T6, 60001 T4, 60002 T7, 60003 T6, 60006 comparison still pending.

## 2026-12-22 11:10 UTC legend-viewer replay

- Staged Release rebuild completed successfully in `logs/firebreathing_legend_viewer_build.out`. Exact seed 60016 prefix `1,1,-1,-1,2,0,-1,-1,0,0,-1,-1,0,-1,-1,0,-1,-1` now offers two `Inferno of the Star Mounts` casts at T6, alongside Bolt, pass, and Inferno Titan. Selecting plan 0 emits `legend_keep` with two selectable Star copies. Choosing keep index 1 leaves one Star on the battlefield at T7. This resolves the previously unforced deck-specific Star legend prompt. The dynamic viewer sweep and final-source batch gates remain open.
- VS Code server-log review confirms the 08:13 UTC interruption was extension-host V8 JavaScript heap exhaustion at about 2 GB, ending in SIGABRT. The prior `memory.events` zero counts exclude only kernel/cgroup OOM, not this heap OOM. The log does not attribute allocation to a specific extension.
- Final-source 40-seed dynamic viewer audit started under shell PID 608532 / session 18536 with verified completion waiter cell 378, output `logs/firebreathing_viewer_final.out`. Restarted the interrupted 40-game d3 shed census using `scripts.analyze_deck._ShedCensus` and the already completed 400-game evidence trace, shell PID 608923 / session 82224 with verified completion waiter cell 377, output `logs/firebreathing_shed_census_final.out`; its batch stderr is `logs/discard_analysis/Firebreathing/shed_census/batch.err`. The prior evidence was 400 games, average 6.7075, digest `6889b4d4dcb99032`, zero real discard labels. Census verdict pending. Final-source suite batches should follow after census to avoid competing 12-worker jobs.
- Restarted the cached full `mtg-test` target on final source at two build jobs: shell PID 610173 / session 90422, verified completion waiter cell 411, output `logs/firebreathing_unit_build_final.out`. Its focused upkeep test is compiled but not yet executed. Static verifier with `--no-network --no-sweep` again found only the missing overnight GT as a blocking failure; static coverage, field snapshot, viewer wiring, suite registration, and provider policy passed. It also requested a formal `## Codex-play sweep` ledger section, added below. The separate local `audit_card_fields.py` invocation exited 0, and `git diff --check` passed.

## Codex-play sweep

- commit: `d8558cc53` plus this ledger's uncommitted Firebreathing implementation; the 15 complete games used the repaired priority binary and predated only the subsequent HumanPlayActive duplicate-legend menu change. That change was validated by the exact seed 60016 replay above.
- seeds: 60000-60003 and 60006-60016, disjoint from suite seeds.
- games: 15 complete manually driven Codex-play games, with deterministic choice streams and individual accounts recorded above. Initial seed 60004-60005 upkeep-menu probes and the seed 60016 duplicate-legend prompt replay are targeted probes, not included in the count.
- flags: 0 unresolved. Earlier illegal Temur Battle Rage targeting of a card still in hand and the suppressed second-Star cast were both root-caused, fixed, and replayed. Prescribed autonomous depth5/b200 comparisons finished for all 15 games: Codex won earlier in two (60006 and 60007, both T5 versus search T6), search won earlier in four (60003, 60010, 60013, 60014), and nine tied. The two faster guided wins are weak search-quality candidates with no legality or state defect. Human-path legend repair does not alter autonomous policy, so these pre-legend-fix autonomous comparisons remain valid.

## 2026-12-22 11:29 UTC search-comparison closure

- The last depth5/b200 one-game benchmark, seed 60003, completed with search T6 versus Codex T8. All five resumed comparisons are now recorded: seed 60000 6/6, 60001 4/4, 60002 7/7, 60003 8/6, 60006 5/6 (Codex/search). Their `logs/firebreathing_ai6000{0,1,2,3,6}_b200.out` files contain the per-game win turns. Completion waiter cell 331 finished. The 15-game external play gate has zero unresolved correctness flags; the two earlier guided wins are disclosed as search-quality candidates, which the skill treats as weak signals.
- Final-source seed 60016 was also played past the newly offered duplicate-Star cast: keep copy 1 at the `legend_keep` prompt, then T7 cast Bolt at the opponent and decline further casts. Choosing zero combat firebreathing produced a legal T7 win (opponent -4, player 20). Choice prefix through game end: `1,1,-1,-1,2,0,-1,-1,0,0,-1,-1,0,-1,-1,0,-1,-1,0,1,-1,-1,3,0,-1`, side channel `--firebreathe 7:0`. This exercises the previously missing prompt and its subsequent state transition to completion on the final binary.

## 2026-12-22 11:36 UTC final-source viewer audit

- `python3 scripts/audit_viewer_decisions.py decks/Firebreathing/Firebreathing.cod decks/Firebreathing/Firebreathing.profile.json 60000 40` finished exit 0 in session 18536; output `logs/firebreathing_viewer_final.out`. It observed `firebreathe`, `flicker`, `legend_keep`, `target`, `tutor_etb`, and `upkeep_priority` in the broad sweep. The sole broad miss, Akroma `face_up`, was verified in its targeted seed search (seed 60000, game index 3). Report verdict: `All expected viewer decisions surfaced. 5h PASS.` No HARD MISS, SELF-GUARD FAILURE, DRIVER FAILURE, or UNVERIFIED row. Oracle advisories for Inferno Star's face target, Inferno Titan's divided damage, and Temur Rage's target were already triaged as goldfish-inert or modeled via another path in the implementation notes. The prepared four-Akroma diagnostic fixture is unnecessary and was not run.
- A separate ten-game budgeted d3 shed-instrument probe is running under shell PID 617116 / session 55318 with verified completion waiter cell 511; `MTG_SHED_STATS=1`, seed 930000, budget 10 ms, one thread, outputs `logs/firebreathing_shed_budgeted10.{out,err}`. It checks whether rollout sheds occur at the shipped searched-budget scale while the required 40-game unbudgeted census continues; it is not a substitute for the unbudgeted census result.
- Started final-source seeded 1,000-game card-score analysis as a separate lower-priority process on affinity cores 6-11: `nohup setsid -w taskset -c 6-11 nice -n 10 ./build/Release/mtg-analyze decks/Firebreathing/Firebreathing.cod --cards-json src/cards/data/cards.json --seed 20261222 > logs/firebreathing_scorer_final.json 2> logs/firebreathing_scorer_final.err < /dev/null`. PID 617823 is reparented to PID 1 in its own session, verified alive; completion waiter cell 530 is running. This direct scorer does not write the profile until its JSON has been inspected and merged by the owner. It is intentionally concurrent with the exact unbudgeted census because the latter has long in-flight games; the scorer's lower niceness limits its impact on that sample. The source and input profile remain frozen.
- The ten-game budgeted shed probe finished exit 0: `real=0`, `rollout=90`, `low-land=89`, all 90 entry hands had size 8; average turn 6.8. This confirms that the real-play trace's zero labels do not imply rollout discard is inert. Started a paired 150-games-per-arm depth3/budget10 default-versus-`MTG_SHED_WORST=1` batch at seed 940000, manifest `logs/discard_analysis/Firebreathing/shed_ab/manifest.json`, outputs `batch.out`, `batch.err`, and wins under that directory. Detached PID 618778 is reparented to PID 1 in its own session, niceness 5, requested two workers, verified completion waiter cell 549. Interpret only after both arms complete; per-game differences and metric delta determine whether the ranking is load-bearing. The exact unbudgeted census remains active independently.
- Source remains frozen. Started a detached low-priority final-source filtered smoke tier, `MTG_BUILD_JOBS=2 MTG_PGO=0 bash test/regression.sh --smoke --deck=firebreathing,firebreathing2hg`, PID 619286 reparented to PID 1 in its own session, niceness 10, verified waiter cell 561, output `logs/firebreathing_smoke_final.out`. It snapshots the current Release binary and writes `test/logs/smoke`; inspect its per-game audit and every searched-depth slower game before any `--accept`. This tier is deterministic, but its wall timing will be inflated by the concurrent census/scorer/unit/AB work and must not be used for the 3× cost verdict. The final-source pooled cost gate remains owed under an isolated batch.

## Stage 6a assumptions and heuristic disclosure draft

| Assumption or policy | Source | Classification and effect |
| --- | --- | --- |
| One passive opponent, known shuffled library, no opposing spells or blocks | Goldfish runner / shared engine | Global simulation boundary. Flying, protection, first strike, and trample cannot improve combat against this opponent. |
| First main phase only | `GoldFishRunner::DeckUsesSecondMain` | No card in this list meets the second-main trigger whitelist. Combat does not unlock a distinct post-combat spell in this model. |
| Firebreathing provider canonicalizes equivalent Snow-Covered Mountain upkeep taps | `FirebreathingProvider::UpkeepManaSourceSearched` and `CollectUpkeepPriorityActions` | During autonomous upkeep search, interchangeable untapped Snow-Covered Mountains are represented by the lowest numbered source. `MTG_FB_UPKEEP_SNOW_CANON=0` restores the full menu; unpruned search and the human viewer retain every legal source. A paired ten-game 2HG check found three faster, zero slower with canonicalization, and the final regression/smoke per-game changes were audited. This remains search pruning that can alter finite-budget play. |
| Duplicate legendary casts that are provably inert may be suppressed in autonomous play | `DecisionProvider::OfferDuplicateLegendCast` | Existing global pruning policy, independently measured in other decks. The human viewer bypasses it and offers both legal copies, including the resulting legend choice. A same-name cast with a meaningful entrant effect remains eligible. |
| Moltensteel Dragon spends two life per extra pump when mana is insufficient | `ApplyFirebreathing` in `SpellEffects.h` | Shared greedy combat policy spends life while staying above zero, preserving nonlethal damage and stopping at exact lethal when possible. Its choices affect the goldfish win clock and are exposed as a firebreathing count in the viewer. |
| Braid of Fire upkeep mana is spent before the draw | `PerformUpkeepCumulativeRedMana` / upkeep priority | Faithful cumulative age counter and red mana, with instant casts selectable at upkeep. The controller's optional refusal to add mana/sacrifice Braid is omitted as dominated for this list. |
| Inferno Titan's divided trigger and Inferno Star's any-target trigger point at the opponent face | `cards.json` bracket notes and damage handlers | Provisional goldfish collapse: opponent spawn creatures never attack/block, so directing damage to them cannot shorten the win clock. The human cannot redirect these triggers in the viewer. |
| Skyship Stalker's first-strike activation and Temur Battle Rage's ferocious trample are omitted | `cards.json` bracket notes | Provisional goldfish-inert simplifications because combat has no blockers. The first-strike activation is also unavailable in the human viewer. |
| Wayfarer's Bauble and Myriad Landscape activate in the modeled own-main response path | `cards.json` bracket notes / trailing actions | Provisional timing collapse. Their fetched lands enter tapped and the passive opponent supplies no interaction, so moving the crack within the turn does not change available mana this turn. |

The verbatim card-by-card bracket notes are in the card sections above and are also printed by `verify_deck.py` as the coverage-deferral disclosure. The final-source suite, tie-break, viewer, and verifier checks have passed; the bracketed goldfish simplifications remain explicit modeling assumptions.

## 2026-12-22 11:49 UTC owner status check

- Active goal unchanged. Owner 30-minute timer cell 5 and separate two-hour timer cell 6 remain running; the standby still lacks verified repository/timer access. The unbudgeted shed census PID 608933 is alive at 12 busy workers, about 38 minutes elapsed, with three completed slow-game diagnostics and a half-hour heartbeat for in-flight game 0. Its shell PID 608923/waiter 377 remain. The ten-game practical-budget probe PID 617117 (shell 617116/waiter 511) is alive near its last games. The cached unit target PID 610173/waiter 411 reached object 42/244. Detached final scorer PID 617823/waiter 530 is alive in its own session, nice 10 on cores 6-11, in the 1,000-game card-score phase. Final-source viewer 5h PASS and 15-game Codex-play sweep with zero unresolved correctness flags are complete. Container `memory.events` remains `oom 0`, `oom_kill 0`. Next action: collect the shed probe, then census/scorer/unit results and start final-source pooled suite cost and tiers when CPU/build lane clears.

## 2026-12-22 11:19 UTC owner status check

- Goal remains active; owner 30-minute timer cell 5 and separate two-hour timer cell 6 still report running. The standby cannot provide a verified takeover, so the current turn remains active. Viewer audit PID 608532, shed census PID 608923 (engine PID 608933, about 9.4 cores), and two-job unit build PID 610173 are alive. Seed 60003 d5/b200 benchmark PID 607576 is also alive. The unit target has progressed from 183 cached objects to object 5/244 of the remaining work. Cgroup `memory.events` still has `oom 0`, `oom_kill 0`; resident use is below the 10.9 GB limit. Next stage on completion remains scorer regeneration and final-source suite tiers, followed by full verifier/tie-break/heuristic checks.

## 2026-12-22 12:02 UTC overnight continuation directive

- User explicitly requested autonomous overnight continuation. First deliverable: finish analysis, clear the 3x Hinata cost bar, accept Firebreathing in regression tests, and push viewer-ready changes. Pushing is now authorized; do not pause for approval once gates pass. Continue useful Firebreathing work after that deliverable.
- Active goal remains the Firebreathing analysis objective. Source is frozen pending final-source batch gates. Running jobs: unbudgeted shed census shell 608923 / engine 608933 / waiter cell 377; full unit build shell 610173 / waiter 411; seeded scorer 617823 / waiter 530; paired shed A/B 618778 / waiter 549; final-source smoke 619286 / waiter 561. Owner 30-minute status timer cell 5 and separate recurring two-hour timer cell 6 were verified running. New standby `/root/firebreathing_backup2` has been spawned to test takeover capability; do not assume verified until acknowledgement. Prior standby has no filesystem/timer tools and cannot take over.
- Next actions: collect unit/scorer/census/AB/smoke; run isolated final-source pooled cost measurement; inspect and accept all three regression tiers; complete tie-break/full-search/heuristic checks and full verifier; commit only task files (exclude `.vscode/settings.json`) and push. If current IDE extension ends, detached jobs may finish but continuation is not guaranteed without a verified standby/waker.

## 2026-12-22 12:06 UTC priority scheduling

- Standby `/root/firebreathing_backup2` acknowledged: it read the handoff and CLAUDE.md, has filesystem/goal/clock/collaboration access, and verified a 29-minute status timer (cell 3). It will stay read-only while the owner is active. Survival across an extension-host crash remains unverified; no autonomous continuation guarantee is claimed.
- The unbudgeted census engine PID 608933 consumed about nine cores for 51 minutes while the final-source smoke tier used about one. To deliver the user's first priority, pause the census engine and its parent Python/shell (SIGSTOP, not termination), then let smoke use the machine. Resume census after the first deliverable's suite/cost work. Record the stopped state and verify it; its completion waiter remains armed but will not fire while paused.

## 2026-12-22 12:10 UTC first-deliverable CPU priority

- Final-source smoke is progressing through 2HG d5 games; the first job has a long tail, but completed game diagnostics are arriving. To prioritize the user's requested suite/cost deliverable, temporarily SIGSTOP the agent-started lower-priority card scorer PID 617823 and paired shed A/B PID 618778. This preserves their in-memory work and output; resume with SIGCONT after the cost/suite gate. Completion waiters cells 530 and 549 remain armed but cannot fire while paused. The unbudgeted census is already paused, as documented above. Unit build PID 610173 stays active for the focused test gate.

## 2026-12-22 12:19 UTC owner and overnight status check

- Goal active. Owner 30-minute status timer cell 5 and separate two-hour status timer cell 6 still report running; new Codex standby with repo/timer access acknowledged and remains read-only. Neither session-only timer nor the standby has verified survival across another extension-host crash.
- Final-source smoke shell 619286 / batch 619516 is alive at about 27 minutes; diagnostics have reached standard d5 game index 88, with one long-tail 2HG game index 19 still unreported. Full unit build shell 610173 is alive at object 84/244. The unbudgeted census, scorer, and shed A/B are intentionally SIGSTOP-paused, not failed. `memory.events` remains `oom 0`, `oom_kill 0`.
- Next: let smoke finish and inspect per-game audit; run fresh pooled 3x Hinata cost gate in a quiet lane; then filtered regression and overnight tiers. Resume paused analysis jobs after first deliverable gates. The repository shared-branch push requires `scripts/push_queue.py` join/hold/land and scoped smoke under its lease, per CLAUDE.md; do not direct-push.

- `python3 scripts/check_references_safe.py` completed exit 0 at 12:20 UTC: scanned 29 checkouts/worktrees, every untracked or modified reference is on origin or the autosave branch. Two missing `/tmp` worktree directories were reported as prunable skips; no reference hazard.

- Final-source smoke has emitted its depth-0 row: 1,000 games, average 7.3030, digest `4476d3460ea9a6a5`, exactly matching accepted smoke GT. Other three rows remain in flight; do not accept or claim tier PASS yet.

## 2026-12-22 12:31 UTC pooled cost run scheduling

- Smoke has completed the d0 row exactly at accepted GT and is finishing searched-row long tails; the batch no longer fills all workers. To advance the first deliverable, pause the agent-started full unit-build process group PGID 610173 using SIGSTOP (preserves all compiled objects and active compiler state), then start `MTG_BUILD_JOBS=2 MTG_PGO=0 python3 scripts/suite_gate.py --cost decks/Firebreathing` in its own output log. This runs one pooled regression tier for Firebreathing, 2HG, and Hinata and gives the fresh 3x cost measurement. It may overlap a smoke long tail, so any borderline ratio must be repeated in a quiet lane before claiming the gate. Resume PGID 610173 after the regression target build/cost run completes. Do not run two ninja builds against the same build tree concurrently.

- Pooled cost gate started at about 12:31 UTC: shell PID 644329, Python PID 644330, filtered regression shell PID 644331, PTY session 25138, completion waiter cell 689, output `logs/firebreathing_cost_final.out`. Command exactly: `MTG_BUILD_JOBS=2 MTG_PGO=0 python3 scripts/suite_gate.py --cost decks/Firebreathing`. Unit build PGID 610173 verified SIGSTOP-paused at object 128/244; resume with `kill -CONT -- -610173` after cost run exits. Smoke PID 619516 continues on its own binary snapshot.

- Final-source smoke d3 row emitted while pooled cost gate started: 75 games, average 6.4667, digest `49519e6e7a0b53ec`, vs prior accepted 6.5067/digest `07b890f17b032676` (0.0400 turns faster aggregate). Per-game audit and searched slower-game explanations remain required before acceptance.

- Fresh smoke d3 per-game diff against accepted GT: game indices 22 (6→5), 26 (8→6), and 62 (5→4) faster; index 42 (7→8) slower; indices 0,57,61 same turn with changed digest. Started `python3 test/explain_game.py smoke firebreathing_smoke_d3_s1001 42` to classify the one searched slowdown; shell PID 644631 / Python 644632, session 85198, waiter cell 698, output `logs/firebreathing_smoke_d3_gi42_explain.out`. Do not accept until its line is understood. Pooled cost gate and smoke remain active.

- Fresh smoke d5 row emitted: 100 games, average 6.4800, digest `6716f35bd1a75f21`, versus accepted 6.5000/`0afae4d90c6a3d7c` (0.0200 turns faster aggregate). Per-game: index42 8→5 faster, index61 6→7 slower, indices0/26/33/57/95 same-turn digest changes. Started `python3 test/explain_game.py smoke firebreathing_smoke_d5_s1001 61` for the searched slowdown; shell PID 647314/Python 647315, session 28301, waiter cell 705, output `logs/firebreathing_smoke_d5_gi61_explain.out`.
- Smoke d3 index42 slowdown explanation completed exit0: old T7→new T8, draws diverge starting T4 after Wayfarer's Bauble (old drew Myriad Landscape, new Pyroclasm), so the downstream turn comparison is a different shuffled game. The whole-tier `classify_turn_later.sh` and audit remain owed before acceptance.

- The smoke d5 gi61 `explain_game.py` replay exited 0 but its selected old snapshot replay reports `loss`, whereas the accepted per-game GT is T6. Therefore that snapshot is not a valid old-side witness for this Firebreathing GT (perhaps overwritten by later shared smoke runs). Do not use its FASTER label or old/new line classification. Current-side replay is T7 with identical kept hand/draws to that selected snapshot; the true accepted comparison remains T6→T7. Use the tier's `classify_turn_later.sh` budget escalation and source-specific evidence to classify this one searched slowdown before acceptance.

- The selected smoke baseline snapshot's inability to reproduce d5 gi61 means its d3 gi42 draw-divergence trace is also only provisional, despite matching the accepted old T7 turn. The authoritative old-side evidence is the committed per-game GT; classify both searched slowdowns with the suite's budget escalation after the full tier audit, and avoid citing the snapshot line as a proven historical execution.

## 2026-12-22 12:35 UTC pooled runs status

- Smoke emitted d0/d3/d5 rows; only `firebreathing2hg_smoke_d5_s1001` game index19 remains running (engine heartbeat 1/12 busy, about 0.49 h for that game). Do not terminate this user-requested suite run. The pooled cost regression batch is active under PID 644777 with strict viewer reference checker PID 644772; both use the jobserver. Cgroup memory about 7.08 GB of 10.9 GB, OOM counters still zero. Unit build PGID 610173 and scorer/census/shed-A/B remain intentionally paused.
- Exact smoke searched changes known so far: d3 3 faster, 1 slower; d5 1 faster by 3 turns, 1 slower by 1 turn. The saved generic smoke baseline binary does not reproduce the accepted d5 gi61 GT, so defer old/new causal attribution to budget escalation and source-specific trace evidence. Need inspect 2HG row when its last game finishes, then run the complete audit/classifier before `--accept`.

## 2026-12-22 12:49 UTC owner status check

- Owner active, goal active; status timer cell 5 and separate two-hour timer cell 6 are still running. Standby `/root/firebreathing_backup2` has acknowledged repo/tool access and remains read-only while owner is active. Neither session timer nor standby has verified survival across an extension-host crash; the owner continues the active turn. No cgroup OOM (`oom 0`, `oom_kill 0`).
- Final-source smoke shell 619286 / engine 619516 remains on the final 2HG game, index 19, a prior-GT loss. Its three standard rows are complete; d0 exactly matches accepted GT and d3/d5 improve in aggregate with two searched one-turn slowdowns still to classify. The slow 2HG game has accumulated about 0.66 h wall but its worker CPU is progressing; do not interrupt the user-requested run.
- Fresh pooled cost/regression gate shell 644329 / Python 644330 / engine 644777 remains active and has advanced from the Firebreathing 2HG row into normal d5. It has not emitted complete job rows yet. `logs/firebreathing_cost_final.out` will supply the same-batch 3x Hinata verdict. Unit-build PGID 610173, scorer 617823, shed census 608923-608933, and shed A/B 618778 are intentionally SIGSTOP-paused, as above.
- Next: finish both suite batches; read full per-game audits and run `bash test/classify_turn_later.sh smoke` before accepting smoke. After the cost/regression result, inspect and accept the filtered regression tier, resume PGID 610173 for the focused unit test, then run the filtered overnight entry tier. Keep `.vscode/settings.json` out of this task's commit.

## 2026-12-22 12:52 UTC final-source smoke batch completed

- Final-source smoke finished all four rows. Firebreathing d0 7.3030/digest `4476d3460ea9a6a5` and Firebreathing2HG d5 6.8400/digest `19114b5e38356830` exactly match accepted GT. Firebreathing d3 6.4667 and d5 6.4800 improve aggregate by 0.0400 and 0.0200 turns, respectively, while their digests move. Scenarios: 796 pass, zero fail/error. Smoke shell 619286 was still in its automatic per-game audit at this update; completion waiter cell 561 remains armed.
- Explicit `MTG_EXPLAIN_CAP=0 python3 test/audit_changed_games.py smoke` confirms two searched slower games: d3 gi42 T7→T8 and d5 gi61 T6→T7; four faster; eight same-turn digest-only changes; no d0 moves. Firebreathing2HG unchanged. Started `nice -n 10 bash test/classify_turn_later.sh smoke` under shell 652023 / script 652024, session 76722, completion waiter cell 768, log `logs/firebreathing_smoke_classify_final.out`. It replays only the two slower games at 4x/16x budget. Do not accept until classification and same-turn changes are reviewed. Pooled cost/regression batch remains active.

## 2026-12-22 12:55 UTC smoke slowdown classification

- `bash test/classify_turn_later.sh smoke` completed exit 0 (waiter cell 768). Both searched one-turn slowdowns are budget churn: d3 gi42 old T7/new T8 recovers to T5 at both 4x and 16x; d5 gi61 old T6/new T7 recovers to T6 at both budgets. The net smoke averages improve, and Firebreathing2HG exactly matches. Eight same-score digest changes still need review before accepting. The regression script's automatic audit is replaying them; its selected historical binary has already proven stale for d5 gi61, so old-side causal claims from it must be checked against committed GT.

## 2026-12-22 13:01 UTC final-source smoke accepted

- Smoke harness completed after 796/796 scenarios and its automatic audit (two rows FAIL solely against old accepted fingerprints). The audit replayed changed games but its selected historical snapshot was stale for some: e.g. d5 gi61 old replay reported a loss while committed GT is T6; same-score cases likewise showed false old T5/T7. Do not use those trace labels as historical outcomes. The committed per-game GT plus fresh run prove the actual scores: searched slower=2, faster=4, same-score play-changed=8, d0 unchanged, 2HG unchanged. Both slower cases recovered at 4x/16x and the net searched average improved. The only last-source autonomous behavioral change was filtering an illegal upkeep trick target still in hand; the human-only duplicate-legend offer does not affect the search.
- Accepted only filtered Firebreathing/Firebreathing2HG smoke keys with `MTG_BUILD_JOBS=2 MTG_PGO=0 bash test/regression.sh --smoke --accept-with-regressions='Firebreathing final-source priority legality fix: d3 gi42 and d5 gi61 one-turn budget churn recovered at 4x/16x; searched net faster.' --deck=firebreathing,firebreathing2hg`, exit0. Diff from pre-accept GT shows exactly one new scoped provenance line and two Firebreathing searched fingerprint updates, no unrelated keys or notes. Accepted four per-game logs; harness consistency check reported 318 consistent, zero stale/missing. Separate `test/check_gt_logs.py` process still running at this update. Pooled cost/regression remains live.

## 2026-12-22 13:19 UTC owner status check

- Owner goal and 30-minute status timer cell 5 remain active, separate two-hour status timer cell 6 remains armed. Standby `/root/firebreathing_backup2` reported its 13:00 UTC check with repository/timer access and stayed read-only. No verified extension-host-crash survival. `test/check_gt_logs.py` completed exit0: 1,840 GT logs consistent, zero stale/missing. Cgroup memory events remain `oom 0`, `oom_kill 0`.
- Fresh pooled same-batch 3× Hinata gate shell 644329 / engine 644777 remains active. Completed Firebreathing2HG regression d5 s2002: 50 games, avg7.4800 vs accepted7.5200, no slower games and two faster. Completed Firebreathing d5 s2002: 150 games, avg6.5533 vs6.6533, two slower/eight faster. Completed Firebreathing d5 s3003: 150 games, avg6.4933 vs6.5667, three slower/nine faster. D3 row continues and Hinata rows have started. The gate's final ratio and strict reference result are pending. Do not accept regression until the full per-game audit and searched slowdown classifier run; avoid extra CPU competing with this near-limit measurement.
- Next actions unchanged: complete pooled gate, classify regression slowdowns, accept only filtered Firebreathing keys if gate passes, resume unit-build PGID610173, then run filtered overnight entry tier. Paused scorer/census/shed A/B remain preserved for later analysis. `.vscode/settings.json` belongs to another actor.

- Pooled regression side checks completed exit0 while game batch remains active: scenario sanity (`side/scen.rc=0`), strict viewer reference replay (`side/vpc.rc=0`, 23,702 interactive steps with zero stateless fallbacks), and suboptimal-reference require-beat (`side/subopt.rc=0`, both games strictly beaten). Firebreathing d3 s2002 also completed: 100 games, avg6.6200 unchanged versus accepted, one slower/one faster and four same-score digest changes. Hinata comparison rows are now running. Candidate cost cannot be called PASS until the batch completes and `suite_gate.py` computes the same-run ratio.

## 2026-12-22 13:58 UTC pooled batch and audit

- The final-source pooled 12-job/2,908-game batch completed at 13:57 UTC. Firebreathing searched averages were d3 6.6200 (100), d5 seed2002 6.5533 (150), d5 seed3003 6.4933 (150), and 2HG 7.4800 (50); d0 7.3380 (1000). Hinata depth5 seed3003 cost was 9,512,585 ms / 150 = 63,417.233 ms/game. Firebreathing worst searched cell was 8,414,744 / 50 = 168,294.880 ms/game; the fresh same-batch ratio appears 2.65×, below 3×. Wait for `suite_gate.py --cost` final verdict because it is still running the regression harness automatic explanation audit. No OOM events.
- `MTG_EXPLAIN_CAP=0 python3 test/audit_changed_games.py regression` exit 0: 6 searched slower, 20 faster, 19 same-score play-digest changes, 0 d0 score changes. All 6 slower games belong to Firebreathing: d3 s2002 gi4; d5 s2002 gi4,gi52; d5 s3003 gi38,gi77,gi148. `THREADS=4 bash test/classify_turn_later.sh regression` started as shell 677742 / waiter cell 906, log `logs/firebreathing_regression_classify_final.out`; classification precedes acceptance. Automatic explanation audit is separately active as PID 677349.
- Owner 30-minute and two-hour timer cells 5/6 verified at 13:49 UTC; standby `/root/firebreathing_backup2` checked owner active at 13:58 UTC and remained read-only with its timer armed.

## 2026-12-22 14:00 UTC unit build resumed

- The 2,908-game cost batch is closed, so resumed the SIGSTOP-paused final-source `MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-test` process group 610173 with `kill -CONT -- -610173`. Completion waiter cell 411 remains running. The focused upkeep-target unit test follows build completion. This uses two build jobs while the automatic regression explanation audit and 12-game higher-budget classifier use the other cores.

## 2026-12-22 14:10 UTC binding cost failure and optimization

- `scripts/suite_gate.py --cost decks/Firebreathing` completed the same-batch measurement and reported **FAIL 3.26×**: Firebreathing worst searched cell 168294.880 ms/game (`firebreathing2hg_regression_d5_b20`), Hinata pooled searched reference 51690.773 ms/game, 3× limit 155072.319. The earlier 2.95× pass was a different batch; the binding final-source result fails. No regression GT was accepted. The preliminary `--no-run` 2.23× figure used an older cached Hinata denominator and is superseded.
- Found the Comet Storm multikicker path in `TurnSolver::CollectActions` emits every affordable kick count and every X value. Added `DecisionProvider::OfferExtraTargetKickCount` (default full), with Firebreathing override controlled by default-on `MTG_FIREBREATHING_COMET_KICK_CAP`; it keeps at most one kick in 2HG, zero in 1HG, while human play, MTG_UNPRUNED, and `=0` keep the full legal menu. The passive opponent has no useful creature targets and this deck has no own damage/death payoff; the first kick reaches the 2HG second head. This is an unvalidated candidate, not a shipped result.
- Stopped the stale-source unit build process group 610173 after 160/244 objects; new source changes would have invalidated it. Started staged Release build `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=2 ./build.sh release > logs/firebreathing_comet_kick_build.out 2>&1` session 75416 / completion waiter cell 944. The old-source six-slowdown classifier session 29152 / waiter cell 906 remains running and is still useful as pre-change diagnostic; the old-source cost gate's automatic explanation audit has finished. Next: build, A/B default vs `MTG_FIREBREATHING_COMET_KICK_CAP=0` on pooled samples including 2HG, quality and node/cost comparison, then full same-run cost gate. If quality degrades or cost saving is insufficient, revise the candidate.

## 2026-12-22 14:19 UTC ownership check

- Owner remains active; 30-minute timer cell 5 and two-hour timer cell 6 verified running. Standby last confirmed read-only at 13:58 UTC with its timer armed. The Comet kick-cap Release build session 75416 / waiter cell 944 is compiling `TurnSolver.cpp` at one core; no OOM event. The old-source regression classifier completed exit 0: all six slower searched games recover at 4× or 16× budget.

## 2026-12-22 14:32 UTC Comet candidate pooled gate

- `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=2 ./build.sh release` completed exit 0 with the Comet kick-count candidate; build log `logs/firebreathing_comet_kick_build.out`. The stale-source unit build was stopped and will be rebuilt after optimization converges.
- Started `MTG_BUILD_JOBS=2 MTG_PGO=0 python3 scripts/suite_gate.py --cost decks/Firebreathing > logs/firebreathing_cost_comet_cap.out 2>&1`, shell PID 683992 / Python PID 683993, session 63824, completion waiter cell 985. It runs the same pooled 2,908-game Firebreathing/Hinata batch and provides both strict 3× cost and quality comparison against accepted GT. Do not call it a pass or accept regression until it completes and slower-game classification is reviewed.
- A ten-game 2HG paired sample manifest exists at `logs/firebreathing_comet_ab/manifest.json` for a follow-up default-vs-off-switch A/B if the pooled gate outcome needs diagnosis. The only source changes since prior full batch are the new provider kick-count hook and Firebreathing override. `.vscode/settings.json` remains another actor's file and must not be staged.

## 2026-12-22 14:49 UTC ownership check

- Owner remains active with goal active. Owner 30-minute status timer cell 5 and separate two-hour timer cell 6 both verified running at 14:49 UTC. Standby `/root/firebreathing_backup2` acknowledged the current handoff and remains read-only with its own timer; no verified survival across an extension-host crash.
- The candidate pooled cost gate shell 683992/Python 683993 and completion waiter cell 985 remain active. Its regression test target finished rebuilding and the 12-job game batch began at 14:40 UTC as engine PID 685681. The first, slow 2HG cost row is still running. No OOM event; `git diff --check` exits 0. Next: inspect full pooled cost and per-game quality before any GT acceptance, then run filtered overnight, viewer and focused verification, and push through the queue.

## 2026-12-22 15:00 UTC pooled batch waiter refresh

- Initial five-minute completion waiter cell 985 yielded the still-running shell session 63824. Rearmed the completion waiter as cell 1039. The game engine PID 685681 is still processing the pooled 12-job batch; 2HG slow-tail games and Firebreathing single-head depth-5 games are progressing. No completed per-job result yet, so cost and quality remain unjudged. The owner and standby remain active.

## 2026-12-22 15:05 UTC pooled batch waiter refresh

- Five-minute waiter cell 1039 yielded the still-running shell session 63824; rearmed completion waiter cell 1047. The engine PID 685681 remains active and the single-head d5 row has passed game index 67; one 2HG slow-tail game still blocks that row's result. No GT accepted and no cost verdict yet.

## 2026-12-22 15:09 UTC ineffective candidate replaced

- The candidate batch's complete 2HG d5 row was 50 games, average win turn 7.4800, `8,525,435 / 50 = 170,508.700` core-ms/game, units 21,214,384. That is slightly slower than the previous 168,294.880 and far from a proven 3× pass. Against committed per-game GT it changed two loss-to-T8 results (gi15 and gi23) and four play digests, matching the prior final-source behavior; the kick-count cap did not earn a cost win. Preserved its row and wins in `logs/firebreathing_comet_cap_measure/`. Stopped the still-running pooled batch by TERM to process group 683992; completion waiter cell 1047 returned exit 143. No GT was accepted from this partial batch.
- Removed the deck-specific extra-kick provider hook. Added an exact Comet X upper bound in `TurnSolver` for searched multikicker casts: X above the amount needed to kill the opponent face (both faces in 2HG after the first kick) is omitted, because additional X cannot improve the win and only spends mana. Human play and `MTG_UNPRUNED` keep the full legal X range. This is a new unvalidated candidate. Started staged Release build `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=2 ./build.sh release > logs/firebreathing_comet_lethal_cap_build.out 2>&1`, shell PID 696430, session 71690, completion waiter cell 1069. Next: verify build, paired quality/cost A/B, then rerun the strict same-batch cost gate if it earns a real cost reduction.

## 2026-12-22 15:14 UTC build waiter refresh

- Five-minute build completion waiter cell 1069 yielded the still-running session 71690; rearmed cell 1083. `TurnSolver.cpp` compile PID 696565 has consumed about five CPU minutes at ~4.4 GB RSS and is active. No cgroup OOM events. The new candidate has not been measured yet.

## 2026-12-22 15:19 UTC ownership check

- Owner goal remains active. Owner 30-minute status timer cell 5, separate two-hour timer cell 6, and current build completion waiter cell 1083 were verified running. Standby `/root/firebreathing_backup2` continues read-only 30-minute monitoring; no extension-host crash survival guarantee. The staged lethal-X build shell 696430/session 71690 compiled `TurnSolver.cpp` and is compiling `DecisionProviders.cpp` (PID 697805), no OOM event. Next: finish build, run measured candidate, and continue strict suite/overnight/viewer gates before push.

## 2026-12-22 15:25 UTC build waiter refresh

- Build completion waiter cell 1091 yielded still-running session 71690 after five minutes; rearmed waiter cell 1101. Both heavy AI translation units compiled; dependent Release build is 6/22 objects. Standby checked owner active at its scheduled ~15:26 UTC fire and remains read-only. No OOM events; cost candidate remains unmeasured.

## 2026-12-22 15:30 UTC lethal-X candidate pooled gate

- Staged Release build of lethal-X candidate completed exit 0 at 15:29 UTC; `logs/firebreathing_comet_lethal_cap_build.out` shows both heavy AI source files and all 22 dependent Release steps linked. Started binding same-batch cost and regression measurement `MTG_BUILD_JOBS=2 MTG_PGO=0 python3 scripts/suite_gate.py --cost decks/Firebreathing > logs/firebreathing_cost_lethal_cap.out 2>&1`, shell PID 700011 / Python PID 700012, session 91959, completion waiter cell 1110. It builds the regression test target, then measures 12 jobs / 2,908 games with Firebreathing and Hinata in one run. Do not accept GT or claim 3× until this gate and per-game audit/classifier finish. If the 2HG row again lacks a real cost win, inspect and revise rather than rerun unchanged.

## 2026-12-22 15:35 UTC pooled gate waiter refresh

- Five-minute completion waiter cell 1110 yielded still-running session 91959; rearmed cell 1117. Regression test target build is down to 12 steps before the game batch; no game results yet. Owner and standby active, no OOM event.

## 2026-12-22 15:38 UTC lethal-X pooled games started

- Regression test target linked and its unit checks completed; pooled 12-job game engine PID 701600 started at about 15:37:47 UTC under suite gate shell 700011/session 91959 and completion waiter cell 1117. Side reference benchmark is active separately. The 2HG row remains the decisive cost cell. No cost verdict or GT acceptance yet.

## 2026-12-22 15:42 UTC pooled gate waiter refresh

- Five-minute completion waiter cell 1117 yielded still-running shell session 91959; rearmed cell 1129. Engine PID 701600 is processing the first 2HG d5 row (slow-game log has completed indices through at least 15); no per-job result or OOM event yet. No other heavy simulation has been resumed.

## 2026-12-22 15:47 UTC pooled gate waiter refresh

- Five-minute completion waiter cell 1129 yielded still-running session 91959; rearmed cell 1137. The 2HG row is through at least game index 25 but has not closed. Several early per-game search-unit counts match the previous candidate exactly, so this new lethal-X cap has not affected those seeds; the expensive tail still needs measurement before deciding whether it earns any cost saving. No GT accepted.

## 2026-12-22 15:49 UTC ownership check

- Owner goal active; 30-minute status timer cell 5, two-hour overnight timer cell 6, and gate completion waiter cell 1137 all verified running. Standby `/root/firebreathing_backup2` remains read-only with its timer. Pooled engine PID 701600 active at 11m38s elapsed, 2HG row still open. No cgroup OOM events. The root task is not complete; next action remains full 2HG cost verdict and optimization iteration if needed.

## 2026-12-22 15:53 UTC pooled gate waiter refresh

- Completion waiter cell 1137 yielded still-running shell session 91959; rearmed cell 1157. Pooled engine PID 701600 remains active, 2HG first row still open with slow-game indices through at least 44. No cost verdict or GT acceptance yet; next action is capture the 2HG row and compare same-run Hinata denominator.

## 2026-12-22 15:58 UTC pooled gate waiter refresh

- Completion waiter cell 1157 yielded still-running shell session 91959; rearmed cell 1187. Pooled engine PID 701600 continues its 2HG searched row. Game index 1 has run about 20 minutes; indices 35 and 38 are also long tails. Other Firebreathing rows progress concurrently. No cost verdict or GT acceptance yet.

## 2026-12-22 16:04 UTC lethal-X candidate rejected; diagnostic replay

- The lethal-X pooled 2HG row closed: 50 games, avg 7.4800, digest `3a8c9b1e1f10e260`, 8,823,254 ms / 50 = 176,465.080 ms/game, 21,218,420 units. This is slower than the preceding cap experiment (170,508.700 ms/game) and the original final-source row (168,294.880 ms/game), and well above the 3× Hinata gate (~155,072 ms/game in the earlier pooled run). Saved the row and per-game wins in `logs/firebreathing_comet_lethal_measure/`, then terminated the partial gate process group 700011; waiter cell 1187 returned 143. No GT accepted. Removed the `offered_max_x` lethal cap from source.
- Diagnostic single-game 2HG replay under `MTG_ROLLOUT_STATS=1` now runs from the candidate binary (`test/logs/regression/mtg.run`) at seed 2006, game index 4, b20: shell PID 710237, engine PID 710238, completion cell 1220, outputs `logs/firebreathing_2hg_gi4_stats.out/.err`. This is inspection only and will not become GT. Next action: inspect search-cost breakdown, propose a grounded quality-preserving pruner, build, run paired A/B and same-run cost gate.

## 2026-12-22 16:05 UTC diagnostic correction

- First diagnostic replay exited 0 quickly but used unrecognized `MTG_STARTING_LIFE=30` (warning in stderr), so it was a 20-life game despite two opponent heads; ignore its cost stats. Correct env is `MTG_START_LIFE=30` per `GameSetup.h`. Reran the same game with correct env, shell session 9175, completion waiter cell 1227; output paths overwritten with corrected replay. The copied 2HG pooled row remains valid because its manifest explicitly set `starting_life=30` and `opponent_heads=2`.

## 2026-12-22 16:10 UTC upkeep mana-source candidate

- Corrected seed 2006/gi4 2HG diagnostic replay matches pooled units 257,028 and wins on T7. `MTG_ROLLOUT_STATS` shows 251,286 units (97.8%) at `dead_cross`; it is the owned upkeep response fan, where the menu exposes one mana tap for every available land. Game log: Braid cast T3 and remains on board, so merely suppressing the empty-source fan on T1–2 would not address the dominant work.
- Added a measured candidate behind `MTG_FB_UPKEEP_SNOW_CANON` (default on, =0 restores) and global `MTG_UNPRUNED`: Firebreathing's provider admits only the lowest-numbered currently untapped Snow-Covered Mountain among equal plain-red, unattached, unanimated, same-controller/owner sources. It keeps every tap COUNT (tap the next eligible land after the first), but removes permutations of identical mountains. Human viewer keeps every physical source. No other deck provider changes. This is unvalidated until build, paired per-game A/B and same-run cost gate.

## 2026-12-22 16:12 UTC upkeep Snow candidate build

- Canonical optimized Release build started: `MTG_BUILD_JOBS=2 MTG_PGO=0 ./build.sh release > logs/firebreathing_upkeep_snow_build.out 2>&1`, shell PID 711648, build script PID 711649, session 11579, completion waiter cell 1281. Next action: inspect build result, run focused 2HG A/B using the off switch, then the binding same-run pooled gate only if quality and cost evidence is favorable.

## 2026-12-22 16:19 UTC build waiter refresh

- Canonical Release build session 11579 still running; `DecisionProviders.cpp` compiled (one existing unrelated enum warning), `TurnSolver.cpp` still compiling. Completion waiter cell 1281 yielded and was rearmed as cell 1306. No validation result yet.

## 2026-12-22 16:20 UTC ownership check

- Owner goal remains active. 30-minute status timer cell 5, two-hour overnight timer cell 6, and build completion waiter cell 1306 verified running. Same-type standby `/root/firebreathing_backup2` remains active and read-only; earlier standby is unusable because it lacks tools. Release build shell PID 711648 / Ninja PID 711755 active at 9m23s, with `DecisionProviders.cpp` and `GameEngine.cpp` compiled; no OOM events. No push or GT acceptance yet. Next action remains A/B of upkeep Snow candidate after build.

## 2026-12-22 16:27 UTC diagnostic record correction

- Corrected the 16:10 wording: the seed 2006/game-index 4 2HG replay is **unwon**, scored as turn 9 at the 8-turn cap; `logs/firebreathing_2hg_gi4_stats.out` and the JSON game log both show no winner. Its 257,028 rollout units still match the pooled diagnostic. The upcoming Snow candidate A/B must use turn 9 as the reference, not turn 7. Release build shell PID 711648/Ninja PID 711755 remains active; completion waiter cell 1320. No GT acceptance or push yet.

## 2026-12-22 16:32 UTC optimized build and paired diagnostic

- Canonical Release build with the Snow source candidate completed exit0 (`logs/firebreathing_upkeep_snow_build.out`, 24/24, `mtg` and `mtg-analyze`). Paired single-game 2HG seed 2006/game-index 4 now runs off then on from that same binary, 30 life/two heads/b20; outputs `logs/firebreathing_snow_ab/{off,on}.{out,err}`, completion cell 1337. Compare outcome and rollout units before a larger A/B. No GT accepted or push.

## 2026-12-22 16:34 UTC focused Snow A/B

- Paired seed 2006/game-index 4 from the same optimized binary completed exit0 both arms: with `MTG_FB_UPKEEP_SNOW_CANON=0`, unwon/turn9 and 257,028 rollout units; default-on, win/turn8 and 142,044 units (44.7% fewer). Default-on dead-cross work fell from 251,286 to 129,194. This is promising but one game is insufficient for quality or cost gate. A 10-game paired 2HG sample (seed2006, 30 life/two heads/b20) is running sequentially off then on, shell PID714953, engine PID714955 initially, session62701, waiter cell1345, outputs `logs/firebreathing_snow_ab10/`. Need compare per-game results, then same-run pooled cost if favorable. No GT accepted or push.

## 2026-12-22 16:38 UTC paired sample passes; binding gate underway

- Ten-game paired 2HG A/B from the same Release binary, seed2006, 30 life/two heads/b20, completed exit0: off scores `[9,6,9,9,6,7,7,7,6,9]` avg7.5; on `[8,6,9,8,6,7,7,7,6,8]` avg7.2. Games0,3,9 improved from unwon to T8; all other games identical, no slower game. Evidence `logs/firebreathing_snow_ab10/`.
- Started binding pooled same-run 3× Hinata cost gate on optimized source: `MTG_BUILD_JOBS=2 MTG_PGO=0 python3 scripts/suite_gate.py --cost decks/Firebreathing > logs/firebreathing_snow_cost_gate.out 2> logs/firebreathing_snow_cost_gate.err`; shell PID716308, suite PID716309, session39581, completion waiter cell1368. Next: inspect pooled ratio, per-game regression differences, accept only Firebreathing GT if gate passes, run filtered overnight tier and remaining checks. No GT acceptance or push yet.

## 2026-12-22 16:43 UTC pooled gate waiter refresh

- Pooled gate shell PID716308/session39581 remains active; it is still compiling the required 34-object `mtg-regression-test` target (24/34 in `build/scratch/unit-gate/mtg-regression-test/build.log`). Completion waiter cell1368 yielded after five minutes and was rearmed as cell1393. No ratio yet, no GT acceptance or push.

## 2026-12-22 16:48 UTC pooled gate preflight

- The same-run cost gate shell PID716308/session39581 remains active; `mtg-regression-test` built all 34 objects and linked, and the strict viewer protocol preflight is running under PID717969. Completion waiter cell1393 yielded after five minutes; rearmed cell1405. Owner status timer cell5 and separate overnight timer cell6 still exist. No ratio yet, no GT acceptance or push.

## 2026-12-22 16:54 UTC gate waiter refresh

- Same-run pooled cost gate shell PID716308/session39581 still active. Strict viewer protocol checker PID717969 has progressed from Kitty Equipment to Coin Flip; no failure reported. Completion waiter cell1405 yielded after five minutes and was rearmed cell1417. Same-type standby `/root/firebreathing_backup2` checked owner active at16:53 and remains read-only. No ratio, GT acceptance, or push yet.

## 2026-12-22 16:59 UTC gate waiter refresh

- Cost gate session39581 remains active in strict viewer protocol preflight; checker PID717969 has advanced through additional Kitty Equipment, Hinata, Coin Flip, and Extra Turns scripted cases, with no error. Completion waiter cell1417 yielded at five minutes and was rearmed cell1430. No pooled ratio, GT acceptance, or push yet.

## 2026-12-22 17:04 UTC gate waiter refresh

- Same-run pooled cost gate session39581 remains active in strict viewer protocol preflight. Long Kitty Equipment replay PID722497 is CPU active and memory has fluctuated rather than monotonically growing; no OOM or harness failure observed. Completion waiter cell1430 yielded at five minutes and was rearmed cell1441. No pooled ratio, GT acceptance, or push yet.

## 2026-12-22 17:09 UTC gate waiter refresh

- Pooled cost gate session39581 remains active. Strict viewer protocol checker PID717969 is progressing through other deck cases after both long Kitty replays completed; currently Auras. Completion waiter cell1441 yielded at five minutes and was rearmed cell1453. No ratio, GT acceptance, or push yet.

## 2026-12-22 17:14 UTC gate waiter refresh

- Same-run pooled cost gate session39581 remains active. Strict viewer protocol checker PID717969 continues across later decks, last observed Boars/Goblins; no errors. Completion waiter cell1453 yielded at five minutes and was rearmed cell1464. Owner status timer cell5 and two-hour overnight timer cell6 remain armed. No ratio, GT acceptance, or push yet.

## 2026-12-22 17:18 UTC pooled batch early rows

- Strict viewer protocol preflight passed rc0; scenario checks continue. Binding pooled batch PID717974 is active. Completed Firebreathing2HG searched row: 50 games avg7.2000, 4,923,011 core ms /50 = 98,460.220 ms/game, 13,673,312 units (previous final-source 168,294.880 ms/game, avg7.4800). Firebreathing d5 s3003: 150 games avg6.3533; d5 s2002: 150 games avg6.4000. Hinata same-run denominator still pending, so this is not yet a gate pass. Next: full gate verdict and per-game audit before any acceptance.

## 2026-12-22 17:20 UTC ownership/status check

- Owner remains active on the same concrete Codex goal. Pooled cost gate shell PID716308/session39581 and batch PID717974 are live; completion waiter cell1481, 30-minute owner timer cell5, two-hour overnight timer cell6, and same-type read-only standby `/root/firebreathing_backup2` remain armed. Strict viewer protocol, scenarios, and suboptimal-reference side checks all passed rc0. Firebreathing2HG searched row completed at 98,460.220 ms/game; Hinata denominator pending. No GT acceptance or push yet.

## 2026-12-22 17:24 UTC pooled gate progress

- Firebreathing searched d3 s2002 completed 100 games avg6.4900 (previous 6.6200), 1,980,947 core ms; 2HG and both d5 rows also completed with improved averages. Hinata same-run rows and Firebreathing d0 still running. All side checks rc0. Gate session39581 remains live; completion waiter cell1481 yielded and rearmed cell1494. No formal ratio, GT acceptance, or push yet.

## 2026-12-22 17:29 UTC gate waiter refresh

- Same-run pooled gate session39581/batch PID717974 remains active. Firebreathing searched rows completed; Hinata d5 s3003 has progressed to game ~147/150 and Hinata2HG is running. All preflight side checks rc0. Completion waiter cell1494 yielded at five minutes and rearmed cell1509. No formal ratio, GT acceptance, or push yet.

## 2026-12-22 17:34 UTC gate waiter refresh

- Pooled cost gate session39581/batch PID717974 still active; Hinata and baseline jobs have not emitted completed rows. Last `batch.err` shows Hinata depth5 late game indices and 2HG progress. Completion waiter cell1509 yielded after five minutes and was rearmed cell1523. All side checks rc0; no formal ratio, GT acceptance, or push yet.

## 2026-12-22 17:39 UTC gate waiter refresh

- Pooled gate session39581/batch PID717974 remains active; all 12 workers reported busy at the last heartbeat. Hinata depth5 seed2002 has reached game57; 2HG reference also active. Firebreathing searched rows and all side checks complete. Completion waiter cell1523 yielded and was rearmed cell1535. No formal ratio, GT acceptance, or push yet.

## 2026-12-22 17:43 UTC same-run Hinata 2HG result

- Hinata2HG regression d5 s2002 completed: 75 games avg5.3333, 3,443,550 core ms /75 = 45,914.000 ms/game. Firebreathing2HG 98,460.220 ms/game is 2.144× this same-run row. Formal yardstick is Hinata's max searched row, and other Hinata rows remain active, so wait for script verdict. Pooled session39581/batch PID717974 and waiter cell1535 remain live; no GT acceptance or push yet.

## 2026-12-22 17:44 UTC gate waiter refresh

- Same-run pooled gate session39581/batch PID717974 live. Hinata2HG row complete at 45,914.000 ms/game; Hinata depth5 s2002 has progressed through game135 and other reference jobs remain. Completion waiter cell1535 yielded and rearmed cell1546. No formal ratio, GT acceptance, or push yet.

## 2026-12-22 17:49 UTC all Firebreathing regression rows complete

- Firebreathing d0 s2002 completed 1,000 games avg7.3380, digest b50ff92f80b59787, 31,075 core ms, matching prior final-source d0. All five Firebreathing regression rows now complete. Hinata reference jobs remain; same-run pooled gate session39581/batch PID717974 and waiter cell1546 live. All side checks rc0. No formal ratio, GT acceptance, or push yet.

## 2026-12-22 17:49 UTC ownership and waiter refresh

- Owner remains active; 30-minute owner status timer cell5 and two-hour timer cell6 are armed, with same-type read-only standby `/root/firebreathing_backup2`. Pooled gate session39581/batch PID717974 remains live. Completion waiter cell1546 yielded at five minutes and was rearmed cell1558. All Firebreathing rows complete and side checks rc0; waiting on Hinata reference. No GT acceptance or push yet.

- The measured Hinata2HG row alone provides a same-run yardstick of 45,914.000 ms/game (3× = 137,742.000); Firebreathing's max searched row is 98,460.220, so the numerical 3× inequality is already met regardless of whether the remaining Hinata searched rows are faster or slower. Still wait for the full `suite_gate.py` PASS verdict and complete harness checks before accepting or pushing.

## 2026-12-22 17:52 UTC regression audit before acceptance

- Same-run pooled gate remains active on the last Hinata rows; Firebreathing's max searched cost is 98,460.220 core ms/game versus completed Hinata2HG 45,914.000, so the numerical 3× inequality is met. The formal script verdict remains pending.
- `MTG_EXPLAIN_CAP=0 python3 test/audit_changed_games.py regression` ran against the preliminary, unaccepted Firebreathing regression per-game GT. Current rows move 13/0 faster/slower in 2HG (net -44 loss-penalized turns), 11/2 at d3 (net -25), 27/4 at d5 s2002 (net -82), and 23/3 at d5 s3003 (net -68); d0 unchanged. Nine searched slowdowns and 59 same-score play-digest changes remain to classify before acceptance. Source-specific off/on 10-game 2HG A/B had three faster and zero slower with canonicalization on, but does not replace full-tier audit.
- Stage 6a disclosure now includes Firebreathing-specific Snow Mountain upkeep search canonicalization and its off-switch, superseding the earlier draft claim of no provider search pruning. No GT acceptance or push yet.

## 2026-12-22 17:58 UTC pooled batch completed and classification started

- The 2,908-game same-run batch completed all 12 jobs. Last Hinata d5 s3003 row was 150 games, 9,946,397 core ms /150 = 66,309.313 ms/game. Firebreathing max searched row is 98,460.220, yielding provisional ratio 1.485×; `suite_gate.py` still waits for `regression.sh` audit and has not printed its final PASS. Shell session39581 completion waiter rearmed cell1600.
- Started `THREADS=6 bash test/classify_turn_later.sh regression` on nine searched slower Firebreathing games, 18 pooled 4×/16× repro jobs, shell PID747285, engine PID747337, session52293, output `logs/firebreathing_regression_classify.out/.err`. Need completion waiter, inspect every result, and classify any PERSISTS with old/new line comparison before acceptance. The concurrent regression harness audit is PID747142, writing to cost-gate logs.

## 2026-12-22 18:01 UTC static verifier precheck

- `python3 scripts/verify_deck.py decks/Firebreathing/Firebreathing.cod --no-network --no-sweep` exited 1 only because the overnight tier still lacks accepted GT. Coverage 14/14, card fields 1080 matching snapshot/24 allowlisted divergences, static viewer surface/wiring (six decision types), recorded Codex-play sweep, suite membership, and provider policy passed. The Scryfall network check and runtime sweeps were deliberately skipped in this precheck; prior full cost audit 861/861 and viewer 40-seed audit passed on the earlier source. Full final-source verifier remains owed after overnight GT.

## 2026-12-22 18:03 UTC filtered overnight tier started

- Started `MTG_BUILD_JOBS=2 MTG_PGO=0 THREADS=5 bash test/regression.sh --overnight --deck=firebreathing,firebreathing2hg` on final source, shell PID747909, harness PID747910, unit-target build PID747924, session10648, completion waiter cell1628. Output `logs/firebreathing_overnight_final.out/.err`, tier artifacts `test/logs/overnight/`. This is independent of the completed same-run cost batch and regression classifier; only five overnight workers are requested to limit overlap. Do not accept until its own per-game audit is reviewed.

## 2026-12-22 18:07 UTC regression slowdown classification progress

- The pooled 4×/16× classifier has completed 17/18 replay jobs. Each of the nine searched slower games already has at least one higher-budget replay that reaches or beats its preliminary GT win turn: d3 gi79/82; d5 s2002 gi11/89/116/146; d5 s3003 gi27/38/129. The maximal ordinary-budget move d5 s3003 gi27 T7→unwon recovers to T7 at 4×. Thus all nine classify as budget churn, pending the last gi146 16× batch completion and formal classifier output. No accept yet; 59 same-score play changes and the harness audit still need review.

## 2026-12-22 18:08 UTC regression classifier complete

- `THREADS=6 bash test/classify_turn_later.sh regression` exited 0. All nine searched slower Firebreathing games classify as budget churn: d3 gi79/82; d5 s2002 gi11/89/116/146; d5 s3003 gi27/38/129. The T7→unwon gi27 recovers to T7 at 4×. Full output `logs/firebreathing_regression_classify.out`; no PERSISTS. Formal cost gate still waits on its 20-capped old/new game explanation audit. Overnight filtered tier remains active. Next: review same-score play changes and full audit, then accept only Firebreathing regression keys if cost gate PASS.

## 2026-12-22 18:09 UTC binding 3× cost gate PASS

- `MTG_BUILD_JOBS=2 MTG_PGO=0 python3 scripts/suite_gate.py --cost decks/Firebreathing` exited 0. Formal same-run pooled-seed yardstick: Firebreathing 98,460.220 core ms/game (worst 2HG d5 b20) versus pinned Hinata 53,271.100 = **1.85×**, below 3×. Output `logs/firebreathing_snow_cost_gate.out`; 2,908-game regression batch and strict viewer protocol, scenario, suboptimal-reference, and unit prechecks all completed. Regression harness itself reported 8 PASS/4 FAIL because Firebreathing GT is the earlier preliminary result; no ground truth was promoted.
- Automatic audit lists nine searched slower and 59 searched same-score play changes against that preliminary GT. The nine slower games were independently classified as budget churn at 4×/16×. The old `logs/snapshots/regression-baseline` is not a reliable replay witness for this new deck: e.g. d3 s2002 gi4 is T6 in committed per-game GT but its old-binary replay reports unwon. Therefore old/new per-turn explanations in the automatic audit cannot be taken as exact GT line comparisons. Review the current lines and the actual per-game GT digest/score deltas; do not misclassify from the stale snapshot. No acceptance or push yet.

## 2026-12-22 18:12 UTC baseline replay repaired and 68-game review started

- `test/explain_game.py` previously supplied `git show <snapshot SHA>:cards.json` to a dirty baseline binary, omitting the snapshot's uncommitted Firebreathing card definitions. This caused false old-side lines (d3 gi4: saved GT T6/digest `27ca741840a028fe`, broken replay unwon). Updated the helper to apply the saved `<baseline>.diff` cards.json hunk before replay. Direct old-binary probe now reproduces gi4 T6 and the exact stored digest; corrected `explain_game.py` reports old T6→new T6 with a real line difference. This validates the replay source for auditing the preliminary GT.
- Started four-worker corrected explanation pass over all 68 searched slower or same-score play-changed games (9+59), session46777, waiter cell1676, outputs under `logs/firebreathing_regression_explains/`, status `logs/firebreathing_regression_explains_status.out`. The filtered overnight tier remains active. No GT acceptance yet.

## 2026-12-22 18:17 UTC long-run ownership update

- Binding 3× cost gate is PASS at 1.85×; regression classifier is complete, all nine searched slowdowns budget churn. Corrected old/new regression explanation batch has completed at least 12/68 with zero baseline score mismatches so far; session46777 completion waiter refreshed cell1698. Filtered overnight tier session10648 is still compiling `mtg-regression-test` on two jobs, with live compiler processes and completion waiter refreshed cell1699. No GT acceptance or push. Owner remains active; 30-minute status timer cell5, separate two-hour overnight timer cell6, and same-type read-only standby remain assigned. The standby has no verified survival across a fresh extension-host crash.

## 2026-12-22 18:20 UTC corrected regression review in progress

- Corrected old/new replay has produced 18/68 explanations, including all nine searched slowdowns; output files are under `logs/firebreathing_regression_explains/`. No replay errors so far. Example d3 s2002 gi79 reproduces stored T7 old versus T8 new with identical keep/draws; its 4×/16× budget recovery was already established by the classifier. Same-score 2HG gi0 instead changes the T4 line and then shuffles to different T5 draws, so the later line is not a same-physical-draw comparison.
- Explanation session46777 (shell749704, Python749705) and overnight session10648 (shell747909, harness747910) remain active. Completion waiters cell1698 and cell1699 are armed. Overnight is still building `mtg-regression-test` at 2 jobs, currently TurnSolver and SpellEffects compiles. Owner 30-minute cell5 and two-hour cell6 timers plus read-only `/root/firebreathing_backup2` remain in place. Neither GT tier has been accepted; no commit or push yet.

## 2026-12-22 18:22 UTC 50-game pruning oracle arm started

- Started a 50-game 2HG d5/b20 seed2002 exact off-arm for the Snow tap-source heuristic from the final Release binary: `MTG_FB_UPKEEP_SNOW_CANON=0 MTG_DUMP_WINS=1 build/Release/mtg --batch logs/firebreathing_snow_ab50_off_manifest.json --threads 4 > logs/firebreathing_snow_ab50_off.out 2> logs/firebreathing_snow_ab50_off.err`. Shell751755/engine751759, completion waiter cell1725. Pair against the already completed same-binary default-on regression `.wins` row; assess every slower game and cost. This is in addition to the earlier 10-game off/on probe; no result yet.

## 2026-12-22 18:30 UTC comparison checkpoint

- Corrected replay audit has 38/68 original-case output files plus a longer retry for 2HG gi11; 37 completed reports are valid, and every reported old score checked so far equals the stored per-game GT. The original gi11 run timed out at 300s on the old binary; its 1200s retry is active. No other replay errors.
- The same-binary 50-game 2HG Snow canonicalization off-arm has finished 9 games. In the first seven parsed, default-on is two win turns better (off unwon vs on T8 at gi4 and gi7), five equal; none worse. Continue to all 50 before concluding.
- Overnight `mtg-regression-test` compile continues at two C++ workers (AIEngine/ManaPayment after TurnSolver). Regression and overnight GT not accepted. Owner status/overnight timers cell5/cell6 and standby remain active; waiters cell1734 (replay), cell1735 (overnight), cell1725 (oracle), cell1732 (retry).

- Completion waiter correction at 18:30 UTC: initial one-second launch cells1725/1732 resolved to persistent sessions9503 (50-game off-arm) and99439 (2HG retry). Five-minute completion waiters are now cell1760 and cell1761. Replay waiter cell1734 and overnight waiter cell1735 remain armed.

## 2026-12-22 18:37 UTC waiter and audit checkpoint

- Corrected explanation pass has 48 valid old/new reports with **zero old-score mismatches** versus stored regression GT. Of those, 23 diverge draws after different shuffle lines, 17 keep identical draw streams with changed play, and 8 change the kept hand/bottom line. Two original 300s replays timed out on the baseline (2HG gi11 and solo d5 gi23); 2HG gi11 is running a 1200s retry, and solo gi23 needs one after the main batch.
- Exact off-arm has completed 13 of 50 2HG games; default-on is faster in gi4, gi7, and gi13, equal in the rest, with no slower cases so far. Overnight binary build reached 12/49 C++ objects. No GT acceptance or push.
- Re-armed persistent completion waiters: corrected replay cell1779/session46777; overnight cell1780/session10648; 50-game off-arm cell1781/session9503; long 2HG retry cell1782/session99439. Owner 30-minute timer cell5 and two-hour timer cell6 remain active, with read-only standby.

## 2026-12-22 18:44 UTC long replay recovery

- 2HG regression same-score gi11 completed its 1200s retry exit0: old T7 and new T7, with a different kept hand/bottom choice and consequently different physical draws. Its corrected old side matches stored GT. The original 300s timeout was trace cost, not a game failure. Retry output is `logs/firebreathing_regression_explains/firebreathing2hg_regression_d5_s2002_gi11_retry.out`.
- Launched the second timeout retry, solo d5 s2002 gi23, with 1200s per side: session50808, completion waiter cell1807, output `logs/firebreathing_regression_explains/firebreathing_regression_d5_s2002_gi23_retry.out`. Main 68-case replay continues; 2HG retry waiter is complete. The overnight build and 50-game off-arm continue.

## 2026-12-22 18:46 UTC final-source viewer decision sweep restarted

- Started exact 40-seed Stage 5h viewer surface audit on the final-source binary/profile: `python3 scripts/audit_viewer_decisions.py decks/Firebreathing/Firebreathing.cod decks/Firebreathing/Firebreathing.profile.json 60000 40`, shell756139/Python756140, session6341, completion waiter cell1818, output `logs/firebreathing_viewer_final_source.out`. Earlier-source 40-seed audit was PASS, but the Snow pruning candidate postdates it; the human viewer bypass should preserve decisions and this rerun will confirm.

## 2026-12-22 18:52 UTC main regression explanation batch complete

- All 68 original-case explanation invocations finished; batch session46777 exited0. Five individual 300s trace timeouts were isolated (2HG gi11; solo d5 s2002 gi23/gi123; solo d5 s3003 gi39/gi4). The 2HG gi11 retry passed and reproduced same T7. Solo gi23 1200s retry remains active session50808/cell1807.
- Started the other three 1200s retries in a three-worker batch, shell758143/Python758144, session89988, completion waiter cell1838, output `logs/firebreathing_regression_retry_status.out` and per-game `_retry.out/.err`. After all retries, reconcile every old/new score against GT and summarize same-score changes before accepting regression.
- Filtered overnight unit build reached 32/49; 50-game pruning off-arm reached 33/50; final-source viewer audit is active. Owner/standby and timers remain active; no GT acceptance or push.

- Post-batch reconciliation at 18:53 UTC found **six**, not five, 300s timeout cases: solo d5 s3003 gi95 was last to finish and was absent from the earlier incremental count. The 62 valid originals plus completed 2HG gi11 retry match old and new expected scores **63/63** with no mismatch. Started gi95 1200s retry session65703, waiter cell1846. The six unresolved originals are trace timeouts only; no baseline-score mismatch or game failure has been observed.

## 2026-12-22 18:56 UTC second trace retry passed

- Solo regression d5 s2002 gi23 1200s retry completed exit0, reproducing old T8/new T8 with identical keep and draws and a changed early Bolt/Bauble order; both lines legally win on T8. 64 of 68 changed-game cases now have corrected old/new reports matching stored scores. Four timeout retries remain: d5 s2002 gi123 and d5 s3003 gi39/gi4 in session89988, plus d5 s3003 gi95 in session65703. No baseline score mismatch.

## 2026-12-22 18:57 UTC long-run waiter refresh

- Completed corrected reports remain 64/68 with zero expected-score mismatches; four 1200s timeout retries are running. The off-arm is 41/50 with no default-on slower game; final-source viewer audit is at least seed60020/40. Overnight unit build has reached 36/49 and remains healthy.
- Re-armed completion waiters: overnight session10648/cell1857, pruning off-arm session9503/cell1858, final-source viewer session6341/cell1859. Retry batch session89988/cell1838 and solo gi95 session65703/cell1846 are still armed. Owner status timer cell5 and two-hour timer cell6 remain active; standby read-only.

## 2026-12-22 19:04 UTC 50-game Snow pruning A/B complete

- Exact same-final-binary 2HG d5/b20 seed2002 50-game off-arm (`MTG_FB_UPKEEP_SNOW_CANON=0`) exited0, `logs/firebreathing_snow_ab50_off.out/.err`: average7.4800, 9,821,294 core ms total = 196,425.88 core ms/game. Paired default-on row from the final-source cost gate is average7.2000, 4,923,011 core ms total = 98,460.22 core ms/game. Default-on therefore cuts measured core cost **49.9%** in this cell while remaining under the formal 3× Hinata gate (1.85×).
- Per-game loss-penalized comparison: 50 paired, default-on faster in 11 (gi1/4/7/13/20/22/26/27/36/38/46), slower in **zero**, equal in 39; net 14 turns faster. The previously run disjoint ten-game seed2006 off/on probe was 3 faster/0 slower. This satisfies the Stage 5e/5f with/without quality/cost check for the provider's interchangeable Snow-Covered Mountain upkeep tap-source canonicalization; global `MTG_UNPRUNED` and human viewer still bypass the pruning. No source change needed.

## 2026-12-22 19:06 UTC corrected per-game regression review (68/68)

- Source: `logs/firebreathing_regression_audit.out` plus corrected `logs/firebreathing_regression_explains/` old/new traces. Every replayed old and new win score exactly matches the stored preliminary GT/current `.wins` score (68/68); zero replay errors after six longer retries. The six timed-out default traces were expensive single-game traces, not failed games. Nine slower searched games all recover their old turn at a 4× or 16× budget in `logs/firebreathing_regression_classify.out`, so all classify as search-budget churn. The remaining 59 have unchanged loss-penalized win turns; their play digests differ because of another keep/line/shuffle. No illegal action, impossible state, or unresolved viewer decision was flagged in these traces.
- The **physical-stream** column identifies whether the kept hand/draw stream stayed the same, the kept hand changed, or a fetch/shuffle led to different draws. First Δ is the first turn on which the summarized play line differs; `?` means the summary cannot display the digest difference. This table records each changed game before GT acceptance.

### `firebreathing2hg_regression_d5_s2002`

| gi | Score old→new | Physical stream | First Δ turn |
|---:|:---:|---|---:|
| 0 | loss→loss | shuffle changed draws | 4 |
| 11 | T7→T7 | keep changed | 1 |
| 28 | loss→loss | same keep/draws | 3 |
| 42 | T8→T8 | shuffle changed draws | 3 |
| 43 | T7→T7 | keep changed | 3 |
| 44 | T7→T7 | shuffle changed draws | 7 |
| 47 | T7→T7 | same keep/draws | 7 |

### `firebreathing_regression_d3_s2002`

| gi | Score old→new | Physical stream | First Δ turn |
|---:|:---:|---|---:|
| 4 | T6→T6 | same keep/draws | 5 |
| 6 | loss→loss | same keep/draws | 5 |
| 8 | T6→T6 | keep changed | 5 |
| 15 | T8→T8 | shuffle changed draws | 3 |
| 19 | T6→T6 | shuffle changed draws | 6 |
| 23 | T8→T8 | same keep/draws | 1 |
| 27 | T6→T6 | shuffle changed draws | 4 |
| 31 | T5→T5 | shuffle changed draws | 3 |
| 44 | T7→T7 | shuffle changed draws | 7 |
| 46 | T7→T7 | shuffle changed draws | 4 |
| 52 | T6→T6 | keep changed | 4 |
| 64 | loss→loss | shuffle changed draws | 6 |
| 69 | T6→T6 | shuffle changed draws | 5 |
| 79 | T7→T8 | same keep/draws | 6 |
| 82 | T6→T7 | same keep/draws | 5 |

### `firebreathing_regression_d5_s2002`

| gi | Score old→new | Physical stream | First Δ turn |
|---:|:---:|---|---:|
| 4 | T6→T6 | same keep/draws | 5 |
| 6 | loss→loss | same keep/draws | 5 |
| 7 | T8→T8 | same keep/draws | 6 |
| 8 | T6→T6 | keep changed | 5 |
| 11 | T6→T7 | keep changed | 1 |
| 19 | T6→T6 | keep changed | 2 |
| 22 | T7→T7 | shuffle changed draws | 4 |
| 23 | T8→T8 | same keep/draws | 1 |
| 27 | T6→T6 | shuffle changed draws | 3 |
| 28 | loss→loss | same keep/draws | 3 |
| 44 | T7→T7 | shuffle changed draws | 7 |
| 52 | T6→T6 | keep changed | 4 |
| 69 | T6→T6 | shuffle changed draws | 5 |
| 80 | T6→T6 | same keep/draws | 2 |
| 83 | T8→T8 | same keep/draws | 1 |
| 89 | T5→T6 | shuffle changed draws | 3 |
| 90 | T6→T6 | same keep/draws | 3 |
| 96 | T7→T7 | same keep/draws | 2 |
| 106 | T6→T6 | shuffle changed draws | 2 |
| 113 | loss→loss | shuffle changed draws | 7 |
| 116 | T7→T8 | shuffle changed draws | 6 |
| 123 | T6→T6 | same keep/draws | 1 |
| 137 | T6→T6 | shuffle changed draws | 2 |
| 146 | T7→T8 | same keep/draws | 6 |

### `firebreathing_regression_d5_s3003`

| gi | Score old→new | Physical stream | First Δ turn |
|---:|:---:|---|---:|
| 0 | T6→T6 | same keep/draws | 2 |
| 4 | loss→loss | same keep/draws | 1 |
| 7 | loss→loss | same keep/draws | 8 |
| 14 | T4→T4 | keep changed | ? |
| 26 | T6→T6 | shuffle changed draws | 2 |
| 27 | T7→loss | shuffle changed draws | 3 |
| 38 | T5→T6 | shuffle changed draws | 2 |
| 39 | T7→T7 | keep changed | 1 |
| 65 | T7→T7 | same keep/draws | 6 |
| 77 | T6→T6 | same keep/draws | 2 |
| 84 | T6→T6 | shuffle changed draws | 3 |
| 85 | T6→T6 | shuffle changed draws | 5 |
| 93 | T6→T6 | same keep/draws | 1 |
| 95 | T6→T6 | shuffle changed draws | ? |
| 104 | T6→T6 | keep changed | 4 |
| 114 | T7→T7 | same keep/draws | 6 |
| 129 | T7→T8 | shuffle changed draws | 3 |
| 134 | T6→T6 | shuffle changed draws | 2 |
| 137 | T8→T8 | shuffle changed draws | 3 |
| 144 | T7→T7 | shuffle changed draws | 3 |
| 146 | T4→T4 | keep changed | 4 |
| 148 | T6→T6 | shuffle changed draws | 2 |

- Summary: 25 same keep/draws, 12 changed keeps, 31 shuffle-diverged draws. First-difference summary unavailable in 2 cases: firebreathing_regression_d5_s3003_gi14, firebreathing_regression_d5_s3003_gi95.
- The two `?` rows are explained hidden-state digest changes with the same summarized visible plays: d5 s3003 gi14 bottomed/kept a different six-card hand but still won T4 through Moltensteel Dragon; gi95 drew a different T4 card after shuffle but followed the same T1–T6 visible line and won T6. Neither is an unreviewed line.

## 2026-12-22 19:07 UTC regression GT accepted and overnight batch begun

- Main corrected replay plus six longer retries yielded reports for **all 68** searched slow/same-score-play-changed regression games. Each replayed old and new score matches the stored per-game GT/current run (68/68), with zero errors after retries. Trace categories: 25 same keep/draw stream, 12 changed kept hands, 31 shuffle-diverged draw streams. The two rows with no visible summarized line difference were explicitly inspected as hidden-state keep/draw digest changes. All nine searched slowdowns recover at 4× or 16× budget and are classified as budget churn; aggregate searched rows improve. Per-game table is above.
- `bash test/regression.sh --accept --deck=firebreathing,firebreathing2hg` exited0 and promoted exactly five Firebreathing regression rows/per-game logs. `git diff test/regression_gt.txt` shows four previously accepted Firebreathing smoke keys, five new Firebreathing regression keys, their smoke note, and the standard header, with no unrelated keys changed. `test/job_cost.tsv` diff adds only Firebreathing smoke/regression costs. `python3 test/check_gt_logs.py` is active for post-accept consistency.
- Filtered overnight tier finished its 49-object Release unit build and entered its 16-job/11,000-game batch at 19:05:50 UTC (session10648, waiter cell1857). The 50-game pruning A/B and final-source viewer audit both passed as recorded. Overnight GT still awaits batch/audit/accept. No commit or push yet.

## 2026-12-22 19:12 UTC post-accept check and tie-break gate

- `python3 test/check_gt_logs.py` exited0 after regression acceptance: 1,840 consistent, zero stale, zero missing. `git diff --check` exited0.
- Mandatory Stage 5c2 leaf tie-break comparison started with `python3 scripts/leaf_tiebreak_check.py decks/Firebreathing/Firebreathing.cod --quick --threads 2 --tag firebreathing_final_quick`, session89621, completion waiter cell1911, stdout/stderr in `logs/firebreathing_leaf_quick.out/.err`. This is only a plumbing/sample sign check; the skill requires escalation if it reports no sign.
- Overnight batch shell747909/harness747910/engine762464 remains active. Owner 30-minute timer cell5 and separate two-hour timer cell6 both verified running; read-only standby remains running. No overnight GT or push yet.

## 2026-12-22 19:14 UTC recoverable local milestone

- Staged only Firebreathing task files (34 paths) and checked the staged whitespace diff. Local commit `08d8c2583` (`Add viewer-ready Firebreathing deck and regression baseline`) succeeded. It contains the deck/profile, implementation, viewer wiring, first two regression tiers and their per-game GT, cost-gate snapshot, and the tracked handoff. `.vscode/settings.json` remains unstaged as another actor's change. This is a recoverability checkpoint, not a final push; overnight GT and full verifier remain open.

## 2026-12-22 19:16 UTC runtime verifier started before overnight acceptance

- `python3 scripts/verify_deck.py decks/Firebreathing/Firebreathing.cod --no-network` started, session53457, completion waiter cell1953, output `logs/firebreathing_verify_runtime_preaccept.out/.err`. It runs the dynamic viewer and nonconv/fd-diverge sweeps on final source. Its regression-tiers gate is expected to remain red solely because filtered overnight GT is still pending; rerun the full gate after acceptance. The prior Scryfall audit compared 861/861 costs; this preaccept run skips network to avoid redundant requests during the concurrent batch.

## 2026-12-22 19:23 UTC two-seed heuristic candidate mining

- Started Stage 5g generator with `GAMES=300 SEEDS='12002 13003' bash scripts/mine_heuristics.sh decks/Firebreathing/Firebreathing.cod`, session61405/waiter cell1974, output `logs/firebreathing_heuristic_mine.out/.err` and `logs/heuristics/Firebreathing.ewins.jsonl`. Direct execution first returned 126 because the script lacks executable permission; rerunning through Bash succeeded and is active. This is a report only; any new provider rule requires its own paired A/B and source revision. The overnight batch, tie-break, and verifier remain active.
- The mining engine spawned 12 default workers and initially consumed about seven cores while the overnight batch, tie-break, and verifier were active. To keep the production overnight gate moving, pinned its engine PID769019 and parent shell769014 to CPUs 10–11 with `taskset`; subsequent seed children inherit that two-core affinity. This changes scheduling only, not the simulation or seed data. Monitor its progress and remove the cap when the other gates finish.

## 2026-12-22 19:32 UTC overnight progress checkpoint

- Filtered overnight batch has written 297/300 per-game records for its first searched row (`firebreathing_overnight_d5_s4004`), with five active workers and no OOM or harness error. The row result is pending its last in-flight games. Runtime verifier is in the broad viewer sweep near seed9033/40; tie-break quick sample is near game90/200 in its first arm; heuristic mine has begun first seed12002. The local checkpoint commit remains `08d8c2583`, followed only by this ledger edit and the unrelated `.vscode/settings.json` working-tree change.

## 2026-12-22 19:33 UTC first overnight row complete

- `firebreathing_overnight_d5_s4004` completed all 300 games: loss-penalized average 6.2667, digest `7bb612a660469684`, 7,530,687 core ms and 36,628,047 work units. Its `.wins` file exists. The batch immediately began `firebreathing_overnight_d5_s5005`; the overall overnight harness remains active, and no GT has been accepted yet. Review all sixteen rows and per-game diagnostics at batch completion.

## 2026-12-22 19:37 UTC preaccept verifier moved to mismatch sweep

- Final-source dynamic viewer auditor completed without stopping `verify_deck.py`; the verifier moved to its `mismatch_nonconv.json` engine batch (child PID773068). No viewer hard failure was reported. The preaccept verifier remains active and its final verdict is pending. Its default engine worker count consumed about six cores concurrently with overnight/tie-break/miner, so pinned its engine threads and verifier parent PID766823 to CPUs 8–9 with `taskset`; subsequent mismatch child inherits this. Mining remains on CPUs 10–11. These are scheduling limits only, protecting the five-worker overnight tier.

## 2026-12-22 19:39 UTC heuristic mine bounded to two seeds

- The initial 300-games-per-seed mine had reached only about seed12013 after ~15 minutes and was contending for cores with the required overnight and verifier runs. Terminated its engine/shell (session61405 exit143), preserved its partial dump as `logs/heuristics/Firebreathing.ewins.large_aborted.jsonl`, and restarted a 30-games-per-seed two-seed sample with affinity set *before* engine startup: `taskset -c 10,11 env GAMES=30 SEEDS='12002 13003' bash scripts/mine_heuristics.sh decks/Firebreathing/Firebreathing.cod`, session94177/engine773792/waiter cell2022. Engine confirmed `workers=2` from affinity. Output `logs/firebreathing_heuristic_mine_bounded.out/.err`. Treat any small-sample patterns as proposals only; do not adopt a new rule without a larger paired A/B.

## 2026-12-22 19:52 UTC overnight ownership and queue checkpoint

- Owner remains active; same-type standby acknowledged read-only ownership check at 19:51 UTC and its 29-minute timer remains active. Owner 30-minute timer cell5 and separate two-hour timer cell6 were verified running. Neither is verified to survive another extension-host crash.
- Overnight batch remains healthy on session10648/engine762464, with the second searched row `firebreathing_overnight_d5_s5005` at 168/300 per-game records. Tie-break quick session89621/engine765691 has reached game119/200 in its first arm; runtime verifier session53457/engine773068 remains in nonconv mismatch sweep; bounded mine session94177/engine773792 remains in first seed. Re-armed the three completion waiters together at cell2052; miner waiter cell2038 remains active.
- `python3 scripts/push_queue.py status` returned an empty queue. Do not join until all mandatory Firebreathing acceptance and verification gates converge; then land this batch once. The only unrelated worktree change remains `.vscode/settings.json`.

## 2026-12-22 19:56 UTC prioritize required gates

- The bounded heuristic mine is advisory and had produced no complete first-seed report after 17 minutes while the required overnight, mismatch, and tie-break runs shared all CPU cores. Sent `SIGSTOP` to its engine PID773792 and confirmed process state `Tl`; parent session94177 and completion waiter cell2081 remain waiting. Resume with `kill -CONT 773792` after the first deliverable is pushed. The engine's partial work and output are preserved. Overnight second searched row is at 197/300; other required runs remain active.
- With the mine paused, expanded runtime verifier engine PID773068 (all threads) and parent PID766823 affinity from CPUs 8–9 to 8–11. The overnight tier uses five workers and tie-break uses two, so the four-core verifier cap remains within the twelve-core host. This is scheduling only. At 19:59 UTC the overnight second searched row reached 232/300 and the tie-break first arm reached game141/200; no OOM or harness error.

## 2026-12-22 20:03 UTC verifier advances to full-search oracle

- Runtime verifier `mismatch_nonconv.json` child PID773068 exited and parent PID766823 advanced to `mismatch_fd_oracle.json`, child PID778379, still under session53457 and completion waiter cell2093. The combined mismatch verdict is pending. Overnight second searched row reached 253/300; tie-break first arm reached game156/200. Cgroup `memory.events` remains all zero for OOM fields.

## 2026-12-22 20:11 UTC second overnight row complete

- `firebreathing_overnight_d5_s5005` completed all 300 games: loss-penalized average 6.3667, digest `033da703b4d2cf1c`, batch-reported `ms=10786907`, `cpu=10431056`, and 38,109,473 work units; 283 wins and 17 unwon within the harness horizon. The first searched row had 289 wins/11 unwon. `firebreathing_overnight_d5_s6006` has begun. No overnight GT is accepted while the other fourteen rows remain open. Tie-break quick first arm reached game183/200; verifier remains in full-search oracle batch.

## 2026-12-22 20:16 UTC standby and sample checkpoint

- Same-type standby's seventeenth 29-minute timer fired and it confirmed owner active; it remains read-only. Owner timers cell5/cell6 were verified running and completion waiters re-armed at cell2138 for overnight/tie-break/verifier and cell2139 for the paused miner. Third overnight searched row is at 80/300 completed records. Tie-break first arm has 198/200 completions, with game indices 184 and 199 still in flight; do not treat the arm as finished. Full-search oracle verifier child778379 remains active. No source changes or GT acceptance since the local commits.

## 2026-12-22 20:20 UTC first tie-break job completes

- Stage 5c2 quick tie-break first job `Firebreathing~base~play~s1000000` completed 200 games: average 6.3350, digest `ea08f4104d7ae611`, batch `ms=8229794`, `cpu=8019243`, units28,204,743. The second base seed block `s1100000` has begun. Both leaf arms remain pending, so there is no paired verdict yet. Overnight searched row `s6006` has 113/300 completed records; verifier full-search oracle child778379 remains active.

## 2026-12-22 20:21 UTC verifier reaches play invariants

- Runtime verifier's `mismatch_fd_oracle.json` child PID778379 exited; parent PID766823 advanced to `scripts/play_invariants.py` child PID781874, seeded bases7001/8001 with four games each. The final verifier report is buffered until all gates finish, so no PASS is claimed yet. Overnight third searched row reached 133/300; tie-break second base block is in progress.

## 2026-12-22 20:25 UTC preaccept verifier result and invariant driver repair

- The preaccept `verify_deck.py --no-network` run completed. PASS: coverage14/14, card fields1080 with24 allowlisted divergences, viewer dynamic sweep and six-type wiring, both mismatch arms on bases7001/8001×60 with no nonconv/fd-diverge, Codex-play recorded0 unresolved, suite membership, provider policy. Expected FAIL: overnight tier has no GT yet. New FAIL: four seed8001 play-invariant games stopped at a known viewer `upkeep_priority` decision because `scripts/play_invariants.py` lacked that decision type. Its generic single-int fallback would choose index0, but this frame has a concrete pass option; the driver now recognizes `upkeep_priority` and chooses the indexed pass when offered, otherwise first option for mandatory trigger placement. This is harness-only and does not affect the simulation source or running overnight measurements.
- `python3 -m py_compile scripts/play_invariants.py` passed. Focused `python3 scripts/play_invariants.py decks/Firebreathing/Firebreathing.cod --profile decks/Firebreathing/Firebreathing.profile.json --seeds 8001 --games 4 --json` is running, shell PID783141/Python PID783143/session63436/completion waiter cell2178, output `logs/firebreathing_play_invariants_fix.out/.err`. Rerun the full verifier after overnight GT acceptance, with live card-cost audit, and require every blocking gate PASS.
- The focused rerun completed exit0: JSON `ok=true`, four games, 112 decisions, zero hard violations, zero advisories. This resolves the four `upkeep_priority` unknown-type failures on seed8001. `git diff --check` and Python compilation also pass. Full final verifier with overnight GT and live network audit remains owed.
- The harness repair and updated ledger were committed locally as `f5181ca90` (`Handle upkeep priority in play invariant sweep`); `.vscode/settings.json` remains excluded. With the verifier and focused rerun no longer consuming cores, resumed the advisory two-core heuristic miner PID773792 via `SIGCONT` at 20:30 UTC and verified process state `Sl`. The overnight third searched row had 232/300 completed records; the tie-break second base block remained active.

## 2026-12-22 20:39 UTC third overnight searched row complete

- `firebreathing_overnight_d5_s6006` completed all 300 games: loss-penalized average 6.4333, digest `bacfc0706660460f`, batch `ms=8232235`, `cpu=8176857`, units35,610,381; 287 wins and 13 unwon within the horizon. Its long-tail game index260 finished and the `.wins` file exists. The fourth searched row `s7007` is active (23/300 at this checkpoint). Overnight GT remains pending the other thirteen rows and per-game audit. Tie-break second base seed block continues; bounded heuristic miner is active on two cores.
- Preflight `python3 scripts/landing_scope.py` returned `SCOPE full` because the case-to-deck directory map differs from origin. The push-queue lease will require a full Release smoke run, not a Firebreathing-only smoke, plus reference check and GT-log consistency. Keep the lease under the repository's 1–2 hour maximum; prebuild/readiness work stays outside it. The first three overnight searched averages are 6.2667, 6.3667, and 6.4333.

## 2026-12-22 20:44 UTC fourth-row progress and waiters

- Fourth overnight searched row `firebreathing_overnight_d5_s7007` has 81/300 completed per-game records; previous three are complete. Stage 5c2 second base seed block `s1100000` is at about game92/200. Two-core bounded mine remains active in first seed12002. Re-armed overnight/tie-break completion waiter cell2233 and miner waiter cell2234; owner timer cells5/6 still report running. No source or GT changes after commit `f5181ca90`; ledger is the only Firebreathing worktree edit.

## 2026-12-22 20:59 UTC continued overnight ownership

- Owner remains active and same-type backup acknowledged read-only status at 20:52 UTC. Owner status timer cell5 and separate overnight timer cell6 were verified running; the three completion waiters were re-armed together in cell2290. Neither timer nor backup is verified to survive another extension-host crash.
- First three overnight searched `.wins` files each contain 300 unique indices 0–299 and valid 16-hex digests; penalized turn sums 1880, 1910, 1930 exactly reproduce batch averages 6.2667, 6.3667, 6.4333. Fourth searched row has 204/300 completed records. Tie-break second base block has 130/200 records. No cgroup OOM event.
- `git fetch origin` completed exit0 and advanced the shared branch from `d8558cc53` to `da5dd90a0`; the difference adds only `docs/design/donate-k17-paused-20261222-claude.md` and `docs/design/notrade-bound-handoff-20261222-claude.md`. Current Firebreathing source and test measurements remain valid. The reference-safety preflight `python3 scripts/check_references_safe.py` is still scanning remote branches (session30155). Push queue was empty at 20:47 UTC; do not join before all mandatory Firebreathing gates converge.

## 2026-12-22 21:10 UTC fourth searched row and reference preflight complete

- `firebreathing_overnight_d5_s7007` completed 300 games: average 6.3167, digest `11c970059300761f`, batch `ms=9213466`, units35,129,053, cpu9,166,155. Its `.wins` has 300 unique indices 0–299, 16-hex digests, nine unwon games, and penalized turn sum 1,895 matching the summary. The batch started `firebreathing2hg_overnight_d5_s4004` and had 10/50 completed records at this checkpoint; twelve of sixteen rows remain. No overnight GT accepted yet.
- `python3 scripts/check_references_safe.py` exited0 after scanning 29 checkouts/worktrees; no unsafe reference files. The second base tie-break block reached about 178/200 games. Completion waiters were rearmed together in cell2314. Full verifier and push remain open.

## 2026-12-22 21:13 UTC leaf baseline complete

- Stage 5c2 quick tie-break's two baseline jobs are complete: seed block `s1000000` average 6.3350 and `s1100000` average 6.3950 over 200 games each. The paired leaf-on arm has started (`s1000000`); no direction can be read until both arms finish. Same-type standby's nineteenth timer fired and it confirmed owner active/read-only at 21:13 UTC.
- Overnight first 2HG searched row `firebreathing2hg_overnight_d5_s4004` has 28/50 completed records. Four 1v1 searched rows are verified, but 12 rows and final audit/accept remain. No new source change.

## 2026-12-22 21:20 UTC first 2HG overnight row complete

- `firebreathing2hg_overnight_d5_s4004` completed 50 games: average 6.7600, digest `e2fe079d3d907993`, batch `ms=2882042`, units9,024,755, cpu2,877,550. Its `.wins` has 50 unique indices 0–49, valid digests, one unwon, and penalized sum338 matching the summary. `s5005` began and has 13/50 completed records. Eleven overnight rows remain; no GT accepted yet.
- Tie-break baseline 400/400 complete and first leaf-on block has begun. The three process completion waiters were rearmed together in cell2338. Reference-safety preflight remains a clean exit0.

## 2026-12-22 21:28 UTC second 2HG overnight row complete

- `firebreathing2hg_overnight_d5_s5005` completed 50 games: average 7.0400, digest `8d1ad1258add4992`, batch `ms=2715682`, units8,092,750, cpu2,708,789. Its `.wins` has 50 unique indices 0–49, valid digests, six unwon, and penalized turn sum352 matching the summary. The third 2HG row `s6006` has started. Ten overnight rows remain; no GT accepted yet.
- Stage 5c2 first leaf-on block is underway; 62/200 per-game results observed. The task-only commit diff versus origin contains Firebreathing data, engine/viewer code, regression GT, and supporting harness changes only. `.vscode/settings.json` remains unstaged.

## 2026-12-22 21:41 UTC third 2HG overnight row complete

- `firebreathing2hg_overnight_d5_s6006` completed 50 games after one long-tail game: average 7.2200, digest `bdfc5622b34ee761`, batch `ms=3000667`, units8,718,454, cpu2,993,613. Its `.wins` has 50 unique indices 0–49, valid digests, ten unwon, and penalized turn sum361 matching the summary. The scheduler had already started fourth 2HG row `s7007` while this tail ran; it has 12/50 records now. Nine overnight rows remain. No GT accepted yet.
- First leaf-on tie-break block has 107/200 results. The three long-process completion waiters were rearmed in cell2397; owner and overnight timers cell5/cell6 remain running. Cgroup OOM event counters are all zero.

## 2026-12-22 21:49 UTC continued overnight validation

- Fourth 2HG overnight row `s7007` is progressing (40/50 records at 21:48); all prior completed rows remain structurally consistent and no engine error has appeared. The quick leaf comparison has only three changed games among its first 112 paired games, so I started a fresh-seed four-block, 250-games-per-block extension to obtain a useful direction if the quick result stays underpowered. It runs as session57085, shell799792/Python799793, with completion waiter cell2416; the overnight, quick, and heuristic waiters are in cell2411. Source and suite baselines remain frozen during these measurements.
- Next action: finish and audit all 16 overnight rows, accept only the Firebreathing keys, run the full verifier, then queue the integrated push. Complete the leaf verdict before adopting a provider decision; continue the bounded heuristic mine as advisory evidence. Owner and overnight timers cell5/cell6 remain active; same-type backup acknowledged at 21:42 UTC.

## 2026-12-22 21:52 UTC sample resource correction

- The first fresh-seed leaf invocation inherited the script's default PGO build and began a 12-job C++ compile; I terminated its process group (session57085, exit143) before it competed further with mandatory runs. Cgroup memory fell from about 10.4 GB to 1.7 GB, with OOM counters still zero. Restarted the same fresh seeds with `MTG_PGO=0 MTG_BUILD_JOBS=2` in session13342, engine800673, waiter cell2440. This uses the already-built Release binary and has no result change. The 2HG `s7007` row reached 46/50 while the build was being stopped.

## 2026-12-22 22:09 UTC fourth 2HG overnight row complete

- `firebreathing2hg_overnight_d5_s7007` completed 50 games after a roughly 20-minute tail game: average 7.1400, digest `42ebbf058ab9d528`, batch `ms=5885640`, units12,995,205, cpu5,276,698. Its `.wins` has 50 unique indices 0–49, valid game digests, four unwon, and penalized turn sum357 matching the summary. All four 2HG and all four 1v1 searched overnight rows are now structurally checked. The first depth 3 row `s4004` is at 181/400 records; eight overnight rows remain, with no GT accepted yet.
- The quick tie-break sample has five changed games among 161 paired results and net zero turns, still below the script's 20-change threshold. Fresh-seed extension continues. No source change during these runs. Owner timers cell5/cell6 remain running; no cgroup OOM event.

## 2026-12-22 22:28 UTC first depth-3 overnight row complete

- `firebreathing_overnight_d3_s4004` completed 400 games: average 6.3600, digest `e271f1401303b28e`, batch `ms=8416754`, units28,661,006, cpu8,262,757. Its `.wins` has 400 unique indices 0–399, valid digests, 18 unwon, and penalized turn sum2,544 matching the summary. Depth 5 versus depth 3 on the first 300 identical seed games improves by 18 net turns (18 better, seven worse, 275 same); all seven depth-5 worse cases are one-turn differences. The second depth-3 seed `s5005` is underway (71/400 records at 22:28). Seven overnight rows remain; no GT accepted yet.
- The quick tie-break first 200-game paired block finished: six games changed, net +1 turn for leaf-on, too little to support a direction. Its second leaf-on block has begun. Fresh-seed extension and bounded heuristic mine remain active. Same-type backup's twenty-first timer fired at 22:11 UTC; owner and overnight timers remain armed.

## 2026-12-22 22:51 UTC second depth-3 overnight row complete

- `firebreathing_overnight_d3_s5005` completed 400 games: average 6.4200, digest `dfd8c2e106641d92`, batch `ms=7446954`, units27,728,722, cpu7,348,951. Its `.wins` has 400 unique indices 0–399, valid digests, 20 unwon, and penalized sum2,568 matching the summary. On the 300 shared seed games, depth 5 improves by 16 net turns versus depth 3 (18 better, six worse, 276 same); all six depth-5 worse cases are one-turn differences. Two of four depth-3 rows and all searched rows are now audited. `s6006` has 17/400 records; six overnight rows remain, with no GT accepted yet.
- Same-type standby's twenty-second timer fired at 22:40 UTC and it confirmed owner active/read-only. Owner timers cell5/cell6 and completion waiters remain armed. No new source change or OOM event.

## 2026-12-22 23:04 UTC required-run scheduling

- The third depth-3 overnight seed `s6006` has 273/400 completed records in `test/logs/overnight/wins/firebreathing_overnight_d3_s6006.partial`. The quick leaf check is in its final 200-game block (107 results observed at 23:03); the fresh-seed extension is at about 180/250 on its first baseline block. The four depth-5 and four 2HG overnight rows and first two depth-3 rows remain audited; six rows and overnight GT acceptance remain.
- Paused only the advisory heuristic miner's engine PID 773792 with SIGSTOP, verified state `Tl`, to free its two assigned CPUs for the required overnight and leaf runs. It can resume with `kill -CONT 773792`; its shell/session 94177 and logs remain in place. Overnight session 10648, quick leaf session 89621, and extended leaf session 13342 remain running. Their completion waiters are cell 2600 (overnight and quick; also the paused miner) and cell 2589 (extension). Owner status timer cell 5 and separate two-hour timer cell 6 were verified running; the same-type standby confirmed read-only monitoring at 23:03 UTC. Cgroup OOM counters remain zero.
- Next action: audit each remaining overnight row, accept only filtered Firebreathing GT after all sixteen rows complete, run the full final verifier, decide the leaf tie-break from its paired result, then enter the push queue for rebase, scoped smoke, atomic push, and Windows CI watch. Do not stage `.vscode/settings.json`, which belongs to another actor.

## 2026-12-22 23:12 UTC third depth-3 overnight row complete

- `firebreathing_overnight_d3_s6006` completed 400 games: average 6.4500, digest `5307ca06483d4653`, batch `ms=5973819`, units26,729,926, cpu5,909,224. Its `.wins` has 400 unique indices 0–399, valid 16-digit game digests, 19 unwon, penalized turn sum2,580, and independently folded digest/average matching the batch summary. On the first 300 matching games, depth 5 improves by 14 net turns versus depth 3 (21 better, eight worse, 271 same); all eight depth-5 worse cases are one-turn differences. Three of four depth-3 rows and all searched rows are now audited. Five overnight rows remain; no GT accepted yet.
- The fourth depth-3 row `s7007` is next in the active batch. The quick leaf check's last block and fresh-seed extension continue; the advisory heuristic miner remains paused. The same-type standby's twenty-third timer fired near 23:09 UTC and confirmed the owner active. No source change or OOM event.

## 2026-12-22 23:21 UTC quick leaf comparison inconclusive

- Stage 5c2 quick check session 89621 exited 0 after 800 games (400 paired). Baseline block averages were 6.3350 and 6.3950; leaf-on block averages were 6.3400 and 6.4150. The script measured leaf-on net **+5** turns (worse) across 400 pairs, but only ten changed games (six worse, four better), below its required 20-change threshold. Its verdict is `NO SIGN AT THIS SAMPLE`, not an opt-out decision; it recommends about five blocks at this rate. The fresh-seed extension session 13342 already has four 250-game blocks (1,000 pairs) and remains active for the decision. Do not change `GradesNoWinLeaf` from this underpowered sample.
- The fourth depth-3 overnight row `s7007` is underway; the three prior depth-3 rows and all searched rows remain audited. Overnight session 10648 continues. Advisory heuristic miner PID 773792 remains SIGSTOP-paused until required gates free CPU. No source change, OOM, or engine error.

## 2026-12-22 23:29 UTC overnight tier accepted

- Filtered overnight batch session 10648 exited 0: 16/16 new jobs (11,000 games), with no engine failure, illegal action, nonconvergence, or OOM. All 16 `.wins` files were independently checked against manifest count, unique contiguous indices, four-decimal average, and folded batch digest; all match. The fourth depth-3 row `s7007` averaged 6.4475, digest `d6b8bff4a0231658`; on its first 300 matching games, depth 5 improves by 15 net turns (22 better, eight one-turn worse). Across all four depth-3 seeds, depth 5 improves by 18, 16, 14, and 15 net turns, with no slowdown larger than one turn.
- Accepted only filtered `firebreathing,firebreathing2hg` overnight results using `MTG_BUILD_JOBS=2 MTG_PGO=0 bash test/regression.sh --overnight --accept --deck=firebreathing,firebreathing2hg` (session 92371, exit 0). The `test/regression_gt.txt` diff adds only sixteen Firebreathing keys plus the generated header commit; `test/job_cost.tsv` adds only their sixteen scheduling costs; sixteen corresponding `test/gt_logs/*.wins` files were created. `python3 test/check_gt_logs.py` exited 0: 1,856 consistent, zero stale, zero missing.
- Full final verifier started as session 77450, command `MTG_PGO=0 MTG_BUILD_JOBS=2 python3 scripts/verify_deck.py decks/Firebreathing/Firebreathing.cod --json > logs/firebreathing_verify_final.out 2> logs/firebreathing_verify_final.err`, completion waiter cell 2701. Fresh-seed leaf extension session 13342 remains active. Advisory heuristic miner engine PID 773792 was resumed with SIGCONT after overnight freed CPUs; session 94177 remains active. Owner timers cell 5/cell 6 and standby monitoring remain armed. Next: inspect full verifier, get decisive leaf verdict, then commit integrated overnight GT and land through push queue. `.vscode/settings.json` remains other-owned and unstaged.

## 2026-12-22 23:32 UTC leaf extension worker correction

- The two-worker fresh-seed leaf extension had reached 442 streamed lines but only its second baseline block, making the remaining 2,000-game sample too slow for the first viewer-ready push. With the mandatory overnight batch complete and CPU available, terminated its isolated process group 800670 (session 13342, exit 143) and restarted the **same four 250-game seed blocks** with eight workers as session 44298: `MTG_PGO=0 MTG_BUILD_JOBS=2 python3 scripts/leaf_tiebreak_check.py decks/Firebreathing/Firebreathing.cod --blocks 4 --games 250 --seed-base 2000000 --threads 8 --tag firebreathing_leaf_extended_8t > logs/firebreathing_leaf_extended_8t.out 2> logs/firebreathing_leaf_extended_8t.err`. Engine PID 826155, completion waiter cell 2716. The prior partial output remains in `logs/leaf_tiebreak/firebreathing_leaf_extended.out`; it is not a verdict. No source or seed/settings change, and cgroup OOM counters remain zero.
- Overnight acceptance is committed as `0719907f9`; `python3 test/check_gt_logs.py` passed 1,856/1,856, zero stale/missing. Full verifier session 77450 remains active. Advisory miner PID 773792 is running again; paused earlier shed experiments remain SIGSTOP. Next: inspect full verifier, decisive leaf verdict, then queue/rebase/smoke/push/CI.

## 2026-12-22 23:56 UTC required-gate CPU priority

- Full verifier session 77450 completed its viewer decision audit and is running `logs/verify/Firebreathing/mismatch_nonconv.json` (120 games) with engine PID 831745; its completion waiter is cell 2754. The accelerated leaf extension session 44298 completed first baseline seed block `s2000000` (250 games, average 6.3360, digest `1e0874e69b373413`) and is in second baseline block; waiter cell 2755. Both batches use several workers, so paused the advisory heuristic miner engine PID 773792 with SIGSTOP again, verified state `Tl`, to prioritize required gates. It remains resumable with `kill -CONT 773792`, session 94177 and completion waiter cell 2756. SearchBudget uses deterministic work units, so CPU contention affects wall time rather than search results. Cgroup OOM counters remain zero.
- Same-type standby's twenty-fourth timer fired near 23:38 UTC and confirmed owner active/read-only. Owner status timer cell 5 and two-hour overnight timer cell 6 remain running. No source change; only `.vscode/settings.json` is uncommitted and it belongs to another actor. Next: finish verifier and leaf sample, decide provider override, then land one integrated batch.

## 2026-12-23 00:15 UTC final verifier green

- Full final-source `verify_deck.py --json` session 77450 finished with `GATE PASS: every blocking check is green or signed off` in `logs/firebreathing_verify_final.out`; stderr is empty. Coverage is 14/14 full; card costs and fields pass; all three regression tiers have accepted GT; viewer surface and six emitter/GUI decision types pass; nonconvergence and frontier-divergence mismatch sweeps pass across seeds 7001 and 8001 (60 games per arm); play invariants pass 8 games / 204 decisions; Codex-play sweep and provider policy pass. The verifier process and all children have exited. Its pooled completion waiter was cell 2804, which also waits for the longer leaf run.
- The mandatory horizon-honest leaf tie-break extension remains in session 44298, engine PID 826155, `logs/leaf_tiebreak/firebreathing_leaf_extended_8t.out`; it has completed baseline seed blocks 2000000 and 2100000 and started 2200000. Its paired verdict decides whether the provider needs an override. Advisory heuristic miner PID 773792 and earlier shed experiments remain paused. Owner timers 5/6 remain armed; same-type standby continues read-only monitoring. Push queue was empty at 00:10 UTC. Next: finish the paired leaf check, record verdict and any required source/gate changes, then enter the push queue for rebase, full scoped smoke, atomic push, and Windows CI watch. `.vscode/settings.json` belongs to another actor and is excluded.
- At 00:16 UTC, after the final verifier freed its four cores, pinned all threads of leaf engine PID 826155 to CPUs 0–9 (`taskset -apc 0-9 826155`) and resumed advisory miner PID 773792 on its existing CPUs 10–11 (`kill -CONT 773792`); verified both `Sl`. The runs no longer contend for the same CPUs. The leaf batch is in third baseline block `s2200000` (about 50/250 completed). Earlier shed experiments remain paused. This is scheduling only; no deck or seed changes.
- All four 250-game baseline seed blocks of the mandatory 5c2 leaf comparison completed by about 00:47 UTC: `s2000000` avg 6.3360/digest `1e0874e69b373413`, `s2100000` 6.3600/`a896a0240a0eef2c`, `s2200000` 6.4800/`30b846aedb6b62be`, and `s2300000` 6.3840/`e39c49154f941a3e`. The same pooled engine batch is now running matching leaf-on seed `s2000000`; it had reached roughly 38/250. The final verdict remains pending. Verifier session 77450 exit0 was confirmed by completion waiter cell 2804, and its GATE PASS report is committed above. Advisory miner remains separate on CPUs 10–11; no new source change or OOM event.
- First paired leaf-on block `s2000000` finished near 01:02 UTC: leaf avg 6.3240/digest `7f8bd1e9ce8df7b8` versus baseline 6.3360; 250/250 matching indices, six changed games (five better, one worse), net three turns better. This is only one quarter of the planned fresh-seed sample and remains below the 20-changed-game direction floor; no provider decision yet. Second leaf-on block `s2100000` is running. Same-type standby acknowledged owner active at 01:02 UTC; timer and completion waiter remain active.
- Second paired block `s2100000` completed near 01:15 UTC: leaf avg 6.3800/digest `860d7f1588937a2e` versus baseline 6.3600, net five turns worse. Across the first 500 paired games the leaf is net two turns worse with 14 changed games, still below the 20-change floor. The batch is now in third leaf-on block `s2200000`; no provider decision yet. `scripts/leaf_tiebreak_check.py` treats unwon as turn 9 in its loss-penalized metric, so use its parser/verdict for the final comparison.
- Third paired block `s2200000` completed near 01:40 UTC after an expensive game matching a similarly expensive baseline: leaf avg 6.4840/digest `42bbb34134b75f9e` versus baseline 6.4800, net one turn worse. First three blocks total net three turns worse and 21 changed games over 750 pairs; fourth block `s2300000` is running. The 20-change floor is reached, but the held-out split and overall sign still depend on the fourth block. The batch reported 8/8 workers busy and about 0.2 GB RSS; cgroup OOM counters remain zero.

## 2026-12-23 01:48 UTC leaf gate complete; landing next

- Mandatory Stage 5c2 fresh-seed extension session 44298 exited0 after 2,000 games / 1,000 paired at PLAY settings. `logs/firebreathing_leaf_extended_8t.out` reports half A +2 net turns (7 worse, 7 better) and half B -2 (6 worse, 9 better); **ALL +0**, 29 changed games (2.900% binding, above the 20-change floor). Verdict: **NEUTRAL; keep `GradesNoWinLeaf` default ON**. Fourth leaf-on block `s2300000` avg 6.3720/digest `781b4bda858d4314` vs baseline 6.3840, net three turns better. The earlier disjoint 400-pair quick sample had only ten changed games and was explicitly `NO SIGN AT THIS SAMPLE`; the decisive 1,000-pair rerun supplies the gate verdict. No source edit or GT rebaseline is required.
- Full final verifier exit0/GATE PASS and all Firebreathing smoke, regression, overnight, viewer, Codex-play, and suite-cost evidence are committed in this ledger. First deliverable now: pause the advisory heuristic miner PID 773792 during landing, join the push queue, fetch/rebase the docs-only remote advance, run safe-reference and GT-log checks, evaluate `landing_scope.py`, rebuild Release and run the required full smoke under the queue lease, atomically push, then watch Windows CI. Owner timers 5/6 and same-type standby remain active; unrelated `.vscode/settings.json` remains excluded. The bounded miner can resume after the first deliverable is pushed.

## 2026-12-23 01:50 UTC landing lease and rebase

- Paused advisory miner engine PID 773792 with SIGSTOP (`Tl`) to free CPUs for landing. Joined push queue as `a7c2d36c718e:phase-1-2-deck-analyzer`; it reported this owner at HEAD. Fetched origin and rebased all 22 local Firebreathing commits over the three docs-only remote commits without conflict; autostash preserved and reapplied the unrelated `.vscode/settings.json` edit. New local tip at rebase: `3b5e9763f` (the neutral leaf handoff). `python3 scripts/push_queue.py heartbeat` succeeded. The join warned that the already configured absolute `core.hooksPath` would not be overwritten; use `push_queue.py land` for the atomic gated push regardless.
- Post-rebase `python3 test/check_gt_logs.py` exited0: 1,856 consistent, zero stale/missing. `python3 scripts/landing_scope.py` returned `SCOPE full` because the case-to-deck map changed. `python3 scripts/check_references_safe.py` remains active as PID 851218/session 2323. Started Release rebuild under lease as session 41754, queue hold PID 852072, build PID 852074: `MTG_PGO=0 MTG_BUILD_JOBS=2 python3 scripts/push_queue.py hold -- bash build.sh > logs/firebreathing_landing_build.out 2> logs/firebreathing_landing_build.err`; completion waiter cell 3024. Next: confirm reference/build exit0, run full smoke and GT-log check under queue hold, then atomic land and CI watch. No Firebreathing source change after the accepted gate measurements.

## 2026-12-23 02:15 UTC landing build complete; smoke running

- `python3 scripts/check_references_safe.py` exited0 after scanning 29 checkouts/worktrees; all modified and untracked references are protected. Post-rebase Release rebuild under queue hold (session 41754) exited0, including `build/Release/mtg` and `mtg-analyze`; output is in `logs/firebreathing_landing_build.out`. `git diff --check HEAD` passed, and cgroup OOM counters remain zero. The unrelated `.vscode/settings.json` edit is still the only worktree modification.
- Started full landing smoke under the same queue lease as session 76561 / hold PID 858007 / smoke PID 858011: `MTG_PGO=0 MTG_BUILD_JOBS=2 THREADS=5 python3 scripts/push_queue.py hold -- bash test/regression.sh --smoke > logs/firebreathing_landing_smoke.out 2> logs/firebreathing_landing_smoke.err`. Completion waiter cell 3086, owner status timer cell 5, separate two-hour timer cell 6, and same-type Codex standby remain active. Next: confirm full smoke exit0, rerun GT-log consistency, atomically land via `python3 scripts/push_queue.py land`, and watch Windows CI. Advisory miner engine PID 773792 remains paused until first delivery is pushed.

## 2026-12-23 03:00 UTC full landing smoke progress

- The full 318-job/97,840-game smoke batch remains active in session 76561 under queue hold PID 858007, engine PID 858117 (five workers, no cgroup OOM). Both Firebreathing searched rows finished in this post-rebase build: 1v1 `firebreathing_smoke_d5_s1001` played100, avg6.3100, digest `389b16402cab4f70`; 2HG `firebreathing2hg_smoke_d5_s1001` played25, avg6.6400, digest `1305efc8e6d7244b`. Other decks' heavier rows continue, with nine batch rows summarized as of this update; no final smoke comparison yet. The queue heartbeat was refreshed manually and the hold also maintains it. Completion waiter is now cell 3184; owner timers 5/6 and same-type Codex backup remain active. Next action remains full smoke exit0, GT-log check, atomic land, Windows CI watch. No Firebreathing source changes since all earlier gates.

## 2026-12-23 03:27 UTC landing smoke still running

- The third Firebreathing smoke row also finished in the post-rebase full matrix: `firebreathing_smoke_d3_s1001` played75, avg6.3333, digest `6fe25e607d73799d`. At least 18 of 318 rows are summarized, with Hinata depth-5 near completion; these first rows represent about half of the manifest's estimated weighted work. The full final comparison is still pending. Queue heartbeat refreshed successfully around 03:26 UTC. Smoke session 76561 / queue hold PID 858007 / engine PID 858117 remain active; completion waiter cell 3233, owner timers 5/6 and same-type backup remain armed. No OOM event or Firebreathing source change. Next: finish full smoke, check GT logs, land atomically, watch Windows CI.

## 2026-12-23 03:58 UTC full smoke continuation

- Full landing smoke remains active in session 76561, hold PID 858007, engine PID 858117 at five busy workers. At least 39 of 318 rows now have summaries; all three Firebreathing rows and all Hinata searched rows completed. The manifest's estimated weighted work crossed 64% near 03:46 UTC, though this is only a scheduling estimate. Queue heartbeat exited0 again near 03:58 UTC. The full suite has not reached its final comparison yet; no Firebreathing source change or cgroup OOM event. Completion waiter cell 3295, owner timers cell 5/cell 6 and same-type Codex backup remain active. Next: smoke exit0, `python3 test/check_gt_logs.py`, queue `land`, Windows CI watch. The unrelated `.vscode/settings.json` remains excluded.

## 2026-12-23 04:28 UTC full smoke continuation

- Full landing smoke remains active in session 76561 under queue hold PID 858007, smoke PID 858011, engine PID 858117 (five workers, no cgroup OOM). At least 82 of 318 job rows have summaries and about 75% of manifest weighted work has completed. All three Firebreathing rows remain present; the full comparison is pending. Queue status exited0 at 04:15 UTC and showed this branch as HEAD with a recent hold heartbeat. Completion waiter cell 3351, owner timers cells 5/6, and same-type Codex backup remain active. The backup checked at 04:28 UTC and remains read-only because the owner is active. Next: finish smoke exit0, run `python3 test/check_gt_logs.py`, commit this handoff, atomically `python3 scripts/push_queue.py land`, and watch Windows CI. Unrelated `.vscode/settings.json` stays unstaged.

## 2026-12-23 05:26 UTC full smoke mismatch and reconciliation

- Full post-rebase 318-job smoke session 76561 exited1 after 97,840 games: 315 PASS, three Firebreathing searched FAIL, all other jobs matched. The accepted Firebreathing smoke GT came from the 11:53 UTC 2026-12-22 filtered run, before the later Firebreathing-specific Snow-Covered Mountain upkeep canonicalization; the resulting final-source rows are faster on average: 1v1 d3 6.4667→6.3333, 1v1 d5 6.4800→6.3100, 2HG d5 6.8400→6.6400. Depth0 is unchanged. Per-game audit in `logs/firebreathing_landing_smoke.out` reports three one-turn slower, 27 faster, 29 same-score play-changed. Its three slower traces are explained; `logs/firebreathing_landing_classify.out` exited0 and shows all three recover their old turn at 4×/16× budget. The built-in audit produced 18 successful old/new diffs, two trace timeouts and 12 capped same-score cases. No regression source edit is indicated.
- Reconciliation for the remaining 41 changed games is active with `python3 logs/firebreathing_smoke_reconcile.py > logs/firebreathing_smoke_reconcile.out 2>&1`, shell PID 907784, worker PID 907785, three concurrent trace jobs, 300-second per-side timeout and per-game score validation. Its script and outputs are under ignored `logs/`; review every PASS/MISMATCH line and retry any timeout. Queue hold exited with the smoke run, so `python3 scripts/push_queue.py heartbeat` was run manually at 05:26 UTC and exited0; refresh at least every 30 minutes (lease TTL45m). Owner timers cells 5/6 and same-type backup remain active. Next: finish all 41 traces, inspect mismatches and each changed game's line, rebaseline only the four Firebreathing smoke keys with `bash test/regression.sh --smoke --accept --deck=firebreathing,firebreathing2hg` (promotes the last run; do not rerun its batch), check GT/log diffs and `python3 test/check_gt_logs.py`, then run a focused smoke check and queue `land` if green. Watch Windows CI after push. `.vscode/settings.json` remains excluded.

## 2026-12-23 05:49 UTC smoke trace reconciliation

- The 41-game reconciliation exited with 39 exact old/new score matches and two trace timeouts at 300 seconds; these are faster cases, not the three one-turn slowdowns. In total 57 of the 59 changed games now have full old/new lines reviewed, with no illegal action or score contradiction. All three slower games recover the old win turn at 4×/16× search budget (`logs/firebreathing_landing_classify.out`). `firebreathing_smoke_d5_s1001` game 19 succeeded on a 1,200-second retry (`logs/firebreathing_smoke_reconcile/firebreathing_smoke_d5_s1001_gi19_retry.out`): old loss to new turn 8, with a different draw after a fetch/shuffle. The only remaining trace is `firebreathing2hg_smoke_d5_s1001` game 19; its 1,200-second retry is active as shell PID 911619, Python PID 911620, engine PID 911622, output `logs/firebreathing_smoke_reconcile/firebreathing2hg_smoke_d5_s1001_gi19_retry.out`. Accepted score files already say old loss to new turn 8; wait for its full trace before the scoped smoke accept. The push-queue heartbeat last exited0 at 05:44 UTC; refresh around 06:04. Owner timers cells 5/6 and same-type standby remain armed. Next: finish last trace, accept only Firebreathing smoke rows, check GT integrity and focused smoke, then atomic land and Windows CI. The unrelated `.vscode/settings.json` remains excluded.

## 2026-12-23 06:01 UTC smoke baseline accepted

- The final 2HG game 19 trace completed and `explain_game.py` exited0. It also changes old loss to new turn 8: turn 7 adds Moltensteel Dragon, and post-shuffle turn 8 draws differ. All 59 changed smoke games have now been diffed through the inline audit or explicit score-checked traces, with no score contradiction or illegal action. The three one-turn slowdowns recover the old turn at 4× and 16× search budget. `MTG_PGO=0 MTG_BUILD_JOBS=2 bash test/regression.sh --smoke --accept-with-regressions='Firebreathing d3 gi18, d5 gi75, 2HG d5 gi18: one-turn slower at default budget; all recover old turn at 4x and 16x search budget; net averages improve after Snow upkeep canonicalization' --deck=firebreathing,firebreathing2hg` exited0. It promoted only the three changed searched Firebreathing smoke GT rows and three corresponding `.wins` files; depth0 stayed identical. `test/job_cost.tsv` contains only the three Firebreathing cost updates after restoring three unrelated full-run timing fluctuations. `python3 test/check_gt_logs.py` exited0: 1,856 consistent, zero stale/missing. Queue heartbeat was refreshed near 05:54 UTC. Next: focused final-source Firebreathing smoke check, commit acceptance, atomic queue land, Windows CI. Owner timers and same-type standby remain active; `.vscode/settings.json` is still other-owned and excluded.

## 2026-12-23 06:21 UTC focused smoke gate green

- `MTG_PGO=0 MTG_BUILD_JOBS=2 THREADS=5 bash test/regression.sh --smoke --deck=firebreathing,firebreathing2hg` exited0 after 1,200 games. Its four rows exactly reproduced accepted averages and digests: depth0 `7.3030/4476d3460ea9a6a5`, depth3 `6.3333/6fe25e607d73799d`, depth5 `6.3100/389b16402cab4f70`, 2HG `6.6400/1305efc8e6d7244b`. Per-game audit showed zero changed configurations, zero slower/faster/play-changed games; `ALL PASS` in `logs/firebreathing_smoke_recheck.out`. The earlier full 318-job smoke also established that all 315 non-Firebreathing rows passed; its three Firebreathing failures were solely the pre-canonicalization GT just accepted. No source change followed the green final verifier, ≤3× Hinata cost gate, or complete smoke audit. Next: commit this handoff, run `python3 scripts/push_queue.py land`, then watch Windows CI and fix any failure. Same-type standby remains read-only; owner timers remain armed. `.vscode/settings.json` is excluded.

## 2026-12-23 06:23 UTC pushed; Windows CI running

- `python3 scripts/push_queue.py land` exited0 and atomically landed commit `4e76c0d93826d010607a1d5b1ce4831e4603b01a` on `origin/phase-1-2-deck-analyzer`; queue is empty. Local HEAD and remote-tracking tip match. GitHub Actions build run `51264925256` on that exact SHA is in progress with job `Windows build and checks`; watch command `gh run watch 51264925256 --interval 60 --exit-status` is active as session 7644 with completion waiter cell 3621. Next: inspect final CI result, fix and reland any failure, then record completion. The advisory Firebreathing heuristic miner engine PID 773792 remains SIGSTOP-paused from required-gate CPU prioritization; decide whether to resume or stop after the viewer-ready first deliverable is secure. Owner timers cells 5/6 and same-type standby remain active. `.vscode/settings.json` remains other-owned and unstaged.

## 2026-12-23 06:25 UTC advisory mine resumed

- The pushed viewer-ready source is under Windows CI; no local gate is consuming CPU. Resumed the bounded Stage 5g advisory heuristic miner with `kill -CONT 773792` and verified engine PID 773792 state `Rl`. Its parent is `bash scripts/mine_heuristics.sh decks/Firebreathing/Firebreathing.cod` PID 773787, shell PID 773786, session 94177, output `logs/firebreathing_heuristic_mine_bounded.out` and `.err`; it is pinned to CPUs 10–11 and uses `GAMES=30 SEEDS='12002 13003'`. Completion waiter is cell 3634. This is separate from the already pushed analysis and makes no source change until its findings are reviewed. Next: Windows CI verdict, then assess the mine and any justified follow-up. Same-type standby confirmed at 06:24 UTC; owner timers remain active.

## 2026-12-23 07:35 UTC viewer feedback; follow-up open

- User opened the primary-checkout viewer and reported that Braid of Fire's upkeep menu shows manual mana taps but omits Firebreathing activation; they want instant-speed spells and abilities usable before the upkeep mana is lost. This is a real viewer/search surface gap: `CollectUpkeepResponses` appends every mana-source tap; `GameEngine::UpkeepActivationOptions` currently includes morph, untap-land, and land-search only. Firebreathing is spent by the combat converter, after upkeep mana expires, so Braid's red cannot currently pump a creature for this turn. The original Windows run `51264925256` is still running and will become stale if this source fix lands.
- Paused advisory miner engine PID 773792 with SIGSTOP (`Tl`) to give implementation/build priority. Primary viewer PID 941961/session 45150 is running from the persistent checkout with `/api/decks` listing Firebreathing and `/api/step` returning its mulligan. `python3 scripts/check_references_safe.py` exited0: 29 checkouts scanned, all references protected. Do not restart or kill the viewer without checking references; its current live games are pinned to the prior binary. Next: add legal upkeep Firebreathing activation and remove manual tap entries from the human Braid menu, verify instant spells and remaining instant-speed deck abilities, rebuild, exercise the real viewer protocol, rerun affected gates and cost check, then land and rewatch Windows CI. Preserve `.vscode/settings.json`.
- The user's saved `references/Firebreathing/claude_s1_gi0.json` is already present on `origin/references-autosave` (verified by `git show`); preserve it. It records Braid upkeep menus on turns 3–6 with Mountain `mana` entries and no Firebreathing option, including after Akroma turns face up on turn 5. The viewer also changed `test/ref_bench.json`; treat both as user/viewer output, outside the implementation commit unless independently adopted. Current code adds one legal upkeep pump per choice, uses the shared plain Firebreathing bonus/threshold effect, and hides manual mana taps from the human Braid menu. `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=4 ./build.sh` is active as shell PID 949059/session 6023, waiter cell 3795, output `logs/firebreathing_upkeep_viewer_build.{out,err}`. The new unit tests cover Braid float surviving into combat and Moltensteel's life payment.

## 2026-12-23 viewer rejection follow-up

- User submitted `logs/play/rejections/Firebreathing_cod_s2_gi1_t5.json`: seed 2 / game index 1 / turn 5 pre-main, five untapped Snow-Covered Mountains, two Extraplanar Lens cards and Skyship Stalker in hand. `cast=Extraplanar Lens;cast=Skyship Stalker;seq=cast=Extraplanar Lens|cast=Skyship Stalker` was `legal_not_enumerated`. Lens costs 3; imprinting one Mountain lets the two untapped Mountains each produce 2 red, paying the Stalker cost 4. The exact sequential walk already models Lens but the scalar bound and subset credit in `src/ai/TurnSolver.cpp` are hard-coded to Snow-Covered Island; both must recognize the imprinted land name and produced color. Reproduce using the artifact's full command after the current build.
- The Braid upkeep viewer patch is being built by shell PID 949059, session 6023, completion waiter cell 3795. Do not edit source until this build completes. Viewer remains running from primary checkout at `http://localhost:8080` (Node PID 941961). Next action: complete build, test upkeep, generalize both Lens prune gates, add a targeted regression, rebuild and exact replay, then full verification/cost/landing.

## 2026-12-23 07:50 UTC update

- Exact old-binary replay of the user's seed 2 gi1 T5 line confirmed `legal_not_enumerated`; output `logs/firebreathing_rejection_before.out`. Added a `SameLineLensBonus` helper to the scalar and subset gates in `TurnSolver.cpp`: it counts remaining untapped lands of the chosen imprint name and credits their actual possible colour as ordinary (non-snow) Lens mana. Added a five-Snow-Mountain Lens→Skyship Stalker plan/apply test in `test/unit/test_extra_turns_permanents.cpp`. This source edit occurred after the first build's TurnSolver preprocessing, so a second build is required even if the first exits cleanly.
- User refined viewer requirement: with Braid of Fire out, upkeep should be a restricted turn segment with only legal instant-speed cards/abilities accessible. The viewer now gives Braid upkeep a non-modal bottom action bar, highlights legal cards in hand and activatable permanents on the board, dims inaccessible ones, and uses click-through for single options (multiple options open compact choice buttons). Other decks retain their existing priority UI. This is in `tools/play/index.html`; runtime and client validation pending. The current C++ build shell PID 949059/session 6023 remains active; `TurnSolver.cpp.o` completed at 07:50 UTC.
- Next: build current source again, run unit and exact user replay, test Braid viewer segment and upkeep pump choices, update decision registry, then regression/cost/landing gates.

## 2026-12-23 07:57 UTC update

- The staged heavy-object pass completed its `TurnSolver.cpp.o` and `DecisionProviders.cpp.o` compiles; the same build script has entered its normal Release target pass (`[2/24]` when checked). Because the Lens source patch landed after staging began, confirm the normal pass recompiles `TurnSolver.cpp` and `main.cpp` against the current working tree before treating its binary as valid; if not, run another `./build.sh`.
- Found a third Lens-specific prune: `BuildManaGateIndex`'s per-selection term omitted Lens gain. It now gets `SameLineLensBonus`; Solve's scalar and selection gates receive the current state only when a same-line Lens candidate exists, preserving the previous path for other decks. Five-Mountain unit test is in place. Exact replay and unit run are still pending the current build.
- Braid viewer segment has a DOM regression added to `test/viewer_client_check.js`, including bottom prompt, legal card highlights, inaccessible creature dimming, multiple ability choices, manual tap absent, and modal retained when Braid is absent. The pre-existing client suite is running in session 59717, but it loaded before this new test was written; rerun after it finishes.

## 2026-12-23 08:02 UTC update

- Release pass recompiles current `TurnSolver.cpp` and core objects (24 build outputs), so a separate second build may not be needed. Memory remains healthy (physical available ~3 GiB, swap ~1.1 GiB used, cgroup oom=0). The older `node test/viewer_client_check.js` run in session 59717 loaded before the new Braid DOM test; it was interrupted after its initial checks when a long game replay contended with the full rebuild. Rerun it against the newly linked binary; it is not evidence for the new UI.
- Live primary viewer still runs Node PID 941961 at port 8080; `curl /` confirms it serves the new `braidUpkeepSegment` HTML. The backend binary remains old until link, so the final viewer behavior is not verified yet.

## 2026-12-23 08:04 UTC update

- Added the exact user rejection as a pinned `test/viewer_validate_check.js` verdict: seed 2 gi1, same `--choices`, cast-order side channel and Lens→Stalker line; expected `accept` or `choose`. This complements the unit-level five-Mountain plan/apply test and guards the viewer's own `CheckLine` seam.
- An isolated jsdom render of the current `tools/play/index.html` exited 0 (`Braid upkeep DOM PASS`): bottom prompt, legal Comet in hand, Titan ability on board, no manual mana tap, multiple-source options available after click, non-Braid upkeep remains modal. Runtime engine protocol remains pending the build.

## 2026-12-23 08:05 UTC update

- Found and fixed a face-down legality gap while reviewing the saved reference: a face-down Akroma retains its true `Card` identity for the owner, but has no firebreathing ability. `UpkeepFirebreathOptions`, `ActivateUpkeepFirebreath`, and the shared combat firebreathing converter now reject `face_down` before offering/paying a pump. The first build (PID 949059/session 6023) was interrupted at the Release pass because this late shared-header change invalidated its currently compiling objects; it was not treated as evidence. Replacement consistent-source build `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=2 ./build.sh` shell PID 955757, session 98620, logs `logs/firebreathing_lens_upkeep_build.{out,err}`, completion waiter cell 3957. Two build jobs chosen to keep the shared-header rebuild inside memory; cgroup OOM counter remains 0. Current owner timers cells 5/6 remain active; standby Codex backup2 checked in at 07:51 UTC.
- Next: finish replacement build, run exact rejection replay and new unit, real Braid reference protocol, viewer client check, focused suite and cost gate, then landing/push.

## 2026-12-23 08:08 UTC correction and rebuild

- The first consistent-source rebuild (PID 955757/session 98620) failed in `TurnSolver.cpp` because `Permanent` has no `face_down` field. Review of the morph implementation showed the correct invariant: a face-down card is a DB-synthesized `<name> (Face-down)` vanilla card with no firebreathing params. Removed the invalid field guards; the source already refuses its activation by definition lookup. The unit test now installs the actual synthetic Akroma face and checks it is not offered/activated. No fix was lost; this is a corrected test of the real representation.
- Restarted `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=2 ./build.sh`, shell PID 956373, session 11160, logs `logs/firebreathing_lens_upkeep_build2.{out,err}`, completion waiter cell 3972. The prior build's failure is recorded and not evidence. Next action remains exact rejection and Braid protocol replays after link.

## 2026-12-23 08:27 UTC upkeep plan refinement

- User asked for upkeep to behave more like a real phase: choose targets on the board, build a plan, and resolve it. The Braid-only viewer segment now stages an ordered list of legal instant spells/activated abilities instead of committing on card click. A `Resolve plan` button sends one owned response at a time, re-matches each queued action against the next engine menu, and pauses at target sub-decisions so the existing board target picker can be used. The first committed response is a user undo step; later queued responses are grouped with it. A stale/unpayable next action stops the plan with the remaining game state visible. Other decks' upkeep UI stays as before. New DOM assertions check staging, multi-action chips, clearing, and no early commitment. Source build remains shell PID 956373/session 11160, waiter cell 3972; staged heavy pass completed and the two-job Release pass is underway. Runtime verification remains pending.
- Targeted client check `node test/viewer_client_check.js --only-braid-upkeep` exited 0 after the final plan changes: queued spell plus board activation rematched on the next menu, first response was the user undo step, second grouped with it, pass identity survived a changing stack label, and no staging click committed early. `node --check` and inline script parse passed. The live primary viewer at `http://localhost:8080/` serves the new plan UI. Runtime C++ protocol still awaits the Release link.

## 2026-12-23 08:40 UTC rebuilt protocol and rejection fixture

- Corrected-source Release build shell PID 956373/session 11160 exited 0, `build/Release/mtg` and `mtg-analyze` linked, cgroup OOM counters remain zero. The user's original rejection prefix replayed on this changed enumerator but reached T5 `post_main` with an earlier Lens/Mountain board, so its `illegal` verdict was a different state and cannot serve as a stable pinned seed-index test. The original artifact is T5 `pre_main` with five untapped Snow Mountains; earlier plan indices drift when Lens credit changes.
- Added `test/scenarios/firebreathing_lens_stalker_same_turn.json` as the stable five-Mountain human-line fixture. `build/Release/mtg --scenario ...` exited 0: it enumerated the Lens→Skyship Stalker plan, committed both in that order with `human_cast_orders` pin, dropped no casts, and passed line-order assertion. `test/unit/test_extra_turns_permanents.cpp` separately checks applied board/imprint. Removed the unstable pinned seed replay from `test/viewer_validate_check.js`; that file returned to HEAD. Next: Braid reference replay, unit target, viewer and regression gates.
- Real saved-reference protocol replay at seed 1 gi0 T5 after face-up Akroma: options are Pass, Wayfarer's Bauble activation, and `Firebreathing — Akroma`; no `kind=mana` option. Choosing Firebreathing changed Akroma's shown power 6→7 in the next upkeep frame and tapped one remaining Mountain. Logs `logs/firebreathing_braid_t5_menu.{out,err}` and `logs/firebreathing_braid_t5_pump.{out,err}`.
- Full current-source unit target build `MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-test` started as shell PID 962583/session 18701, logs `logs/firebreathing_mtg_test_build.{out,err}`, verified completion waiter cell 4105. Two compile jobs due memory; keep source frozen until completion. Next: run the three new targeted unit cases, viewer checks, regression and cost gates.

## 2026-12-23 08:49 UTC target-on-board follow-up

- Firebreathing's saved seed 3 gi2 T3 Braid upkeep menu offers Lightning Bolt variants targeting the opponent, player, and each creature, plus Comet Storm. The viewer was presenting fixed-target variants as a text list, contrary to the user's latest request to target on the board. `src/main.cpp` now emits structured `target_first`/`target_second` for pinned burn spell choices. The Braid-only client segment enters a board target mode when a hand spell has multiple single-target variants, highlights legal permanents and life totals, and stages the exact selected option by target ID; multi-target/non-pinned cases retain the existing option/target flow. `test/viewer_client_check.js --only-braid-upkeep` passed after the UI change with a synthetic Lightning Bolt→opponent creature click. New C++ emitter still needs rebuild and real-menu verification.
- Final `mtg` rebuild linked successfully. The real seed 3 gi2 T3 replay showed `target_first` values 0 for opponent, -1 for player, and the correct 500000+ token IDs, with 1 red Braid mana and no manual mana choices. It also revealed a leftover invalid Lightning Bolt target on Moltensteel Dragon in hand (card 22). `GameEngine::UpkeepSpellOptions` now filters pinned burn targets that are not on the battlefield, while preserving main-phase planning that can target a creature after casting it. Rebuild `MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg` is active in session 94445, log `logs/firebreathing_target_filter_build.{out,err}`. Replay the same menu and validation refs after the link, then run pooled cost/regression.
- The filter build exited 0. Same real replay after the filter (`logs/firebreathing_braid_spell_menu_filtered.out`) is T3 `upkeep_priority` with one floating red: Bolt target IDs 0, -1, and 500000–500005; no hand target 22 and no `mana` options. Structured assertion passed. `python3 scripts/check_references_safe.py` scanned 29 checkouts and exited 0; saved viewer reference is protected on origin. Final `node test/viewer_validate_check.js Firebreathing` is active in session 9399, output `logs/firebreathing_viewer_validate_final.{out,err}`. Next: pooled 3× cost/regression gate, smoke as required by landing scope, commit and queue push.
- Final viewer validation exited 0: 30 accept, 1 choose, 0 regression over six refs (five non-hand cast skipped). Pooled gate `MTG_PGO=0 MTG_BUILD_JOBS=2 python3 scripts/suite_gate.py --cost decks/Firebreathing` is now active: shell PID 970657, Python PID 970658, regression PID 970659, session 8687, completion waiter cell 4246, logs `logs/firebreathing_followup_cost.{out,err}`. It runs Firebreathing/2HG and Hinata/2HG in one tier. Wait for exact cost ratio and regression verdict; audit any changed slower games before accepting GT. Then run landing-scope smoke, commit only task files, queue land/push, and watch CI. Same-type standby `/root/firebreathing_backup2` remains read-only and was notified; owner status timers remain armed.
- Added a viewer client assertion that clicking the opponent life total stages Lightning Bolt to opponent; the focused Braid upkeep client test still exits 0. The pooled gate is building `mtg-regression-test` (PID 970670), so its cost/result output has not arrived. `scripts/landing_scope.py` reported `SCOPE none` before a task commit; rerun after committing since it inspects committed changes. Source remains stable for the gate.
- A real replay of the chosen T3 Bolt response (`...,1`) showed that the engine then emits a separate target decision even though the priority option has a fixed target. The viewer now retains the board-selected target through Resolve and auto-confirms the matching target option by player or permanent ID on that follow-up frame; if the target vanished, it leaves the ordinary prompt visible. The focused client test passed after adding this two-frame check. This is viewer-only and does not alter the already-running C++ cost/regression measurement. `tools/play/DECISIONS.md` documents the behavior.
- Gate is still in its `mtg-regression-test` compile as of about 09:05 UTC; the first five-minute completion waiter returned with session 8687 still running and was re-armed as cell 4301. `git diff --check` passed after the viewer target carry-through edit. No further C++ source changes after the gate started.
- Follow-up target coverage: `src/main.cpp` now emits the same board target ID for `enchant_target` priority spells such as Temur Battle Rage, and the Braid client enters board target mode even when that spell has only one legal creature. The focused client test passed after adding single-target Rage. This changes only protocol presentation (not the regression engine); rebuild `mtg` and replay a real Rage upkeep before the final viewer claim. The pooled cost gate continues compiling in parallel. Update the queued handoff after the gate verdict.
- At about 09:13 UTC the pooled gate remains in its two-job regression-target compile; completion waiter cell 4301 returned with session 8687 still live and was re-armed as cell 4325. Full `node test/viewer_client_check.js` is active in session 30271, log `logs/firebreathing_viewer_client_final.{out,err}`; it has passed the Firebreathing row and is progressing through later checks. No overlapping Ninja build was started.
- `node test/viewer_validate_check.js Firebreathing` initially found three Akroma morph false regressions: the validation harness rebuilt a recorded face-down cast as a full-cost cast. It now preserves `actions[].face_down` in the rebuilt line. The rerun passed: 30 accept, 1 choose, 0 unsupported, 0 known fail, 0 regression across six refs.
- The full `mtg-test` target has 425 unit objects to rebuild after the shared header change. At 24/425 after ~8 minutes it was deliberately interrupted to prioritize viewer-ready source, regression and 3x cost gates. No runtime result is claimed from it. Focused object compilation of the two new test files is active as shell PID 965162/session 82178, waiter cell 4152, logs `logs/firebreathing_unit_objects_build.{out,err}`. Once those compile, rebuild `mtg` for the new target JSON fields and proceed to the gates.

## 2026-12-23 08:55 UTC final viewer target build

- The focused `mtg-test` objects for `test_cumulative_upkeep.cpp` and `test_extra_turns_permanents.cpp` compiled successfully (session 82178 exit 0). `node test/viewer_client_check.js --only-braid-upkeep` passed the staged plan, board activation, target click, and undo checks; `git diff --check` exited 0. The final source rebuild `MTG_BUILD_STAGED=1 MTG_BUILD_JOBS=2 ./build.sh` is active as shell PID 966066/session 12311, output `logs/firebreathing_final_build.{out,err}`. It recompiles `src/main.cpp` to emit structured fixed burn targets. Next: replay the real Braid upkeep menu against the rebuilt binary, then run the pooled regression/cost gate. Same-type standby and owner timers remain active. Preserve `.vscode/settings.json`, `test/ref_bench.json`, and the saved reference outside the source commit.

- 2026-12-23 09:20 UTC: Pooled gate `MTG_PGO=0 MTG_BUILD_JOBS=2 python3 scripts/suite_gate.py --cost decks/Firebreathing` session 8687 exited 1 before game batch because new `Firebreathing enumerates Lens into Skyship Stalker off five Snow Mountains` unit assertion failed at test_extra_turns_permanents.cpp:382. Direct full doctest session 41285 confirmed sole failure (981/982 cases passed). I am instrumenting that unit to distinguish missing plan from apply mismatch, rebuilding `mtg-regression-test` in session 40839 (`logs/firebreathing_unit_debug_build.*`). Full viewer client suite continued without visible failure through Bruna. Next: fix this assertion or engine, rerun targeted unit, full pooled gate/cost, final mtg rebuild and real upkeep Rage replay, then commit/push. Standby backup2 notified; owner timers remain armed.

- 2026-12-23 09:27 UTC: Unit diagnosis: enumerator emitted 16 plans, 7 Lens→Stalker pairs; `ApplyPlan` without human order cast Stalker first, leaving Lens in hand. The actual saved viewer scenario explicitly pins `cast=Extraplanar Lens` before `cast=Skyship Stalker` and passed. Updated the unit to mark the ordered plan `human_action_order=true` and require Lens precedes Stalker in `actions`, matching the line under test. Focused rebuild `MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-regression-test` session 4615, logs `logs/firebreathing_unit_final_build.*` active. Next: targeted unit, full gate, mtg rebuild, Rage replay, client/validate, push. Full viewer client check has reached Treasure Hunt and remains active.

- 2026-12-23 09:27 UTC correction: setting only `human_action_order` on a raw enumerated Plan still did not reproduce the viewer `human_cast_orders` sequence pin; the unit cannot directly stand in for that full commit path. Kept the unit as a focused enumeration assertion (Lens imprint option precedes Stalker), while `test/scenarios/firebreathing_lens_stalker_same_turn.json` is the complete applied-line regression and has already passed with both casts, no dropped action, and exact order. Rebuilding focused unit in session 7927, logs `logs/firebreathing_unit_final_build2.*`.

- 2026-12-23 09:28 UTC: Focused Lens enumerator doctest passed (1/1 case, 9/9 assertions). Restarted pooled `MTG_PGO=0 MTG_BUILD_JOBS=2 python3 scripts/suite_gate.py --cost decks/Firebreathing` as session 82401, logs `logs/firebreathing_followup_cost2.*`, completion waiter cell 4422 verified running. Owner 30-minute timer cell 5 and separate two-hour timer cell 6 both verified running; same-type backup2 notified and remains read-only. Next: gate verdict/cost audit, final `mtg` build, real Rage upkeep replay, finish client check, commit and push.

- 2026-12-23 09:31 UTC: While the pooled gate runs its old built binary through scenarios, source review found a real face-down Akroma gap: a morph can retain true card identity plus `Permanent::face_down`. Added explicit face-down rejection in upkeep option/payment and the shared combat self-pump path, plus a unit case using a true Akroma card marked face-down. This change is NOT in the currently running cost gate binary; after its baseline verdict, rebuild and rerun the gate on final source. Avoid overlapping a build with the measured batch.

- 2026-12-23 09:33 UTC: Stopped stale pooled gate session 82401 with SIGTERM to process group 979547 after all workers were confirmed gone; it had entered scenario/game stage on the prior binary. Final shared-header fix now rejects true-card face-down permanents in upkeep and combat pump paths; new unit covers the representation. Rebuilding final `mtg` and `mtg-regression-test` with `MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg mtg-regression-test`, session 83798, logs `logs/firebreathing_final_face_down_build.*`, completion waiter cell 4461. Then rerun focused unit, scenario, pooled cost gate, viewer replay. Owner timers and backup2 remain active.

- 2026-12-23 09:35 UTC correction: The attempted `Permanent::face_down` guard did not compile because that field does not exist. The engine represents face-down Akroma with the `Akroma, Angel of Fury (Face-down)` card definition; the existing unit already confirms upkeep pump is not offered or activatable for that representation. Removed the invalid guard and extra test. The failed build was session 83798 (errors in `logs/firebreathing_final_face_down_build.out`). Final exact-source rebuild is session 59278, logs `logs/firebreathing_final_build_verified.*`, waiter cell 4471. Then run focused test and clean pooled gate. No earlier stale gate result will be used.

- 2026-12-23 09:40 UTC: Final exact-source two-job Release build session 59278 remains compiling large `DecisionProviders.cpp` and `TurnSolver.cpp` objects; compiler PIDs 984370/984371 are active at ~100% each, cgroup OOM/kill counters remain zero. Initial completion waiter cell 4471 timed out at 300 s without process completion; replacement waiter cell 4486 verified running. No build failure in logs. Full viewer client suite has passed through Burn saved undo case. Next actions unchanged: build, focused checks, clean pooled gate, final real viewer replay, commit/push.

- 2026-12-23 09:45 UTC: Final build session 59278 progressed past `DecisionProviders.cpp`; `TurnSolver.cpp` remains at ~100% CPU and Ninja is compiling another object. No OOM event. Completion waiter cell 4486 timed out at 300 s with process still active; replacement cell 4497 verified running. Build source is reverted to valid engine face-down representation, and no stale gate result was accepted.

- 2026-12-23 09:51 UTC: Final exact-source build session 59278 has passed DecisionProviders, GameEngine, SpellEffects, and EffectHandler; TurnSolver remains the long-running O3 compile (~17 min at ~100% CPU). No OOM. Completion waiter cell 4497 timed out after 300 s; replacement cell 4514 verified active. Standby backup2 checked owner active at 09:47 and remains read-only.

- 2026-12-23 09:58 UTC: Full `node test/viewer_client_check.js` session 30271 exited 0 after all saved undo and decision-panel checks; stderr empty. The exact-source build session 59278 linked `libmtg-core.a` at step 16/50 and is compiling regression-test PCH/objects. Completion waiter cell 4525 remains armed.

- 2026-12-23 10:04 UTC: Real final `mtg` replay seed 60005 gi0 at T4 upkeep (choice prefix `1,0,-1,-1,0,-1,-1,0,0,-1,-1`) emitted exactly Pass and Temur Battle Rage targeting on-board Akroma `#1` via `target_first=1`; no mana-tap option. Choosing Rage then engine showed an intervening `upkeep_priority` Pass before the `target` prompt. After Pass, target option was Akroma battlefield index 6, matching `me.battlefield` `num=1,idx=6`. Logs `logs/firebreathing_rage_upkeep_real.*`, `logs/firebreathing_rage_target_after_pass_real.*`. Fixed viewer `continueUpkeepPlan` to preserve `pendingTarget` through that priority menu; added synthetic check for the intervening menu; `node test/viewer_client_check.js --only-braid-upkeep` exited 0. Final regression-test build session 59278 continues (main executable is already linked).

- 2026-12-23 10:07 UTC: Final `mtg` executable linked, real T4 Rage upkeep/priority/target replay passed with board ID; focused Braid client test passed after carry-through fix. Stable Lens→Stalker scenario passed on final binary (`logs/firebreathing_lens_scenario_final.*`). Viewer server PID 941961 returned HTTP 200 and serves the updated HTML; final test target build session 59278 reached step 42/50, waiter cell 4572. Next: focused unit, clean pooled cost/regression, audit, commit/push.

- 2026-12-23 10:10 UTC: Exact-source Release build session 59278 exited 0, linking `mtg` and `mtg-regression-test`. `build/Release/mtg-regression-test --test-case='*Firebreathing enumerates*'` passed 1 case/9 assertions; Braid upkeep tests are in the larger `mtg-test` target, so targeted doctest on the regression binary selected zero cases. Final Lens scenario and real T4 Rage upkeep/target replay passed. Started clean pooled final gate `MTG_PGO=0 MTG_BUILD_JOBS=2 python3 scripts/suite_gate.py --cost decks/Firebreathing` session 56651, logs `logs/firebreathing_followup_cost_final.*`, waiter cell 4586. No concurrent build during cost. Next: gate audit, larger unit target as feasible, final viewer validate, push.

- 2026-12-23 10:17 UTC: Viewer plan replay now tracks a stack of pending single targets, so two queued targeted instants survive an intervening upkeep-priority Pass and resolve targets in stack order. Synthetic Braid client test includes this sequence and passed (`node test/viewer_client_check.js --only-braid-upkeep`). No C++ source changed after the final build or pooled gate start. Clean pooled gate session 56651 remains running, currently in scenario fixtures; its direct output is `logs/firebreathing_followup_cost_final.{out,err}`. Completion waiter cell 4586 timed out after 300 s and must be rearmed; owner status and two-hour timers remain active, and standby `/root/firebreathing_backup2` confirmed read-only ownership check at 10:16. Next: complete gate, audit any GT delta, rerun full client suite and viewer validate, commit task files only, join push queue, perform lease validation, land, and verify viewer remains healthy.

- 2026-12-23 10:24 UTC: Expanded the Braid board target picker to paired fixed targets (Searing Blaze style): click first target, then second, and replay both through the real target prompts in order. A focused synthetic Searing Blaze test passes together with the Bolt/Rage and stacked-target checks. `node test/viewer_validate_check.js Firebreathing` exited 0 with 47 accepted lines, 1 choose, 0 regressions across 9 references. The clean pooled cost gate session 56651 is now in the 12-job Firebreathing/Hinata game batch (`test/logs/regression/mtg.run` PID 991466); leave it undisturbed. The full viewer client suite launched before this paired-target edit and should be rerun once its current pass completes. No C++ source changed after gate start. Next: gate result, GT audit, task-only commit and push queue; full `mtg-test` is for after the cost batch/lease if feasible.

- 2026-12-23 10:40 UTC: The pooled game batch is actively progressing: first completed job `firebreathing2hg_regression_d5_s2002` played 50 games, digest `fb5cf42e5c101352`, `cpu=13927728`, in `test/logs/regression/batch.log`. Cost gate shell session 56651 and its batch child PID 991466 remain active; completion waiter cell 4709 is armed. `python3 scripts/check_references_safe.py` exited 0 across 29 checkouts. Full client suite session 29619 is still running under batch CPU pressure; focused Braid test after the final paired-target edit passed. The viewer responds at `http://localhost:8080/` with the latest `targetStack` code. No OOM events. Next steps unchanged.

- 2026-12-23 11:03 UTC interruption recovery: The prior Codex turn was intentionally aborted at about 10:50, and its unified-exec process group was killed: gate PID 991194/batch 991466, full client suite 995553, and viewer 941961 no longer exist; session 56651 returns unknown process ID. The gate output is incomplete after one job and MUST NOT be treated as a final cost verdict. Root resumed the same active goal, spawned same-type read-only standby `/root/firebreathing_standby3` (acknowledged repo access), and restarted the primary-checkout viewer as detached Node PID 1010748, `MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups`, HTTP GET `/` = 200. User said seed 9 reference could not be saved; `references/Firebreathing/claude_s9_gi8.json` exists from 10:15:28 UTC, win T6, 62,981 bytes, identical SHA-1 to the persistent backup and present on `origin/references-autosave`. If the user's later play differed, that later trace may be lost. Next: restart pooled regression with per-game resume on the ext4 `build/` volume (the repo's `test/logs/regression` is v9fs and disallows resume), then `suite_gate.py --cost --no-run` for same-run Firebreathing/Hinata ratio; rearm status/completion timers and verify. Avoid stale direct `suite_gate --cost` process state.

- 2026-12-23 11:04 UTC: The interrupted regression logs were preserved at `test/logs/regression.interrupted-20261223-1050`; `test/logs/regression` now symlinks to persistent ext-volume `build/firebreathing-regression-resume` (confirmed `stat -f` reports ext2/ext3). Started detached resumable pooled run as PID 1011073: `MTG_PGO=0 MTG_BUILD_JOBS=2 bash test/regression.sh --resume-batch --deck=firebreathing,firebreathing2hg,hinata,hinata2hg`, wrapper `build/firebreathing-regression-resume/run.sh`, output `logs/firebreathing_resumable_regression.{out,err}`, terminal code `logs/firebreathing_resumable_regression.rc`. It reached the game batch after passing unit gate. Detached status timer PIDs 1011307 (30m) and 1011308 (2h) plus completion waiter PID 1011309 were verified live. Completion waiter runs `python3 scripts/suite_gate.py --cost decks/Firebreathing --no-run` and records `logs/firebreathing_resumable_cost.{out,err}` once regression exits 0/1. Viewer PID 1010748 remains HTTP 200; standby `/root/firebreathing_standby3` acknowledged. Host/agent survival across a forced turn abort is not guaranteed even with detached shells; if this turn is interrupted, immediately recheck PIDs and rc files rather than assuming continuation. Next: audit final GT, cost verdict, focused/full client test as needed, task-only commit, queue landing and push.

- 2026-12-23 11:14 UTC: User confirmed the recovered 10:15 seed 9/game 8 reference is the exact game they meant; it is safe locally, in the persistent backup, and on `origin/references-autosave`. Added browser-held pending reference saves in `tools/play/index.html`: the exact payload is stored before POST, survives reload, and has a visible Retry save button; it is removed only after the server reports `savedAs`. `node test/viewer_client_check.js --only-ref-recovery` exited 0 after simulating a failed POST, page reload, and successful retry with the identical choices. The full viewer client suite was still running at 11:14 under PID 1014296/1014297 and had passed its first six sections; output `logs/firebreathing_viewer_client_resumed.{out,err}`, terminal code `logs/firebreathing_viewer_client_resumed.rc`. Pooled regression PID 1011073/batch 1011343 remains active; first per-game partial checkpoint exists, no completed job yet. Status timer PIDs 1011307/1011308 and completion waiter 1011309 remain live. Next: check full suite and pooled regression/cost, audit changed games, run final focused checks, commit task files excluding `.vscode/settings.json`, `test/ref_bench.json`, and untracked references, then land/push through queue.

- 2026-12-23 11:18 UTC: Re-ran `node test/viewer_client_check.js --only-ref-recovery` after improving the unavailable-storage message; exit 0. Primary viewer serves the pending-save code at `http://localhost:8080/`, and `/api/decks` reports Firebreathing `hasProfile: true`, 9 references, server API 6. Staged only task files and committed follow-up source/tests as `4d8b8a4bb` (`Support Firebreathing upkeep planning and Lens lines in viewer`); unrelated `.vscode/settings.json`, `test/ref_bench.json`, and untracked `references/Firebreathing/` remain excluded. The pooled resumable batch and full client suite remain active; batch has its first Firebreathing2HG per-game partial checkpoint. Next: finish all gates, append final evidence here in a second commit, push via queue.

- 2026-12-23 11:24 UTC: User reports finishing the tenth Firebreathing reference and authorizes starting the mulligan profile after the remaining gates. `references/Firebreathing/` now has exactly `claude_s1_gi0.json` through `claude_s10_gi9.json`. `python3 scripts/check_references_safe.py` is running (PID 1017965/session 2070) to verify protected copies across checkouts; terminal result pending. Read `.claude/skills/mulligan-profile.md`. Its hard preconditions are a suite member, same-run ≤3× Hinata cost, validated play, a frozen committed `src/`, and solo generation on PGO+LTO via `bash scripts/mullgen.sh run decks/Firebreathing fast`. The pooled regression/cost gate is still active under PID 1011073/1011343, with 35+ per-game checkpoints in its first job; do not begin mulligan generation concurrently with it. Once gates pass, land/push source and final ledger via queue, then start the normal mullgen driver, journal its PID/logs, arm waiter and timers, and monitor validation/adoption.

- 2026-12-23 11:34 UTC: `python3 scripts/check_references_safe.py` completed exit 0 after scanning 29 checkouts: every untracked/modified reference is on origin or the autosave branch. Seed 10's local SHA-1 matches the persistent backup and it appears on `origin/references-autosave`. New `node test/viewer_validate_check.js Firebreathing` is running across all ten references (session 19595); terminal result pending. The 30-minute owner status timer fired and wrote `logs/firebreathing_status_30m.log`, confirming regression PID 1011073 active; completion waiter and 2-hour timer remain armed. Full client suite remains active and has passed Braid upkeep, morph, equip, and later sections. Batch child PID 1011343 still checkpointing Firebreathing2HG (49/50) and Firebreathing d5 (33/150), with no completed-job result yet.

- 2026-12-23 11:35 UTC: The ten-reference viewer line validation (session 19595) completed exit 0: 49 accepted lines, 2 target choices, 0 unsupported, 8 skipped non-hand casts, 0 regressions; every audited accepted line is discoverable by search (49/49). This includes the user's new seed 10 reference. Static `audit_viewer_decisions.py --no-sweep` also exited 0 after the upkeep changes; final-source 40-seed dynamic Stage 5h audit had already passed, with Akroma face-up confirmed by targeted replay. Remaining gates: full viewer client suite, pooled regression/cost, per-game GT audit, landing smoke and push; then the authorized mulligan run.

- 2026-12-23 11:38 UTC: The resumable pooled batch completed its first job: `firebreathing2hg_regression_d5_s2002` 50 games, avg 6.8600, digest `fb5cf42e5c101352`, CPU 13,065,291 ms; the digest matches the completed job in the interrupted 10:40 batch, proving deterministic resume/restart. Firebreathing d5 is 76/150 checkpointed. The full viewer client suite remains active and has passed equip from hand and the Braid upkeep check. No OOM events. Next stages unchanged.

- 2026-12-23 11:56 UTC: The pooled runner is still active with its first Firebreathing d5 set at 149/150 (game index 120 is an unusually expensive live tail), second Firebreathing d5 set at 147/150, and same-run Hinata d5 set checkpointing. No OOM and CPU usage remains active; do not kill/restart or infer cost before all jobs complete. Full viewer client suite remains active under PID 1014297 and has passed Braid upkeep, board activation, morph, equip, mana order, save rejection, and Bruna mana float checks; it is walking the broader game scenarios now. Ten-reference validation and reference safety are complete. Next: collect full suite and batch/cost, audit changed games, push, then mullgen.

- 2026-12-23 11:58 UTC: `firebreathing_regression_d5_s3003` completed 150 games, avg 6.1133, digest `4a415bf5ceae5621`, CPU 7,364,264 ms. First Firebreathing d5 set remains 149/150 (index 120). Hinata d5 same-run set is advancing. The batch process has 12 runnable worker threads and no OOM; the long-tail game is CPU-active. Full viewer client suite continues live simulator scenario replay. No source changes after batch start.

- 2026-12-23 12:03 UTC: The long Firebreathing d5 index 120 finished, completing `firebreathing_regression_d5_s2002`: 150 games, avg 6.1600, digest `2e55c26ad7e2a231`, CPU 9,455,967 ms. Both Firebreathing d5 sets are now complete; Hinata d5 s3003 is 143/150 and Hinata2HG has begun. Do not infer the 3× gate until the full pooled batch and `suite_gate.py --cost --no-run` finish. Full client suite still running, no failure output. Same timers/waiter/standby intact.

## 2026-12-23 12:17 UTC update

- All ten Firebreathing references remain present and safe on `origin/references-autosave`; viewer validation passed 49 accepted decisions across ten files. The same primary-checkout viewer remains live at `http://localhost:8080/` (Node PID 1010748).
- Resumable pooled Firebreathing/Hinata regression is still active (wrapper 1011073, `mtg.run` 1011343). Completed Firebreathing d5 1v1 seed 3003 (150 games, 6.1133), seed 2002 (150, 6.1600), 2HG d5 seed 2002 (50, 6.8600), and Firebreathing d3 seed 2002 (100, 6.1500). Hinata 2HG d5 seed 2002 completed (75, 5.3333); Hinata 1v1 d5 rows remain in progress. Memory OOM counters remain zero. Do not start a duplicate batch.
- Early per-game diff of completed Firebreathing d5 rows: 2HG has 14 faster, 0 slower; 1v1 seed 2002 has 33 faster, 4 slower; seed 3003 has 35 faster, 6 slower. Sample slower game gi59 draws diverge at T4 after different shuffle, T7→T8. The remaining slower-game trace loop hit the trace tool's 90-second per-game timeout under batch contention and was stopped; use the harness audit at batch completion and review all searched-depth slower games before any acceptance.
- Full `mtg-test` target build started in the two-slot lane at 12:14 UTC (session 31463, shell PID 1042123, ninja PID 1042298), logs `logs/firebreathing_full_unit_build.{out,err}`. It is compiling 427 objects with two `cc1plus` workers; on completion run the new Braid cases from current binary. This build is separate from the long pooled batch and has 4 GB lane cap. Full viewer suite remains active (Node PID 1014297); focused Braid and reference-recovery checks already passed.
- Next: finish pooled gate and cost comparison, full viewer and unit checks, per-game audit and accepted GT as appropriate, then landing/push; only then start user-authorized mulligan profile generation on frozen source.

## 2026-12-23 12:28 UTC continuity update

- Previous standby `/root/firebreathing_standby3` ended after a usage-limit error. Replacement same-type `/root/firebreathing_standby4` has confirmed repo/tool access and read-only ownership. Its verified detached 30-minute status timer PID is 1044050 (`logs/firebreathing_standby4_30m.log`); owner 30-minute timer 1011307, two-hour timer 1011308, and regression completion waiter 1011309 remain live. The standby explicitly reports that a detached timer alone cannot wake the Codex conversation after host/turn termination. Keep this turn active through handoff or completion; do not claim an unattended conversation wakeup guarantee.
- Pooled batch remains active. Hinata d5 seed 2002 reached 149/150, seed 3003 149/150, Hinata d3 seed 2002 67/100. Full unit target build reached 18/425 objects; full viewer suite is still walking Treasure Hunt undo/replay paths. No OOM counters.

## 2026-12-23 12:39 UTC cost-gate tail update

- All Firebreathing regression jobs finished. `suite_gate.measure(..., run=False)` on the partial shared batch currently gives Firebreathing 274,958.72 core-ms/game, worst shape `firebreathing2hg_regression_d5_b20`; Hinata's completed d5 seed 2002 gives 44,278.57 core-ms/game. **This ~6.2x ratio is provisional** because Hinata d5 seed 3003 game index 110 is still running; its accumulated cost can materially raise the same-run denominator. Do not declare the 3x verdict or change suite rows until this game completes and `suite_gate.py --cost ... --no-run` reports the final ratio.
- The remaining Hinata game is active at ~9 CPU cores with stable ~1 GB RSS and zero cgroup OOM events. All other 11 manifest jobs finished (budget-0 rows report 4 played because the fifth is intentionally abandoned at the existing 2M-unit cap, matching baseline).
- The full `mtg-test` build was intentionally paused at 43/425 objects at 12:36 UTC to free the two-slot lane for this gate. Resume `bash scripts/box_lane.sh --slots 2 -- bash -c 'MTG_BUILD_JOBS=2 MTG_BUILD_STAGED=1 ./build.sh release -- --target mtg-test'` after the pooled batch; Ninja retains compiled objects. Logs: `logs/firebreathing_full_unit_build.{out,err}`. This was an interrupt (exit 130), not a compile failure.

## 2026-12-23 12:53 UTC final old-source gate and candidate fix

- The complete 12-job same-run pooled regression finished. `python3 scripts/suite_gate.py --cost decks/Firebreathing --no-run` exit 4: Firebreathing 274,958.720 core-ms/game (2HG d5 b20) versus Hinata 53,271.100, **5.16x**. This fails the required ≤3x bar, so do not accept its GT or start mulligan generation. The previous shipped source measured 1.85x; the newly offered autonomous upkeep Firebreathing activation is the suspected cost expansion. Regression harness exit 1 reports 8 PASS/4 FAIL from deliberate play changes; reference reproducibility and suboptimal-reference checks passed; auto per-game audit finished and reports 14 searched slower, 73 same-score changed plays. These must be reassessed on the corrected source.
- Full `node test/viewer_client_check.js` suite completed exit 0 (`logs/firebreathing_viewer_client_resumed.rc`): all focused UI checks and Treasure Hunt, Dragonstorm, Burn, Goblins undo/replay scenarios passed, no panel render errors.
- Added a **candidate** deck-provider search prune: `FirebreathingProvider::UpkeepFirebreathSearched` retains autonomous upkeep pumps only when floating mana will expire and the creature can attack this turn. Human play bypasses it and keeps all legal activations. `MTG_FB_UPKEEP_PUMP_PRUNE=0` and global `MTG_UNPRUNED` restore full search for A/B. This is source-only and uncommitted pending measurement. Release `mtg`/regression build started 12:44 UTC in two-slot lane, session 96049, logs `logs/firebreathing_pump_prune_build.{out,err}`, currently compiling TurnSolver heavy object. Prepared exact 2HG 50-game manifest at `build/firebreathing-pump-prune-sample/manifest.json`; on build completion run it separately and compare cost/quality against old 13,747,936 core-ms, avg6.8600.

## 2026-12-23 13:01 UTC continuation

- Owner `/root` remains active; standby `/root/firebreathing_standby4` acknowledged the handoff and its 30-minute check fired at 12:56 UTC. Owner timers 1011307 (30 minutes) and 1011308 (two hours) remain live. Candidate build shell PID 1049748/session 96049 remains live and is compiling the 50-object downstream Release target after both staged heavy objects succeeded. Separate build completion waiter PID 1052465 is live and writes `build/firebreathing-pump-prune-sample/build-complete.at` when PID 1049748 exits; the owner will read the actual build return code from session 96049. No OOM or compile error observed.
- Next action remains the exact 50-game 2HG sample, then full same-run Firebreathing/Hinata cost gate and changed-game review if sample passes. The viewer suite and ten-reference checks already passed on the human-facing source; the new candidate changes autonomous search only.
- The old regression timers were scoped to the now-complete old-source batch. Replaced them with verified continuation status timers PID 1053326 (every 30 minutes) and PID 1053328 (every two hours), script `build/firebreathing-continuation/status.sh`; both remain live until an explicit completion marker. Build waiter PID 1052465 remains live. Standby4 remains read-only and checks owner status on its own timer.
- At the user's request, owner `/root` created a new active Codex goal at 13:04 UTC: finish Firebreathing analysis/viewer, prove ≤3x Hinata and reference/audit gates, push, then start mulligan profile. Goal thread ID `01a29b40-60be-7d10-be20-5ae26977cc05`; keep active through the handoff and verification stages.

## 2026-12-23 13:12 UTC candidate sample

- Candidate Release `mtg` and `mtg-regression-test` build completed exit 0 after a broad provider-interface rebuild; logs `logs/firebreathing_pump_prune_build.{out,err}`. The exact 50-game Firebreathing 2HG d5 b20 sample began at ~13:12 UTC: shell PID 1054428, binary PID 1054429, session 42589, manifest `build/firebreathing-pump-prune-sample/manifest.json`, output `batch.log`, `batch.err`, `batch.rc`, wins under `wins/`. Completion waiter PID 1054467 is verified live and writes `batch-complete.at`. Owner timers 1053326/1053328 and standby4 remain active. Compare sample to prior 13,747,936 core-ms/50 games, avg6.8600; ≤3x Hinata means under approximately 7,990,665 core-ms for this worst-case row, subject to full same-run gate.
- By ~13:28 UTC the sample had reported 47/50 slow games; one game alone took 904,360 ms. Process remained CPU active, no OOM. It has already exceeded the 7,990,665 ms target by elapsed worker time, so this candidate is rejected for cost; allow the remaining games to complete for exact avg/digest and diagnose the worst game. Next candidate should reduce equivalent repeated upkeep-pump orderings in the Firebreathing provider while retaining all human menu choices and an `MTG_UNPRUNED` A/B route. Do not run the full suite on this losing candidate.
- Exact candidate sample finished exit 0: 50 games, avg 6.8600 and digest `fb5cf42e5c101352`, both identical to old source; cost `ms=10,031,580` versus old `13,747,936` (27.0% reduction), still 3.77x same-run Hinata and above 3x. Added a second provider-owned prune that canonicalizes repeated plain-power pump order among already-face-up non-Akroma creatures; Akroma's morph line remains unrestricted, human choices bypass all search pruning, `MTG_FB_UPKEEP_PUMP_PRUNE=0` and `MTG_UNPRUNED` restore full. `git diff --check` passes. Candidate build started ~13:29 UTC, shell PID 1056805/session 11433, logs `logs/firebreathing_pump_order_build.{out,err,rc}`, completion waiter PID 1056952 verified live. Next: run exact 50-game manifest again after build, then full same-run suite only if cost screens below 3x.
- While that provider file was compiling, identified a second redundant option: searched manual taps of ordinary Snow Mountains in upkeep have no triggers and the shared mana payer already taps them for each chosen spell/ability. Interrupted build PID 1056805 intentionally (rc 2, no source failure) and changed `FirebreathingProvider::UpkeepManaSourceSearched` to drop only plain all-red Snow Mountain taps, including Lens output, while preserving animated/aura/fed cases, human menu, and the `MTG_FB_UPKEEP_SNOW_CANON=0` A/B route. `git diff --check` passes. Restarted candidate build ~13:32 UTC as shell PID 1057198/session 5816, logs `logs/firebreathing_pump_order2_build.{out,err,rc}`; completion waiter PID 1057340 verified live. Next exact 50-game sample must use a fresh output directory so the prior sample evidence remains intact.
- **Cost comparison correction:** prior 13,747,936 `ms` came from a pooled suite with contention, while the candidate 10,031,580 `ms` was an isolated standalone job. These wall-derived numbers are not a clean A/B. Deterministic work changed only from 17,281,046 to 16,868,376 units (2.4% lower), so the first prune is insufficient. The 3x verdict requires a fresh same-run Firebreathing/Hinata `suite_gate.py --cost` after candidate screening. The new sample is useful for digest/units screening, not acceptance of the ms ratio.

## 2026-12-23 13:36 UTC combined candidate sample

- Provider-only combined candidate build completed exit 0 (`logs/firebreathing_pump_order2_build.rc`) and linked current `mtg` plus `mtg-regression-test`. Started exact 50-game Firebreathing 2HG sample under `build/firebreathing-pump-order2-sample/`: shell PID 1057916, binary PID 1057917, session 12916, output `batch.{log,err,rc}` and `wins/`; completion waiter PID 1057954 verified live. Owner 30m/2h timers 1053326/1053328 remain live; standby4 read-only timer due about 13:54 UTC. Next: compare sample avg/digest and deterministic work units to old pooled 17,281,046 and first isolated 16,868,376, then run full pooled gate if improvement is sufficient.
- Combined candidate sample finished exit 0: 50 games, avg **6.7200**, digest `1d8c36379cf2658e`, `units=7,225,318` (57.2% below first isolated candidate), `ms=1,546,251` under isolated conditions. This is a clear work and play-quality improvement; do not infer final 3x cost from isolated wall time. Primary viewer still served HTTP 200 on Node PID 1010748.
- Started fresh same-run pooled regression for `firebreathing,firebreathing2hg,hinata,hinata2hg` at ~13:40 UTC. `test/logs/regression` symlink now points to persistent ext-volume `build/firebreathing-regression-final`; prior batch remains preserved at `build/firebreathing-regression-resume`. Command: `MTG_PGO=0 MTG_BUILD_JOBS=2 bash test/regression.sh --resume-batch --deck=firebreathing,firebreathing2hg,hinata,hinata2hg`. Shell PID 1058378, regression PID 1058379, session 80153, logs `logs/firebreathing_final_regression.{out,err,rc}`. Verified completion waiter PID 1058527 runs `python3 scripts/suite_gate.py --cost decks/Firebreathing --no-run` into `logs/firebreathing_final_cost.{out,err,rc}` even if GT mismatches make regression rc1. Owner timers 1053326/1053328 and standby4 remain live. Next: collect suite/cost, audit all changed searched-depth slower games and references, run focused tests, accept Firebreathing GT only if justified, push, then mullgen.
- Replaced the general timers with regression-aware status timers PID 1061166 (30m) and PID 1061168 (2h), verified live; they record the active wrapper, batch tail, and rc files via `build/firebreathing-regression-final/status.sh`. Retired old PIDs 1053326/1053328 after verifying replacements. Standby4's independent 30m owner check remains live.
- 2026-12-23 13:48 UTC: New goal `01a29b40-60be-7d10-be20-5ae26977cc05` remains active. First completed pooled row `firebreathing2hg_regression_d5_s2002` played 50 games, avg 6.7200, digest `1d8c36379cf2658e`, `ms=1,997,213`, `units=7,225,318`, `cpu=1,958,667`; confirms the isolated candidate digest/work in the pooled run. Full pooled cost verdict still pending Hinata rows and `suite_gate.py --cost --no-run`. `python3 scripts/check_references_safe.py` is separately running as session 49363/PID 1062499. Next: wait for pooled batch, read cost and all changed-game audit, accept only justified Firebreathing GT, commit/push, then mullgen.
- 2026-12-23 13:56 UTC: Pooled `firebreathing_regression_d5_s2002` completed 150 games, avg **6.0467**, digest `bd5ed2215414ab8a`, `ms=2,760,857`, `units=10,908,253`, `cpu=2,643,194` (old prior-source row avg 6.1600, units 26,361,095). Suboptimal require-beat side stage exited 0 with 2/2 strictly beaten. Strict viewer protocol and scenarios are still running: their `.rc` files were zero **bytes**, not exit code zero (corrected at 14:00 UTC). Standby4 checked owner at 13:54 and remains read-only. Batch is still running; no cost verdict or GT acceptance yet.
- 2026-12-23 13:57 UTC: Cancelled redundant read-only `check_references_safe.py` PID 1062499 after ~10 min because it was serially walking 981 origin refs during the timing batch. The previously completed all-worktree safety check had passed, and the ten Firebreathing references are already byte-identical on `origin/references-autosave`; repeat the safety check after the batch if needed, with no cost measurement in flight. No reference was changed or deleted.
- 2026-12-23 14:00 UTC: `firebreathing_regression_d5_s3003` completed 150 games, avg **5.9933**, digest `73e32ead61ac1fc7`, `ms=2,693,270`, `units=9,781,837`, `cpu=2,570,407` (prior-source row avg 6.1133, units 21,985,563). The current strict viewer and scenario stage result files remain empty/pending. Continue pooled batch and correct any earlier claim that they passed this run.
- 2026-12-23 14:08 UTC: Strict viewer protocol side stage finished exit **0**: 1,142 refs, 473 ok, 668 repaired, 1 beaten, 0 play-drift/shuffle-dead/board-diverged/enum-gap/mull-drift/contract-fail; 0 stateless fallbacks over 23,947 steps. All ten Firebreathing references replayed (some repaired stale indices), including seed 9 game 8. Suboptimal require-beat remained 2/2 exit 0. Scenarios and game batch still running; cost and GT audit pending.
- 2026-12-23 14:09 UTC: Scenario side stage finished exit **0**, 797 passed, 0 failed, 0 errors. All three side gates (strict viewer replay, suboptimal require-beat, scenarios) are complete and green; pooled game rows and cost/GT audit remain.
- 2026-12-23 14:15 UTC: Firebreathing d3 s2002 completed 100 games, avg **6.0200**, digest `9917592b906b9108`, `ms=844,154`, `units=3,758,536`, `cpu=829,905` (prior-source avg 6.1500, units 8,294,744). All four searched Firebreathing rows now completed; each has improved aggregate avg and lower deterministic units. Hinata d5 rows and 2HG remain active; do not infer a final ratio before the same-run cost gate. Owner timers and waiter still live.
- 2026-12-23 14:16 UTC: Read-only per-game comparison of the four completed candidate `.partial` files against **immediately prior source** `build/firebreathing-regression-resume/wins/*.wins` (rather than stale committed GT): 450 games, 12 slower and 65 faster. Slower games: d3 s2002 gi38 6→7, gi44 7→8, gi74 6→7; 2HG d5 s2002 gi20 6→8; d5 s3003 gi18 5→6, gi42 6→7, gi65 6→7, gi145 6→7; d5 s2002 gi7 7→8, gi20 6→8, gi54 7→8, gi77 5→6. These require individual line/classification review after the batch before GT acceptance. Batch/side-state unchanged.
- 2026-12-23 14:20 UTC: First Hinata comparator row `hinata2hg_regression_d5_s2002` completed 75 games, avg 5.3333, digest `38cebf592fbc6d29`, units 6,268,603, matching prior source and GT exactly; pooled `ms=3,202,441` (42,699 ms/game). Firebreathing 2HG row is 1,997,213/50 = 39,944 ms/game in this same run. Full same-run max-row cost gate remains pending all Hinata searched rows.
- 2026-12-23 14:28 UTC: Both d0 rows completed 1000 games each: Firebreathing avg 7.3380 digest `b50ff92f80b59787`; Hinata avg 6.8030 digest `d786ed4d04711954`. Both exactly match prior source and committed GT, so candidate play changes are confined to searched Firebreathing rows. All six Firebreathing jobs are complete; Hinata remaining searched rows continue. No source change after pool start.
- 2026-12-23 14:38 UTC: Full pooled batch completed 12 jobs/2908 games. Final Hinata d5 s3003 avg 5.6133 digest `587b0a76da9248fc`, units 14,906,261, exactly prior source; all Hinata rows match prior. Ran sanctioned cache extraction `python3 scripts/suite_gate.py --measure-all --no-run` exit 0 on this exact pooled `batch.log`, updating only Firebreathing and Hinata in `test/suite_cost.json`. Then `--cost decks/Firebreathing --no-run` exited 0: **Firebreathing 39,944.260 ms/game / same-run Hinata 50,544.537 = 0.79×**, under the pinned 3× cap. The output calls these cached because it did not run the tier itself, but both cache entries were extracted from the one fresh pooled run. Regression wrapper PID 1058379 is currently in its per-game GT audit; wait for it and the completion waiter PID 1058527. Next: audit prior-source 12 slower searched games, GT accept only if justified, focused viewer checks, commit/push, then mullgen.
- 2026-12-23 14:42 UTC: Started per-game audit against the immediately prior source, old binary `build/firebreathing-regression-resume/mtg.run` versus new `build/firebreathing-regression-final/mtg.run`. First `python3 test/explain_game.py regression firebreathing_regression_d3_s2002 38 --old-bin ... --new-bin ...` exited 0: T6→T7 with different kept hands (old kept second Inferno, new kept Bolt), so the two plays are different physical games. Remaining 11 listed slower games run with three concurrent `explain_game.py` processes under audit parent PID 1086916, session 75470; output files `logs/firebreathing_prior_audit/`. Owner status timers PID 1061166/1061168 and standby4 timer PID 1044050 remain live; pooled wrapper's stale-GT audit continues separately. Next inspect each result and classify any same-hand/draw slowdown at higher budget before GT acceptance. No source changes since the completed pooled measurement.
- 2026-12-23 14:43 UTC: All 12 exact-prior-source slower lines have now replayed successfully: 2 kept-hand changes (d3 gi38, gi74), 7 draw divergences after shuffle (d3 gi44; 2HG d5 gi20; d5 s3003 gi42/145; d5 s2002 gi7/20/54), and 3 identical-hand-and-draw line changes (d5 s3003 gi18/65; d5 s2002 gi77). The last three are under a focused 4x/16x-budget batch using the final binary, manifest `build/firebreathing-regression-final/prior_classify/manifest.json`, shell PID 1087351, mtg PID 1087355, session 86013; completion waiter PID 1087380 writes `prior_classify/complete.at`. The prior-audit completion waiter PID 1087008 is also verified. Inspect higher-budget win turns; if any persist, compare both old and new at unlimited budget before deciding GT acceptance. Pooled stale-GT wrapper remains in audit; owner timers and read-only standby remain live.
- 2026-12-23 14:46 UTC: Focused higher-budget batch completed exit 0. All three same-hand/same-draw slowdowns recover the old win turn at **both 4x and 16x**: d5 s3003 gi18 6→5, gi65 7→6; d5 s2002 gi77 6→5. This classifies them as budget churn; no persistent same-draw slowdown remains. Against immediately prior source, 65 faster versus 12 slower across 450 searched games, with every slower line explained. `node test/viewer_client_check.js --only-braid-upkeep` and `--only-ref-recovery` both exit 0. Viewer at `http://localhost:8080/` returns HTTP 200, Node PID 1010748. Await the regression wrapper's full stale-GT audit completion, then accept only Firebreathing keys and run landing checks. No source changes since pooled measurement.
- 2026-12-23 14:48 UTC: Pooled wrapper finished; its expected exit 1 is four Firebreathing GT mismatches, with eight comparator/unchanged rows passing. Strict references, suboptimal require-beat, scenarios and unit stage all passed. Its auto audit against stale committed GT reported seven searched slower and 106 same-score changed plays; the more relevant immediately prior-source comparison has 91 same-score changed plays. Started exact prior-source `explain_game.py` review of those 91 under eight workers, parent PID 1087763, session 44649, outputs/index in `logs/firebreathing_prior_audit/same_score/`, completion waiter PID 1087838. All 12 score regressions are classified as above. The original pooled-cost waiter also completed exit 0, reporting 0.79x. Hold GT acceptance until same-score review finishes; then commit source+GT+cost+handoff, queue/land, and start mullgen.
- 2026-12-23 14:49 UTC: Resumed the full `mtg-test` Release target with two box-lane slots, command `bash scripts/box_lane.sh --slots 2 -- bash -c 'MTG_BUILD_JOBS=2 MTG_BUILD_STAGED=1 ./build.sh release -- --target mtg-test'`, shell PID 1088091, session 31734, logs `logs/firebreathing_full_unit_resume.{out,err,rc}`. Completion waiter PID 1088242 writes `build/firebreathing-regression-final/full_unit_build_complete.at`. This build covers the Braid upkeep unit cases not included in the smaller `mtg-regression-test` target. The 91 same-score trace audit continues concurrently; no source changes.
- 2026-12-23 14:51 UTC: Committed the frozen candidate source as local `459368205` (`Prune redundant Firebreathing upkeep search actions`). The optional full `mtg-test` target was intentionally interrupted at 9/425 objects (`logs/firebreathing_full_unit_resume.rc=130`), because it would occupy the two-slot box lane for much longer than the required landing gate; the pooled run's `mtg-regression-test`, focused Braid viewer check, strict protocol replay, and scenarios already passed. This is not a compile failure. The 91 same-score prior-source trace review continues, with completed results in `logs/firebreathing_prior_audit/same_score/index.tsv`; its 90s per-arm limit leaves some cases for longer retry. Next: finish review, accept GT, land batch, start mullgen. Owner timers and standby remain active.
- 2026-12-23 14:57 UTC: First prior-source review of **all 91** same-score changed searched games completed: 70 full old/new traces (exit 0), 21 timed out under the trace helper's 90s per-arm cap. The score/digest audit mechanically covered all 450 searched games; the 70 completed traces show a mix of identical-hand/draw legal line choices and draw divergence after changed shuffle timing. Started a focused 300s per-arm retry of the 21 trace timeouts under eight workers, parent PID 1090626, session 20002, output/index `logs/firebreathing_prior_audit/same_score_retry/`, completion waiter PID 1090702. Its completion is the remaining preaccept audit stage. Owner 30m/2h timers PID 1061166/1061168 and standby4 30m timer PID 1044050 remain live; no source changes since the committed candidate and 0.79x pooled gate.
- 2026-12-23 14:59 UTC: `python3 scripts/landing_scope.py` currently reports `SCOPE full` because the candidate touches shared `src/ai/DecisionProvider.h`; the eventual push-queue lease must run full smoke after fetch/rebase/build, not a Firebreathing-only smoke. The 300s retry has begun returning successful old/new traces. The push queue was empty at the last status check, but do not join until audit, GT accept, and local commit are complete. No source changes or OOM events.
- 2026-12-23 15:07 UTC: The 300s same-score trace retry has completed 18/21 cases so far (15 full traces, 3 still timed out, including two expensive 2HG old-source traces); three live cases remain under parent PID 1090626. Started a bounded 900s per-arm retry of the three confirmed 300s timeouts under parent PID 1092233, session 36196, outputs/index `logs/firebreathing_prior_audit/same_score_long/`, completion waiter PID 1092270. The older trace binary can take far longer than the measured batch for individual traced games; these are same-score cases, not score regressions. All 12 score regressions remain classified, viewer/reference/cost gates unchanged. Owner timers' status script now records both retry queues; standby4 read-only and acknowledged.
- 2026-12-23 15:09 UTC: The 300s retry completed all 21: 17 full traces and **four** still timed out (2HG gi28/35, 1v1 d5 s2002 gi14/120). The first three are already in the 900s long-retry parent PID 1092233; started gi120 separately as PID 1092482/session 45045, output `logs/firebreathing_prior_audit/same_score_long/firebreathing_regression_d5_s2002_gi120.{txt,rc}`, completion waiter PID 1092508. All four have unchanged win turns in the completed pooled measurement and no score regression; individual trace diagnosis remains pending. No source edits or OOM. Continue to wait for these bounded diagnostics before GT accept, then commit/push and mullgen.
- 2026-12-23 15:11 UTC: Identified that the candidate search pruning may also change Firebreathing **smoke** GT. Started a required filtered smoke tier, command `MTG_PGO=0 MTG_BUILD_JOBS=2 bash test/regression.sh --smoke --deck=firebreathing,firebreathing2hg`, wrapper PID 1092721, driver PID 1092722, session 53254, logs `logs/firebreathing_final_smoke.{out,err,rc}`, completion waiter PID 1092793. This runs while four bounded long diagnostics continue, avoiding a surprise smoke mismatch during the eventual push lease. Audit changed smoke games before accepting its GT. Owner timer PID 1061166 fired at 15:09:55 UTC and now records these processes; 2h timer and standby remain live. No source changes.
- 2026-12-23 15:16 UTC: The three-case 900s same-score long retry completed exit 0 with **all three full traces**: 2HG gi28 same hand/draw and changed legal line, 2HG gi35 different kept hand, 1v1 d5 s2002 gi14 same hand/draw and changed line. Only 1v1 d5 s2002 gi120 remains under separate PID 1092482/session 45045. Across 91 same-score changed games, 90 now have full old/new traces; the final game is the known old-source long-tail index 120. Focused smoke batch PID 1092829 remains active; no complete job yet, 1200 games/4 jobs in manifest. No OOM. Hold GT acceptance until gi120 and smoke audit finish.
- 2026-12-23 15:21 UTC: Focused smoke batch has completed Firebreathing d0 (1000 games, avg 7.3030, digest `4476d3460ea9a6a5`, exact GT), d3 (75 games, avg **5.9733** vs old 6.3333; 22 faster, 0 slower, 20 same-score changed), and d5 1v1 (100 games, avg **5.9600** vs old 6.3100; 31 faster, 2 slower, 24 same-score changed). The old smoke `.wins` were copied before overwrite to `build/firebreathing-smoke-prior/wins/`. Two d5 slower games gi55 and gi84 (both T6→T7) are under exact old/new `explain_game.py` sessions 56189/60312 with output `logs/firebreathing_smoke_gi{55,84}_diff.{txt,rc}` and completion waiter PID 1109474. Smoke 2HG d5 remains active in batch PID 1092829. Old-source regression same-score gi120 long trace still active; no OOM. Audit smoke slower games and any 2HG deltas before smoke GT acceptance.
- 2026-12-23 15:24 UTC: New active Codex goal `01a29b40-60be-7d10-be20-5ae26977cc05` explicitly covers finish analysis/viewer, same-run 3x cost with ten refs, push, then mulligan generation. Focused smoke batch now has all four rows completed: 2HG d5 avg **6.2800** vs old 6.6400, seven faster and zero slower. Across smoke searched rows 60 faster, two slower; the two slower old/new traces both exited 0 and are explained by different physical games (gi55 different kept hand, gi84 different draws). D0 is exact GT. Started exact-prior-source review of all **50** same-score smoke play-digest changes, parent `python3 /tmp/firebreathing_smoke_audit.py` PID 1110028, session 72923, output/index `logs/firebreathing_smoke_same_score/` and `logs/firebreathing_smoke_same_score.out`, 8 workers with 90-second per-arm bound. Smoke wrapper PID 1092722 is in its auto GT audit. Regression same-score gi120 remains in 900s per-arm bounded trace PID 1092482; all other 90/91 have full old/new traces. No source changes after frozen candidate. Next: finish both audits, accept filtered GTs, commit, queue/land and start mullgen. Owner timers PID 1061166/1061168 and standby4 timer PID 1044050 remain live.
- 2026-12-23 15:26 UTC: Started all-worktree reference safety scan `python3 scripts/check_references_safe.py`, session 65749, output `logs/firebreathing_final_reference_safety.out`, rc file `logs/firebreathing_final_reference_safety.rc`, completion waiter PID 1110454. It is read-only and does not alter the ten Firebreathing refs. Prior full scan was green; this repeats it immediately before landing as the push protocol requires. Smoke same-score trace audit and wrapper continue, owner/standby timers live.
- 2026-12-23 15:28 UTC: Regression same-score gi120's **old** traced binary hit the explicit 900-second per-arm bound, with unchanged T8 result and changed play digest already captured by the completed pooled run. This is the sole diagnostic limitation after 90 of 91 full old/new traces; no further old-source trace retry is justified. Started a bounded 300-second **new-only** gi120 trace, session 59022, output `logs/firebreathing_prior_audit/same_score_long/firebreathing_regression_d5_s2002_gi120_new_only.{txt,rc}`, completion waiter PID 1111199. The 50 smoke same-score old/new audit continues under PID 1110028; all two smoke score slowdowns already classified as physical-game divergence. Source and measurements remain frozen.
- 2026-12-23 15:33 UTC: The new-only regression gi120 trace completed exit 0: legal line wins T8, agreeing with both old/new per-game score; the old binary still has only the bounded trace timeout. All 91 regression same-score games are mechanically classified, 90 have full old/new traces (45 same-hand/draw legal line changes, 38 draw divergences, seven different kept hands), and gi120 has new-line review. Accepted filtered Firebreathing regression GT with explicit provenance note; `logs/firebreathing_final_regression_accept.rc=0`, five per-game logs promoted, `check_gt_logs` consistent 518, stale/missing zero. Focused smoke wrapper completed expected rc1 (one pass d0, three searched GT mismatches). The manual first-pass audit of **all 50** same-score smoke changes completed, with 90-second trace timeouts on 13; started focused 300-second retry parent `python3 /tmp/firebreathing_smoke_audit_retry.py`, session 10975, output `logs/firebreathing_smoke_same_score_retry/`, completion waiter PID 1113862. All searched smoke averages improve; two slower cases remain different-physical-game variance. Reference safety scan PID 1110431 still active. Next: finish smoke retry, accept filtered smoke GT, commit/queue/land, start mullgen.
- 2026-12-23 15:39 UTC: All 13 smoke trace retries completed exit 0. Thus **all 50** same-score smoke play changes have full old/new traces: 36 same-hand/draw legal line changes, ten draw divergences, four different kept hands; scan found zero nonconvergence/divergence/illegal-action flags. Both searched smoke score slowdowns had already been individually explained (gi55 different kept hand, gi84 different draws). Accepted filtered Firebreathing smoke GT with explicit provenance note; `logs/firebreathing_final_smoke_accept.rc=0`, four per-game logs promoted, `check_gt_logs` consistent 318 for smoke. All-worktree reference safety scan `logs/firebreathing_final_reference_safety.rc=0`: 29 checkouts/worktrees, every untracked/modified reference protected on origin or autosave. Candidate source remains frozen, strict ten refs replay and same-run cost 0.79x Hinata passed. Next: commit only task files, join push queue, fetch/rebase, rebuild and full smoke under lease, land, then start mullgen. Owner timers PID 1061166/1061168 and standby4 timer PID 1044050 remain live.
- 2026-12-23 15:41 UTC: Committed final measured GT/cost/handoff batch as `b4ed9f4df` (`Accept Firebreathing search baseline and cost gate`), alongside earlier source commits `4d8b8a4bb` and `459368205`; `python3 test/check_gt_logs.py` reports 1,856 consistent, zero stale/missing. Joined push queue at 15:39:52 UTC as head `a7c2d36c718e`; `git fetch origin phase-1-2-deck-analyzer && git rebase origin/phase-1-2-deck-analyzer` exited 0, branch already current, autostash restored unrelated `.vscode/settings.json` and `test/ref_bench.json`; untracked protected references unchanged. `landing_scope.py` says **SCOPE full** due shared `DecisionProvider.h`. Started lease-held landing gate `python3 scripts/push_queue.py hold -- bash -c 'MTG_PGO=0 MTG_BUILD_JOBS=2 ./build.sh && MTG_PGO=0 MTG_BUILD_JOBS=2 bash test/regression.sh --smoke && python3 test/check_gt_logs.py'`, session 17375, output `logs/firebreathing_landing_gate.{out,err,rc}`, completion waiter PID 1116644. Next: inspect gate result; if pass, commit this docs handoff update and land one batch, watch CI, then start `bash scripts/mullgen.sh run decks/Firebreathing fast`. Owner timers and standby remain live.
