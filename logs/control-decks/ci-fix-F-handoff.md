> **SUPERSEDED (USER 2026-12-25): never wait on Windows CI and never use it as the compile oracle.** CI results are notifications only. Compile locally (lane or burst build). An agent whose only remaining work is "waiting on CI" reports and stops.

# CI fix group F -- status (2026-12-25)

Logs and fail lists: logs/control-decks/cifix-f/ (wait_any.sh = the 5-min poller).

| branch | final SHA | CI run | verdict |
|---|---|---|---|
| wip/ctl-p19 | 5f348c571 | 51709774253 | compiles; P19 tests pass; 2 fails (P12 cast-copy option, P13 Semblance Anvil) = base wip/ctl-p12 (same 2 on p18) |
| wip/ctl-p17 | a07ec2b16 | 51706643373 | (pending at writing) -- p17-p2 is a superset and is clean of P17 fails |
| wip/ctl-p17-p2 | 89a39bce3 | 51706922811 | compiles; P17 + P2 tests pass; 12 fails == wip/ctl-p14 run 51685902788's list (W1-1 base) |
| wip/ctl-p1b | 3e0d246f1 | 51717903329 | compiles; P1b tests pass; 12 fails == wip/ctl-p1a run 51689040050's list (W1-1 base) |
| wip/ctl-p7 | 53670e280 | 51729480394 | (pending at writing) -- before the fix: 4 P7 fails (executor world), the rest == wip/ctl-w1-2 run 51689210026 |
| wip/ctl-p18 | f4f55ed18 (no change) | 51695865940 | compiles; P18 tests pass; 2 fails (P12, P13) = base wip/ctl-p12 |

Fixes:
* p17 a07ec2b16 / p17-p2 89a39bce3 (cherry-pick): test resets the library with `Library{}` (no `clear()`; C2039).
* p7 df058d62a: SigBucket gains `back()` (#RA pin suffix; C2039; same as p1a 60a6637ba).
* p7 53670e280: P7BothWorlds gives TakeTurn a real stack resolver (no-op left the cast on the stack).
* p1b 51a4c37c3: cherry-pick of p1a 499622b29 (three tests). p1b 3e0d246f1: combat destroy fan test fans an idle
  base plan via SubdecisionAxesForTest (EnumerateMainPlans returned no plans on the empty-hand board).
* p19 5f348c571: StackEntry::splice_pack on the duel wire; GCC-only assert 384 -> 392 (ESTIMATED; confirm on Linux).

Layout numbers: p17 GameState 1920 / kPlanDomAssertedSize 872 and p7 GameState 1944 are unconditional asserts and
passed MSVC (so they are right on MSVC; GCC expected equal since both add a std::vector). p19 DuelWire 392 is GCC-only:
confirm at the local build.
