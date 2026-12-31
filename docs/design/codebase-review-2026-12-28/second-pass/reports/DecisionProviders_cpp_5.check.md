# Check of DecisionProviders_cpp_5.md

Read-only check against the snapshot. Nothing was built or run. `DP` = `src/ai/DecisionProviders.cpp`. Decklists were read from the
`shrines-rb` worktree (the snapshot has no `decks/`). None of the 13 findings repeats an item of the first review, apart from
`MTG_AA_CAST_ORDER`, which the report itself credits. No finding is refuted outright; seven need a correction before anyone acts.

| Id | Verdict | In one line |
|---|---|---|
| 5-1 | corrected | Facts hold, but leaving the certificate off was a recorded deferral, and archived lists and scripts still use it |
| 5-2 | confirmed | Nine levers unreachable at defaults |
| 5-3 | corrected | Three of four levers deletable; TOPMAIN is recorded as the USER's decision |
| 5-4 | corrected | Diagnostics as described; a script and two other files must change too |
| 5-5 | corrected | `VAL_RAMP` is already settled as rejected; `HAND_GOFF_REFUND` is tied to an open defect |
| 5-6 | corrected | The ledger already records two games where the bound hid a line; the proposed counter cannot see widths |
| 5-7 | confirmed | Comparator and per-node clock are as described |
| 5-8 | corrected | Real, but it runs at far fewer places than "every node" |
| 5-9 | confirmed | Two calls, second normally a memo hit |
| 5-10 | corrected | The `ShedStats` helper already exists, with about 20 callers |
| 5-11 | confirmed | Sizes and seams check out |
| 5-12 | confirmed | Rows checked are right |
| 5-13 | confirmed | `ALCH_FIRST` is dead at defaults |

## 5-1: corrected
- **Holds.** `Fungus.cod` has 27 of 60 cards outside `FungusCertKnownDef` (DP:64874), the same nine names. No card in it has `devour`,
  a shrink outlet or a draw outlet in `cards.json`.
- **Missed: this was a recorded decision.** `docs/design/fungus-list-revision-2026-09.md`, "The winless certificate is NOT being extended
  in this phase": default taken, leave `kPool` alone; extending it is "cleanly separable work that can follow adoption". So it is
  deferred work with its three soundness edits already listed. Offer "extend or delete" as one choice.
- **Missed: the archived lists still use it.** `decks/Fungus/v1-sporesower-shelldweller/` ships a full apparatus, and
  `test/fungus_cert_joint_ab.sh:47`, `test/etb_gate_ab.sh:28` and `scripts/fungus_slowgame_profile.sh:69` run that list. Deleting the
  certificate slows label work on v1 and orphans the first script.
- **The five levers are not equally settled.**
  - `DEVOUR_LANDMARKS`: CLAUDE.md names it as staying "OFF until a quality A/B". It has since been measured as buying nothing
    (`fungus-slow-rollout-diagnosis-2026-09-30.md` 2c). Deletable, but edit CLAUDE.md in the same change.
  - `M2_ROOT`: measured neutral, but `fungus-doubling-season-rollout-tail.md` section 4 names it as the untested remedy for a tail. That
    tail needs Mycoloth, so it only matters for the old lists.
  - `SAC_DRAW_CLOCK`: `sac-mana-outlet-as-deferred-source.md:742` says "adoption not yet decided". Say so when deleting.
  - `BIG_EXEMPT`: measured and rejected (`DecisionProviders.h`, about 4015). `SHRINK_SAC_PAYER`: no gain on the one game timed.

## 5-2: confirmed
- `CastOrderRank`, `CastOrderTierName`, `LandDropCastOrderRank` and `AaWeatherFlexActive` all test V2 first, so none of the nine readers
  is reached. V2 still needs `AaCastOrderSlot`, `AaCastOrderSlotName` and `kAaOrderScale`.
- `ManaPayment.cpp:1095` and `TurnSolver.cpp:80680` name the FLEX lever in comments only. Update them, and `DecisionProviders.h:4588-4620`.
- The test work spans roughly `test_accomplished_alchemist.cpp:3446-4340`.

## 5-3: corrected
- **LATEMAIN_UNITS:** confirmed. Refuted at 4, 16 and 64 (1.031x, 1.020x, 1.062x) with later wins.
- **PAYLOAD and CHAIN:** confirmed. Default off, no mention in `docs/`, `test/`, `scripts/` or `tools/`.
- **TOPMAIN: do not delete without asking.** The report cites only CLAUDE.md and one lost reference turn.
  `equip-route-the-budget-was-starving-the-detector.md` is the main record:
  - its status line says TOPMAIN is "PROBABLY SOUND but NOT PROVEN" and "the ruling is the user's";
  - at the then-shipped b20 it measured 0.879x wall and 25 fewer game-turns over 3,000 games;
  - 67 of 67 games replayed at unlimited budget were identical;
  - another passage of the same file (line 572) says "OUT as a gate". The file contradicts itself.

  Put it to the USER with a recommendation to delete. CLAUDE.md calls it the bad shape and prefers a staged version, and the
  LATEMAIN attempt at staging by price failed.

## 5-4: corrected
- All four blocks are diagnostics, and 64979 does print "NOT APPLIED" while the lever is on.
- `test/fungus_cert_joint_ab.sh:99` greps the "JOINT reduced-vs-exhaustive" line, so it must go or change with row 1. The report lists
  no consumer. That counter is also a soundness check ("must be 0"), not only a what-if.
- `MTG_AA_ROUTE_APPLY_CLEARBP` also owns `TurnSolver::ClearBreakpointCachesForDiagnostic` (`TurnSolver.cpp:135704`, `TurnSolver.h:3196`),
  which has no other caller, and is named in `RouteTape.h:17`. It reproduces the failure that the default-on `APPLY_PROVEN` guards against,
  so the loss is a repro switch.

## 5-5: corrected
- **Wish sink levers:** confirmed (+0.0067 each, 600 paired games).
- **`VAL_RAMP`: move to deletable.** The code (about DP:75211) and the ledger's Session 29 both say RAMP is rejected outright: it loses
  reference s6 with and without the later fix. The "awaiting the USER" text is the older entry. `test/edf_valtb_ab.sh` uses both flags.
- **`HAND_GOFF_REFUND`: keep for now.** `edf-handoff-shortfalls-2026-10-17.md` section 4 lists it under an open shortfall ("Related,
  unexplained"), and the ledger calls it parked.
- **The two counter flags:** they restore behaviour the USER ruled out on 2026-10-21 ("I have never used the +1/+1 counter with this deck
  ever"). Removing the off switch keeps the ruling, so they are deletable.

## 5-6: corrected
- The constants and their unconditional use are as stated.
- "Not established" understates the record. The AA ledger, line 632: the engine wins `X-36693ec269` "by an order the walk's width does
  not reach". Line 817: gi111 spent all 128 applies on Ezuri casts and missed the Stroke dig (since fixed by ordering). In the first
  case the ordinary engine did find the win.
- `MTG_AA_ROUTE_STATS` counts only walks that hit 128 applies or 32 nodes (`g_cap_applies`, `g_cap_nodes`, DP:71948). It has no counter for
  the kill, loop or setup widths, or for the `width * 4` candidate cut at 71677-71680. Those need adding first.

## 5-7: confirmed
- The comparator recomputes both scores from an unchanged board, so sorting precomputed values gives the same order. Use the same
  `std::sort` on the same sequence with the same comparisons, because it is not stable on ties.
- `PurchaseKey` also has a `behaviour_identity` form under `FoldXnameOn`; a hash version must keep it.
- No profile is cited, and each node also pays an enumeration, so the gain may be small.

## 5-8: corrected
- The walk over hand, graveyard and library is there (64482-64487).
- It is not run at every node. The two certificate gates need label search (`WinlessCertificateActive`, `TurnSolver.cpp:141419`) or the
  unbudgeted scope (`WinlessDevelopActive`). In ordinary play it is the last-ply fold only: depth 1, constant next leaf, not in a recording
  probe (`LastPlyFoldHere`, 148646).
- The EDF comment quoted covers "copying and auditing" about 50 cards. Snow only audits, through a memo, so the cost may not carry over.
- A per-game cache must be reset with the per-game caches, and must stand down for scenarios or viewer boards with added cards.
- **The report's open question is answered:** both current lists match their name sets. Every main and sideboard card of `Snow.cod` is in
  the Snow set, and every one of `Eldrazi Displacer Flicker.cod` is in the EDF set. Only Fungus is out of date.

## 5-9: confirmed
- `EquipRouteApply` (DP:62876) calls `EquipRouteTrial`, then `TrialPolicy`. The in-route guard must be kept, since only
  `EquipRouteTrial` applies it.

## 5-10: corrected
- **`ShedStats` row:** the proposed helper exists. `CleanupDiscardRankingCounted` (DP:5008) has the same body, and about 20 call sites
  already use it. The change is to call it from the inline copies, not to write `FinishShed`. One copy (23677, Storage Lands) also
  truncates the list, so it does not fit as is. The helper calls `CleanupDiscardRanking` directly, where the copies call
  `GenericProvider::CleanupDiscardCandidates`; confirm these agree. It only affects the statistic.
- **Shrink-outlet row:** the conditions are equal; the text is not (one name and the line breaks differ).
- **Hydras row:** not identical in general. Rank 2 and rank 3 are also given by parameter to unlisted cards (66759-66760), so testing the
  rank would widen the rule to a future doubler. Same result for the names listed today.
- Other rows hold on the lines I read.

## 5-11, 5-12, 5-13: confirmed
- 5-11: function ends checked for the Fungus and EDF certificates (64101, 66117) and `DevourCountCandidates` (65633).
- 5-12: checked 61433, 64197, 64979, 63420 (used at 64001), 66324, 66819 and the header. At 66324 the value 5 is still right, because Doubling
  Season costs 5; only the Mycoloth mention is stale.
- 5-13: the ledger (line 1519) says `COMBO_FIRST` "supersedes" `ALCH_FIRST`. The unit tests name the other flags in comments; I found none that
  switches these environment-only flags off.

## The "not deletable" table: one row is out of date
- `MTG_AA_ROUTE_BASE_ONLY_PLAYOUT`: the ledger's later verdict (line 3461) pools three samples: d3 -0.005, d5 **+0.0017**, and one game (gi290)
  still slower at 10x. "Not strictly not-worse", against 0.78-0.86x wall and a 30-200x cut of the worst generation rollouts.
- It has already been recorded as an open USER decision (ledger lines 77-78, items 8 and 9, with `HARB_WITCH_FALLBACK_FIRST` also
  recommended). The Selesnya document recommends `WAVE_THREE_TURNS` with `WAVE_HARD_SLOT`.

## Not checked
The line-count estimates, the finding 5-3 size, and the EDF discard and `ComboOffPossible` code, which the report did not read closely either.
