# Audit of the eight remaining ordered-line refusals (2026-12-22)

The fixed six-deck corpus after the land Aura host repair has eight `PRICED_SEQUENCE` `Unpayable` first-breakpoint verdicts. Each verdict concerns the **recorded fixed action sequence** at its first bill. An exact replay of the seven affected games, with full decision logs, distinguishes that sequence from what the live game eventually does.

| Game and phase | Recorded sequence at first bill | Live outcome | Reading |
| --- | --- | --- | --- |
| Elves gi20 phase 7 | Leaf-Crowned Visionary, Elvish Clancaller, Galadhrim Brigade with squad 1 (`{3}{G}{G}`) | Brigade casts without squad (`{2}{G}`), then Concordant Crossroads | The fixed squad-1 sequence is over budget; the live cast changes the cost. |
| Jumbo gi6 phase 5 | Green Sun's Zenith X=1, Finale of Devastation X=1 | Both X=1 spells cast; post-apply audit reports four successful outer payments and only informational end float | Real model gap: after Zenith puts a creature onto the battlefield, the live continuation can pay Finale. The A resource solver does not model `tutor_to_battlefield_single` as an in-line mana-source effect. The exact source/haste transition still needs verification before implementing it. |
| Niv gi4 phase 1 | Sol Ring, Izzet Signet, Brainstorm, Gitaxian Probe | Brainstorm is not cast; Probe is cast after a replan | The fixed sequence's Brainstorm bill is unreachable. |
| Niv gi4 phase 3 | Brainstorm, Ponder, Preordain, Gitaxian Probe paid with `{U}` | The draw continuation casts another Ponder instead of Preordain and pays two life for Probe | The post-draw line and Probe payment change. |
| Niv gi7 phase 7 | Tandem Lookout, Ponder, Preordain | The draw continuation casts Generator Servant; Preordain is not cast | The later recorded cast is superseded. |
| Niv gi8 phase 3 | Izzet Signet, Brainstorm, Ponder | Ponder is not cast after Brainstorm | The later recorded cast is superseded. |
| Niv gi17 phase 8 | Ponder, Curiosity | Curiosity is not cast after the draw | The later recorded cast is superseded. |
| Niv gi25 phase 5 | Ponder, Curiosity, Tandem Lookout | The continuation casts Izzet Signet and Tandem Lookout instead of Curiosity | The later recorded cast is superseded. |

The seven changed lines are not evidence that A falsely rejects a *realized* fixed sequence. They do expose a study boundary: `PayRec.line_actions` copies casts after an unseen draw/search even though that continuation may be replanned. The intended hard-demand comparison should stop at the first such breakpoint and score the later intents as soft demand. The current `PRICED_SEQUENCE` arm remains an explicit fixed-sequence probe, not that final policy.

For Jumbo gi6, the ordered query sees three Forest sources and no fetched creature source. The engine trace pays both spells, and the independent post-apply audit has no payment finding beyond `END-FLOAT +1`. This calls for a tutor effect model with a proof of source legality, or an `Unmodeled` boundary when such a tutor precedes a later cast. It does not justify declaring a payer winner. The seven-game manifest is `l2-remaining-seven.json`; exact game JSONs are in `l2-remaining-seven-traces/`. Resource traces for Elves gi20, Jumbo gi6, and Niv gi4 turns 1 and 2, plus the Jumbo post-apply receipt, are saved beside this report. The exact replays used the same Release binary and study flags as `l2-reserved-host-report.md`, with `--game-trace-dir` for the decision logs.
