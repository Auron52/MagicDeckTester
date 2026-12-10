# Prototype D report: the engine-replay line search (mana-solver spike)

Status: **SPIKE REPORT, 2026-12-10.** Nothing here changes play. Branch `wip/mana-proto-d-20261210`, on the harness
`0ab75bbd7` (`wip/mana-spike-harness-20261210`). Design: `docs/design/unified-mana-payment-solver.md` §5.5 (option D),
§9.2 row D, §9.3 (this report's contents), §9.4 (how to judge it).

USER rulings this work was done under (2026-12-10, verbatim):
- *"I think we absolutely need to prioritize any redesign options that seem promising and don't have to make
  significant negative concessions even expecting some performance losses."*
- *"The size of the performance losses are something we will have to discuss. For now we can prototype some solutions
  and make a call based on what we find."*
- *"they don't need to 100% work out of the box against the oracle for the options we prototype, but it should be
  apparent that fixing the issues will be doable without extreme effort."*
- On extra search: *"With the extra search I think it could be okay under some circumstances, but I would want to
  review them because we want to keep this to a minimum. Most cases we want to be solved without any extra search."* /
  *"The review can be done post-implementation and usage so that you don't get stuck waiting on me, but it should be
  surfaced for my review at some point."* / *"Naturally, you may also find a specific addition adds a lot of cost. In
  that case, you would want to look for an alternative anyway."*

## 0. Verdict in one paragraph

**Correctness: promising. Cost: not promising as the enumerator's authority, and the reason is structural.** On the
oracle shadow D agreed with the engine on 26,575 of 26,575 Sea plans and on 99.80% of 211,272 Jumbo plans, with 0 false
payables after one fix (§1), it pays all three current Sea repros and all five live Jumbo ENUM-GAP repros, and every
residual it has is one local group (§1). But proving a line *unpayable* is a search over applies, and the enumerator
asks mostly about unpayable lines: on the real site distribution (H3) a typical walk-site query costs 0.6-1.2 ms
(median) against today's 0.3-2 us, the p99 is 0.1-0.45 s, and one EDF menu plan took 327 s (632,916 applies) to refuse
at unlimited budget. Estimated whole-game CPU: Sea +235%, Jumbo +9,550% (H5). The cost is dominated by *typical*
decisions at the walk sites, not by a tail a priced bound could cut (§6), which is §9.4's "not promising" condition.
D is a strong **certificate source and oracle-side tool** (it found 297 Jumbo payments the engine's first payment
missed, every one certificate-checked), not a payability authority for the enumerator.

## 1. Residual misses, grouped by root cause (the main deliverable)

Measured on `logs/mana_shadow/d2-sea200` (Sea 200 games), `d3-seajumbo200` (Sea + Jumbo 200 games each, oracle and
site arms, play IDENTICAL across all arms), and an 8-game EDF pass (`d5-edf8`, partial; §6). Every group below is
local; none needs a cross-cutting change.

| # | Group | Mechanic(s) | Count | Representative repro | Fix location | Fix size | Status |
|---|---|---|---|---|---|---|---|
| R1 | **The hooked all-engine apply is not the engine's apply** ("refused:engine": D refuses a plan the engine's own apply pays) | Equipment trials (Chariot of Victory, Lightning Greaves), tutor continuations (Tooth and Nail, Green Sun's Zenith, Finale of Devastation), Nylea | Jumbo 335 of 211,272 (0.16%); Sea 0 | `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_ONLY_TURN=3 MTG_MANA_SHADOW=replay mtg 'decks/Jumbo Cactuar/Jumbo Cactuar.cod' --profile ... --games 1 --seed 30900023 --game-index 900023` (Chariot of Victory alone) | `ReplayLine::ApplyUnhooked` + `Search::EngineFirst`: ask the engine's own apply with NO hook first (EngineApply's shape) and certify it with the empty certificate | ~25 lines, local | **Fixed** in `HEAD`: Jumbo 335 -> 3 (§8) |
| R2 | **Relaxation unsound with a board untapper** (and R2b, §8: 3 more Jumbo refusals, same function) (prefilter refused a payable line) | Arbor Elf / Voyaging Satyr on the board re-tap a land's whole bundle, so a land Aura the line casts is worth more than its own extra | Jumbo 7 (oracle pays, D refuses) | seed 30900035 T6 `Utopia Sprawl + Jumbo Cactuar` (`MTG_MANA_ORACLE_ONLY_TURN=6 ... --seed 30900035 --game-index 900035`); `MTG_REPLAY_PREFILTER=0` pays it | `BoardHasScaledSource` (ReplaySolver.cpp): an untapper on the board stands the relaxation down | 2 lines, local | **Fixed** in `HEAD` (7 -> 3; the 3 left are R2b, §8) |
| R3 | **Engine steps changed by the oracle's plan scope** (false payables: the certificate's engine steps re-decided differently on replay) | Land Auras + creature lines (Sea); the payer's refine memo is bypassed while `t_plan_srcs` is set (`RefinePayment`), so an engine step inside the scope is not the engine's payment | Sea 4 FALSE PAYABLE (H4 `dropped`) | site `ops`, seed 30900067 T5 `Wild Growth + Overgrowth + Hullbreaker Horror` | `ReplayLine::Apply`: no plan scope around an apply (the scope stays around the option TABLE only) | 8 lines, local | **Fixed** (`26a29d509`): 0 of 73,186 certificates fail on the repro game |
| R4 | Harness: subset-site queries omit the land drop the enumerator credited (not a D defect) | Any site whose subset excludes the land: `gate` / `apco` / `consider` | Sea gate 33, apco 19; most of `consider`'s 46,722 | site `gate`, seed 30900006 T4 `Utopia Sprawl + Sol Ring` on a board of one Breeding Pool with Island in hand: truly unpayable without the land | H3's synthetic plan (`Shadow.cpp`, `SiteRun`): carry the decision's land drop | harness, small | Reported to the harness owner |
| R5 | Harness / site semantics: `consider` admits optimistically (the deferred land-Aura payer check, `MTG_SOLVE_AURA_PAYER_DEFER`), so "site pays" there is not a payment | `consider` only | Sea 46,722 of 94,276; Jumbo 2,022 of 5,123 | any `consider` row in `d2-sea200` | none in D (D's refusal includes a failed engine apply of the same line); the report should not count `consider` admits as payments | report only | Open question for the harness |

**No group is a `MinimalPayments` gap, an order-bound gap, or a cap.** The only unbounded part of D is its cost (§6).

### 1.1 What the fixes did

- R3: the Sea repro game (seed 30900067, every site call shadowed): 9 `dropped` certificates before, 0 after; 73,186
  certificate passes.
- R1, R2: fixed after the Sea + Jumbo pass; the targeted repros and a Jumbo 200-game re-pass are in §8.

### 1.2 Candidate gains (D pays, today's engine refuses), every one certificate-checked

| deck | where | count | what |
|---|---|---|---|
| Sea | sites `spwf` / `gate` / `sps` / `ops` | 3,044 / 675 / 672 / 221, all certificate **pass** | today's walks refuse land-Aura lines (`Overgrowth + Wild Growth`, `Overgrowth + Utopia Sprawl`, ...) the engine can pay in another order or with another payment: ENUM-GAP-class gains |
| Sea | known repros 30137005 T6, 30130115 T3, 30130893 T5 | 3 of 3 paid | with the **engine's own payment** (1 apply): the gates refused what the payer pays |
| Jumbo | oracle shadow | 90 plans the engine drops, 90 certificates pass; 297 found by the backtrack | APPLY-DROP-class gains |
| Jumbo | known ENUM-GAP repros 30133956, 30130188, 30133970, 30132643, 30131765 | 5 of 5, 0 oracle-paid plans refused | |

## 2. Confusion against the oracle (H2; decisions where the oracle has a verdict)

| deck | D says | oracle pays | pays-order | refuses | pays-new | no-new | none |
|---|---|---|---|---|---|---|---|
| Sea (200) | payable | 5,907 | 0 | 0 | 0 | 0 | 0 |
| Sea (200) | unpayable | 0 | 0 | 32 | 0 | 20,636 | 0 |
| Jumbo (200) | payable | 28,763 | 0 | 27 | 0 | 110 | 4 |
| Jumbo (200) | unpayable | 7 (R2) | 0 | 580 | 0 | 181,781 | 0 |

The 27 + 110 Jumbo "D pays, oracle refuses / no-new" rows all passed the H4 certificate replay, so they are oracle
gaps (the oracle's table or its CAPPED decision), not false payables.

## 3. Agreement with today's engine

| deck | source | plans / samples | agree | D pays, engine refuses (cert pass) | D refuses, engine pays |
|---|---|---|---|---|---|
| Sea | H2 | 26,575 | 100.00% | 0 | 0 |
| Jumbo | H2 | 211,272 | 99.80% | 90 (90) | 335 (R1, fixed) |
| Sea | H3 `spwf` / `sps` / `ops` / `gate` / `apco` / `tfcs` | 103,003 / 8,228 / 3,331 / 98,630 / 29,875 / 110,874 | 97.0 / 91.8 / 93.3 / 99.3 / 99.9 / 100% | 3,045 / 673 / 222 / 676 / 0 / 0 | 0 / 0 / 0 / 33 (R4) / 19 (R4) / 0 |
| Jumbo | H3 `spwf` / `sps` / `ops` / `gate` / `apco` / `tfcs` | 43,269 / 5,414 / 2,298 / 64,434 / 12,211 / 57,710 | 98.4 / 95.1 / 87.6 / 98.7 / 96.6 / 100% | 668 / 265 / 282 / 479 / 0 / 0 | 7 / 1 / 2 / 371 / 413 | 

(`consider`: R5. Jumbo's H3 refusals at `gate` / `apco` are R1 + R4; not separated yet.)

## 4. Certificate soundness (H4)

- Certificate form: `Certificate::script`, the oracle's `PayOption` per outermost mana decision, engine entries for the
  payments the engine made; after R1 the base solve's certificate is EMPTY (the engine's own payments).
- Sea 200: 3,833 + site certificates pass; **4 false payables, all R3, fixed** (0 on the repro game after the fix).
- Jumbo 200 (oracle shadow): 27,954 pass, **0 false payables**.
- D's own replay check (`MTG_REPLAY_VERIFY=1`, the same float-only replay inside D's scope) passed every certificate
  even where H4 failed: that is how R3 was found (the two differed only by the plan scope).

## 5. Flexibility record

D adds **no** model of any card. Everything a card does to mana is the engine's own apply, and every payment option
is the oracle's `MinimalPayments` / `TapAheadOptions` / `TapChoiceOptions`, shared with the oracle.

| mechanic | today (§5.1) | D: what was touched to support it | D: lines |
|---|---|---|---|
| Land Auras | ~14 sites, ~700 lines | nothing for correctness (the apply casts and attaches the Aura; `MinimalPayments` taps the host's bundle). The relaxation credits an Aura's extra: `StepCredit` (1 line) and the untap bound (`LineCredit`, 5 lines) | 6 (relaxation only) |
| Filter lands | ~10 sites, 236 lines | nothing (the board's `ColorFeasibility` gross credit is reused by the relaxation) | 0 |
| Utopia Sprawl's colour | ~6 sites, 250 lines | nothing (a plan pin the apply honours) | 0 |

Files D touched: `src/ai/ManaOracle.{h,cpp}` (+~240: `ReplayLine`, a copy of `Realize`'s single apply and frontier
table, plus the unhooked apply; no oracle behaviour changed), `src/ai/manasolve/ReplaySolver.cpp` (~900, of which the
search is ~250, the relaxation ~200, stats/trace the rest), `SolverList.cpp` (+2), `CMakeLists.txt` (+2), one unit test
file. No engine payer change (the bill-recording hook added mid-spike was removed again).

**What makes D inflexible is not mechanics, it is the relaxation.** The search needs a sound relaxation to refuse cheap
lines, and a sound relaxation IS a second model of supply: `StepCredit` has to know which cards add supply, untap, or
reduce a cost (R2 was exactly that: one untapper missed). D's correctness never depends on it, but its cost does.

## 6. Cost and scaling (the deciding section)

### 6.1 Typical decisions versus the tail (Sea first, as §9.4 asks)

Share of queries D answers with **no extra search** (empty line, the relaxation, or the engine's first payment) and the
size of the search for the rest, Sea 200 (`d2-sea200`, H2 + H3):

| site | queries | no extra search | searched | searched applies p50 / p90 / p99 / max |
|---|---|---|---|---|
| oracle menu | 5,939 | 99.5% | 32 | 10 / 10 / 10 / 10 |
| oracle gate-rejected | 20,636 | 62% (relaxation) | 7,764 | 5 / 30 / 192 / 3,162 |
| site `spwf` | 103,003 | 63% | 38,595 | 30 / 638 / 6,283 / 152,350 |
| site `gate` | 98,630 | 72% | 27,347 | 29 / 500 / 5,851 / 86,618 |
| site `sps` | 8,228 | 2% | 8,048 | 21 / 217 / 1,490 / 6,347 |
| site `consider` | 94,276 | 76% | 23,045 | 30 / 800 / 7,382 / 97,334 |
| site `apco` | 29,875 | 98% | 491 | 6 / 53 / 480 / 2,291 |

**Where it goes:** on Sea's site arm, of the queries that searched, 80,255 ended Unpayable (mean 442 applies) and
19,828 Payable; **>97% of D's search time is spent proving that a line cannot be paid.** That is the enumerator's
normal question (most subsets it asks about are unpayable), so it is the typical case, not a tail.

### 6.2 Per-call cost (ns) and the whole-game estimate (H5)

| deck | site | D median | D p99 | D max | today's site median / p99 |
|---|---|---|---|---|---|
| Sea | `spwf` | 0.59 ms | 103 ms | 4.49 s | 251 ns / 32.6 us |
| Sea | `gate` (record-only) | 0.27 ms | 72 ms | 2.10 s | - |
| Sea | `sps` | 0.49 ms | 55 ms | 0.28 s | 2.2 us / 112 us |
| Sea | `tfcs` | 15 us | 45 us | 0.17 ms | 1.3 us / 36 us |
| Jumbo | `spwf` | 1.23 ms | 450 ms | 2.16 s | 273 ns / 19.3 us |
| Jumbo | `gate` | 0.32 ms | 239 ms | 1.89 s | - |
| Jumbo | `sps` | 1.02 ms | 332 ms | 1.90 s | 1.8 us / 149 us |
| Jumbo | oracle gate-rejected | 0.22 ms | 61 ms | 1.54 s | - |
| EDF (8 games, partial) | oracle menu, payable | 25 us | 160 us | 0.5 ms | - |
| EDF | oracle menu, unpayable | 0.9 ms | **327 s** | **327 s** (632,916 applies: `land:Adarkar Wastes + Peregrine Drake + Living Wish`) | - |
| EDF | oracle gate-rejected | 0.2 ms | 0.34 s | 1.87 s | - |

(The Sea numbers are from `d2-sea200`, which ran `MTG_REPLAY_PREFILTER_VERIFY=1`; that inflates the relaxation-refused
queries only. The H5 estimates below are from `d3-seajumbo200`, without it.)

**Estimated whole-game CPU change (H5: game CPU - replaced sites + outer calls x D's median):** Sea **+235%**, Jumbo
**+9,550%**. One apply on a rollout board costs 20-45 us (median, at the sites), against 0.25-2 us for today's walk,
so even the engine-first-only case is 10-100x a walk; the search multiplies it.

### 6.3 Applies per query by outcome (`MTG_REPLAY_STATS`, Sea + Jumbo oracle arm, 237,847 queries)

| outcome | share | applies mean / max | us mean |
|---|---|---|---|
| relaxation refused | 6.1% | 0 | 1.3 |
| engine's first payment | 13.2% | 1 | 59 |
| found by backtrack | 0.12% | 14.7 / 123 | 959 |
| found in another order | 0.02% | 225-758 / 982 | 15,000-20,000 |
| unpayable after the full search | **79.2%** | **160 / 23,793** | **3,647** |

## 7. Extra search, for the USER's review (§9.3 item 7)

Every branch point beyond the engine's first payment is recorded per query in `Verdict::stats.uses`.

| site / choice point | what it branches on | fires | leaves p50 / p99 / max | share of D's solve time | est. share of game CPU (H5) | why it cannot be solved directly | alternative |
|---|---|---|---|---|---|---|---|
| `minpay-backtrack` | at a failed (or stranding) payment j, each of the oracle's minimal payments of j's bill, the engine paying everything after; chronological from the failure back to payment 0 | 41.4% of Jumbo queries, 40.6 fires per query; 22.7% of Sea queries, 14.9 per query | 6 / 2,240 / 37,814 (Jumbo); 8 / 2,283 / 59,858 (Sea) | 28.7% (Jumbo), 15.9% (Sea) | 255% (Jumbo), 582% (Sea, verify-inflated) | the engine pays one payment at a time; a line-complete answer needs the joint choice, and D has no model to compute it | tried: the dead-frontier memo (Pareto, 7.4 M hits on Jumbo) and the frontier bound (5,000 cuts); planned: a cheaper relaxation would not change the shape, only A's flow model removes the applies |
| `order-search` | every other order of the line's ENABLER casts (plain casts last, the §6.1 fold), each engine-first then backtracked | 38.3% of Jumbo queries; 18.8% of Sea | 23 / 6,842 / 96,929 (Jumbo); 21 / 6,038 / 152,284 (Sea) | **93.5% (Jumbo)**, 48.3% (Sea) | **830% (Jumbo)**, 1,765% (Sea, verify-inflated) | NearestPayable needs some order to pay or proof that none does; a refusal must try every enabler order | tried: the plain-last fold (cuts Sea's 4-Aura lines from 360 to <=12 orders); planned: none inside D -- the order dimension is where A's resource model is exact without enumeration |
| `tap-ahead` / `tap-choice` / `batch` backtracks | the same backtrack at an untap ritual's tap-ahead, a non-mana tap choice, a joint prepay | not seen on Sea / Jumbo; EDF pass partial | - | - | - | as above | - |

D adds **no** searched tap mode and **no** plan option: every choice it makes is a payment choice under the mana-payment
exemption, and its result is a certificate the engine replays.

## 8. Targeted re-checks after the fixes

Every plan of the audited turn, oracle shadow, binary before (`d5`) and after (`d6`, `HEAD`) the R1 / R2 fixes:

| repro (Jumbo) | plans | before: refuses an engine-paid plan | before: refuses an oracle-paid plan | after | false payables after |
|---|---|---|---|---|---|
| 30900023 T3 (Chariot of Victory) | 76 | 2 | 0 | 0 / 0 | 0 |
| 30900035 T6 (Utopia Sprawl + Jumbo Cactuar, R2) | 452 | 1 | 1 | 0 / 0 | 0 |
| 30900179 T4 (Nylea + Tooth and Nail + Forest) | 1,877 | 88 | 0 | 0 / 0 | 0 |
| 30900001 T3 (2 Chariot + Green Sun's Zenith) | 86 | 10 | 0 | 0 / 0 | 0 |
| 30900034 T4 (2 Chariot + Greaves + Tooth and Nail + Satyr) | 496 | 25 | 0 | 0 / 0 | 0 |

**Jumbo 200 re-pass on `HEAD`** (`logs/mana_shadow/d6-jumbo200`, oracle shadow, play IDENTICAL): agreement with the
engine 211,178 / 211,272 (**99.96%**, was 99.80%); D refuses an engine-paid plan **3** times (was 335); D refuses an
oracle-paid plan **3** times (was 7); **0 false payables**, 28,287 certificate passes. The 3 + 3 left are one group,
**R2b**: the pre-apply relaxation still refuses `Utopia Sprawl + Jumbo Cactuar` (seeds 30900166 T5, 30900173 T4) and
`Forest + Overgrowth + Jumbo Cactuar` (30900006 T3) with 0 applies; `MTG_REPLAY_PREFILTER=0` is the workaround. Its
supply source is not identified yet (a land-Aura board the credit table under-counts, or an enumerated cost above the
live one). Fix location: `LineCredit` / `StepCredit` / `PrefilterPre`, local; the cheapest safe fix is to stand the
relaxation down whenever the line casts a land Aura onto a board that already carries one.

The 283 Jumbo plans D pays and the oracle refuses (up from 27, because the unhooked engine apply now answers them) all
replay under H4: they are oracle gaps, not D defects.

## 9. How D behaves against the §9.4 bar

- Every residual group is local and small (R1-R3 fixed, R4-R5 are harness questions): **promising on correctness.**
- Certificate false payables: 0 after R3 (one local group): **promising.**
- "The search cannot finish typical decisions": at unlimited budget it does finish (no Capped), but the typical
  enumerator question costs 0.3-1.2 ms median and a tail of seconds to minutes (EDF 327 s for one plan); the cost is
  dominated by typical unpayable-line proofs, not by a tail a priced bound could handle. **Not promising on cost, as the
  enumerator's payability authority.**

What D is good for, measured: (1) the applier's line-complete payer (M2 of §10): on menu plans the engine's first payment
answers 99.5% (Sea) of queries at one apply, and the backtrack finds the rest (297 on Jumbo); (2) certificates for the
decisions where the oracle is CAPPED; (3) an exact reference beside prototype A.

## 10. Remaining work, in order

1. R2b (§8): find the supply source the relaxation misses on the three Jumbo repros, or stand it down there. Then a
   Sea + Jumbo `--mode both` re-pass on `HEAD` (the oracle-shadow re-pass on Jumbo is done, §8).
2. EDF / Niv / Elves / AA passes (EDF ran 8 games partially; its tail is in §6.2).
3. R4 / R5 are harness questions (land drop in subset queries; `consider`'s deferred admits).
4. If D is kept as the applier-side payer only: drop the order search and the relaxation from that use (the applier asks
   about one plan the enumerator already chose), which removes 93% of its cost there.

## Appendix: the design as built

- `ReplayLine` (ManaOracle.cpp): `ApplyUnhooked()` (the engine's own apply), `Apply(script, engine_tail)` (the oracle's
  hook: scripted entries, then engine steps or the frontier), `Options(frontier)` (Realize's table: `MinimalPayments` /
  `TapAheadOptions` / `TapChoiceOptions` / the joint prepay's skip, line surplus, payment-context scopes),
  `Dominated` / `MarkDead` (the dead-frontier memo, keyed like Realize's Pareto prune).
- `ReplaySolver` (`MTG_MANA_SHADOW=replay`): empty line Payable; a one-payment `tfcs` query answered from the payment
  table; the relaxation (flat + Hall over the board plus a per-step supply credit, only when every step is bounded);
  engine first (unhooked, then hooked); the minimal-payment backtrack with the frontier bound and the dead memo; the
  enabler-order search (NearestPayable only). Every apply is priced (`MTG_REPLAY_APPLY_UNITS`, default 40 units); with
  a budget the answer can be Capped, never without one.
- Flags (all diagnostic; defaults are the measured configuration): `MTG_REPLAY_PREFILTER`, `_PREFILTER_VERIFY`,
  `_ORDERS`, `_ORDER_FOLD`, `_DEAD_MEMO`, `_FRONT_BOUND`, `_UNHOOKED_FIRST`, `_APPLY_PLAN_SCOPE`, `_STATS`, `_TRACE`
  (+ `_TRACE_TURN`, `_TRACE_SITE`), `_VERIFY`.
- Unit tests: `test/unit/test_manasolve_replay.cpp` (empty line, engine-first certificate replay, relaxation refusal,
  never Capped without a budget, Capped with a tiny one, land-Aura credit, the `tfcs` table).

