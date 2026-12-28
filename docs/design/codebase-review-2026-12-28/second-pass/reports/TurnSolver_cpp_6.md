# TurnSolver.cpp lines 72688-87225: the greedy solve, the plan traits, the whole-turn prepay

Snapshot `build/scratch/review2/tree`. All lines are `src/ai/TurnSolver.cpp` unless another file is named.
READ = seen in the code. COUNTED = a grep, stated. INFERRED = my reasoning, not run. Nothing was built or run.
"Byte-identical" means expected to be; smoke digests must confirm it.

## Outline of the region

| Lines | Block | Size | What it is |
|---|---|---|---|
| 72719-72873 | `TurnSolver::Solve` | 155 | Memo and verify shell round `SolveUncached` |
| 72892-73187 | credit helpers, `LethalCutKillIsReal` | 300 | Aura swap, counter ping, kill trigger, spectacle, lethal check |
| 73209-73592 | three greedy folds | 385 | Untap count / tutor target / Aura host |
| 73616-74000 | trick stack credit, self-haste rider | 385 | |
| 74006-74493 | Orchard prefixes, crack-first | 490 | |
| **74495-78125** | **`SolveUncachedBody`** | **3,631** | Greedy subset walk. Its `consider` lambda alone is 75155-76512 (1,358 lines) |
| 78137-78260 | `TapForCostDirect`, exact payability probes | 125 | |
| 78274-78763 | `landdrop`, `bp-probe`, `bp-empty`, `bp-cands`, prepay probe | 490 | Diagnostics only |
| 78787-79000 | prepay helpers | 215 | |
| 79006-79443 | `ComputePlanTraits` | 438 | |
| 79465-80453 | continuation traits, human demand, doubler deferral, Orchard colours | 990 | |
| **80455-83783** | **`BatchPrepayMainCasts`** | **3,329** | Joint payment of a turn's casts |
| 83801-84664 | prefix cache, line keep-back, line-pay walks | 865 | |
| 84696-84890 | breakpoint-node switches, trailing order | 195 | |
| 84892-86508 | human line pin, joint pay, unpayable prune, trailing order | 1,615 | |
| 86516-87225 | apply helpers and log text, `ApplyPlanDirectOnce` | 710 | |

Caller counts: I grepped every function name in the range across `src test tools`. **Every file-local function has a caller.**
The only members without a production caller are in finding 12.

---

## Findings, most valuable first

### TurnSolver_cpp_6-1. The payer contains three rules that match one exact board of one deck
- **Evidence (READ).** `BatchPrepayMainCasts` refuses to prepay in three blocks, each gated on
  `strcmp(ResolveProvider(state).Name(), "Worldfire") == 0` plus literal card names:
  - 80597-80618: Ponder, then Keldon Halberdier, on exactly 1 Mistrise Village + 1 charged Mercadian Bazaar +
    1 Sandstone Needle + 1 Mountain "and nothing else". The comment names seed 30104489.
  - 80623-80648: Ponder + two Personal Tutors, Feat and Brainstorm in hand, exactly 1 Steam Vents + 1 Bazaar + 1 Skerry + 1 Bloom.
    Written for seed 30312405 (`handoff-mana-chain-to-claude-2026-11-17.md:2002-2012`).
  - 80655-80677: Ponder + Mystical Tutor, Feat and Worldfire in hand, 2+ Skerries + Bloom + Vents. The comment names seed 30087401.
- Each fires only if `acts` is in that exact vector order.
- **It is a pattern.** COUNTED: `grep -c 'Name(), "Worldfire"' ManaPayment.cpp` = 19, and 77 distinct `"MTG_WF_*"` names in `src`.
  The earlier review (providers 9) named JumboCactuar, MidrangeBurn, Mill and the `dynamic_cast`s, not these.
- **Why it matters.** Each rule repairs one position. The same mistake (the batch spends a scarce colour a later draw needs)
  stays on every neighbouring board and in every other deck. It also puts per-deck judgement in the engine.
- **Change.** Take the shared cause: a batch that opens with a cast whose resolution changes the hand or reads the board
  (Ponder, a tutor) should pay in order when the batch would tap the last source of a colour a card still in hand needs.
  `HumanPrepayDemandHolds` (79637) already computes that demand for human play. Until then, move the three into one
  `WorldfireProvider::DeclinesBatchPrepay(state, acts)` hook with today's answers.
- **Size.** Moves about 80 lines; the general rule could delete them and a good part of the 19 siblings.
- **Play.** The hook: byte-identical. The general rule: moves play, needs an A/B.
- **Risk.** Low / medium. **Effort** S for the hook, L for the rule. Worldfire mana work may be active: ask its owner first.
- **Side fact.** The double-tutor skip "alone changed no misses" (same document, line 2010); it only works paired with
  `MTG_WF_DOUBLE_PERSONAL_BLOOM_BLUE`. If one goes, both go.

### TurnSolver_cpp_6-2. The rules that make a subset legal are written out twice, once per walk
- **Evidence (COUNTED by name).** `consider` in the greedy solve (75268-75391) and the search's enumerator (105336-105468) call
  the same rule functions in the same style. Pairs: 75268/105336, 75271/105340, 75285/105354, 75303/105377, 75307/105383,
  75322/105397, 75329/105405, 75346/105424, 75357/105433, 75360/105435, 75364/105439, 75374/105449, 75391/105468.
- The mana credits after them are copied too: affinity 75666/105963, mint and Heroism 75583-75662 / from about 105667,
  exact ritual colours 75780/107004, rock costs 75520-75534 / 105626-105637.
- The `any_*` scans are also paired: 74646-74816 / 104158-104541 (ritual, colour ritual, rock, sac float, affinity, reducer,
  splice, accel, filter).
- **Cost.** A new card rule must be added in both. A miss lets the greedy tail take a line the search calls illegal, or the
  reverse. Comments already say "one helper, so the greedy/rollout policy plans the same turns the search does".
- **Change, in three steps.** (a) `CandidateTraits ScanCandidates(state, cands)` for the `any_*` flags. (b)
  `bool SubsetRuleRejected(const SubsetFilterPre&, state, cands, sel, WalkKind)` for the rule list, with the real differences as
  explicit `WalkKind` branches. (c) one function for the credits, returning `eff`, `eff_nc` and the credit amounts.
- **Size.** Touches about 500 lines, removes about 250. **Play.** Byte-identical if order is kept.
- **Risk.** Medium: the order decides which statistics counter fires, and the two lists differ in places. Diff them first; each
  unexplained difference is a possible bug worth its own look. **Effort** S for (a), M for (b), M-L for (c).

### TurnSolver_cpp_6-3. Seven copies of "try one line, verify it, else restore the best"
- **Evidence (COUNTED: `grep -n '\bsaved_best\b'` gives 7 save/restore pairs).** Save/restore lines: storm go-off 76603/76627,
  Displacer go-off 76678/76750, persist loop 76808/76836, board lethal 76878/76889, pump lethal 76960/76976, equip route
  77031/77061, coin route 77083/77101. Each copies five variables (`best`, `best_mask`, `best_sel`, `best_fill_j`,
  `best_fill_action`) out and back: a `Plan`, a vector and an `Action`.
- An eighth, partial save is at 77621/77716 (value-bound verify). It omits the fill action. Harmless today, since that path
  excludes `{X}` costs, but it is the slip this shape invites.
- **The copies have drifted on "did we win".** The storm cut (76621) and the unprojected Displacer cut (76733-76734) also require our own
  life above 0. The projected Displacer cut (76691), the persist loop (76834) and the coin route (77093) do not. The equip
  route accepts projected attack damage instead (77044-77045). INFERRED: a line that kills both players could be returned as a win at
  the three sites without the life test. I did not find such a line.
- **Change.** `struct BestPick { Plan plan; int mask; std::vector<int> sel; int fill_j; Action fill; }` plus
  `bool TryVerifiedCut(std::vector<int> sel, Accept, Verify)`. Put the "opponent lost and we did not" test in one helper.
- **Size.** Removes about 80-100 lines. **Play.** Byte-identical for the refactor. Adding the life test may move play; do it separately.
- **Risk.** Low. **Effort** S-M.

### TurnSolver_cpp_6-4. Seven identical rollbacks inside `BatchPrepayMainCasts`
- **New evidence for mana 8** (which proposed one snapshot object). All seven are now textually the same six statements:
  82029, 82153, 82224, 82441, 82743, 82903, 82977. The graveyard restore is in all seven, so the gap mana 8 reported
  is closed in this snapshot and the object can be introduced with no change of behaviour.
- **The "keep the best so far" half is also copied:** 82639-82645 / 82665-82667 / 82680-82682 / 82685-82690, and
  82890-82897 / 82932-82938 / 82943-82949. They differ in one respect: 82689 restores energy always, 82948 only
  when `energy_restore` is on. That matters only with `MTG_PREPAY_ENERGY_RESTORE=0`.
- The seventh statement sits on one very long line (`state.opponent_lost_life_this_turn = ...; ...Restore(state); if (gy_fuel_live) ...`),
  which is where a missed field would hide.
- **Change.** `struct PaymentState { battlefield, float, both lives, life-lost flags, graveyard?, energy; Save(); Restore(); }`.
- **Size.** Removes about 70 lines. **Play.** Byte-identical. **Risk.** Low. **Effort** S.
- **Speed option.** The shrink loop copies the whole battlefield per trial (82903) and per improvement (82932). The comment at 82762-82791
  already suggests tap-bit deltas. With one object, that becomes a change in one place.

### TurnSolver_cpp_6-5. Split the two 3,300-line functions along the seams they already have
- **Evidence.** `SolveUncachedBody` is 3,631 lines and `BatchPrepayMainCasts` 3,329: together 48% of this region.
- **`SolveUncachedBody`, proposed pieces:**
  1. set-up into a `GreedyWalkContext` (74495-75154)
  2. rule list (75257-75393) - finding 2
  3. credits and affordability (75398-76036)
  4. cast-cap and restrictor tests (76046-76134)
  5. projection and score (76150-76512)
  6. the seven short cuts (76533-77133) - finding 3
  7. grouping, auto-equip and folds (77185-77444)
  8. value-bound walk (77581-77717)
  9. odometer (77718-78090)
- **`BatchPrepayMainCasts`, proposed pieces:** early declines (80455-80800), bill building (80800-81335), hold ladder (81460-82030),
  staged solves for big spells, mixed batches and land Auras (82133-82760), shrink and spare counter (82762-83025),
  scaler guard and float labelling (83027-83783).
- **Start with the pieces that share least:** 8 (it uses about ten locals), 6, then the prepay's shrink block (82762-82958).
- **Why.** The lambda `consider` captures everything by reference, so no reader can tell what a step depends on. It also blocks
  moving either function to its own file (search 7).
- **Play.** Byte-identical. **Risk.** Medium for speed: `consider` is the hot path, so compare instruction counts, not wall time.
  **Effort** L in total, S-M per piece. Do findings 2-4 first; they shrink what has to move.

### TurnSolver_cpp_6-6. The subset bit mask overflows past 32 candidates, and a compatibility comparator hides it
- **Evidence (READ).** 75395: `int mask = 0; for (int j : sel) { mask |= (1 << j); }`, run for every subset. `1 << j` with `j >= 32` is undefined
  in C++; the comment at 73427-73436 relies on it "wrapping", which x86 does and ARM does not. That comment records
  75,881 of 186,698 Maze's End walks differing for this reason, so lists that long are common there.
- `CanonSubsetMaskLess` (73437) was added for the wide case and, by its own comment, equals `mask < best_mask` for indices 0-31.
  So the int mask is needed only by the mana-verdict cache, which is armed only for `cands.size() <= 32` (77754).
- **Change.** Call `CanonSubsetMaskLess` always (76483-76485 becomes one line) and build the mask only when `mana_cache_on`, as `1u << j`.
  Keep the `INT_MAX` attack-only sentinel, or replace it with a flag.
- **Size.** About 10 lines. **Play.** Byte-identical by the comparator's own argument. **Risk.** Low. **Effort** S.
- **Benefit.** Removes undefined behaviour from the hottest greedy loop, and a loop per subset on every board without the cache.
- **Optional, later.** The odd rule "index 31 counts as smallest" (also at 73482, 77605-77611) exists only to reproduce the
  sign bit. Dropping it moves tied greedy picks, so it needs accepted ground truth.

### TurnSolver_cpp_6-7. Delete `MTG_LEGACY_SOLVE`, the old full-powerset walk
- **Evidence (READ).** 77143-77178, default off. COUNTED whole snapshot: the flag appears only here and in
  `code-pruning-and-refactor-backlog.md`, which lists it (line 890) among "the oldest and the most likely to be retirable".
- It no longer does its job. The comment (77141-77142) says both routes "must produce byte-identical game results", but everything added
  since runs after it returns: group caps, auto-equip, the three folds, the mana bounds. It also loops to `1 << m`, which overflows at 31 candidates.
- **Change.** Delete the block and the second half of the comment above it. **Size.** About 38 lines. **Play.** Byte-identical.
- **Risk.** None found. The backlog says keep `MTG_LEGACY_*` "unless the user says the hatch has aged out", so list it for the USER. **Effort** S.

### TurnSolver_cpp_6-8. Settled levers in this region whose losing side can go

| Flag | Where | Default | Verdict found | What goes |
|---|---|---|---|---|
| `MTG_BP_PREFIX_PREPAY` | 84745-84791, call 98021-98023, `HeuristicArm.h:116, 1387` | off | "BUILT, MEASURED, REJECTED" on quality, +0.0200 (t 6.20), `bp-node-partition.md:320` | about 50 lines |
| `MTG_BP_NODE_D0ONLY` | 84705-84709, tests 36445, 147160, 150192, `HeuristicArm.h:119, 1390` | off | Its document says the affordable form "does not exist" as a separate option (1187); `MTG_BP_NODE_ROOTTURN` was adopted instead | about 15 lines, plus arms in `gen_stage1_gate.py`, `stage1_census.sh`, `wall_probe.sh` |
| `MTG_PREPAY_PRODUCER` | 78756-78758, test 80912 and its "tolerant" path | off | "closed OFF": its one rescue recovers at d8 b0 and it caused all four regressions (`search-recoverability-audit.md:225`) | the flag and the path past 80912 |
| `MTG_RESCUED_COLOR_GATE` | 75928, 75935 | off | Restores a check the comment above it calls wrong. No document or test names it | 2 lines plus 2 of comment |
| `MTG_LOTUS_PREFIX` | 42947, 74898-74906, 104532-104538, helper 42960, uses 71216, 71372 | off | "held behind a flag pending a tractability-vs-GT decision" | **Not deletable yet:** an open decision. Ask the USER |
| `MTG_ACT_HOLD_OUTER` | 79524-79573, calls 95025, 98657, 98732 | off | Removed 4 of 44,439 drops; "kept because it closes a real hole at the other two sites" (`trailing-activation-payment-hole.md:1077`) | **Keep**, or measure on a deck that reaches those sites |

- **Default-on switches with an equality argument in the comment**, whose `=0` side has no script or test user (COUNTED: whole-snapshot grep per flag):
  `MTG_PREPAY_FASTDECLINE` (80578, "BYTE-IDENTICAL by construction"), `MTG_SOLVE_AURA_PAYER_DEFER` (75175),
  `MTG_SOLVE_RESCUE_DEFER` (75178), `MTG_PREPLAN_SHARE` (86566), `MTG_GREEDY_TUTOR_TARGET_TIE` (73410). Drop the switch, keep the code.
  `MTG_GREEDY_ORCHARD_FLAT_FOLD` (74357) is named only in the two source files; check its proof first.
- **Play.** Byte-identical. **Risk.** Low. **Effort** S, in one batch with the deck owners told.

### TurnSolver_cpp_6-9. Copy-pasted blocks inside one function

| Lines | What | Fix |
|---|---|---|
| 73813-73830 = 73834-73851 | The recipient scan in `GreedyTrickStackCredit`. **Checked with `diff`: identical** | A `scan_all()` lambda; 18 lines go |
| 74544-74565 ~ 74576-74604 | Body-value prefix sums for paying and for sacrificing; only the rank function differs | One helper `BodyValuePrefix(state, outlet, rank)`; about 20 lines |
| 80988-81000 ~ 81002-81015 | Same coloured-reducer test for casts before `a` and vials after it | One lambda; about 10 lines |
| 79126-79129 = 79141-79144 ~ 79565-79571 | "Add this source if absent" on `act_src_nums` | `PlanTraits::AddActSource(int)` |
| 79148-79164 ~ 79258-79269 | The hazard test in `ComputePlanTraits`: same action kinds, same five board-wipe fields | `IsBoardHazard(action, def)`. A new board-wipe parameter must be added to both today |
| 79223, 79282, 79333 | Count copies of a name in hand | `CopiesInHand(hand, name)` |
| 82624-82628 = 82838-82842 | `flex` (colours a source makes) | One static helper |
| 77026-77028 = 77079-77080 = 74870-74874 | "First `ComboRoute` with `chosen_x > 3`". `route_win_j` holds it only when its lever is on | Compute once, unconditionally |

- **Size.** About 100 lines. **Play.** Byte-identical. **Risk.** Low. **Effort** S.

### TurnSolver_cpp_6-10. Cost sums written by hand drop hybrid mana
- **Evidence (READ).** `AddCostCarryingHybrids` (24758) and `SubCostCarryingHybrids` (78893) exist because a plain field-by-field sum loses hybrid symbols.
  Six places in the greedy solve still write the fields out: 75526-75528 (rocks), 75595-75597 and 75623-75625 (Treasure makers),
  76381-76382 and 76385-76386 (removing a ritual), and the search twin for rocks at 105632-105634.
- **Effect.** At 75526-75660 a hybrid symbol would count as free. At 76381 the removed card's symbol stays in the bill.
  COUNTED in `cards.json`: Manamorphose `{1}{R/G}` is the only hybrid-cost ritual (`ritual_floating_mana`), so 76381 is reachable: the test
  "does the turn still pay without this ritual" asks for a card that is no longer in it, so a wasted Manamorphose can be kept.
  I found no hybrid-cost Treasure maker; I did not check rocks exhaustively.
- **Change.** Use the two helpers. **Size.** About 14 lines become 6.
- **Play.** Byte-identical except decks with Manamorphose, where it may move. **Risk.** Low. **Effort** S.

### TurnSolver_cpp_6-11. Avoidable copies and repeated work
1. **`PermKDomKey` (73287) copies a whole `Action` to clear one field**, and calls it inside a pair loop (73329-73341): for a group of n
   activations, up to n x (n-1) copies and hashes. `Action` is 680 bytes (performance 8). The untap half already computes keys once
   (73349-73357), but copies the `Action` for its second key. *Change:* give `UntapKDomKey` arguments for the fields to blank, and
   compute each key once per group. About 15 lines. Byte-identical.
2. **`CollapseGreedyCreatureAuraHosts` (73576) copies an `Action` per host** to compare all but one field. Same remedy.
3. **`DropOpenLandEnablesCast` (78204)** asks `HandCardPayableExact(state, hd)` again for every candidate land, though that answer does not
   depend on the land. Each ask copies a `GameState` (78201). *Change:* remember the answer per hand card. About 5 lines. Byte-identical.
4. **About 14 separate loops over the candidates** set one flag each (74625, 74647, 74652, 74669, 74676, 74762, 74766, 74806, 74892, 74904, 74992,
   74996, 75102, 77495). One pass covers them (finding 2a). Small gain per solve.
5. **`std::function` for a recursive walk** at 77668, with `probe` rebuilt from `base` at each node (77677-77682). Only on the value-bound path. Measure first.
- **Risk.** Low. **Effort** S each. INFERRED gains: I have no profile for these.

### TurnSolver_cpp_6-12. Members nobody in production calls
COUNTED over `src test tools`:
- `CanonPhantomHoldCount` (79478, `TurnSolver.h:4251`): **no caller at all**. Delete; the trace printer (79481-79489) reads the counter directly.
- `DropLandEnablesCost` (78253-78260, `TurnSolver.h:3072`): only `test_fluctuator_order.cpp:349-352`. Its parts, `CostPayableExact` and
  `CostPayableWithLand`, are used by `DecisionProviders.cpp`, so the test can call those.
- `untapkdom::g_kept` (73217): printed at 73225 but never incremented, so `[greedy-untap-k-dom] ... kept` always says 0.
- `GreedyFoldTestCount` and `PlanProvablyUnpayableForTest` are deliberate test hooks: keep.
- `HumanStepVerbFor` (85264) is called only by a test, on purpose (it makes a new action kind fail to compile): keep.
- **Size.** About 20 lines. **Play.** Byte-identical. **Effort** S.

### TurnSolver_cpp_6-13. Diagnostics take about 700 lines of the region; share the printer
- **Evidence.** COUNTED: 12 destructor-based printers in the range (`~...(Dumper|Printer|Probe)`), plus `landdrop` (78274-78346) and
  the breakpoint probes (78375-78689), all between hot functions.
- `greedyaurahost` (73521) prints under `MTG_GREEDY_UNTAP_K_DOM_STATS`, another fold's flag.
- `Solve`'s verify mode counts twice: `g_calls`/`g_bad` and local `s_n`/`s_bad` (72791-72798).
- **Temporary code that stayed:** `g_tapdbg_oracle_apply` is marked "TEMP DIAG (claude1115/1119)" in three files, and `TapForCostDirect`
  reads `std::getenv("MTG_TAPDBG")` for presence (78139, 78154), so `MTG_TAPDBG=0` turns it **on**. That breaks the `EnvOn` rule in `CLAUDE.md`.
- **Change.** One `StatPrinter{name, flag, lambda}` helper in a header, and move the probes to a `SearchProbes` file. Read `MTG_TAPDBG` once through `EnvOn`.
- **Size.** Moves about 500 lines, removes about 100. **Play.** Byte-identical. **Risk.** `inline`/`static` order at exit. **Effort** S-M.

### TurnSolver_cpp_6-14. Comments that say the opposite of the code

| Line | Says | Code |
|---|---|---|
| 82762 | `MTG_PREPAY_SHRINK`, "default OFF -> byte-identical" | Default ON at 82792; the same comment says "ADOPTED default-ON" 20 lines later |
| 74900, 42956 | Rides `MTG_NO_LOTUS_PREFIX` | No such flag is read. It is `MTG_LOTUS_PREFIX`, default off (42947) |
| 77141-77142 | The legacy walk "must produce byte-identical game results" | See finding 7 |
| 84668-84680 | `MTG_BP_NODE_D0ONLY` is "OFF pending that decision" | The decision was taken: root-turn hosting was adopted 2026-09-02 (84698) |

- Also: many comments carry the whole history of a change (dates, seeds, percentages). At 75910-75928, 19 comment lines guard a 1-line flag.
  When a lever is retired (finding 8), move its history to the design document and leave the current rule.
- **Play.** None. **Effort** S.

---

## Areas that looked healthy
- `Solve`'s memo shell: refuses to store when a budget stopped the walk or the game was abandoned, and accounts for its memory.
- The three greedy folds: each states its soundness argument, stands down when a learned model is attached, and is covered by `MTG_GREEDY_FOLD_VERIFY`.
- `PrepayOutcome` and its 23 names agree in number and order, and every value is used.
- Every short cut in the solve except the projected ones is confirmed by applying the plan on a copy.
- The human line code compiles with "missing enum case" as an error, so a new action kind cannot be forgotten.

## Suggested order
1. Findings 12, 14, 6 and 9: small and byte-identical.
2. Findings 3 and 4.
3. Finding 8, and 7 with the USER's agreement.
4. Finding 2, then 5.
5. Finding 10, and finding 1 with whoever owns Worldfire.

## Coverage
- **Read closely (code, comments mostly skipped):** 72719-73592, 73616-73990, 74495-79443, 79465-79978, and in `BatchPrepayMainCasts` 80455-80735,
  80980-81040, 82600-82690, 82792-82955.
- **Skimmed (headings, flags, rollback sites, callers):** the rest of `BatchPrepayMainCasts` (80736-83783, except above), 83801-84890, 84911-85320, 85855-86021.
- **Not read beyond the outline:** 73990-74493 (Orchard prefixes and crack-first), 79978-80453 (exact doubler deferral, Orchard colours),
  85334-85760 (sequence pin), 86048-86508 (unpayable prune and trailing order), 86516-87225 (apply helpers and log text).
- **All of the range:** flag inventory, function list, caller counts, card-name comparisons.
