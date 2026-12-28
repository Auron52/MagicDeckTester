# payer-life handoff 4 (2026-12-28 ~11:50 UTC)

Branch `wip/payer-life-20261227` (worktree `.claude/worktrees/payer-life`), HEAD `cb49c506e`, rebased on `1c03cf1c4`
(batch 10). Push ONLY the wip branch; subagents never push `phase-1-2-deck-analyzer`.

## Done
* Report 10.3 filled (screen2 0 moved / 2000; T closes 7310005 gi4 T2; full mtg-test 5,466/5,466) -- `3916f61bf`.
* Rebase onto batch 10; levers-off identity vs the batch-10 validation binary: 5 sets digests + units identical;
  EDF + life + Aura + 1v1 suites 89/89 -- `3f0f57f87` (force-pushed with lease).
* Melira residuals: no single-payment fix (report 10.4; likely the oracle-reveal shape; next step is oracle-side).
* CPU profile of the release (report section 11) + diagnostic instrumentation, play-identical -- `cb49c506e`.
  Windows CI for `cb49c506e`: run 52288107625 (in progress at handoff; the previous run on the rebased tree passed).

## Remaining, in order
1. Build the PAYMENT-LEVEL SHADOW exit described at the end of report section 11 (move the trigger from the greedy pip
   to the payment; withdraw the t_alt bump when the held payment is identical; skip pass 0 when no pained payment
   would change). Verify fold-on vs fold-off digest identity on a pooled sample (Selesnya, CMC Burn, Fungus, Melira,
   EDF + 2-3 controls), then CPU before/after per deck (same `cost/run.sh` harness) and census DOMINATED-LIFE stays
   at about -84% (no change expected: an exact fold).
2. Report the CPU numbers to the USER; the 1v1-only arm (`MTG_LINE_PAYER_LIFE_1V1_ONLY`) stays the fallback.

## Tools
`build/scratch/payer-life3/cost/{run.sh,sum.py,*.json}`: per-deck off/on interleaved batches with
`MTG_LINE_PAYER_LIFE_STATS=1`; `sum.py TAG decks...` prints CPU/units/digest agreement and the split lines.
Note: editing a source while ninja compiles it leaves the .o newer than the edit -- touch the file before rebuilding.

## USER rulings (verbatim)
* "The mana system NEVER adds branches."  * "best way to pay turn with plan X is not something that should add branches."
* "the search informs the mana system."
* NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our
  actual future first." "Even if we are looking at possible futures ahead to do so."
* CPU: "Remember that we still need to be careful about the non-clairvoyant case... I do expect to pay some cost for
  this no matter what we do and 15% is not totally out of the realm of expectation."
* Release: "Yes, this is not something urgent for goldfishing, but will be relevant when we get to 1v1. So at some
  point we'll need to clean it up."
* Release (12-28): "I'm okay with making it 1v1 specific potentially but I think we first evaluate if we can make it faster."
