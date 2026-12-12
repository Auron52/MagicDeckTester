# Grove's missing colorless data mode

## Finding

The retained Anti-Lifegain oracle census has eight ORACLE-GAP reports per
payer, at seeds30095000/2/4/8. The reports include a one-life opponent
difference. Grove's own oracle_text explicitly has a separate colorless
ability, but parameters.produces lists only R/G. The ordinary generic payer
already selects its no-gift colorless mode through DripLandAnyPipColor.
Manual offers and the oracle derive their faces from the produced list and
therefore miss that mode. Literal colorless bills also miss it.

This is a card-data/modeling issue to test, not a usefulness exclusion or
justification for extra strategic search. Do not suppress the reports.

## Current evidence

Focused test664 was explicitly rebuilt through build.sh in the small lane.
The build exits0. The new test exits1: it fails the colorless manual offer,
the oracle's literal-colorless payment and the corresponding manual tap.
The card database is unchanged; that red result is intentional and is not a
passing validation. Full645 predates this new test.

The proposed data correction appends C after R/G, preserving the existing
first colored preference for beneficial drips, and removes the obsolete
literal-C-gap note. It lives only in scratch grove665-cards.json. The actual
repository card file stays frozen for whole651 and its analysis.

Grove665 uses current frozeni91PGO and the exact retained20-game manifest
(10 per payer). It first verifies the original data reproduces eight reports
per payer, then tests the staged data copy with --cards-json. The database is
process-global, so these input variants require separate batch processes;
each variant pools both payers. This is a correctness experiment with no CPU
comparison. Both batches exit0: eight gaps and two continuation differences per payer
disappear. All20 win turns/digests remain identical; one work count per payer
falls8,119→8,054. Four DOMINATED-LAND observations remain. No FD oracle was
enabled in665. Full affected-deck staged check670 (1000/arm, FD enabled) has completed
its engine with ownexit0. Its separate finalizer waits for all matching
original-data651 chunks before comparing; no quality verdict exists yet.
The initial preflight failed before engine launch because it incorrectly
assumed those reference chunks were already complete. That failure and the
original script are retained.

## Next steps

1. Collect670 analysis and inspect every class, outcome, digest and work change.
2. After whole651 and670 analyses are terminal, apply only the verified Grove data
   correction. Do not alter its frozen input while the experiment is live.
3. Run the freshly built focused test against the corrected real data,
   including the existing generic no-gift and colored gift controls.
4. Check real retained reports, affected deck quality and both payer modes;
   retain every adverse result. A correction to the oracle's payment space
   does not itself demonstrate a new full-game useful-line gain.
5. Finish required validation and publish the private prototype batch with
   exact source/data/version receipts. No default, GT or ledger adoption.

Scratch root: /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8.
