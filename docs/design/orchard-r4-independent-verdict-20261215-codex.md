# Orchard R4 independent diagnostic verdict — 2026-12-15

Owner: Codex `/root/orchard_r4_counter_verdict`; same-type backup `/root`
acknowledged repository access and monitoring. Scoped objective: independently
verify frozen R4 controls and propose safe hint isolation. Review COMPLETE;
implementation, builds, adoption and quality validation are not this verdict.
Parent owns the broader ACTIVE Triple/Orchard goal. Parent owns all other files.
No engine/build was launched and no implementation/helper was modified.

Continuity: scoped goal remained ACTIVE during review. Verified yielded status
timer cell 2 was armed for 25 minutes and is retired at review completion. There
is no verified wakeup after host/session closure. Review commands were read-only
`git rev-parse HEAD HEAD:src HEAD:test HEAD:scripts`, `git status --short`,
`git diff 3012d276d HEAD -- src/ai/TurnSolver.cpp`, targeted `sed`/`rg`, and an
inline Python assertion pass over every receipt pin, manifest, footer, counter,
`.wins` and `.units`. No engine PID exists for this scoped review. A session-close
reference-safety scan was launched as tool session 46428; its terminal result is
reported to the parent separately. Next action belongs to parent: implement and
validate a narrowly scoped hint-isolation repair on a new frozen source.

## Evidence verified independently

Raw evidence is PRIMARY `logs/Orchard_fold_path/r4-native-controls-20261215` and
`logs/Orchard_fold_path/r4-native-release-build-r2-20261215`.
Current clean source/test/scripts match respectively
`bd4f32512d0eb1e928a573a2754aae17ff0e1f7e`,
`aa3bbe323cbdf11fca02f4348d5b994c1a3f7c6c`, and
`6d493934546fa23fb797f7ca455aa5498e07c348`.
All 20 control receipt pins and all six build receipt pins rehash exactly,
including cards, deck apparatus, helper, old image, new image and build receipt.
New native image SHA256 is
`5c5a0dbec9027578cf0267f2868f632e7cb1d18470b4d785665c74e08cfbaa2e`.
Official build log ends optimized Release normally; build receipt returncode 0.
Saved Windows CI 49481462695 metadata reports success for cc6512a47, including
Release, unit tests and both viewer checks. No new CI/build was run by reviewer.

All six raw outputs contain exactly one complete two-job/two-game footer and
two physical results. Manifests are identical across old/OFF/ON arms per deck.
Every physical `.wins` and `.units` is byte-identical across all three arms;
stdout played/average/digest/work totals also match. Four distinct games times
three arms equals 12 physical games, completed normally at 08:17:06 UTC.

| Game | Turn | Physical digest | Work units |
| --- | ---: | --- | ---: |
| Hinata 2HG seed2019/gi17 | 4 | a578b41695d0e13f | 21,928 |
| Hinata solo seed2015/gi13 | 5 | 02c8069571039b94 | 355,630 |
| Stuffy 2HG seed2005/gi3 | 7 | 36502d6eed647e5f | 164,319 |
| Stuffy solo seed2025/gi23 | 4 | faa44cee8a978924 | 4,927 |

Each ON stderr has exactly 47 unique counters, in source-declared order, equal
to counters.json and receipt values. Every OFF stderr has zero R4 counters.
Full R4 source diff is instrumentation only: guards, plans and work charges
retain their previous behavior.

## Measured attribution

| Counter | Hinata | Stuffy |
| --- | ---: | ---: |
| completed lists | 49,022 | 27,632 |
| active lazy declined | 2,102 | 0 |
| nonplain declined | 5,938 | 13 |
| eligible lists / calls per consumer | 40,982 | 27,619 |
| hint-map frame per consumer | 40,982 | 27,619 |
| foreign context, both consumers | 81,964 | 55,238 |
| foreign apply | 19,784 | 1,690 |
| foreign BP enumeration | 19,784 | 1,690 |
| foreign rollout | 64,500 | 27,146 |

Completed-list partition is exact. Every eligible route/same-state call declines
at foreign context; every such call has `g_idh_map` installed. The other six
consumer-local search-frame counters are all zero. Context-ready,
observed-context declines, and downstream matching counters are all zero.
Thus the identity-hint map is the universal measured **search-frame** blocker
for both decks. It is not proven the sole full ForeignContext blocker: apply,
BP and rollout counts overlap, and `foreign_other=0` does not exclude another
unsupported flag when a counted family is already present. No admitted-proof
count or benefit can be inferred from these overlapping totals.

## Safe next repair and tests — proposed, not implemented

Add narrowly named hint-isolated Context/Apply wrappers for the two completed-
list consumers, with forward declarations near the consumers and definitions
after IdHintMap/IdHintScope. Preserve strict `orchardproof::Context`, `Apply` and
the existing direct foreign-frame negative test seam. Do not disable ID hints
or remove the foreign guards. Keep the other six search frames and every
unsupported apply/BP/rollout/observer/request/payment context strict.

Each wrapper must park the incoming current-map pointer and intact payload,
plus `idhgame::t_prev`, outside a fresh private trial. Leave normal hint flags
enabled. Restore only after all nested IdHintScope destructors finish: an
owning destructor can move its map into t_prev even if the incoming pointer is
restored correctly. Enclose the whole Apply trial, including static rejection
classification and ability snapshots. Restore per trial/sibling, not only at
the end of the whole fold. The context-admission wrapper must use the same
isolation contract. Keep existing receipt restoration, real budget/work charges,
condemnation and truncation; do not restore wholesale ThreadState.

Current search-frame test uses empty containers and checks pointer/emptiness;
it is a useful strict rejection control, not populated-state restoration proof.
Required additions before behavioral adoption:

- Populated current and previous maps with overlapping keys and different
  idx/n/win/model values; assert exact pointers and complete payloads afterward.
- A nested owning IdHintScope destructor that overwrites private t_prev, then
  another nested/sibling scope; prove caller maps survive and private hints do
  not leak. Preserve node/iterator identity if the API promises that lifetime.
- Accepted, static-rejected, runtime-breakpoint-rejected, ordinary lethal and
  Spirit-trigger lethal cases; repeated A/B/A trials and both fold consumers.
- Unsupported-frame-plus-hint combinations still decline before apply; positive
  isolated trials retain actual apply/payment work, while pre-apply rejection
  incurs no apply charge. Keep exact output receipts and pending state intact.
- Full outcomes remain represented: only proven identity pairs drop, with
  strict hand provenance, full plan equality and complete board equality.

This is a diagnostic PASS only. Hinata's previous 2,300-game held-out loss
(`+12 games / +13 turns`) still blocks adoption. Stuffy's 2,275-game result
(`-7 / -8`) cannot replace Hinata's gate. Cost, slower-game recovery and quality
gates must be earned on the repaired source; no artifacts or production claim.
