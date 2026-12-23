# Why a source tax misses the two Hinata losses (2026-12-23)

The two directional Hinata losses in the fixed and held-out copied payer cohorts both occur on a `{R}{R}{R}` payment at turn 5. Source tax values 1, 20, and 100 leave their copied scores unchanged. The existing `l2-source-tax1-directional-study.log.gz` receipt identifies the source tradeoff:

| Phase | Native-only tapped source after payment | Priced-only tapped source after payment | Priced source prices at tax 1 | Residual six-pip capacity, native → priced | Copied native → priced win weight |
| --- | --- | --- | --- | --- | --- |
| Fixed gi5 phase10 | Izzet Boilerworks #24 | Ornithopter of Paradise #38 | Boilerworks #24: 207; Ornithopter #38: 7; Bluffs #1: 1 | W1 U1 B1 R2 G1 C0 → W0 U1 B0 R1 G0 C0 | 0.085106 → 0 |
| Held-out gi37 phase10 | Izzet Boilerworks #25 | Cascade Bluffs #1 | Boilerworks #25: 3; Bluffs #1: 1; Mountain #29: 1 | W0 U2 B0 R2 G0 C1 → W0 U1 B0 R1 G0 C0 | 0.212766 → 0 |

The first row's source-price heuristic strongly favors preserving Boilerworks, but the native outcome preserves more color flexibility after the whole payment. In the second row the priced solver again keeps Boilerworks while consuming the filter-land arrangement that leaves native with an extra blue, red, and colorless unit of capacity. The direct one-cast hand/deck potential totals tie after payment (430 on each side in both rows), yet the copied continuation loses immediate wins: fixed Magma Opus and Soulfire Eruption draws; held-out Gamble, Irencrag Feat, Magma Opus, Reality Spasm, and Soulfire Eruption draws.

These are complete, nonoverflow copied scores, and native capacity dominates priced in every listed color. The loss is therefore a counterexample to ranking payments only by the marginal value of withholding one source for a single later cast. A general payer candidate needs to preserve postpayment combinations of sources, colors, and planned later bills. The offline capacity-dominance guard rejects both losses and keeps the fixed Niv gain, but it compares against native and is not itself a one-payer implementation. No live payer or shared setting changed.

The independent oracle frontier shows room beyond merely reverting to native: its best fixed gi5 option scores 0.170213, versus native 0.085106 and priced 0. The best held-out gi37 option ties native at 0.212766. These are copied upper-bound options, not a runtime selection policy. They make the next question concrete: can one payer rank its own legal payment candidates by the resulting board's future capacity and known line demands at acceptable cost?
