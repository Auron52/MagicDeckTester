# X=1 ranking without X-card source prices (2026-12-23)

The all-purpose X=1 study improved fixed Hinata but caused bare priced losses on fresh seeds. `MTG_MANA_L2_STUDY_X1_RANK_ONLY=1` is a default-off separation: X=1 hand/deck costs contribute to the **postpayment flex rank**, while X cards contribute zero to the base marginal source-price ledger. The same unseen-line, six-open-source pair gate and deck-colored-demand tie-break remain study-only. Current-line bills and the live payer are unchanged.

On five exact Hinata 30 ms pins, the base price text and bare payment taps match the non-X control. Fixed game 5 phase 10 improves flex copied win weight **0.085106 → 0.170213**, equal to the best offered independent-oracle option; held-out games 17 and 37 retain their copied wins (0.020833 and 0.212766). Fresh games 33 and 39 retain their bare priced and flex scores (1.0 and 0.521739), avoiding the losses seen when X=1 changed source prices. The exact five-game manifest and both receipts are archived under `l2-x1-rankonly-five*`.

| Corpus | Games / jobs | Score rows | Copied-score changes from non-X baseline | Live `.wins` equality | Non-flex priced receipts |
|---|---:|---:|---|---:|---:|
| Original three blocks | 720 / 18 | 8,063 each, same keys | One flex gain: fixed Hinata game 5 `0.085106 → 0.170213`; no loss | 18/18 | 6,308/6,308 identical |
| Disjoint fresh blocks | 480 / 12 | 4,813 each, same keys | **None** | 12/12 | 4,216/4,216 identical |

Receipt equality is a multiset comparison of job, game, phase, breakpoint, bill, source prices, verdict, chosen taps, and script taps for the bare, line, sequence, segment, and known-Wish priced arms. The 720-game arm has 1,560 flex observations, 787 pairs tried, 669 replayed, and 12 pair selections; the fresh arm has 1,046 flex observations, 407 tried, 354 replayed, and five pair selections. X=1 adds 910 hand / 4,993 deck card occurrences in the original blocks and 619 / 3,603 in the fresh blocks. The full receipts, score tables, batch summaries, manifests, and win files are archived under `l2-x1-rankonly-{720,fresh480}-*`.

This is the cleanest copied payer arm so far, with one measured gain on the original corpus and no fresh copied-score movement. It is **not** a live payer result or evidence for adopting one: the X=1 cost is a proxy, the sampled score is immediate-win continuation quality, and the model's ordered-line refusal and other coverage gaps still need a live-path gate. All new flags remain default-off. Release binary SHA-256: `97641694185385e1bae918de432743287f6afba4e69177bd88344bfce438bf67`.
