# Atomic positive-life costs: blocking prerequisite review

Reviewed 2026-12-10 on Triple HEAD `2d827e2a67a442ab651fc02f4294f38fe151e142`.
The exact twelve source-input hashes are in `inputs.json`. Root owns live code.
This task wrote scratch artifacts only; no apply, build, game, runtime assertion,
or completed payer implementation is claimed. There is deliberately no adoption
patch: a post-mana boolean alone cannot faithfully implement the requested family.
The earlier broad rollback journal remains rejected.

## Decisive prerequisite: the pre-flush board is not yet the correct cost board

`DamageEvents.h:193` (`ArmedManaTap`) applies unprevented Ancient Tomb damage
immediately. That portion is already available to an obligation check. However,
Purity only sets `kMarkPrevented` there; its life gain is delayed until
`FlushDamageEvents:367`, in the same vector used for Tamanoa triggers.

These opposite examples distinguish the boundary:

* Life 4, Tamanoa, Ancient Tomb and Swamp, Deluge X3: mana activation leaves
  life 2. The deferred Tamanoa trigger cannot fund the 3-life additional cost.
* Life 2, Purity, Ancient Tomb and Swamp, Deluge X3: Tomb damage is prevented
  and Purity immediately gains 2, leaving life 4; paying 3 is possible. The
  current starting-life filter denies this before the payer runs.
* Purity + a life lock at Tomb activation: prevention happens but its gain is
  blocked at that event. Removing the lock before a later flush must not revive
  that previously blocked gain. Current marks preserve no numeric gain result.

Thus checking before the present flush rejects the Purity completion; checking
after it admits the Tamanoa completion. The first real caller cannot honestly be
wired to the present board merely by moving one life predicate.

Primary rules verified in the [official November 6, 2026 Comprehensive Rules](https://media.wizards.com/2026/downloads/MagicCompRules%2020261106.pdf):
601.2g provides the mana-ability opportunity before cost payment; 601.2h orders
nonrandom/non-library-public costs before the remaining costs and forbids partial
payment. Mana abilities resolve immediately (605.3b). Additional prevention
effects happen immediately after prevention (615.5). Ordinary triggers wait for
priority (603.3), after the applicable state-based checks (117.5). An alternative
mana cost still includes additional costs (118.9d). Oracle snapshots for the five
relevant cards are adjacent JSON artifacts, fetched with curl from Scryfall.

## Payer and frontier findings

| Current locus | Consequence for a real completion owner |
| --- | --- |
| `ManaPayment.cpp:14537` | Oracle script interception occurs before normal shared Core payment. A new obligation must cross that frontier explicitly. |
| `ManaPayment.cpp:14613,14671,14682` | Successful Core branches flush damage triggers before returning to the cast/cycle caller. All branches, including rescue/refinement, must keep the enclosing cost boundary. |
| `ManaPayment.cpp:17475` | Public shared wrapper also releases Orchard triggers before the caller pays other costs. Release belongs after complete costs, not between mana and life payment. |
| `ManaPayment.cpp:17518` | Both script replay and safe-real replay have their own flush and fallbacks. An obligation ignored by those paths changes oracle/executor legality. |
| `SpellEffects.cpp:4389` | DFS declares success as soon as the mana covers the bill. A failing remaining-life check must continue legal mana activation exploration rather than return failure immediately. |
| `SpellEffects.cpp:5264` and `BtColourStillHelps:4325` | Generic-surplus pruning assumes mana is the only objective. A mana-producing sacrifice of the lock can complete life payment even when its output is surplus. |
| `SpellEffects.cpp:4498` | Granted-token and Coin plain-Treasure counts are justified against mana cost. Do not blindly weaken these known classes; re-prove any changed complete-cost equivalence, and separately preserve the lock-removing incarnation. |
| `SpellEffects.cpp:6167` | Current history-sensitive failure keys are enabled by a life-lock definition. A positive life obligation can make damage/gain history relevant even without a lock. |
| `SpellEffects.cpp:6590` / `TapForCostBacktrackTop:7398` | Mana-cache identity does not carry remaining life costs. Negatives as well as positive recipes would cross-contaminate obligations. The cache hit cannot merely recheck and fall through after mutation. |
| `ManaPayment.cpp:18629` | Fodder-free dominance assumes sacrifice cannot improve anything except mana. Removing Emperion disproves that premise for a life obligation. Backtracker also does not model the generic outlet-fodder family. |
| `SpellEffects.h:52522` | `LiveSacPayOutlet` disables itself for valuable deaths and human play. A low-level backtrack-only gate cannot discover all legal lock sacrifices. |
| `ManaOracle.cpp:2548` | `PayAndRecord` verifies taps using `ApplyEnginePreTap`, then a normal float-only shared payment. Those helpers can release effects; the post-tap/post-pay board is not an isolated pre-cost observation point. |
| `ManaOracle.cpp:3046` | `MinimalPayments` tries fodder only when the no-fodder table is empty, and only grows specific mana/fed surplus forms. Complete-cost admission must replace this mana-only dominance, not append a filter after it. |
| `ManaOracle.h:83,102,367` | `PayOption`, frontier Hook and `MinimalPayments` inputs have no complete-cost obligation or proof owner. |
| `ManaOracle.cpp:4630` | Frontier/table memo context has no such obligation; recipe identity and table cache must retain it. |

The existing payment-field snapshots undo selected source fields, mana, zones,
life and damage accounting. They are not a general callback transaction. Invoking
live choosers and then rejecting an extra-life payment remains invalid. Quietly
paying a heuristic trial followed by a second live chooser also remains invalid.

## Real caller coverage

`AIEngine.cpp:11837` and `TurnSolver.cpp:83391` reject Deluge from the initial
board; the later void helpers at `11969` / `83529` can fail silently. Their
Phyrexian life deductions are separate, raw mutations rather than one summed
remaining-life obligation. The positive additional life sits inside ordinary
mana-paid branches, so the free-cast path omits it.

Cycling has starting-board filters at AI `10726`, TS `46776`, `59602`, `86706`,
`87845`, `90211`, `102618`; its four real payment sinks pay mana then call the
void life helper. Provider-specific source selection also relies on the combined
payability helpers. These offers need the same completion proof as execution.

Whole-line mutations occur before those callers: TS `BatchPrepayMintPrefix:74296`,
`BatchPrepayMainCasts:75005`, breakpoint prefix `89389`, human joint `79642` /
`89398`, ordinary and owed-activation joint routes around `89409`; executor
prefix and ordinary routes around `9301` / `9463`. `LineJointBill:79500` retains
only mana, holds and tap sources. Summing every future life cost into one early
debit would also be wrong: actual later spell resolutions and priority windows
can change life or remove locks. Whole-line prepay must preserve ordered
complete-cost checkpoints, or decline without side effects to the exact
per-action path. Declining an optimization is safe only after that per-action
path itself is complete; it does not authorize dropping legal plans.

## Smallest faithful next implementation sequence

1. Split immediate mana-ability event results from queued ordinary triggers.
   Purity prevention/gain is immediate with affected-player replacement choices;
   its gain/loss watchers are queued, not resolved during costs. Tamanoa and
   Manabarbs retain source/controller LKI and wait. Mana-sac zone departure is
   immediate; its ordinary death triggers wait. This needs the owned choice/
   queue transport already identified by the gain-menu task.
2. Add an owned per-action complete-cost request before any source is consumed.
   It contains the locked mana bill, chosen Phyrexian life plus all mandatory
   positive life, and remaining nonmana components with their legal cost orders.
   The same owner spans tap-ahead/convoke/host holds/free-cast banking. Zero-life
   requests use the ordinary fast path.
3. Make shared payer completion, source dominance/minimality and cache/frontier
   identity consume that request. Search each prefix on owned isolated state;
   expose only branches with a legal completion, preserve every real outcome,
   then consume one chosen recipe live exactly once under matching full guards.
   Optional surplus mana activations remain available while completion is owed.
4. At the actual post-mana checkpoint, consume the remaining costs before any
   ordinary trigger drain or live unrelated chooser. Return explicit failure
   from life-debit helpers; no caller may continue casting/cycling after failure.
5. Wire executor and TS, all cycling sinks/offers, free and alternate casts,
   both prepay families, oracle script/frontier/tables and human protocol. Test
   complete-cost equivalence through those entrypoints before Emperion admission.

`test_payment_boundary.proposed.cpp` is an UNCOMPILED set of six concrete
acceptance fixtures, including direct event and actual executor casts. It is
not included in CMake and must not be committed as passing evidence. Additional
required cases: mixed mana/life cycling; combined Phyrexian + Deluge life;
starting Emperion removed by an Altar mana ability after mana is already covered;
failed live chooser count 0; successful chooser consumed exactly once; free
positive Deluge and free X0; every joint prepay path; identical board/bill with
different obligations sharing one worker; repeated physical incarnation after
sacrifice; immediate Purity replacement choices under Remedy/doublers.
