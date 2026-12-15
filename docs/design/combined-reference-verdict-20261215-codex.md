# Combined-source reference failure classification

Owner: `/root/combined_reference_verdict`; same-type backup: `/root`.
Objective: classify the two actual failures from the full combined6b reference
replay, with focused old/current controls, first divergence, likely source cause,
and targeted fix/fixture recommendations. Concrete Codex goal ACTIVE.

Current stage (2026-12-15 11:46 UTC): two failures classified; root approved a
checker-only bounded adaptive retry and assigned this agent sole ownership of
`test/viewer_protocol_check.py` and `test/viewer_protocol_check_unit.py`.
Runtime source6b stays unchanged; no build/PGO/generation/full gate is permitted.
Root owns runtime/source/deployment and admission. Other agents' files, including
`triple-terminal-verifier-20261215-codex.md`, are outside this task.

Verified active-turn status timer: functions.exec cell5, 25-minute notification.
Root explicitly acknowledged the same-type backup assignment (root timer750,
continuity_backup145 verified).
No timer or standby can wake a closed host conversation; owner stays active.
No local process remains running. No build process was launched.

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

Next: implement checker and focused meaningful Python tests; run Python units;
report code SHA, then admitted focused two-reference SL1 check. Root independently
reviews diff before launching its full gate. Generic all-action singleton/pinned
line completeness improvements remain separate follow-up work.
