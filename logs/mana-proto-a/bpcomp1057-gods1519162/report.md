# Gods 1519162: composite breakpoint candidate play regression

2026-12-14. Candidate binary `S8/bpcomp1057/mtg-bpc1`, SHA-256
`7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0`.
Source branch `wip/mana-proto-a-bpcomp-20261214`, commit `1a63140c1`.

The two jobs in `manifest.json` copy the old and A Gods jobs from the published
`fresh1049` c16 manifest, changing only name, seed/game index to 1519162, and
games to one. Each arm was run once in a two-slot small lane at play settings,
with `MTG_BPCOMP_CENSUS=1`, a game log and a game trace. The only difference
between the two runs was `MTG_BP_DEV_SEQ_ALL=0` versus `=1`.

| Lever | Arm | Win turn | Per-game digest | Units | Composite handouts |
|---|---|---:|---|---:|---:|
| off | original | 7 | `acc05fecc262009e` | 57,019 | 0 |
| off | A | 7 | `acc05fecc262009e` | 57,019 | 0 |
| on | original | 8 | `52fbf903f45d52f8` | 79,930 | 437 |
| on | A | 8 | `52fbf903f45d52f8` | 79,930 | 437 |

The off result exactly matches the frozen i137 `fresh1049` result for both
arms. Neither run emitted `[fd-diverge]`. The first trace difference is turn 3
main phase: off plays City of Brass and casts Faithless Looting; on plays only
City of Brass. The off line wins with Mystic Retrieval and Replenish on turn 7;
on performs those actions on turn 8. The archived original-arm traces show the
whole line. `off.out`/`on.out` and the corresponding stderr files preserve the
engine result and branch census; A's trace has the same action sequence in each
mode.

This establishes a play-settings quality regression caused by enabling the
composite lever in this candidate. It does not by itself explain the search
decision at turn 3. The candidate needs that diagnosis and a quality-preserving
fix before cherry-picking; the main prototype branch remains unchanged.

A second one-arm replay set `MTG_FSW_TRACE=1 MTG_FSW_TURN=3` in both modes.
`off-fsw.err` and `on-fsw.err` retain the turn-3 search trace and confirm the
same 7/8 outcome. The trace shows City of Brass plus Faithless Looting is
considered in both modes; this print-only output does not expose a final
per-plan selection score, so the reason it is passed over with the lever on
remains unresolved. The play configuration is depth 6, budget 20 ms.

## Budget sweep

A follow-up ran the same original-arm seed with `MTG_BP_DEV_SEQ_ALL=0/1`,
the profile's depth 6, and explicit budgets from 20 to 320 ms. Both runs used
the same candidate binary, two small-lane slots, `MTG_MANA_SOLVER_PLAY_STATS=1`
and `MTG_DUMP_UNITS=1`, without the composite census flag. Complete manifests,
batch streams and per-game `.wins`/`.units` are under `budget-sweep/`.

| Budget | Lever off turn | Lever on turn | Off units | On units |
|---:|---:|---:|---:|---:|
| 20 ms | 7 | 8 | 57,019 | 79,930 |
| 40 ms | 7 | 7 | 110,809 | 125,910 |
| 80 ms | 7 | 7 | 161,289 | 187,142 |
| 160 ms | 7 | 7 | 242,897 | 331,426 |
| 320 ms | 7 | 7 | 386,415 | 496,103 |

At 40 ms and above, both modes have the same per-game play digest,
`acc05fecc262009e`, as lever-off at 20 ms. Lever-on at 20 ms retains the
later `52fbf903f45d52f8` line. No run emitted `[fd-diverge]`. This supports
finite-budget displacement of the earlier line: more budget restores it.
The shipped Gods play budget is 20 ms, so the candidate still fails the
play-settings quality check. The pass ledger below narrows down where its
extra work displaces the earlier line.

### Turn-3 hybrid pass ledger

`budget-sweep/p16/` repeats off/20, on/20 and on/40 with the print-only
`MTG_P16_TRACE=1` flag. Win turns, digests and units match the untraced runs.
The top-level turn-3 main-phase P16 lines show:

| Lever / budget | Virtual limit | Turn-3 used | H4 pass units | Committed depth |
|---|---:|---:|---:|---:|
| Off / 20 ms | 18,000 | 12,753 | 3,281 | 4 |
| On / 20 ms | 18,000 | 16,574 | 16,042 | 3 |
| On / 40 ms | 36,000 | 15,316 | 504 | 5 |

Thus the 20 ms regression is localized to the turn-3 hybrid ladder: with
composite coverage, the depth-4 pass costs 12,761 more units and the root
keeps its depth-3 answer. The ledger does not attribute that added work to a
specific compound slot or explain the different H4 cost at 40 ms. That is
the next diagnostic before changing the candidate's search scheduling.

`budget-sweep/devseq/` repeats the 20 ms on/off pair with the print-only
`MTG_DEV_SEQ_STATS=1` and P16 flags; both outcomes, digests and units remain
identical. These counters cover the whole game, so they do not isolate H4:

| Lever | First-pass units | In-place second-pass units | Deferred second-pass units | Game total |
|---|---:|---:|---:|---:|
| Off | 57,019 | 0 | 0 | 57,019 |
| On | 72,581 | 740 | 6,609 | 79,930 |

The on run hands out 437 composite variants in two-pass main-phase search,
but only three reach fresh post-states in the after-apply census. The extra
work includes changed first-pass and deferred-pass costs. The large duplicate
count is an after-apply observation; removing candidates before apply would
need an exact identity proof that preserves EDF's useful composite line.

`budget-sweep/p17/` adds the print-only P17 per-pass ledger to the same 20 ms
pair, again preserving outcomes, digests and units. The turn-3 H4 pass has
identical state key `b6c9479239172ee9` in both modes. Its added 12,761 units
split exactly as follows:

| Charged site | Off H4 | On H4 | Added |
|---|---:|---:|---:|
| Breakpoint wave | 1,838 | 7,290 | 5,452 |
| Enumeration | 581 | 4,074 | 3,493 |
| Main-phase search | 829 | 4,599 | 3,770 |
| Breakpoint node | 33 | 79 | 46 |
| **Total** | **3,281** | **16,042** | **12,761** |

H4 also visits 1,077 nodes on versus 246 off, and its no-win line-memo reads
rise from 188 to 612. The ledger locates the added priced work, but it does
not prove which composite lines are necessary or that any pre-apply branches
are interchangeable. Exact reuse or budget scheduling should be evaluated
without deleting the EDF line.

`budget-sweep/devseq/dump-on20/` repeats the candidate-on 20 ms job with
`MTG_DEV_SEQ_DUMP=1000` and the print-only pass ledgers. It preserves turn 8,
the digest and 79,930 units. Its 41 after-apply composite dump lines occur
only at T5 and T7, depth 1; none occurs in T3 H4. This dump therefore does
not identify the compound work responsible for H4's increase. The exact
receipts and classification are in its `report.md`.

`budget-sweep/shapes/` repeats the same off/on pair with print-only
`MTG_BP_WAVE_SHAPES=1`. Both outcomes, digests and units match the controls.
The whole-game wave applies rise 12,243→19,663, including T3 d3 6→12;
neither run has T3 d4 applies. These node-level shapes are not indexed by
the P16 H4 pass, which explores future turns, so they still do not establish
the exact compound slot behind the H4 increase. See its `report.md`.

`budget-sweep/cache/` compares matched composite off/on Gods jobs with
the game line cache disabled, the in-window cache disabled, or both.
Disabling the game line cache restores the candidate-on T7 at 20 ms and
commits depth 4; disabling only the in-window cache retains T8 and depth 3.
These toggles alter finite-budget scheduling and are a diagnostic lead, not
a validated default change or proof of a cache defect. See its `report.md`.

`budget-sweep/glc-verify/` reruns the frozen candidate's off/on original-arm
Gods seed with `MTG_GAME_LINE_CACHE_VERIFY=1`. Both win T7. The composite-on
job reports zero material disagreements among 798 verified cache hits;
1,965 early returns are not verified. This supports a scheduling sensitivity
without proving cache soundness or a repair. See its `report.md`.
