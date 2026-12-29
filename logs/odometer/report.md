# Odometer gates: a payer-derived supply bound (2026-12-28)

## Batch 13 landing validation (2026-12-29)

Release build passed. The full `regression.sh --both` sweep covered 334 smoke and
548 regression jobs (235,772 games). Before accepting ground truth, the per-game
audit found no slower searched smoke game and one slower searched regression game:
Niv 2HG gi64 moved T6 to T7 at its d5 play setting. A paired replay at d8,
budget 0 restored T6 in both arms with identical digest `c04709247fc903df`.
The other searched changes were same-turn play changes in Beasts (smoke and
regression) and Niv; no searched game improved. At d0, Cantrips gi34 moved T7
to T6, but isolated replays showed T6 with both odometer settings and the
pre-odometer binary, so it is not attributed to payer supply. The Beasts
changed-game traces preserve win turns; their choices move among legal creature
and land Aura lines. The separate Niv trace rerun does not reproduce the pooled
game's exact line, so the verified finding is the outcome and d8 recovery.

The batch's reference protocol checked 1,163 references with zero play drift
and zero enum gaps; its two required beats passed. Smoke and regression GT were
accepted only after the audit, with the Niv slowdown recorded in the regression
GT note. `check_gt_logs.py` then reported 1,948 consistent cases, zero stale and
zero missing. The initial `--both` exit 1 was the expected pre-accept GT drift.

Branch `wip/odometer-20261228` (worktree `.claude/worktrees/odometer`), based on `origin/phase-1-2-deck-analyzer`
`ced176e98`, with the step-2 scoping diagnostic `a5e2ef9ce` (`MTG_GATE_ATTRIB`) cherry-picked as `8ce8c643f`.
Scope: the two ODOMETER mana gates of the ENUM-GAP census class (a plan-enumerator gate refuses a line the payer can
pay): the scalar `ManaPruneBound` ("odo-bound") and the selection-exact gate `BuildManaGateIndex` with its emission
test `SelGateExactRefuses` ("odo-selgate", "odo-selexact"). The walk gates belong to the step2-walks stream and were not
touched.

## Commits

| hash | what |
|---|---|
| `8ce8c643f` | cherry-pick of the step-2 scoping diagnostic (`MTG_GATE_ATTRIB`, `MTG_EF_ADMIT_ANY`, both default OFF) |
| `1d7804631` | `MTG_ODO_PAYER_SUPPLY` (default ON, `=0` hatch): payer-derived odometer supply; `MTG_GATE_ATTRIB=2` per-action detail |
| `a44e0edab` | supply bound folds land Auras via `CollectLandAuraFold` (O(board)); the binary measured below |
| `d37dd277c` | surge relief: a printed-cost surge variant with no surge twin is credited printed - surge (Storage Lands) |

## The change

The odometer prices a selection against `AvailableManaPool(state)` (the accounting pool) plus per-candidate gains.
The payer's own sound board bound is `UntappedManaUpperBound` (the `PaymentManaCovers` proof: `SourceMaxNetLive` per
source, which covers scaled lands, devotion, scaled dorks, Lodge bursts, domain, land Auras, Lens, sac fodder and
on-demand cracks). `BuildOdoLineSupply` (TurnSolver.cpp, before `namespace gateattrib`) derives, once per enumeration:

* `board_extra = max(0, floating + UntappedManaUpperBound(...) - pool.Total())`: added to the gate's `pool_total` and
  to the scalar bound's extra credit. Never negative, so the bound can only widen.
* per-candidate line terms (added to that candidate's gate `gain`, and summed into the scalar credit), each a NECESSARY
  condition of a line the payer can pay, derived from the same per-source maxima:
  * Accomplished Alchemist (`mana_per_life_gained`): each untapped Alchemist x the candidate's lifegain; an untapper
    candidate adds one more Alchemist tap plus all lifegain.
  * Raggadragga (`cast_trigger_untap_pump_target_min_spent`): a qualifying cast untaps the best tappable mana creature.
  * Devotion lands (Nykthos): lands x the candidate's devotion growth (gate only).
  * Surge (`d37dd277c`): before any cast this turn, a printed-cost surge variant with no surge-priced twin at the same X,
    beside another hand-cast candidate, is credited printed - surge (the apply and the walk price it at the surge cost
    once an enabler precedes it).
* the cut tables read the same terms, so they stay consistent; `Solve` (the rollout leaf) is untouched.

Every term is LOOSE by construction (it can admit a plan the payer then refuses, a PHANTOM), never tight. No term adds
a search branch: the odometer walks the same candidate list, and an admitted selection is a plan the enumerator would
emit with an exact gate. Each admitted plan restores missing completeness ("everything should be findable at unlimited
or large budgets"); none is a new mana-system branch.

CPU: one `UntappedManaUpperBound` walk (O(board) with the aura fold) and one O(cands) pass per enumeration, with
early returns when no line term applies. Units on the 51-deck screen: +0.01% in total.

## Census attribution (31 light ENUM-GAP games from the 12-27 census flags, `MTG_GATE_ATTRIB=2`)

Same binary, `MTG_ODO_PAYER_SUPPLY=0` (off) vs default (on). This is the `a44e0edab` build (no surge relief yet).

| gate | off | on |
|---|---|---|
| odo-selgate | 57 | 57 |
| odo-bound | 10 | 8 |
| odo-selexact | 3 | 2 |
| ef-no-interact (walks stream) | 45 | 47 |
| colour-exact | 2 | 2 |
| unattributed | 17 | 17 |
| **ENUM-GAP total** | **134** | **133** |
| PHANTOM | 413 | 413 |

No other class moved (DOMINATED-CREATURE 31, DOMINATED-LAND 108, CONTINUATION-DIFFERS 55, DROP-COVERED 107,
HIDDEN-INFO 2 in both arms), and no new class appeared.

With the surge relief (`d37dd277c`, same manifest, one arm): ENUM-GAP 133 -> **123**; Storage Lands odo-selgate
46 -> 24, with 12 of the closed lines now refused further on by `ef-walk-fail` (walks stream); PHANTOM 413 unchanged;
DOMINATED-LAND 108 -> 114 (the newly admitted plans the oracle finds dominated); no new class. The 24 Storage Lands
gaps left are LOWER-X variants (Fall of the Titans x2/x3, x5-x7). The oracle enumerates every X; the menu offers the
largest affordable X, and that plan is now admitted (Crackle x1 + Seething Song + Fall x4: cost 17 against supply 17,
refused before the fix). The gap join keys on names only, so these show as odo-selgate. They are X-dominated, not gate
refusals.

Heavy manifest (20 games from the 12-27 census, 13 of 20 jobs finished before I stopped the diagnostic; AA and Coin Flip
complete): AA's 95 odo-bound gaps all move to `ef-no-interact` (the body's walk-admission whitelist, walks stream);
ENUM-GAP 133 -> 133 there, PHANTOM unchanged. Coin Flip's 18 odo-bound stay: the oracle pays the second spell with the
two Treasures Tavern Scoundrel makes when Stitch in Time's coin flip is WON, a realized random outcome. A sound gate must
not count them ("we cannot look at our actual future first"), so these are oracle clairvoyance, not a bound bug.

Odometer-gate gaps on the light manifest: 70 (57 selgate + 10 bound + 3 selexact) -> 45 (35 + 8 + 2), and 24 of those
45 are X-dominated. Of the rest, Goblins (5), Mirrorwing (8), Cyclone (4), Keep Mana (2) and Five Colour (1) are not
odometer-bound defects (table below); Beasts keeps 1 selexact.

Per-deck mechanism of the odometer gaps (from the per-action `[gate-detail]` numbers):

| deck | gate | gaps | mechanism | verdict |
|---|---|---|---|---|
| Storage Lands | odo-selgate | 46 | printed-cost Fall of the Titans charged at the printed price; applied at the surge price | odometer soundness bug: FIXED (`d37dd277c`) |
| Beasts | odo-selexact | 2 -> 1 | no devotion term in the gate (Nykthos) | FIXED (devotion gain) |
| Boars | odo-bound | 2 -> 0 | Raggadragga's cast-trigger untap | FIXED; now refused by the body's ef-no-interact whitelist (walks stream) |
| Accomplished Alchemist | odo-bound | (heavy) | lifegain -> Alchemist mana | FIXED; likely re-attributed to ef-no-interact the same way |
| Goblins | odo-selgate/selexact | 5 | the oracle eats the whole board of Goblins through Skirk Prospector; the candidate `sac:Skirk Prospector` carries the CollectActions burst k (sized to the shortfall of the dearest single spell), and the payer's live sac outlet is off while Mogg War Marshal's death has value | NOT an odometer bound: the burst-count menu (CollectActions layer) |
| Mirrorwing Dragon | odo-selgate/bound | 8 | the oracle spends a Treasure that entered this turn; the USER fresh-hold doctrine (`PaySacFreshHoldEnabled`) makes it invisible to payment without a copy magnet | oracle-vs-doctrine, not a gate bug |
| Unpredictable Cyclone | odo-bound | 4 | the oracle's payment uses a land not in hand or on the board in a "no land" plan | census artifact |
| Keep Mana | odo-bound | 2 | the oracle pays with two Breeding Pools where Nature's Lore puts one | likely oracle artifact (not verified) |
| Five Colour | odo-selgate | 1 | Garth One-Eye copy cast priced at the copied card's cost; the oracle line omits it | not investigated further |

## Play A/B (held-out seed 8700001, play settings, `MTG_PGO=0` both arms, pooled)

Arms: `mtg.base0` (origin tip + the attribution diagnostic, play-identical to origin) vs `a44e0edab`.

* Screen, 51 decks x 40: 50/51 digests identical, every average identical; units +0.0% almost everywhere (AA +0.3%,
  Maze's End +0.1%, Niv-Mizzet combo +0.5%), total +0.01%. No slower game. Only Beasts' digest moved.
* Movers, Beasts x 300: avg 4.9833 on both arms; units +0.23%; no slower or faster game (per-game `[win]` compare).
* Surge relief (`d37dd277c`), Storage Lands x 300 (the only deck with a surge card): avg 6.1233 -> 6.1200 (better
  by 0.0033), units +0.05%, one faster game and no slower game. Byte-identity on non-surge decks: Beasts, Goblins and
  Boars x 40 give the same digests and units as `a44e0edab`.

Slower games: none, so the d8 b0 recovery check has nothing to recover.

## Thread invariance

`a44e0edab`, 40 games @ 8700001, `--threads 1` vs the screen's `--threads 16`: Beasts digest `27fca5737acee3a6` and
units 887320 in both; AA digest `c18aabea7255b6c3` and units 764431 in both.

## Adoption

The change is a sound widening (completeness), measured play-neutral at the averages, CPU-neutral, thread-invariant.
It does not meet "many decks gain at play settings" because almost no deck's play moves: the odometer gaps it closes
are rare at the play root, and several of the closed lines are then refused by the body's ef-no-interact whitelist
(the walks stream). It is a completeness fix (no flag to adopt; the hatch exists for A/B only) and should land with the
walks stream so the re-attributed gaps close end to end.

## Follow-up round (coordinator decisions 2026-12-28)

Decisions applied: root admission of the Alchemist/Raggadragga terms stays (completeness); `MTG_ODO_PAYER_SUPPLY` stays
default ON for batch 11; the oracle learns the fresh-hold rule and stops reading coin flips; the audited-key design is
deferred (`docs/design/odometer-audited-gain-keys.md`).

### Oracle fixes (oracle-only; play byte-identical with the oracle off)

* Fresh-hold (`895f9f0fe`): `OracleFreshHeld` in ManaOracle.cpp, written from the rule. It is live only inside the
  oracle's own `Realize` (outside `PlanPaymentScript`), so the payer's refine and the real-pay script, which read the
  same tables in play, are untouched. Census (a), Mirrorwing x 40 @ 7310001, before (`mtg.new2`) vs after (`mtg.new3`):
  **ENUM-GAP 61 -> 1**, HIDDEN-INFO 1 -> 0, other classes unchanged; identity with the oracle off: byte-identical. The one
  left is a Gold Rush aimed at a live Zada (a magnet), which the doctrine releases.
* Coin flips (`a7812482c`): Tavern Scoundrel's Treasures are fresh-hold EXEMPT (`CreateTreasureTokens(...,
  fresh_hold_exempt=true)`), so the hold did not touch Coin Flip (18 -> 18). The real cause: the oracle's copies carry the
  real flip tape (salt 0), so it read a won Stitch in Time flip. Fix: `g_coin_flip_worst_case` (SpellEffects.h, a
  thread_local read by `FlipCoin`), set only by `AuditDecision` / `AuditLine`, so every flip is lost in the oracle. Its
  census (Coin Flip x 20 @ 7310001) is part of the heavy arm still running (see the handoff).

### Goblins (Skirk Prospector): not a gate defect

The gate prices each Skirk action at its own yield (sac-1 = 1, burst = k), and every refusal in the detail lines is
correct for the action as sized (for example burst 5 against a selection costing 7 with an empty pool). The missing
lines need a burst larger than the single demand-sized k (the most expensive single hand spell's shortfall). That is the
candidate menu in CollectActions, not the odometer. The oracle eats every Goblin as payment fodder, but the payer does
not while eating has value (Mogg War Marshal: `SacOutletEatHasValue`). Sizing the burst to a selection's total demand
would need a burst per selection, which adds branches. The route that fits "the search informs the mana system" is a
demand-driven eat in the line payer. Not changed.

### Full census (c), light (23 decks x 40 @ 7310001): `mtg.origin10` (origin 1c03cf1c4) vs rebased branch (`mtg.new4`)

ENUM-GAP **145 -> 74**; PHANTOM 6123 -> 6139 (+16); DOMINATED-LAND 3396 -> 3402; DROP-COVERED 2582 -> 2588;
HIDDEN-INFO 123 -> 122; ORACLE-GAP 62 = 62; no new class. Per deck: Mirrorwing 61 -> 1, Storage Lands 46 -> 36,
Beasts 2 -> 1, the rest unchanged (Elves 7, Goblins 12, Unpredictable Cyclone 8, Wellwisher Elves 4, Keep Mana 2,
Boars 2, Stuffy Doll 1). (The base binary has no `MTG_GATE_ATTRIB` code, and at 16 threads the attribution lines
interleave across games, so the per-gate split stands from the single-thread manifest runs above.)

The first heavy attempt (14 GB cap, 16 threads) ABORTED at the RSS cap in both arms after about 6 minutes, so its
numbers are void. It is being rerun one arm at a time (26 GB cap, 12 threads) with the final binary.

## USER-owned questions (defaults taken)

1. Continuation-routed growth (AA lifegain -> Alchemist, Raggadragga untap) is ALSO reachable via the breakpoint
   continuation routes. Admitting it at the odometer root duplicates that route for the root plan. Default taken:
   admit (the brief asks for a sound bound; a root plan the payer pays should be findable).
2. Should the mana oracle learn the fresh-hold doctrine (a Treasure that entered this turn is unpayable without a copy
   magnet)? Default: no oracle change here; Mirrorwing's odometer gaps (and probably its 38 ef-no-interact gaps) are
   reported as doctrine disagreements, not gate bugs.
3. Follow-up design: replace the hand-listed line terms with an audited-key flag (the `walk_bound_audited` /
   `fodder_*_audited` load-time whitelist precedent in CardDatabase.cpp) so odometer gain soundness is by construction.
   Needs a CardDatabase.h change (full rebuild) and a ~1223-key audit. Not started.

## Final round (2026-12-28 PM): heavy census, identity, screen, PHANTOM

Binaries: `mtg.origin10` = origin `1c03cf1c4`; `mtg.new5` = branch head `5404d5031` (Release, `MTG_PGO=0`).

### Heavy census (28 heavy decks x 20 @ 7310001, `MTG_MANA_ORACLE=2 MTG_GATE_ATTRIB=1`, 12 threads, `MTG_RSS_CAP_GB=26`)

Both arms finished, all 28 decks in each `on.out`, no RSS-cap abort (the base arm logged the 3/4-of-cap warning on Blood
Sun and carried on). `cmp.py` (census1227), origin10 -> new5:

| class | origin | head |
|---|---|---|
| ENUM-GAP | 147 | **129** |
| PHANTOM | 1116 | 1116 |
| CAPPED | 947 | 955 |
| CAPPED-DECISION | 5486 | 5486 |
| UNMODELED | 2740 | 2628 |
| DOMINATED-LAND | 2997 | 2984 |
| DOMINATED-CREATURE | 30 | 42 |
| CONTINUATION-DIFFERS | 83 | 92 |
| DROP-COVERED | 3554 | 3555 |
| APPLY-DROP / APPLY-DROP-ORDER | 3 / 45 | 3 / 45 |
| DOMINATED-LIFE / -HASTE / -OTHER | 10340 / 17 / 27 | same |
| HIDDEN-INFO / ORACLE-GAP | 11 / 3 | same |

No new class. Every move is Coin Flip (CAPPED 216->224, CONTINUATION-DIFFERS 0->9, DOMINATED-CREATURE 0->12,
DOMINATED-LAND 122->109, ENUM-GAP 18->0, UNMODELED 151->47) plus Hinata (DROP-COVERED +1, UNMODELED -7) and Eldrazi
(UNMODELED -1). ENUM-GAP per deck: Accomplished Alchemist 115 = 115 (the gaps the supply bound opened now stop at the
body's `ef-no-interact` whitelist, walks stream), **Coin Flip 18 -> 0** (census (a)'s "after" for the worst-case flips,
`a7812482c`), Eldrazi 2, Five Colour 1, Maze's End 7, Shades 4 unchanged. **Caveat: the Coin Flip arm's play moved
under the oracle (next section), so its 0 comes from a run the oracle's own identity rule calls invalid.**

### Oracle-on play identity: BROKEN on Coin Flip by the head (oracle-only; normal play unaffected)

Coin Flip x 20 @ 7310001: origin10 and new5 with the oracle OFF give the same digest `b3a82326bc184618` (avg 4.30, units
2,422,137). With the oracle ON, origin10 keeps `b3a82326...` (heavy base arm; census (a) before/after runs too), but new5
moves, and not reproducibly: `71950ede27fc5973` (avg 4.40, units 2,422,159) in the 12-thread heavy arm, `9855237fafb98944`
(avg 4.50, units 2,422,164) in a 2-thread identity run (`mana_oracle.py` reports "PLAY MOVED with the oracle on"). Units
move by ~25 in 2.4M, so a late decision in one or two games changes. The census (a) "after" run (`mtg.new3`: fresh-hold, no
flip fix) was identical on/off, so the suspect is the worst-case flips `a7812482c`: before it the oracle's copies computed
the same flip outcomes as play, so any state they leaked into play was the same value; with it they compute lost flips,
and a leak shows. The run-to-run difference points at something shared, or wall-bounded (the oracle's wall backstop), rather
than a thread-local cache that `ObserverIsolationScope` already restores. Not yet localised (see "Open").
Normal play (oracle off) is byte-identical to origin on every deck (next section), so batch 11's play and GT are not
affected; the oracle census for Coin Flip is.

### Identity and A/B screen (51 decks x 40 @ 8700001, play settings, 10 threads per arm, `MTG_PGO=0`, pooled)

* **Flag off (`MTG_ODO_PAYER_SUPPLY=0`) vs origin: all 51 digests identical, total units identical (95,451,832).**
* Flag on vs origin: 50/51 digests identical. Beasts' digest moves, with the same average (4.9000) and no faster or slower
  game. Every average is identical, so there are **no slower games** and nothing to replay at d8 b0.
* Units: 95,451,832 -> 95,467,510 (**+0.016%**); per deck AA +0.3%, Storage Lands +0.3%, Niv-Mizzet combo +0.5%, Maze's End
  +0.1%, the rest 0.0%. CPU ms (three arms concurrent, so noisy): origin 9,553,238, off 9,454,820, on 9,496,145 (on vs
  origin -0.6%; off vs origin -1.0%, which is noise, since off is byte-identical work).

### PHANTOM +16 (light census): what they are and what they cost

All 16 are Beasts, one decision: s7310003 gi2 T4 main 1, board Forest + 2 Utopia Sprawl, Forest, Contested Cliffs,
Migloz, Questing Beast (5 other mana, green devotion 5), Nykthos just played, hand Krosan Warchief, Woodland Bellower,
Kaheera. The head adds `Nykthos + Warchief + Bellower + Kaheera` (x20) and the same with `pump:Migloz(x1)` (x20) as
PHANTOM, and loses `Nykthos + Bellower + Cliffs activation` (x24) from PHANTOM. The added plans really are unpayable: the
Warchief discount needs Warchief first, Kaheera's devotion needs it before the fed tap, and the feed needs {2} spare, and
no order meets all three (best: Warchief 3, feed 2 -> X 6, Bellower 5, 1 left for a 2-cost Kaheera). The gate's
devotion line term (lands x growth per candidate, summed) credits every cast's growth as though all resolved before
the tap.

* **Play: unaffected.** Same digest in that game and on Beasts x300 / x40 (averages identical, no slower game).
* **Search work: real, but concentrated.** That one game at play settings, `MTG_DEDUP_CENSUS=1`: units 37,984 (flag off)
  -> 41,864 (on), **+10.2%**; candidates 22,039 -> 25,514; dropped casts 3,138 -> 5,003; drop_dup (one apply each, no
  rollout) 615 -> 1,888; drop_but_UNIQUE (rolled out) 2,476 -> 3,068. A diagnostic build with the gate's devotion term
  removed gives exactly the flag-off numbers (37,984), so the devotion term accounts for the entire cost. Across Beasts
  x300 it is +0.23% units (pre-rebase A/B); on the 51-deck screen, Beasts' units are +0.0%.

**Tightening, prototyped (sound, not adopted): `logs/odometer/odo-dev-timing-prototype.patch`, `MTG_ODO_DEV_TIMING`.**
L taps once; its fed tap reads only casts that resolved before it, and those casts and the feed are paid from the other
mana (floating + `UntappedManaUpperBound` with L held via the reservation mask). So the line pays at most
`(other - feed) + max_c(dev0[c] + growth_c(P)) + bonus` with `cost(P) <= other - feed` (or `other + 1 + bonus` unfed), with
P chosen by an exact 0/1 knapsack. One selected reducer splits it in two cases (R after the feed: P members at full price,
worth growth minus the discount the need assumed; R before: R forced in, the rest discounted). Where the model fails it
refuses nothing: two devotion lands, rituals, rocks, untappers, mana sources, other gains, land puts, independent gains, or
hard blocks. Measured (`mtg.dt3`):

* the game above: 41,864 -> 40,315 units (40% of the +3,880 recovered); dropped casts 5,003 -> 3,748; same digest;
* census, Beasts x40 @ 7310001: every class identical to the flag-off control (ENUM-GAP 1 = 1, so no payable plan was
  refused on this sample; PHANTOM 659 = 659);
* A/B @ 8700001: Beasts x300 units -0.1%, Black Drain x100 and Selesnya Lifegain x100 byte-identical; averages equal, no
  slower or faster game.

It does not remove the 40 census PHANTOMs. The plain 3-spell selection is not refused by it (the attribution never
names it), probably because the enumeration that emits it does not take the selection-exact gate path. That is not
confirmed. ~260 lines for -0.1% on one deck, so I recommend NOT landing it. The real cost is order infeasibility, which
is the line payer's walk to judge, not the odometer's bound. Keep the patch for when the walk-admission work (walks
stream) reaches Beasts.

### Coin Flip oracle-on identity localization (2026-12-28 evening)

`build/scratch/odometer/ph/g8.sh` completed (`DONE12`). Coin Flip seed 7310009, gi8, one thread, `mtg.new5`:

| audit scope | win | digest | units |
|---|---:|---|---:|
| oracle off | T4 | `0db6ee0b31e737b1` | 44,844 |
| only T1, T2 or T3 | T4 | same | 44,844 |
| only T4 | T5 | `33f406eeece0ea70` | 44,845 |
| all turns | T6 | `dc89aa9a4659aaa6` | 44,849 |

The first movement occurs when `AuditDecision` runs on T4; later audits compound it. This is a real oracle-on
identity break, not a cross-thread effect (the repro used one thread). Resolved game traces first differ at T4 MAIN_1:
both play Mountain and the Combo Off ability, but the oracle-off route wins and the T4-audited route resolves as
`combo route: no-op`. The leak is the Coin Route trial memo: `WinningLandMemo` keyed a result on `BoardsEqual` but
omitted `g_coin_flip_worst_case`. An oracle copy that forces every flip to lose cached "no winning land" for the
same board, then the live `CoinRouteApply` reused that refutation. The WIP fix includes the flip mode in the memo
key and adds a unit regression test. The Release build passed; all four `coin route:*` unit cases passed (416
assertions). With the fix, seed 7310009 gi8 wins T4 with digest `0db6ee0b31e737b1` and 44,844 units under both
T4-only and full oracle audit, exactly matching the oracle-off game. Before the fix those audits won T5 and T6.
The 40-game Coin Flip screen (seed 7310001, gi0–39) also passed oracle-on identity after the fix: all 40 win turns,
aggregate digest `1eefb17ef6c63be9`, average T4.6000, and 20,230,224 work units matched the oracle-off arm.
This is the only deck whose list contains the coin-flip cards involved in the change. The oracle-on arm spent
3,543,598 CPU ms versus 1,061,491 off; that is audit overhead, not a play difference. The pre-coin-fix code
through `895f9f0fe` is named `wip/odometer-no-coin-20261228` as a fallback that carries the odometer and
fresh-hold without the Coin Flip oracle change.

The fixed-binary census has now completed (`logs/mana_oracle/odo-coin-fixed/report.md`, 20 games, seed 7310001,
same game set as `odo-a-before-coin_flip`). ENUM-GAP falls **18 -> 0**, MISS 19 -> 10, ORACLE-GAP remains 0, and
the 178 audited decisions are unchanged. UNMODELED flags fall 151 -> 23; CAPPED stays 216. The oracle script's
exit code 1 reports the ten remaining misses, not a failed run. Together with the 40-game oracle-on/off play
identity screen, this validates the coin-flip worst-case oracle model and its memo-key isolation. The WIP branch is
ready for a future push-queue batch after the Orchard/reference batch lands.
