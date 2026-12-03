# Beasts keep-table generation: CPU cuts (2026-12-02)

Branch `wip/beasts-cost`. Brief: cut the Beasts `fast` keep-table generation cost (projected ~41-47 h) with sound
changes; USER widened it the same day to "look at all optimization options and plan to ship all of the ones that are
good", counting what can be retained across engine versions.

## Method

* Bench: `logs/beasts-cost/ibench.sh <bin> <tag> <N>` -- `MTG_KEEP_BENCH=N` size-7 floor rollouts (the generator's own
  `run_one`, uniform over cells), d1 b3, `MTG_DECISION_WORK_X=1000` (as `mullgen.sh`), 2 threads pinned. `perf stat -e
  instructions:u` attaches at the `[bench] start` marker, so the count is the rollouts' alone (the play-digest battery
  and its bottoming are excluded -- the earlier replay profiles were dominated by them). Instructions, not wall: the
  box was shared with a 32-core run for most of the day.
* Identity: play digest (64-game battery) + bench digest + per-rollout win turn and units (`logs/beasts-cost/cmp.py`).
* Every new proof carries a `_VERIFY` diagnostic that runs the skipped walk anyway and counts a disagreement.

## Shipped cuts (all default ON, `=0` restores)

| change | where | Beasts bench (600 rollouts) |
|---|---|---|
| `MTG_SPWF_DEVOTION_PREPAID`: SubsetPayableWithFilters' supply gate credits Nykthos growth only from casts whose whole bill and the {2} feed fit in the other mana (`DevotionGrowthBoundSpwf`) | TurnSolver.cpp | -2.0% instructions; walks proved short 7.12M -> 7.44M of 8.19M; verify 0 |
| `MTG_EF_TOTAL_CEIL`: exec-feas rescue compares TOTAL demand (`combined`, reducer-credited) with total supply (flat + Aura bonus + devotion growth paid out of that supply) and the colours of `combined` against the flat units + Aura bonus + fed X as wild, where every live-cost / supply mechanism is one it prices (`EfTotalCeilEligible`) | TurnSolver.cpp | -6.2% (with the next row's weights); 142,015 of 396,782 eligible refused; verify 0 |
| ...growth weights = each cast's cost less its reducer credit (was: pips) | TurnSolver.cpp | -1.3% more |
| **total (f6, incl. the refine skip below)** | | **788.8G -> 715.7G instructions (-9.3%)**; play digest 62a70ac8a37b7186, bench digest, every rollout's win turn and units identical |

**Final (f11: f6 minus the refine skip, the SPWF colour check and ef-total's colour half, plus the Skirk Prospector
eligibility fix): 788.8G -> 722.4G instructions (-8.4%)**, CPU ms/rollout 461 -> 411 on the same pinned cores; play digest, bench digest, every rollout's win turn and
units identical. Verify bench (300 rollouts, both `_VERIFY` flags): ef-total 142,015 of 396,782 refused, SPWF gate
7.47M of 8.19M proved short, 0 mismatches.

DELETED (2026-12-03): the ef-total ceiling's COLOUR half (flat units + floating pools + Aura bonus and fed X as wild
against `combined`'s colours). The verify smoke at aa3ce538e found 34 refusals the walk pays, all one Beasts T4 board:
Forest (Utopia Sprawl x2) and Contested Cliffs (Wild Growth x2) tapped, Stomping Ground untapped, {C} floating; subset
{Utopia Sprawl -> Stomping Ground, Garruk's Harbinger}, `combined` {G}{G}{G}, flat pool `{C} + 1 any`. The model allows
two green units; the walk pays. (Masked on the shipped path by SPWF, which rescues that subset first; it surfaced only
when the colour check below wrongly refused it there. On the visible board the walk's "payable" itself looks lenient --
a single-game `MTG_DBG_SEQ` repro of that walk is OWED; see the handoff.) Only the total bound remains; the colour half was worth 0.45% (719.2G -> 722.4G on the bench).

DELETED: `MTG_SPWF_SUPPLY_COLOUR` (the SPWF gate's colour half: the bills' colours against AvailableManaPool's units +
Aura bonus + fed X as wild). Unsound: the verify smoke found 3,686 refusals the walk pays (the same board as above). It also proved only ~28K more of 8.19M calls short and its own board
scan cost more than the walks it saved: +0.24% instructions on the 600-rollout bench (720.9G with it, 719.2G
without), identical play. Removed rather than levered.

DROPPED: `MTG_PAY_REFINE_SUBSET_SKIP` (skip RefinePayment on a surplus-only payment over plain lands whose proper
subsets cannot cover the bill). Worth only -0.5% on Beasts, and the cross-deck verify smoke found 33 refines it
skipped that DID find a better payment (bills {2} and {4}{U}{U}; PermanentManaYield misses bonuses such as
Extraplanar Lens's), and its skipped refines' payments moved the priced meter (extraturns_smoke_d5_s1001 gi71, same
T5 win, different line). Deleted, not levered.

FIXED after the first verify smoke: the ef-total ceiling refused 14 Goblins subsets the walk pays ({Aether Vial,
Goblin Lackey, Goblin Warchief}: Skirk Prospector sacrifices the joining Goblins for mana). Eligibility now refuses a
live sacrifice-for-mana outlet and any member that is one; same for the SPWF colour check.

FIXED after the second verify smoke (heavy3, 203ae31e5): the ef-total ceiling refused 2 Dragonstorm subsets the walk
pays (dragonstorm_smoke_d5_s1001 gi126 = `--seed 1127 --game-index 126`, a T6 search node): {Ruby Medallion x2, Apex
of Power} on Mercadian Bazaar (4 storage counters) + Sandstone Needle ({R}{R}) + Mountain + Lotus Bloom, supply 10.
`combined` credits both Medallions to Apex (2 + 2 + {5}{R}{R}{R} = 12), but the walk casts Apex FIRST for its full
{7}{R}{R}{R} off the ten board units, and Apex ("If this spell was cast from your hand, add ten mana of any one color")
floats ten red that pays both Medallions (`MTG_DBG_SEQ` trace; legal -- the float stays in the pool for the phase).
The storage land, depletion land and Lotus Bloom were counted exactly (pool R7 + 3 any); the gap was Apex's float,
a member-made mana the eligibility list did not know. Supply now adds every member's `impulse_float_amount`
(`EfTotalMemberFloat`; an upper bound -- the walk credits it only for a hand cast). Same audit, two more members
refused: Extraplanar Lens (`lens_imprint_land`: the walk joins it and every imprinted-name land then taps for more)
and an emerge cast (its cost is re-priced off the walk's own victim). Unit: test_dragonstorm_followups.cpp "Exec-feas
total ceiling: Apex's ten-mana float is supply" (fails on 203ae31e5 with the identical MISMATCH line; passes with the
ceiling off and with the fix). Beasts holds none of the three, so its bench is unchanged by construction; measured
(`runs/f12_s600`, d50842a36): 722.4G instructions, identical to f11 (788.8G -> 722.4G, -8.4%), play and bench digests
and every rollout's win turn and units identical. (Its CPU ms/rollout, 142.8, is not comparable with f11's 410.6: the
box load differed; instructions are the measure.)

Cross-deck: unit tests 4475/4475 (at 653819514); smoke at aa3ce538e 267/267 PASS (no play change anywhere); a
verify-flag smoke (`MTG_EF_TOTAL_CEIL_VERIFY=1 MTG_SPWF_SUPPLY_VERIFY=1`) at 203ae31e5 (heavy3): 267/267 PASS, 2
ef-total MISMATCHes (Dragonstorm, fixed above). At d50842a36 (`build/scratch/beasts-cost/heavy4/`): unit tests
4476/4476; smoke 267/267 PASS (no GT moved); verify smoke 267/267 PASS with ef-total 2,001,028 eligible / 126,578
refused / **0 mismatch**, SPWF 36,266,318 calls / 22,329,024 proved short / 0 mismatch, and every other verify
diagnostic at MISMATCH=0.

## Retention (USER 2026-12-02)

PROBE-CARRY now honours `MTG_KEEP_RETAIN_FOREIGN=<probe digest>` (named digest only; every other fingerprint and the
rollout config still required; `probecarry::Judge`, unit-tested). Tested on a copy of the Beasts probe with its digest
edited: without the flag it is refused with the hint; with it, 2,185,288 cell-sides carried, the journal header
records `probe_retained_from`, and `MTG_KEEP_RETAIN_VERIFY=100` re-rolled 100 carried cells paired: 100/100
identical. The cuts above leave the play digest unchanged, so the real probe carries as an ordinary match. If a later
change moves the digest, also pass `MTG_KEEP_BUCKETS_FROM=<the probe>` (the discovery cache is keyed on the digest).

## Projection (fast recipe, 32 threads)

F2 model from `logs/beasts-cost/handoff.md` (rollouts x per-rollout cost; median 45.6 h at r_batch 8 on the scout's
PGO binary, 39.9 h with the probe carry; origin ~1.02x per rollout) x 0.916 (the bench's final instruction cut, assumed to
hold for sub-table rollouts too, which the bench does not sample): **~42.6 h without the carry, ~37.3 h with it**
(p90 ~52 h / ~46 h).

## What is left in the profile (f6, rollout window)

Flat: ApplyPlanDirect 25% incl., TapForCostShared 18%, SubsetPayableSequential 8.5% (UnlockOrderSearch 4.2% of it,
the devotion order domain), PayRefineAfter 6.9%, SubsetPayableWithFilters 5.7%, BuildSimKeyBase 4.5% self, CollectActions
6.6%. Remaining exec-feas walks are mostly subsets with enough total mana that fail on colour / host / order.

Candidates not built:
* SPWF colour check (the ef-total colour test applied to the filter rescue's exact bills; ~1% est.). Needs the
  verify run across decks, since it leans on AvailableManaPool's colour model.
* `EtbPutTargetDefs` library scans (Bellower put targets) memoised per board (~0.5%).
* Narrowing `DevotionOrderDomain` when no growth cast can resolve before a fed tap: NOT sound as a pure collapse --
  the order search also admits subsets payable only in a non-rank order for colour reasons, which would then be lost.
  A completeness question, so not shipped.

## Second pass: the bigger wins (2026-12-03)

Engine counters on the f6 binary (100 rollouts, `MTG_PAY_CENSUS` / `MTG_PAY_REFINE_STATS` / `MTG_UO_STATS` ...):
the enumerator's consider() sees 10.97M subsets per 100 rollouts, 5.45M fail the flat mana test, 3.89M go to the SPWF
rescue (3.72M false, almost all refused by the supply gate); SPS walks 264K (258K false); the pay refine triggers on
245K of 3.19M payments, its memo hits 66% (160,844 / 84,326). Allocation is already jemalloc. The profile is flat;
every candidate below was costed against the f3 perf profile (instructions share).

| candidate | est. cut | kind | verdict |
|---|---|---|---|
| Refine memo keyed on the board without hand/library (Blood Sun's compact key, generalised) | ~1-3% | would be sound only if the refine never read the hand | NOT SOUND: the refine's Verify pays through the engine payer, whose colour holds read the hand (ManaPayment.cpp, ~a dozen hand scans). A library-only drop helps only cross-rollout repeats (<0.5%). |
| Skip the pay refine inside feasibility walks (SeqWalkFixedOrder / SPWF) | ~3% | play-changing | REJECTED: the walks are the executor's twin; a walk without the refine can call a subset unpayable that the executor pays (a completeness loss at every budget) or payable where the executor strands. A "lazy" form (refine only on failure) doubles the cost of the mostly-false walks. |
| SubsetPayableAsExecuted's declined prepay (93.5% decline on Beasts) | <1% | sound | small: the whole probe is 1.9% of instructions (the census's rdtsc figure overstates it) |
| SPWF memo (0 hits on Beasts) key cost; UsefulColorMask's whole-library scan per refine; EtbPutTargetDefs memo; UMUB reuse in the SPWF gate | ~0.3-1% each | sound | below the ~2% bar for a cross-deck validation each |
| Narrow DevotionOrderDomain (UnlockOrderSearch, 4.2%) | ~2-3% | completeness | REJECTED (first pass): admits subsets payable only in a non-rank order for colour reasons |

What is left is game content (SolveWithLookahead / SimulateToEnd / combat / ApplyPlanDirect's resolution, ~50%) and
payability work that is already gated (SPWF/SPS/OPS) and spread over many ~1% items. No remaining candidate is both
sound and >= ~2%; the play-changing ones that are large enough break the walk/executor agreement. Stopped here.

## The older scalar checks had the ef-total blind spot too (2026-12-03, wip/beasts-cost f0ba273ab..7cb8a01a8)

d50842a36 made ef-total count members' resolution mana (Apex's float). Audit of every pre-walk reject on the
exec-feas path for the same gap (mana a member's own resolution adds that SubsetPayableSequential then spends):

| check | verdict |
|---|---|
| ef-scalar (pips vs eff + aura) | GAP, fixed: `EfScalarMemberSupply` (impulse float, member land-tap bonus x (untapped lands + member puts), Three Tree City growth) + the Aura bonus per extra host tap (ready untappers, member mana dorks, haste-unlock equips) |
| ef-aura-scalar (total vs pool + aura) | GAP, fixed: `EfScalarMemberSupply` + the one-tap yield of a NON-untapper mana creature a member haste equip unlocks (fresh Birds + Greaves). Untapper hosts stay `MTG_AURA_CEIL_HASTE_UNTAPPER`'s |
| ef-no-interact (admission) | GAP, fixed: a hand-cast impulse-float member beside another member admits the walk (the bare {Apex, Apex} pair the odometer admits via ApexPairGateCredit was refused here) |
| ef-aura-solo | no gap (Aura-only subsets; no other member) |
| ef-total | fixed in d50842a36; every other producer refused by EfTotalDefPlain |
| walk pretest (SeqWalkProvablyShort) | no gap: raw-key whitelist (Apex, rituals, Treasure makers are not walk_bound_audited) |
| resc_tot_short / SPWF supply gate | no gap: the filter walk credits no resolution float; exec-feas still runs after it |
| colour-exists / ritual-colour / colour-exact | no gap: each defers to exec_feas_rescues |
| ManaPruneBound / selection gate / SelGateExactRefuses (odometer) | NOT CHANGED, by design: Apex's float is credited only for the two-copy pair (ApexPairGateCredit); a single Apex + a member paid from its float is left to the Apex breakpoint continuation. SelGateExactRefuses' comment ("no admission path can pay") is false for that case. A parent decision |

`MTG_EF_SCALAR_MEMBER_SUPPLY=0` restores the old checks. `MTG_EF_SCALAR_VERIFY=1` (diagnostic; walks every refusal, so not
play-identical) on smoke after the fix: refused 17.45M, mismatches 48,483 (ef-scalar 41,170, ef-aura-scalar 7,313). The
printed ef-scalar ones are all the Cloud of Faeries / Peregrine Drake ETB-untap refund (EDF) -- the separate
`MTG_EF_SCALAR_REFUND` lever, default OFF pending the USER. The ef-aura-scalar ones are all Worn Powerstone: the WALK
joins a mana rock untapped (SeqWalkFixedOrder's joins_for_mana Permanent ignores `enters_tapped`), so it pays with
{C}{C} the rock cannot make this turn -- a walk over-credit, not a ceiling gap; FIXED in 305c52f3c (the join
now enters tapped, as both apply worlds do; also the walk's two mana-unlock piece joins). Verify smoke after it: refused
17.45M, mismatches 41,170 (ef-aura-scalar **0**, ef-scalar 41,170 -- the refund lever, unchanged). Plain smoke vs the
pre-fix run: 5 keys move at the same score -- sea/dragons/giants d5, snow d3/d5, exactly the smoke decks holding an
enters-tapped rock (9 games). Dragons gi172: old T3 Fire Diamond alone (4 mana, 2 unused), new T3 Dragonspeaker Shaman
and T4 Diamond + Incubator, attacking a turn sooner (opp 2 lower at the T7 win); Sea gi54: new T2 also fits Overgrowth
(cast before the Powerstone). SelGateExactRefuses' comment corrected (single Apex + float exception).

Play: smoke 266/267, one play change at the same score -- bruna2hg_smoke_d5_s1001 gi3 (seed 1004), win T4 both: old
T3 {Wild Growth, Birds, Lightning Greaves} + T4 Glittering Wish; new T3 adds Glittering Wish (the fresh Birds hasted by
Greaves pays its {W}; the old Aura ceiling refused that subset). Unit 4480/4480.
