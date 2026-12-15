# Orchard private observer feasibility review

Codex owner /root/orchard_r4_counter_verdict; parent Codex /root is the active
same-type backup. Read-only source review requested after the completed R2
59-counter experiment. Source f36cebff8f78a8f0074a6a963f817ec204e8e532,
tests35e3cffe8f8f8f3647428c3ed2f5a19a6fac635b, scripts6d493934546fa23fb797f7ca455aa5498e07c348
remain frozen. No observer-isolation implementation, compiler, engine, or new
runtime measurement was made for this review. Line numbers below refer to f36.

## Verdict

A targeted owner for private copies is mechanically plausible, but copying the
four incoming DVS containers and comparing terminal boards is insufficient.
Those containers participate in dependency propagation and cache invalidation,
not just audit recording. Complete output comparison, owned-frame recognition,
and a closed audit of escaping memo effects would be required before activation.
This is a new proof subsystem rather than a small extension to hint parking.
The present evidence does not justify implementing or building it next.

The measured result remains ready0/68601 for each consumer. Of137202 rejected
context calls,28922 are OTHER; all28922 have ContPendScope,27722 also have each
DVS pointer. The counters overlap and do not rule out other simultaneous guards.
Private ContPendScope alone can expose at most1200 of those original context
calls (<0.875%), possiblyzero. Even perfect handling of all OTHER calls leaves
the observed apply/BP/rollout classes unsupported. No activation, speed, quality,
or adoption claim follows from a possible new private owner.

## Read, write, and lifetime inventory

* Definitions39119..39130: dirty is vector<Key>; metadata is vector<DvsNodeMeta>
  with mlt/complete/cutoff; keys and hard_keys are unordered_set<Key>. Key holds
  two64-bit words (TranspositionTable.h:62). Null hard_keys means every dirty
  membership hit is hard, so replacing a null input with an empty set changes
  semantics. Null metadata is a supported production mode.
* FullSearchLine140365..140405 owns local dirty/meta/keys/hard_keys and installs
  their addresses during its first recursive suppressed pass. It restores outer
  pointers after that call returns, before those local payloads are consumed.
  The separate cache handoff is consumed/cleared inside the recursive call;
  absence of that handoff therefore does not mean absence of DVS observers.
* LocalFslMemoHit131205..131221 READS keys/hard_keys membership and updates
  latent_hit, latent_n, hard_n, earliest latent turn, and pass minimum. Private
  payloads must start populated with identical memberships; clearing or using
  fresh empty containers can suppress inherited dependencies.
* DvsRecordDirtyKeys131224..131245 appends an ordered key/key_win pair and inserts
  four derived identities in keys and, conditionally, hard_keys. Sequence and
  multiplicity matter for the vector even though set insertion is idempotent.
* FSLineWin's local DvsDirty destructor136440..136485 appends corresponding
  metadata and also writes its FSLineCache's dvs_dirty, dvs_dirty_hard,
  dvs_clean_tail, and dvs_apply_skip maps. Metadata completeness depends on real
  truncation, budget-bind, horizon-exit, and work-limit observations. A trial must
  not refund any of them to make its metadata look complete.
* DvsMltFrame133802 starts a private node minimum and folds it into its parent on
  destruction. DvsPassLmtScope39097 restores the outer pass minimum. All nested
  destructors must finish before trial output is captured and before private
  containers or pointers are destroyed/restored.
* FslEraseDirty139870..139908 consumes vector pairs and metadata in lockstep.
  Complete/earliest/cutoff fields determine whether a first-pass answer is kept
  or erased before pass2; derived provisional/hint entries are erased together.
  Missing provenance or misaligned metadata can retain an invalid cache answer.
* ContPendScope47406 owns n/nest/prev. NoteContPending47417 increments only the
  current scope at its matching rollout nest. Its observed production call83790
  follows a continuation-entry rv_more read; RevContWaves and host loops use the
  count to decide whether more package waves exist. A private scope must retain
  the same matching-nest behavior, not discard or blindly forward the event.
  The incoming parent chain and all its payloads must remain untouched.

These are the complete direct references to the four DVS pointers found in this
translation unit, including the existing unit probes and strict foreign guards.
That inventory does not close every indirect call from plan application.

## What a future narrow design would have to prove

1. Copy each nonnull incoming payload before publishing any trial pointer;
   preserve the input null pattern and alias graph (keys/hard_keys have the same
   type and could alias). Fail closed on unsupported shapes or mismatched
   key-pair/meta lengths. Never mutate or move the caller's objects or nodes.
2. Install only pointers owned by that one trial, plus an explicitly private
   ContPendScope chain. Keep the current hint-map/previous-map isolation. Each
   Context operation and whole Apply trial needs a fresh owner; every accepted,
   static rejection, runtime rejection, lethal return, nested owner, and sibling
   must unwind in the same order. No wholesale ThreadState save/restore.
3. Existing Context104588 and ForeignContext104539 reject every nonnull DVS and
   continuation pointer. Installing copies alone therefore still declines.
   An internal owner-aware context path would have to recognize only the exact
   live owner's addresses, while all public/direct paths and every unrelated
   foreign guard remain strict. Do not null or widen apply/BP/rollout guards.
4. Apply104743 returns optional<GameState> and calls Context after application;
   current folds104881/104975 cache only that board. A future result must carry a
   separate exact observer outcome. Incoming context equality and output
   equality are different obligations: legitimate output may differ from the
   input but must agree between the two compared plans. Full ordered vector and
   metadata fields, exact set membership, continuation output/ownership,
   latent_hit/n/hard_n/min/pass_min, and unchanged semantic modes are the minimum
   known outcome. A hash alone is not equality.
5. Capture AFTER nested execution/destructors have completed, but BEFORE
   orchardproof::Receipts104625 restores latent scalar outputs and before the
   private owner restores pointers. The current return shape cannot expose that
   outcome without a deliberate refactor. Never restore computational work,
   budgets, truncation, condemnation, bind, or horizon-exit charges.
6. A/B/A and repeated-sibling trials must begin with identical populated inputs,
   including distinct dirty/hard memberships, ordered duplicate pairs, metadata,
   and a populated continuation parent. Assert original pointer/node/payload
   identity after all returns, and positive actual work. Test matching and
   mismatching nests, private nested destructors, runtime BP rejection with an
   actual rv_more read, and every still-unsupported guard combination. Add a
   negative pair whose boards agree but observer outcomes differ.

Equal trial outcomes would still require explaining how keeping one plan
preserves later aggregate observer behavior. In particular, ordered duplicate
records and non-idempotent continuation increments cannot simply be called
irrelevant because both executions reach the same board.

## Escaping state and unresolved proof boundary

DvsDirty writes the local line cache in addition to four pointer payloads.
FSLineCache128853 explicitly deletes copying: its entries own pool charges and
its hand-written move avoids double refunds. Copying that whole cache, dropping
it, or restoring its charge counters is not a safe observer shortcut.
Searched-M2 entries also carry dvs_latent/dvs_hard; ReplaySearchedM2Latent131194
replays that provenance. Game-line first-pass tags and dirty local memo reads
have related replay logic. These mechanisms show what a closed escape audit
must account for; they do not establish a newly demonstrated defect.

The inspected ApplyPlanDirect span has no direct FSLineWin, FullSearchLine, or
SolveWithLookahead call by those names. Its breakpoint callback does read/build
a continuation cache before a runtime proof can reject the trial. The transitive
helper/callback closure has not been proven unable to reach a line-cache writer,
nor has every escaped cache entry been proven independent of private provenance.
Do not claim either actual corruption or safety from this unresolved path.
Unknown request/payment/effect/observer frames remain rejected by ForeignContext
and ObservedResolutionContext125704; zero OTHER-unattributed does not certify
their absence. A new owner must not turn into a general observer bypass.

The cheaper possible boundary is to prove that every accepted PlainPlan trial
can only read these incoming DVS memberships and has no escaping observer/cache
write; rejected trials still require safe unwind. That would need the closed
call audit first. Journals or copy-on-write overlays are additional mechanisms,
not already-proven alternatives to copying.

## Copy cost, without an invented measurement

Let D/M/K/H be the current sizes of dirty/meta/keys/hard_keys. One full input copy
requires O(D+M+K+H) element work and at least
16D + sizeof(DvsNodeMeta)M +16(K+H) payload bytes, plus unordered-set node/bucket
storage and allocation overhead. Equality adds another linear pass; output
appends and nested copies add more. On a typical64-bit ABI metadata may occupy
12bytes, but no new compiler was run to measure this platform's layout.

For illustration only,1000 distinct dirty node pairs with1000 metadata entries
and4000 entries in each set have about172000 raw payload bytes using12-byte
metadata, before thousands of hash-node allocations and bucket arrays. Real
duplicates and hard membership change that example. We have no measured input
sizes for the27722 observed DVS contexts, so no defensible aggregate time or RAM
number. Vector appends are not directly capped by the main cache entry cap;
copying accumulated history per trial could dominate the fold's benefit.
Caching the ordinary trial result avoids some repeated applies but cannot remove
the required fresh input baseline for each candidate trial.

Recommendation: preserve the completed candidate and exact zero-admission
verdict. Do not pay for another activation build on the current source evidence.
Any future implementation should start only after a separately reviewed closure
and cost argument identifies a small, owned observer surface. The old held-out
Hinata regression remains the adoption blocker regardless of these controls.

## Highest-yield next step under the unsticking priority

No more attribution build or continuation-only parking experiment. First finish
the existing Windows run, then make one bounded source decision: close the
accepted-PlainPlan application call graph against the named observer writers.
Start at PlainPlan104728, Apply104743, ApplyPlanDirect82159 and its body82210;
trace admitted cast-resolution/provider callbacks to LocalFslMemoHit131205,
DvsRecordDirtyKeys131224/DvsDirty136440, NoteContPending47417/83790, and escaping
memo stores. Classify each reachable path as accepted, statically rejected, or
runtime rejected, and record where observer writes/destructors happen before a
rejection. Include runtime-only negative tests; static classification alone is
not the proof boundary.

One concrete excluded branch is already known: ApplyPlanDirect's pre-combat
post-combat-tail split can invoke SimulateCombat, but PlainPlan rejects a
pre-combat provider with MayDeferToPostCombat. This exclusion does not prove the
remaining callback closure. No direct FSLineTail, FSLineWin, FullSearchLine,
SimulateToEnd, or SolveWithLookahead invocation was found in the inspected body;
virtual provider and effect callbacks remain the unresolved boundary.

If accepted paths are provably observer-read-only, review a narrowly owned
read-only transport with exact incoming identity and untouched caller payloads;
do not first pay for copying an entire pass's growing history. If actual observer
writes are reachable, require the complete result capsule and escaping-cache
proof described above before any source authorization. If that surface or its
cost cannot be bounded, stop pursuing this fold as an activation repair and
return the preserved zero-admission candidate to the parent for prioritization.
This is an explicit source decision with a stop condition, not another proposed
instrumented build or a claim that an observer bypass will work.

Accepted-path read-only behavior alone is insufficient: every invoked runtime
rejection must also be read-only, or be rejected before its first observer write.
Otherwise private write isolation remains necessary even when every successful
trial leaves observer payloads unchanged. No deferred rollback of caller writes.
