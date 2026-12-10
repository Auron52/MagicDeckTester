# Handoff: Donate analysis, Claude -> Codex (2026-12-10)

The USER asked to move the Donate analysis to Codex at a clean stopping point. This page is the entry point; the two
detailed handoffs it names are the working state. Nothing here is pushed to the shared branch.

## Where things are

| Stream | Worktree | Branch (local; backup on origin) | Detailed handoff |
|---|---|---|---|
| Search performance (3x-Hinata cost gate) | `.claude/worktrees/donate` | `donate-analysis` (`wip/donate-analysis-2026-12-10`) | `logs/donate/perf-handoff.md` (tracked) |
| Keep buckets, control prune, fetch, Illusions upkeep | `.claude/worktrees/donate-buckets` | `donate-buckets` (`wip/donate-buckets-2026-12-10`) | `logs/donate/buckets-handoff3.md` (tracked) |

- Analysis ledger: `docs/design/analysis-Donate.md` (this worktree). PERF parts 1-6 hold every measurement.
- Bucket spec with the USER rulings verbatim: `docs/design/donate-keep-buckets.md` (donate-buckets worktree).
- Control/exchange design: `docs/design/donate-control-exchange.md`.
- `donate-buckets` is rebased on `donate-analysis` 6f743de55. `donate-analysis` has since gained 270a0344b
  (WIP fold fix), so rebase `donate-buckets` again before any joint measurement (rebase, never merge; check by
  diffing the patch diffs).
- CMC Burn (the other half of the original request) is DONE: landed f55db197d, Windows CI green.

## Running at handoff

- **rc1** (buckets stream; 10x-budget recovery and known-top-blind games; 2 threads): PID 3876962, binary
  `mtg.ab2`, ~57/127 at 10:13 UTC, ETA ~11:30 UTC. Scratch
  `/workspaces/MagicDeckTester2/build/wt/donate-buckets/scratch/claude-donate-buckets/rc1/`; DONE marker there.
  Nobody is waiting on it: collect it from the DONE marker.
- Nothing else. The perf stream's pooled x2 batch was stopped on purpose so it reruns on the fixed binary.

## Resource rule

USER 2026-12-09: *"the intention is to use 12 cores for landing CMC burn and 6 for the analysis."* Donate work has run
at <= 6 threads in total (perf 4 + buckets 2). Build with `MTG_BUILD_JOBS=N ./build.sh release`; `./build.sh -- -jN`
does NOT cap the build.

USER 2026-12-10, answering whether Donate may now use the whole box: *"I would keep the cores as-is for codex, though we
can use 12 when landing something that would hold up the queue."* So Donate analysis work stays at <= 6 threads. A
push-queue landing (validation under the lease, which holds other sessions up) may use 12.

## Remaining work, in order

0. **NEW USER direction (2026-12-10): main 2 only.** The USER, answering the `MTG_DONATE_M2_ON_DAMAGE` question:

   > I'm actually thinking that we might want to always use only Main 2. Main 1 is not needed in the deck as the only
   > creature Abyssal Persecutor cannot get haste or pumped. However, we might need to kill or Donate it in the second
   > main and that is probably why it did worse.

   - **What to build:** a DonateProvider restriction under a new flag (e.g. `MTG_DONATE_M2_ONLY`). On our turns,
     main 1 offers only the idle pass. "Do nothing" is always available, so it stays offered (CLAUDE.md). Every spell
     and land is searched in main 2, every turn. Main 2 must stay searched whether or not combat damage was dealt.
   - **Why `MTG_DONATE_M2_ON_DAMAGE` did worse:** it skipped main 2 when no damage was dealt, and that is where a
     Persecutor kill or Donate can be needed. Confirm the mechanism on its 8 worse games and say so.
   - **Soundness argument to check:** in a goldfish game nothing cast in main 1 changes combat. Persecutor cannot
     gain haste or power, the opponent never blocks, and killing or donating our own Persecutor before damage is
     dominated. So main 1 should be equivalent to main 2 and the restriction is close to an identity fold. Look for an
     exception in the deck: a card whose main-1 cast changes combat or the upkeep/draw that follows. If there is
     none, report it as near-sound.
   - **Measurement:**
     1. Run a held-out A/B at d3 and d5: avg win turn, units, wall.
     2. Classify each slower game (bigger budget + known-top blind).
     3. Report to the USER. Main-1-vs-main-2 is a USER-owned decision. The USER has given the direction; the
        measurement informs it.
   - **Why it is high priority:** the main-2 lists nested inside main-1 rollouts are ~90% of Donate's search cost
     (PERF part 4). Do this before more fold work, and re-check whether the `MTG_XTURN_M2_FOLD` work still matters
     afterwards.
   - **Ownership:** the perf stream owns it (`donate-analysis`). Remeasure Donate vs Hinata with it on.

1. **Perf stream** (`perf-handoff.md`):
   1. Validate 270a0344b (unit tests, scenarios).
   2. Run the 6-game identity verify.
   3. Run callgrind on the two games in PERF part 6.
   4. Rerun the pooled x2 batch, `build/scratch/claude-donate/x2/all.json`: fold off/on, plus Hinata at the tier
      shapes. This gives the Donate/Hinata worst-shape ratio.
   5. Then either finalize the `MTG_XTURN_M2_FOLD` fold or delete it. Delete it if callgrind shows no saving:
      the 3f381cb9b version measured +1.1% to +2.1% instructions.
2. **Buckets stream** (`buckets-handoff3.md`):
   1. Build and test 42ecbdf1c (unbuilt and untested).
   2. Adopt the control-spell prune default ON. It meets the USER bar: its only slower game is now faster than base,
      at ~0.7x units.
   3. Root-cause the keep-bucket regressions (train g0 at ~6 s per run, held-out gi18). The prime suspect is the
      Ponder keep test, which almost never shuffles. Amending a bucket rule must be reported to the USER, since the
      buckets are the USER's heuristic.
   4. Check the gi18 blind result. Under the blind, base fails to win in 5 of 6 salts; run
      `MTG_SEARCH_BLIND_NOOP=1` first.
   5. Run the USER's non-clairvoyant put-back test.
   6. Measure `MTG_DONATE_FETCH_FIRST` and `MTG_DONATE_ILLUSIONS_PAY` (default ON unless measured worse).
   7. Run the joint held-out A/B.
3. Bring the adopted bucket levers onto `donate-analysis` (rebase), then re-measure Donate vs Hinata in ONE pooled run.
   The gate is <= 3x Hinata on the worst searched shape (CLAUDE.md "THE 3x COST RULE"). Donate measured 40.1x
   shipped and 21.1x with `MTG_NESTED_EXH_PUTBACK`, which is now adopted ON (715becc01). The bucket and prune arms
   cut units to 0.46-0.70x.
4. Once under 3x, continue `.claude/skills/analyze-deck.md`:
   1. Stage 3 re-coverage.
   2. Stage 4 baseline profile, then 4a provider audit.
   3. 4-bis: suite rows in smoke, regression and overnight, with accepted GT.
   4. Stage 5: `verify_deck.py`, multi-depth, the play sweep, 5h viewer audit. The sweep driver matches the parent
      agent, so it is a **Codex-play sweep**.
   5. Stage 6 report.
   6. Validate smoke and regression for the engine-wide play changes. The win-credit fix and
      `MTG_NESTED_EXH_PUTBACK` are already on the branch; the fold too if it is kept.
   7. Land one integrated result through `scripts/push_queue.py`.
5. If Donate cannot get under 3x, do not add it and do not skip the suite. Report to the USER (CLAUDE.md).

## USER rulings this analysis (verbatim)

- 2026-12-09: *"the intention is to use 12 cores for landing CMC burn and 6 for the analysis."*
- 2026-12-09 ~22:10 UTC, control prune and keep buckets: full text in `donate-keep-buckets.md`, from *"We can
  heuristically prune a lot of the control spells in donate, though Toxic Deluge and Innocent Blood should be
  available when we have an Abyssal Persecutor out..."* to *"...beyond the next 2, since we are highly likely to draw
  them later."*
- Fetch lands:
  - *"Fetch lands would be preferable if handled right because they allow us to ditch unimportant cards we viewed
    with Brainstorm or Ponder and also are good Dredge fodder."*
  - *"Sorry yes, I meant delve."*
  - *"I don't think we need to hold fetches in this deck as there is no landfall. We just might want to play the land
    after brainstorm or ponder."*

  The engine already finds the land after Brainstorm/Ponder; see `buckets-handoff3.md`.
- Q1, the opponent and Illusions upkeep: *"I guess that's okay for now. It usually becomes difficult to pay very
  quickly and frequently we donate it after paying once ourselves, so it's not a huge deal."*
- Our own Illusions upkeep:
  - *"As a side note, we can heurisitically prune our payment. We need to pay it unless we can change control of it
    using something like Puca's Mischief."*
  - *"(change control of it before the sacrifice would happen that is)"*
  - *"I mean realistically its true that you could just lose the 20 life, but that is always going to be dominated
    by not playing it when we did in a goldfish scenario."*
  - *"Yeah, I don't expect it to matter much, but if the delve does matter at all I would at least prune doing this
    with our only copy of Illusions and only consider it for the first turn."*
- 2026-12-10, put-back: *"Yes, Brainstorm put-back and Dig Through Time would be best taking advantage of the discard
  buckets. We should test it non-clairvoyantly, though, and address any issues we run into."*
- Standing adoption bar (2026-10-29): *"if a prune is providing better quality overall, not cutting off lines that we
  cannot immediately recognize as clairvoyance and presumably helping performance then we can adopt it."*

## Open USER questions (defaults in force)

1. ANSWERED 2026-12-10: thread budget (stays at 6; 12 for a queue landing) and main 2 (USER direction: main 2
   only; see item 0 of the remaining work). `MTG_DONATE_M2_ON_DAMAGE` stays OFF and is superseded by the main-2-only
   lever. Delete it once main-2-only is measured.
2. ANSWERED 2026-12-10: the bucket interpretation points are accepted ("Seems reasonable"). The delve threshold
   stays at 4. A max-delve ranking variant is to be measured, with the default unchanged; see
   `donate-keep-buckets.md` section 4 on `donate-buckets` (dabf5407c).
3. Earlier defaults:
   - Q4: Puca's Mischief has no target before the opponent's spawns arrive.
   - Q5: Deluge only with our own Persecutor; now part of the prune.
   - Q6: the generic cast order. USER 2026-12-10: *"I'll ask Codex to create a non-generic cast order."* So Donate
     gets its own cast order (USER-owned). Draft it, show it to the USER before measuring, then A/B it. If it measures
     worse, root-cause it and propose an amendment; never fall back to the generic order on your own.
   - Dig Through Time: bottom order is the look order, and instant timing is collapsed to main.
   - The agent-added delve cast-order rule (generic tier 25: delve after the instants and sorceries cast the same turn,
     so they feed it). USER 2026-12-10: *"Those are potentially okay, though I'll have to look at the delve cast-order
     rule."* The Donate cast order replaces it, so let the USER confirm the delve placement there.

## Information worth knowing

- Clairvoyance: under the known-library-top blind these hands average 7.9-8.7 turns, against 5-7 with the default
  search. Donate's headline numbers lean heavily on seeing the library.
- Donate d3 with no budget is intractable: all 8 test games hit the 5M-unit cap. Classify a slower game by a
  same-depth bigger-budget rerun plus the blind, not by d8 b0.
- Waiters key on a PID (`kill -0`) or a DONE marker. `pgrep -f` matches the waiter itself.
- Side finding, not fixed: `WorldfireProvider::PutBackRanking` has the same leak fixed in Donate's. It is reachable
  only with `MTG_WORLDFIRE_BRAINSTORM_RULE=0` plus Worldfire's bucket discard.
