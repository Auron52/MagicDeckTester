# Native mana chain: per-fix table (2026-10-25 to 2026-12-10)

Compiled read-only from docs and git on 2026-12-20 for the replace-gap report (`report.md` here). This is a
research-agent extraction and the row selection favours fixes with a doc trail.

Sources (docs/design unless noted): mana-clean-pass-checkpoint.md (CP), mana-clean-followups-2026-11-04.md (FU),
handoff-mana-chain-to-claude-2026-11-17.md (HC), ledger-mana-chain-codex-2026-11-29.md (LG), merfolk-gate-2026-11-20,
dragonstorm-apply-drop-2026-11-26, line-keep-all-2026-11-18, line-keep-crit-2026-11-24, sac-fodder-menu-2026-11-18,
dragons-incubator-drop-2026-11-18, line-spare-storage-2026-11-18, unified-mana-payment-solver.md §2.1,
logs/beasts-fix/report.md (git show d2dfffb05), test/mana_clean.json, and git log on origin/phase-1-2-deck-analyzer.

Regr = recorded regression: slower games in the fix's held-out A/B or tiers, or follow-up repairs it needed. Most
adopted-fix slower games recover at d8 b0 per the docs. C = contained (per-case, settled once); CR = churn risk (shared
logic re-tuned repeatedly). Rwk = Y when the fix changes an earlier landed fix. Class: a = two descriptions of
payability disagree; b = integration seam; c = payment re-decided after the search; d = missing mechanic; e =
cost/budget; g (added) = USER-owned cast-order or hold-policy rule.

| # | fix (commits, landed) | Regr | C/CR | Rwk | class | commits/days |
|---|---|---|---|---|---|---|
| 1 | Generic pays {C} before wild (d12d6cfd6, d32b3c110; 11-04) | none recorded; the same `wild` class was re-fixed 3 more times (#14, #15, PREPAY_FLOAT_C_PHYS 11-23) | CR | N | a | 2/1 |
| 2 | Pirates Vial/Malcolm order (333e33502; 11-07) | 0 slower of 3,000 pairs (FU §3) | C | N | a | 1/3 |
| 3 | EDF {C} conserve, autonomous (baf98b2da; NOT adopted) | smoke edf d0 gi961 T4->T5; rejected (FU §2) | CR | Y | c | 1/3 |
| 4 | Pre-draw deck colour (fa3e8e945; NOT adopted) | Cyclone 1 slower; Auras gi315 persistently slower (FU §4) | - | N | g | 1/3 |
| 5 | Lake on-demand crack victim pin (5359ac24f; 11-10) | 0 searched slower (CP) | C | N | c | 1/1 |
| 6 | Shadowborn sacrifice-victim claim (11-10) | 0 searched slower; gate 5,429 -> 1,773 (CP) | C | N | a | 1/1 |
| 7 | Jumbo MTG_SEQ_UNLOCK_EQUIP (e0afecb7d; 11-10) | 0 searched slower, 1 d0 slower (CP) | C | N | a | 1/1 |
| 8 | Jumbo USER cast order 5h (90f089561, 671f06816; 11-11) | d0 gi315 T4->T5; deleted the earlier Overgrowth/Sprawl swap (CP) | CR | Y | g | 2/1 |
| 9 | Jumbo 5m/5n MTG_UNTAPPER_UNLOCK_HOSTS (11-11) | 8 slower / 15 faster; the next gate had CAPPED-DECISION 66,046; needed 5o, 5p, 5f (CP) | CR | N | c | 1/1 |
| 10 | Jumbo 5o MTG_HASTE_HOST_DRAIN (11-11) | 0/0 (CP) | CR | Y (repairs 5m) | c | 1/<1 |
| 11 | Jumbo 5p Sprawl joins the swap (9b94d41d7; 11-11) | 0/0 (CP) | C | Y (widens 5h) | g | 1/<1 |
| 12 | Minotaur Ragemonger whole-turn prepay reducer (df06f89bd; 11-11) | blamed for a Gods GT drift that was really a plan-cache residency seam (fixed separately as 5i) | C | N | a | 1/1 |
| 13 | 5d excess-release (90bd12163, 30e382818, GT 8806c4c67; 11-11) | Stompy gi412 T4->T5, not clairvoyance, so a third lever was needed (MTG_TERA_DRAIN_DOOMED); Jumbo ENUM-GAP 457 -> 502 (CP) | CR | Y | c | 2+GT/1 |
| 14 | Item A MTG_PREPAY_WILD_TRUE rounds 1-5 (669c1a158 .. 9992becda; 11-13) | Niv 5 slower (the old arm was illegal); regression 2 slower; Alchemist d0 gi83 slower until round 5 (0e19dbd4d) | CR | Y (#1) | a | 5/1 |
| 15 | MTG_PREPAY_COSTLY_C (852913f25; 11-13) | 0 diffs | CR | Y (#1) | a | 1/<1 |
| 16 | INT-14 MTG_PLAN_JOINT_PAY (ca99d3d1c, dropped 9ec9769c3) | dropped the same day by the USER | - | Y | c | 2/0 |
| 17 | MTG_LINE_SPARE_DEPLETION (015bb79d9, 1b87d18d7; 11-12) | first form Niv net +2; a guard was added the same day; then 0 slower | CR | Y | c | 2/0 |
| 18 | MTG_LINE_SPARE_FILTER_FEED (b8e714377; 11-12) | the landed half had 0 slower; the second half TH +1 / Cyclone +1 with 2 non-recovering, parked | CR | N | c | 2/0 |
| 19 | Pirates sacrifice-draw source re-find (91d60f424; 11-12) | 0 slower | C | N | b | 1/0 |
| 20 | Pirates PAY_SAC_LINE_RESERVE + OPS_FIXED_REVEAL (e0b9de5f7; 11-12) | net 0 | C | N | c | 1/0 |
| 21 | Fungus DOMINATED-CREATURE series (5a191a14f, 4bf18e485, 1c2176e0a, e4a3e017b; 11-12..13) | 0 slower each; one lead misdiagnosed; Fungus still has issues | CR | Y | c | 4+/2 |
| 22 | Gods Loam-after-dredge ENUM-GAP (wip; NOT adopted) | 47 slower; folded form 32 slower, 4 win->unwon; parked for the USER | - | N | a | 3/1 |
| 23 | Gods Tendo charge-counter prepay launder (11-13) | 1 slower, recovers | C | N | a | 1/1 |
| 24 | Prevent Damage BATCH_BARBS / HARM_LINE_REPAIR (85d707f24, 0b9562f5e, c628093e1; 11-13) | 1 slower (recovers), net -10; the deck flipped back to 30 issues on 11-17 | CR | N | c | 3/1 |
| 25 | MTG_LINE_REDUCER_KEEP (b99071691 / 2a9db9771; 11-18) | 0 slower | CR (base of #26-#29, #36) | N | c | 1/<1 |
| 26 | MTG_LINE_KEEP_ALL (d076e70a5) | 4 slower / 8 faster, +1.8% CPU; USER kept it OFF | - | Y | c | 1/<1 |
| 27 | MTG_LINE_KEEP_ROCK (a475e52a4 .. d1e01cd4a; 11-19..21) | slower games unknown; 3 CPU-cut commits; its rollout cost led to #29 | CR | Y | c | 6/2 |
| 28 | MTG_LINE_KEEP_CRIT (b9b461ee6, f7d442ebb; 11-24) | 2 slower (recover); a playout interaction bug with #29 found at landing | CR | Y | c | 2+/1 |
| 29 | MTG_LKR_PLAYOUT_OFF (0492ee7e5; 11-24) | 2 slower sent to d8b0; CPU -5.7% | C | Y (#27's cost) | e | 1/1 |
| 30 | Sacrifice-fodder menu (534dca483 .. 8df5bb0db; 11-18..23) | first A/B 11 slower, 2 non-recovering, so OFF (fe1bc70cf); 6 fix-ups; adopted with 5 slower (all recover) at CPU x1.17 / x1.07 | CR | Y | a | ~10/5 |
| 31 | Merfolk Turns gate (02f55afbb .. 714532cda; 11-20..22) | 0 searched slower; 1 d0 slower (recovers); the first cut created 2 new APPLY-DROPs; Maze's End +8.15% CPU, then a narrowing cut | CR | N | a (+c) | 7/2 |
| 32 | Maze's End hold-up list (275693603, f98a18cca, 25752ce52; 11-24..25) | 3 slower play + 8 slower 2HG, all identical at d8b0; RESERVE mode deleted | CR | Y | g | 3/2 |
| 33 | MTG_SCALED_ROUTE_ACTS (c7e804e1c, d9af28875, 074134a60; 11-25) | unknown; repairs #31's route, which missed pending activations | CR | Y | a | 3/1 |
| 34 | Dragonstorm APPLY-DROP rounds 1-5 (d1b2600a1 .. f79087ae7; 11-26..28, plus 5 commits 11-16/17) | 0 searched slower; round 1 repairs the 11-17 VISIBLE_LUMP rule | CR | Y | c | 12/3 (26 d from the first gate) |
| 35 | Beasts Incubator/Nykthos (c17298751, 3f8fd93eb, 5509b24e8; 11-28) | 1 slower (recovers); later CPU cuts added 2 unsound gates, removed again (d9243f430, 742e6c859) | CR | N (fix) / Y (cuts) | a (+c) | 3 + 6 CPU / 1 + 5 |
| 36 | Worldfire line levers (b2c2dee6d squash; 11-29) | 43 games moved across 9 decks; 3 Blood Sun searched slower (recover); d0 Cyclone gi17 T6->T9, Bruna gi249; the walk bound was later found refusing 836 payable walks on EDF | CR | Y | a (+c) | ~10/5 |
| 37 | Worldfire per-line reserve rules (65 mana-file commits, 32 MTG_WF_* flags; 11-25..12-08) | per-rule unknown; issues plateau at 29-118 per 5k games | CR | partly (4 of 65) | c | 65/14 |
| 38 | Sea MTG_WALK_LINE_SEQ / SPWF_LINE_HOLD (wip/sea-enumgap; not landed) | +22.7% to +56.9% CPU; memo-key gap, 62 refused-but-payable verdicts on 64 Sea games | CR | Y | a (+b) | 3+/3 |
| 39 | Storage-land payment (dd4231728 .. 77ac4f8d1; 11-29..12-05) | unknown; "delete the boundary refund" was committed unbuilt | CR | Y | d | 5/6 |
| 40 | Oracle decision-budget re-tunes (94bfbd7b1, 6655130e1, e38dffb80, 7aa44c376, 828935ae0; 11-06..11-28) | n/a (analyzer only) | CR | Y | e | 5/22 |

## Aggregate (40 rows, about 184 commits; approximate where a row says ~ or +)

| class | rows | commits (share) | rows with a recorded regression |
|---|---|---|---|
| c payment re-decided after the search | 17 | 107 (58%; 42/119 = 35% without #37) | 9/17 |
| a two descriptions disagree | 15 | 58 (32%) | 10/15 |
| g USER-owned order/hold rule | 4 | 7 (4%) | 3/4 |
| d missing mechanic | 1 | 5 (3%) | unknown |
| e cost/budget | 2 | 6 (3%) | 1/2 |
| b integration seam | 1 | 1 (<1%) | 0/1 (seams are a secondary cause in #12, #28, #38) |

* Regressions: 23 of 40 fixes (0.58 per fix) had at least one recorded regression or needed a follow-up repair; 12 none
  recorded; 5 unknown / n/a. About 100 documented slower games, about 52 of them in rejected or parked arms; the other
  ~48 in adopted fixes nearly all recover at d8b0 (exception: #13's Stompy gi412).
* 18 clean -> issues flips across 13 decks with unchanged lists (test/mana_clean.json): not attributable per fix, and
  fresh seed blocks are a confound.
* Rework: 23 of 40 rows Y or partly Y; 86 of 184 commits (47%), 82 of 119 (69%) without Worldfire #37.
* Rework hot spots: the `wild` {C} class (#1, #14, #15); the line-keep rung (#25-#29, #36, and levers not tabled:
  RITUAL_TIGHT, CRIT_FILTER, SUSPEND/CRIT_MULTI, NO_SAC_ACTION); the Jumbo order and host rules (#8-#11); the
  scaled-land route (#31, #33); the Fungus payer ladder (#21); the oracle budget (#40).
* Convergence (test/mana_clean.json, latest gate per deck): clean decks 1/21 (11-03), 9/46 (11-08), 18/49 (11-12),
  23/54 (11-16), 21/58 (11-20), 22/64 (11-28), 24/67 (12-02), 28/69 (12-10). Issue decks 31 on 11-16, 41 on 12-10.
