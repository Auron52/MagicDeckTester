# Check of TurnSolver_cpp_5x and TurnSolver_cpp_5y

I re-read the cited code for all 22 findings, plus callers and guards. Read and grep only; nothing was built or run.
Lines are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. INFERRED marks reasoning I could not test.
None of the 22 is already in `out/merged-*.md` as a listed item. 5x-3 overlaps E14 of merged-inefficiency.

**Result: 14 confirmed, 8 corrected, 0 refuted.** Three corrections would cause a defect if the original text were followed: **5x-5, 5x-12, 5y-2**.

## 5x

| Id | Verdict | What I found |
|---|---|---|
| 5x-1 | corrected, medium | The cap at 62025 is real, and `TeamPumpLethalCount` is unbounded. "Missing at every budget" is not shown, see below |
| 5x-2 | confirmed | 65591 copies before any test, with no deck or hand guard. Real `Action` size not checked: the report says 480 bytes, a comment at `TurnSolver.h:3751` says 352. 64925 has the same order behind `deck_has_library_search_cast` |
| 5x-3 | corrected, medium | The duplicates are real. The cost claim is too wide, see below |
| 5x-4 | confirmed | 63367 folds by name, the signature at 102492 has no count, and the apply removes one copy. One Ooze in Melira Pod |
| 5x-5 | corrected | The symmetry is real. The proposed place for the fix is not enough, see below |
| 5x-6 | confirmed | 58474-58475 and 58520 are value filters in the engine; the code's own comment says so. Moving them unchanged keeps play |
| 5x-7 | confirmed | 61217 is uncached. A scan of 50581-66643 finds only this and 55264. `fade-k-axis-landmarks.md:179, 240` describes the histogram, so edit it if the code goes |
| 5x-8 | confirmed | 61537 copies the state per lord in hand, once per Burst source. `fade_read()` is lazy but shared within the call (50697), so testing it first is cheap |
| 5x-9 | corrected, low | The hand-kept reset list is real. The stated effect is wrong, see below |
| 5x-10 | confirmed | The two loops match and neither passes the self-only flag. `sac-pool-colour-gate.md:83` documents the probe, and the comment at 43174 quotes its result; keep that sentence |
| 5x-11 | corrected | Left out a cost: +7.8% wall. See below |
| 5x-12 | corrected | The Reaper advice would lose a line, see below |
| 5x-13 | confirmed | Same lazy copy and prefix code. Legend-keep may emit one twin instead of two (`LegendKeepOldDominates`), so the helper must allow that |
| 5x-14 | confirmed | All four comment rows, the shadowed `n` and the redundant test at 63468 are as stated. Recounted: 1,691 comment lines of 5,481 |

### 5x-1: real cap, but another route exists
- The usual team-pump block (61795-61825) has no cap of 8. `MainPhaseTeamPumpCounts` (`DecisionProviders.cpp:70237`) returns the exact lethal count
  whenever floating mana can pay it. An untap loop that banks mana first can therefore reach a 9- or 10-activation pump in a continuation (INFERRED, not run).
- So the bug removes the direct one-step kill. It is not proven that the win is unfindable.
- The tiers do have 2HG rows for this deck (`alchemist2hg`, `test/regression_cases.sh:966` and `:1070`), so ground truth there may move.
- The change itself is right.

### 5x-3: fewer passes run in rollouts than stated
- Timeless Witness and Forge Anew loop only in the decision space (65122, 65220 test it in the loop condition). They cost nothing in rollout leaves.
- The loops that do run on every autonomous collection include extra turns, lifegain, mill, look-top and Consuming Vapors. Each is a few field tests per action.
- 65281 and 65321 are alike in shape only: the second also needs a dealt opponent library and a provider hook, and mill rewrites the base's `eval` (65304).
- E14 already proposes more per-deck flags in action collection. File this with it. Its main value is less code, not time.

### 5x-5: the rule must go in two places
- 27355 is the fallback path. By default `SubsetHasDuplicateSacSource` returns early through `DupCompactReject` (27203; call at 27341, `MTG_DUP_SRC_SKIP` default ON).
  A clause added only beside 27355 would **do nothing**. Add it to both.
- Apply it only to selections from the odometer (`from_odometer`), as the other canonical-order rules do. A constructed line may have no canonical twin.
- Plan signatures are sorted (102622) and carry `#FREE` without the slot (102305), so the duplicate plans already merge. The saving is positions walked and plans built.

### 5x-9: the variants are already folded
- For a counterable target the fold key (65719-65737) leaves out `player_target`, `enchant_target`, `dies_tuck` and `legend_keep`, and one pick is kept per key (65741-65749).
  Such variants are merged before the reset runs, so adding the four pins would merge nothing more.
- What remains is a maintenance hazard and stale pins on a countered cast. Low.

### 5x-11: state the cost with the question
- `docs/design/sac-fodder-created-in-the-same-line.md` records 5.3643 on both arms over 6,000 held-out games, **+7.8% wall**, and calls adoption "an EXPRESSIVENESS call".
- Off is a recorded, unfinished decision, not a rejection. The user's words were to finish the first version and then widen it. Put it to the user with the cost.

### 5x-12: do not fold the Reaper to one target
- Zombies holds four Cemetery Reapers. Each is its own group (66681-66684), and the apply finds the target by card number (`SpellEffects.h:13334`).
- With one representative per name, two Reapers would both point at the same copy and the second would do nothing. "Two Reapers exile two copies of the same creature" would be lost.
- A safe fold keeps one target per copy and rejects only non-canonical assignments, or names the card and picks a live copy at apply. That is M, not S.

## 5y

| Id | Verdict | What I found |
|---|---|---|
| 5y-1 | confirmed, high | All three hosts start at the count cap (151979, 162089, 163347). See the risk below |
| 5y-2 | corrected, high | 23 fields compared, about 125 in the struct (both recounted). Plain `==` would report false mismatches, see below |
| 5y-3 | confirmed | The fourth list lacks the subtype, pip and cycling classes. I found a further gap, see below |
| 5y-4 | confirmed | Every path in the valve block returns by 67902, so the later `valve` arms are dead. 222 comment lines recounted |
| 5y-5 | confirmed | Both estimates always keep the "take none" choice, so adding a group never lowers them. Pass 1 has already tried every group of each uncovered class |
| 5y-6 | confirmed | The copies match. Keep the viewer's and the search's ranking input the same when sharing |
| 5y-7 | corrected | The sites are right, the reason is not, see below |
| 5y-8 | confirmed | The misplaced comment, stray text and default-on `[solve-memo]` print are as stated. Nothing in test, scripts, tools or docs names that tag |

### 5y-1: the fix must not bring back the memory problem
- Traced both cases. With 10 groups, 67935 returns, `call_active` stays false, and 104866 returns no plans. With 14 groups, ranks 12 and 13 run and require their own group,
  so a plan whose best-ranked group is 6 to 11 is never produced.
- **Added risk.** A tranche at rank R admits every group up to R, with no product cap when the budget is unlimited (`bound_limit` is 0). Starting at `keep_n` therefore walks,
  at budget 0, the products the cap was added to avoid (745K to 3.08M positions, GBs of plans). The fix needs a way to walk a tranche in bounded pieces, or a measured memory check first.
- Effort is M to L. The greedy solver has no waves by design and is not part of this.

### 5y-2: compare contents, not pointers
- The verifier recomputes the plan, so it holds newly made objects. `Action` has shared pointers (`cont_pins`, `rec_line_hold`, `rec_payment_traits`, `rec_s9d_seg`), and the defaulted `==` compares
  their addresses. The comment above it says so ("a member compared by identity"). Equal plans would be reported as different.
- Compare those by content, or clear them and compare `cont_pins` separately. The rest of the advice stands. All callers are verify or probe code, so play cannot change.

### 5y-3: a further gap in the third list
- `ManaPruneBound` also bails for `reduces_buyback_generic` and `anvil_spell_discount` (68789-68790). `BuildManaGateIndex` (69072-69087) and `ManaGateWouldHelp` do not name either.
- Buyback runs four Memory Crystals and four Semblance Anvils. If the selection gate were built on such a hand, it could refuse a payable line. The gate needs another trigger
  (a ritual, a mana rock, a listed reducer), and I saw none in that list, so this looks latent. It is one more reason for the single classifier.

### 5y-7: a credit, not a bound
- `SequencedRitualCredit` (68387) feeds the payability test itself (75762, 106350), not only an upper bound. Dropping hybrid pips can let through a plan that cannot be paid; it does not lose a payable one.
- 71888 is safe: the same function returns early for any hybrid, two-brid or Phyrexian pip.

## Not checked
- Nothing was run, so 5y-1's lost ranks, 5x-1's other route and all timing claims rest on reading.
- The "Healthy" sections and the "known patterns" lists were sampled, not checked line by line.
- 5y-6 and 5y-7: I opened most of the listed sites, not all.
