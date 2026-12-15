# Orchard PlainPlan closure decision

Read-only Codex review, 2026-12-15 15:29 UTC. This supplements the private
observer feasibility review in `orchard-hint-isolation-codex`; it does not
authorize or implement observer transport. The inspected private checkout is
clean at 64cd78f30, source tree f36cebff8f78a8f0074a6a963f817ec204e8e532.
`src/ai/TurnSolver.cpp` SHA256 is
3445538b7e935ba744fc12d6f0b2532cac8097940b9b119d2cf7cbc72601c98d;
`src/ai/TurnSolver.h` is
0343441d6d3c43314ba23422f8de4d2836bddc4099bb57306c9a400524ffd3e4.
All line numbers below refer to that source. No compiler, simulator, source
mutation, observer copy, or new counter experiment was run beside Donate.

## Decision

Keep the Orchard fold inactive in these foreign contexts. The bounded review
excludes several direct writer paths, but does not establish the complete
accepted-and-rejected-trial closure required for activation. The remaining
surface includes general spell resolution, nested continuation enumeration,
provider callbacks, and escaping caches. It is not a small continuation-scope
parking repair. Stop this activation route at its documented proof boundary;
another counter build or a guard relaxation is not the next stage.

The completed candidate still has ready0/68601 for each consumer. Its tests and
controls establish no new fold admission or performance benefit. The historical
held-out Hinata regression also remains an independent adoption blocker.

## Direct paths narrowed by this review

| Path | Source condition and conclusion |
| --- | --- |
| Pre-combat tail to SimulateCombat | PlainPlan104728 rejects `pre && MayDeferToPostCombat()`. The corresponding split in ApplyPlanDirect82171 is excluded for the original admitted plan. |
| Outer targeted continuation / NoteContPending83790 | PlainPlan fixes bp_choice=-1, bp_at=0, bp_all=false, bp_pre empty. The outer lambda's seen_before83610 is -1 and eligible83623 is false. Its targeted-list branch cannot execute. This says nothing about separately derived nested plans. |
| Outer scoped/all latent records83662..83685 | Both require seen_before > bp_at. For the original plan this is -1 > 0, false. |
| Outer canon-drop latent record84070..84079 | Requires seen_before>=0, false for the original plan even when a base canon is resolved. |
| Main site-9 reopen latent record91507 | Enclosing block91455 requires plan.bp_choice>=0, excluded. |
| Deferred site-9 latent record91862 | s9d_on91726 already requires plan.bp_choice>=0; excluded independently of bp_seen. Context also excludes the incoming nonzero M2 counter; the ordinary original bp_seen starts at zero. |
| Direct sac-fodder latent while deriving a BP list | BpDeriveContinuationList152015 increments g_bp_enum_depth before enumeration. SfmWaveDropHere39088 requires depth zero, excluding the direct subset-drop call99898 at that depth. |
| Enumeration-memo sfm replay in that same derivation | Both memo entry paths require g_bp_enum_depth==0 (M1 123071, M2 123396). At the BP derivation's positive depth they bypass the cache, so the replay sites123220/123508 cannot be assumed reachable merely because SfmWaveLatent lacks its own depth test. |

These are source precondition arguments, not runtime coverage or a proof of the
whole transitive application graph. In particular they do not demonstrate that
all DVS payload writers or continuation events are unreachable from nested
callbacks.

## Concrete escaping-cache boundary

A plain base can still invoke `BpUnbranchedCanon` at84065. Its base-slot route
159938 permits bp_choice<0, depth zero and a qualifying BpBaseCanon setting;
it calls BpCanonFront154100. That helper may read a full/front entry and replay
its charged side effects, or derive and store a front entry154258. No statement
that a breakpoint branch is accepted by the final Orchard proof is needed for
these calls: the proof's Context/NoBreakpoint check is after ApplyPlanDirect
returns104755. A runtime-rejected trial therefore still needs the escape audit.
This is a possible source route, not a newly measured corrupt cache entry.

There is an additional base-plan list access at83715..83730: class_on,
bp_choice<0, !bp_all, bp_wave0 and the ordinary depth/mode guards can ask
BpEnumEntryFor for a complete list. PlainPlan does not itself reject bp_wave0.
A complete classification must show which callers can supply that field and
whether PlanOpensBreakpoint rejects before this access; a final runtime decline
is not an early exclusion.

BpSideBegin/End/Replay152918..152942 carry max-dropped, condemnation, truncation
and budget-bind observations. They are not a DVS payload journal or a rollback
of line-cache provenance. Real work and budget charges must remain charged.
The existing Receipts104625 restores scalar/apply outputs; it neither copies
the four DVS payloads nor proves escaped cache entries independent of them.

## Why the remaining closure is wider than the local lambda

PlainPlan checks the action kind, original hand index, staging, convoke and
several continuation fields. It does not restrict CastFromHand to a closed
card/effect set, and does not set every other Plan field to its default. The
body contains recursive std::function callbacks for casting, ripple, cycle
chains and trailing actions, plus virtual provider choices. For example, the
legacy dig entry91974 depends on horizon_leaf/dig_choice and the provider;
PlainPlan alone is not a proof that this path is disabled.

The named line-search functions have no direct invocation in the inspected
ApplyPlanDirect body. That is insufficient to close callbacks, function
objects, virtual dispatch, nested derivations, destructors, or memo replay.
The private review's writer inventory still applies: LocalFslMemoHit131205,
DvsRecordDirtyKeys131224, DvsDirty136440 and its local FSLineCache maps,
NoteContPending47417/83790, and searched-M2 latent provenance replay.

No actual caller-payload corruption was demonstrated. Equally, no complete
read-only closure was established. Treating either absence of a direct search
call or a post-apply rejection as that proof would overstate this review.

## Work disposition

Preserve the existing candidate and evidence. Do not apply a private-copy
owner, null incoming guards, relax apply/BP/rollout guards, or run another
activation benchmark on these findings. A future restart needs either a closed
transitive callback/cache proof with exact supported inputs, or a separately
designed complete observer-result and cache-isolation subsystem with a cost
argument. Neither has been produced here. Donate's already-authorized scout
remains the sole large run; Triple's separately prepared memory diagnosis can
be considered after that run releases the machine.

Syntax-parser tooling was attempted only under BUILD scratch. The host has no
pip/parser modules and the official-PyPI request failed with network unreachable;
no package was installed. This report relies on the cited manual source reads,
not a compiler/type-resolved call graph or a parser claim.
