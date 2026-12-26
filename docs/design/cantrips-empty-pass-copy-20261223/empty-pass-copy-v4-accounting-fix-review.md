# Empty-Pass v4 accounting fix: independent static review

**STATICPASS_RUNTIME_PENDING; no required source or test fix found.** Reviewed PRIVATE `f5183f749`, source `b4549e20006f32cae7b3761d8cab79f10a596aa9`, test `26fbc49ab9331b418c210d96baacf512ccf4b318`, against `fc09e6684`. Exact commit/blob/diff and retained A/A evidence hashes are in the sibling JSON. The earlier static reviews and v3 negative remain unchanged. No v4 build, functional, whole-game, PGO or cost pass is claimed.

## Actual same-mode evidence

The completed unisolated A/A diagnostic retains source0d6f and applies a pinned diagnostic-only test patch to fc09. Its official build returned0, doctest case/outer launcher returned1, and its separate timer returned0; actual tool-exit receipts are stage-bound. The failed diagnostic remains negative, not a functional qualification. Its1142assertions comprise1116PASS/26FAIL: the original14 A→B failures recur, while12 newly added original-copy A→A work/priced/budget-read checks fail in the same four unlimited configurations.

The actual A→A prices reproduce44698→26243 in the normal variant for both phases,232699→92722 in held-Bolt M2, and214244→92722 in held-Bolt M1. Those match the corresponding A→B prices. All72 repeated-copy→borrow checks pass. The diagnostic patch adds three such fields per24configurations: **work, priced work, budget_reads**. It does not add A→A or repeated-A→B checks for combat/tutor reads or every other field. Accordingly this run establishes that the work/price/budget-read discrepancy reproduces without selecting the optimization. It does not independently establish every read-counter mismatch's cause. Original ordered Plan/script/full endpoint checks retain their pass in this failed diagnostic.

The retained diagnosis.json log and stage hashes match the files read by this review. The result supports the previously identified standing-epoch/prep-cache history mechanism. No accounting assertion was waived on that basis; fresh independent normal-context controls remain the correct final test.

## Fix suitability

The sole source addition sincefc09 is a free test-only `BeginMainPreparationDecisionForTest()` returning `++g_decision_epoch`. Its only references are the new fixture/declaration; no production callsite or legacy enumerator behavior is changed. The production empty-Pass optional-owned/borrowed storage code is byte-unchanged by this commit's source diff.

Each fixture run keeps ClearPerGameCaches, searched-play reset and original/borrow mode selection, then advances the normal decision epoch and asserts monotonicity plus the returned current epoch. Prep Map/Order therefore invalidate lazily for each independent run, as real decision-scoped caches expect. Epochs are not restored or reused. There is no ObserverIsolationScope, observer-depth change, special BP retention cap or loosened provider/search configuration.

The A0,A1,B0,B1,A2 sequence compares independent A/A, A/B, B/B and reversed B/A cases. Every old work/read/unit/searched-state/input-state equality remains; each comparison checks full ordered Plan values, independently owned script values/root stamps/control and replayed full GameState endpoint identity. Replay now clears game caches, starts a fresh normal epoch and sets the actual respective result's mode for each endpoint, preventing the prior loop's mode/history from contaminating the replay comparison. The original24configurations, real paid Opt stack/Gutter trigger, live one-turn search horizon, held Bolt, both main phases, finite/unlimited budgets and terminal/borrow-hit requirements remain present.

The seam changes memo boundaries only for tests that call it; no new heuristic, branch cap, gameplay mutation, pricing change or production epoch reset is introduced. The fresh source hash still requires the planned exact-source functional and PGO qualification. Runtime must verify that the stronger fixture actually passes every field and both mode orders; a remaining mismatch must be preserved and investigated.

## Limits and follow-up

A/A establishes a history confound for the added fields, not a whole-engine proof. The final fixture's execution is pending. Earlier specialized coverage limits (lazy/ply representation, Triad outstanding/pool-dominance, live index-carry/key-census, cold/unknown definition memos/nonzero library cursor) remain disclosed; this review neither fabricates those checks nor identifies a concrete new defect in them.

The separate pre-existing ObserverIsolationScope prep-cache completeness concern remains outside this optimization: prep Map/Order are not stashed/restored, so an observer touching them can discard an outer decision's warm prep cache. This v4 fix does not use observer mode or repair that concern. ROOT retains ownership of its separate follow-up and all runtime/source/publication work. No savings estimate or adoption/cost certificate is supplied.

Reviewer `/root/cantrips_profile_review`; ROOT acknowledged backup. Narrow goal active before inspection; active-cell57 timer verified06:24:49UTC/due06:49:49UTC and retired on delivery. Latest reference safety provenance is unchanged: actual PID349139/session1509 exit0 across224checkouts in the preceding review; no references were changed and no additional scanner was launched.
