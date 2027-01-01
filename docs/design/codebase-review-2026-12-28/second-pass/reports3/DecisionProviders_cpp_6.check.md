# Check of DecisionProviders_cpp_6x and 6y

Read-only check against the snapshot; no game was replayed and nothing was built. Line numbers are in `src/ai/DecisionProviders.cpp` unless a file is named.
None of these findings is already in the `merged-*.md` files, except where noted. No finding is refuted outright. 11 are confirmed and 11 need a correction.

**Corrections that change what to do**

- **6y-1:** only step 1 is free to do now. The strict Heap Gate rule is still marked "USER sign-off pending" in two places.
- **6y-2:** the proposed fix misses Amulets that the plan itself casts.
- **6x-4:** `MTG_ONEDROPBURN_ORDER` is also used by a script, and three Midrange switches have no recorded ruling.
- **6x-1:** the bug is real, but its value is medium, not high.

## 6x

| Id | Verdict | Evidence and correction |
|---|---|---|
| 6x-1 | corrected | Bug confirmed. `seen.insert` (:76456) lists each name once, and the consumer (`SpellEffects.h`, loop after `int done = 0;`) takes one card per listed name. The base version (:3161) lists every copy. **Value is medium:** the list has one Reveillark, and `PutTargetOk` never offers it to Pod or Chord. `test_greedy_tie_scoring.cpp:251` already covers the evoke score, so extend that test. `LtbEvokeEval` would count two same-name entries correctly with no change; the "used" marking is optional |
| 6x-2 | confirmed | `direct` is 1 for Needle Drop (`TurnSolver.cpp:54777-54786`), and :81117 counts it as other damage. The hook does run on plans with Needle Drop: `OrderOpaqueCastsByRank` is on for this deck (:81229) and both worlds share `ApplyDeckCastArrangement`. How often it matters is unmeasured. The second gap (no Skewer) is a new rule, so it needs the USER, not only an A/B |
| 6x-3 | confirmed | Recounted: 193 and 224 significant lines, 163 matching in order; the longest run is 57 lines (43396-43485 against 80431-80509) |
| 6x-4 | corrected | 94 switches recounted. `MARTYR_PRUNE_KAMI` and `_FARM` appear only in the source and `HeuristicArm.h`, so they can go; keep `_FARM_AT30`. **Corrections:** (a) `MTG_ONEDROPBURN_ORDER` is also set by `test/mana_tap_order_ab.sh:85-100`; change that script too. (b) `MTG_MIDRANGE_SPECTACLE_ORDER`, `_SELF_BURN_PRUNE` and `_PASSIVE_BURN_PRUNE` have no mention in docs or tests. The first two arrived with the deck's first commit (91e878466, 2026-10-30). That is no evidence of a USER ruling: ask before calling them settled. (c) `MTG_COLOSSUS_NO_PATH` is armed by `test_path_to_exile.cpp`, which uses it to test Path itself; that test needs another way to offer the card |
| 6x-5 | confirmed | The code still says provisional or pending at :77199, :77279, :77318, :77324, :77435, :82779 and in the Colossus discard reader, and so do the Clerics, Martyr and Colossus documents. I found no recorded answer. Colossus discard was already listed as awaiting the USER in the first report (6-3) |
| 6x-6 | confirmed | Both name chains and both differences (Rift Bolt 3 against 1; the two Fireblast Mountain tests) are as described |
| 6x-7 | confirmed | `NivTurnsUntilUsable` returns the hand's land count when the drop is open, and `NivValueLook` always passes `base` (:79072). With no land in hand every looked-at land gets 0. The amended order rules that could change this are off |
| 6x-8 | confirmed | The filler loop is in library order. It applies only when the admitted names and their second copies do not fill the two slots. The four filler cards named are the deck's other one-drops |
| 6x-9 | confirmed | `attack_turn` needs a sac-named creature on the battlefield, so the `front()` fallback cannot run, and the second lookup repeats the first loop's |
| 6x-10 | corrected | **Speaker's gate:** :77518 is inside `MartyrLifeThresholdOf` itself, so there are two copies (:77558, :77921), not three. **Sacrifice classes:** the classes are 0, 1, 5, 6, 7, 8. `2 * 4` means "anything after an Apostle", not "Apostle" or "Demon". As classes 2-4 do not exist, one constant for the first Demon rank serves all three places. The other items hold |
| 6x-11 | confirmed | Checked :81032, :81425, :81431, :77654, :77891, :77307, :78707, :79026 and :76293. The code matches the corrections proposed |

## 6y

| Id | Verdict | Evidence and correction |
|---|---|---|
| 6y-1 | corrected | Unreachable block confirmed: :85350 returns first, and :85385 repeats the test. Step 1 is safe. **Step 2 is not settled:** `SpellEffects.h` (comment above :67048) says "Coordinator default, USER sign-off pending", and `analysis-Maze's End.md:4139` says the same of the whole list this rule is in. The USER's quoted words support the rule, so ask for the sign-off, then delete. Only a diagnostic trace at `AIEngine.cpp:6464` mentions the switch; no logic there depends on it |
| 6y-2 | corrected | The bound is too low as described: each entering land adds 1 (:85142-85144), while a tapped entry under two Amulets also floats mana, and Baldur's Gate grows with each Gate. **Corrections:** (a) `EnteringTappedUntapperCount(s, me)` reads the board only. A plan may cast an Amulet itself, so add the plan's own Amulet casts. (b) The list has four Amulets and one Baldur's Gate, so two Amulets are not rare. (c) The lost line also needs a Manabond or Burgeoning window. No game shows the loss |
| 6y-3 | corrected | The code is as described, but it is not a speed problem: it runs at most once per `Retain` call, and only when not even one mana is available. Treat it as readability and as a hidden dependency on the decklist. The mutation test has 17 altered cases, not "at least 15" |
| 6y-4 | corrected | The duplicate builders and the double pass are confirmed. The list plays **one** Gateway Plaza, and `MazePlazaPayable` returns before the copy when an Amulet is in play, so "ask once" saves nothing. Drop that part. The early return is the best first step |
| 6y-5 | corrected | Repeated work confirmed, and the two Talon searches give the same answer for this list. **Correction:** `InternedName::str()` returns a reference (`NameRegistry.h:33`), so the scans compare strings but do not copy them. One comparison can make four lookups, not two. The gain is unmeasured, and the 47% figure belongs to a different function |
| 6y-6 | corrected | The tapped Lake and staged-card differences are confirmed. The tapped-artifact one has no practical effect: Lotus Bloom is sacrificed when used. The error matters mostly when no real mana is left, because an Apostle costs one; that is possible, as this code can run while a tutor resolves. INT-4 and INT-5 hold 11 checks of the unused mode |
| 6y-7 | confirmed | The repeated scans are at the lines given, and merging them changes nothing |
| 6y-8 | confirmed | Opt and Sleight of Hand both fall to `return 60`; Steam Vents and Sulfur Falls score the same when both are ready; the Elves sorts end on `a > b`. Add these to the list of hand-order discards in `merged-bugs.md`, section 8, so that the USER gets one question |
| 6y-9 | confirmed | Checked each. With the second Cantrips switch on, :91517 returns false before the older switch is read. The comment tells a mode with an acting opponent to turn both off, so update it if the older one goes |
| 6y-10 | corrected | `Retain` has 12 named lambdas (one nested), not nine. The proposed split is sound |
| 6y-11 | corrected | The double reads and name tests are confirmed. The `OrderPicks` item is not worth a change for speed: both names fit in a string without allocation, and the lists are short |

## Limits

- I did not check the line-saving estimates, or every row of the first report's overlap beyond searching the merged files.
- The `git log` search for the third Midrange switch was stopped before it finished.
