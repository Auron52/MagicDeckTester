# Orchard recovery: current blockers, 2026-12-14

The latest Hinata/Stuffy candidate remains unadoptable. Its main quality batch
finished normally; waiting longer for that batch is no longer the issue. The
remaining problem is finding a legal representation that preserves play quality
and controls the added Orchard preparation branches. This is a read-only review
of completed evidence, with no new simulation or code change.

The private candidate is source tree `407fe5c34a3f380e7aff756bad08d78589b62728` on
`wip/orchard-recover-claude`; final owner handoff `3012d276d`. All measurements below
are that candidate's evidence, not the source-c9 engine now generating CMC artifacts.

The rules correction removed Spirits that the old engine created without tapping
Forbidden Orchard. Later repairs restore missing payment triggers and allow legal
pre-cast taps so creature-sensitive costs/targets can see the Spirit in time.
Those taps add preparation alternatives. Sound equivalence folds are intended
to remove duplicate alternatives while preserving every legal continuation.

## Completed evidence and decision

The R5 quality run completed normally at 14:55:20. Its disjoint audited union is
62 jobs / 23,545 games. On held-out games:

| Deck | Slower minus faster games | Total win-turn change | Held-out bar |
| --- | ---: | ---: | --- |
| Hinata | +12 | +13 | Fails |
| Stuffy Doll | -7 | -8 | Passes this aggregate only |

Stuffy's aggregate is not full adoption clearance: slower-game recovery and the
branching requirement still apply. Hinata's +13 turns alone prevents adoption.

The separately attributed census completed all eight fresh processes normally,
120 arm-game rows over 30 physical games per arm. Compared with the old engine,
Hinata's 17 games produced628,696 candidates versus 514,625 (+22.2%); Stuffy's 13 games
produced69,712 versus 55,282 (+26.1%). Each deck was two turns slower in this census.
Both new route/state folds reported zero comparisons and zero drops. Disabling
either produced identical turns, digests and work. These are **no observed savings**,
not successful fold activation or proof that a particular guard caused the miss.
The counters do not attribute the exact decline path.

The implementation's proof deliberately declines foreign search/payment contexts,
active lazy layouts, non-plain plans and earlier continuation boundaries. Those
protections must remain sound. The next useful repair step is to attribute the
nonactivation on representative real states, then design a canonicalization that
actually applies there. Repeating the unchanged census or relaxing guards by
inspection would not establish a repair.

Memory was a separate execution obstacle. Allocation diagnostics identified large
live breakpoint plan lists, and four completed allocator pairs produced identical
turns/digests/work with effectively equal peak memory. Changing allocator did not
remove that live working set. The eventual guarded quality run finished, so memory
is not an explanation for its measured quality failure.

## Preserved optional proof and next work

Root intentionally retired the optional depth8/unlimited-budget diagnostic at
16:13:55 to prioritize the authorized CMC/Donate artifact work. It banked 29 of 246
physical proofs, covering 35 of 264 aliases, all from the PAY arm. No observed prefix
target failed, but 217 physical proofs / 229 aliases remain unproved and there is no
completed base-arm recovery result. Classification is
`INCOMPLETE_NOT_A_RECOVERY_FAILURE`, pass=null. No full comparator ran. All original
inputs, checksums, logs and partials remain preserved; do not restart this as filler.
Even a later complete recovery result would not erase the independent held-out
quality or branching failures above.

The sole current engine is CMC Burn's ALONE recommend scout, under root ownership.
Continue its settings → scout → canonicalfast generation → A/B/artifact/GT adoption
workflow. Orchard remains an unfinished source repair to resume with an attributed,
sound folding strategy after that priority, without accepting its current losses.
The broad root goal stays active; retired H/S owner 6 must not resume automatically.

The [companion JSON](orchard-recovery-blockers-20261214-codex.json) contains the
actual comparison summaries, fold receipts, partial-proof classification and SHA256
of every source evidence file. Detailed historical mechanisms remain in the
Orchard branch's `docs/design/orchard-deck-slowdown-recovery.md` and
`logs/orchard-recover/handoff20-codex.md`.

## Diagnostic preparation under root ownership

Root is preparing an unapplied diagnostic-only patch in
`build/scratch/orchard-fold-path-preparation-20261214/` against source407fe5c3.
It will count completed-list eligibility, foreign/observed context rejection,
route/hand/key/full-plan matching, and the same-state matching path under the
existing census flags. It must leave the proof guards, candidate decisions and
existing census formats unchanged. No engine/compiler may run beside CMC's ALONE
phase. Preparation is not a tested source change or an attributed explanation.
Before eventual use: apply on a private forward branch, build via build.sh under
whole-session protection, compare diagnostic OFF/ON win turns/digests/units on
representative frozen physical games, then inspect path counts. Do not restart the
retired optional d8 proof or repeat a large unchanged quality batch as a substitute.

Preparation R3 completed apply-check17:54. The [unapplied patch](orchard-fold-path-diagnostic-20261214-codex.patch)
has SHA256 `6048f847e42c52b32099fb24afb0c3f90accea6f2c77d2d6b9916b8efbc671ea` against original TurnSolver.cpp
SHA256 `9a35e6aa5dae303610416c43d993ffac022ce0474d54937cb294a196e14bd1dd` (source407fe5c3).
It adds33 path counters under existing census flags; route and same-state context
rejections each distinguish foreign from observed-metadata declines. The broader
foreign-family details are nonexclusive and include all consumers of the shared
proof context, so do not attribute them to a specific fold without the local counters.
All original proof guards and old census output formats remain present. Static
diff review and `git apply --check` passed; source407 and CMC sourcec9 remain
unchanged. No compile, OFF/ON behavior parity or runtime cause has been established.
R1/R2 preparations remain preserved; use trackedR3 after the active CMC priority.
