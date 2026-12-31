# TurnSolver.cpp 102655-107430: subset folds, enumeration setup, and the per-subset mana section

Follow-up to `TurnSolver_cpp_8.md`: the first half of what that report did not read closely. Line numbers are `src/ai/TurnSolver.cpp` in the
snapshot unless named. Read only; nothing was built or run.
**READ** = seen in the code. **COUNTED** = a script or grep count. **DOC** = recorded in the repo. **INFERRED** = my reasoning.

## What the stretch looks like

| Lines | What | State |
|---|---|---|
| 102686-102733 | enumeration charge | Off by default, waiting for a USER decision. Leave |
| 102735-103048 | late-bound Aura hosts | Sound; repeats work per plan (8x-2) |
| 103050-103394 | cycle-seed folds | Healthy |
| 103396-103942 | mana ceilings used by the rescue, Aura line bound | Sound; board half recomputed per subset (8x-1), one dead output (8x-6) |
| 103945-104070 | Lodge untap fold | Healthy |
| 104073-105150 | setup of the enumerator | 31 passes over the candidates (25 `for (const Action& ...)`, 6 indexed) and 5 over the battlefield, COUNTED |
| 105151-107430 | the per-subset body | 2,280 lines; 61 loops over the selection, 4 over the battlefield, COUNTED |

I found no rules bug that changes a game today. The advice is mostly about repeated work and structure.

## Findings, most valuable first

### TurnSolver_cpp_8x-1. The mana rescue asks the board the same questions for every refused subset (inefficiency, high)

- **Evidence (READ).** `exec_feas_rescues` (106400-106820) runs once per subset that a mana gate refuses. `state` does not change during the
  walk, yet each call can redo:

| Board question | Where | Note |
|---|---|---|
| Is a "new creatures gain haste" permanent out? | 106536-106542 | Same test already done at 104300-104306 (`live_enter_haste`), but that variable is local to its block |
| How many untapped land-untappers? | 106728-106732 | `ready_aura_untappers` at 104377-104385 is close but **not** the same test (it also needs `CanTapNow` and counts `untap_target_land`). Keep both numbers |
| Are the board's permanents ones the ceiling can price? | 103612-103621 | Plus `LiveSacPayOutlet` |
| Lands and Three Tree City | 103508-103523 | Only the creature count depends on the subset |
| Devotion land, its feed cost, board devotion | 103891-103904 | |
| Whitelist and list of mana units for the Aura bound | 103708-103743 | Then `AvailableManaPool(state)` again at 103747, which the caller already holds as `pool` |

  `EfTotalDefPlain` (103449) likewise re-reads about 25 card fields per member per subset, for an answer that is fixed per candidate.
- **How often (DOC, in the comments).** Beasts' bench: 112,150 of 114,008 rescue walks failed (103401). Shrines seed 121: 122,129 Aura-line walks (103626).
- **Change.** One lazily built `EfBoardFacts` per enumeration (built on the first refused subset, so decks that never get here pay nothing), and one
  `plain` byte per candidate. Pass both to `EfTotalCeilEligible`, `EfScalarMemberSupply`, `EfDevotionTotalTerm` and `AuraLineProvablyShort`. Keep
  the present signatures as wrappers: `TurnSolver::AuraLineShort` (103873) is a test entry point.
- **Size.** About 120 lines touched. **Play:** same. **Risk:** low; the four existing `_VERIFY` flags check it.
  **Gain:** not measured; take an instruction count on Beasts and Shrines first. **Effort:** M.
- **First step (S).** Hoist `live_enter_haste` out of its block and pass `pool` into the Aura bound.

### TurnSolver_cpp_8x-2. Late-bound Auras rank the same hosts again for every plan (inefficiency, medium)

- **Evidence (READ).** For one Aura slot, three things are fixed for the whole enumeration: which battlefield hosts are legal, each host's deck
  rank, and whether it is a mana creature. They are worked out again:
  - per subset: `SubsetHasAuraOnUncastCreatureLB` (102892) builds the full list of legal hosts, with a battlefield scan per host, only to ask whether it is empty;
  - per plan: `BindAuraLateHosts` builds it again (102927), then finds each host's card twice more by scanning the battlefield and hand (103003, 103013).
    It allocates `alts`, `pick`, `fast_pick` and one `rank` per Aura (102923-102998).
- **DOC.** The Accomplished Alchemist ledger records 434,001 bindings in one game with the fast path checked against the full one, and 0 disagreements.
- **Change.** In `BuildAuraLateBind`, store each slot's hosts sorted by (rank high to low, non-mana creature first, option order), with a "legal on the
  battlefield" bit per host and an "always has a host" bit per slot. The subset test becomes one bit in the usual case. Binding becomes "first legal host in
  the list". Keep the full odometer (103021-103037) for its real case: a host with its own Aura bonus (Kor Spiritdancer) or Bruna's attack trigger.
- **Size.** About 100 lines touched, 30 fewer. **Play:** same. The sort must be stable, because ties go to option order.
  **Risk:** low; run `MTG_AURA_LATE_BIND_VERIFY=1` once. **Effort:** S-M.

### TurnSolver_cpp_8x-3. Lift the 420-line rescue out of the per-subset body (refactor, high)

- **Evidence (READ).** `exec_feas_rescues` is a lambda in a lambda in a 7,885-line function. It is called from four places (106839, 106997, 107006,
  107020) and remembers its answer in `exec_feas`. It has clear inputs: the selection, the two pools, `combined`, the reducer flags and the haste tables.
- **Change.** Make it `static bool ExecFeasRescue(const EnumFacts&, const SubsetBill&, const char** label)`. `SubsetBill` holds `combined`,
  `noncreature_combined`, `eff`, `eff_nc` and `credited`. This is the best first cut of the hot body, because the lambda runs only on refused
  subsets: a call boundary costs nothing on the common path.
- **The other seams, from reading it** (finer than 8-6 gives):

| Lines | Step |
|---|---|
| 105153-105498 | reject filters |
| 105500-105513 | early {X} drop |
| 105515-105585 | sum the bill |
| 105587-106170 | same-turn credits (11 separate credits, one debit) |
| 106172-106305 | flat test and partial domain widen |
| 106307-106390 | fresh mint, sequenced ritual |
| 106392-106820 | the rescue |
| 106821-107025 | mana and colour verdicts |
| 107026-107151 | cast caps, order rules, self-damage |
| 107153-107247 | fill and win projection |
| 107248-107384 | drops that spare a lethal subset |

- **Size.** 430 lines moved. **Play:** same. **Risk:** low. **Effort:** M. Do it together with 8x-1.

### TurnSolver_cpp_8x-4. The filter-land rescue is fixed to two casts of two card shapes (bug, medium; low frequency)

- **Evidence (READ).** 106840-106862 admits a subset that needs a filter land's second mana only when it has **exactly two** actions and they are
  Treasure Hunt + Land's Edge, or a cascade spell + Land's Edge. The flags at 106845 are filled only when `sel.size() == 2`, so the cascade
  branch has the same limit. A third action in the plan, or any other pair, is refused at every budget.
- **DOC.** `handoff-mana-chain-to-claude-2026-11-17.md:740-746`: a broad version was tried. It "moved 24 smoke/regression rows across other decks and made four
  searched games slower", and was rejected. This is a rejected **form**: it admitted plans on an optimistic total without checking that they pay.
- **Change.** Ask an exact payer instead of naming the shape. `SubsetPayableAsExecuted` is already used this way at 106815 for land Auras. For a subset with
  a ready filter that the flat pool refuses but the optimistic total allows, admit it only if that payer pays it. Then drop the size and shape tests.
- **Check.** I read the gate; I did not find a specific game that loses to it. Count first how many more subsets the exact payer would admit.
- **Size.** About 25 lines. **Play:** yes, on decks with filter lands. **Risk:** medium: more payer calls per refused subset. **Effort:** S + A/B.
- **Also.** `hunt_edge_pair` starts as "has two actions" and later means "is Hunt + Edge". Use two names.

### TurnSolver_cpp_8x-5. The sequenced ritual block cannot run at default settings (dead-code, medium; part needs the USER)

- **Evidence (READ).** `SeqRitualCreditMode()` defaults to 1 (68213), and `seq_on` needs 2 or more (106328). So 106322-106390 and 106892 never run by default:
  about 70 lines, with two lambdas and three state variables in the hot body.
- **DOC** (68126-68209). Mode 2 was measured twice (last 2026-08-18) and refused both times: Dragonstorm lost, and 21 of 208 references stopped replaying. Mode 3 was
  a measuring aid that gave the same results as mode 2 on every row.
- **Delete now.** Mode 3 (`seq_spend`, 106329-106336, 106375-106381). Its question is answered. About 15 lines, no play change.
- **Ask the USER.** The comment leaves "mode 2 for Hinata only" open as a USER decision. If the answer is no, delete the whole block, `ProbeSeqReject` and
  `MTG_SEQ_PROBE` (68526-68540 on). Keep mode 1: the greedy solver uses it.
- **Also.** 68126 says "default OFF"; the default is mode 1.
- **Size.** 15 lines, or about 100 with a "no". **Play:** none at default settings. **Risk:** low. **Effort:** S.

### TurnSolver_cpp_8x-6. Leftovers of the deleted colour half (dead-code, low)

- **Evidence (READ).** The colour half of the total ceiling was deleted on 2026-12-03 (106759-106761). Still there:
  - `const bool colour_short = false;` (106762), tested at 106764;
  - `EfDevotionTotalTerm`'s output `x_out` (103887-103894, 103941). Its only reader is one debug print (106799);
  - 103883-103884, which says "the colour check below credits the fed tap".
- **Change.** Remove all three. **Size.** About 12 lines. **Play:** none. **Risk:** none. **Effort:** S.

### TurnSolver_cpp_8x-7. The {X} waste rule is asked twice with the same arguments (inefficiency, low)

- **Evidence (READ).** When `xw_nowin` is set, 105502-105513 calls `XCastBelowMax` for each {X} cast and returns if any says yes. 107124-107133 then repeats the
  same loop with the same arguments. A subset that reaches it with `xw_nowin` set has already answered no. I read both overrides (`DecisionProviders.cpp:66645`, `80233`):
  neither changes any state, though the second scans the battlefield.
- **Change.** `if (!iren_waste && (!xw_nowin || XwasteEarlyVerifyOn()))` at 107124. The verify run needs the late test, so keep that term.
- **Size.** 1 line. **Play:** same. **Risk:** none. **Gain:** Hydras and Lifegain Heliod only. **Effort:** S.

### TurnSolver_cpp_8x-8. A card name compared where the parameter already answers (style, low)

- **Evidence (READ).** 106546-106548 asks for `other_nontoken_enters_counter_haste > 0` **or** the name "Surrak and Goreclaw". `cards.json:16779` gives that card the parameter,
  and a grep finds no other card with it. The second half can never decide anything.
- This corrects 8, which lists the comparison as one that "should become a card parameter": it already is one.
- **Change.** Delete the name test. **Size.** 1 line. **Play:** same. **Risk:** none. **Effort:** S.

### TurnSolver_cpp_8x-9. Small near-duplicates (refactor, medium)

| Repeated code | Where | Replace with |
|---|---|---|
| "Take N off the generic of both bills" | 105966-105967, 105995-105996, 106017-106018, 106038-106039, 106067-106068 | `bill.CreditGeneric(n)` |
| Add a cost field by field | 105632-105634 (known), 105681-105683, 105707-105709, 105794-105797, 105813-105816 | `AddCostCarryingHybrids`, see below |
| "Each distinct host once" with `seen[8]` | 106570-106582, 106597-106607 | one pass that fills both totals |
| Hold back `t` domain sources from a pool | 106226-106235, 106271-106280 | `HoldDomainSources(pool, mask, t)` |
| Colour mask to pool | 105897-105910 (a five-way `switch`), 106283-106287, 106299-106303 | the `widen.Add(color, n)` form of the last two |
| Aura on an uncast creature | 101734-101766, 102881-102913 | one function taking an optional `AuraLateBind`; the comments already promise "verbatim" |
| Cycle-seed contexts: find a seed, then scan the board for the replacer | 103078-103096, 103105-103121 | one context with both sets of fields |

- **On the cost sums.** The four new sites drop the hybrid data, which `AddCostCarryingHybrids` exists to keep (105537-105540). The same slip caused a real miss in the domain credit
  (`scaling-source-widening.md:143-148`). It looks **latent** here: the hybrid mana creature I checked, Deathrite Shaman, gets no haste credit at all (24472).
  I did not check every minter and magnet card.
- **Size.** About 90 lines removed. **Play:** same with today's cards. **Risk:** low. **Effort:** S.

### TurnSolver_cpp_8x-10. About 200 lines of print-only code inside the hot body (style, medium)

- **Evidence (READ / COUNTED).** In 104073-107430 there are 14 `mcstats::`, 16 `gefcensus::`, 10 `shapestats::` lines and nine mentions of `MTG_DBG_MULTI`. The large blocks:

| Block | Lines | Note |
|---|---|---|
| Sequence-chain dump and arming | 104883-104914, 105283-105324 | builds a vector of all candidates in a lambda at level 3 |
| Mint inputs | 105725-105743 | |
| Rescued/"big" equip census | 106030-106037, 106042-106056 | runs only while metalcraft is live |
| Total-ceiling mismatch report | 106766-106801 | |
| Reject label compared as text | 106942-106949 | `strcmp` chain over `_ct.label` |
| Irencrag co-occurrence counts | 107066-107076, 107091-107113, 107258-107267 | under `MTG_ROLLOUT_STATS` |
| Shard Volley lethal audit | 107275-107321 | applies the plan and runs combat |

- **Not dead.** `shard-volley-hold.md` says to re-run the Shard Volley audit after any change to Light Up the Stage, so keep it.
  `MTG_DBG_MULTI` is already on the keep list.
- **Change.** Move each block to a named function outside the body, so one line stays at the call site. Make the label an enum with one name table; the `strcmp` chain
  then becomes an array index. Ask whether the three Irencrag blocks (and 2026, 2057-2059, 3298-3316) are still wanted. If not, about 60 lines go.
- **Size.** About 200 lines moved. **Play:** none. **Risk:** none. **Effort:** S-M.

### TurnSolver_cpp_8x-11. Wrong or outdated comments and labels (docs, low)

- 102773: the Aura late-bind totals print only under `MTG_GREEDY_UNTAP_K_DOM_STATS`, a flag of an unrelated fold (73223). Give it its own name, or name both folds in the flag.
- 103220-103229: `[seed-walk-fold]` prints to stderr at every exit in which the fold fired. The other summaries in the stretch need a flag.
- 106900: "SolveWithLookahead 9446/9467" are old line numbers; that function is now near 161021. Use the function name.
- **Size.** About 10 lines. **Play:** none. **Effort:** S.

### TurnSolver_cpp_8x-12. `std::function` around the hot body for no reason (inefficiency, low)

- **Evidence (COUNTED).** `eval_and_push_body` is declared at 105083, assigned once at 105151 and called only through the wrapper at 105140. Every subset pays an indirect call,
  and the compiler cannot see through it.
- **Change.** Make it `auto eval_and_push = [&](...)`, defined where it is assigned, and drop the wrapper and the declaration. `ds_on_push` (105089) really is reassigned
  (109136, 109141, 109569), so leave it.
- **Size.** 4 lines. **Play:** same. **Risk:** low; compile time or stack use may change, so check both. **Gain:** very small. **Effort:** S.

## Healthy, or left alone on purpose

- **Cycle-seed folds, Lodge fold, Aura line bound.** Each states its proof, stands down on anything it does not know, and has a verify mode. I found no missing case in the current decks.
- **The colour-presence gate and new colours.** I suspected that a colour added by a permanent cast in the same plan was missed at 106990. It is not:
  `ComputeAvailableColors` (10111) already widens for hand cards.
- **One latent gap.** The credit for creatures hastened by a permanent already in play (105591-105599) adds mana but does not widen the colour gate, unlike the equip version (105865). Only
  Surrak and Goreclaw does this, and its deck is mono-green. Set the colour bits there if a multicolour deck ever gets it.
- **`MTG_COST_REFRAME`** (106893-106933) looks dead but is used by `scripts/analyze_deck.py` (already recorded).
- **The reducer lists** at 104410, 106474 and 106910 are already in `TurnSolver_cpp_1y-9`.

## Coverage

- **Unread stretches in the first report**, in order: 102655-104071, 104073-105151, 105151-107430, 109030-109763, 109851-110402, 110760-111957, 111958-112804,
  113100-113240, 113300-113363, 113490-113942, 113970-114199, 115690-116300. About 9,600 lines.
- **My half:** the first 4,776 lines, 102655-107430. I read all of it, code and comments.
- **Not in my half:** everything from 109030 on. Lines 107431-109029 were read closely by the first reviewer.
- **Helpers outside the range** were opened only to check a claim: 10085-10215, 10318-10398, 10838-10960, 11925-12010, 24435-24480, 24640-24720, 68120-68235, 71740-71768, 101722-101766.
- **Not done:** no history queries, no measurement, and no full comparison with the matching code in `Solve` (74000-77300).
