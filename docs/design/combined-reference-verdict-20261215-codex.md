# Combined-source reference failure classification

Owner: `/root/combined_reference_verdict`; same-type backup: `/root`.
Objective: classify the two actual failures from the full combined6b reference
replay, with focused old/current controls, first divergence, likely source cause,
and targeted fix/fixture recommendations. Concrete Codex goal ACTIVE.

Current stage (2026-12-15 11:53 UTC): checker implemented, Python units PASS;
final focused strict/emit R3 PASS and terminal reviewed. Two failures classified; root approved a
checker-only bounded adaptive retry and assigned this agent sole ownership of
`test/viewer_protocol_check.py` and `test/viewer_protocol_check_unit.py`.
Runtime source6b stays unchanged; no build/PGO/generation/full gate is permitted.
Root owns runtime/source/deployment and admission. Other agents' files, including
`triple-terminal-verifier-20261215-codex.md`, are outside this task.

Verified active-turn status timer: functions.exec cell5, 25-minute notification.
Root explicitly acknowledged the same-type backup assignment (root timer750,
continuity_backup145 verified).
No timer or standby can wake a closed host conversation; owner stays active.
No local process remains running. Final R3 driver678428/child678432,
exec77675/completion48 drained0. No build process was launched.

Evidence: PRIMARY `logs/Triple_Triad_viewer/combined-all-references-r1-20261215`
finished rc1, no guard failure, 1102 refs: 445ok/654repaired/1beaten/1play-drift/
1enum-gap. Candidate and PRIMARY VPC checker bytes are identical, SHA256
`a08aeb7a82667ee2a3b2e697ce825158912c9475575da72f83b20c1c613f6b73`.
Exact filters are comma-separated path fragments following `--only`; resolved
frame output is `--emit-resolved <path> <path>` (source, no argparse).

## Completed controls and exact provenance

Two immutable BUILD scratch attempts, all input pins rehashed after completion,
driver/child identities absent, normal0 and no resource guard. Both use SL1
`box_lane.sh --slots 1 --cap-gb 4`, whole owned4GiB, host4/swap10/disk4GiB
floors, initial8GiB RAM/5GiB disk. Their exact commands are in `receipt.json`.

| Attempt | Driver / child / starttime | Completion | Peak owned bytes |
| --- | --- | --- | --- |
| `build/scratch/combined-reference-focused-r1-20261215` | 673725/start78546705; 673729/start78546815 | 11:38:20 normal0, waiter cell11 drained0 | 217763840 |
| `build/scratch/combined-reference-normalcap-r1-20261215` | 674550/start78562283; 674553/start78562338 | 11:40:54 normal0, waiter cell22 drained0 | 181325824 |

Old source82 `82fe9c4cabdb79991b4363ecc66f38fd036751fb` ran from PRIMARY
with its own cards/decks/profiles and historical PGO SHA
`b1dd92c0ff65aec518c5fc89b4334b5552ecbba5dfdaa7fcd7203e90cbe2b16d`.
Current source6b `6b63bd916d387fd7efb42ac3a848d19021efab8b` ran from
candidate with its own data and reviewed current PGO SHA
`ae7688ef18f3c1d31bde32c19192a4c4151531194a76c3f2952e58e9de839b5e`.
Both checkers SHA a08aeb7 above. No protected inputs/reference bytes changed.
Raw frame gzip traces and resolved streams are retained per attempt.
Independent terminal review:
`build/scratch/combined-reference-verdict-reviewed-20261215.json`.

| Reference | Old82 at8192 | Current6b at8192 | Old82/current6b at65536 |
| --- | --- | --- | --- |
| 1_Drop_Burn/claude_s9_gi8 | T3ok | enum-gap | both T3ok |
| Eldrazi_Displacer_Flicker/claude_s5_gi4 | T4repaired | T8play-drift | both T4repaired, same36indexrepairs and2inserteddefaults |

Burn all visible player/opponent states are identical through prefix8,
T3pre-main/ordinal2. First menu width40old ->30current; current reduced-cap
telemetry drops Lightning Bolt (1401kept/22681full). Pinned8192 retry drops
Fireblast (509kept/22681full), despite the misleading existing checker assertion
that pinning proves this is not the bound. At normal65536 the full four-spell
recorded line and T3 win reproduce exactly.

Eldrazi all visible player/opponent states are identical through prefix46,
T4pre-main/ordinal39. First menu width difference is prefix43 ordinal36,
577old ->386current, without a state change. At actual failure prefix46 the
reducedcap drops Conservatory and Mariposa Military Base, 5744kept/22976full;
the recorded Conservatory investigate singleton (old index749) disappears and
the checker passes. The T3 Living Wish tutor default0 is identical old/current;
it is not the cause. At65536 T4 repeats exactly.

Likely source mechanism: inherited Coin cast-order pricing686467804 tightens
the viewer valve; singleton-rescue765961a60 protects only CastFromHand,
not grouped ActivatePermAbility actions. No actual65536 viewer failure is shown
by these two references. Root keeps engine changes out of this narrow repair.

## Approved checker repair and next action

Keep ordinary parallel8192 replay. Capture observed `plans_truncated` metadata
before alignment/default/early returns, preserving it across all repair attempts.
After the entire parallel pool drains, retry only truncated gating failures
(play/enum-gap/board-diverged), serially in an isolated checker at actual65536.
Parser and engine each retain4GiB address-space caps; these are separate limits,
not a combined4GiB claim. Root whole12GiB/host floors protect their sum.
Promote only a complete same-intent/same-won/same-win-turn replay; overflow,
malformed output or genuine drift remains FAIL. `--emit-resolved` must use the
same service and return the actual successful65536 stream/valve. Correct the
false name-pin attribution. No global cap raise, source rollback, ref rewrite,
GT change, generation or full gate.

Next: root independently reviews committed checker and terminal receipts before
launching its full gate. Generic all-action singleton/pinned
line completeness improvements remain separate follow-up work.

## Checker implementation checkpoint

`test/viewer_protocol_check.py` SHA256
`1d10c48f615d1b3072b2da9d2dfc4a8036189a3ae29c37266261cb0c592d7d53`;
unit SHA `4e0d4aa888e717b6fc19ec77b845d1fd49f793aad0462e0f99f7b3474c7a90cf`.
Python units PASS, whitespace PASS. Root reviewed the first diff positively and
requested the now-applied seed/game/deck/profile identity checks, decimal-cap
support and complete child replay telemetry. Both attempted/accepted child steps
and fallbacks enter the parent totals; missing telemetry is disclosed explicitly.

Pre-review focused R1 driver677506/start78610243, child677511/start78610287,
normal0 at11:49:04, completioncell38 drained0, peak269627392bytes. Strict two-ref
PASS (2repaired); emit-resolved two-ref PASS; every replay ingredient and resolved
stream matches the earlier direct65536 control. This ran checker86db0b and is
superseded for final validation by R2, never relabelled as the reviewed checker.

R2 BUILD output `build/scratch/combined-reference-checker-fixed-r2-20261215`;
driver678071/start78620790, child678075/start78620836, exec50692/cell42 drained1.
FAILED11:50:41, no resource guard, peak225136640bytes. The parser's Counter
omitted its zero-fallback key; parent correctly rejected incomplete telemetry and
kept both references gating. Preserved as FAIL, never relabelled. Fixed by explicit
zero-valued keys; a real `_emit_normal_cap_retry` envelope/parent-boundary unit
fixture now verifies this exact case.

Final R3 BUILD output `build/scratch/combined-reference-checker-fixed-r3-20261215`;
driver678428/start78629731, child678432/start78629790, exec77675/cell48 drained0,
COMPLETE11:52:16.955, peak268046336bytes. All pins rehashed, processes absent,
strict/emit stderr empty, no guard. Actual last disk free8343511040bytes;
independent post-run df8343388160bytes. Root's HOLD arrived after launch and
terminal; no new run was launched after the HOLD. No claim is made about a
separate earlier host-disk dip outside this attempt's span.

Current reviewed checker1d10c48 against current6b PGO: strict two-ref PASS,
2repaired/zero gating classes. **166steps includes both isolated retries**,
2attempts/zero incomplete telemetry/zero stateless fallbacks. `--emit-resolved`
PASS for both; deck/profile/seed/game/force/side/max-turns/valve/choices/frames
exactly match earlier direct65536 controls. Independent final receipt:
`build/scratch/combined-reference-checker-fixed-r3-20261215/terminal-reviewed.json`.
Python units44PASS; whitespace PASS. Root independently ran/reviewed prior units
and requested identity/telemetry/doc tightening, all included. Full1102 gate is
still root-owned and UNRUN for this checker until root schedules it.
No C++/scripts/CMake/runtime inputs/reference/GT edits. Root baseline R3 may run
beside this lane; root owns all full-gate scheduling and final deployment.

## Final scoped handoff — root accepted

Checker fix commit `2dd3fa2c7aacfde55bef53cac92ba973045e8b84` is pushed to
`origin/wip/triple-viewer-readiness-codex`. Final runtime source remains
`6b63bd916d387fd7efb42ac3a848d19021efab8b`, scripts remain
`f7346342062bc4fc5d530ab0f7f9f4934c4eda46`. Checker test tree is now
`692dfb8df0f672d9c9ef5bc83499fa8b813c4826`, distinct from official PGO build's
test72527 provenance. Checker bytes/engine do not change in this docs handoff.

Root independently reviewed final service and44Python unit checks, accepted the
scoped repair and launched the **root-owned** full1102 gate R2 with actual6b PGO
and checker692dfb (root session18867/completion2373 live at handoff). No full-gate
PASS is claimed here. Root owns its outcome, baseline, PRIMARY viewer and Coin.
This agent's classification/checker objective is achieved; no local processes or
required work remain. Timer5 may be retired and scoped goal marked complete.

Reference safety: root all215-checkout scan2277 normal0 (~11:30), fresh PRIMARY
references status clean11:42; root confirmed no agent/root reference edits since
and explicitly requested no duplicate scan. Agent's final local
`git status --porcelain -- references` is clean. Root remains active with its own
goal/timers/backup through all remaining parent stages.
