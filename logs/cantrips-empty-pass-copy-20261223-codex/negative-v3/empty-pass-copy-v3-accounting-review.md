# Empty-Pass v3 accounting: independent verification review

**Fixture isolation defect is source-supported; the specific14 accounting/read failures remain UNCLASSIFIED until actual same-mode and fresh-epoch controls run.** This is not permission to discard mismatches. Reviewed PRIVATE `fc09e6684196e265cf9c51fe4236f9f002fcc8ea`, source `0d6f1ca852c74e97bffcdbdfc79a9a2795a8b913`, test `e3a90830` (full tree pinned in JSON), and the retained `empty-pass-copy-v3-copy-equivalence.log`. Reviewer launched no build, test, engine, sampler or source/git mutation. ROOT owns the diagnostic and further implementation.

The actual v3 log has998assertions:984PASS/14FAIL. Failing cells are unlimited-budget normal and held-Bolt variants in both main phases; failures concern work/priced counts and budget/combat read counts. Ordered plans/scripts and full replayed endpoint comparisons did not fail. The normal variant price difference is44698−26243=18455 in both phases, exactly workctr::kEnumCall's price. Held-Bolt differences are232699−92722=139977 in M2 and214244−92722=121522 in M1. Those larger differences are **not** explained by a single enum event; require the actual per-kind and A/A evidence.

## Cache-history mechanism

EnumerateMainPreparationForTest at168247 creates DecisionBudgetScope and calls the main enumerator. DecisionBudgetScope at4638 changes the root budget/open/turn context and restores it on exit; it never increments g_decision_epoch. ClearPerGameCaches at130780 resets the documented game caches/work counters but does not clear prepplymemo::Map or Order. These two prep-ply caches at128339–128360 clear lazily only when their saved epoch differs from g_decision_epoch (or they reach a cap).

The v3 fixture's new search_window(1) plus live MainContinuationScope activates the production prep-ply path. MainPreparationPlans::emit_point at130015–130045 consults prepplymemo::Order; a hit supplies the ordering keys and skips `base(child,...)`. A first original-copy run can fill this cache; the next borrowed run can read it under the unchanged epoch even after ClearPerGameCaches reset every measured work count. A hit can therefore produce identical ordered plans while doing fewer enumerations and reads. PrepPlyMerge's Map can similarly retain a chosen continuation across direct fixture runs. Source inspection supports this mechanism; it does not prove that every observed delta came from it or exclude a storage bug.

The original comparison also performs endpoint replay between fixture cells. That replay can fill decision-scoped prep maps under the same standing epoch. A/A controls must preserve this existing order when reproducing the failure, then independent-run isolation must remove it deliberately.

## Recommended isolation and small proof

ROOT's proposed free test-only `BeginMainPreparationDecisionForTest()` beside the existing storage override is appropriate if its sole action is `++g_decision_epoch`. Call once per independent run after ClearPerGameCaches and before enumeration. Advance monotonically; do not restore or reuse the previous epoch. This mimics the real decision driver's memo boundary while keeping observer depth, cache caps, provider flags and production enumerator semantics unchanged. Leave the existing EnumerateMainPreparationForTest contract intact. Record/assert DecisionEpoch before and after the seam. The runtime source change is a test seam only; no production callsite should invoke it.

The strongest small sequence is:

1. Preserve v3 as negative. Under its original reset procedure, compare original-copy A→A and borrowed B→B, logging epoch, each work kind, priced sum, read counts and borrowed hits. A/A repeating the original delta proves that storage selection alone cannot explain it, but does not establish full attribution.
2. At normal observer depth, freshen the epoch separately for A1,A2,B1,B2. Require A1=A2 and B1=B2, then A=B and reversed-order B=A. Keep all existing assertions and require actual borrowed hits. A normal unlimited paid-Opt case is the smallest18455 witness; include the held-Bolt case to explain the larger deltas.
3. Run the existing24-configuration matrix with the same fresh-decision treatment, retaining both main phases, finite budgets, full ordered Plan/script values and complete endpoint states. Read counters inside each run before teardown. Do not replace equality with relaxed tolerances or remove failed counter fields.

If controls leave any delta, preserve it and inspect per-kind work, prep order/cache hits/base-call counts, budget binding and memo warming before deciding it is benign. A source-supported hypothesis plus matching plans is insufficient to certify exact accounting or finite-budget whole-game quality.

## ObserverIsolationScope is a useful diagnostic, with limits

A separate OUTERMOST ObserverIsolationScope per run assigns a unique high-bit decision epoch (168539), so prep Map/Order are lazily cold for each run. One scope around both runs, or nested scopes, does not isolate them: nesting is intentionally a no-op. Capture measured work before destruction because the scope restores saved game/decision/work counters on exit. Clear/reset ordering also matters; do not run a game-cache reset inside an observer and assume every generation counter is restored.

Observer mode has an additional context: ObserverBpRetain at168482 becomes true at observer depth and switches both the real BP-cache cap (161619) and priced-shadow cap (161574) to ObserverBpCap, normally262144 rather than normal8192. No evidence says the small fixture reaches either cap, and the cache contract intends legal answers to remain identical, but observer-only equality is not automatically normal-context accounting evidence. Use the normal-depth fresh-epoch seam for the final claim.

Separate pre-existing concern: ObserverIsolationScope's stash/swap and PerGameCacheDigestForTest omit prep Map/Order. If an observer accesses them, its unique epoch clears the outer prep cache instead of stashing it; after restoring the outer epoch, the next outer access clears the observer entries and cannot recover the old contents. This contradicts the broad “restore every cache” promise for those memos. Actual play/accounting impact is unmeasured; it is outside the empty-Pass storage optimization and should be recorded as a separate isolation follow-up, not silently repaired in this change or used to excuse v3.

The prior implementation static pass is preserved as a source review, not a functional certificate. Current storage equivalence, full functional qualification, fresh PGO and fixed1,700cost remain ROOT's work. No savings estimate or adoption claim is made.

Reviewer `/root/cantrips_profile_review`; ROOT acknowledged backup/source/runtime owner. Narrow goal active before inspection; verified active-cell48 timer armed06:18:18UTC/due06:43:18UTC, retired on delivery. No new reference scan: latest actual scanner349139/session1509 exited0 after224checkouts, reported protected references during the preceding review; this task changed no references. Earlier review files remain unchanged.
