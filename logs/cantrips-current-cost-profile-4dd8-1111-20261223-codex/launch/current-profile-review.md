# Current Cantrips profile: independent bounded optimization review

Status: **STATIC APPROVAL TO IMPLEMENT AND TEST ONE STORAGE CHANGE; all candidate compilation, execution, savings, PGO, cost and quality remain UNRUN.** Review owner `/root/cantrips_profile_review`; ROOT is source/runtime owner and acknowledged backup. Exact reviewed source is PRIVATE `4dd8bf680fc7fc145c44fbc91a11b02444cf7944`, test `e7b70effe5e71d21a5e631d2f7bded71c1d54d34`. Input byte hashes are in the sibling JSON. No source, runtime, git index, branch or references were changed.

Recommend removing the **GameState child copy only for an empty-stack Pass drawn from the existing complete main-preparation menu, at every DFS node**. Keep all existing AIEngine/GameEngine construction, ApplyUpkeepResponseStep(last=true), neutral scopes, work charging, hashes, census, duplicate/dominance bookkeeping, script construction and endpoint emission. This is storage reuse for an identity transition, with no provider, candidate, ordering, budget, mana or hand-policy change.

The proposed local shape at TurnSolver.cpp:130148 is:

```cpp
std::optional<GameState> child_storage;
const bool empty_pass = it->kind == RKind::Pass && node.state.stack.empty();
if (!empty_pass) { child_storage.emplace(node.state); }
GameState& child = empty_pass ? node.state : *child_storage;
```

The following existing code stays unchanged. In particular, keep the real AIEngine and GameEngine constructors and call ApplyUpkeepResponseStep rather than synthesizing a result. Add a test-only scoped override to run the original owning copy and proposed borrowed path against identical fixtures; no production environment lever is needed for this storage-only experiment. A debug/test assertion that the borrowed path returned Complete documents why it can never reach `pending.push_back({std::move(child), ...})`; do not allow a future NeedChoice path to move the current node accidentally.

## Why this targets the current profile

ROOT's three normal-zero bounded perf windows contain 633, 315 and 322 cycles:u samples, with no lost samples. MainPreparationPlans has 50.93%, 49.69% and 46.41% inclusive ancestry; GameState copy has 8.30%, 8.18% and 18.32% exclusive self; BuildSimKeyBase self is 9.15%, 8.18% and 10.98%; CollectActions self is 9.36%, 9.43% and 7.71%. These are three brief selected-game windows, not a whole-cohort cost attribution. Inclusive percentages overlap; none are summed or translated into a savings estimate.

The proposed root-only empty-Pass shortcut is withdrawn for Cantrips: MainPreparationLive at 128444 admits an empty stack only for miracle, native untapper or activated land-search work, none demonstrated in this native list. Current Cantrips main-preparation starts on a nonempty stack. After resolution, however, ApplyUpkeepResponseStep returns NeedChoice and the DFS can reach an empty-stack node whose Pass closes the endpoint. The broader storage change addresses precisely those endpoint copies. Frequency and actual saved copies are **unmeasured**; prove an optimized hit in a native paid cantrip fixture before claiming opportunity.

The existing count-only disposition draft does execute on sampled hot ancestry, but its removable provider-payload work is a small subset: the first report places TopDispositionPick under CollectUpkeepResponses at 1.13% inclusive. TopDispositionCandidates overall is 2.84%/3.71% across the first two windows and also includes actual resolution work that this draft retains. It remains a separate later candidate. The actual-upkeep singleton draft does not directly remove MainPreparationPlans work and adds a full menu on misses. Neither draft should be bundled with this change.

## Identity and lifetime argument

UpkeepPriority.h:363–365 returns Complete immediately when Pass sees an empty stack and `last=true`. This happens before GameEngine::PassUpkeepPriority, state-based actions, terminal checks, declaration-membership refresh, payment, trigger resolution, reveal/logging or any mutation. The same call on the borrowed node therefore leaves its gameplay state unchanged. Every other choice still receives a fresh owning state copy.

The unchanged Complete path copies `outstanding`, computes pool comparisons, hashes, performs dominance/duplicate handling and emits through const-state helpers. It never moves `child` into a pending node. Run-postponement replay is gated on NeedChoice and is not entered. Empty Pass remains in the same menu rank and iteration position. RankedUpkeepResponses preserves insertion order; Pass is first in the constructed menu and reverse traversal processes it last. After its endpoint emission and ordinary budget check, this popped node is discarded. Other pending siblings already own independent GameState/Library copies. The menu object itself remains alive through the iteration.

Do not make the earlier provisional suggestion to insert root_key into `completed`: the actual root-pass rejection at 130265 precedes completed.insert. Preserve this order verbatim. Root-pass, non-root endpoint, duplicate, unspent and terminal cases retain their existing distinct treatment.

## Side effects that must remain

AIEngine.cpp:1146–1152 initializes the supplied profile and sets the thread-local searched-play flag true. DefaultProfile at MulliganProfile.h:380 returns `{}`; GameEngine.cpp:28 only binds the AI reference. Keeping the existing constructors exactly avoids a change to the searched-play flag, including a depth-zero outer caller. Do not replace the current key with initial root_key, which was computed before this constructor and can observe a different searched flag.

Keep priority_key(child) and its MainPreparationContextScope. BuildBreakpointKey at157990 observes tutorpin reads; BuildSimKeyBase at130963–130964 updates workctr::kSimKey and combatpin::t_reads; library.front observes the same physical card through the index-carry sink; optional key census also has observations. Removing the hash would require a separate proof and is outside this recommendation.

Const hashing can fill Card::m_def via CardDatabase::LookupCached's atomic_ref (6768–6780). It does not assign Permanent::def_absent, which is nonmutable. Library's copy is deep and copies the logical live window (66–70); const front does not invalidate its seal, and RawAt identity digest access does not record a full-library read. Thus hashing the borrowed node can warm local m_def slots instead of slots on a discarded child, but Pass is last and the node then dies. Shared immutable script payload memo warming was shared even in the original copied state. No new shared mutable gameplay object is introduced. Cold-cache fixture comparisons must warm only local comparison copies, retaining every gameplay field and physical ID; never normalize def_absent or other state.

## Required adversarial validation

- Demonstrate a native paid Opt/Preordain/Ponder or Brainstorm stack resolving into an empty-stack Pass, then compare owning versus borrowed runs: complete ordered plans, scripts/ranks, terminal endpoints and lazy/ply representation where applicable. Require at least one borrowed hit; root-only tests would miss the intended opportunity.
- Include a wider empty-stack menu with a newly payable Bolt/MM/Probe response. Its response branches must still be copied, scored and emitted in the identical order; the final Pass alone may borrow. Include both main phases.
- Nonempty-stack Pass must retain a copy, including resolving lethal, self-death, delayed draw and Ring triggers. Pending placements/miracle/tutor choices must never qualify merely because another menu is narrow.
- Compare empty/terminal, root and non-root Pass, outstanding-mana/unspent drops, duplicate endpoints and pool-dominance paths; exercise applicable Triad cases because the implementation is generic. Retain normal full/human/unpruned regression qualification.
- At budget0 and tiny/normal finite budgets compare work units, truncation/depth, census children/by_kind/max_len/root_pass/complete/duplicate accounting, and budget-bound behavior. Preserve the existing end-of-child checks and all progress-census logic in place.
- Test initially false and true searched-play flags; active tutor/combat read witnesses, index-carry sink and key-census observations; cold/hot/unknown definition memos and nonzero library top cursor. Compare full state, scripts, RNG, events/logs and physical IDs. Cache repair on local comparison copies may cover m_def only.
- After functional/review approval, obtain fresh exact-source PGO and repeat the full fixed 1,700 cost comparison. Retain the completed 5.1622054x result as a negative. This review supplies no estimate toward the required roughly42% reduction and no quality, suite or adoption certificate.

No games, builds, samplers or source edits were launched by this reviewer. ROOT owns further implementation and publication. The narrow active-cell25-minute timer was armed and verified at05:42:08UTC, due06:07:08UTC, with ROOT backup; it is retired on delivery. No durable post-turn continuation is claimed.
