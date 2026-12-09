# Analysis ledger — Donate

In-flight state for the analyze-deck workflow on `decks/Donate/Donate.cod` (60 cards).
Branch `donate-analysis`, worktree `.claude/worktrees/donate`. Updated continuously.

## User rulings (verbatim where available)

- 2026-12-09 USER: *"the intention is to use 12 cores for landing CMC burn and 6 for the analysis."*
  Every Donate-analysis job (builds, batches, sweeps) runs at **<= 6 threads** (`MTG_BUILD_JOBS=6`,
  `--threads 6`, `taskset` to 6 cores where a harness ignores the flag).
- 2026-12-09 USER: "analyze the Donate deck overnight" (full analyze-deck workflow).

## Deck concept

UB Donate / Illusions of Grandeur combo with an Abyssal Persecutor beatdown plan:

- **Illusions of Grandeur** (cumulative upkeep {2}; ETB gain 20; leaves -> controller loses 20)
  + **Donate** (give it to the opponent) -> opponent cannot keep it -> loses 20.
- **Puca's Mischief** -- upkeep exchange of a nonland permanent we control with an opponent's of
  equal or lesser MV (the passive opponent's scheduled 1/1 spawns are legal targets).
- **Abyssal Persecutor** -- 6/6 flying trample for 4, but "you can't win / opponents can't lose";
  removed by Donate, Innocent Blood, or Toxic Deluge once the opponent is at <= 0.
- Cantrip/dig shell: Brainstorm, Ponder, Preordain, Gitaxian Probe, Dig Through Time, Treasure
  Cruise; Thoughtseize, Memory Lapse (goldfish-inert-ish interaction).

## Stage 1 -- coverage (2026-12-09)

Missing (8): Donate, Abyssal Persecutor, Puca's Mischief, Illusions of Grandeur, Dig Through Time,
Dimir Aqueduct, Innocent Blood, Treasure Cruise.
Fetch hold review: Polluted Delta / Flooded Strand hold modelled; **Bloodstained Mire hold NOT
modelled**.

## Open questions for the USER (defaults taken, PROVISIONAL)

- Q1: Does the passive opponent pay cumulative upkeep on a donated Illusions of Grandeur?
  DEFAULT: no (passive opponent takes no optional actions -> sacrificed at its first upkeep,
  loses 20). Surfaced to the USER 2026-12-09, unanswered.

## CHECKPOINT (2026-12-09 ~13:40 UTC) -- resume here after compaction

- CMC Burn landing (primary checkout, commit f55db197d, 1 ahead of origin): full smoke running
  under our push-queue lease (`push_queue.py hold`, PIDs 3362071/3362072/batch 3362154, 12 workers,
  started 13:12 UTC; `test/logs/smoke/`). A background waiter on PID 3362071 notifies on exit. Next:
  inspect smoke summary + GT (`test/check_gt_logs.py`), `check_references_safe.py`, then
  `push_queue.py land` (or `requeue` on failure), background `gh run watch <id> --interval 60`.
  Viewer-history item VERIFIED: seed-1 reference replays to T6; Blast of Genius's discard frame
  carries its 3 draws (`drew`), the final result carries Calibrated Blast's reveal, index.html
  logs both (`logReveals`/`logDraws` in step() and showResult()).
- Donate: two Opus research agents running (read-only):
  (a) control cluster design -> `docs/design/donate-control-exchange.md` (this worktree);
  (b) Dig Through Time / Treasure Cruise / Dimir Aqueduct / Bloodstained Mire hold + audit of the
      existing deck cards -> `logs/donate/simple-cards-drafts.md` (this worktree, gitignored).
  Next: one Opus integrator agent implements both drafts serially (cards.json + C++, build with
  MTG_BUILD_JOBS=6), 2d review, 2d-bis audits, Stage 3/4 (profile, own DonateProvider), 4-bis suite
  rows, Stage 5 verify (6 threads), claude-play sweep (Claude agents).
- Primary checkout still has the user's untracked `decks/Donate/Donate.cod` (copied here; leave it).
- 2-hourly session cron status timer is armed (`7 */2 * * *`).

## Stage 2 -- cards

(pending research)

## Verification

(pending)

## Stage 2 research (b) DONE 2026-12-09 -- `logs/donate/simple-cards-drafts.md` (raw Scryfall in logs/donate/scryfall/)

- Delve absent -> Tier 3 (new `delve` param; searched exile COUNT `#DV<k>`, which-cards inert here;
  shared PayDelve both worlds; mana-bound sites like Hollow One; graveyard size into both state keys).
- Treasure Cruise Tier 1 on delve. Dig Through Time Tier 3 (new look-7-take-2, searched pair variants,
  viewer `dig` twice). PROVISIONAL deferrals: bottom order = look order; instant timing collapsed to main.
- Dimir Aqueduct Tier 1 (copy Rakdos Carnarium). Bloodstained Mire hold: data fix (Misty precedent
  7c680f8dc, `fetch_hold_human_only`); check antilife/minotaur digests.
- Toxic Deluge is `goldfish_inert` -> DonateProvider must opt in via `CastsModelledInertCard`.
- Engine bug: EquivalenceDiscovery.cpp:160-175 buckets all goldfish_inert cards together (Deluge+Lapse).
- Text-only fixes: Gitaxian Probe note (opponent hand now dealt), Memory Lapse note (own spells targetable).
- To MEASURE (not yet a user question): fetch hold for Brainstorm-shuffle lines (11-14 ruling default
  = no hold; Polluted Delta has a hardcoded `LegacyImmediateOutsideMill` name check).
