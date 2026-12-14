# Triple Triad and Orchard combined-source candidate

Root owns this isolated preparation tree; PRIMARY and both validation trees stay untouched.
Branch: `wip/triple-orchard-integration-codex`. Started from Triple
`982245335056bb1bb14100ce6583d96f8bb810e3`.

Frozen inputs against shared base `511b8c344c98aa413761e3bf7baa854b55973a15`:
- H/S `08c940aa7ece553b3662249fdedb3adda10fbfcd`, source407fe5c34.
- CG `e68d3d313e84527bd634ec88d2d346aa0dec53f4`, sourceb433dc86.

## Current stage: attempt2 build passed; focused fixtures failed, repair underway (12:06 UTC)

Official Release build via `./build.sh release -- --target mtg mtg-test` passed
11:48:10. Frozen source1160f9edc76625d77318a1be4b7061f28b261aa1 and
test25cc54a7bb6743d42831032a97a2211f20c1be68 produced immutable attempt2 engines:
`mtg` SHA bef46048e399240cf0789501a8c1da233f2bf562728492e8c53ea124688af2e6;
`mtg-test` SHA d0b17f55a4e36329e5c0fa6ce9b0fe15a122cce2d97044947a73f00410f20bae.
Focused228cases:220passed/8failed (19695/19729assertions). Full suite NOT RUN.
`rb/combined-source-20261214/attempt2/validation.json` is FAILED_INSPECT_LOGS;
logs and binaries are preserved. No combined gameplay/adoption result follows.

Seven failures are omitted search context in proof fixtures: default
`g_real_resolution=true` correctly triggers the new foreign-context guard.
GDB-only diagnostic setting it false made7/8failedcases pass; this is diagnostic,
not a default-source PASS. Root now adds local `RevealLogPause search` RAII scopes,
retaining the production guard and explicit real-resolution rejection subcase.
The remaining new prefix fixture had no hand/activated actions: core enumeration
skips an empty selection, so no prefix receives a legal nonempty tail. Public API
is correct. Root adds Lightning Bolt as that tail, preserving both provider arms,
colour/twin equality and nonempty/reduction assertions. CG's bounded read-only
review independently identified this path. Source stays1160; test freeze is ended
for this concrete repair. Next: commit repaired tests and official mtg-test rebuild
in distinct attempt3, focused then full. Reviewed extra native-crossing fixtures
remain scratch-only pending full PASS; no failed receipt is overwritten.

Root goal stays active. Timer4019788 survived IDE reload, old tool observers did
not; actual new root observer cell3 READY/selftest11:55:39 verified. Separate2hour
fire12:00:28.993372 checked12:01:26. Standby4095203/newobserver24160 cell2 verified.
Viewer14086 stays PRIMARY0.0.0.0:8081. New Coin reference committed/pushed promptly
on PRIMARY8c46b6c09 after autosave push credential failure; autosave branch also
being pushed after repairing authenticated git helper. H/S guarded R3 stopped
normally at RSS+swap14GiB threshold11:57:40 (rc-15); owner audits resumable bank,
no quality/census PASS. Old b17 disappeared after IDE reload without final receipt,
UNKNOWN, no agent cancellation or obsolete restart. No closed-host continuation
guarantee. CG strict qualityFAIL/branchUNMET and all broad gates remain open.

The H/S net changes in eleven source/unit-test paths were combined using three-way
file merges against the shared base. Enum and name-table additions retain both
Triple/Buyback and H/S entries in the same order. End-step recovery keeps Triple's
native resume/cleanup logic and adds the final Orchard sweep once, after end-step
triggers and before cleanup, preserving native response consumption on lethal.

Enumeration memo bodies remain raw. Main-preparation callbacks use those raw
bodies; completed Orchard folds run in the final M1/M2 serving wrappers only,
after native endpoint assembly and all lazy axes. The raw-cache boundary seam is
retained. Triple foreign/native/physical-source decline guards and combined tests
were subsequently added, as recorded below.

The official compile passed; focused units failed and full units remain unrun.
No successful gameplay, quality, branch census or cost result is claimed. No ground truth, suite admission,
artifact generation or landing is authorized by this preparation. All broad
gates in `triple-orchard-codex-handoff.md` remain open, including no extra branches.

Evidence and reproducible merge inputs/scripts:
`build/scratch/claude-triple-fold/rb/combined-source-20261214/` in PRIMARY.
The first attempted git apply ran before checkout completion and failed on its
live index lock without changing files; checkout completed normally before the
resolved files were copied. No lock was removed.

Root ownership timer4019788/observer4019892 and standby4095203/observer265 are
verified live; goal remains active. No guarantee of closed-host continuation.

## CG integration resolution (10:05 UTC)

All six conflicted paths are resolved. The CG net patch retains H/S's cost pre-tap,
reader/hold policy domains and route-arm control, plus CG capacity checks, default-OFF
selected twin fold, guarded VERIFY/receipt restoration and CG23 foreign-context
fast return. Identical Orchard-ID/interchangeability helpers have one definition.
A prefix menu uses CG's validated single-face tags when present after FinalizeFoldTags;
otherwise it uses H/S's per-face prefix canonicalizer. They never both filter one
menu. Both diagnostic unfolded walks disable both canonicalizers. This resolution
requires combined outcome tests; isolated proofs alone do not certify it.

CG's early lethal Orchard sweep preserves Triple's response-consumption return.
The final sweep remains exactly once inside the end-step branch; cleanup resumes
do not repeat it. CG's served-list diagnostic runs only at the final serving
wrappers, after native assembly and Orchard folds. No raw memo stores served folds.

Static audit confirms every input enum-slot-to-env-name mapping remains identical
(1,211 unique combined slots), including existing abbreviated aliases. All exact
RFX test names from Triple130, H/S140 and CG146 remain present: 153 unique combined
test cases. Both H/S's full-enumerator outcome fixture and CG's completed-seam /
memo fixtures remain distinct, with their original end-step fixture helpers.
`static-resolution-audit.json` records the check. These are structural checks,
not compilation, coverage, runtime or adoption results. Combined guards/tests next.

## Native guard integration and combined fixtures (10:09 UTC)

Prepared guard patch is now applied to this combined candidate. Orchard proofs
decline current native-main continuations, live play/reveal/real-resolution
contexts, each independent native response probe pointer, paid/exile prompts,
native state/scripts/cursors, stack/library/attack/miracle contexts and additional
native/physical-source fields in Plan and Action. Ordinary-hand proofs retain
positive eligibility. No guard is weakened and no lossy lever is enabled.

Two combined tests were added: a positive ordinary-hand witness plus 30 independent
native/context/provenance rejection cases with zero proof apply work and intact
caller state; and bidirectional complete-outcome coverage for both prefix folds
separately/together against both-off, with five-face Generic and any-colour CG
providers, all mana colours retained and twin identity treated as a bijection.
Original worker tests stay present. These new tests are not yet compiled or run.

Next: official Release engine and mtg-test build through at most two small-lane
slots, then focused native/Orchard and full unit suites. Freeze source through
those stages. Existing CG/H/S validation continues unchanged. A build/test PASS
will not close held-out, d8, no-extra-branches, Triple pooled cost or landing gates.

## First official build result (10:11 UTC)

Attempt1 stopped at TurnSolver compile; no tests ran. Two diagnostic-only overlap
repairs were needed: CG's field list referenced removed pending_death_trigger
(the combined type uses delayed_death_head), and the H/S unfolded verifier omitted
CG's required prefix tap-count argument. The diagnostic lists now also include the
combined native fields. The verifier uses the same provider tap-capacity condition
as production and restores both unfold counters with RAII. No production choice
was dropped to fix compilation. Original attempt status/build log are retained in
`combined-source-20261214/`; the next attempt writes a distinct subdirectory.

## Repaired build admitted and independent review (10:16 UTC)

Attempt2 admitted10:13:43: lane4172720 / Python4173141, shell66552,
completion waiter exec841 actually READY and observing that session. Frozen source
f9985e7fa/src1160f9edc76625d77318a1be4b7061f28b261aa1; test tree remains
25cc54a7bb6743d42831032a97a2211f20c1be68. Two slots/cap4, staged heavy
translation units first. Build is active; no engine/unit PASS yet. Every output
for this attempt is under `combined-source-20261214/attempt2/`.

Independent Codex standby review of c8da5af3a found no concrete unsafe/lost behavior
in raw/served/native wrappers, response-consumed end-step returns, guard domains,
and31subcase plus two-provider canonicalizer coverage. This is a bounded source
review, not runtime proof. Later f9985e7fa contains only the diagnosed diagnostic
compile repairs. Original isolated worker correctness/quality evidence does not
certify the combined candidate.

Root ownership timer4019788 deadlines are unchanged. New active observer
PID4173727 / shell91088 / exec846 actually emitted READY10:14, including the
last actual10:00:28 two-hour timer receipt. Old read-only observer4019892 is still
present but is no longer the observer relied on for this resumed turn. Standby
4095203/observer265 checked actual10:08:59. Root remains owner; no closed-host
continuation guarantee. Coin viewer4164410 remains available in PRIMARY.

## Live evidence checkpoint (10:26 UTC)

Attempt2 remains BUILDING: Python4173141 and TurnSolver compiler4173352 are live;
no compiler error or test result yet. Coin viewer4164410 serves the deck API with
HTTP200; PRIMARY references have no uncommitted changes. Windows CI49262755587
for source commit f9985e7fa is also still building, with no test result.

CG's separate final PGO batch engine4177035 exited normally10:22:40. Its strict
report correctly rejected four missing scored indices: gi12/seed30013 in d3/d5
ON/SSOFF. All four have explicit UNITS=2,000,000 abandonment receipts, so there
are6476 scored games plus4 capped attempts, not6480 scored games. The CG owner is
repairing the report to check exact disjoint scored/abandoned coverage and retain
these as unknown outcomes and required unlimited-d8 targets. No full-work parity,
held-out quality or recovery PASS is claimed. Original strict failure is retained;
there is no replacement6480-game run. Its original BIG owner has exited; dependent
d8 work must rejoin normal BIG admission. No worker source change is requested.

Two additional native/end-step crossing fixtures are prepared outside this tree
at `combined-source-20261214/proposed-native-orchard-crossing-tests.cpp`. They test
unused owned suffix rejection on lethal Orchard taps, and no repeated taps or
Reclamation on repeated cleanup. They are NOT applied during the source/test
freeze and are NOT runtime evidence. Next action remains attempt2 completion.


## Actual ownership check and observer verification (10:49 UTC)

Root actual STATUS_CHECK10:46:28.547790 was checked10:46:54: all4agents and
all expected owner/timer/queue/viewer/protected-run PIDs live, Coin API HTTP200,
persistent backup without warnings and PRIMARY references clean. Receipt appended
to rb/codex-root-ownership-checks.jsonl. Next root ownership11:15:29, separate
2h12:00:29; standby actual10:33:59 checked, next10:58:57/separate11:07.

The existing OS root observer4173727/shell91088 remains live. Its old V8
waiter846 did not deliver the10:46 line, so only that read-only waiter was
terminated and rearmed as exec918. A separately labelled OBSERVER_SELFTEST
root_waiter918 at10:48:14.726034 ACTUALLY delivered; it is NOT a timer fire.
No timer deadline changed. Build waiter841, viewer waiter780 and bounded Merfolk
trace waiter885 remain live. No closed-host continuation guarantee.

Combined attempt2 still builds committed frozen src1160f9/test25cc with both
heavy objects and native permission test object compiled, no new compile error
and no whole-build/unit PASS yet. Two follow-up crossing fixtures remain scratch
only. Gated validate-crossing-fixtures.py is prepared but NOT launched; it requires
attempt2 FULL_PASS, unchanged src and a committed changed test tree. H/S PGO
training has advanced to final profile-use/LTO; its candidate comparison is not
yet started. CG103-target d8 owner4179997 remains queued. Merfolk one-game trace
launcher4180314 remains queued behind occupied small slots. Protectedb173596487
untouched; no generation, GT, suite admission or integrated landing.
