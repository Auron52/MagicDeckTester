# payer-rank handoff (2026-12-28)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/payer-rank`, branch `wip/payer-rank-20261227`. Report:
`logs/payer-rank/report.md`. Scratch: `/workspaces/MagicDeckTester/build/scratch/payer-rank/`.

## Done

* Before the rebase: 01d5dd1f8 (fix 1, MTG_PAY_REFINE_ATWILL face-untapper refine; fix 2, MTG_ORACLE_DOM_REVEAL_FLOAT;
  MTG_PAYRANK_TRACE), 5509ac375 (reveal rule rejects hidden-tap candidates), 705eba025 (report).
* **Rebased onto origin/phase-1-2-deck-analyzer (ced176e98, which includes batch 9's 4df8cc9d7).** The batch 9 commits
  dropped as already applied. There was one conflict in ManaOracle.cpp EngineApply: upstream added an `ApplyScope`
  struct, and my APPLY trace print now sits after `s_tdbg`. Rebased hashes: 07a015bb9, 5f8124341, 4ffbb1055.
* Parent decisions (coordinator, 2026-12-28): fix 1 ADOPTED (parent lands it and accepts GT under its lease), fix 2
  ADOPTED.
* Measurements (pre-rebase binary): see report section 4. Screen 51x40: 0 faster, 0 slower. Jumbo / Green Stompy x 300:
  0 / 0, units +0.33% / +0.24%. Census DOMINATED-LAND 6,268 -> 4,962, no new class.

## Identity check (rebased build, DONE)

Jumbo + Green Stompy x 20, box_lane 2 slots, fix 1 off vs on: digests IDENTICAL (jumbo 7897ac551b52e4d7, green_stompy
69f2beb8924c105e). Units: jumbo 116,801 -> 118,098 (+1.1%), green_stompy 458,716 -> 461,455 (+0.6%). Force-pushed.

## Running at handoff (now finished)

* `id/chain.sh` (PID 2258014): waits for the rebased build (`build4.log` DONE), copies it to `mtg.rb`, then runs the
  fix 1 on/off identity check through box_lane (2 slots): Jumbo + Green Stompy x 20, `id/off.out` vs `id/on.out`, DONE
  marker `id/DONE`. Expected: identical outcomes, and the on arm's units a little higher on both decks (as at 300). Then
  run `git push --force-with-lease origin wip/payer-rank-20261227`. If the identity check came in before I stopped, I
  already pushed; check `git log origin/wip/payer-rank-20261227`.

## Remaining, in order

1. If not yet done: read `id/*.out`, then force-push (above).
2. **Unpredictable Cyclone's ~931 DOMINATED-LAND lines (light census, `logs/mana_oracle/pr-new-light/flags.jsonl`)
   are 79 distinct plans.** One decision accounts for 358 lines: seed 7310040 gi39 T4
   `{no land + cast:Ponder + dig:Curator of Mysteries}`. Three more account for about 120 (seed 7310004 T5 Ponder(+Ponder)
   + dig:Curator, with Cascade Bluffs). About 94% of the lines are `dig:` plans with engine end float `{U}`, and the
   candidate keeps an Island or Steam Vents up, which can re-make the `{U}`. So the reveal rule admits them.
   * Traced (`t6/err`, MTG_MANA_ORACLE=2 MTG_PAYRANK_TRACE=1 on `mtg.fix3`): the engine's line for that plan pays Ponder
     with Island#20, draws, then its continuation plays Cascade Bluffs from hand and pays Seething Song with
     Island#19 + Steam Vents + Bluffs. The engine's end board also has a fetched Myriad Landscape and a library 10 cards
     LARGER (Cyclone's reveal-to-bottom). The flagged difference therefore lies in the CONTINUATION after Ponder's draw
     and Cyclone's reveals (land drop, which lands feed which filter), not in the declared payment.
   * Working hypothesis, NOT confirmed: an oracle false positive of a second NC shape. A payment made BEFORE a mid-line
     reveal is judged by needs that only the revealed cards create. Example from seed 7310007 gi6 T4
     `{land=Myriad Landscape + dig:Unpredictable Cyclone}`: the engine pays the cycle `{2}` with Island + Island, keeping
     {Steam Vents, Bluffs}, which can make RR. The oracle pays it with Bluffs:C + Island, keeping {Island, Steam Vents},
     which can make U and keep a coloured land. Neither dominates before the reveal. Ponder (revealed) decides it.
   * Fix design if confirmed (oracle-side): when the line drew or revealed, the candidate must dominate at the first
     reveal point, or differ from the engine only in payments after the last reveal. Both need the payment index of the
     first draw or reveal in the engine apply and in the oracle realisation (a tape like RouteTape).
   * Check before building it: whether the remaining lines are instead a real over-tap in a continuation payment, e.g.
     a Bluffs filter fed when a plain land would pay. Use the `[payrank]` lines of the matching APPLY in `t6/err` and
     compare them, payment by payment, with the oracle's `pay1..payN` in the flag detail.
   * If it is a payer defect, fix it and measure like fix 1: screen `ab/scr.json` plus Cyclone x 300, units via
     `ab/cmp.py <tag>`, `ab/ab.sh` with BASE_ENV / NEW_ENV, under flock.
3. Leave the line-level ranking items as written-up open items (parent ruling): sac victims of later casts, and scaled
   producers across casts.

## USER rulings carried (verbatim)

* NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our
  actual future first." "Even if we are looking at possible futures ahead to do so."
* "The mana system NEVER adds branches" (the search informs the payer only through demands).
* Context rule: hand off past ~250K; end 250-350K; never above 400K.
* Box: one big run at a time under `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock`; small jobs
  via `scripts/box_lane.sh --slots 2`; MTG_PGO=0; never `./build.sh pgo`; no timeouts; kill by PID only; never touch
  references/; subagents never push phase-1-2-deck-analyzer (push the wip branch only).
