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
