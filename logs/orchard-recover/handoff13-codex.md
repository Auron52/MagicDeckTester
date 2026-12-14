# H/S recovery handoff13 — 2026-12-14 12:04 UTC

This is the CURRENT handoff, superseding handoff12 historical live states.
The same recovery objective is UNFINISHED. Root explicitly ordered this owner to
finish the audit/checkpoint and stop under the250K handoff trigger/400K ceiling;
reported goal usage2,249,567 at12:01 was already overdue. Root remains active and
owns oversight until appointing a fresh same-type Codex owner. Do not mark the
objective complete or start a blind retry. No engine is running for H/S now.

## Objective, authority and ownership

Work ONLY `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`,
branch `wip/orchard-recover-claude`. Root owns PRIMARY/Triple/integration/landing;
CG owns its branch. Do not edit their trees, shared headers during their freezes,
GT, deck/card inputs or generators. Own WIP checkpoints may be pushed explicitly:
`git push origin HEAD:refs/heads/wip/orchard-recover-claude`.

New owner must read rootCLAUDE.md, applicable authoritative `.claude/skills/`
(mtg-ai,mtg-rules,coding-conventions,regression-testing,heuristic-optimization),
THIS FULL handoff and docs/design/orchard-deck-slowdown-recovery.md; record takeover,
create/resume the SAME concrete Codex goal and verify own timers/standby before
substantive work. Root/standby arrange continuity; do not recursively spawn.

Goal: validate sound Orchard folds and OFF lossy trial, recover EVERY searched
slower game at d8/b0, prove each deck heldout ALL net<=0 AND turnsum<=0 (+1 fails),
zero-extra-branches target, then deliver reviewable recovery. No GT acceptance to
hide loss; unit/PGO/partial progress never establishes quality/performance success.
Latest scope: existing explicit gates only; no speculative optimization.

## Frozen source and completed correctness/build evidence

Production428a91ec765f6a4176fa6024c6ee105dcd08088c;
HEAD:src407fe5c34a3f380e7aff756bad08d78589b62728 FROZEN, verified12:03.
Pre-handoff HEAD6b82e27644b807888385891e1b0c19a2ab611d40; only this ledger changes.
S below is `/workspaces/MagicDeckTester/build/scratch/claude-orchard`.

- Required381b350f9 Reclamation fix consumed via438c8a8cf: real Orchard sweep
  after bank fold/before each Reclamation untap plus final own-end-step sweep.
- Common correctness repair17190838e+428a91ec7: completed served copies folded
  AFTER all axes and raw positional memo; raw caches UNFOLDED; ordinary hand/
  noBP/noinstalledframe domain; static/runtime rejection and per-trial audited
  receipts; seven-family lazy standdown; all foreign/DVS dirty/search pointers
  declined. No exception abort. Actual proof work remains charged.
- Fixture-only5a2af9f48 preserves original legal payer decline board and uses a
  constrained exercised board; earlier approved SoulWarden/no-dredge fixtures
  retained. No production change for fixture failures. Failed evidence retained.
- Focused PASS11/11cases1043assertions06:39:57; FULL PASS4913/4913cases,
  3,861,832assertions06:42:41, all4shardsrc0.
- S/mtg-test-codex23 SHA256
  bfdfdda9e9e5f3a3e197a73c84c77c9b6fdef6d41bb88ca8866af77c2470d46d.
- Fresh official PGO all3stages PASS/DONErc0 at10:58:14. Instrumented37/37,
  official96game training, profile-use/LTO+analyzer. Training not heldout evidence.
- Immutable S/mtg-codex23-pgo SHA256
  5d7b6af5bbdb21a4fa785d49c9906081b9aca2cab2d56cab381420e72c7e9eb7,
  25,280,952bytes. S/codex23-freeze.json pins source/tests/binaries/status.
- Old reference heldout10jobs4575games DONErc0/full unique coverage PASS10:24;
  S/codex23-old-ho-coverage.json; immutable S/codex22-old-ho/w and S/mtg-old.
  NEVER remove orchard-old-claude; old census/reference still needs it.

## Exact current validation evidence — incomplete, no PASS

Original immutable S/codex22-validation.json62jobs23,545games:
40heldout18,300 +22tier5,245. SHA256
ab2b60e420e274cc2238cc95033bc457a19c4701fd7d9a4bd6a2b4f4d4cf16af.
All original job objects/settings/weights unchanged; sound defaultsON/lossyOFF.

Four attempts, all artifacts preserved:
1. S/codex22-ho,32workers: existing18GiB RSS watchdog self-aborted137 at11:10:29,
   rss18.03GiB. Two complete75game Hinata2HG base/nr jobs retained.
2. S/codex23-validation-r1,24workers: same watchdog self-aborted13711:22:06,
   one more75game Hinata2HG ns job retained. RSS-only scaling failed.
3. S/codex23-validation-r2,16workers: actual10min heartbeat16/16busy, but
   committed RSS+VmSwap peaked28,686,168KiB (27.36GiB). Root invoked existing
   USER resource-management authority ('I give you authority to do what is most
   appropriate here') and ordered stop ONLY8388. Exactpidfd SIGTERM11:35:59;
   r2/termination.json records RSS17,134,972KiB+swap11,350,764KiB, hostavailable
   450,140KiB/swapfree6,136,364KiB. DONErc-15; Hinata base150games retained.
4. S/codex23-validation-r3: root-reviewed8worker guarded --resume FIRSTlaunch,
   wrapper15371/engine17654 admitted11:48:06. Actual full32CPU affinity,
   unchanged binary/flags/18GiB RSS guard and default cache derivation.
   R3 ended via intended detached RESOURCE_GUARD PROCESS_RSS_PLUS_SWAP11:57:40,
   DONErc-15 at11:57:41, NOT IDE reload loss. guard-stop.json/result.json prove
   exactchildpidfdSIGTERM at15,014,596KiB RSS+swap (swap0), healthy hostavailable
   5,761,120KiB/swapfree24,613,328KiB. Two150game Hinata nr/pay jobs retained.
   Stop was9m34 after launch, BEFORE actual10min heartbeat; do not claim R3
   ten-minute utilisation. Detached guard survived IDE reload and worked.

CURRENT audit S/codex23-handoff13-audit/coverage.json hashes all4attempt artifacts,
wholewins/receipts, partial records and oldb17 files. Exact6wholejobs675games:
- Hinata2HG base/nr/ns:75each, .wins SHA547da413204c89b554c966f816010a7c6ca1c23ed7c7ead7263d15911d0439ec,
  digest7467bc6bede118fc/units4,664,242 each.
- Hinata base/nr/pay:150each, all full unique0..149. Base digesteb040be9a9921125,
  units15,343,054; nr digest947a75e517da31d8/units15,330,695;
  pay digest54e33334ea122078/units15,666,613. Exact per-file hashes in audit.
- R3 checksum partials: nr150/pay150 already included in wholejobs; additionally
  incomplete Hinata2HG pay74, Hinata ns149, Hinata smoke s1001 74 =297 unique
  additional records. ALL597records checksum valid, gi/seed/ceiling checked,
  no torn/invalid/conflicted records. Completed nr/pay partials reproduce full
  .wins turns, case-digest fold and units totals exactly.
- Partial identity/ceiling acceptance remains ENGINE-authoritative on next
  --resume. Do not manually invent wins or treat these records as a quality gate.
  BatchPartial.Record persists turn/digest/units/ms, NOT CPU/provider diagnostics;
  no completeCPU/performance/census claim from prefills without exact receipts.
- Remaining whole-job manifest:56jobs22,870games, exact original job objects:
  S/codex23-handoff13-audit/remaining-manifest.json SHA256
  f3d05ff0c97083a7b62afff5e43e252d7df398a4b4f293e5d4ee7c96d7947b2d.
  If engine accepts all297partials, new work22,573games; original physical coverage
  still requires whole56job reductions. NO engine/automatic retry now.

## Next memory work — root explicitly holds launch

Root12:01: 'Need materially revised memory strategy or concrete cache attribution
before next run.' Do NOT rerun eight workers unchanged merely because297records
were banked. No new source/cache flags without demonstrated cause/review.

Review files: S/codex23-validation-next-review/strategy.md, run_guarded.py,
guard-selftest.json. Reviewed guard: childRSS+VmSwap>=14GiB OR hostswap<8GiB OR
MemAvailable<1GiB twice; admission>=16GiBavailable/10GiBswapfree. Every2seconds,
exact own-child pidfd only, fail-closed on monitor error, missing/zombie handling.
Actual disposablechild15259 pidfdSIGTERM rc-15 test PASS, protectedPIDs unchanged.
Do not run current --launch again: it refuses existing immutable r3 directory.
Future attempt must use a NEW immutable directory and copy only needed partials,
preserving original hashes; --resume from FIRSTlaunch, engine verifies identity.
Keep a no-progress hold if a guarded attempt banks no additional physical games.

Bounded source findings, NOT heap attribution:
- TurnSolver.cpp153152 function-local thread_local BpEnumEntry scratch is reset
  before NEW derivation and repopulated on uncached return153623; survives
  intervening cachehits/game boundaries; ClearPerGameCaches cannot reach it.
- Full materialized lazy t_ref150817 survives until another lazy reference call.
- Charged global planpool~1GiB/FSL0 cannot explain total27GiB. Small allocator
  default64MiB/thread likewise insufficient. Maps clear entries pergame while
  retaining bucket capacity; uncharged recursive/transient lists can coexist.
Questions for next owner: which retained/live allocations dominate actual hard
cells (Hinata gi14/129 recur in cap context)? Is scratch still alive across a game
or cachehit when no caller can read it? Can physical memory be released WITHOUT
changing contents/order/pins/receipts or portable residency/work? No allocation
attribution/proof exists yet; do not claim a safe fix from the comments alone.

## Remaining explicit gates and prepared commands

1. Complete original physical heldout/tier union under reviewed safe continuation.
   Do not modify original manifest/settings or reduce coverage. Retain all slower
   rows and explicit known old unscored Hinata d3s30001gi1; no other missing cells.
2. Only after strict complete disjoint62job/23,545game union, run:
   `python3 $S/compare_codex22.py UNION/w $S/codex22-old-ho/w`
   `python3 $S/compare_codex22_tier.py UNION/w`
   Heldout comparator exits1 if either deck base-old ALL net>0 ORturnsum>0.
   Existing r2/assemble.py is OUTDATED host geometry; adapt/audit it before use.
3. Separate fresh attributed census: codex22-census-partitions.json,
   codex22-census-run.py, compare_codex22_census.py. Eight partitions,30physical
   games x4arms. Fresh full counters/footers required; no prefills as census proof.
4. prepare_codex22_d8.py consumes all3fresh slowerJSONs; codex22-d8-run.py and
   compare_codex22_d8.py require current-source exact d8/b0/ignoreprofile, no
   abandonment, turn<=minimum reference alias. EVERY searched slower must recover.
   Legacy duplicate guard checking /proc3596487 is now OBSOLETE because that old
   process vanished; update physical receipt classification explicitly, never
   silently interpret missing old process as successful proof or restart b17.
5. Integration root-owned: extend proof foreign-context guards for new Triple
   upkeep-response/native-priority and audit additional nativeexile/OWM source
   flags absent here. Current isolated unitPASS does not certify combined source.
   Root combined tests currently under root fixture repair; no H/S edits there.

## IDE reload, old process loss and continuity

User reloaded VSCode around11:52. Detached R3guard/timers survived; attached
waiters/old terminal simulations did not. Old b17engine3596487/launcher3593345 and
unrelated2688203 absent, no normal exit/finalgi23 receipt. Root/owner did not
signal them. Classify b17 UNKNOWN_IDE_SESSION_LOSS, NOT PASS/FAIL/CANCELLED.
S/val/new_d8b0.out/.err/.json and val/newd8w two completedcases all hashed in audit.
Last stderr19.83h1/2busy Hinata seed2025/globalgi23 RUNNING, no finalwin. Never
restart obsolete b17 merely to recreate a missing process; current407 proof remains.

Primary detached timers4093355(owner30m)/4093356(separate2h) alive after reload.
Actual owner12:02:56.109227 verified log AND rearmed observer; old jobs correctly
showedEXITED. Next owner12:32:56 AND separate2h12:32:56. New observer24329/
session85909 actualSELFTEST+READY12:01:37; toolattached and may die on owner
interruption, so replacement must verify/rearm. Dynamic config
S/codex23-active-jobs.json now retires vanished/finished jobs; no active engine.
Timer script S/codex23-owner-timer.py; logs codex23-owner30m.jsonl/owner2h.jsonl.
No completion waiter needed for already-finished R3; future long process needs
verified READY completion waiter. Old session40228/15430 lost on IDE reload.

Shared same-type standby /root/continuity_backup acknowledged access/coverage;
detached4095203 alive, new verified observer cell2/session71843/PID24160 after
reload. Actual11:48:58 ownership, next12:13:57/separate13:07. Root active oversees
handoff until replacement. No recursive spawn. No verified closed-host wakeup.
Agent interruption/IDE reload can kill attached jobs; detached start_new_session
survives observed interruption/reload, but never promise closed-host continuation.
